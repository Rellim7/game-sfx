// SPDX-License-Identifier: MIT
// node tests/sounds.mjs studio.wasm: every generator (many seeds) and mutation sounds, ends, and stays a number.
import { engine, loud } from "../tools/engine.mjs";
const { e, str, render } = await engine(process.argv[2]); let fail = 0, n = 0; const S = 25;
const ok = (c, m) => { n++; if (!c) { fail++; console.log("FAIL", m); } };
for (let k = 0; k < e.st_nkind(); k++) { const secs = [], db = [];
  for (let s = 1; s <= S; s++) { e.st_generate(k, s * 7919);
    if (s % 3 === 0) e.st_mutate(s / S, s);
    const m = loud(render({ max: 5, hold: .5, seed: s })), id = `${str(e.st_kind_name(k))} seed ${s}`;
    ok(!m.bad, id + " not a number"); ok(m.db > -42, `${id} near silent ${m.db.toFixed(1)} dB`); ok(m.secs > .015, id + " too short"); secs.push(m.secs); db.push(m.db); }
  console.log(str(e.st_kind_name(k)).padEnd(12), "secs", Math.min(...secs).toFixed(2), "..", Math.max(...secs).toFixed(2), " dB", Math.min(...db).toFixed(0), "..", Math.max(...db).toFixed(0)); }
// the same seed gives the same sound; another, another
const sum = (x) => x.reduce((a, v, i) => (a * 31 + Math.round(v * 1e5) + i) | 0, 7);
e.st_generate(16, 5); const a = sum(render()), b = sum(render()); e.st_generate(16, 6); ok(a === b, "same seed, same samples"); ok(a !== sum(render()), "another seed differs");
// every parameter set at both ends and the middle, on every source, stays a number; its text fits
for (let src = 1; src <= 10; src++) for (let p = 1; p < e.st_nparam(); p++) for (const x of [0, .5, 1]) {
  e.st_generate(2, 3); e.st_set(0, 0, src / 10); e.st_set(0, p, x); const t = str(e.st_text(0, p)); ok(t.length && t.length < 16, `text ${p} "${t}"`);
  const m = loud(render({ max: .4, hold: .1 })); ok(!m.bad, `param ${str(e.st_param_name(p))}=${x} source ${src}`); }
// a record there and back, through SysEx too
e.st_generate(19, 77); const h = sum(render()); e.st_rec_put(1.5); const len = e.st_sx_make(3, 9), sx = new Uint8Array(e.memory.buffer, e.st_sx(), len);
ok(len < 640, "frame " + len); ok([...sx.subarray(1, len - 1)].every((v) => v < 128), "7-bit"); new Uint8Array(e.memory.buffer, e.st_rec(), e.st_rec_size()).fill(0);
ok(e.st_sx_rec(len) === 1, "record out of SysEx"); e.st_generate(0, 1); ok(Math.abs(e.st_rec_get() - 1.5) < 1e-6, "trim"); ok(h === sum(render()), "same sound after SysEx");
new Uint8Array(e.memory.buffer, e.st_rec(), e.st_rec_size()).fill(255); ok(e.st_rec_get() === 0, "garbage refused");
console.log(`${n - fail} / ${n} passed`); process.exit(fail ? 1 : 0);
