// Static analysis for the perf pack's L2 relocation (docs/perf-pack.md): the extent of each stock
// DDR function by recursive descent from its entry, and every instruction in it that a copy at
// another address would break. Pure functions over a loaded bus; no firmware addresses here.
//
// A copy at a new address stays correct when (Blackfin+ ISA, tools/xyemu/cpu.mjs encodings):
//  - intra-function PC-relative branches and LSETUPs move with it (no change);
//  - absolute CALL.A / JUMP.A / loads are position independent (no change);
//  - PC-relative 24-bit JUMP.L / CALL leaving the function are re-aimed: at the target's own L2
//    copy when it is relocated too, else through an 8-byte JUMP.A trampoline beside the copies;
//  - PC-relative 32-bit JUMP / CALL leaving the function get their offset adjusted in place.
// Anything else that leaves the function (JUMP.S / IF CC JUMP / LSETUP outside, JUMP (PC+P),
// CALL (PC+P)) makes the function ineligible. Absolute or register jumps into the function's own
// body are harmless: they land in the untouched DDR original (only its entry word is hooked).
const s = (v, bits) => (v << (32 - bits)) >> (32 - bits);

export function insn(bus, pc) {
  const w0 = bus.read16(pc);
  if ((w0 & 0xc000) !== 0xc000) {
    const len = 2;
    if (w0 === 0x0010) return { pc, len, kind: 'ret' };
    if ((w0 & 0xfff0) === 0x0010 && (w0 & 15) >= 1 && (w0 & 15) <= 4) return { pc, len, kind: 'ret' };
    const f = (w0 >> 4) & 15, r = w0 & 15;
    if ((w0 & 0xff00) === 0 && f === 5 && r < 8) return { pc, len, kind: 'jumpreg' };
    if ((w0 & 0xff00) === 0 && f === 8 && r < 8) return { pc, len, kind: 'jumppc' };
    if ((w0 & 0xff00) === 0 && f === 7 && r < 8) return { pc, len, kind: 'callpc' };
    if ((w0 & 0xff00) === 0 && f === 6 && r < 8) return { pc, len, kind: 'callreg' };
    if ((w0 & 0xf000) === 0x1000) return { pc, len, kind: 'brcc', target: (pc + s(w0 & 0x3ff, 10) * 2) >>> 0 };
    if ((w0 & 0xf000) === 0x2000) return { pc, len, kind: 'jumps', target: (pc + s(w0 & 0xfff, 12) * 2) >>> 0 };
    return { pc, len, kind: 'op' };
  }
  const w1 = bus.read16(pc + 2);
  if ((w0 & 0xf000) === 0xd000) {
    const imm = ((w1 << 16) | bus.read16(pc + 4)) >>> 0, w3 = bus.read16(pc + 6);
    if ((w0 & 0xfdfe) === 0xdc00 && w3 === 0) {
      const call = (w0 >> 9) & 1, rel = w0 & 1;
      return { pc, len: 8, kind: (call ? 'call' : 'jump') + (rel ? '32' : 'abs'), target: rel ? (pc + (imm | 0)) >>> 0 : imm };
    }
    return { pc, len: 8, kind: 'op' };
  }
  if ((w0 & 0x0800) && (w0 & 0xe800) !== 0xe800) return { pc, len: 8, kind: 'op' }; // parallel bundle
  if ((w0 & 0xfe00) === 0xe200) return { pc, len: 4, kind: (w0 & 0x100) ? 'call24' : 'jump24', target: (pc + s(((w0 & 0xff) << 16) | w1, 24) * 2) >>> 0 };
  if ((w0 & 0xff80) === 0xe080) {
    const rop = (w0 >> 5) & 3, soff = w0 & 15, lop = (w1 >> 10) & 3;
    const bottom = (pc + (w1 & 0x3ff) * 2) >>> 0;
    const top = rop === 2 || lop !== 0 ? (pc + 4) >>> 0 : (pc + soff * 2) >>> 0;
    return { pc, len: 4, kind: 'lsetup', top, bottom };
  }
  return { pc, len: 4, kind: 'op' };
}

