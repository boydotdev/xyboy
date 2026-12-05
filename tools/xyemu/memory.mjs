// Sparse little-endian memory for xyemu: a few named RAM regions; anything else faults.
import { EmuError } from './cpu.mjs';

export class Memory {
  constructor() {
    this.regions = [];
    this.last = null;
    this.onWrite = null; // optional (addr, size) hook, e.g. to flag writes into code
  }
  map(name, base, size, { readonly = false } = {}) {
    const u8 = new Uint8Array(size);
    const region = { name, base, end: base + size, u8, dv: new DataView(u8.buffer), readonly };
    for (const r of this.regions)
      if (base < r.end && r.base < region.end) throw new Error(`region ${name} overlaps ${r.name}`);
    this.regions.push(region);
    return region;
  }
  region(name) { return this.regions.find((r) => r.name === name); }
  find(addr, size) {
    addr >>>= 0;
    const l = this.last;
    if (l && addr >= l.base && addr + size <= l.end) return l;
    for (const r of this.regions)
      if (addr >= r.base && addr + size <= r.end) { this.last = r; return r; }
    throw new EmuError(`unmapped ${size}-byte access at 0x${addr.toString(16)}`);
  }
  read8(a) { const r = this.find(a, 1); return r.u8[(a >>> 0) - r.base]; }
  read16(a) { const r = this.find(a, 2); return r.dv.getUint16((a >>> 0) - r.base, true); }
  read32(a) { const r = this.find(a, 4); return r.dv.getUint32((a >>> 0) - r.base, true); }
  fetch16(a) { return this.read16(a); }
  w(r, a) {
    if (r.readonly) throw new EmuError(`write to read-only ${r.name} at 0x${(a >>> 0).toString(16)}`);
    return (a >>> 0) - r.base;
  }
  write8(a, v) { const r = this.find(a, 1); r.u8[this.w(r, a)] = v; }
  write16(a, v) { const r = this.find(a, 2); r.dv.setUint16(this.w(r, a), v & 0xffff, true); }
  write32(a, v) { const r = this.find(a, 4); r.dv.setUint32(this.w(r, a), v >>> 0, true); }
  bytes(a, n) { const r = this.find(a, n); const o = (a >>> 0) - r.base; return r.u8.subarray(o, o + n); }
  setBytes(a, data) { const r = this.find(a, data.length); r.u8.set(data, (a >>> 0) - r.base); }
  int32s(a, n) { const b = this.bytes(a, n * 4); return new Int32Array(b.buffer.slice(b.byteOffset, b.byteOffset + n * 4)); }
}
