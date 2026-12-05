// Blackfin+ (BF707) instruction-set simulator for xyemu.
//
// Semantics are ported field by field from GDB's sim/bfin (bfin-sim.c, as carried in the
// pinned blackfin-plus-gnu tree), plus the Blackfin+ 32x32 multiply that sim/bfin lacks.
// Only the instruction groups compiled machine code uses are implemented; anything else
// throws EmuError naming the encoding, so a gap is loud, never a silent wrong answer.
//
// Not modelled: interrupts/CEC, supervisor mode, caches, MMRs, arithmetic ASTAT flags other
// than CC (AZ/AN/AC/V are never consumed by compiled machines; CC = <flag> throws).
//
// Cycle model = sim/bfin's CYCLE_DELAY table (1 per issue; JUMP/CALL/RTS 5; conditional
// branch 5 taken+predicted, 9 mispredicted, 1 not-taken+not-predicted; Dreg *= Dreg 3;
// LINK 3, UNLINK 2; SSYNC/CSYNC 10) with push/pop multiple at 1 cycle per register.
// Hardware loops are zero-overhead. Memory is ideal (every access 1 cycle, no cache misses).

export class EmuError extends Error {}

// Register file indexes = (grp << 3) | reg, as in sim/bfin's get_allreg().
export const SP = 14, FP = 15, I = 16, M = 20, B = 24, L = 28;
export const A0X = 32, A0W = 33, A1X = 34, A1W = 35, ASTAT = 38, RETS = 39;
export const LC0 = 48, LT0 = 49, LB0 = 50, LC1 = 51, LT1 = 52, LB1 = 53, CYCLES = 54, CYCLES2 = 55;
export const USP = 56, SEQSTAT = 57, SYSCFG = 58, RETI = 59, RETX = 60, RETN = 61, RETE = 62, EMUDAT = 63, CC = 64;
const NREGS = 65;

// ASTAT bits (CC itself lives in r[CC]; readReg/ASTAT moves compose it at bit 5).
export const F_AZ = 1, F_AN = 2, F_AC0C = 4, F_VC = 8, F_AQ = 1 << 6, F_AC0 = 1 << 12, F_AC1 = 1 << 13;
export const F_AV0 = 1 << 16, F_AV0S = 1 << 17, F_AV1 = 1 << 18, F_AV1S = 1 << 19, F_V = 1 << 24, F_VS = 1 << 25;
const F_NZ = F_AZ | F_AN, F_ACV = F_AC0 | F_AC0C | F_V | F_VC;
// setflags_nz / setflags_logical / add32 / sub32 from sim/bfin.
const flagsNZ = (W, v) => { W[ASTAT] = (W[ASTAT] & ~F_NZ) | ((v >>> 0) === 0 ? F_AZ : 0) | (v >>> 31 ? F_AN : 0); };
const flagsLogic = (W, v) => { W[ASTAT] = (W[ASTAT] & ~(F_NZ | F_ACV)) | ((v >>> 0) === 0 ? F_AZ : 0) | (v >>> 31 ? F_AN : 0); };
const flagsShift = (W, v) => { W[ASTAT] = (W[ASTAT] & ~(F_NZ | F_V | F_VC)) | ((v >>> 0) === 0 ? F_AZ : 0) | (v >>> 31 ? F_AN : 0); };
function add32f(W, a, b, carry) {
  a >>>= 0; b >>>= 0;
  const v = (a + b) >>> 0, ov = ((a ^ v) & (b ^ v)) >>> 31;
  let f = W[ASTAT] & ~(F_NZ | F_V | F_VC | (carry ? F_AC0 | F_AC0C : 0));
  if (v === 0) f |= F_AZ; if (v >>> 31) f |= F_AN; if (ov) f |= F_V | F_VC | F_VS;
  if (carry && a + b > 0xffffffff) f |= F_AC0 | F_AC0C;
  W[ASTAT] = f;
  return v;
}
function sub32f(W, a, b, carry) {
  a >>>= 0; b >>>= 0;
  const v = (a - b) >>> 0, ov = ((a ^ b) & (v ^ a)) >>> 31;
  let f = W[ASTAT] & ~(F_NZ | F_V | F_VC | (carry ? F_AC0 | F_AC0C : 0));
  if (v === 0) f |= F_AZ; if (v >>> 31) f |= F_AN; if (ov) f |= F_V | F_VC | F_VS;
  if (carry && b <= a) f |= F_AC0 | F_AC0C;
  W[ASTAT] = f;
  return v;
}

// Register-file access for moves/pushes/LDIMM that may touch system registers.
function readAny(c, R, i) {
  if (i < 32) return R[i];
  if (i === ASTAT) return ((R[ASTAT] & ~0x20) | (R[CC] << 5)) >>> 0;
  if (i === A0X || i === A1X) return sx(R[i] & 0xff, 8) >>> 0;
  if (i === CYCLES) return c.readCycles();
  if (i === CYCLES2) return c.cycles2 >>> 0;
  if (i === SEQSTAT && c.sys) return c.sys.seqstat() >>> 0;
  return R[i];
}
function writeAny(c, W, i, v) {
  v >>>= 0;
  if (i < 32) { W[i] = v; return; }
  if (i === ASTAT) { W[ASTAT] = v & ~0x20; W[CC] = (v >>> 5) & 1; return; }
  if (i === A0X || i === A1X) { W[i] = v & 0xff; return; }
  if (i === LT0 || i === LT1) { W[i] = v & ~1; return; }
  if (i === CYCLES) { c.writeCycles(v); return; }
  if (i === CYCLES2) { c.cycles2 = v; return; }
  if (i === SEQSTAT) { if (c.sys) c.sys.writeSeqstat(v); return; }
  if (i === SYSCFG) { W[i] = v; if (c.sys) c.sys.syscfg(v); return; }
  W[i] = v;
}

const sx = (v, bits) => (v << (32 - bits)) >> (32 - bits);
const hex = (v) => '0x' + (v >>> 0).toString(16);
const regName = (i) => {
  const names = ['R0','R1','R2','R3','R4','R5','R6','R7','P0','P1','P2','P3','P4','P5','SP','FP',
    'I0','I1','I2','I3','M0','M1','M2','M3','B0','B1','B2','B3','L0','L1','L2','L3',
    'A0.X','A0.W','A1.X','A1.W','?36','?37','ASTAT','RETS'];
  return names[i] ?? ['LC0','LT0','LB0','LC1','LT1','LB1','CYCLES','CYCLES2','USP','SEQSTAT','SYSCFG','RETI','RETX','RETN','RETE','EMUDAT'][i - 48] ?? 'r' + i;
};

// ---------------------------------------------------------------- arithmetic helpers
// floor(a * b / 2^31) for int32 a, b — exact (the Blackfin+ "R = R * R (T)" result).
function mulQ31(a, b) {
  const al = a & 0xffff, ah = a >> 16, bl = b & 0xffff, bh = b >> 16;
  const t = (al * bh + ah * bl) * 65536 + al * bl; // |t| < 2^49, exact
  const r = ah * bh * 2 + Math.floor(t / 2147483648);
  return r > 0x7fffffff ? 0x7fffffff : r;
}
function mulQ31Round(a, b) {
  const al = a & 0xffff, ah = a >> 16, bl = b & 0xffff, bh = b >> 16;
  const t = (al * bh + ah * bl) * 65536 + al * bl + 0x40000000;
  const r = ah * bh * 2 + Math.floor(t / 2147483648);
  return r > 0x7fffffff ? 0x7fffffff : r;
}
const ashr32 = (v, n) => (n >= 32 ? (v | 0) >> 31 : (v | 0) >> n);
const lshr32 = (v, n) => (n >= 32 ? 0 : (v >>> n));
const shl32 = (v, n) => (n >= 32 ? 0 : (v << n));
function lshlSat32(v, n) { // lshift(..., 32, saturate=1)
  v |= 0;
  if (n === 0) return v;
  const r = n >= 32 ? 0 : v << n;
  if (n >= 32 ? v !== 0 : (r >> n) !== v) return v < 0 ? 0x80000000 | 0 : 0x7fffffff;
  return r;
}
function rot32(v, shift, cc) { // returns [value, cc]
  shift = Math.max(-32, Math.min(32, shift));
  if (shift === 0) return [v >>> 0, cc];
  if (shift < 0) shift += 33;
  let r = shift === 32 ? 0 : (v << shift) >>> 0;
  r = (r | (shift === 1 ? 0 : v >>> (33 - shift)) | (cc << (shift - 1))) >>> 0;
  return [r, (v >>> (32 - shift)) & 1];
}
function signbits(v, size) {
  const n = size === 32 ? v | 0 : sx(v & 0xffff, 16);
  let count = 0;
  for (let bit = size - 2; bit >= 0; bit--) {
    if (((n >> bit) & 1) !== ((n >> (size - 1)) & 1)) break;
    count++;
  }
  return count;
}
const sat16 = (v) => (v < -0x8000 ? 0x8000 : v > 0x7fff ? 0x7fff : v & 0xffff);
const satU16 = (v) => (v > 0xffff ? 0xffff : v);
const sat32 = (v) => (v < -0x80000000 ? 0x80000000 : v > 0x7fffffff ? 0x7fffffff : v);
const satU32 = (v) => (v > 0xffffffff ? 0xffffffff : v);
const rnd16 = (v) => { // v: integer Number (may be negative); round-half-even of v / 2^16
  const lo = ((v % 65536) + 65536) % 65536, q = (v - lo) / 65536;
  return lo > 0x8000 || (lo === 0x8000 && (q & 1)) ? q + 1 : q;
};
const trunc16 = (v) => Math.floor(v / 65536);
const MAC_SIGNED = new Set([0, 8, 2, 1, 9, 11, 3]); // 0 IS T S2RND ISS2 IH W32

