// One machine module on the BF707 instruction-set simulator (tools/xyemu/cpu.mjs, ideal memory),
// with C-ABI calls, a bump allocator and a pristine-image reset so every corpus case starts from
// the module's load state (initialized data, zeroed BSS) and gives the same fingerprint alone or
// in a full run.
import { Cpu, SP, RETS } from '../xyemu/cpu.mjs';
import { Memory } from '../xyemu/memory.mjs';
import { BASE } from './build.mjs';

const HB = 0x11a00000, HS = 0x100000, DB = 0x88000000, DS = 48 << 20, STOP = 0xfffffff0;

export class Session {
  constructor(b) {
    this.b = b;
    this.mem = new Memory();
    const size = Math.ceil((b.end - BASE + 0x1000) / 0x10000) * 0x10000;
    this.module = this.mem.map('module', BASE, size);
    this.module.u8.set(b.bin, 0);
    this.pristine = Uint8Array.from(this.module.u8);
    this.harness = this.mem.map('harness', HB, HS);
    this.data = this.mem.map('data', DB, DS);
    this.cpu = new Cpu(this.mem);
    this.profileKind = null; this.profileMap = null; this.profileCalls = 0;
    this.cpu.traps.set(STOP, () => { throw new Error('return sentinel reached outside a call'); });
    this.reset();
  }
  sym(name) {
    const a = this.b.syms.get('_' + name) ?? this.b.syms.get(name);
    if (a === undefined) throw new Error(`missing symbol ${name}`);
    return a;
  }
  has(name) { return this.b.syms.has('_' + name) || this.b.syms.has(name); }
  u32(name) { return this.mem.read32(this.sym(name)); }
  // Restore the module image and clear every allocation.
  reset() {
    this.module.u8.set(this.pristine);
    this.harness.u8.fill(0);  // stack too: a case must not see an earlier case's stack
    if (this.dataTop) this.data.u8.fill(0, 0, this.dataTop - DB);
    this.cpu.r.fill(0);
    this.heap = HB; this.dataTop = DB;
  }
  alloc(n, align = 8) { const a = Math.ceil(this.heap / align) * align; this.heap = a + n; if (this.heap > HB + HS - 0x10000) throw new Error('harness heap full'); return a; }
  dalloc(n, align = 8) { const a = Math.ceil(this.dataTop / align) * align; this.dataTop = a + n; if (this.dataTop > DB + DS) throw new Error('data region full'); return a; }
  // Calls a function; returns its cycles. r0 afterwards in this.r0.
  // kind: the path being measured; the profile map (if any) only counts calls of profileKind.
  call(name, args = [], kind = null) {
    const cpu = this.cpu, r = cpu.r, top = HB + HS - 64;
    cpu.profile = this.profileMap && kind === this.profileKind ? this.profileMap : null;
    if (cpu.profile) this.profileCalls++;
    const sp = (top - 4 * Math.max(0, args.length - 3) - 12) & ~3;
    for (let i = 3; i < args.length; i++) this.mem.write32(sp + 12 + 4 * (i - 3), args[i]);
    for (let i = 0; i < 3; i++) r[i] = args[i] ?? 0;
    r[SP] = sp; r[RETS] = STOP; cpu.pc = (typeof name === 'number' ? name : this.sym(name)) >>> 0;
    const c0 = cpu.cycles;
    cpu.run(STOP, 2e9);
    this.r0 = r[0] >>> 0;
    return cpu.cycles - c0;
  }
}
