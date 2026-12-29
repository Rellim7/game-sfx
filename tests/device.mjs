// SPDX-License-Identifier: MIT
// node tests/device.mjs dist/emu/app.wasm SHOT_DIR: the firmware itself, its keys and knobs worked, its screen kept as PNGs.
import fs from "node:fs"; import zlib from "node:zlib"; import path from "node:path";
const [, , wasm, dir] = process.argv; fs.mkdirSync(dir, { recursive: true });
const B = Object.fromEntries("FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCTDN OCTUP".split(" ").map((n, i) => [n, i]));
const E = { SELECT: 0, ALGO: 1, PRESET: 2, K1: 3, K2: 4, K3: 5, K4: 6 }, WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const stub = new Proxy({}, { get: (t, k) => k === "fd_prestat_get" ? () => 8 : () => 0 }), mod = new WebAssembly.Module(fs.readFileSync(wasm));
let e, now = 0, pk = 0, bad = 0, fail = 0, n = 0;
const boot = (store) => { e = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: stub, env: stub }).exports; e._initialize?.();
  for (const [o, b] of Object.entries(store ?? {})) { new Uint8Array(e.memory.buffer, e.web_store(+o), b.length).set(b); e.web_store_set_len(+o, b.length); }
  e.web_master(4096); e.web_boot(); run(900); };
const run = (ms) => { pk = 0; for (let k = 0; k < ms * 44.1; k += 128) { e.web_render(128); for (const p of [e.web_out_l(), e.web_out_r()]) for (const v of new Float32Array(e.memory.buffer, p, 128)) { if (!Number.isFinite(v)) bad++; pk = Math.max(pk, Math.abs(v)); } } return pk; };
const tap = (...b) => { e.web_buttons(b.reduce((m, x) => m | 1 << B[x], 0)); run(40); e.web_buttons(0); return run(40); };
const key = (k, ms = 150) => { e.web_key(k, 100, 0); const p = run(ms); e.web_key(k, 0, 0); run(30); return p; };
const turn = (r, d) => { e.web_enc(E[r], d); run(40); };
const store = () => { const s = {}; for (let o = 0; o < e.web_nobj(); o++) { const l = e.web_store_len(o); if (l > 0) s[o] = new Uint8Array(e.memory.buffer, e.web_store(o), l).slice(); } return s; };
const crc = (b) => { let c = ~0; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xEDB88320 : 0); } return ~c >>> 0; };
const screens = [];
const shot = (name) => { run(60); const fb = new Uint16Array(e.memory.buffer, e.web_fb(), 57600).slice(); screens.push([name, fb]); return fb; };
const png = (f, w, h, rgb) => { const ch = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(d.length); c.writeUInt32BE(crc(b)); return Buffer.concat([l, b, c]); };
  const raw = Buffer.alloc(h * (w * 3 + 1)); for (let y = 0; y < h; y++) rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2; fs.writeFileSync(f, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), ch("IHDR", ih), ch("IDAT", zlib.deflateSync(raw)), ch("IEND", Buffer.alloc(0))])); };
const ok = (c, m) => { n++; if (!c) { fail++; console.log("FAIL", m); } };
const same = (a, b) => a.every((v, i) => v === b[i]);