// 16x16 product per decode_multfunc (Number, exact). Returns [value, sat].
function multfunc(r, h0, h1, src0, src1, mmod, MM) {
  let s0 = r[src0], s1 = r[src1];
  if (h0) s0 >>>= 16;
  if (h1) s1 >>>= 16;
  s0 &= 0xffff; s1 &= 0xffff;
  const signedMode = mmod === 0 || mmod === 1 || mmod === 2 || mmod === 8 || mmod === 9 || mmod === 11 || mmod === 3;
  if (MM) s0 = sx(s0, 16);
  else if (signedMode) { s0 = sx(s0, 16); s1 = sx(s1, 16); }
  else if (!(mmod === 4 || mmod === 12 || mmod === 6)) throw new EmuError('multfunc mmod ' + mmod);
  let val = s0 * s1, sat = 0;
  if (!MM && (mmod === 0 || mmod === 2 || mmod === 1 || mmod === 3)) {
    if (val === 0x40000000) { val = mmod === 3 ? 0x7fffffff : 0x80000000; sat = 1; }
    else val *= 2;
  }
  // Sign extension: in signed modes (or MM) the 32-bit pattern is signed.
  if (MAC_SIGNED.has(mmod) || MM) { if (!sat) val = val | 0; } // keep a saturated 0x80000000 unsigned
  else val = val >>> 0;
  if (sat) val = val >>> 0;
  return [val, sat];
}
function extractMult(res, mmod, MM, fullword) {
  if (fullword) {
    switch (mmod) {
      case 0: case 8: return sat32(res) >>> 0;
      case 12: case 4: return (MM ? sat32(res) : satU32(res)) >>> 0;
      case 1: case 9: return sat32(res * 2) >>> 0;
    }
  } else {
    switch (mmod) {
      case 0: case 3: case 11: return sat16(rnd16(res));
      case 8: return sat16(res);
      case 4: return MM ? sat16(rnd16(res)) : satU16(rnd16(res));
      case 12: return MM ? sat16(res) : satU16(res);
      case 2: return sat16(trunc16(res));
      case 6: return MM ? sat16(trunc16(res)) : satU16(trunc16(res));
      case 1: return sat16(rnd16(res * 2));
      case 9: return sat16(res * 2);
    }
  }
  throw new EmuError('extract_mult mmod ' + mmod);
}
const accGet = (r, w, signed) => {
  const x = r[w === 0 ? A0X : A1X] & 0xff, lo = r[w === 0 ? A0W : A1W];
  return (signed ? sx(x, 8) : x) * 4294967296 + lo;
};
const accSet = (W, w, v) => { // v: integer Number in 40-bit range (wraps)
  const lo = ((v % 4294967296) + 4294967296) % 4294967296;
  W[w === 0 ? A0W : A1W] = lo;
  W[w === 0 ? A0X : A1X] = ((v - lo) / 4294967296) & 0xff;
};
function macfunc(r, W, which, op, h0, h1, src0, src1, mmod, MM, fullword) {
  const signed = MAC_SIGNED.has(mmod) || MM;
  let acc = accGet(r, which, signed);
  if (op !== 3) {
    const [res] = multfunc(r, h0, h1, src0, src1, mmod, MM);
    acc = op === 0 ? res : op === 1 ? acc + res : acc - res;
    const lo40 = -549755813888, hi40 = 549755813887;
    switch (mmod) {
      case 0: case 2: case 8: case 9: case 1:
        acc = acc < lo40 ? lo40 : acc > hi40 ? hi40 : acc; break;
      case 4: case 6:
        if (MM) acc = acc < lo40 ? lo40 : acc > hi40 ? hi40 : acc;
        else acc = acc < 0 ? 0 : acc > 0xffffffffff ? 0xffffffffff : acc;
        break;
      case 11: acc = acc < -0x80000000 ? -0x80000000 : acc > 0x7fffffff ? 0x7fffffff : acc; break;
      default: throw new EmuError('macfunc mmod ' + mmod);
    }
    accSet(W, which, acc);
  }
  return extractMult(acc, mmod, MM, fullword);
}

// ---------------------------------------------------------------- DAG (I/M/B/L) arithmetic
function dagadd(r, W, n, m) {
  const i = r[I + n], l = r[L + n], b = r[B + n];
  if (!l) { W[I + n] = i + m; return; }
  const M32 = m >>> 0, IM = i + M32, im32 = IM >>> 0, LB = l + b, lb32 = LB >>> 0, car = 4294967296;
  let res;
  if ((m | 0) < 0) {
    const iml32 = (i + M32 + l) >>> 0;
    res = (i & 0x80000000) || IM >= car ? (im32 < b ? iml32 : im32) : (im32 < b ? im32 : iml32);
  } else {
    const iml32 = (i + M32 - l) >>> 0;
    res = (IM >= car) === (LB >= car) ? (im32 < lb32 ? im32 : iml32) : (im32 < lb32 ? iml32 : im32);
  }
  W[I + n] = res;
}
function dagsub(r, W, n, m) {
  const i = r[I + n], l = r[L + n], b = r[B + n];
  if (!l) { W[I + n] = i - m; return; }
  const M32 = m >>> 0, mbar = ((~M32) + 1) >>> 0, IM = i + mbar, im32 = IM >>> 0;
  const LB = l + b, lb32 = LB >>> 0, car = 4294967296;
  let res;
  if ((m | 0) < 0) {
    const iml32 = (i + mbar - l) >>> 0;
    res = !!((i & 0x80000000) && IM >= car) === (LB >= car) ? (im32 < lb32 ? im32 : iml32) : (im32 < lb32 ? iml32 : im32);
  } else {
    const iml32 = (i + mbar + l) >>> 0;
    res = M32 === 0 || IM >= car ? (im32 < b ? iml32 : im32) : (im32 < b ? im32 : iml32);
  }
  W[I + n] = res;
}

// ---------------------------------------------------------------- the CPU
export class Cpu {
  constructor(mem) {
    this.mem = mem;
    this.r = new Uint32Array(NREGS);
    this.snap = new Uint32Array(NREGS);
    this.pc = 0;
    this.npc = -1;      // set by control flow
    this.extra = 0;     // extra cycles set by an instruction (branch outcome)
    this.cycles = 0;    // modelled core cycles
    this.insns = 0;     // issued instructions (a parallel bundle counts once)
    this.cache = new Map();
    this.traps = new Map(); // address -> (cpu) => void   (HLE: OS functions, return sentinels)
    this.profile = null;    // Map pc -> cycles when profiling
    this.sys = null;        // full-system model (CEC, events) when booting the OS; null for machines
    this.cyclesBase = 0;    // CYCLES register = cycles - cyclesBase
    this.cycles2 = 0;
    this.nextEvent = Infinity; // cycle count at which sys.events() must run
    this.irq = false;       // set by the CEC when an unmasked interrupt is deliverable
    this.idle = false;
    this.trace = null;      // Uint32Array(65536) ring of executed PCs when tracing
    this.traceAt = 0;
    this.onFetch = null;    // (pc, len) => void per issued instruction (cache models)
    this.bpPc = -1;         // second stop PC (a breakpoint for harnesses)
    this.stopPc = -1;       // runOs returns as soon as execution reaches this PC (function-call harness)
  }
  lastPcs(n = 64) { const t = this.trace; if (!t) return []; const out = []; for (let i = n; i > 0; i--) out.push(t[(this.traceAt - i) & 0xffff]); return out; }
  readCycles() { const v = this.cycles - this.cyclesBase; this.cycles2 = Math.floor(v / 4294967296) >>> 0; return v >>> 0; }
  writeCycles(v) { this.cyclesBase = this.cycles - (v >>> 0); }
  readReg(i) {
    if (i === ASTAT) return (this.r[ASTAT] & ~0x20) | (this.r[CC] << 5);
    if (i === A0X || i === A1X) return sx(this.r[i] & 0xff, 8) >>> 0;
    return this.r[i];
  }
  invalidate() { this.cache.clear(); }

  decodeAt(pc) {
    let ins = this.cache.get(pc);
    if (!ins) { ins = decode(this.mem, pc); this.cache.set(pc, ins); }
    return ins;
  }

  // Run until pc === stop (or a trap ends the run). Throws EmuError on faults.
  run(stop, maxInsns = 5e8) {
    const r = this.r, snap = this.snap, cache = this.cache, traps = this.traps, prof = this.profile;
    let pc = this.pc, n = 0;
    while (pc !== stop) {
      let ins = cache.get(pc);
      if (ins === undefined) {
        const trap = traps.get(pc);
        if (trap) { this.pc = pc; trap(this); pc = this.pc; continue; }
        try { ins = decode(this.mem, pc); } catch (e) {
          if (/unmapped/.test(e.message)) {
            const from = this.symbolize ? this.symbolize(r[RETS]) : hex(r[RETS]);
            throw this.fault(new EmuError(`jump to unmodelled address ${hex(pc)} (an OS function with no HLE?) — RETS ${hex(r[RETS])} ${from}`), pc);
          }
          throw this.fault(e, pc);
        }
        cache.set(pc, ins);
      }
      this.npc = -1; this.extra = 0;
      try {
        if (ins.par) { snap.set(r); ins.ex(this, snap, r); } else ins.ex(this, r, r);
      } catch (e) { throw this.fault(e, pc); }
      const cyc = ins.cyc + this.extra;
      this.cycles += cyc;
      if (prof) prof.set(pc, (prof.get(pc) || 0) + cyc);
      let next = this.npc;
      if (next < 0) {
        next = pc + ins.len;
        if (r[LC1] > 1 && pc === r[LB1]) next = r[LT1];
        else if (r[LC0] > 1 && pc === r[LB0]) next = r[LT0];
      }
      if (r[LC1] && pc === r[LB1]) { if (--r[LC1] === 0 && r[LC0] && pc === r[LB0]) r[LC0]--; }
      else if (r[LC0] && pc === r[LB0]) r[LC0]--;
      pc = next >>> 0;
      if (++n > maxInsns) throw new EmuError(`instruction budget exhausted (${maxInsns}) at ${hex(pc)} — runaway loop?`);
    }
    this.insns += n;
    this.pc = pc;
  }
  // Full-system loop: interrupts, events and IDLE. Runs until `until(cpu)` is true (checked
  // every 4096 instructions) or maxInsns. Hardware loops, decode cache and costs as run().
  runOs(maxInsns, until = null) {
    const r = this.r, snap = this.snap, cache = this.cache, sys = this.sys, prof = this.profile, trace = this.trace, fetch = this.onFetch;
    let pc = this.pc, n = 0;
    while (n < maxInsns) {
      if (pc === this.stopPc || pc === this.bpPc) break;
      if (this.cycles >= this.nextEvent) { this.pc = pc; sys.runDue(this); pc = this.pc; }
      if (this.irq) { this.pc = pc; sys.takeInterrupt(this); pc = this.pc; }
      if (this.idle) {
        if (this.irq) { this.idle = false; continue; }
        if (this.nextEvent === Infinity) throw this.fault(new EmuError('IDLE with no pending event: the system is dead'), pc);
        this.cycles = Math.max(this.cycles, this.nextEvent); n++; continue;
      }
      let ins = cache.get(pc);
      if (ins === undefined) {
        if ((pc >>> 19) === 0x80 && this.romTrap) { // 0x04000000..0x0407FFFF: boot-ROM HLE
          this.pc = pc; this.curPc = pc;
          try { this.romTrap(pc); } catch (e) { throw this.fault(e, pc); }
          pc = this.pc; n++; continue;
        }
        try { ins = decode(this.mem, pc); } catch (e) { throw this.fault(e, pc); }
        cache.set(pc, ins);
        this.mem.codePages[pc >>> 12] = 1;
      }
      this.npc = -1; this.extra = 0; this.curPc = pc; this.curLen = ins.len;
      if (trace) trace[this.traceAt++ & 0xffff] = pc;
      if (fetch) fetch(pc, ins.len);
      try {
        if (ins.par) { snap.set(r); ins.ex(this, snap, r); } else ins.ex(this, r, r);
      } catch (e) { throw this.fault(e, pc); }
      const cyc = ins.cyc + this.extra;
      this.cycles += cyc;
      if (prof) prof.set(pc, (prof.get(pc) || 0) + cyc);
      let next = this.npc;
      if (next < 0) {
        next = pc + ins.len;
        if (r[LC1] > 1 && pc === r[LB1]) next = r[LT1];
        else if (r[LC0] > 1 && pc === r[LB0]) next = r[LT0];
      }
      if (r[LC1] && pc === r[LB1]) { if (--r[LC1] === 0 && r[LC0] && pc === r[LB0]) r[LC0]--; }
      else if (r[LC0] && pc === r[LB0]) r[LC0]--;
      pc = next >>> 0;
      n++;
      if ((n & 4095) === 0 && until && (this.pc = pc, until(this))) break;
    }
    this.insns += n;
    this.pc = pc;
    return n;
  }
  // Called by Bus when code is overwritten: drop cached decodes of that 4 KiB page.
  invalidatePage(a) {
    const page = a >>> 12;
    for (const k of this.cache.keys()) if ((k >>> 12) === page || (((k + 8) >>> 12) === page)) this.cache.delete(k);
    this.mem.codePages[page] = 0;
  }
  fault(e, pc) {
    if (e instanceof EmuError && e.pc !== undefined) return e;
    const err = new EmuError(`${e.message} at pc ${hex(pc)}${this.symbolize ? ' (' + this.symbolize(pc) + ')' : ''}`);
    err.pc = pc;
    return err;
  }
}

