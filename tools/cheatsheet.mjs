// SPDX-License-Identifier: MIT
// node tools/cheatsheet.mjs: dist/cheatsheet.html, the printable sheet (Letter or A4, landscape, two pages). Names come from the
// firmware (dist/emu/app.wasm), the panel's jobs from guide/map.js, which tests/guide.mjs checks against the firmware.
import fs from "node:fs"; import path from "node:path";
const R = path.join(import.meta.dirname, ".."), F = (p) => path.join(R, p), b64 = (p) => fs.readFileSync(F(p)).toString("base64");
const M = new Function(fs.readFileSync(F("guide/map.js"), "utf8") + ";return{STATE,T,BUTTONS,WHITES,BLACKS,NOTE,describe}")();
const stub = new Proxy({}, { get: (t, k) => k === "fd_prestat_get" ? () => 8 : () => 0 });
const e = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(F("dist/emu/app.wasm"))), { wasi_snapshot_preview1: stub, env: stub }).exports;
e._initialize?.(); e.web_master(4096); e.web_boot();
const run = (ms) => { for (let k = 0; k < ms * 44.1; k += 128) e.web_render(128); }; run(500);
const t = (w, i) => { const m = new Uint8Array(e.memory.buffer); let p = e.gfx_text(w, i), s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
const st = () => { const v = new Int32Array(e.memory.buffer, e.gfx_state(), M.STATE.length), s = {}; M.STATE.forEach((k, i) => s[k] = v[i]); return s; };
const tap = (b) => { e.web_buttons(1 << M.BUTTONS.indexOf(b)); run(70); e.web_buttons(0); run(70); }, turn = (k, d) => { e.web_enc(k, d); run(50); };
const list = (w) => { const a = []; for (let i = 0; i < 64; i++) { const s = t(w, i); if (i && s === a[0]) break; a.push(s); } return a; };
const play = M.describe(st(), t), banks = [];
while (st().bank) turn(2, -1);
for (let i = 0; i < 21; i++) { banks.push([t(M.T.bank, st().bank), Array.from({ length: 16 }, (_, k) => t(M.T.snd, k))]); turn(2, 1); }
tap("EDIT"); const edit = M.describe(st(), t);
const srcs = []; for (let i = 0; i < 20; i++) turn(1, -1); for (let i = 0; i < 20; i++) { const s = t(M.T.src, 0); if (srcs.includes(s)) break; srcs.push(s); turn(1, 1); }
const esc = (s) => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
const pages = list(M.T.page), par = Array.from({ length: 36 }, (_, i) => t(M.T.pname, i)), kinds = list(M.T.kind), groups = list(M.T.group), spaces = list(M.T.space), shapes = list(M.T.shape);

// the panel, drawn as a plan: every control in its place, the widths changed to make room for the words
const T = (x, y, s, c, z = 9.4, a = "middle") => `<text x="${x}" y="${y}" class="${c}" font-size="${z}" text-anchor="${a}">${esc(s)}</text>`;
let g = `<rect x="1" y="1" width="998" height="392" rx="20" class="body"/>`;
const jobs = (x, y, p, q, w) => T(x, y, p, "p") + (q ? `<rect x="${x - w / 2}" y="${y + 4}" width="${w}" height="13" rx="3" class="eb"/>` + T(x, y + 13.6, q, "e") : "");
const knob = (x, y, n, p, q, w = 92) => { g += T(x, y - 24, n, "n", 10.5) + `<circle cx="${x}" cy="${y}" r="17" class="c"/><path d="M${x} ${y - 14}v8" class="l"/>` + jobs(x, y + 29, p, q, w); };
knob(62, 42, "MASTER", "VOLUME"); knob(166, 42, "SELECT", play.K.SELECT.f, edit.K.SELECT.f);
knob(62, 138, "PRESETS", play.K.PRESETS.f, edit.K.PRESETS.f); knob(166, 138, "ALGORITHM", play.K.ALGORITHM.f, edit.K.ALGORITHM.f);
for (let i = 1; i < 5; i++) knob(462 + (i - 1) * 150, 42, "KNOB " + i, play.K["KNOB" + i].f, "SETTING " + i);
const btn = (x, y, w, n, lab = n) => { g += `<rect x="${x}" y="${y}" width="${w}" height="47" rx="7" class="c"/>` + T(x + w / 2, y + 14, lab, "n", 11.5) + jobs(x + w / 2, y + 26, play.B[n].f, edit.B[n].f, w - 8); };
btn(14, 208, 96, "OCT-"); btn(118, 208, 96, "OCT+");
["FX", "SEL", "ENV", "LFO", "EDIT", "GLO"].forEach((n, i) => btn(394 + i * 100, 104, 94, n)); ["HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"].forEach((n, i) => btn(394 + i * 100, 157, 94, n, n === "PLAY" ? "PLAY STOP" : n));
g += `<rect x="236" y="22" width="138" height="182" rx="10" class="scr"/>` + T(305, 58, "GAME SFX", "p", 21) + T(305, 82, "PLAY", "p", 11) + T(305, 96, "plain text: playing sounds", "s", 9) + `<rect x="259" y="112" width="92" height="15" rx="3" class="eb"/>` + T(305, 123, "EDITOR", "e", 11) + T(305, 141, "tinted: after pressing EDIT", "s", 9) + T(305, 168, "SEQUENCER, DRAW, KEEP:", "s", 9) + T(305, 180, "the boxes below", "s", 9);
const px = 976 / 16, after = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14];
after.forEach((a, k) => { const x = 12 + (a + 1) * px; g += `<rect x="${x - 23}" y="266" width="46" height="40" rx="10" class="b"/>` + T(x, 282, M.NOTE[M.BLACKS[k] % 12], "w", 10.5) + (k < 8 ? T(x, 297, "TRACK " + (k + 1), "w", 9) : ""); });
for (let i = 0; i < 16; i++) { const x = 12 + i * px + px / 2; g += `<rect x="${x - 27}" y="312" width="54" height="70" rx="12" class="c"/>` + T(x, 334, i + 1, "n", 17) + T(x, 350, M.NOTE[M.WHITES[i] % 12], "p", 10.5) + (i === 4 ? T(x, 366, "AS MADE", "e", 9) : ""); }
g += T(500, 252, "White keys: sounds, sequencer steps or save slots 1 to 16. In the editor, every key plays your sound at its pitch.", "s", 10);

