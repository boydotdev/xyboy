// High-level emulation of the BF70x on-chip L2 boot ROM (0x04000000, 512 KiB of mask ROM).
//
// The OS image does not contain the ROM, yet calls ~60 entry points in it ~6,000 times: the
// CCES C runtime lives there (memcpy/memset, integer and 64-bit division, IEEE single-precision
// soft float). No ROM dump or address table is published (the OP-Z notes in
// github.com/ioma8/opz-firmware-notes reached the same wall on the same chip family). Each entry
// below was identified from its call sites in the OS: argument setup (R0, R1, R2; 64-bit values
// in R1:R0 and R3:R2) and how the result is used. `confidence` records how sure that is:
//   'sure'   — upstream open-xy or the OP-Z notes name it, or the call sites admit one reading;
//   'likely' — consistent at every inspected site, but a sibling (signed/unsigned, div/mod) fits too.
// An unknown entry faults with its call site, so a gap is loud. Costs are rough cycle estimates.
import { EmuError, RETS, CC } from './cpu.mjs';

const f32 = new Float32Array(1), u32 = new Uint32Array(f32.buffer);
const fbits = (x) => { f32[0] = x; return u32[0]; };
const fval = (b) => { u32[0] = b >>> 0; return f32[0]; };
const s64 = (lo, hi) => (BigInt(hi | 0) << 32n) | BigInt(lo >>> 0);
const u64 = (lo, hi) => (BigInt(hi >>> 0) << 32n) | BigInt(lo >>> 0);
const set64 = (r, v) => { r[0] = Number(BigInt.asUintN(32, v)); r[1] = Number(BigInt.asUintN(32, v >> 32n)); };
const sdiv = (a, b) => (b === 0 ? 0 : (a / b) | 0);          // C truncation; /0 -> 0 (unknown on device)
const smod = (a, b) => (b === 0 ? a : a % b | 0);
const udiv = (a, b) => (b === 0 ? 0 : Math.floor((a >>> 0) / (b >>> 0)) >>> 0);
const umod = (a, b) => (b === 0 ? a >>> 0 : ((a >>> 0) % (b >>> 0)) >>> 0);
const ftoi = (x) => (Number.isNaN(x) ? 0 : x >= 2147483647 ? 0x7fffffff : x <= -2147483648 ? 0x80000000 : Math.trunc(x) | 0);