// ---------------------------------------------------------------- decoder
// Each decoded instruction is {len, cyc, par, ex(cpu, R, W)}: R = registers read, W =
// registers written (the same array except inside a parallel bundle, where R is a snapshot so
// every slot sees pre-bundle values, like the hardware).
function bad(iw0, iw1, what) {
  const enc = iw1 === undefined ? hex(iw0) : `${hex(iw0)} ${hex(iw1)}`;
  throw new EmuError(`unimplemented Blackfin instruction ${enc} (${what})`);
}

export function decode(mem, pc) {
  const iw0 = mem.fetch16(pc);
  if ((iw0 & 0xc000) !== 0xc000) return { len: 2, cyc: 1, par: false, ...decode16(iw0, pc) };
  const iw1 = mem.fetch16(pc + 2);
  if ((iw0 & 0xf000) === 0xd000) return { len: 8, cyc: 1, par: false, ...decode64(mem, iw0, iw1, pc) };
  if ((iw0 & 0x0800) && (iw0 & 0xe800) !== 0xe800) { // parallel bundle: dsp32 || 16 || 16
    const s0 = decode32(iw0, iw1, pc);
    const s1 = decode16(mem.fetch16(pc + 4), pc + 4);
    const s2 = decode16(mem.fetch16(pc + 6), pc + 6);
    const a = s0.ex, b = s1.ex, d = s2.ex;
    return { len: 8, cyc: 1, par: true, ex: (c, R, W) => { a(c, R, W); b(c, R, W); d(c, R, W); } };
  }
  return { len: 4, cyc: 1, par: false, ...decode32(iw0, iw1, pc) };
}

const DONE = () => {};

// Blackfin+ 64-bit instructions (encodings per the Blackfin+ ISA as transcribed in
// github.com/hekar-lab/Ghidra-BlackFinPlus instr64/*.sinc): LdStAbs, LdImm, Jump32.
function decode64(mem, iw0, iw1, pc) {
  const iw2 = mem.fetch16(pc + 4), iw3 = mem.fetch16(pc + 6);
  const imm = ((iw1 << 16) | iw2) >>> 0;
  if ((iw0 & 0xffc0) === 0xda00) { // LDIMM: reg = imm32
    const d = (((iw0 >> 3) & 7) << 3) | (iw0 & 7);
    if (d < 32) return { ex: (c, R, W) => { W[d] = imm; } };
    return { ex: (c, R, W) => writeAny(c, W, d, imm) };
  }
  if (iw0 === 0xd800 && (iw3 & 0xf1b8) === 0) { // LdStAbs: [abs32] <-> reg
    const sz = (iw3 >> 10) & 3, w = (iw3 >> 9) & 1, z = (iw3 >> 6) & 1, reg = iw3 & 7, a = imm;
    if (!w) switch (sz) {
      case 0: { const d = z ? 8 + reg : reg; return { ex: (c, R, W) => { W[d] = c.mem.read32(a); } }; }
      case 1: return z ? { ex: (c, R, W) => { W[reg] = sx(c.mem.read16(a), 16); } } : { ex: (c, R, W) => { W[reg] = c.mem.read16(a); } };
      case 2: return z ? { ex: (c, R, W) => { W[reg] = sx(c.mem.read8(a), 8); } } : { ex: (c, R, W) => { W[reg] = c.mem.read8(a); } };
      case 3: return z ? { ex: (c, R, W) => { W[reg] = (R[reg] & 0xffff) | (c.mem.read16(a) << 16); } }
                       : { ex: (c, R, W) => { W[reg] = (R[reg] & 0xffff0000) | c.mem.read16(a); } };
    } else switch (sz) {
      case 0: { const s = z ? 8 + reg : reg; return { ex: (c, R) => c.mem.write32(a, R[s]) }; }
      case 1: if (!z) return { ex: (c, R) => c.mem.write16(a, R[reg]) }; break;
      case 2: if (!z) return { ex: (c, R) => c.mem.write8(a, R[reg]) }; break;
      case 3: if (z) return { ex: (c, R) => c.mem.write16(a, R[reg] >>> 16) }; break;
    }
    bad(iw0, iw1, `LdStAbs sz=${sz} w=${w} z=${z}`);
  }
  if ((iw0 & 0xfdfe) === 0xdc00 && iw3 === 0) { // JUMP / CALL abs32 (.A) or pc-relative 32
    const call = (iw0 >> 9) & 1, rel = iw0 & 1, target = rel ? (pc + (imm | 0)) >>> 0 : imm;
    return call ? { cyc: 1, ex: (c, R, W) => { W[RETS] = c.nextPc(pc, 8); c.npc = target; c.extra = 4; } }
                : { cyc: 1, ex: (c) => { c.npc = target; c.extra = 4; } };
  }
  bad(iw0, iw1, `64-bit 0x${iw0.toString(16)} ${iw1.toString(16)} ${iw2.toString(16)} ${iw3.toString(16)}`);
}

function decode16(iw0, pc) {
  if ((iw0 & 0xff00) === 0x0000) return progCtrl(iw0, pc);
  if ((iw0 & 0xffc0) === 0x0240) { // CaCTRL: PREFETCH/FLUSH/FLUSHINV/IFLUSH [P] / [P++] (no cache model; ++ = one 32-byte line)
    if (!((iw0 >> 5) & 1)) return { ex: DONE };
    const p = 8 + (iw0 & 7);
    return { ex: (c, R, W) => { W[p] = R[p] + 32; } };
  }
  if ((iw0 & 0xff80) === 0x0100) return pushPopReg(iw0);
  if ((iw0 & 0xfe00) === 0x0400) return pushPopMultiple(iw0);
  if ((iw0 & 0xfe00) === 0x0600) { // ccMV: IF [!]CC dst = src
    const T = (iw0 >> 8) & 1, d = (iw0 >> 7) & 1, s = (iw0 >> 6) & 1;
    const dst = (d << 3) | ((iw0 >> 3) & 7), src = (s << 3) | (iw0 & 7);
    return { ex: (c, R, W) => { if (R[CC] === T) W[dst] = R[src]; } };
  }
  if ((iw0 & 0xf800) === 0x0800) return ccFlag(iw0);
  if ((iw0 & 0xffe0) === 0x0200) { // CC2dreg
    const op = (iw0 >> 3) & 3, reg = iw0 & 7;
    if (op === 0) return { ex: (c, R, W) => { W[reg] = R[CC]; } };
    if (op === 1) return { ex: (c, R, W) => { W[CC] = R[reg] !== 0 ? 1 : 0; } };
    if (op === 2) return { ex: (c, R, W) => { W[reg] = R[CC] ^ 1; } }; // Blackfin+ Dreg = !CC
    if (op === 3 && reg === 0) return { ex: (c, R, W) => { W[CC] = R[CC] ^ 1; } };
    bad(iw0, undefined, 'CC2dreg');
  }
  if ((iw0 & 0xff00) === 0x0300) { // CC2stat: CC op= ASTAT[cbit] / ASTAT[cbit] op= CC
    const D = (iw0 >> 7) & 1, op = (iw0 >> 5) & 3, cbit = iw0 & 31, m = (1 << cbit) >>> 0;
    if (cbit === 5) bad(iw0, undefined, 'CC2stat CC = CC');
    if (!D) return { ex: (c, R, W) => {
      const p = (R[ASTAT] >>> cbit) & 1;
      W[CC] = op === 0 ? p : op === 1 ? R[CC] | p : op === 2 ? R[CC] & p : R[CC] ^ p;
    } };
    return { ex: (c, R, W) => {
      let p = (R[ASTAT] >>> cbit) & 1;
      p = op === 0 ? R[CC] : op === 1 ? p | R[CC] : op === 2 ? p & R[CC] : p ^ R[CC];
      W[ASTAT] = ((R[ASTAT] & ~m) | (p << cbit)) >>> 0;
    } };
  }
  if ((iw0 & 0xf000) === 0x1000) { // BRCC: IF [!]CC JUMP pcrel10 [(BP)]
    const T = (iw0 >> 11) & 1, Bp = (iw0 >> 10) & 1, target = (pc + sx(iw0 & 0x3ff, 10) * 2) >>> 0;
    const taken = Bp ? 4 : 8, notTaken = Bp ? 8 : 0;
    return { ex: (c, R) => { if (R[CC] === T) { c.npc = target; c.extra = taken; } else c.extra = notTaken; } };
  }
  if ((iw0 & 0xf000) === 0x2000) { // UJUMP: JUMP.S pcrel12
    const target = (pc + sx(iw0 & 0xfff, 12) * 2) >>> 0;
    return { ex: (c) => { c.npc = target; c.extra = 4; } };
  }
  if ((iw0 & 0xf000) === 0x3000) { // REGMV
    const gd = (iw0 >> 9) & 7, gs = (iw0 >> 6) & 7, dst = (gd << 3) | ((iw0 >> 3) & 7), src = (gs << 3) | (iw0 & 7);
    if (src < 32 && dst < 32) return { ex: (c, R, W) => { W[dst] = R[src]; } };
    return { ex: (c, R, W) => { writeAny(c, W, dst, readAny(c, R, src)); } };
  }
  if ((iw0 & 0xfc00) === 0x4000) return alu2op(iw0);
  if ((iw0 & 0xfe00) === 0x4400) { // PTR2op
    const opc = (iw0 >> 6) & 7, s = 8 + ((iw0 >> 3) & 7), d = 8 + (iw0 & 7);
    switch (opc) {
      case 0: return { ex: (c, R, W) => { W[d] = R[d] - R[s]; } };
      case 1: return { ex: (c, R, W) => { W[d] = R[s] << 2; } };
      case 3: return { ex: (c, R, W) => { W[d] = R[s] >>> 2; } };
      case 4: return { ex: (c, R, W) => { W[d] = R[s] >>> 1; } };
      case 6: return { ex: (c, R, W) => { W[d] = (R[d] + R[s]) << 1; } };
      case 7: return { ex: (c, R, W) => { W[d] = (R[d] + R[s]) << 2; } };
    }
    bad(iw0, undefined, 'PTR2op ' + opc);
  }
  if ((iw0 & 0xf800) === 0x4800) { // LOGI2op
    const opc = (iw0 >> 8) & 7, u = (iw0 >> 3) & 31, d = iw0 & 7, bit = (1 << u) >>> 0;
    switch (opc) {
      case 0: return { ex: (c, R, W) => { W[CC] = ((~R[d]) >>> u) & 1; } };
      case 1: return { ex: (c, R, W) => { W[CC] = (R[d] >>> u) & 1; } };
      case 2: return { ex: (c, R, W) => { const v = R[d] | bit; W[d] = v; flagsLogic(W, v); } };
      case 3: return { ex: (c, R, W) => { const v = R[d] ^ bit; W[d] = v; flagsLogic(W, v); } };
      case 4: return { ex: (c, R, W) => { const v = R[d] & ~bit; W[d] = v; flagsLogic(W, v); } };
      case 5: return { ex: (c, R, W) => { const v = ashr32(R[d], u); W[d] = v; flagsShift(W, v); } };
      case 6: return { ex: (c, R, W) => { const v = lshr32(R[d], u); W[d] = v; flagsShift(W, v); } };
      case 7: return { ex: (c, R, W) => { const v = shl32(R[d], u); W[d] = v; flagsShift(W, v); } };
    }
  }
  if ((iw0 & 0xf000) === 0x5000) { // COMP3op
    const opc = (iw0 >> 9) & 7, dst = (iw0 >> 6) & 7, s1 = (iw0 >> 3) & 7, s0 = iw0 & 7;
    switch (opc) {
      case 0: return { ex: (c, R, W) => { W[dst] = add32f(W, R[s0], R[s1], 1); } };
      case 1: return { ex: (c, R, W) => { W[dst] = sub32f(W, R[s0], R[s1], 1); } };
      case 2: return { ex: (c, R, W) => { const v = R[s0] & R[s1]; W[dst] = v; flagsLogic(W, v); } };
      case 3: return { ex: (c, R, W) => { const v = R[s0] | R[s1]; W[dst] = v; flagsLogic(W, v); } };
      case 4: return { ex: (c, R, W) => { const v = R[s0] ^ R[s1]; W[dst] = v; flagsLogic(W, v); } };
      default: {
        const sh = opc - 5, d = 8 + dst, a = 8 + s0, b = 8 + s1;
        return { ex: (c, R, W) => { W[d] = R[a] + (R[b] << sh); } };
      }
    }
  }
  if ((iw0 & 0xf800) === 0x6000 || (iw0 & 0xf800) === 0x6800) { // COMPI2opD / COMPI2opP
    const p = (iw0 & 0x0800) ? 8 : 0, op = (iw0 >> 10) & 1, imm = sx((iw0 >> 3) & 0x7f, 7), d = p + (iw0 & 7);
    if (op === 0) return { ex: (c, R, W) => { W[d] = imm; } };
    return p ? { ex: (c, R, W) => { W[d] = R[d] + imm; } } : { ex: (c, R, W) => { W[d] = add32f(W, R[d], imm, 1); } };
  }
  if ((iw0 & 0xf000) === 0x8000) return ldstPmod(iw0);
  if ((iw0 & 0xff60) === 0x9e60) { // dagMODim: I += M, I -= M (bit-reverse unsupported)
    const i = iw0 & 3, m = M + ((iw0 >> 2) & 3), op = (iw0 >> 4) & 1, br = (iw0 >> 7) & 1;
    if (br) bad(iw0, undefined, 'bit-reversed I += M (BREV)');
    return op === 0 ? { ex: (c, R, W) => dagadd(R, W, i, R[m]) } : { ex: (c, R, W) => dagsub(R, W, i, R[m]) };
  }
  if ((iw0 & 0xfff0) === 0x9f60) { // dagMODik
    const i = iw0 & 3, op = (iw0 >> 2) & 3, k = op < 2 ? 2 : 4;
    return op & 1 ? { ex: (c, R, W) => dagsub(R, W, i, k) } : { ex: (c, R, W) => dagadd(R, W, i, k) };
  }
  if ((iw0 & 0xfc00) === 0x9c00) return dspLdst(iw0);
  if ((iw0 & 0xf000) === 0x9000) return ldst(iw0);
  if ((iw0 & 0xfc00) === 0xb800) { // LDSTiiFP: [FP - n] <-> D/P reg
    const reg = iw0 & 15, off = sx(((iw0 >> 4) & 31) | 32, 6) * 4, W1 = (iw0 >> 9) & 1;
    return W1 ? { ex: (c, R) => c.mem.write32(R[FP] + off, R[reg]) } : { ex: (c, R, W) => { W[reg] = c.mem.read32(R[FP] + off); } };
  }
  if ((iw0 & 0xe000) === 0xa000) return ldstii(iw0);
  bad(iw0, undefined, '16-bit');
}

