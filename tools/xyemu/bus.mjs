// BF70x system bus for full-OS emulation (xyemu boot).
//
// Memory map (ADSP-BF70x): L1 SRAM 0x11800000.. (data A/B, instruction, scratch), L2 SRAM
// 0x08000000 (256 KiB), boot ROM 0x04000000, DDR 0x80000000 (256 MiB), core MMRs 0x1FC00000..
// 0x1FFFFFFF (Blackfin+ moved them from 0xFFE00000), system MMRs 0x20000000..0x3FFFFFFF.
//
// L2 is the OP-XY's 256 KiB, 0x08000000..0x0803FFFF (a BF702/BF703-sized part, not the 1 MiB of a
// BF706/BF707): the stock CPLB tables map L2 as one 256 KiB page (PSIZE 4), the OS's own address
// check (0x8c0433c8) admits exactly that range, its loader's last L2 block ends at 0x0803FFF8, and
// nothing in the image addresses L2 above it. Task 2754: a perf pack
// that the emulator ran in a modelled 1 MiB copied code to 0x08040000, and the OP-XY did not boot.
// Any access above 0x0803FFFF therefore faults as unmapped, except the harnesses' scratch
// (SCRATCH: call sentinel, private stack, output buffers), memory only the emulator has.
//
// MMR accesses go to registered device handlers by address. An access no device claims is
// *logged* (address, size, direction, value, PC, count) and served from a plain register file,
// so writes read back. This log is the map of what the OS still needs modelled.
import { EmuError } from './cpu.mjs';

const hex = (v) => '0x' + (v >>> 0).toString(16).padStart(8, '0');

export const L2_END = 0x08040000;                     // device L2 SRAM is 0x08000000..L2_END
export const SCRATCH = [0x0807f000, 0x08100000];      // emulator-only harness memory, not on the device

class Ram {
  constructor(name, base, size) {
    this.name = name; this.base = base >>> 0; this.size = size; this.end = this.base + size;
    this.u8 = new Uint8Array(size); this.dv = new DataView(this.u8.buffer);
  }
}

export class Bus {
  constructor() {
    this.ddr = new Ram('DDR', 0x80000000, 256 << 20);
    this.l1 = new Ram('L1', 0x11800000, 4 << 20);      // 0x11800000..0x11BFFFFF (A, B, I, scratch)
    this.l2 = new Ram('L2', 0x08000000, L2_END - 0x08000000);
    this.scratch = new Ram('harness scratch', SCRATCH[0], SCRATCH[1] - SCRATCH[0]);
    this.rams = [this.ddr, this.l1, this.l2, this.scratch]; // the L2 boot ROM (0x04000000) is emulated by rom.mjs
    this.devices = [];          // {base, end, name, read(addr, size, bus), write(addr, size, v, bus)}
    this.devCache = new Map();  // 1 KiB page -> device | null
    this.regs = new Map();      // unclaimed MMR backing store
    this.unmodelled = new Map(); // key -> {addr, size, dir, count, firstPc, lastValue}
    this.pc = () => 0;          // set by the system: current PC for logs
    this.onUnmodelled = null;   // optional (entry) => void, on first touch
    this.codeWrite = null;      // (addr) => void: decode-cache invalidation hook
    this.codePages = new Uint8Array(1 << 20); // 4 KiB pages holding decoded code
    this.faults = [];
  }

  attach(dev) { this.devices.push(dev); this.devCache.clear(); return dev; }

  ram(a) {
    if (a >= 0x80000000 && a < 0x90000000) return this.ddr;
    if (a >= 0x11800000 && a < 0x11c00000) return this.l1;
    if (a >= 0x08000000 && a < L2_END) return this.l2;
    if (a >= SCRATCH[0] && a < SCRATCH[1]) return this.scratch;
    return null;
  }

  device(a) {
    const page = a >>> 10;
    let d = this.devCache.get(page);
    if (d === undefined) {
      d = null;
      for (const x of this.devices) if (a >= x.base && a < x.end) { d = x; break; }
      // Pages can be shared by several small devices: only cache when one device spans the page.
      const pb = page << 10 >>> 0, pe = pb + 1024;
      if (d && d.base <= pb && d.end >= pe) this.devCache.set(page, d);
      else if (!this.devices.some((x) => x.base < pe && pb < x.end)) this.devCache.set(page, null);
    }
    return d;
  }

