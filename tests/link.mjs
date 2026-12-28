// SPDX-License-Identifier: MIT
// node tests/link.mjs studio.wasm dist/emu/app.wasm dist/studio.html OUT_DIR: a sound made in the studio, sent to the firmware, read back and
// played there; and the studio's WAVs and ZIP written out for another program to open.
import fs from "node:fs"; import { engine } from "../tools/engine.mjs";
const [, , st, fw, html, out] = process.argv; fs.mkdirSync(out, { recursive: true }); const { e, render } = await engine(st); let fail = 0; const ok = (c, m) => { console.log(c ? "ok  " : "FAIL", m); if (!c) fail++; };
const stub = new Proxy({}, { get: (t, k) => k === "fd_prestat_get" ? () => 8 : () => 0 }), d = (await WebAssembly.instantiate(fs.readFileSync(fw), { wasi_snapshot_preview1: stub, env: stub })).instance.exports;
d._initialize?.(); d.web_master(4096); d.web_boot(); const run = (n) => { let p = 0; for (let i = 0; i < n; i++) { d.web_render(128); for (const v of new Float32Array(d.memory.buffer, d.web_out_l(), 128)) p = Math.max(p, Math.abs(v)); } return p; }; run(400);
const send = (cmd, slot) => { const n = e.st_sx_make(cmd, slot), f = new Uint8Array(e.memory.buffer, e.st_sx(), n); new Uint8Array(d.memory.buffer, d.web_sx_in_buf(), n).set(f); d.web_sx_out_clear(); d.web_sx_in(n); run(20); return new Uint8Array(d.memory.buffer, d.web_sx_out_buf(), d.web_sx_out_len()).slice(); };
const sum = (x) => x.reduce((a, v, i) => (a * 31 + Math.round(v * 1e5) + i) | 0, 7);
for (const k of [8, 16, 19, 27]) { e.st_generate(k, 99 + k); e.st_mutate(.5, k); const h = sum(render()); e.st_rec_put(.7); ok(send(3, k)[7] === 1, `kind ${k}: the firmware takes it`); ok(send(4, 0)[7] === 1 && run(80) > .02, "  and plays it"); run(1200);
  const r = send(2, k); e.st_generate(0, 1); new Uint8Array(e.memory.buffer, e.st_sx(), r.length).set(r); ok(e.st_sx_rec(r.length) === 1 && Math.abs(e.st_rec_get() - .7) < 1e-6 && sum(render()) === h, "  and gives the same sound back"); }
const js = fs.readFileSync(html, "utf8").split("<script>")[1], pick = (a, b) => js.slice(js.indexOf(a), js.indexOf(b)); const { wav, zip } = new Function("SR", pick("function wav(", "const mono=") + pick("const CT=", "function save(") + "return{wav,zip}")(44100);
e.st_generate(16, 3); const b = render().slice(); fs.writeFileSync(out + "/t.zip", Buffer.from(await zip([["fire_01.wav", wav(b, 1)], ["fire_02.wav", wav(b, 2)]]).arrayBuffer())); process.exit(fail ? 1 : 0);
