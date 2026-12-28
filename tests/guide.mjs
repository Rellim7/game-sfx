// SPDX-License-Identifier: MIT
// node tests/guide.mjs dist/emu/app.wasm [PART]: the guide's labels against the firmware. In every mode each control is worked: one with a
// label must change exactly what its label is about, one without must change nothing; then "Show me" is run for every walkthrough step.
import fs from "node:fs"; import { spawn } from "node:child_process"; import { fileURLToPath } from "node:url"; const mod = new WebAssembly.Module(fs.readFileSync(process.argv[2]));
const PARTS = ["play", "edit", "wave", "keep", "seq", "stories", "keys", "tours"], PART = process.argv[3];
if (!PART) { const r = await Promise.all(PARTS.map((p) => new Promise((ok) => spawn(process.execPath, [fileURLToPath(import.meta.url), process.argv[2], p], { stdio: "inherit" }).on("exit", ok)))); process.exit(r.some(Boolean) ? 1 : 0); }
const M = new Function(fs.readFileSync(new URL("../guide/map.js", import.meta.url), "utf8") + ";return{STATE,T,BUTTONS,KNOBS,WHITES,BLACKS,TOURS,MODES,describe,wayTo,modeOf}")();
const stub = new Proxy({}, { get: (t, k) => k === "fd_prestat_get" ? () => 8 : () => 0 }), ROLE = { SELECT: 0, ALGORITHM: 1, PRESETS: 2, KNOB1: 3, KNOB2: 4, KNOB3: 5, KNOB4: 6 };
let e, n = 0, fail = 0, cnt; const ok = (c, m) => { n++; if (!c) { fail++; console.log("FAIL", m); } };
const run = (ms) => { let p = 0; for (let k = 0; k < ms * 44.1; k += 128) { e.web_render(128); for (const v of new Float32Array(e.memory.buffer, e.web_out_l(), 128)) p = Math.max(p, Math.abs(v)); } return p; };
const boot = () => { e = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: stub, env: stub }).exports; e._initialize?.(); e.web_master(4096); e.web_boot(); cnt = { nw: 0, nb: 0, np: 0 }; run(500); };
const t = (w, i) => { const m = new Uint8Array(e.memory.buffer); let p = e.gfx_text(w, i), s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
const st = () => { const v = new Int32Array(e.memory.buffer, e.gfx_state(), M.STATE.length), s = { ...cnt }; M.STATE.forEach((k, i) => s[k] = v[i]); s.tsnd = t(14, s.track) + t(12, s.track); s.ptext = Array.from({ length: 36 }, (_, i) => t(7, i)).join(); return s; };
const tap = (b, ms = 70) => { if (b === "PLAY") cnt.np++; e.web_buttons(1 << M.BUTTONS.indexOf(b)); const p = run(ms); e.web_buttons(0); return Math.max(p, run(70)); }, turn = (k, d) => { e.web_enc(ROLE[k], d); run(50); };
const key = (k) => { M.WHITES.includes(k) ? cnt.nw++ : cnt.nb++; e.web_keys(1 << k); const p = run(120); e.web_keys(0); return Math.max(p, run(60)); };
const go = (m) => { for (let i = 0; i < 9; i++) { const b = M.wayTo(st(), m); if (!b) break; tap(b); } ok(M.modeOf(st()) === m, "way to " + m + " got " + M.modeOf(st())); };
const NOISE = new Set(["voices", "unsaved", "nw", "nb", "np", "shown"]), diff = (a, b) => Object.keys(a).filter((k) => !NOISE.has(k) && a[k] !== b[k]);
// what each control must change, by the thing its label names
const FX = { play: { FX: "slowmo", LFO: "flyby", ENV: "boom", GLO: "tone", SEL: "pan", ARP: "latch", EDIT: "on", HOME: "page", SEQ: "seq", REC: "rec", "OCT-": "bank", "OCT+": "bank", ALGORITHM: "space", PRESETS: "bank", SELECT: "sel", KNOB1: "dist", KNOB2: "pitch", KNOB3: "len", KNOB4: "vary" },
  seq: { FX: "slowmo", LFO: "flyby", ENV: "boom", GLO: "tone", SEL: "pan", ARP: "latch", EDIT: "on", HOME: "page", SEQ: "seq", REC: "steps", PLAY: "run", "OCT-": "track", "OCT+": "track", ALGORITHM: "space", PRESETS: "tsnd", SELECT: "tsnd", KNOB1: "bpm", KNOB2: "swing", KNOB3: "vol", KNOB4: "vary" },
  edit: { FX: "seed", LFO: "seed", ENV: "on", GLO: "kind", SEL: "kind", EDIT: "on", HOME: "on", REC: "src", SAVE: "on", ALGORITHM: "src", PRESETS: "layer", SELECT: "epage", KNOB1: "ptext", KNOB2: "ptext", KNOB3: "ptext", KNOB4: "ptext" },
  wave: { FX: "seed", LFO: "seed", ENV: "on", GLO: "kind", SEL: "kind", EDIT: "on", HOME: "on", REC: "src", SAVE: "on", ALGORITHM: "src", PRESETS: "layer", SELECT: "wpt", KNOB1: "wave", KNOB3: "wshape" },
  keep: { EDIT: "on", HOME: "on", SAVE: "on", "OCT+": "ubank", PRESETS: "ubank" } };
const SOUND = { play: [], seq: [], edit: ["PLAY"], wave: ["PLAY"], keep: [] }, SPECIAL = { play: ["PLAY", "SAVE"], seq: ["SAVE"], edit: ["PLAY", "OCT-", "OCT+"], wave: ["PLAY", "OCT-", "OCT+", "KNOB2", "KNOB4"], keep: ["OCT-"] };
if (PART in M.MODES) for (const m of [PART]) for (const c of [...M.BUTTONS, ...M.KNOBS]) {
  boot(); go(m); run(500); if (c === "KNOB1" && m === "wave") { turn("SELECT", 3); } const a = st(), d = M.describe(a, t), lab = d.B[c] ?? d.K[c]; const quiet = run(1200);
  const p = c in ROLE ? (turn(c, 1), run(100)) : tap(c); let ch = diff(a, st()); if (m === "play" || m === "seq") ch = ch.filter((k) => !["ptext", "src", "wave", "dirty", "undo", "seed"].includes(k)); const w = FX[m][c], where = `${m} ${c} (${lab.f ?? "no label"})`;
  if (!lab.f) ok(!ch.length && p <= quiet + .02, `${where} changed ${ch}`);
  else if (w) { ok(ch.includes(w), `${where}: ${w} did not change, but ${ch}`); }
  else ok(SPECIAL[m].includes(c), `${where} is not checked`);
  if (SOUND[m].includes(c)) ok(p > .02, `${where} is silent`);
  const pg = m === "play" && c === "HOME" ? 1 : 0; if (pg) { ok(M.describe(st(), t).B.HOME.f === "HELP", "HOME then says HELP"); tap("HOME"); ok(M.describe(st(), t).B.HOME.f === "BACK", "then BACK"); tap("HOME"); ok(st().page === 0, "and is back"); } }
// the ones that need a story
if (PART === "stories") {
boot(); go("play"); ok(M.describe(st(), t).B.PLAY.d.includes("none yet"), "no cue yet"); tap("REC"); key(0); key(4); ok(M.describe(st(), t).B.REC.f === "STOP REC", "REC says stop"); tap("REC"); ok(st().cueN >= 4, "the cue holds the keys"); ok((tap("PLAY"), run(300)) > .02 && st().cue === 1, "PLAY CUE plays it"); tap("PLAY"); ok(st().cue === 0, "and stops it");
turn("KNOB1", 3); ok(st().unsaved, "a change is unsaved"); const wr = e.web_store_writes(); tap("SAVE"); ok(!st().unsaved && e.web_store_writes() > wr, "SAVE ALL stores it");
tap("SEQ", 1000); ok(st().seq === 0, "SEQ held is the slate, not the sequencer");
for (const m of ["edit", "wave"]) { boot(); go(m); tap("LFO"); run(100); const u = st(), x = u.ptext; ok(u.undo === 1, m + " one to undo"); tap("OCT-"); ok(st().undo === 0 && st().ptext !== x, m + " UNDO"); tap("OCT+"); ok(st().ptext === x, m + " REDO"); }
boot(); go("wave"); turn("KNOB3", 1); turn("SELECT", 4); const cyc = () => { const v = []; for (let i = 0; i < 32; i++) { v.push(st().wave); turn("SELECT", 1); } return v; }; const c0 = cyc(); turn("KNOB4", 1); const c1 = cyc(); ok(c1.every((v, i) => v === c0[(i + 31) % 32]) && c0.join() !== c1.join(), "SLIDE moves the wave by one"); turn("KNOB2", 1); const c2 = cyc(); ok(c2.join() !== c1.join(), "FOLD changes it"); turn("KNOB2", -3); ok(cyc().join() !== c2.join(), "SMOOTH changes it");
boot(); go("keep"); tap("OCT+"); tap("OCT-"); ok(st().ubank === 0, "USER A"); 
}
// the keys, in every mode
if (PART === "keys") {
boot(); go("play"); for (let b = 0; b < 21; b++) { for (let k = 0; k < 21 && st().bank !== b; k++) turn("PRESETS", 1); ok(st().bank === b, "bank " + b); for (const [k, i] of b < 19 ? [[M.WHITES[b % 16], 0], [M.BLACKS[b % 11], 1]] : [[M.WHITES[3], 0]]) { const d = M.describe(st(), t).key(k); if (b >= 19) { run(3000); ok(d.f === "EMPTY" && key(k) < .02, "an empty slot says so"); continue; } key(k); const s = st(); const nm = t(1, s.shown & 255);
  ok(i ? d.f === "BIGGER" && d.d.includes(` ${nm},`) && s.shown >> 16 === 1 : d.f === nm && s.shown >> 16 === 0, `bank ${b} key ${k}: ${d.f} / ${nm}`); run(150); } }
boot(); go("seq"); for (let i = 0; i < 16; i++) { const a = st(), on = a.steps >> i & 1; ok(M.describe(a, t).key(M.WHITES[i]).d.includes(on ? ": on" : ": off"), "step " + i); key(M.WHITES[i]); ok((st().steps ^ a.steps) === 1 << i, `white ${i + 1} is step ${i + 1}`); } M.BLACKS.forEach((k, i) => { const d = M.describe(st(), t).key(k), a = st().track; key(k); ok(i < 8 ? d.f === `TRACK ${i + 1}` && st().track === i : !d.f && st().track === a, "black " + i); });
boot(); go("keep"); key(M.BLACKS[0]); ok(st().on === 3 && !M.describe(st(), t).key(M.BLACKS[0]).f, "KEEP: a black key does nothing"); key(M.WHITES[5]); go("keep"); ok(/^6 (?!EMPTY)/.test(M.describe(st(), t).key(M.WHITES[5]).f), "the slot shows its sound: " + M.describe(st(), t).key(M.WHITES[5]).f);
boot(); go("edit"); ok(M.describe(st(), t).key(7).f === "AS MADE" && key(7) > .02, "the editor's C");
}
// the walkthroughs
if (PART === "tours") for (const order of [M.TOURS, [...M.TOURS].reverse()]) { boot(); for (const x of order) { go(x.mode); run(300); x.steps.forEach((q, i) => { const s0 = st(); const sl = Array.from({ length: 16 }, (_, k) => t(11, k)), fr = sl.findIndex((v) => !v); let us = 0; for (let k = 0; k < 16; k++) if (t(1, k)) { us = k; break; }
  for (const [k, a, b] of q.go(s0, fr, us)) k === "wait" ? run(a) : k === "turn" ? turn(a, b) : k === "key" ? key(a) : tap(a); ok(q.ok(st(), s0), `${x.name} ${i + 1}: "${q.t}"`); const d = M.describe(s0, t); for (const c of q.c) { const kk = c[0] === "W" ? M.WHITES[c.slice(1) - 1] : /^K\d+$/.test(c) ? +c.slice(1) : null; if (kk === null) ok(d.K[c] ?? d.B[c], c + " exists"); else ok(M.describe(st(), t).key(kk), c); } }); } }
console.log(`${PART}: ${n - fail} / ${n} passed`); process.exit(fail ? 1 : 0);