const rows = (a) => a.map(([k, v]) => `<tr><th>${k}</th><td>${v}</td></tr>`).join(""), box = (h, a) => `<section><h2>${h}</h2><table class="r">${rows(a)}</table></section>`;
const css = `@font-face{font-family:B;font-weight:400;src:url(data:font/woff2;base64,${b64("dist/fonts/Barlow-400.woff2")})}@font-face{font-family:BC;font-weight:600;src:url(data:font/woff2;base64,${b64("dist/fonts/BarlowSemiCondensed-600.woff2")})}@font-face{font-family:BC;font-weight:700;src:url(data:font/woff2;base64,${b64("dist/fonts/BarlowSemiCondensed-700.woff2")})}
@page{size:letter landscape;margin:0}*{box-sizing:border-box;-webkit-print-color-adjust:exact;print-color-adjust:exact}body{margin:0;background:#ccd0d2;color:#15191b;font:400 9.2pt/1.24 B,Arial,sans-serif}
.page{width:10.9in;height:8.1in;margin:.2in auto;padding:.28in .4in .2in;background:#fff;position:relative;overflow:hidden}
@media print{body{background:#fff}.page{margin:0 auto;break-after:page}.page:last-of-type{break-after:auto}.bar{display:none}}
.bar{text-align:center;padding:12px 0 0}.bar button{font:600 15px B,Arial;padding:8px 20px;border:0;border-radius:6px;background:#a63a12;color:#fff;cursor:pointer}
header{display:flex;align-items:baseline;gap:12pt;border-bottom:2pt solid #15191b;margin-bottom:6pt;padding-bottom:2pt}h1{font:700 19pt/1 BC,Arial;margin:0}header span{color:#4a5357}header i{margin-left:auto;font-style:normal;color:#4a5357}
h2{font:700 9.4pt/1 BC,Arial;letter-spacing:.03em;margin:0 0 2pt;padding:2.4pt 4pt;background:#15191b;color:#fff}
svg{display:block;width:100%}svg text{font-family:BC,Arial;font-weight:600}.body{fill:#f3f4f4;stroke:#15191b;stroke-width:1.5}.c{fill:#fff;stroke:#50595d;stroke-width:1.2}.l{stroke:#15191b;stroke-width:2.5}.b{fill:#50595d}.scr{fill:#fff;stroke:#15191b;stroke-width:2}.n{font-weight:700!important;fill:#000}.p{fill:#15191b}.s{fill:#4a5357;font-weight:400!important;font-family:B,Arial!important}.w{fill:#fff}.eb{fill:#fbdccd}.e{fill:#8a2d0b}
table{border-collapse:collapse;width:100%}th{text-align:left;font:600 9.2pt/1.2 BC,Arial;white-space:nowrap}td,th{padding:2.05pt 4pt;vertical-align:top;border-bottom:.5pt solid #c3c9cb}
.cols{display:grid;grid-template-columns:4.55in 1fr 1.02fr;gap:9pt;margin-top:7pt}.ed td{font:600 9.2pt/1.2 BC,Arial}.ed thead th{background:#e9ebec}.cols section+section{margin-top:6pt}p{margin:3pt 0 0}
.m{table-layout:fixed}.m td,.m th{border:.5pt solid #a9b1b4;text-align:center;vertical-align:middle;padding:0 1pt;height:18.9pt;font:600 6.9pt/1.02 BC,Arial;overflow-wrap:normal}.m th:first-child{width:.93in;text-align:left;padding-left:3pt;white-space:normal;font-weight:700;font-size:7.8pt}.m thead th{background:#15191b;color:#fff;font-size:9pt;height:14pt}.m tbody tr:nth-child(even){background:#f0f2f2}.m .u td{height:23pt;background:#fff}
.low{display:grid;grid-template-columns:1fr 1fr 1.08fr;gap:9pt;margin-top:6pt}.low p{margin:1.5pt 0 0;font-size:8.4pt;line-height:1.2}b{font-family:BC,Arial;font-weight:700}`;
const head = (s) => `<header><h1>GAME SFX</h1><span>${s}</span><i>M-VAVE FM-1 cheat sheet</i></header>`, L = (a) => esc(a.join(", ").toLowerCase()).replace("emp,", "EMP,");
const html = `<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>GAME SFX cheat sheet</title><style>${css}</style></head><body>
<div class="bar"><button onclick="print()">Print</button></div>
<div class="page">${head("Sound effects for video games: the controls")}<svg viewBox="0 0 1000 394" role="img" aria-label="The FM-1's panel with each control's job">${g}</svg>
<div class="cols"><section class="ed"><h2>EDITOR PAGES: SELECT TURNS THE PAGE</h2><table><thead><tr><th>Page</th><th>KNOB 1</th><th>KNOB 2</th><th>KNOB 3</th><th>KNOB 4</th></tr></thead><tbody>${pages.map((p, i) => `<tr><th>${p}</th>${par.slice(i * 4, i * 4 + 4).map((x) => `<td>${esc(x)}</td>`).join("")}</tr>`).join("")}</tbody></table><p>A sound is 3 layers. PRESETS picks the layer, ALGORITHM its source, REC turns it off and on.</p></section>
<div>${box("SEQUENCER (TAP SEQ)", [["White keys", "Steps 1 to 16, on or off"], ["Black keys, OCT", "The track, 1 to 8"], ["PRESETS, SELECT", "The track's bank, its sound"], ["KNOB 1 / 2", "Tempo / swing"], ["KNOB 3", "The track's level"], ["PLAY / REC", "Start, stop / clear the track"], ["SEQ", "Leave; the loop plays on"]])}
${box("KEEP A SOUND", [["SAVE", "In the editor: shows 16 slots"], ["SAVE again", "Keeps it in the marked slot"], ["A white key", "Keeps it there instead"], ["OCT- / OCT+", "User bank A / B"]])}</div>
<div>${box("DRAW THE WAVE (EDIT, THEN ENV)", [["SELECT", "The point, 1 to 32"], ["KNOB 1", "Its height"], ["KNOB 2", "Left smooth, right fold"], ["KNOB 3 / 4", "Ready-made shape / slide"], ["ENV", "Back to the editor"]])}
${box("MAKE ONE FAST", [["1", "EDIT, then GLO: group, SEL: kind"], ["2", "FX for a new one, until one is close"], ["3", "LFO to mutate, OCT- to go back"], ["4", "SAVE, then SAVE again"], ["5", "EDIT to leave: it asks if unsaved"]])}</div></div></div>
<div class="page">${head("Every sound: the bank down the side, the white key along the top")}
<table class="m"><thead><tr><th>PRESETS / OCT</th>${M.WHITES.map((w, i) => `<th>${i + 1} ${M.NOTE[w % 12]}</th>`).join("")}</tr></thead><tbody>${banks.map(([n, s]) => `<tr${/^USER/.test(n) ? ' class="u"' : ""}><th>${esc(n)}</th>${s.map((x) => `<td>${esc(x)}</td>`).join("")}</tr>`).join("")}</tbody></table>
<div class="low"><section><h2>KINDS FOR FX TO MAKE (GLO, SEL)</h2>${groups.map((n, i) => `<p><b>${n}</b> ${L(kinds.slice(i * 8, i * 8 + 8))}</p>`).join("")}</section>
<section><h2>CHOICES</h2><p><b>SPACE</b> ${L(spaces)}</p><p><b>SOURCE</b> ${esc(srcs.join(", ").toLowerCase().replace("fm", "FM"))}</p><p><b>WAVE SHAPE</b> ${L(shapes)}</p></section>
<section><h2>GOOD TO KNOW</h2><p>A <b>black key</b> plays a bigger version of the sound to its left. <b>SELECT</b> spreads one sound over all the keys.</p><p><b>Hold SEQ</b> 1 second: film slate. <b>SAVE</b> while playing stores everything for next time.</p><p><b>Switching on:</b> hold REC for download mode (recovery), or OCT- and OCT+ to set up the buttons and knobs again.</p></section></div></div></body></html>`;
fs.writeFileSync(F("dist/cheatsheet.html"), html); console.log(`cheat    ${banks.length} banks, ${banks.flatMap((b) => b[1]).filter(Boolean).length} sounds, ${pages.length} pages, ${srcs.length} sources, ${html.length} B`);