// name, confidence, cycles, fn(r, bus, cpu) where r = cpu.r (R0..R7 = r[0..7]).
export const ROM = {
  0x040201c4: ['memcpy(dst, src, n)', 'sure', (r, bus) => { copy(bus, r[0], r[1], r[2]); return 20 + (r[2] >>> 1); }],
  0x04020218: ['memmove(dst, src, n)', 'likely', (r, bus) => { copy(bus, r[0], r[1], r[2]); return 20 + (r[2] >>> 1); }],
  // Voice note-start copies 13 bytes between non-overlapping fields (0x8d519cdc); a 5-byte wrapper at 0x8c05592c passes R0/R1 through.
  0x040230c4: ['memcpy(dst, src, n) (string.h entry)', 'likely', (r, bus) => { copy(bus, r[0], r[1], r[2]); return 20 + (r[2] >>> 1); }],
  0x04022ea8: ['memset(dst, c, n)', 'sure', (r, bus) => { fill(bus, r[0], r[1] & 0xff, r[2]); return 20 + (r[2] >>> 2); }],
  0x04020a70: ['divmod32 signed: R0 = R0 / R1, R1 = R0 % R1', 'likely', (r) => { const a = r[0] | 0, b = r[1] | 0; r[0] = sdiv(a, b); r[1] = smod(a, b); return 40; }],
  0x04020b84: ['divmod32 unsigned: R0 = R0 / R1, R1 = R0 % R1', 'likely', (r) => { const a = r[0], b = r[1]; r[0] = udiv(a, b); r[1] = umod(a, b); return 40; }],
  0x04020920: ['divmod32 unsigned (ceil-divide sites: q + min(rem, 1))', 'likely', (r) => { const a = r[0], b = r[1]; r[0] = udiv(a, b); r[1] = umod(a, b); return 40; }],
  0x0402058c: ['div32 signed', 'sure', (r) => { r[0] = sdiv(r[0] | 0, r[1] | 0); return 40; }],        // libc: q = x/12; x - 12*q
  0x04020610: ['div32 unsigned', 'likely', (r) => { r[0] = udiv(r[0], r[1]); return 40; }],
  0x0402279c: ['mod32 signed', 'sure', (r) => { r[0] = smod(r[0] | 0, r[1] | 0); return 40; }],        // libc: (days + k) % 7 = tm_wday
  0x0402287c: ['mod32 unsigned', 'likely', (r) => { r[0] = umod(r[0], r[1]); return 40; }],          // CCLK % SCLK divisibility
  0x04020b22: ['div64 signed: R1:R0 = R1:R0 / R3:R2', 'sure', (r) => { const b = s64(r[2], r[3]); set64(r, b === 0n ? 0n : s64(r[0], r[1]) / b); return 120; }],
  0x04020c02: ['div64 unsigned: R1:R0 = R1:R0 / R3:R2', 'likely', (r) => { const b = u64(r[2], r[3]); set64(r, b === 0n ? 0n : u64(r[0], r[1]) / b); return 120; }],
  0x04021854: ['float = (float)int32', 'sure', (r) => { r[0] = fbits(r[0] | 0); return 30; }],
  0x040218a0: ['float = (float)uint32', 'likely', (r) => { r[0] = fbits(r[0] >>> 0); return 30; }],   // clock frequencies (25e6) -> float
  0x0402101c: ['uint32 = (unsigned)float (truncate)', 'likely', (r) => { const x = fval(r[0]); r[0] = Number.isNaN(x) || x <= 0 ? 0 : x >= 4294967295 ? 0xffffffff : Math.trunc(x) >>> 0; return 30; }], // (x + 0.5) -> unsigned
  0x04020fd8: ['int32 = (int)float (truncate)', 'sure', (r) => { r[0] = ftoi(fval(r[0])); return 30; }],
  0x040212cc: ['fract32 = float (Q31, saturating)', 'sure', (r) => { const v = fval(r[0]) * 2147483648; r[0] = ftoi(v); return 30; }],
  0x040218e2: ['float add', 'sure', (r) => { r[0] = fbits(fval(r[0]) + fval(r[1])); return 40; }],
  0x040218e0: ['float sub (R0 - R1)', 'sure', (r) => { r[0] = fbits(fval(r[0]) - fval(r[1])); return 40; }],
  0x04021ac0: ['float mul', 'sure', (r) => { r[0] = fbits(fval(r[0]) * fval(r[1])); return 40; }],
  0x040219e4: ['float div (R0 / R1)', 'sure', (r) => { r[0] = fbits(fval(r[0]) / fval(r[1])); return 200; }],
  // Float compares return their result in CC (printf's %g normalisation: x >= 1e7 divides by 10, x < 1e6 picks 6 digits).
  0x040217d0: ['CC = float R0 >= R1', 'likely', (r) => { r[CC] = fval(r[0]) >= fval(r[1]) ? 1 : 0; return 20; }],
  0x040217fc: ['CC = float R0 < R1', 'likely', (r) => { r[CC] = fval(r[0]) < fval(r[1]) ? 1 : 0; return 20; }],
  // libm (powf-style y*16 split: the stored integer part is reused, the fraction is not)
  0x0401adec: ['modff(x, float *ipart)', 'likely', (r, bus) => { const x = fval(r[0]), i = Math.trunc(x); bus.write32(r[1], fbits(i)); r[0] = fbits(x - i); return 30; }],
  0x040175a4: ['floorf', 'likely', (r) => { r[0] = fbits(Math.floor(fval(r[0]))); return 40; }],          // 0x8d5bd74c: (int)f(x), then (x - i + 0.005) * 100 = hundredths
  0x0401d7e0: ['sqrtf', 'likely', (r) => { r[0] = fbits(Math.sqrt(fval(r[0]))); return 60; }],         // 0x8d5074e2: f(sum/N) = RMS; 0x8d600c74: f(v/1024)*1024; reverb 0x11a033b8
  0x04016a40: ['expf', 'sure', (r) => { r[0] = fbits(Math.exp(fval(r[0]))); return 150; }],          // exp(ln(0.01)/(fs*t)) coefficients
  0x0401a76c: ['logf', 'likely', (r) => { r[0] = fbits(Math.log(fval(r[0]))); return 150; }],         // f(x)/f(2.0) = log2
  0x0401a450: ['log10f', 'sure', (r) => { r[0] = fbits(Math.log10(fval(r[0]))); return 150; }],      // *20 -> dB, clamped at -80
  0x0401cfb8: ['sinf', 'sure', (r) => { r[0] = fbits(Math.sin(fval(r[0]))); return 150; }],          // biquad alpha = sin(w0)*0.5/Q
  0x04015188: ['cosf', 'likely', (r) => { r[0] = fbits(Math.cos(fval(r[0]))); return 150; }],        // same w0 as sinf
  // Compiler switch dispatch, entered by JUMP: P0 = {N, N sorted case values, N targets, default}.
  0x04022a84: ['switch dispatch (R0 = value, P0 = table)', 'sure', (r, bus, cpu) => {
    const t = r[8] >>> 0, n = bus.read32(t), v = r[0] | 0;
    let target = bus.read32(t + 4 + 8 * n);
    for (let i = 0; i < n; i++) if ((bus.read32(t + 4 + 4 * i) | 0) === v) { target = bus.read32(t + 4 + 4 * n + 4 * i); break; }
    cpu.romJump = target >>> 0;
    return 8 + Math.ceil(Math.log2(n + 1)) * 4;
  }],
  // string.h (call-site evidence: path parsing with '/', ';', ':'; FAT 8.3 names; constant compares)
  0x0402319c: ['strchr(s, c)', 'sure', (r, bus) => { r[0] = strchr(bus, r[0], r[1] & 0xff); return 10; }],
  0x040231b4: ['strcmp(a, b)', 'likely', (r, bus) => { r[0] = strncmp(bus, r[0], r[1], Infinity); return 20; }],
  0x040232b4: ['strncmp(a, b, n)', 'likely', (r, bus) => { r[0] = strncmp(bus, r[0], r[1], r[2] >>> 0); return 20; }],
  0x04023238: ['strcpy(dst, src)', 'likely', (r, bus) => { const n = strlen(bus, r[1]); copy(bus, r[0], r[1], n + 1); return 10 + n; }],
  0x040232e4: ['strncpy(dst, src, n)', 'likely', (r, bus) => { const n = r[2] >>> 0, l = Math.min(strlen(bus, r[1]), n); copy(bus, r[0], r[1], l); fill(bus, r[0] + l, 0, n - l); return 10 + n; }],
  0x04023048: ['memchr(s, c, n)', 'likely', (r, bus) => { const c = r[1] & 0xff, n = r[2] >>> 0; let p = 0; for (let i = 0; i < n; i++) if (bus.read8(r[0] + i) === c) { p = (r[0] + i) >>> 0; break; } r[0] = p; return 10 + n; }],
  0x04023068: ['memcmp(a, b, n)', 'likely', (r, bus) => { r[0] = memcmp(bus, r[0], r[1], r[2] >>> 0); return 10 + r[2]; }],
  0x04023248: ['strspn(s, set)', 'likely', (r, bus) => { const set = new Set(); for (let i = 0; ; i++) { const c = bus.read8(r[1] + i); if (!c) break; set.add(c); } let n = 0; while (set.has(bus.read8(r[0] + n))) n++; r[0] = n; return 10 + n; }],
};

