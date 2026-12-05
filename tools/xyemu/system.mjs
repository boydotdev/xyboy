// BF707 system model for `xyemu boot`: the core event controller (CEC), core MMRs, core timer
// and a cycle-driven event queue, wired to the ISS in cpu.mjs.
//
// CEC semantics are ported from GDB sim/bfin dv-bfin_cec.c (_cec_raise, cec_return,
// cec_exception, cec_cli/sti, push/pop RETI). On Blackfin+ the core MMR block moved from
// 0xFFE00000 to 0x1FC00000; register offsets inside it are unchanged.
import { EmuError, SP, RETI, RETX, RETN, RETE, USP, LB0, LB1, SYSCFG } from './cpu.mjs';

export const CORE_MMR = 0x1fc00000;
const IVG_EMU = 0, IVG_RST = 1, IVG_NMI = 2, IVG_EVX = 3, IVG_IRPTEN = 4, IVG_IVHW = 5, IVG_USER = 16;
const IRPTEN_B = 1 << 4, EMU_B = 1, UNMASKABLE_B = 0x1f, MASKABLE_B = 0xffe0;
const hex = (v) => '0x' + (v >>> 0).toString(16);
const lowest = (v) => (v ? 31 - Math.clz32(v & -v) : -1);

export class System {
  constructor(cpu, bus, { mhz = 400, log = () => {} } = {}) {
    this.cpu = cpu; this.bus = bus; this.mhz = mhz; this.log = log;
    cpu.sys = this;
    bus.pc = () => cpu.curPc ?? cpu.pc;
    bus.codeWrite = (a) => cpu.invalidatePage(a);
    this.evt = new Uint32Array(16);
    this.evtOverride = 0;
    this.imask = UNMASKABLE_B;
    this.ipend = (1 << IVG_RST) | IRPTEN_B; // out of reset: in the reset handler, interrupts globally off
    this.ilat = 0; this.iprio = 0;
    this.ksp = 0;
    this.excause = 0; this.hwerrcause = 0;
    this.events = [];    // {at, fn, name}
    this.counts = { interrupts: new Array(16).fill(0), exceptions: new Map() };
    this.timer = { tcntl: 0, tperiod: 0, tscale: 0, tcount: 0, last: 0, ev: null };
    this.core = new Map(); // other core MMRs (memory control, CPLBs, ...): plain storage
    bus.attach({ name: 'core-mmr', base: CORE_MMR, end: 0x20000000, read: (a, size) => this.coreRead(a, size), write: (a, size, v) => this.coreWrite(a, size, v) });
  }

  // ------------------------------------------------------------------ events
  schedule(cycles, fn, name = '') {
    const ev = { at: this.cpu.cycles + Math.max(1, cycles), fn, name };
    this.events.push(ev);
    this.events.sort((a, b) => a.at - b.at);
    this.cpu.nextEvent = this.events[0].at;
    return ev;
  }
  cancel(ev) {
    const i = this.events.indexOf(ev);
    if (i >= 0) this.events.splice(i, 1);
    this.cpu.nextEvent = this.events.length ? this.events[0].at : Infinity;
  }
  // Called by the CPU loop when cycles >= nextEvent.
  runDue(cpu) {
    while (this.events.length && this.events[0].at <= cpu.cycles) {
      const ev = this.events.shift();
      ev.fn(cpu);
    }
    cpu.nextEvent = this.events.length ? this.events[0].at : Infinity;
  }

