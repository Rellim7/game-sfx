// SPDX-License-Identifier: MIT
// node tests/install.mjs: dist/install.html's own code and package against a simulated FM-1 (fake-fm1.js)
import fs from "fs"; import os from "os"; import path from "path"; import { pathToFileURL } from "url";
import { fakeFm1 } from "./fake-fm1.js";
const root = path.join(import.meta.dirname, ".."), html = fs.readFileSync(path.join(root, "dist/install.html"), "utf8");
const a = html.indexOf('<script type="module">') + 22, lib = html.slice(a, html.indexOf("\nconst $ =", a));
const tmp = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "inst-")), "lib.mjs");
fs.writeFileSync(tmp, lib + "\nexport { Updater, logicalImage, productOf, checkUfw, ufwEntries, pack7, unpack7, parseFrame, sectorTable, hasLoader };");
const L = await import(pathToFileURL(tmp));
const meta = JSON.parse(html.match(/^const meta = (.*);$/m)[1]);
const raw = new Uint8Array(Buffer.from(meta.pkg.split(",")[1], "base64")), file = fs.readFileSync(path.join(root, "dist/firmware/game-sfx.fwsc"));
let fails = 0; const check = (ok, m) => { console.log(`${ok ? "ok  " : "FAIL"} ${m}`); if (!ok) fails++; };
check(Buffer.compare(Buffer.from(raw), file) === 0, "the page holds game-sfx.fwsc, byte for byte");
const image = L.logicalImage(raw), product = L.productOf(raw), ent = L.ufwEntries(image);
let good = true; try { L.checkUfw(image); } catch (e) { good = false; }
check(good && product === meta.product && L.hasLoader(image), `package checks, ${product}, with its update loader`);
const same = (f) => Buffer.compare(Buffer.from(f.subarray(0x4000, ent[0].len)), Buffer.from(image.subarray(ent[0].off + 0x4000, ent[0].off + ent[0].len))) === 0;
const go = async (opt, classic) => { const S = fakeFm1({ product, L, ...opt }), up = new L.Updater(S.access); up.classic = !!classic; up.pause = 0;
  let r, e; try { r = await up.install(image, product, () => {}); } catch (x) { e = x.code || String(x); } return { S, up, r, e }; };
await Promise.all([
  (async () => { for (const running of ["FM-1_016", "FM-1_6010000"]) { const { S, r, e } = await go({ running });
    check(r === product && same(S.flash) && S.fast && !S.bad.length, `from ${running}: installed, app area matches (${S.sectors} sectors) ${e || ""}${S.bad}`); } })(),
  (async () => { const { S, r, e } = await go({}, true); check(r === product && same(S.flash) && !S.bad.length, `classic 512-byte install ${e || ""}${S.bad}`); })(),
  (async () => { const { S, up, e } = await go({ cutAt: 30 }); const part = S.sectors; S.replug();
    const ok = await up.resume(image, () => {}, product);
    check(e === "lost" && ok && same(S.flash) && part === 30, `unplugged after ${part} sectors: says ${e}, resumes and finishes`); })(),
  (async () => { const { S, e } = await go({ running: "FM-1_8000014" }); check(e === "open" && S.reads === 0, `M-VAVE's Open firmware: ${e}, nothing sent`); })(),
]);
process.exit(fails ? 1 : 0);