function strlen(bus, a) { let n = 0; while (bus.read8(a + n)) n++; return n; }
function strchr(bus, a, c) { for (let i = 0; ; i++) { const x = bus.read8(a + i); if (x === c) return (a + i) >>> 0; if (!x) return 0; } }
function strncmp(bus, a, b, n) {
  for (let i = 0; i < n; i++) { const x = bus.read8(a + i), y = bus.read8(b + i); if (x !== y) return (x - y) >>> 0; if (!x) return 0; }
  return 0;
}
function memcmp(bus, a, b, n) { for (let i = 0; i < n; i++) { const x = bus.read8(a + i), y = bus.read8(b + i); if (x !== y) return (x - y) >>> 0; } return 0; }

function copy(bus, d, s, n) {
  d >>>= 0; s >>>= 0; n >>>= 0;
  if (!n) return;
  const rd = bus.ram(d), rs = bus.ram(s);
  if (rd && rs && d + n <= rd.end && s + n <= rs.end) { rd.u8.set(rs.u8.slice(s - rs.base, s - rs.base + n), d - rd.base); if (bus.codePages[d >>> 12] || bus.codePages[(d + n) >>> 12]) for (let a = d & ~4095; a < d + n; a += 4096) if (bus.codePages[a >>> 12]) bus.codeWrite(a); return; }
  const tmp = new Uint8Array(n);
  for (let i = 0; i < n; i++) tmp[i] = bus.read8(s + i);
  for (let i = 0; i < n; i++) bus.write8(d + i, tmp[i]);
}
function fill(bus, d, c, n) {
  d >>>= 0; n >>>= 0;
  const rd = bus.ram(d);
  if (rd && d + n <= rd.end) { rd.u8.fill(c, d - rd.base, d - rd.base + n); return; }
  for (let i = 0; i < n; i++) bus.write8(d + i, c);
}

// Install ROM traps on a CPU. Unknown entries in the ROM window fault with context.
export function installRom(cpu, bus, { stats } = {}) {
  const counts = new Map();
  cpu.romTrap = (pc) => {
    const e = ROM[pc];
    const r = cpu.r;
    if (!e) {
      const err = new EmuError(`unknown boot-ROM function 0x${pc.toString(16)} called from 0x${(r[RETS] >>> 0).toString(16)} ` +
        `(R0=0x${(r[0] >>> 0).toString(16)} R1=0x${(r[1] >>> 0).toString(16)} R2=0x${(r[2] >>> 0).toString(16)} R3=0x${(r[3] >>> 0).toString(16)})`);
      err.romPc = pc;
      throw err;
    }
    const log = cpu.romLog;
    const args = log ? [r[0] >>> 0, r[1] >>> 0, r[2] >>> 0, r[3] >>> 0] : null;
    const cyc = e[2](r, bus, cpu) || 20;
    if (log) { log.push({ pc, from: r[RETS] >>> 0, args, ret: [r[0] >>> 0, r[1] >>> 0] }); if (log.length > 200) log.shift(); }
    counts.set(pc, (counts.get(pc) || 0) + 1);
    cpu.cycles += cyc + 5;
    if (cpu.romJump !== undefined) { cpu.pc = cpu.romJump; cpu.romJump = undefined; } else cpu.pc = r[RETS] >>> 0;
  };
  cpu.romCounts = counts;
}
export const romName = (pc) => (ROM[pc] ? ROM[pc][0] : null);