  mmrRead(a, size) {
    const d = this.device(a);
    if (d) return d.read(a, size, this) >>> 0;
    if (!this.isMmr(a)) throw new EmuError(`unmapped ${size}-byte read at ${hex(a)}`);
    const v = this.regs.get(a) ?? 0;
    this.note(a, size, 'R', v);
    return v;
  }
  mmrWrite(a, size, v) {
    const d = this.device(a);
    if (d) { d.write(a, size, v >>> 0, this); return; }
    if (!this.isMmr(a)) throw new EmuError(`unmapped ${size}-byte write at ${hex(a)} = ${hex(v)}`);
    this.regs.set(a, v >>> 0);
    this.note(a, size, 'W', v);
  }
  isMmr(a) { return (a >= 0x1fc00000 && a < 0x40000000); }
  note(a, size, dir, v) {
    const key = a * 4 + (dir === 'W' ? 1 : 0);
    let e = this.unmodelled.get(key);
    if (!e) {
      e = { addr: a, size, dir, count: 0, firstPc: this.pc(), lastValue: 0, values: new Set() };
      this.unmodelled.set(key, e);
      if (this.onUnmodelled) this.onUnmodelled(e);
    }
    e.count++; e.lastValue = v >>> 0;
    if (e.values.size < 8) e.values.add(v >>> 0);
  }

  read8(a) { a >>>= 0; const r = this.ram(a); return r ? r.u8[a - r.base] : this.mmrRead(a, 1) & 0xff; }
  read16(a) { a >>>= 0; const r = this.ram(a); return r ? r.dv.getUint16(a - r.base, true) : this.mmrRead(a, 2) & 0xffff; }
  read32(a) { a >>>= 0; const r = this.ram(a); return r ? r.dv.getUint32(a - r.base, true) : this.mmrRead(a, 4); }
  fetch16(a) {
    a >>>= 0; const r = this.ram(a);
    if (!r) throw new EmuError(`unmapped instruction fetch at ${hex(a)}`);
    return r.dv.getUint16(a - r.base, true);
  }
  write8(a, v) { a >>>= 0; const r = this.ram(a); if (!r) return this.mmrWrite(a, 1, v & 0xff); if (this.codePages[a >>> 12]) this.codeWrite(a); r.u8[a - r.base] = v; }
  write16(a, v) { a >>>= 0; const r = this.ram(a); if (!r) return this.mmrWrite(a, 2, v & 0xffff); if (this.codePages[a >>> 12]) this.codeWrite(a); r.dv.setUint16(a - r.base, v & 0xffff, true); }
  write32(a, v) { a >>>= 0; const r = this.ram(a); if (!r) return this.mmrWrite(a, 4, v); if (this.codePages[a >>> 12]) this.codeWrite(a); r.dv.setUint32(a - r.base, v >>> 0, true); }
  bytes(a, n) { a >>>= 0; const r = this.ram(a); if (!r || a + n > r.end) throw new EmuError(`bytes: ${hex(a)}+${n} not RAM`); return r.u8.subarray(a - r.base, a - r.base + n); }
  setBytes(a, data) { this.bytes(a, data.length).set(data); }
  cstring(a, max = 256) {
    let s = '';
    for (let i = 0; i < max; i++) { const c = this.read8(a + i); if (!c) break; s += String.fromCharCode(c); }
    return s;
  }

  report(limit = 200) {
    const rows = [...this.unmodelled.values()].sort((x, y) => x.addr - y.addr || (x.dir < y.dir ? -1 : 1));
    return rows.slice(0, limit).map((e) => `${hex(e.addr)} ${(this.nameOf && this.nameOf(e.addr)) || '?'} ${e.dir}${e.size * 8} x${e.count} first@${hex(e.firstPc)} vals=${[...e.values].map(hex).join(',')}`);
  }
}

// A simple register-file device: named registers with optional read/write hooks.
export class RegDevice {
  constructor(name, base, size) { this.name = name; this.base = base >>> 0; this.end = this.base + size; this.r = new Map(); this.hooksR = new Map(); this.hooksW = new Map(); }
  onRead(off, fn) { this.hooksR.set(off, fn); return this; }
  onWrite(off, fn) { this.hooksW.set(off, fn); return this; }
  read(a, size) { const off = a - this.base, h = this.hooksR.get(off); return h ? h(off, size) : (this.r.get(off) ?? 0); }
  write(a, size, v) { const off = a - this.base, h = this.hooksW.get(off); if (h) h(v, off, size); else this.r.set(off, v); }
  get(off) { return this.r.get(off) ?? 0; }
  set(off, v) { this.r.set(off, v >>> 0); }
}