function progCtrl(iw0, pc) {
  const prgfunc = (iw0 >> 4) & 15, poprnd = iw0 & 15;
  if (prgfunc === 0 && poprnd === 0) return { ex: DONE }; // NOP
  if (prgfunc === 1 && poprnd === 0) return { ex: (c, R) => { c.npc = R[RETS]; c.extra = 4; } }; // RTS
  if (prgfunc === 2 && (poprnd === 3 || poprnd === 4)) return { cyc: 10, ex: DONE }; // CSYNC/SSYNC
  if (prgfunc === 3 && poprnd < 8) return { ex: (c, R, W) => { W[poprnd] = c.sys ? c.sys.cli(c) : 0; } }; // CLI Dreg
  if (prgfunc === 4 && poprnd < 8) return { cyc: 3, ex: (c, R) => { if (c.sys) c.sys.sti(c, R[poprnd]); } }; // STI Dreg
  if (prgfunc === 1 && poprnd >= 1 && poprnd <= 4) { // RTI / RTX / RTN / RTE
    const ivg = [0, -1, 3, 2, 0][poprnd];
    return { ex: (c) => { if (!c.sys) bad(iw0, undefined, 'RTI/RTX/RTN/RTE without a system model'); c.npc = c.sys.ret(c, ivg); c.extra = 4; } };
  }
  if (prgfunc === 2 && poprnd === 0) return { ex: (c) => { if (!c.sys) bad(iw0, undefined, 'IDLE'); c.idle = true; } }; // IDLE
  if (prgfunc === 2 && poprnd === 5) return { ex: (c) => { throw new EmuError('EMUEXCPT (emulator breakpoint)'); } };
  if (prgfunc === 9) return { cyc: 3, ex: (c) => { if (!c.sys) bad(iw0, undefined, 'RAISE'); c.sys.raise(c, poprnd); } }; // RAISE n
  if (prgfunc === 10) return { cyc: 3, ex: (c) => { if (!c.sys) bad(iw0, undefined, 'EXCPT'); c.npc = c.sys.exception(c, poprnd); } }; // EXCPT n
  const p = 8 + (poprnd & 7);
  if (prgfunc === 5 && poprnd < 8) return { ex: (c, R) => { c.npc = R[p]; c.extra = 4; } }; // JUMP (P)
  if (prgfunc === 6 && poprnd < 8) return { ex: (c, R, W) => { W[RETS] = c.nextPc(pc, 2); c.npc = R[p]; c.extra = 4; } }; // CALL (P)
  if (prgfunc === 7 && poprnd < 8) return { ex: (c, R, W) => { W[RETS] = c.nextPc(pc, 2); c.npc = (pc + R[p]) >>> 0; c.extra = 4; } }; // CALL (PC+P)
  if (prgfunc === 8 && poprnd < 8) return { ex: (c, R) => { c.npc = (pc + R[p]) >>> 0; c.extra = 4; } }; // JUMP (PC+P)
  if (prgfunc === 11 && poprnd < 6) return { cyc: 2, ex: (c, R, W) => { // TESTSET (P)
    const a = R[8 + poprnd], b = c.mem.read8(a); W[CC] = b === 0 ? 1 : 0; c.mem.write8(a, b | 0x80);
  } };
  bad(iw0, undefined, `ProgCtrl ${prgfunc}/${poprnd} (RTI/RTX/IDLE/RAISE/EXCPT are OS-level)`);
}
// hwloop_get_next_pc: a CALL at the bottom of a hardware loop returns to the loop top.
Cpu.prototype.nextPc = function (pc, len) {
  const r = this.r;
  if (r[LC1] > 1 && pc === r[LB1]) return r[LT1];
  if (r[LC0] > 1 && pc === r[LB0]) return r[LT0];
  return pc + len;
};

