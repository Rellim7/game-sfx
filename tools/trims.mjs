// SPDX-License-Identifier: MIT
// node tools/trims.mjs studio.wasm: each factory sound's gain (app/trims.c), so all come out about as loud. The limiter
// bends the scale, so each gain is found in a few rounds.
import fs from "node:fs"; import { engine, loud, LOUD } from "./engine.mjs";
const { e, str, render } = await engine(process.argv[2]); const T = LOUD, out = [], odd = [];
for (let b = 0; b < e.st_nbank(); b++) { const row = [];
  for (let i = 0; i < 16; i++) { e.st_load(b, i); let g = 1, m;
    for (let k = 0; k < 5; k++) { m = loud(render({ trim: g, hold: .8, max: 3 })); if (Math.abs(m.db - T) < .4) break; g = Math.min(8, Math.max(.02, g * 10 ** ((T - m.db) / 20))); }
    row.push(g.toFixed(3) + "f"); if (Math.abs(m.db - T) > 3 || m.bad) odd.push(`${str(e.st_snd_name(b, i))} ${m.db.toFixed(1)} dB trim ${g.toFixed(2)}${m.bad ? " NOT A NUMBER" : ""}`); }
  out.push("    {" + row.join(", ") + "},"); }
fs.writeFileSync(new URL("../app/trims.c", import.meta.url), `/* SPDX-License-Identifier: MIT\n * Made by tools/trims.mjs: each sound's gain, so all of them come out about as loud. */\n#include "sfx.h"\nconst float SND_TRIM[NBANK][NSND] = {\n${out.join("\n")}\n};\n`);
console.log(`trims: ${out.length * 16} sounds; off target:`, odd);
