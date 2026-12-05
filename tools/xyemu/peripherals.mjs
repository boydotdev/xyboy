// Minimal BF707 peripheral models for `xyemu boot`: just enough for the OS to proceed.
// Register names come from bf70x-mmr.json; anything not modelled here lands in Bus.unmodelled.
import { readFileSync } from 'node:fs';
import { RegDevice } from './bus.mjs';

const table = JSON.parse(readFileSync(new URL('./bf70x-mmr.json', import.meta.url))).regs;
export const mmrName = (a) => {
  const e = table[(a >>> 0).toString(16).padStart(8, '0')];
  if (e) return e[0];
  const b = (a & ~3) >>> 0, f = table[b.toString(16).padStart(8, '0')];
  return f ? f[0] + '+' + (a - b) : null;
};

// CGU0: the PLL is always locked and aligned (STAT = PLLEN | PLOCK), dividers read back.
export function cgu(bus) {
  const d = new RegDevice('CGU0', 0x20002000, 0x100);
  d.onRead(0x08, () => 0x5);
  d.onRead(0x48, () => 0x1); // REVID
  return bus.attach(d);
}

// SEC0: system event controller. Sources raise -> pending; enabled + core interface enabled
// -> core IVG11. The handler reads CSID0 (claims the highest-priority pending source) and
// writes its id to END. Priority = SCTLn[15:8], lower is more urgent.
export class Sec {
  constructor(bus, sys) {
    this.sys = sys; this.bus = bus;
    this.base = 0x20004000; this.end = 0x20005000; this.name = 'SEC0';
    this.gctl = 0; this.cctl = 0; this.cplvl = 0; this.cpmsk = 0xff;
    this.sctl = new Uint32Array(256); this.pending = new Set(); this.active = []; this.raised = new Map();
    this.lastCsid = 0; this.regs = new Map();
    bus.attach(this);
  }
  enabled(id) { return (this.sctl[id] & 1) && (this.sctl[id] & 2); } // IEN and SEN
  raise(id) {
    this.raised.set(id, (this.raised.get(id) || 0) + 1);
    this.pending.add(id);
    this.update();
  }
  prio(id) { return (this.sctl[id] >> 8) & 0xff; }
  best() {
    let best = -1;
    for (const id of this.pending) if (this.enabled(id) && (best < 0 || this.prio(id) < this.prio(best))) best = id;
    return best;
  }
  update() {
    if (!(this.gctl & 1) || !(this.cctl & 1)) return;
    const b = this.best();
    if (b < 0) return;
    if (this.active.length && this.prio(b) >= this.prio(this.active[this.active.length - 1])) return;
    this.sys.latch(11);
  }
  read(a, size) {
    const off = a - this.base;
    if (off >= 0x800 && off < 0x1000) { const id = (off - 0x800) >> 3; return off & 4 ? this.sstat(id) : this.sctl[id]; }
    switch (off) {
      case 0x000: return this.gctl;
      case 0x004: return this.active.length ? 0x2 : 0; // GSTAT
      case 0x400: return this.cctl;
      case 0x404: return (this.pending.size ? 1 << 1 : 0) | (this.active.length ? 1 << 2 : 0); // CSTAT0
      case 0x408: { const b = this.best(); return b < 0 ? 0 : b; } // CPND0
      case 0x40c: return this.active.length ? this.active[this.active.length - 1] : 0; // CACT0
      case 0x410: return this.cpmsk;
      case 0x418: return this.cplvl;
      case 0x41c: { // CSID0: claim
        const b = this.best();
        if (b < 0) return this.lastCsid;
        this.pending.delete(b); this.active.push(b); this.lastCsid = b;
        return b;
      }
    }
    this.bus.note(a, size, 'R', 0);
    return this.regs.get(off) ?? 0;
  }
  sstat(id) { return (this.pending.has(id) ? 1 << 9 : 0) | (this.active.includes(id) ? 1 << 10 : 0); }
  write(a, size, v) {
    const off = a - this.base;
    if (off >= 0x800 && off < 0x1000) {
      const id = (off - 0x800) >> 3;
      if (off & 4) { if (v & (1 << 9)) this.pending.delete(id); } // SSTAT: W1C pending
      else { this.sctl[id] = v; this.update(); }
      return;
    }
    switch (off) {
      case 0x000: this.gctl = v; this.update(); return;
      case 0x008: this.raise(v & 0xff); return; // RAISE
      case 0x00c: { const i = this.active.lastIndexOf(v & 0xff); if (i >= 0) this.active.splice(i, 1); this.update(); return; } // END
      case 0x400: this.cctl = v; this.update(); return;
      case 0x410: this.cpmsk = v; return;
      case 0x418: this.cplvl = v; return;
    }
    this.bus.note(a, size, 'W', v);
    this.regs.set(off, v >>> 0);
  }
}