function pushPopReg(iw0) {
  const Wb = (iw0 >> 6) & 1, idx = (((iw0 >> 3) & 7) << 3) | (iw0 & 7);
  if (Wb) return { ex: (c, R, W) => { // [--SP] = reg
    const sp = R[SP] - 4;
    c.mem.write32(sp, readAny(c, R, idx)); W[SP] = sp;
    if (idx === RETI && c.sys) c.sys.pushReti(c);
  } };
  return { ex: (c, R, W) => { // reg = [SP++]
    const v = c.mem.read32(R[SP]);
    writeAny(c, W, idx, v);
    W[SP] = R[SP] + 4;
    if (idx === RETI && c.sys) c.sys.popReti(c);
  } };
}
function pushPopMultiple(iw0) {
  const d = (iw0 >> 8) & 1, p = (iw0 >> 7) & 1, Wb = (iw0 >> 6) & 1, dr = (iw0 >> 3) & 7, pr = iw0 & 7;
  const n = (d ? 8 - dr : 0) + (p ? 6 - pr : 0);
  if (Wb) return { cyc: Math.max(1, n), ex: (c, R, W) => {
    let sp = R[SP];
    if (d) for (let i = dr; i < 8; i++) { sp -= 4; c.mem.write32(sp, R[i]); }
    if (p) for (let i = pr; i < 6; i++) { sp -= 4; c.mem.write32(sp, R[8 + i]); }
    W[SP] = sp;
  } };
  return { cyc: Math.max(1, n), ex: (c, R, W) => {
    let sp = R[SP];
    if (p) for (let i = 5; i >= pr; i--) { W[8 + i] = c.mem.read32(sp); sp += 4; }
    if (d) for (let i = 7; i >= dr; i--) { W[i] = c.mem.read32(sp); sp += 4; }
    W[SP] = sp;
  } };
}
function ccFlag(iw0) {
  const x = iw0 & 7, y = (iw0 >> 3) & 7, G = (iw0 >> 6) & 1, opc = (iw0 >> 7) & 7, Iimm = (iw0 >> 10) & 1;
  if (opc > 4) { // CC = A0 ==/</<= A1
    return { ex: (c, R, W) => {
      const a0 = accGet(R, 0, true), a1 = accGet(R, 1, true);
      W[CC] = (opc === 5 ? a0 === a1 : opc === 6 ? a0 < a1 : a0 <= a1) ? 1 : 0;
    } };
  }
  const s = G ? 8 + x : x, isSigned = opc < 3;
  const imm = Iimm ? (isSigned ? sx(y, 3) : y) : null, t = G ? 8 + y : y;
  const cmp = [
    (a, b) => (a | 0) === (b | 0), (a, b) => (a | 0) < (b | 0), (a, b) => (a | 0) <= (b | 0),
    (a, b) => (a >>> 0) < (b >>> 0), (a, b) => (a >>> 0) <= (b >>> 0),
  ][opc];
  if (G) return Iimm ? { ex: (c, R, W) => { W[CC] = cmp(R[s], imm) ? 1 : 0; } }
                     : { ex: (c, R, W) => { W[CC] = cmp(R[s], R[t]) ? 1 : 0; } };
  // Data-register compares also set AZ, AN, AC0 (sim/bfin decode_CCflag_0).
  const flagCmp = (W, a, b) => {
    a >>>= 0; b >>>= 0;
    const res = (a - b) >>> 0, ov = ((a ^ b) & (res ^ a)) >>> 31, az = res === 0, ac0 = b <= a;
    const an = isSigned ? ((res >>> 31) ^ ov) === 1 : b > a;
    W[ASTAT] = (W[ASTAT] & ~(F_NZ | F_AC0 | F_AC0C)) | (az ? F_AZ : 0) | (an ? F_AN : 0) | (ac0 ? F_AC0 | F_AC0C : 0);
    W[CC] = (opc === 0 ? az : opc === 1 ? an : opc === 2 ? an || az : opc === 3 ? !ac0 : !ac0 || az) ? 1 : 0;
  };
  const immU = Iimm ? imm >>> 0 : 0;
  return Iimm ? { ex: (c, R, W) => flagCmp(W, R[s], immU) } : { ex: (c, R, W) => flagCmp(W, R[s], R[t]) };
}
// DIVS / DIVQ (sim/bfin divs/divq): one quotient bit per step, AQ in ASTAT.
function divs(W, pquo, divisor) {
  const r = (pquo >>> 16) & 0xffff, aq = ((r ^ divisor) >> 15) & 1;
  W[ASTAT] = (W[ASTAT] & ~F_AQ) | (aq ? F_AQ : 0);
  const q = ((pquo << 1) | aq) >>> 0;
  return ((q & 0x1ffff) | (r << 17)) >>> 0;
}
function divq(W, pquo, divisor) {
  const af = (pquo >>> 16) & 0xffff;
  const r = (W[ASTAT] & F_AQ) ? (divisor + af) & 0xffff : (af - divisor) & 0xffff;
  const aq = ((r ^ divisor) >> 15) & 1;
  W[ASTAT] = (W[ASTAT] & ~F_AQ) | (aq ? F_AQ : 0);
  const q = ((pquo << 1) | (aq ^ 1)) >>> 0;
  return ((q & 0x1ffff) | (r << 17)) >>> 0;
}
function alu2op(iw0) {
  const opc = (iw0 >> 6) & 15, s = (iw0 >> 3) & 7, d = iw0 & 7;
  switch (opc) {
    case 0: return { ex: (c, R, W) => { const v = ashr32(R[d], R[s]); W[d] = v; flagsShift(W, v); } };        // >>>=
    case 1: return { ex: (c, R, W) => { const v = R[s] <= 31 ? R[d] >>> R[s] : 0; W[d] = v; flagsShift(W, v); } }; // >>=
    case 2: return { ex: (c, R, W) => { const v = shl32(R[d], R[s]); W[d] = v; flagsShift(W, v); } };          // <<=
    case 3: return { cyc: 3, ex: (c, R, W) => { W[d] = Math.imul(R[d], R[s]); } }; // *=
    case 4: return { ex: (c, R, W) => { W[d] = (R[d] + R[s]) << 1; } };         // (d + s) << 1
    case 5: return { ex: (c, R, W) => { W[d] = (R[d] + R[s]) << 2; } };
    case 8: return { ex: (c, R, W) => { W[d] = divq(W, R[d], R[s] & 0xffff); } };
    case 9: return { ex: (c, R, W) => { W[d] = divs(W, R[d], R[s] & 0xffff); } };
    case 10: return { ex: (c, R, W) => { const v = sx(R[s] & 0xffff, 16); W[d] = v; flagsLogic(W, v); } };     // .L (X)
    case 11: return { ex: (c, R, W) => { const v = R[s] & 0xffff; W[d] = v; flagsLogic(W, v); } };             // .L (Z)
    case 12: return { ex: (c, R, W) => { const v = sx(R[s] & 0xff, 8); W[d] = v; flagsLogic(W, v); } };        // .B (X)
    case 13: return { ex: (c, R, W) => { const v = R[s] & 0xff; W[d] = v; flagsLogic(W, v); } };               // .B (Z)
    case 14: return { ex: (c, R, W) => {
      const val = R[s] >>> 0, v = (-val) >>> 0; W[d] = v;
      let f = W[ASTAT] & ~(F_NZ | F_ACV);
      if (v === 0) f |= F_AZ; if (v >>> 31) f |= F_AN;
      if (val === 0x80000000) f |= F_V | F_VC | F_VS;
      if (val === 0) f |= F_AC0 | F_AC0C;
      W[ASTAT] = f;
    } };
    case 15: return { ex: (c, R, W) => { const v = ~R[s]; W[d] = v; flagsLogic(W, v); } };
  }
  bad(iw0, undefined, 'ALU2op ' + opc + ' (DIVS/DIVQ)');
}
function ldstPmod(iw0) {
  const Wb = (iw0 >> 11) & 1, aop = (iw0 >> 9) & 3, reg = (iw0 >> 6) & 7, idx = 8 + ((iw0 >> 3) & 7), ptr = 8 + (iw0 & 7);
  const post = ptr !== idx;
  const upd = (R, W, a) => { if (post) W[ptr] = a + R[idx]; };
  if (!Wb) switch (aop) {
    case 0: return { ex: (c, R, W) => { const a = R[ptr]; W[reg] = c.mem.read32(a); upd(R, W, a); } };
    case 1: return { ex: (c, R, W) => { const a = R[ptr]; W[reg] = (R[reg] & 0xffff0000) | c.mem.read16(a); upd(R, W, a); } };
    case 2: return { ex: (c, R, W) => { const a = R[ptr]; W[reg] = (R[reg] & 0xffff) | (c.mem.read16(a) << 16); upd(R, W, a); } };
    case 3: return { ex: (c, R, W) => { const a = R[ptr]; W[reg] = c.mem.read16(a); upd(R, W, a); } };
  } else switch (aop) {
    case 0: return { ex: (c, R, W) => { const a = R[ptr]; c.mem.write32(a, R[reg]); upd(R, W, a); } };
    case 1: return { ex: (c, R, W) => { const a = R[ptr]; c.mem.write16(a, R[reg]); upd(R, W, a); } };
    case 2: return { ex: (c, R, W) => { const a = R[ptr]; c.mem.write16(a, R[reg] >>> 16); upd(R, W, a); } };
    case 3: return { ex: (c, R, W) => { const a = R[ptr]; W[reg] = sx(c.mem.read16(a), 16); upd(R, W, a); } };
  }
}
function dspLdst(iw0) {
  const i = (iw0 >> 3) & 3, m = (iw0 >> 5) & 3, Wb = (iw0 >> 9) & 1, aop = (iw0 >> 7) & 3, reg = iw0 & 7;
  const step = aop === 3 ? null : m === 0 ? 4 : 2;
  const mod = aop === 0 ? (R, W) => dagadd(R, W, i, step) : aop === 1 ? (R, W) => dagsub(R, W, i, step)
    : aop === 2 ? () => {} : (R, W) => dagadd(R, W, i, R[M + m]);
  const kind = aop === 3 ? 0 : m; // 0 = 32-bit, 1 = .L, 2 = .H
  if (kind === 3) bad(iw0, undefined, 'dspLDST m=3');
  if (!Wb) {
    if (kind === 0) return { ex: (c, R, W) => { const a = R[I + i]; mod(R, W); W[reg] = c.mem.read32(a); } };
    if (kind === 1) return { ex: (c, R, W) => { const a = R[I + i]; mod(R, W); W[reg] = (R[reg] & 0xffff0000) | c.mem.read16(a); } };
    return { ex: (c, R, W) => { const a = R[I + i]; mod(R, W); W[reg] = (R[reg] & 0xffff) | (c.mem.read16(a) << 16); } };
  }
  if (kind === 0) return { ex: (c, R, W) => { const a = R[I + i]; mod(R, W); c.mem.write32(a, R[reg]); } };
  if (kind === 1) return { ex: (c, R, W) => { const a = R[I + i]; mod(R, W); c.mem.write16(a, R[reg]); } };
  return { ex: (c, R, W) => { const a = R[I + i]; mod(R, W); c.mem.write16(a, R[reg] >>> 16); } };
}
function ldst(iw0) {
  const sz = (iw0 >> 10) & 3, Wb = (iw0 >> 9) & 1, aop = (iw0 >> 7) & 3, Z = (iw0 >> 6) & 1, ptr = 8 + ((iw0 >> 3) & 7), reg = iw0 & 7;
  if (aop === 3 || sz === 3) bad(iw0, undefined, 'LDST');
  const step = aop === 0 ? 1 << (2 - sz) : aop === 1 ? -(1 << (2 - sz)) : 0;
  let op;
  if (!Wb) {
    if (sz === 0) { const d = Z ? 8 + reg : reg; op = (c, a, R, W) => { W[d] = c.mem.read32(a); }; }
    else if (sz === 1) op = Z ? (c, a, R, W) => { W[reg] = sx(c.mem.read16(a), 16); } : (c, a, R, W) => { W[reg] = c.mem.read16(a); };
    else op = Z ? (c, a, R, W) => { W[reg] = sx(c.mem.read8(a), 8); } : (c, a, R, W) => { W[reg] = c.mem.read8(a); };
  } else {
    if (sz === 0) { const s = Z ? 8 + reg : reg; op = (c, a, R) => c.mem.write32(a, R[s]); }
    else if (Z) bad(iw0, undefined, 'LDST store Z');
    else if (sz === 1) op = (c, a, R) => c.mem.write16(a, R[reg]);
    else op = (c, a, R) => c.mem.write8(a, R[reg]);
  }
  if (!step) return { ex: (c, R, W) => op(c, R[ptr], R, W) };
  return { ex: (c, R, W) => { const a = R[ptr]; op(c, a, R, W); W[ptr] = a + step; } };
}
function ldstii(iw0) {
  const reg = iw0 & 7, ptr = 8 + ((iw0 >> 3) & 7), off4 = (iw0 >> 6) & 15, op = (iw0 >> 10) & 3, Wb = (iw0 >> 12) & 1;
  const off = op === 0 || op === 3 ? off4 * 4 : off4 * 2;
  if (!Wb) switch (op) {
    case 0: return { ex: (c, R, W) => { W[reg] = c.mem.read32(R[ptr] + off); } };
    case 1: return { ex: (c, R, W) => { W[reg] = c.mem.read16(R[ptr] + off); } };
    case 2: return { ex: (c, R, W) => { W[reg] = sx(c.mem.read16(R[ptr] + off), 16); } };
    case 3: return { ex: (c, R, W) => { W[8 + reg] = c.mem.read32(R[ptr] + off); } };
  } else switch (op) {
    case 0: return { ex: (c, R) => c.mem.write32(R[ptr] + off, R[reg]) };
    case 1: return { ex: (c, R) => c.mem.write16(R[ptr] + off, R[reg]) };
    case 3: return { ex: (c, R) => c.mem.write32(R[ptr] + off, R[8 + reg]) };
  }
  bad(iw0, undefined, 'LDSTii');
}

