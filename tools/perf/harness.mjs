// Function-call harness on top of xyemu boot: boot the stock OS, then call OS functions directly.
import { createMachine } from '../xyemu/boot.mjs';
import { RETS, SP, FP } from '../xyemu/cpu.mjs';
export const hex = (v) => '0x' + (v >>> 0).toString(16);
export const STOCK = process.env.HOME + '/Library/Application Support/OPXY-SDK/private/stock-1.2.0/os.ldr';
// The call sentinel and private stack live in the emulator's harness scratch (xyemu/bus.mjs
// SCRATCH), memory the device does not have.
const SENT = 0x0807fff0, STACK = 0x080ff000;
// The SDK perf pack's L2 window (open-xy tooling/perfpack.py L2_WINDOW): the hole in the OP-XY's
// 256 KiB L2 that OS 1.2.0 never addresses.
export const PACK_WINDOW = [0x08030000, 0x0803f000];
export function boot(path = STOCK, ms = 400) {
  const m = createMachine(path, { role: 'audio' });
  const { cpu } = m;
  while (cpu.cycles < ms * 400e3) cpu.runOs(1e6);
  const { sys, bus } = m;
  m.w = (a, n = 8) => { const o = []; for (let i = 0; i < n; i++) o.push(hex(bus.read32(a + 4 * i))); return o.join(' '); };
  // call(fn, ...args): C ABI (R0-R2, rest at [SP+12..]); interrupts masked; private L2 stack.
  m.call = (fn, args = [], { max = 2e9, bp = null } = {}) => {
    const r = cpu.r, saved = r.slice(), savedPc = cpu.pc, imask = sys.imask;
    sys.imask = 0x1f; sys.checkPending();
    let sp = STACK - 64;
    for (let i = 3; i < args.length; i++) bus.write32(sp + 12 + 4 * (i - 3), args[i]);
    for (let i = 0; i < Math.min(3, args.length); i++) r[i] = args[i] >>> 0;
    r[SP] = sp; r[FP] = 0; r[RETS] = SENT; cpu.pc = fn; cpu.stopPc = SENT; cpu.idle = false;
    const c0 = cpu.cycles, i0 = cpu.insns;
    let n = 0;
    const bps = bp ? new Map(Object.entries(bp).map(([k, f]) => [+k, f])) : null;
    const arm = () => { cpu.bpPc = -1; if (bps) for (const k of bps.keys()) { cpu.bpPc = k; break; } };
    if (bps && bps.size > 1) throw new Error('one breakpoint at a time');
    arm();
    while (cpu.pc !== SENT) {
      n += cpu.runOs(1e6);
      if (bps && cpu.pc === cpu.bpPc) { bps.get(cpu.pc)(cpu); cpu.bpPc = -1; n += cpu.runOs(1); arm(); }
      if (n > max) throw new Error('call budget at ' + hex(cpu.pc));
    }
    cpu.bpPc = -1;
    const ret = r[0] >>> 0, cyc = cpu.cycles - c0, ins = cpu.insns - i0;
    r.set(saved); cpu.pc = savedPc; cpu.stopPc = -1; sys.imask = imask; sys.checkPending();
    return { ret, cyc, ins };
  };
  // With the SDK perf pack (docs/perf-pack.md) a stock function may run from its L2 copy, so a
  // breakpoint inside one belongs on the copy: the address in the pack's window holding the same
  // 12 bytes as addr (unique), else addr itself.
  m.codeAddress = (addr) => {
    const want = Array.from({ length: 12 }, (_, i) => bus.read8(addr + i));
    let found = -1;
    for (let a = PACK_WINDOW[0]; a < PACK_WINDOW[1]; a += 2) {
      if (bus.read8(a) !== want[0] || !want.every((v, i) => bus.read8(a + i) === v)) continue;
      if (found >= 0) return addr;
      found = a;
    }
    return found >= 0 ? found : addr;
  };
  return m;
}