  // ------------------------------------------------------------------ CEC core
  curIvg() { const v = lowest(this.ipend & ~(IRPTEN_B | EMU_B)); return v < 0 ? IVG_USER : v; }
  supervisor() { return (this.ipend & ~(EMU_B | IRPTEN_B)) !== 0; }
  checkPending() {
    const c = this.cpu;
    if (this.ipend & IRPTEN_B) { c.irq = false; return; }
    const ivg = lowest(this.ilat & this.imask);
    const cur = this.curIvg(), snen = (c.r[SYSCFG] & 4) !== 0;
    c.irq = ivg >= 0 && (ivg < cur || (snen && ivg === cur));
  }
  // Latch an interrupt request (peripheral, core timer, RAISE).
  latch(ivg) { this.ilat |= 1 << ivg; this.checkPending(); }
  // Between instructions: deliver the highest latched, unmasked interrupt.
  takeInterrupt(cpu) {
    this.checkPending();
    if (!cpu.irq) return;
    const ivg = lowest(this.ilat & this.imask);
    this.enter(cpu, ivg, cpu.pc);
    cpu.irq = false;
    this.checkPending();
  }
  // Transition into event level `ivg`; `retPc` is where execution resumes on return.
  enter(cpu, ivg, retPc) {
    const r = cpu.r, cur = this.curIvg();
    if (this.onCec) this.onCec('enter', ivg, retPc, this.ipend);
    this.ipend |= 1 << ivg;
    this.ilat &= ~(1 << ivg);
    this.counts.interrupts[ivg]++;
    switch (ivg) {
      case IVG_EMU: r[RETE] = retPc; break;
      case IVG_NMI: r[RETN] = retPc; break;
      case IVG_EVX: r[RETX] = retPc; break;
      case IVG_RST: throw new EmuError('core reset requested');
      default: r[RETI] = (retPc | (ivg === cur ? 1 : 0)) >>> 0;
    }
    cpu.pc = (this.evtOverride & 0xff80) & (1 << ivg) ? this.evt[1] : this.evt[ivg];
    if (cpu.pc === 0) throw new EmuError(`EVT${ivg} is 0 (event ${ivg} raised before its handler was installed) at ${hex(retPc)}`);
    if (ivg >= IVG_IVHW) this.ipend |= IRPTEN_B;
    if (cur === IVG_USER) { // user -> supervisor: SP becomes KSP, LB LSBs set
      for (const lb of [LB0, LB1]) r[lb] |= 1;
      r[USP] = r[SP]; r[SP] = this.ksp;
    }
    cpu.idle = false;
  }
  // EXCPT n and faults. Returns the new PC for the instruction that raised it.
  exception(cpu, excause) {
    this.excause = excause & 0x3f;
    this.counts.exceptions.set(excause, (this.counts.exceptions.get(excause) || 0) + 1);
    const cur = this.curIvg();
    if (cur <= IVG_EVX) throw new EmuError(`double fault: exception 0x${excause.toString(16)} while at EVT${cur}`);
    const retPc = excause < 0x20 ? cpu.nextPc(cpu.curPc, cpu.curLen) : cpu.curPc;
    this.enter(cpu, IVG_EVX, retPc);
    return cpu.pc;
  }
  raise(cpu, ivg) {
    // Classic Blackfin makes RAISE supervisor-only. The OP-XY's FreeRTOS port starts tasks in
    // user mode (USP + RTI out of IVG15) and yields with RAISE 14 from them, and it runs on the
    // device, so this BF707 evidently allows it: RAISE is not checked here (inference, task 2637).
    this.counts.userRaise = (this.counts.userRaise || 0) + (this.supervisor() ? 0 : 1);
    if (ivg === IVG_IVHW) this.hwerrcause = 0x12;
    this.latch(ivg);
  }
  // RTI (ivg -1) / RTX / RTN / RTE. Returns the PC to continue at.
  ret(cpu, ivg) {
    const r = cpu.r;
    this.ipend &= ~EMU_B;
    const cur = this.curIvg();
    if (cur === IVG_USER) throw new EmuError('return from interrupt in user mode');
    if (ivg === -1) ivg = cur;
    const newpc = ivg === IVG_EMU ? r[RETE] : ivg === IVG_NMI ? r[RETN] : ivg === IVG_EVX ? r[RETX] : r[RETI];
    if (this.onCec) this.onCec('ret', ivg, newpc, this.ipend, cpu.curPc);
    const snen = newpc & 1;
    if (!snen) this.ipend &= ~(1 << ivg);
    if (ivg >= IVG_IVHW || ivg === IVG_RST) this.ipend &= ~IRPTEN_B;
    if (this.curIvg() === IVG_USER) { // back to user: SP becomes USP, LB LSBs cleared
      for (const lb of [LB0, LB1]) r[lb] &= ~1;
      this.ksp = r[SP]; r[SP] = r[USP];
    }
    this.checkPending();
    return (newpc & ~1) >>> 0;
  }
  cli(cpu) { const old = this.imask; this.imask &= UNMASKABLE_B; this.checkPending(); return old >>> 0; }
  sti(cpu, v) { this.imask = (v & MASKABLE_B) | (this.imask & UNMASKABLE_B); this.checkPending(); }
  pushReti(cpu) { this.ipend &= ~IRPTEN_B; this.checkPending(); }
  popReti(cpu) { this.ipend |= IRPTEN_B; this.checkPending(); }
  seqstat() { return (this.excause & 0x3f) | ((this.hwerrcause & 0x1f) << 14); }
  writeSeqstat(v) { /* read-only on hardware */ }
  syscfg(v) { this.checkPending(); }

