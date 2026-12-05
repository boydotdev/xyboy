// L1 cache model for the BF707 as the stock OS configures it (cplb_init 0x11a0ba84, ctrl 0x3b):
// I-cache 16 KiB 4-way 32-byte lines (LRU) over cacheable L2/DDR; D-cache bank A only,
// 16 KiB 2-way 32-byte lines, write-back, read-allocate. L1 SRAM and MMRs are uncached.
// Counts line fills by source region; penalties are parameters (no device measurements).
export const region = (a) => (a >= 0x80000000 && a < 0x90000000 ? 'ddr' : a >= 0x08000000 && a < 0x08100000 ? 'l2' : a >= 0x04000000 && a < 0x04080000 ? 'rom' : 'l1');
export class Cache {
  constructor(bytes, ways, line = 32) { this.ways = ways; this.sets = bytes / line / ways; this.shift = Math.log2(line); this.tag = new Int32Array(this.sets * ways).fill(-1); this.age = new Uint32Array(this.sets * ways); this.dirty = new Uint8Array(this.sets * ways); this.t = 0; }
  // returns 0 hit, 1 miss (filled), 2 miss with dirty victim
  access(a, write, allocate = true) {
    const ln = a >>> this.shift, set = ln % this.sets, base = set * this.ways; this.t++;
    for (let w = 0; w < this.ways; w++) if (this.tag[base + w] === (ln | 0)) { this.age[base + w] = this.t; if (write) this.dirty[base + w] = 1; return 0; }
    if (!allocate) return 1;
    let v = base; for (let w = 1; w < this.ways; w++) if (this.age[base + w] < this.age[v]) v = base + w;
    const r = this.dirty[v] ? 2 : 1; this.tag[v] = ln | 0; this.age[v] = this.t; this.dirty[v] = write ? 1 : 0; return r;
  }
}
export function attachCaches(m, fnOf) {
  const ic = new Cache(16384, 4), dc = new Cache(16384, 2);
  const st = { i: { l2: 0, ddr: 0, rom: 0 }, d: { l2: 0, ddr: 0 }, dw: { l2: 0, ddr: 0 }, wb: 0, byFn: new Map(), on: true };
  let lastLine = -1;
  const miss = (kind, reg, pc) => { st[kind][reg]++; if (fnOf) { const f = fnOf(pc); const e = st.byFn.get(f) || { i: 0, d: 0 }; e[kind === 'i' ? 'i' : 'd']++; st.byFn.set(f, e); } };
  m.cpu.onFetch = (pc, len) => {
    if (!st.on) return;
    const r = region(pc); if (r === 'l1') return;
    for (let ln = pc >>> 5; ln <= (pc + len - 1) >>> 5; ln++) { if (ln === lastLine) continue; lastLine = ln; if (ic.access(ln << 5, false)) miss('i', r, pc); }
  };
  const bus = m.bus;
  const wrapR = (k) => { const o = bus[k].bind(bus); bus[k] = (a) => { if (st.on) { const r = region(a >>> 0); if (r === 'l2' || r === 'ddr') { const x = dc.access(a >>> 0, false); if (x) { miss('d', r, m.cpu.curPc); if (x === 2) st.wb++; } } } return o(a); }; };
  const wrapW = (k) => { const o = bus[k].bind(bus); bus[k] = (a, v) => { if (st.on) { const r = region(a >>> 0); if (r === 'l2' || r === 'ddr') { const x = dc.access(a >>> 0, true, false); if (x) st.dw[r]++; } } return o(a, v); }; };
  for (const k of ['read8', 'read16', 'read32']) wrapR(k);
  for (const k of ['write8', 'write16', 'write32']) wrapW(k);
  return st;
}
