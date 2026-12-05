#!/usr/bin/env node
// open-xy opxy/dsp.hpp helpers (task 2739): Blackfin path on the ISS vs the portable path on the
// host, word for word, over edge and seeded random inputs, plus ISS cycles per call against the
// plain C a machine writes today (tools/perfdeep/dsp_kernels.cpp). Exits non-zero on any mismatch.
//   bin/perf-deep dsp [--json FILE]       (or node tools/perfdeep/dsp.mjs)
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { SUPPORT, SDK, WORK, BASE, cxxFlags } from './build.mjs';
import { Session } from './iss.mjs';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const TC = path.join(SUPPORT, 'toolchain/bin');
const args = process.argv.slice(2);
const jsonAt = args.indexOf('--json'), jsonOut = jsonAt >= 0 ? args[jsonAt + 1] : null;

// ---- build both sides --------------------------------------------------------------------------
function build() {
  const src = path.join(HERE, 'dsp_kernels.cpp');
  const h = crypto.createHash('sha256');
  for (const f of [src, path.join(SDK, 'sdk/include/opxy/dsp.hpp'), path.join(SDK, 'sdk/include/opxy/types.hpp'),
    path.join(SDK, 'sdk/platform/blackfin/divide.s'), path.join(SDK, 'sdk/platform/blackfin/memory.cpp')]) h.update(fs.readFileSync(f));
  h.update(cxxFlags().join(' '));
  const dir = path.join(WORK, 'build', `dsp-${h.digest('hex').slice(0, 12)}`);
  if (!fs.existsSync(path.join(dir, 'done'))) {
    fs.mkdirSync(dir, { recursive: true });
    const run = (cmd, a) => execFileSync(cmd, a, { stdio: ['ignore', 'pipe', 'inherit'] });
    const objs = [];
    for (const [i, s] of [src, path.join(SDK, 'sdk/platform/blackfin/memory.cpp')].entries()) {
      run(path.join(TC, 'bfin-elf-g++'), [...cxxFlags(), `-I${SDK}/sdk/include`, '-S', s, '-o', path.join(dir, `unit${i}.s`)]);
      run(path.join(TC, 'bfin-elf-as'), ['-mcpu=bf707', '-o', path.join(dir, `unit${i}.o`), path.join(dir, `unit${i}.s`)]);
      objs.push(path.join(dir, `unit${i}.o`));
    }
    run(path.join(TC, 'bfin-elf-as'), ['-mcpu=bf707', '-o', path.join(dir, 'divide.o'), path.join(SDK, 'sdk/platform/blackfin/divide.s')]);
    run(path.join(TC, 'bfin-elf-ld'), [`-Ttext=0x${BASE.toString(16)}`, '-e', '0', '--no-check-sections', '-o', path.join(dir, 'mod.elf'), ...objs, path.join(dir, 'divide.o')]);
    run(path.join(TC, 'bfin-elf-objcopy'), ['-O', 'binary', path.join(dir, 'mod.elf'), path.join(dir, 'mod.bin')]);
    fs.writeFileSync(path.join(dir, 'syms.txt'), run(path.join(TC, 'bfin-elf-objdump'), ['-t', path.join(dir, 'mod.elf')]));
    fs.writeFileSync(path.join(dir, 'disasm.txt'), run(path.join(TC, 'bfin-elf-objdump'), ['-d', path.join(dir, 'mod.elf')]));
    fs.writeFileSync(path.join(dir, 'host.cpp'), `#include "${src}"\n${HOST_MAIN}`);
    run('clang++', ['-std=c++11', '-O2', '-Wall', '-Werror', `-I${SDK}/sdk/include`, path.join(dir, 'host.cpp'), '-o', path.join(dir, 'host')]);
    fs.writeFileSync(path.join(dir, 'done'), '');
  }
  const syms = new Map();
  let end = BASE;
  for (const l of fs.readFileSync(path.join(dir, 'syms.txt'), 'utf8').split('\n')) {
    const t = l.trim().split(/\s+/);
    if (t.length >= 4 && /^[0-9a-f]{8}$/.test(t[0])) { const a = parseInt(t[0], 16); syms.set(t[t.length - 1], a); }
  }
  const bin = fs.readFileSync(path.join(dir, 'mod.bin'));
  end = BASE + bin.length;
  return { dir, bin, end, syms, host: path.join(dir, 'host') };
}