boot(); shot("boot"); ok(key(0, 200) > .05, "a factory sound plays"); shot("play");
for (let b = 0; b < 19; b++) { let q = 0; for (const k of WHITE) { if (key(k, 90) > .01) q++; } ok(q >= 13, `bank ${b + 1}: ${q} of 16 sound within 90 ms`); run(100); tap("OCTUP"); }
tap("OCTUP"); tap("OCTUP"); key(WHITE[3]); run(2500);
tap("EDIT"); const e0 = shot("edit"); ok(key(7) > .03, "the editor's keys play"); run(1500);
turn("K2", -8); turn("SELECT", 1); shot("edit pitch"); turn("K1", 6); run(900);
const before = shot("changed"); tap("OCTDN"); run(1600); const un = shot("undone"); ok(!same(before, un), "undo changes the page"); tap("OCTUP"); run(1600); ok(same(before.slice(24 * 240, 186 * 240), shot("redone").slice(24 * 240, 186 * 240)), "redo brings it back");
for (const g of ["GLO", "GLO"]) tap(g); tap("SEL"); ok((tap("FX"), run(400)) > .02, "a new spell sounds"); shot("generated"); ok((tap("LFO"), run(400)) > .02, "a mutation sounds"); run(3000);
turn("SELECT", 8); shot("last page"); turn("PRESET", 1); turn("ALGO", 1); run(1600); shot("layer 2");
tap("REC"); run(1600); shot("layer off"); tap("REC");
tap("ENV"); turn("K3", 6); turn("SELECT", 5); turn("K1", -9); run(1600); shot("wave"); ok(key(7, 300) > .02, "the drawn wave plays"); run(1500);
tap("SAVE"); shot("keep"); key(WHITE[2]); run(1600); shot("kept"); tap("HOME"); tap("HOME"); run(300);
run(1700); const pu = key(WHITE[2], 400); ok(pu > .02, "the kept sound plays from USER A " + pu.toFixed(3)); shot("user bank");
const s = store(); boot(s); for (let k = 0; k < 30 && k >= 0; k++) { }
e.web_keys(0); { let found = 0; for (let k = 0; k < 21 && !found; k++) { tap("OCTUP"); if (k >= 0) { run(20); } } }
// USER A again after a restart: the store holds the record; ask for it as the studio does
const sx = (cmd, slot, data = []) => { const f = [0xF0, 0x7D, 0x47, 0x46, 0x58, cmd, slot, ...data, 0xF7]; new Uint8Array(e.memory.buffer, e.web_sx_in_buf(), f.length).set(f); e.web_sx_out_clear(); e.web_sx_in(f.length); run(30);
  const o = [...new Uint8Array(e.memory.buffer, e.web_sx_out_buf(), e.web_sx_out_len())]; const i = o.findIndex((v, k) => v === 0xF0 && o[k + 1] === 0x7D && o[k + 2] === 0x47); return i < 0 ? [] : o.slice(i, o.indexOf(0xF7, i) + 1); };
const who = sx(1, 0); ok(who[5] === 0x41 && who[7] === 32, "WHO " + who.join(" "));
const got = sx(2, 2); ok(got[5] === 0x42 && got.length > 500, "GET slot 3 after a restart: " + got.length); const rec = got.slice(7, -1);
ok(sx(3, 20, rec)[7] === 1, "PUT slot 21"); ok(sx(5, 0)[7] === 1, "COMMIT"); ok(same(sx(2, 20).slice(7, -1), rec), "slot 21 is what was sent");
ok(sx(4, 0, rec)[7] === 1 && run(300) > .02, "PLAY sounds"); ok(sx(3, 40, rec)[7] === 0, "slot 41 refused"); ok(sx(3, 1, rec.slice(0, 80))[7] === 0, "a cut frame refused"); ok(sx(3, 1, rec.map((v) => v ^ 0x55))[7] === 0, "garbage refused");
boot(store()); ok(same(sx(2, 20).slice(7, -1), rec), "slot 21 kept over a restart");
tap("SEQ"); tap("PLAY"); ok(run(1200) > .02, "the sequencer runs"); shot("sequencer"); tap("PLAY"); tap("SEQ"); tap("HOME"); shot("key map"); tap("HOME"); shot("controls"); tap("HOME");
// what was done in the editor is never lost: leaving asks, SAVE twice keeps, silent layers and what they were included
{ const st = () => { const v = new Int32Array(e.memory.buffer, e.gfx_state(), 42); return { on: v[0], bank: v[3], dirty: v[33], src: v[36], shown: v[39], leaving: v[40], target: v[41] }; };
  const str = (p) => { const m = new Uint8Array(e.memory.buffer); let s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; }, slot = (i) => str(e.gfx_text(11, i)), off3 = () => { for (let l = 0; l < 3; l++) { if (st().src) tap("REC"); turn("PRESET", 1); } };
  boot(); key(0); run(500); tap("EDIT"); const src0 = st().src; tap("EDIT"); ok(!st().on, "unchanged: EDIT just leaves"); tap("EDIT"); off3(); run(900);
  tap("EDIT"); ok(st().on === 3 && st().leaving, "changed: leaving asks"); shot("leaving"); tap("HOME"); ok(st().on === 1 && st().dirty, "HOME: back to editing, nothing lost");
  tap("HOME"); tap("SAVE"); run(100); ok(!st().on && st().bank === 19 && st().shown === 19 << 8, "SAVE keeps it, closes, and goes to USER A 1"); ok(slot(0) === "COIN", "a sound with every layer off is kept: " + slot(0)); shot("saved");
  boot(store()); ok(slot(0) === "COIN", "and still there after a restart: " + slot(0)); tap("OCTDN"); tap("OCTDN"); ok(st().bank === 19, "USER A"); key(0); tap("EDIT"); ok(st().src === 0, "its layer is off"); tap("REC"); ok(st().src === src0 && src0 > 0, "and comes back as it was");
  run(900); tap("SAVE"); ok(st().target === 0, "SAVE offers its own slot"); tap("SAVE"); ok(st().on === 1 && !st().dirty, "SAVE, SAVE: kept, still in the editor"); tap("FX"); run(900); tap("SAVE"); ok(st().target === 1, "a new sound: the next free slot"); tap("HOME");
  tap("EDIT"); tap("REC"); ok(!st().on && !slot(1), "REC: leaves without saving"); tap("EDIT"); for (let i = st().target; ;) { tap("SAVE"); i = st().target; if (i < 0 || i >= 31) break; key(WHITE[i % 16]); run(50); tap("FX"); }
  ok(st().target === 31, "both banks fill up: " + st().target); tap("SAVE"); tap("FX"); tap("EDIT"); ok(st().target === -1, "all full"); tap("SAVE"); ok(st().on === 3, "full: SAVE overwrites nothing"); key(WHITE[4]); ok(!st().on, "a white key replaces"); run(1600); }
