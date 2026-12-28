// SPDX-License-Identifier: MIT
// A simulated FM-1 on a fake Web MIDI: a running firmware that reads the package's header and update loader, then that loader
// (table, changed 4 KiB sectors, or the classic 512-byte reads), then the new firmware. It follows fm1-base's protocol as
// web/fm1ota.js describes it; it is not the FM-1's own code.
export function fakeFm1({ running = "FM-1_016", product, L, cutAt = 0 }) {
  const HS = "240,0,50,69,0,0,0,64,127,247", FULL = "240,0,50,69,8,0,0,64,0,126,1,247", UP = "240,34,36,53,127,247";
  const S = { mode: "app", id: running, flash: new Uint8Array(0x100000).fill(0xFF), staged: null, reads: 0, sectors: 0, fast: false, bad: [] };
  const mk = (name) => {
    const p = { name };
    p.input = { name, state: "disconnected", open: async () => {}, onmidimessage: null };
    p.output = { name, state: "disconnected", open: async () => {}, send: (b) => { if (p.output.state !== "connected") throw new Error("gone"); rx(p, Array.from(b)); } };
    return p;
  };
  const A = mk("FM-1"), B = mk("Felucca Update");
  const on = (p) => { p.input.state = p.output.state = "connected"; }, off = (p) => { p.input.state = p.output.state = "disconnected"; };
  const tx = (p, d) => setTimeout(() => p.input.onmidimessage && p.input.onmidimessage({ data: Uint8Array.from(d), target: p.input }), 0);
  const frame = (cmd, body) => { let s = 0; body.forEach((b) => s += b); return [0xF0, ...L.pack7([0, 0x59, cmd, body.length & 255, body.length >> 8, 0, ...body, ~s & 255]), 0xF7]; };
  const ident = (t) => [0xF0, ...L.pack7([0, 0x59, 0x11, 0, 0, 0, ...[...t].map((c) => c.charCodeAt(0)), ...new Array(28 - t.length).fill(0)]), 0xF7];
  let want = null;
  const read = (p, addr, len) => new Promise((r) => {
    S.reads++;
    want = { addr, len, r };
    const b = [0, 0x59, 0x30, 8, 0, 0, 0, addr & 255, addr >>> 8 & 255, addr >>> 16 & 255, addr >>> 24 & 255, len & 255, len >> 8, 0];
    let s = 0; for (let i = 6; i < 14; i++) s += b[i];
    tx(p, [0xF0, ...L.pack7([...b, ~s & 255]), 0xF7]);
  });
  function rx(p, d) {
    const j = d.join();
    if (j === HS) return tx(p, ident(S.mode === "app" ? S.id.replace(/^([^_]+_\d{3})\d*$/, "$1") : "ota-FM-1_478"));
    if (j === FULL) return S.mode === "app" && tx(p, ident(S.id));
    if (j === UP) return void (S.mode === "app" ? stage(p) : write(p)).catch((e) => S.bad.push(String(e)));
    const f = L.parseFrame(d);
    if (f && f.cmd === 0x31 && S.mode === "ota") { S.fast = true; return tx(p, frame(0x31, [1, 0, 16])); }
    if (!want) return;
    const u = L.unpack7(d.slice(1, -1)), n = u[11] | u[12] << 8, addr = (u[7] | u[8] << 8 | u[9] << 16 | u[10] << 24) >>> 0;
    let s = 0; for (let i = 6; i < 15 + n; i++) s += u[i];
    if (u[2] !== 0x30 || addr !== want.addr || (s & 255) !== 255) S.bad.push(`answer to ${want.addr.toString(16)}`);
    const w = want; want = null; w.r(Uint8Array.from(u.slice(14, 14 + n)));
  }
  const all = async (p, off, len, step) => { const o = new Uint8Array(len); for (let a = 0; a < len; a += step) o.set(await read(p, off + a, Math.min(step, len - a)), a); return o; };
  let head;
  async function stage(p) {                     // the running firmware: header, then the update loader
    head = new Uint8Array(0x400); head.set(await all(p, 0, 0x400, 512));
    S.ent = L.ufwEntries(head);
    S.staged = await all(p, S.ent[100].off, S.ent[100].len, 512);
    await read(p, 0xE0000000, 8);
    setTimeout(() => { off(A); S.mode = "ota"; setTimeout(() => on(B), 300); }, 50);
  }
  async function write(p) {
    const { off: fo, len } = S.ent[0], n = Math.ceil((len - 0x4000) / 4096);
    if (S.fast) {
      const lo = fo + 0x4000, t = new Uint8Array(n * 6);
      t.set(await all(p, 0xD0000000 + lo, n * 6, 4092));
      for (let k = 0; k < n; k++) {
        const cur = L.sectorTable(S.flash, 0x4000 + k * 4096, 1);
        if (cur.every((v, i) => v === t[k * 6 + i])) continue;
        S.flash.set(await read(p, lo + k * 4096, 4096), 0x4000 + k * 4096); S.sectors++;
        if (cutAt && S.sectors === cutAt) { cutAt = 0; S.fast = false; off(B); return; }
      }
    } else S.flash.set(await all(p, fo + 0x4000, len - 0x4000, 512), 0x4000);
    await read(p, 0xF0000000, 8);
    setTimeout(() => { off(B); S.mode = "app"; S.id = product; setTimeout(() => on(A), 300); }, 50);
  }
  on(A);
  S.replug = () => on(B);
  S.access = { inputs: new Map([["a", A.input], ["b", B.input]]), outputs: new Map([["a", A.output], ["b", B.output]]) };
  return S;
}