// The host side reads jobs from a file and writes each job's output words.
const HOST_MAIN = String.raw`
#include <cstdio>
#include <cstring>
#include <vector>
typedef void (*Scalar)(const u32*, const u32*, const u32*, u32*, u32);
struct Entry { const char* name; Scalar f; };
#define E(n) {#n, k_##n}
static const Entry table[] = {E(add), E(mul16), E(min), E(max), E(clamp), E(add_sat), E(sub_sat), E(abs_sat), E(neg_sat),
  E(shift_sat), E(sign_bits), E(leading_zeros), E(pack), E(low), E(high), E(add2_sat), E(sub2_sat), E(min2), E(max2),
  E(mul_q15), E(mul2_q15), E(dot2), E(mul32), E(mul_high), E(reciprocal), E(divide)};
static u32 word(FILE* f) { u32 x = 0; if (fread(&x, 4, 1, f) != 1) return 0xffffffffu; return x; }
int main(int argc, char** argv) {
    FILE* in = fopen(argv[1], "rb"); FILE* out = fopen(argv[2], "wb");
    for (;;) {
        const u32 kind = word(in);
        if (kind == 0xffffffffu) break;
        if (kind == 0) {  // scalar: index, count, a, b, c
            const u32 index = word(in), count = word(in);
            std::vector<u32> a(count), b(count), c(count), o(count);
            if (count) { fread(a.data(), 4, count, in); fread(b.data(), 4, count, in); fread(c.data(), 4, count, in); }
            table[index].f(a.data(), b.data(), c.data(), o.data(), count);
            if (count) fwrite(o.data(), 4, count, out);
        } else {  // block: 1 crossfade / 2 dot16; length, mix, then a, b (length i16 each)
            const u32 length = word(in); const i32 mix = static_cast<i32>(word(in));
            std::vector<i16> a(length + 1), b(length + 1), o(length + 1);
            fread(a.data(), 2, length, in); fread(b.data(), 2, length, in);
            if (kind == 1) { k_crossfade(o.data(), a.data(), b.data(), length, mix); fwrite(o.data(), 2, length, out); }
            else { const i32 r = k_dot16(a.data(), b.data(), length); fwrite(&r, 4, 1, out); }
        }
    }
    fclose(out);
}
`;

// ---- inputs ------------------------------------------------------------------------------------
let seed = 0x2739;
const rnd = () => { seed ^= seed << 13; seed >>>= 0; seed ^= seed >>> 17; seed ^= seed << 5; seed >>>= 0; return seed; };
// Random words of every magnitude: a random right shift, a random sign.
const anyword = () => { const r = rnd(), s = rnd() & 31; const v = r >>> s; return (rnd() & 1 ? (0 - v) >>> 0 : v) >>> 0; };
const EDGE = [0, 1, 0xffffffff, 2, 0xfffffffe, 0x7fff, 0x8000, 0xffff8000, 0xffff, 0x10000, 0x7fffffff, 0x80000000,
  0x80000001, 0x7ffffffe, 0x12345678, 0xdeadbeef, 0xffff7fff, 0x7fff7fff, 0x80008000, 0x80007fff, 0x7fff8000,
  0x00017fff, 0x3fffffff, 0xc0000000, 0x40000000, 0x0000c000, 0x00004000];
