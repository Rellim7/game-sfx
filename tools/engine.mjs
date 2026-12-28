// SPDX-License-Identifier: MIT
// The studio's engine in Node, for the tools and the tests.
import fs from "node:fs";
export const LOUD = -23.5;   // the factory sounds' loudness, dB: goes with MAKEUP in app/sfx.c
export async function engine(path) {
  const stub = new Proxy({}, { get: (t, k) => k === "fd_prestat_get" ? () => 8 : () => 0 });
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(path), { wasi_snapshot_preview1: stub, env: stub });
  const e = instance.exports; e._initialize?.(); e.st_init();
  const str = (p) => { const m = new Uint8Array(e.memory.buffer); let s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
  const render = (o = {}) => {
    const n = e.st_render(o.seed ?? 1, o.hold ?? 1, o.max ?? 8, o.semi ?? 0, o.vary ?? 0, o.space ?? 0, o.dist ?? 0, o.len ?? 10, o.trim ?? 1);
    return new Float32Array(e.memory.buffer, e.st_buf(), n * 2);
  };
  return { e, str, render };
}
// loudness where it sounds: the RMS of the 23 ms windows within 30 dB of the loudest
export function loud(x) {
  const W = 1024 * 2, r = []; let pk = 0, bad = 0;
  for (let i = 0; i < x.length; i += W) { let s = 0, n = 0; for (let k = i; k < Math.min(i + W, x.length); k++, n++) { const v = x[k]; if (!Number.isFinite(v)) bad++; s += v * v; pk = Math.max(pk, Math.abs(v)); } r.push(s / n); }
  const m = Math.max(0, ...r), a = r.filter((v) => v > m * 1e-3), rms = Math.sqrt(a.reduce((p, v) => p + v, 0) / (a.length || 1));
  return { rms, db: 20 * Math.log10(rms + 1e-9), pk, bad, secs: x.length / 88200 };
}