  // ------------------------------------------------------------------ core MMRs
  coreRead(a, size) {
    const off = (a - CORE_MMR) >>> 0;
    if (off >= 0x2000 && off < 0x2040) return this.evt[(off - 0x2000) >> 2];
    switch (off) {
      case 0x2100: return this.evtOverride;
      case 0x2104: return this.imask;
      case 0x2108: return this.ipend;
      case 0x210c: return this.ilat;
      case 0x2110: return this.iprio;
      case 0x3000: return this.timer.tcntl;
      case 0x3004: return this.timer.tperiod;
      case 0x3008: return this.timer.tscale;
      case 0x300c: return this.timerCount();
    }
    if (this.core.has(off)) return this.core.get(off);
    this.bus.note(a, size, 'R', 0);
    return 0;
  }
  coreWrite(a, size, v) {
    const off = (a - CORE_MMR) >>> 0;
    if (off >= 0x2000 && off < 0x2040) { this.evt[(off - 0x2000) >> 2] = v & ~1; return; }
    switch (off) {
      case 0x2100: this.evtOverride = v; return;
      case 0x2104: this.imask = (v & MASKABLE_B) | (this.imask & UNMASKABLE_B); this.checkPending(); return;
      case 0x2108: return;
      case 0x210c: this.ilat &= ~(v & 0xffee); this.checkPending(); return; // W1C
      case 0x2110: this.iprio = v & UNMASKABLE_B; return;
      case 0x3000: this.timerCtl(v); return;
      case 0x3004: this.timer.tperiod = v >>> 0; return;
      case 0x3008: this.timer.tscale = v & 0xff; this.timerArm(); return;
      case 0x300c: this.timer.tcount = v >>> 0; this.timer.last = this.cpu.cycles; this.timerArm(); return;
    }
    // L1 memory control / CPLBs / performance monitor: stored, no behaviour (no MMU model).
    if (!this.core.has(off)) this.bus.note(a, size, 'W', v);
    this.core.set(off, v >>> 0);
  }

  // Core timer (IVG6): TCOUNT decrements every TSCALE+1 core cycles while TMREN.
  timerCount() {
    const t = this.timer;
    if (!(t.tcntl & 2)) return t.tcount;
    const ticks = Math.floor((this.cpu.cycles - t.last) / (t.tscale + 1));
    return Math.max(0, t.tcount - ticks) >>> 0;
  }
  timerCtl(v) {
    const t = this.timer;
    t.tcount = this.timerCount(); t.last = this.cpu.cycles;
    if (v & 8) v &= ~8; else if (t.tcntl & 8) v |= 8;  // TINT is W1C
    t.tcntl = v;
    this.timerArm();
  }
  timerArm() {
    const t = this.timer;
    if (t.ev) { this.cancel(t.ev); t.ev = null; }
    if ((t.tcntl & 3) !== 3) return;
    const left = this.timerCount();
    t.tcount = left; t.last = this.cpu.cycles;
    const cycles = (left || (t.tcntl & 4 ? t.tperiod : 0)) * (t.tscale + 1);
    if (!cycles) return;
    t.ev = this.schedule(cycles, () => {
      t.ev = null;
      t.tcntl |= 8; // TINT
      t.tcount = t.tcntl & 4 ? t.tperiod : 0; t.last = this.cpu.cycles;
      this.latch(6);
      this.timerArm();
    }, 'core-timer');
  }
}