const pairsOf = (xs, ys) => { const a = [], b = []; for (const x of xs) for (const y of ys) { a.push(x); b.push(y); } return [a, b]; };
const N = 6000;
function scalarInputs(name) {
  const [ea, eb] = pairsOf(EDGE, EDGE);
  let a = [...ea], b = [...eb], c = ea.map(() => anyword());
  for (let i = 0; i < N; i++) { a.push(anyword()); b.push(anyword()); c.push(anyword()); }
  if (name === 'shift_sat') b = b.map((x, i) => i < 63 * 27 ? ((i % 63) - 31) >>> 0 : (((x % 63) + 63) % 63 - 31) >>> 0),
    a = a.map((x, i) => i < 63 * 27 ? EDGE[Math.floor(i / 63)] : x);
  if (name === 'clamp') { // bounds in order for most, swapped for some
    for (let i = 0; i < a.length; i++) { let lo = b[i] | 0, hi = c[i] | 0; if (i % 7 && lo > hi) [lo, hi] = [hi, lo]; b[i] = lo >>> 0; c[i] = hi >>> 0; }
  }
  if (name === 'reciprocal') a = a.map((x) => x || 1);
  if (name === 'divide') {
    const ds = [1, 2, 3, 7, 10, 255, 256, 0xffff, 0x10000, 0x10001, 0x7fffffff, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff];
    const ns = [0, 1, 2, 0xfffffffe, 0xffffffff, 0x80000000, 0x7fffffff];
    a = []; c = [];
    for (const d of ds) for (const n of [...ns, d - 1 >>> 0, d, d + 1 >>> 0, (d * 2) >>> 0, (d * 2 - 1) >>> 0]) { a.push(n >>> 0); c.push(d >>> 0); }
    for (let i = 0; i < N; i++) { a.push(anyword()); c.push(anyword() || 1); }
    b = c.map((d) => Number(0xffffffffn / BigInt(d)));
  }
  return [a, b, c];
}
const SCALARS = ['add', 'mul16', 'min', 'max', 'clamp', 'add_sat', 'sub_sat', 'abs_sat', 'neg_sat', 'shift_sat', 'sign_bits',
  'leading_zeros', 'pack', 'low', 'high', 'add2_sat', 'sub2_sat', 'min2', 'max2', 'mul_q15', 'mul2_q15', 'dot2', 'mul32', 'mul_high',
  'reciprocal', 'divide'];
const BEFORE = new Set(['mul16', 'min', 'max', 'clamp', 'add_sat', 'sub_sat', 'abs_sat', 'neg_sat', 'shift_sat', 'sign_bits',
  'leading_zeros', 'dot2', 'mul32', 'mul_high', 'divide']);
const rnd16 = () => { const r = rnd(); const s = rnd() & 15; return ((r & 0xffff) << 16 >> 16) >> s; };
const edge16 = [-32768, 32767, 0, -1, 1, -32767];
function blockCases(kind) {
  const cases = [];
  const lengths = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 16, 31, 64, 65, 128, 255, 256];
  for (const length of lengths) for (let k = 0; k < 6; k++) {
    const mix = kind === 1 ? [0, 1, 32767, 16384, rnd() & 32767, rnd() & 32767][k] : 0;
    const gen = k === 0 ? () => edge16[rnd() % 6] : k === 1 ? () => (rnd() & 1 ? -32768 : 32767) : rnd16;
    const a = Array.from({ length }, gen), b = Array.from({ length }, k === 1 ? () => -32768 : gen);
    cases.push({ length, mix, a, b, misalign: k === 5 ? 2 : 0 });
  }
  if (kind === 1) for (const length of [512, 1024, 2048]) cases.push({ length, mix: 12345, a: Array.from({ length }, rnd16), b: Array.from({ length }, rnd16), misalign: 0 });
  return cases;
}

// ---- run ---------------------------------------------------------------------------------------
const b = build();
const s = new Session(b);
const writeWords = (at, xs) => { for (let i = 0; i < xs.length; i++) s.mem.write32(at + 4 * i, xs[i] >>> 0); };
const readWords = (at, n) => Array.from({ length: n }, (_, i) => s.mem.read32(at + 4 * i) >>> 0);
const jobs = [];  // host input
const mismatches = [];
let divideBad = 0;
const iss = [];   // ISS outputs, in job order (u32 words or i16 halfwords as bytes)
const report = { sdk: SDK, build: b.dir, helpers: {} };
const w32 = (x) => { const t = Buffer.alloc(4); t.writeUInt32LE(x >>> 0); return t; };