// nothing playing: no sound at all, in every space and tone
boot(); { const v = new Int32Array(e.memory.buffer, e.gfx_state(), 42); ok(v[21] === 0 && v[19] === 0, `a new FM-1 starts clean: space ${v[21]}, tone ${v[19]}`); }
for (let k = 0; k < 14; k++) { ok(key(0) > .01, `space ${k} sounds`); run(8000); ok(run(200) === 0, `space ${k} is silent when idle, ${pk}`); turn("ALGO", 1); }
boot(); for (const t of ["muffled", "old film"]) { tap("GLO"); ok(key(0) > .01, t + " sounds"); run(8000); ok(run(200) === 0, `${t} is silent when idle, ${pk}`); } boot();
// a rough hand: anything, for a while
let r = 12345; const R = (m) => (r = Math.imul(r, 1103515245) + 12345 >>> 0, (r >>> 8) % m); let worst = 0;
for (let k = 0; k < 900; k++) { const a = R(4); if (a === 0) e.web_buttons(1 << R(14)); else if (a === 1) e.web_enc(R(7), R(9) - 4); else e.web_keys(R(1 << 27) & R(1 << 27)); worst = Math.max(worst, run(22)); if (R(3) === 0) e.web_buttons(0); }
ok(worst <= 1.0, "never past full scale " + worst); ok(!bad, bad + " samples not numbers");
const C = 5, W = 250, rows = Math.ceil(screens.length / C), img = Buffer.alloc(C * W * rows * W * 3, 90);
screens.forEach(([nm, fb], i) => { for (let y = 0; y < 240; y++) for (let x = 0; x < 240; x++) { const w = fb[y * 240 + x], v = (w & 255) << 8 | w >> 8, o = ((Math.floor(i / C) * W + y + 5) * C * W + (i % C) * W + x + 5) * 3; img[o] = (v >> 11) << 3; img[o + 1] = (v >> 5 & 63) << 2; img[o + 2] = (v & 31) << 3; } });
png(path.join(dir, "screens.png"), C * W, rows * W, img); console.log(screens.map((s) => s[0]).join(", ")); console.log(`${n - fail} / ${n} passed`); process.exit(fail ? 1 : 0);