function decode32(iw0, iw1, pc) {
  if ((iw0 & 0xf7ff) === 0xc003 && (iw1 & 0xfe00) === 0x1800) return { ex: DONE }; // MNOP
  if ((iw0 & 0xff80) === 0xe080) { // LoopSetup (+ Blackfin+ immediate count, LSETUPZ, LSETUPLEZ)
    const c = (iw0 >> 4) & 1, rop = (iw0 >> 5) & 3, soff = iw0 & 15, eoff = iw1 & 0x3ff, LCr = c ? LC1 : LC0;
    const lb = (pc + eoff * 2) >>> 0;
    if (rop === 2) { // LSETUP (end) LC = uimm10: loop top is the next instruction
      const n = ((soff << 6) | (iw1 >> 10)) >>> 0, lt = (pc + 4) >>> 0;
      return { ex: (cpu, R, W) => { W[LCr] = n; W[LCr + 1] = lt; W[LCr + 2] = lb; } };
    }
    const reg = (iw1 >> 12) & 7, lop = (iw1 >> 10) & 3, p = 8 + reg;
    if (lop === 3) bad(iw0, iw1, 'LSETUP lop=3');
    const lt = lop === 0 ? (pc + soff * 2) >>> 0 : (pc + 4) >>> 0;
    return { ex: (cpu, R, W) => {
      let n = R[LCr];
      if (rop === 1) n = R[p]; else if (rop === 3) n = R[p] >>> 1;
      W[LCr] = n; W[LCr + 1] = lt; W[LCr + 2] = lb;
      if (lop !== 0 && (lop === 1 ? n === 0 : (n | 0) <= 0)) { // zero-trip: skip the body
        W[LCr] = 0;
        cpu.npc = (lb + decode(cpu.mem, lb).len) >>> 0; cpu.extra = 4;
      }
    } };
  }
  if ((iw0 & 0xfc00) === 0xec00 && iw1 === 0) { // Blackfin+ LdStExcl (single core: always succeeds)
    const w = (iw0 >> 9) & 1, z = (iw0 >> 8) & 1, sz = (iw0 >> 6) & 3, ptr = 8 + ((iw0 >> 3) & 7), reg = iw0 & 7;
    if (!w) switch (sz) {
      case 0: if (!z) return { ex: (c, R, W) => { W[reg] = c.mem.read32(R[ptr]); } }; break;
      case 1: return z ? { ex: (c, R, W) => { W[reg] = sx(c.mem.read16(R[ptr]), 16); } } : { ex: (c, R, W) => { W[reg] = c.mem.read16(R[ptr]); } };
      case 2: return z ? { ex: (c, R, W) => { W[reg] = sx(c.mem.read8(R[ptr]), 8); } } : { ex: (c, R, W) => { W[reg] = c.mem.read8(R[ptr]); } };
      case 3: return z ? { ex: (c, R, W) => { W[reg] = (R[reg] & 0xffff) | (c.mem.read16(R[ptr]) << 16); } }
                       : { ex: (c, R, W) => { W[reg] = (R[reg] & 0xffff0000) | c.mem.read16(R[ptr]); } };
    } else {
      if (z) { if (sz === 3) return { ex: DONE }; } // SYNCEXCL
      else switch (sz) {
        case 0: return { ex: (c, R, W) => { c.mem.write32(R[ptr], R[reg]); W[CC] = 1; } };
        case 1: return { ex: (c, R, W) => { c.mem.write16(R[ptr], R[reg]); W[CC] = 1; } };
        case 2: return { ex: (c, R, W) => { c.mem.write8(R[ptr], R[reg]); W[CC] = 1; } };
        case 3: return { ex: (c, R, W) => { c.mem.write16(R[ptr], R[reg] >>> 16); W[CC] = 1; } };
      }
    }
    bad(iw0, iw1, 'LdStExcl');
  }
  if ((iw0 & 0xff00) === 0xe100) { // LDIMMhalf
    const Z = (iw0 >> 7) & 1, H = (iw0 >> 6) & 1, S = (iw0 >> 5) & 1, d = (((iw0 >> 3) & 3) << 3) | (iw0 & 7);
    if (H === 0 && S === 1 && Z === 0) { const v = sx(iw1, 16); return { ex: (c, R, W) => { W[d] = v; } }; }
    if (H === 0 && S === 0 && Z === 1) return { ex: (c, R, W) => { W[d] = iw1; } };
    if (H === 0 && S === 0 && Z === 0) return { ex: (c, R, W) => { W[d] = (R[d] & 0xffff0000) | iw1; } };
    if (H === 1 && S === 0 && Z === 0) return { ex: (c, R, W) => { W[d] = (R[d] & 0xffff) | (iw1 << 16); } };
    bad(iw0, iw1, 'LDIMMhalf');
  }
  if ((iw0 & 0xfe00) === 0xe200) { // CALLa: CALL/JUMP.L pcrel24
    const S = (iw0 >> 8) & 1, target = (pc + sx(((iw0 & 0xff) << 16) | iw1, 24) * 2) >>> 0;
    return S ? { ex: (c, R, W) => { W[RETS] = c.nextPc(pc, 4); c.npc = target; c.extra = 4; } }
             : { ex: (c) => { c.npc = target; c.extra = 4; } };
  }
  if ((iw0 & 0xfc00) === 0xe400) { // LDSTidxI: [P + imm16*scale]
    const Wb = (iw0 >> 9) & 1, Z = (iw0 >> 8) & 1, sz = (iw0 >> 6) & 3, ptr = 8 + ((iw0 >> 3) & 7), reg = iw0 & 7;
    const off = sx(iw1, 16) * (sz === 0 ? 4 : sz === 1 ? 2 : 1);
    if (sz === 3) bad(iw0, iw1, 'LDSTidxI');
    if (!Wb) {
      if (sz === 0) { const d = Z ? 8 + reg : reg; return { ex: (c, R, W) => { W[d] = c.mem.read32(R[ptr] + off); } }; }
      if (sz === 1) return Z ? { ex: (c, R, W) => { W[reg] = sx(c.mem.read16(R[ptr] + off), 16); } } : { ex: (c, R, W) => { W[reg] = c.mem.read16(R[ptr] + off); } };
      return Z ? { ex: (c, R, W) => { W[reg] = sx(c.mem.read8(R[ptr] + off), 8); } } : { ex: (c, R, W) => { W[reg] = c.mem.read8(R[ptr] + off); } };
    }
    if (sz === 0) { const s = Z ? 8 + reg : reg; return { ex: (c, R) => c.mem.write32(R[ptr] + off, R[s]) }; }
    if (Z) bad(iw0, iw1, 'LDSTidxI store Z');
    if (sz === 1) return { ex: (c, R) => c.mem.write16(R[ptr] + off, R[reg]) };
    return { ex: (c, R) => c.mem.write8(R[ptr] + off, R[reg]) };
  }
  if ((iw0 & 0xfffe) === 0xe800) { // LINK / UNLINK
    if ((iw0 & 1) === 0) {
      const size = iw1 * 4;
      return { cyc: 3, ex: (c, R, W) => {
        let sp = R[SP] - 4; c.mem.write32(sp, R[RETS]); sp -= 4; c.mem.write32(sp, R[FP]);
        W[FP] = sp; W[SP] = sp - size;
      } };
    }
    return { cyc: 2, ex: (c, R, W) => {
      const sp = R[FP]; W[FP] = c.mem.read32(sp); W[RETS] = c.mem.read32(sp + 4); W[SP] = sp + 8;
    } };
  }
  if ((iw0 & 0xf600) === 0xc000) return dsp32mac(iw0, iw1);
  if ((iw0 & 0xf600) === 0xc200) return dsp32mult(iw0, iw1);
  if ((iw0 & 0xf7c0) === 0xc400) return dsp32alu(iw0, iw1);
  if ((iw0 & 0xf7e0) === 0xc600 && (iw1 & 0x01c0) === 0) return dsp32shift(iw0, iw1);
  if ((iw0 & 0xf7e0) === 0xc680) return dsp32shiftimm(iw0, iw1);
  bad(iw0, iw1, '32-bit');
}