for (const [index, name] of SCALARS.entries()) {
  const [a, bb, c] = scalarInputs(name);
  const n = a.length;
  s.reset();
  const pa = s.dalloc(4 * n), pb = s.dalloc(4 * n), pc = s.dalloc(4 * n), po = s.dalloc(4 * n);
  writeWords(pa, a); writeWords(pb, bb); writeWords(pc, c);
  s.call(`k_${name}`, [pa, pb, pc, po, n]);
  const out = readWords(po, n);
  jobs.push(w32(0), w32(index), w32(n), Buffer.from(Uint32Array.from(a).buffer), Buffer.from(Uint32Array.from(bb).buffer), Buffer.from(Uint32Array.from(c).buffer));
  iss.push({ name, kind: 'words', out, inputs: [a, bb, c] });
  // Cycles per call: a 256-element run less an empty one (loop and load/store included).
  const cyc = (k) => (s.call(k, [pa, pb, pc, po, 256]) - s.call(k, [pa, pb, pc, po, 0])) / 256;
  report.helpers[name] = { cases: n, cycles: +cyc(`k_${name}`).toFixed(2) };
  if (BEFORE.has(name)) {
    const before = cyc(`c_${name}`);
    // The plain C must agree too (it is the "before" a lane replaces).
    s.call(`c_${name}`, [pa, pb, pc, po, n]);
    const plain = readWords(po, n);
    report.helpers[name].before = +before.toFixed(2);
    report.helpers[name].plainAgrees = plain.every((x, i) => x === out[i]);
  }
}
for (const [kind, name] of [[1, 'crossfade'], [2, 'dot16']]) {
  const cases = blockCases(kind);
  let cycles = 0, cbefore = 0;
  const costs = [];
  for (const cs of cases) {
    s.reset();
    const pa = s.dalloc(2 * cs.length + 8, 4) + cs.misalign, pb = s.dalloc(2 * cs.length + 8, 4) + cs.misalign, po = s.dalloc(2 * cs.length + 8, 4) + cs.misalign;
    cs.a.forEach((x, i) => s.mem.write16(pa + 2 * i, x & 0xffff)); cs.b.forEach((x, i) => s.mem.write16(pb + 2 * i, x & 0xffff));
    let out;
    if (kind === 1) {
      cycles = s.call('k_crossfade', [po, pa, pb, cs.length, cs.mix >>> 0]);
      out = Array.from({ length: cs.length }, (_, i) => s.mem.read16(po + 2 * i) & 0xffff);
      cbefore = s.call('c_crossfade', [po, pa, pb, cs.length, cs.mix >>> 0]);
    } else {
      cycles = s.call('k_dot16', [pa, pb, cs.length]); out = [s.r0];
      cbefore = s.call('c_dot16', [pa, pb, cs.length]);
    }
    if (!cs.misalign && cs.length >= 64 && (kind === 2 || cs.mix)) costs.push({ length: cs.length, cycles, before: cbefore });
    const words = [];
    for (const x of cs.a) words.push(x & 0xffff);
    jobs.push(w32(kind), w32(cs.length), w32(cs.mix), Buffer.from(Uint16Array.from(cs.a.map((x) => x & 0xffff)).buffer), Buffer.from(Uint16Array.from(cs.b.map((x) => x & 0xffff)).buffer));
    iss.push({ name, kind: kind === 1 ? 'halves' : 'words', out, inputs: [cs.length, cs.mix, cs.misalign] });
  }
  report.helpers[name] = { cases: cases.length, perLength: [...new Map(costs.map((c) => [c.length, c])).values()] };
}