// entry -> { start, end, insns: Map(pc -> insn), external: [insn], bad: [reason] }.
// A JUMP to another known entry (or below the entry) is a tail call, so external.
export function extent(bus, entry, entries) {
  const insns = new Map(), work = [entry], bad = [], external = [];
  const isOther = (t) => t !== entry && (entries.has(t) || t < entry);
  while (work.length) {
    let pc = work.pop();
    while (!insns.has(pc)) {
      const i = insn(bus, pc);
      insns.set(pc, i);
      if (insns.size > 20000) { bad.push('runaway'); return { start: entry, end: entry, insns, external, bad }; }
      const next = (pc + i.len) >>> 0;
      if (i.kind === 'ret' || i.kind === 'jumpreg' || i.kind === 'jumpabs') break;
      if (i.kind === 'jumppc') { bad.push(`JUMP (PC+P) at 0x${pc.toString(16)}`); break; }
      if (i.kind === 'callpc') bad.push(`CALL (PC+P) at 0x${pc.toString(16)}`);
      if (i.kind === 'jumps' || i.kind === 'jump24' || i.kind === 'jump32') {
        if (isOther(i.target)) { external.push(i); if (i.kind === 'jumps') bad.push(`short tail jump at 0x${pc.toString(16)}`); }
        else work.push(i.target);
        break;
      }
      if (i.kind === 'brcc') { if (isOther(i.target)) bad.push(`short branch out at 0x${pc.toString(16)}`); else work.push(i.target); }
      if (i.kind === 'call24' || i.kind === 'call32') external.push(i);
      if (i.kind === 'lsetup') { work.push(i.top); work.push(i.bottom); }
      pc = next;
    }
  }
  const pcs = [...insns.keys()].sort((a, b) => a - b);
  const start = pcs[0], last = insns.get(pcs[pcs.length - 1]), end = (last.pc + last.len) >>> 0;
  if (start !== entry) bad.push(`code below entry at 0x${start.toString(16)}`);
  // The descent must tile [start, end) exactly; a gap means unreached code or data inside.
  let at = start;
  // Alignment padding (NOP words) between reached code is copied as is.
  for (const pc of pcs) {
    while (at < pc && bus.read16(at) === 0) at += 2;
    if (pc !== at) { bad.push(`gap 0x${at.toString(16)}..0x${pc.toString(16)}`); break; }
    at = pc + insns.get(pc).len;
  }
  // Relative control flow that stays inside must stay inside; a LSETUP or short branch outside is fatal.
  for (const i of insns.values()) {
    if (i.kind === 'lsetup' && (i.top < start || i.bottom >= end)) bad.push(`loop outside at 0x${i.pc.toString(16)}`);
    if (i.kind === 'brcc' && (i.target < start || i.target >= end)) bad.push(`short branch out at 0x${i.pc.toString(16)}`);
  }
  // Leaving fixups: 24-bit relative and 32-bit relative branches whose target is outside the copy.
  const fixups = [...insns.values()].filter((i) => (i.kind === 'call24' || i.kind === 'jump24' || i.kind === 'call32' || i.kind === 'jump32') && (i.target < start || i.target >= end));
  return { entry, start, end, insns, external, fixups, bad: [...new Set(bad)] };
}

// The words a JUMP.A / JUMP.L / CALL encode as.
export const jumpAbs = (target) => [0xdc00, target >>> 16, target & 0xffff, 0];
export function branch24(site, target, call) {
  const d = target - site;
  if (d % 2 || d < -(1 << 24) || d >= (1 << 24)) throw new Error(`branch 0x${site.toString(16)} -> 0x${target.toString(16)} out of range`);
  const e = (d / 2) & 0xffffff;
  return [(call ? 0xe300 : 0xe200) | (e >>> 16), e & 0xffff];
}