function macFields(iw0, iw1) {
  return {
    op1: iw0 & 3, w1: (iw0 >> 2) & 1, P: (iw0 >> 3) & 1, MM: (iw0 >> 4) & 1, mmod: (iw0 >> 5) & 15,
    w0: (iw1 >> 13) & 1, op0: (iw1 >> 11) & 3, h01: (iw1 >> 15) & 1, h11: (iw1 >> 14) & 1,
    h00: (iw1 >> 10) & 1, h10: (iw1 >> 9) & 1, dst: (iw1 >> 6) & 7, src0: (iw1 >> 3) & 7, src1: iw1 & 7,
  };
}
function dsp32mac(iw0, iw1) {
  const f = macFields(iw0, iw1);
  const { op1, w1, P, MM, mmod, w0, op0, h01, h11, h00, h10, dst, src0, src1 } = f;
  if ((w1 || w0) && mmod === 3) bad(iw0, iw1, 'MAC W32 write');
  if (((1 << mmod) & (P ? 0x131b : 0x1b5f)) === 0) bad(iw0, iw1, 'MAC mmod');
  return { ex: (c, R, W) => {
    let res = R[dst];
    // Both MACs read the pre-instruction accumulators: compute into a temp first.
    let out1 = 0, out0 = 0;
    const T = c.macTmp || (c.macTmp = new Uint32Array(65));
    T.set(R);
    if (w1 === 1 || op1 !== 3) out1 = macfunc(R, T, 1, op1, h01, h11, src0, src1, mmod, MM, P);
    if (w0 === 1 || op0 !== 3) out0 = macfunc(R, T, 0, op0, h00, h10, src0, src1, mmod, 0, P);
    W[A0X] = T[A0X]; W[A0W] = T[A0W]; W[A1X] = T[A1X]; W[A1W] = T[A1W];
    if (w1) { if (P) W[dst + 1] = out1; else res = (res & 0xffff) | (out1 << 16); }
    if (w0) { if (P) W[dst] = out0; else res = (res & 0xffff0000) | (out0 & 0xffff); }
    if (!P && (w0 || w1)) W[dst] = res;
  } };
}
function dsp32mult(iw0, iw1) {
  const { op1, w1, P, MM, mmod, w0, op0, h01, h11, h00, h10, dst, src0, src1 } = macFields(iw0, iw1);
  if (op1) return mult32(iw0, iw1, { op1, w1, P, MM, mmod, w0, op0, dst, src0, src1 });
  if (w1 === 0 && w0 === 0) bad(iw0, iw1, 'mult w');
  if (((1 << mmod) & (P ? 0x313 : 0x1b57)) === 0) bad(iw0, iw1, 'mult mmod');
  return { ex: (c, R, W) => {
    let res = R[dst];
    if (w1) {
      const [r] = multfunc(R, h01, h11, src0, src1, mmod, MM);
      const v = extractMult(r, mmod, MM, P);
      if (P) W[dst + 1] = v; else res = (res & 0xffff) | (v << 16);
    }
    if (w0) {
      const [r] = multfunc(R, h00, h10, src0, src1, mmod, 0);
      const v = extractMult(r, mmod, 0, P);
      if (P) W[dst] = v; else res = (res & 0xffff0000) | (v & 0xffff);
    }
    if (!P) W[dst] = res;
  } };
}
// Blackfin+ 32x32 multiply (MM=1: Mult32) and 72-bit A1:0 multiply-accumulate (MM=0: Mac32).
// With op1 != 0 the 4-bit mmod field is M (mixed) | U (unsigned) | I (integer) | TNS
// (fractional: truncate, else round; integer: no saturation). Signed fractional products
// are doubled. A1:0 = A1 (40-bit) * 2^32 + A0.W.
const B32 = 32n, M32n = 0xffffffffn;
function mult32(iw0, iw1, f) {
  const { w1, P, MM, mmod, w0, op0, dst, src0, src1 } = f;
  const Mx = (mmod >> 3) & 1, U = (mmod >> 2) & 1, Ig = (mmod >> 1) & 1, TNS = mmod & 1;
  if (w1 || (P && (dst & 1))) bad(iw0, iw1, `Blackfin+ 32-bit multiply w1/P mmod=${mmod} MM=${MM}`);
  if (MM && (!w0 || op0 !== 0)) bad(iw0, iw1, `Blackfin+ Mult32 w0=${w0} op0=${op0}`);
  // Fast paths (validated bit-exact against preview WASM in #2636 for (T)).
  if (MM && !P && mmod === 1) return { ex: (c, R, W) => { W[dst] = mulQ31(R[src0] | 0, R[src1] | 0); } };
  if (MM && !P && Ig && TNS && !Mx) return { ex: (c, R, W) => { W[dst] = Math.imul(R[src0], R[src1]); } };
  const s0 = (R) => BigInt(Mx || U ? R[src0] >>> 0 : R[src0] | 0);
  const s1 = (R) => BigInt(U && !Mx ? R[src1] >>> 0 : R[src1] | 0);
  const product = (R) => { let p = s0(R) * s1(R); if (!Mx && !U && !Ig) p <<= 1n; return p; };
  const satS = (v, bits) => { const hi = (1n << BigInt(bits - 1)) - 1n, lo = -(1n << BigInt(bits - 1)); return v > hi ? hi : v < lo ? lo : v; };
  const satU = (v, bits) => { const hi = (1n << BigInt(bits)) - 1n; return v > hi ? hi : v < 0n ? 0n : v; };
  const extract = (c, v, R, W) => { // v: BigInt full-precision value (product or accumulator)
    if (P) {
      let x = U ? satU(v, 64) : satS(v, 64);
      if (Ig && TNS) x = BigInt.asIntN(64, v);
      W[dst] = Number(x & M32n); W[dst + 1] = Number((x >> B32) & M32n);
      return;
    }
    let x;
    if (Ig) x = TNS ? BigInt.asIntN(32, v) : (U ? satU(v, 32) : satS(v, 32));
    else {
      if (TNS) x = v >> B32; // truncate (floor)
      else { // round at bit 31: biased if ASTAT.RND_MOD, else convergent
        const rem = v & M32n; x = v >> B32;
        if (rem > 0x80000000n || (rem === 0x80000000n && ((R[ASTAT] & 0x100) || (x & 1n)))) x += 1n;
      }
      x = U ? satU(x, 32) : satS(x, 32);
    }
    W[dst] = Number(x & M32n);
  };
  if (MM) return { cyc: P ? 2 : 1, ex: (c, R, W) => extract(c, product(R), R, W) };
  const accRead = (R) => (BigInt(sx(R[A1X] & 0xff, 8)) << 64n) | (BigInt(R[A1W] >>> 0) << B32) | BigInt(R[A0W] >>> 0);
  const accWrite = (W, v) => {
    v = BigInt.asIntN(72, v);
    W[A0W] = Number(v & M32n); W[A1W] = Number((v >> B32) & M32n); W[A1X] = Number((v >> 64n) & 0xffn); W[A0X] = 0;
  };
  const noSat = Ig && TNS;
  return { cyc: 1, ex: (c, R, W) => {
    let acc = accRead(R);
    if (op0 !== 3) {
      const p = product(R);
      acc = op0 === 0 ? p : op0 === 1 ? acc + p : acc - p;
      if (!noSat) acc = U ? satU(acc, 72) : satS(acc, 72);
      accWrite(W, acc);
    }
    if (w0) extract(c, acc, R, W);
  } };
}
function dsp32alu(iw0, iw1) {
  const aopcde = iw0 & 31, HL = (iw0 >> 5) & 1, aop = (iw1 >> 14) & 3, s = (iw1 >> 13) & 1, x = (iw1 >> 12) & 1;
  const dst0 = (iw1 >> 9) & 7, dst1 = (iw1 >> 6) & 7, src0 = (iw1 >> 3) & 7, src1 = iw1 & 7;
  const h = (v) => v >>> 16, l = (v) => v & 0xffff;
  if (aopcde === 0 && HL === 0 && s === 0) { // dst = src0 +|+ / +|- / -|+ / -|- src1 (wrapping)
    return { ex: (c, R, W) => {
      const a = R[src0], b = R[src1];
      const t0 = ((aop & 2 ? h(a) - h(b) : h(a) + h(b)) & 0xffff), t1 = ((aop & 1 ? l(a) - l(b) : l(a) + l(b)) & 0xffff);
      W[dst0] = x ? (t1 << 16) | t0 : (t0 << 16) | t1;
    } };
  }
  if (aopcde === 0 && HL === 0 && s === 1) { // dst = src0 +|+ / +|- / -|+ / -|- src1 (S): each half saturated (#2739)
    return { ex: (c, R, W) => {
      const a = R[src0], b = R[src1], s16 = (v) => sx(v & 0xffff, 16);
      const t0 = sat16(aop & 2 ? s16(h(a)) - s16(h(b)) : s16(h(a)) + s16(h(b))), t1 = sat16(aop & 1 ? s16(l(a)) - s16(l(b)) : s16(l(a)) + s16(l(b)));
      W[dst0] = x ? (t1 << 16) | t0 : (t0 << 16) | t1;
    } };
  }
  if ((aopcde === 2 || aopcde === 3) && x === 0 && s === 0) { // dst.HL = src0.? +/- src1.?
    return { ex: (c, R, W) => {
      const a = aop & 2 ? h(R[src0]) : l(R[src0]), b = aop & 1 ? h(R[src1]) : l(R[src1]);
      const v = (aopcde === 2 ? a + b : a - b) & 0xffff;
      W[dst0] = HL ? (R[dst0] & 0xffff) | (v << 16) : (R[dst0] & 0xffff0000) | v;
      // Flags describe the operated half, not the preserved half of dst.
      // Stock's SVG scanline loops use a halfword subtraction then CC = AZ.
      const raw = aopcde === 2 ? sx(a, 16) + sx(b, 16) : sx(a, 16) - sx(b, 16);
      let f = W[ASTAT] & ~(F_NZ | F_V | F_VC);
      if (v === 0) f |= F_AZ;
      if (v & 0x8000) f |= F_AN;
      if (raw > 32767 || raw < -32768) f |= F_V | F_VC | F_VS;
      W[ASTAT] = f;
    } };
  }
  if (aopcde === 4 && x === 0 && HL === 0 && aop < 2 && s === 0) { // dst = src0 +/- src1 (32-bit, NS)
    return aop === 0 ? { ex: (c, R, W) => { W[dst0] = add32f(W, R[src0], R[src1], 1); } } : { ex: (c, R, W) => { W[dst0] = sub32f(W, R[src0], R[src1], 1); } };
  }
  if (aopcde === 4 && x === 0 && HL === 0 && aop < 2 && s === 1) { // (S) saturating
    return { ex: (c, R, W) => { const a = R[src0] | 0, b = R[src1] | 0; W[dst0] = sat32(aop === 0 ? a + b : a - b); } };
  }
  if (aopcde === 7 && x === 0 && HL === 0) {
    if (aop === 0 && s === 0) return { ex: (c, R, W) => { W[dst0] = Math.max(R[src0] | 0, R[src1] | 0); } };
    if (aop === 1 && s === 0) return { ex: (c, R, W) => { W[dst0] = Math.min(R[src0] | 0, R[src1] | 0); } };
    if (aop === 2 && s === 0) return { ex: (c, R, W) => { const v = R[src0] | 0; W[dst0] = v === -0x80000000 ? 0x7fffffff : Math.abs(v); } };
    if (aop === 3) return { ex: (c, R, W) => { const v = R[src0] | 0; W[dst0] = v === -0x80000000 ? (s ? 0x7fffffff : v) : -v; } };
  }
  if (aopcde === 6 && x === 0 && s === 0 && HL === 0) { // 2x16 vector MAX/MIN/ABS
    const s16 = (v) => sx(v & 0xffff, 16);
    const pack = (hi, lo) => ((hi & 0xffff) << 16) | (lo & 0xffff);
    if (aop === 0) return { ex: (c, R, W) => { const a = R[src0], b = R[src1]; W[dst0] = pack(Math.max(s16(a >>> 16), s16(b >>> 16)), Math.max(s16(a), s16(b))); } };
    if (aop === 1) return { ex: (c, R, W) => { const a = R[src0], b = R[src1]; W[dst0] = pack(Math.min(s16(a >>> 16), s16(b >>> 16)), Math.min(s16(a), s16(b))); } };
    if (aop === 2) return { ex: (c, R, W) => {
      const a = R[src0], abs = (v) => (v === -0x8000 ? 0x7fff : Math.abs(v));
      W[dst0] = pack(abs(s16(a >>> 16)), abs(s16(a)));
    } };
  }
  if (aopcde === 11 && x === 0 && aop === 0 && HL === 0 && s === 0) { // dst = (A0 += A1): A0 saturated to 40 bits, dst to 32 (#2739)
    return { ex: (c, R, W) => {
      let v = accGet(R, 0, true) + accGet(R, 1, true);
      v = v < -549755813888 ? -549755813888 : v > 549755813887 ? 549755813887 : v;
      accSet(W, 0, v);
      W[dst0] = (v > 0x7fffffff ? 0x7fffffff : v < -0x80000000 ? -0x80000000 : v) >>> 0;
    } };
  }
  if (aopcde === 11 && x === 0 && aop === 2 && HL === 0 && s === 0) { // A0 += A1
    return { ex: (c, R, W) => {
      let v = accGet(R, 0, true) + accGet(R, 1, true);
      v = v < -549755813888 ? -549755813888 : v > 549755813887 ? 549755813887 : v;
      accSet(W, 0, v);
    } };
  }
  if ((aopcde === 2 || aopcde === 3) && x === 0 && s === 1) { // dst.HL = src0.? +/- src1.? (S)
    return { ex: (c, R, W) => {
      const a = sx(aop & 2 ? R[src0] >>> 16 : R[src0] & 0xffff, 16), b = sx(aop & 1 ? R[src1] >>> 16 : R[src1] & 0xffff, 16);
      const raw = aopcde === 2 ? a + b : a - b, v = raw > 32767 ? 32767 : raw < -32768 ? -32768 : raw;
      W[dst0] = HL ? (R[dst0] & 0xffff) | ((v & 0xffff) << 16) : (R[dst0] & 0xffff0000) | (v & 0xffff);
      let f = W[ASTAT] & ~(F_NZ | F_V | F_VC);
      if (v === 0) f |= F_AZ; if (v < 0) f |= F_AN; if (v !== raw) f |= F_V | F_VC | F_VS;
      W[ASTAT] = f;
    } };
  }
  if (aopcde === 4 && x === 0 && HL === 0 && aop === 2) { // dst1 = src0 + src1, dst0 = src0 - src1
    return { ex: (c, R, W) => {
      const a = R[src0], b = R[src1];
      let p = add32f(W, a, b, 1), m = sub32f(W, a, b, 1);
      if (s) { p = sat32((a | 0) + (b | 0)) >>> 0; m = sat32((a | 0) - (b | 0)) >>> 0; }
      W[dst1] = p; W[dst0] = m;
    } };
  }
  if (aopcde === 8 && x === 0 && HL === 0) { // accumulator clear / copy / saturate
    if (s === 0 && aop < 2) { const w = aop; return { ex: (c, R, W) => accSet(W, w, 0) }; }
    if (s === 0 && aop === 2) return { ex: (c, R, W) => { accSet(W, 0, 0); accSet(W, 1, 0); } };
    if (aop === 3) { const d = s, from = s ^ 1; return { ex: (c, R, W) => accSet(W, d, accGet(R, from, true)) }; }
    return { ex: (c, R, W) => { // An = An (S): saturate to 32 bits, sign-extend
      for (const w of aop === 2 ? [0, 1] : [aop]) {
        let v = accGet(R, w, true); v = v > 0x7fffffff ? 0x7fffffff : v < -0x80000000 ? -0x80000000 : v; accSet(W, w, v);
      }
    } };
  }
  if (aopcde === 9 && x === 0) {
    const a = aop >> 1, AW = a ? A1W : A0W, AX = a ? A1X : A0X;
    if ((aop & 1) === 0 && s === 0 && HL === 0) return { ex: (c, R, W) => { W[AW] = (R[AW] & 0xffff0000) | (R[src0] & 0xffff); } };
    if ((aop & 1) === 0 && s === 0 && HL === 1) return { ex: (c, R, W) => { W[AW] = (R[AW] & 0xffff) | (R[src0] & 0xffff0000); } };
    if ((aop & 1) === 0 && s === 1 && HL === 0) return { ex: (c, R, W) => { W[AW] = R[src0]; W[AX] = (R[src0] | 0) < 0 ? 0xff : 0; } };
    if ((aop & 1) === 1 && s === 0 && HL === 0) return { ex: (c, R, W) => { W[AX] = R[src0] & 0xff; } };
  }
  if (aopcde === 10 && x === 0 && s === 0 && HL === 0 && aop < 2) { const AX = aop ? A1X : A0X; return { ex: (c, R, W) => { W[dst0] = (R[dst0] & 0xffff0000) | (sx(R[AX] & 0xff, 8) & 0xffff); } }; }
  if (aopcde === 12 && aop === 3 && x === 0 && s === 0) { // dst.HL = src0 (RND)
    return { ex: (c, R, W) => {
      let res = R[src0] | 0; const sb = res < 0; res = (res + 0x8000) | 0; const sa = res < 0;
      let ov = 0;
      if ((res >> 16) && sb !== sa) { ov = 1; res = sb ? 0x8000 : 0x7fff; } else res = (res >> 16) & 0xffff;
      W[dst0] = HL ? (R[dst0] & 0xffff) | (res << 16) : (R[dst0] & 0xffff0000) | (res & 0xffff);
      let f = W[ASTAT] & ~(F_NZ | F_V | F_VC); if ((res & 0xffff) === 0) f |= F_AZ; if (res & 0x8000) f |= F_AN; if (ov) f |= F_V | F_VC | F_VS; W[ASTAT] = f;
    } };
  }
  if (aopcde === 15 && aop === 3 && HL === 0 && x === 0 && s === 0) { // dst = -src (V), saturating
    return { ex: (c, R, W) => {
      const n = (v) => { v = -sx(v & 0xffff, 16); return v > 32767 ? 32767 : v; };
      W[dst0] = ((n(R[src0] >>> 16) & 0xffff) << 16) | (n(R[src0]) & 0xffff);
    } };
  }
  if (aopcde === 25 && HL === 0 && x === 0 && aop < 2) { // Blackfin+ dst = src0 +/- src1 + AC0 (- 1)
    return { ex: (c, R, W) => {
      const a = R[src0] >>> 0, b = R[src1] >>> 0, ci = (R[ASTAT] & F_AC0) ? 1 : 0;
      let raw, carry;
      if (aop === 0) { raw = a + b + ci; carry = raw > 0xffffffff; }
      else { raw = a - b + ci - 1; carry = raw >= 0; }
      let v = raw >>> 0;
      const sa = a >>> 31, sb = (aop ? ~b : b) >>> 31 & 1, sv = v >>> 31, ov = sa === sb && sv !== sa;
      if (s && ov) v = sa ? 0x80000000 : 0x7fffffff;
      W[dst0] = v;
      let f = W[ASTAT] & ~(F_NZ | F_ACV);
      if (v === 0) f |= F_AZ; if (v >>> 31) f |= F_AN; if (carry) f |= F_AC0 | F_AC0C; if (ov) f |= F_V | F_VC | F_VS;
      W[ASTAT] = f;
    } };
  }
  bad(iw0, iw1, `dsp32alu aopcde=${aopcde} aop=${aop} HL=${HL} s=${s} x=${x}`);
}
function dsp32shift(iw0, iw1) {
  const sopcde = iw0 & 31, sop = (iw1 >> 14) & 3, HLs = (iw1 >> 12) & 3, dst0 = (iw1 >> 9) & 7, src0 = (iw1 >> 3) & 7, src1 = iw1 & 7;
  if (sopcde === 5 && sop === 0) return { ex: (c, R, W) => { W[dst0] = (R[dst0] & 0xffff0000) | (signbits(R[src1], 32) & 0xffff); } };
  if (sopcde === 5 && sop === 1) return { ex: (c, R, W) => { W[dst0] = (R[dst0] & 0xffff0000) | (signbits(R[src1], 16) & 0xffff); } };
  if (sopcde === 2 && sop <= 2) { // dst = ASHIFT/LSHIFT src1 BY src0.L
    return { ex: (c, R, W) => {
      const sh = sx(R[src0] & 0x3f, 6), v = R[src1];
      let x;
      if (sh < 0) x = sop === 2 ? lshr32(v, -sh) : ashr32(v, -sh);
      else x = sop === 1 ? lshlSat32(v, sh) : shl32(v, sh);
      W[dst0] = x; flagsShift(W, x);
    } };
  }
  if (sopcde === 2 && sop === 3) return { ex: (c, R, W) => {
    const [v, cc] = rot32(R[src1], sx(R[src0] & 0x3f, 6), R[CC]); W[dst0] = v; W[CC] = cc;
  } };
  const sh6 = (v) => sx(v & 0x3f, 6);
  const half = (v, h) => (h ? v >>> 16 : v & 0xffff);
  const put16 = (R, W, d, hi, v) => { W[d] = hi ? (R[d] & 0xffff) | ((v & 0xffff) << 16) : (R[d] & 0xffff0000) | (v & 0xffff); };
  if (sopcde === 0 && sop <= 2) { // dst.HL = ASHIFT/LSHIFT src1.HL BY src0.L [(S)]
    return { ex: (c, R, W) => {
      const sh = sh6(R[src0]), v = half(R[src1], HLs & 1);
      let r;
      if (sop === 2) r = sh < 0 ? v >>> -sh : (v << sh) & 0xffff;
      else if (sh <= 0) r = (sx(v, 16) >> Math.min(16, -sh)) & 0xffff;
      else r = sop === 1 ? sat16(sx(v, 16) * 2 ** sh) : (v << sh) & 0xffff;
      put16(R, W, dst0, HLs & 2, r); flagsNZ(W, (r & 0xffff) << 16);
    } };
  }
  if (sopcde === 4 && HLs === 0) { // dst = PACK(src1.H/L, src0.H/L)
    return { ex: (c, R, W) => { W[dst0] = ((half(R[src1], sop & 2) << 16) | half(R[src0], sop & 1)) >>> 0; } };
  }
  if (sopcde === 10 && HLs === 0) {
    if (sop < 2) return { ex: (c, R, W) => { // EXTRACT (Z)/(X)
      const v = R[src0], len = v & 0x1f, mask = ((1 << len) - 1) >>> 0;
      let x = ((R[src1] >>> ((v >> 8) & 0x1f)) & mask) >>> 0;
      if (sop === 1 && len && (x & (1 << (len - 1)))) x = (x | ~mask) >>> 0;
      W[dst0] = x; flagsLogic(W, x);
    } };
    return { ex: (c, R, W) => { // DEPOSIT [(X)]
      const fg = R[src0], len = fg & 0x1f, shft = (fg >> 8) & 0x1f;
      let mask = ((1 << Math.min(16, len)) - 1) >>> 0, fgnd = (fg >>> 16) & mask;
      if (sop === 3) { mask = 0xffffffff; fgnd = sx((fgnd << (16 - len)) & 0xffff, 16) >> (16 - len); }
      const bg = ((R[src1] & ~(mask << shft)) | (fgnd << shft)) >>> 0;
      W[dst0] = bg; flagsLogic(W, bg);
    } };
  }
  bad(iw0, iw1, `dsp32shift sopcde=${sopcde} sop=${sop} HLs=${HLs}`);
}
function dsp32shiftimm(iw0, iw1) {
  const sopcde = iw0 & 31, sop = (iw1 >> 14) & 3, HLs = (iw1 >> 12) & 3, dst0 = (iw1 >> 9) & 7, src1 = iw1 & 7;
  const immag = (iw1 >> 3) & 0x3f, newimmag = (-(iw1 >> 3)) & 0x3f, bit8 = (iw1 >> 8) & 1;
  if (sopcde === 2 && HLs === 0) { // 32-bit shifts by immediate; AZ/AN set, V cleared (sim/bfin lshift/ashiftrt)
    const fx = (W, v) => { W[dst0] = v; flagsShift(W, v); };
    if (sop === 0) { const n = sx(newimmag, 6); return n < 0 ? { ex: (c, R, W) => fx(W, shl32(R[src1], -n)) } : { ex: (c, R, W) => fx(W, ashr32(R[src1], n)) }; }
    if (sop === 1) { const n = sx(immag, 6); return n < 0 ? { ex: (c, R, W) => fx(W, ashr32(R[src1], -n)) } : { ex: (c, R, W) => fx(W, lshlSat32(R[src1], n)) }; }
    if (sop === 2) { const n = sx(newimmag, 6); return n < 0 ? { ex: (c, R, W) => fx(W, shl32(R[src1], -n)) } : { ex: (c, R, W) => fx(W, lshr32(R[src1], n)) }; }
    if (sop === 3) { const n = sx(immag, 6); return { ex: (c, R, W) => { const [v, cc] = rot32(R[src1], n, R[CC]); W[dst0] = v; if (n) W[CC] = cc; } }; }
  }
  if (sopcde === 3 && HLs < 2 && (sop === 1 || (sop === 0 && bit8 === 0))) { // An = An >> / << imm (logical)
    const up = immag, dn = newimmag;
    return { ex: (c, R, W) => {
      let acc = accGet(R, HLs, false);
      const M40 = (1n << 40n) - 1n;
      if (sop === 0) acc = Number((BigInt(acc) << BigInt(up)) & M40);
      else acc = dn <= 32 ? Math.floor(acc / 2 ** dn) : Number((BigInt(acc) << BigInt(32 - (dn & 31))) & M40);
      accSet(W, HLs, acc);
    } };
  }
  if (sopcde === 3 && HLs < 2 && sop === 0 && bit8 === 1) { // An = An >>> imm
    const dn = newimmag;
    return { ex: (c, R, W) => { accSet(W, HLs, Math.floor(accGet(R, HLs, true) / 2 ** dn)); } };
  }
  if (sopcde === 0) { // 16-bit immediate shifts
    const put = (R, W, r) => { W[dst0] = HLs & 2 ? (R[dst0] & 0xffff) | ((r & 0xffff) << 16) : (R[dst0] & 0xffff0000) | (r & 0xffff); flagsNZ(W, (r & 0xffff) << 16); };
    const inp = (R) => (HLs & 1 ? R[src1] >>> 16 : R[src1] & 0xffff);
    if (sop === 0) return { ex: (c, R, W) => { const v = inp(R); put(R, W, newimmag > 16 ? (v << (16 - (newimmag & 15))) : sx(v, 16) >> Math.min(16, newimmag)); } };
    if (sop === 1 && !bit8) return { ex: (c, R, W) => { put(R, W, sat16(sx(inp(R), 16) * 2 ** immag)); } };
    if (sop === 1 && bit8) return { ex: (c, R, W) => { const v = inp(R); put(R, W, newimmag > 16 ? sat16(sx(v, 16) * 2 ** (32 - newimmag)) : sx(v, 16) >> newimmag); } };
    if (sop === 2 && bit8) return { ex: (c, R, W) => { put(R, W, newimmag >= 16 ? 0 : inp(R) >>> newimmag); } };
    if (sop === 2 && !bit8) return { ex: (c, R, W) => { put(R, W, immag >= 16 ? 0 : inp(R) << immag); } };
  }
  if (sopcde === 1 && HLs === 0) { // 2x16 vector immediate shifts
    const each = (f) => (c, R, W) => { const v = R[src1]; W[dst0] = (((f(v >>> 16) & 0xffff) << 16) | (f(v & 0xffff) & 0xffff)) >>> 0; };
    if (sop === 2 && bit8) { const n = sx(newimmag & 0x1f, 5); return { ex: each((h) => (n >= 16 ? 0 : h >>> n)) }; }
    if (sop === 2 && !bit8) { const n = sx(immag & 0x1f, 5); return { ex: each((h) => (n >= 16 ? 0 : h << n)) }; }
    if (sop === 1 && !bit8) { const n = sx(immag & 0x1f, 5); return { ex: each((h) => (n >= 0 ? sat16(sx(h, 16) * 2 ** n) : sx(h, 16) >> -n)) }; }
    if (sop === 0 || (sop === 1 && bit8)) { const n = newimmag & 0x1f; return { ex: each((h) => (n > 16 ? h << (16 - (n & 15)) : sx(h, 16) >> Math.min(16, n))) }; }
  }
  bad(iw0, iw1, `dsp32shiftimm sopcde=${sopcde} sop=${sop} HLs=${HLs}`);
}