// The SDK's own __udivsi3/__umodsi3/__divsi3/__modsi3 against the exact quotient and remainder.
{
  const ns = [], ds = [];
  const push = (n, d) => { if ((d >>> 0) === 0) return; ns.push(n >>> 0); ds.push(d >>> 0); };
  const near = (n, d) => { for (const x of [n - 1, n, n + 1]) if (x >= 0 && x <= 0xffffffff) push(x, d); };
  for (const d of [1, 2, 3, 5, 7, 63, 64, 65, 255, 256, 257, 0xffff, 0x10000, 0x10001, 0x3ffffff, 0x4000000, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff])
    for (const n of [0, 1, 2, 63, 64, 65, 0x7fffffff, 0x80000000, 0xfffffffe, 0xffffffff]) push(n, d);
  // Every seed interval's ends, at every alignment z, with quotients near their limits.
  for (let i = 0; i < 256; i++) for (const off of [0, 1, (1 << 23) - 1]) {
    const dn = (0x80000000 + i * (1 << 23) + off) >>> 0;
    for (let z = 6; z < 32; z += 1) {
      const d = Math.floor(dn / 2 ** z); if (!d) continue;
      near(0xffffffff, d); near(Math.floor(0xffffffff / d) * d, d); near(64 * d, d); near(63 * d, d);
    }
  }
  for (let i = 0; i < 400000; i++) { const n = anyword(), d = rnd() >>> (rnd() & 31); near(n, d || 1); }
  const n = ns.length;
  const q = ns.map((x, i) => Math.floor(x / ds[i])), r = ns.map((x, i) => x - q[i] * ds[i]);
  const sq = ns.map((x, i) => { const a = x | 0, b = ds[i] | 0; return a === -0x80000000 && b === -1 ? 0x80000000 : Math.trunc(a / b) >>> 0; });
  const sr = ns.map((x, i) => { const a = x | 0, b = ds[i] | 0; return b === -1 ? 0 : (a - Math.trunc(a / b) * b) >>> 0; });
  s.reset();
  const pa = s.dalloc(4 * n), pc = s.dalloc(4 * n), po = s.dalloc(4 * n);
  writeWords(pa, ns); writeWords(pc, ds);
  const results = {};
  for (const [k, want] of [['udiv', q], ['umod', r], ['sdiv', sq], ['smod', sr]]) {
    s.call(`c_${k}`, [pa, 0, pc, po, n]);
    const got = readWords(po, n);
    let bad = 0;
    for (let i = 0; i < n; i++) if (got[i] !== (want[i] >>> 0)) { if (bad < 5) mismatches.push(`${k}(0x${ns[i].toString(16)}, 0x${ds[i].toString(16)}) = 0x${got[i].toString(16)}, exact 0x${(want[i] >>> 0).toString(16)}`); bad++; }
    results[k] = bad;
  }
  // Cycles of one division by quotient width (the call included).
  const width = {};
  for (let i = 0; i < Math.min(n, 60000); i++) {
    const w = q[i] ? Math.floor(Math.log2(q[i])) + 1 : 0, c = s.call('c_udiv1', [ns[i], ds[i]]);
    (width[w] ||= []).push(c);
  }
  const byWidth = Object.fromEntries(Object.entries(width).map(([w, cs]) => [w, { mean: +(cs.reduce((a, b) => a + b, 0) / cs.length).toFixed(1), max: Math.max(...cs) }]));
  // The C ABI's callee-saved registers (R4..R7, P3..P5, FP) survive every path.
  let clobbered = 0;
  const saved = [4, 5, 6, 7, 11, 12, 13, 15];
  for (let i = 0; i < Math.min(n, 20000); i++) {
    saved.forEach((k, j) => { s.cpu.r[k] = (0x5a5a0000 + 17 * j + i) >>> 0; });
    s.call('__udivsi3', [ns[i], ds[i]]);
    if (saved.some((k, j) => s.cpu.r[k] !== ((0x5a5a0000 + 17 * j + i) >>> 0))) clobbered++;
  }
  results.calleeSavedClobbered = clobbered;
  report.divide = { cases: n, mismatches: results, cyclesByQuotientBits: byWidth };
  divideBad = Object.values(results).reduce((a, b) => a + b, 0);
}

// memset/memcpy: every size 0..70 at every alignment pair, overlapping copies included, against
// the byte loop's result (forward, one byte at a time).
{
  let bad = 0, cases = 0;
  const memCycles = {};
  s.reset();
  const base = s.dalloc(4096, 16);
  const fillRandom = () => { for (let i = 0; i < 512; i++) s.mem.write8(base + i, rnd() & 255); };
  const snapshot = () => Array.from({ length: 512 }, (_, i) => s.mem.read8(base + i));
  for (let size = 0; size <= 70; size++) for (let da = 0; da < 4; da++) {
    fillRandom(); let want = snapshot();
    const v = rnd() & 0x1ff;  // memset takes the low byte
    for (let i = 0; i < size; i++) want[64 + da + i] = v & 255;
    s.call('c_memset', [base + 64 + da, v, size]); cases++;
    if (snapshot().some((x, i) => x !== want[i])) { bad++; if (mismatches.length < 30) mismatches.push(`memset size ${size} align ${da}`); }
    for (let sa = 0; sa < 4; sa++) for (const gap of [200, 4, 8, -4, -8, 0, 1, -1, 5]) {
      if ((gap === 1 || gap === -1 || gap === 5) && sa !== da) continue;
      fillRandom(); want = snapshot();
      const src = 256 + sa, dst = gap === 200 ? 64 + da : src + gap;
      for (let i = 0; i < size; i++) want[dst + i] = want[src + i];  // forward byte loop, overlap and all
      s.call('c_memcpy', [base + dst, base + src, size]); cases++;
      if (snapshot().some((x, i) => x !== want[i])) { bad++; if (mismatches.length < 30) mismatches.push(`memcpy size ${size} dst ${dst} src ${src}`); }
    }
  }
  for (const size of [64, 1024, 13000]) {
    s.reset(); const d = s.dalloc(size + 64, 16), sr = s.dalloc(size + 64, 16);
    memCycles[size] = { memset: s.call('c_memset', [d, 0, size]), memcpy: s.call('c_memcpy', [d, sr, size]), memcpyMisaligned: s.call('c_memcpy', [d + 1, sr, size]) };
  }
  report.memory = { cases, bad, cycles: memCycles };
  divideBad += bad;
}