// DMC0 (DDR controller): DDR was trained by the bootloader. STAT reports IDLE and
// MEMINITDONE; a self-refresh request (CTL bit 12) is acknowledged at once.
export function dmc(bus) {
  const d = new RegDevice('DMC0', 0x200c0000, 0x100);
  d.onRead(0x08, () => 0x1 | 0x4 | ((d.get(0x04) >> 12) & 1 ? 0x8 : 0));
  return bus.attach(d);
}

// GPIO ports A-C (0x20040000 + 0x80 * n): output latch with SET/CLR/TGL, inputs from straps.
// Firmware reads PORTA at boot: PA2 = GUI role (else audio role), PA8:PA0 index the
// board-revision table at 0x840ac00c (0xff, 4, 5, 6). Default straps = revision 6.
export class Gpio {
  constructor(bus, { inputs = [0x101, 0, 0] } = {}) {
    this.base = 0x20040000; this.end = 0x20040180; this.name = 'PORT'; this.bus = bus;
    this.inputs = inputs.slice(); this.data = [0, 0, 0]; this.dir = [0, 0, 0]; this.regs = new Map();
    bus.attach(this);
  }
  read(a, size) {
    const n = (a - this.base) >> 7, off = (a - this.base) & 0x7f;
    switch (off) {
      case 0x0c: case 0x10: case 0x14: return ((this.data[n] & this.dir[n]) | (this.inputs[n] & ~this.dir[n])) >>> 0; // DATA (+SET/CLR read back)
      case 0x18: case 0x1c: case 0x20: return this.dir[n];
    }
    return this.regs.get(a) ?? 0;
  }
  write(a, size, v) {
    const n = (a - this.base) >> 7, off = (a - this.base) & 0x7f;
    switch (off) {
      case 0x0c: this.data[n] = v; return;
      case 0x10: this.data[n] |= v; return;
      case 0x14: this.data[n] &= ~v; return;
      case 0x34: this.data[n] ^= v; return; // DATA_TGL
      case 0x18: this.dir[n] = v; return;
      case 0x1c: this.dir[n] |= v; return;
      case 0x20: this.dir[n] &= ~v; return;
    }
    this.regs.set(a, v >>> 0);
  }
}

// MSI0 (Synopsys DesignWare MMC host, driver adi_rsi_synopsys). Without a card image the
// model reports no card: commands are accepted at once (CMD.start clears), clock-update commands
// complete silently, and every other command ends with CMD_DONE + response timeout (RTO).
export function msi(bus) {
  const d = new RegDevice('MSI0', 0x20076000, 0x200);
  let istat = 0;
  d.onRead(0x44, () => istat);
  d.onWrite(0x44, (v) => { istat &= ~v; });          // ISTAT: W1C
  d.onRead(0x40, () => istat & d.get(0x24));         // MSKISTAT
  d.onRead(0x50, () => 1);                           // CDETECT: 1 = no card
  d.onRead(0x48, () => 0x106);                       // STAT: FIFO empty, data idle
  d.onRead(0x2c, () => d.get(0x2c) & 0x7fffffff);
  d.onWrite(0x2c, (v) => {
    d.set(0x2c, v);
    if (!(v & 0x80000000) || (v & (1 << 21))) return; // not started, or clock update only
    istat |= (1 << 2) | (1 << 8);                    // CMD_DONE | RTO
  });
  return bus.attach(d);
}

export function attachPeripherals(bus, sys, opts = {}) {
  msi(bus);
  cgu(bus);
  dmc(bus);
  const gpio = new Gpio(bus, { inputs: [0x101 | (opts.role === 'gui' ? 4 : 0), 0, 0] });
  const sec = new Sec(bus, sys);
  return { sec, gpio };
}