// Host side, then compare.
const inFile = path.join(b.dir, 'host-in.bin'), outFile = path.join(b.dir, 'host-out.bin');
fs.writeFileSync(inFile, Buffer.concat(jobs));
execFileSync(b.host, [inFile, outFile]);
const host = fs.readFileSync(outFile);
let at = 0, bad = divideBad;
for (const r of iss) {
  const n = r.out.length;
  let ok = true;
  for (let i = 0; i < n; i++) {
    const h = r.kind === 'halves' ? host.readUInt16LE(at + 2 * i) : host.readUInt32LE(at + 4 * i);
    if (h !== r.out[i]) {
      ok = false;
      if (mismatches.length < 20) mismatches.push(`${r.name}[${i}] inputs ${JSON.stringify(r.kind === 'words' && Array.isArray(r.inputs[0]) ? r.inputs.map((x) => '0x' + (x[i] >>> 0).toString(16)) : r.inputs)} iss 0x${r.out[i].toString(16)} host 0x${h.toString(16)}`);
    }
  }
  at += n * (r.kind === 'halves' ? 2 : 4);
  if (!ok) { bad++; report.helpers[r.name].mismatch = true; }
}
if (at !== host.length) { console.log(`host output length ${host.length} != expected ${at}`); bad++; }

const fmt = (x) => (x == null ? '' : String(x));
console.log(`opxy/dsp.hpp helpers: ISS (Blackfin path) vs host (portable path), SDK ${SDK}`);
console.log('helper'.padEnd(15) + 'cases'.padStart(7) + '  cycles/call  plain C  same as plain C');
for (const [name, h] of Object.entries(report.helpers)) {
  if (h.perLength) {
    console.log(`${name.padEnd(15)}${String(h.cases).padStart(7)}  ${h.mismatch ? 'MISMATCH' : 'exact'}; ` + h.perLength.map((c) => `n=${c.length}: ${c.cycles} (plain ${c.before})`).join(', '));
  } else {
    console.log(`${name.padEnd(15)}${String(h.cases).padStart(7)}  ${fmt(h.cycles).padStart(11)}  ${fmt(h.before).padStart(7)}  ${h.plainAgrees == null ? '' : h.plainAgrees ? 'yes' : 'NO'}${h.mismatch ? '  MISMATCH vs host' : ''}`);
  }
}
console.log(`SDK division (__udivsi3/__umodsi3/__divsi3/__modsi3): ${report.divide.cases} cases, mismatches ${JSON.stringify(report.divide.mismatches)}`);
console.log('  cycles per call by quotient bits: ' + Object.entries(report.divide.cyclesByQuotientBits).map(([w, c]) => `${w}:${c.mean}`).join(' '));
console.log(`SDK memset/memcpy: ${report.memory.cases} cases, ${report.memory.bad} differ from the byte loop; cycles ${JSON.stringify(report.memory.cycles)}`);
for (const m of mismatches) console.log('  ' + m);
if (jsonOut) fs.writeFileSync(jsonOut, JSON.stringify(report, null, 1) + '\n');
console.log(bad ? `\nDSP CHECK FAILED: ${bad} job(s) differ between the ISS and the host` : '\nDSP CHECK PASSED: every helper bit-exact, ISS = host');
process.exit(bad ? 1 : 0);
