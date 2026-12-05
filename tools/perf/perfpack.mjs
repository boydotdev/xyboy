// Generator for the SDK's stock-OS perf pack (open-xy build option `perfpack`, docs/perf-pack.md).
//
//   node tools/perf/perfpack.mjs --package PKG --sdk SDK [--plan OUT.json] [--dry-run]
//
// PKG is a package built WITHOUT the pack (tools/perfdeep scene package: core + our machines, pack
// off). The generator runs the full-OS scenes on the emulator, learns which stock DDR functions the
// audio block executes and how often each is entered and misses the L1 instruction cache, picks the
// functions worth moving into the free L2 SRAM, lays them out from 0x08030000 and writes into SDK:
//   profiles/opxy-1.2.0.json                        service `perfpack` and its hooks (replaced)
//   sdk/platform/opxy-1.2.0/perfpack_table.cpp       the relocation table (generated)
//   sdk/platform/opxy-1.2.0/perfpack_stubs.s         one entry stub per relocated function (generated)
// The runtime (perfpack.cpp, perfpack_hooks.s) is hand-written in the SDK. Only stock OS 1.2.0
// addresses are emitted; the selection evidence goes to --plan.
import fs from 'node:fs';
import path from 'node:path';
import { boot, hex, PACK_WINDOW } from './harness.mjs';
import { F, CTRL, AUDIO_INIT_CALL } from './stock.mjs';
import { attachCaches } from './cachesim.mjs';
import { extent, insn } from './reloc.mjs';
import { SCENES, prepareScene } from '../perfdeep/scene.mjs';
import { readLdr } from '../xyemu/ldr.mjs';

const args = Object.fromEntries(process.argv.slice(2).reduce((a, x, i, all) => (x.startsWith('--') ? a.concat([[x.slice(2), all[i + 1] && !all[i + 1].startsWith('--') ? all[i + 1] : true]]) : a), []));
const SDK = path.resolve(args.sdk || process.env.OPEN_XY_SDK);
const PKG = path.resolve(args.package);
const STOCK = path.join(process.env.OPXY_PRIVATE || path.join(process.env.HOME, 'Library/Application Support/OPXY-SDK/private'), 'stock-1.2.0/os.ldr');
const PROFILE = path.join(SDK, 'profiles/opxy-1.2.0.json');
const PLATFORM = path.join(SDK, 'sdk/platform/opxy-1.2.0');

// Where the copies go: the hole in the OP-XY's 256 KiB L2 (0x08000000-0x0803ffff) that OS 1.2.0
// never addresses (docs/perf-pack.md). Task 2754: the pack used to start at 0x08040000, past the end
// of the device's L2, and the OS did not boot; the emulator now faults there.
const [L2_BASE, L2_LIMIT] = PACK_WINDOW;
// Stock code the pack never touches (tooling/pipeline.py PROTECTED, DDR entries).
const PROTECTED = [[0x8c040ad4, 0x8c0d0d5c], [0x8d516fa4, 0x8d517174], [0x8d504b74, 0x8d504bd0], [0x8d506246, 0x8d50626c]];
// Selection: a function moves when the DDR instruction-cache fills it saves outweigh the two extra
// jumps (entry hook + stub) each entry from outside the moved set costs. FILL_GAIN is the assumed
// DDR-vs-L2 line-fill latency difference in core cycles, JUMP the cost of one taken jump. Neither
// is measured on the device; they only rank.
const FILL_GAIN = 30, JUMP = 5;  // an entry from outside costs JUMP.L to the stub + JUMP.A on

// Division call sites (docs/perf-pack.md): stock CALL.A into the boot ROM's divide helpers whose
// fast case is exact and cheap. 8d5b8876: divmod32 by the constant 100 (cents -> semitone) in the
// pitch path. 8d51254c / 8d5167b2: div64 whose dividend is zero in every observed block.
const DIVISIONS = [
  { address: 0x8d5b8876, rom: 0x04020a70, symbol: 'sdk_perfpack_divmod100', name: 'Perf pack: pitch divmod by 100, exact multiply for 0..32767 (else the ROM helper)' },
  { address: 0x8d51254c, rom: 0x04020b22, symbol: 'sdk_perfpack_div64_a', name: 'Perf pack: 64-bit divide, zero dividend returns at once (else the ROM helper)' },
  { address: 0x8d5167b2, rom: 0x04020b22, symbol: 'sdk_perfpack_div64_b', name: 'Perf pack: 64-bit divide, zero dividend returns at once (else the ROM helper)' },
];
const AUDIO_INIT = 0x8d4fef14;

const profile = JSON.parse(fs.readFileSync(PROFILE, 'utf8'));
const others = profile.patches.filter((p) => p.service !== 'perfpack');
const MODULE = [profile.module_base, profile.module_base + profile.reserved_bytes];
const os = path.join(PKG, 'candidate/os.ldr');
const layout = JSON.parse(fs.readFileSync(path.join(PKG, 'layout.json'), 'utf8')).machines;
const inStockCode = (a) => a >= 0x8c000000 && a < 0x90000000 && !(a >= MODULE[0] && a < MODULE[1]);

// 1. Coverage: every scene, warm, then 20 blocks with entries, transitions and the cache model.
const A = 0x080f0000, B = 0x080f0200;
const entries = new Set([F.render]);
const fills = new Map();      // pc -> DDR I-cache fills (summed over scenes, per block)
const transfers = new Map();  // 'from>to' -> count per block (non-fall-through arrivals)
let blocks = 0;
for (const [name, s] of Object.entries(SCENES)) {
  const m = boot(os); prepareScene(m, s, layout);
  for (let b = 0; b < 16; b++) m.call(F.render, [CTRL, A, B]);
  const st = attachCaches(m);
  for (let b = 0; b < 4; b++) m.call(F.render, [CTRL, A, B]);
  const fetch = m.cpu.onFetch;
  let prev = -1, prevNext = -1;
  m.cpu.onFetch = (pc, len) => {
    const before = st.i.ddr;
    fetch(pc, len);
    if (st.i.ddr !== before) fills.set(pc, (fills.get(pc) || 0) + st.i.ddr - before);
    if (pc !== prevNext) {
      if ((m.cpu.r[39] >>> 0) === prevNext) entries.add(pc);
      const k = prev + '>' + pc; transfers.set(k, (transfers.get(k) || 0) + 1);
    }
    prev = pc; prevNext = (pc + len) >>> 0;
  };
  const N = 20; for (let b = 0; b < N; b++) { prev = -1; prevNext = -1; m.call(F.render, [CTRL, A, B]); }
  blocks += N;
  console.error(`coverage: ${name}`);
}

// 2. Extents and eligibility, from the stock image (identical to the package outside the module).
const stockBus = boot(STOCK, 0).bus;
const stockBlocks = readLdr(STOCK).blocks;
const fileOffset = (a, n) => {
  const b = stockBlocks.filter((x) => x.target < a + n && a < x.target + x.count);
  if (b.length !== 1 || b[0].fill || a < b[0].target || a + n > b[0].target + b[0].count) throw new Error('unmapped ' + hex(a));
  return b[0].offset + 16 + a - b[0].target;
};
const bytesAt = (a, n) => Buffer.from(Array.from({ length: n }, (_, i) => stockBus.read8(a + i))).toString('hex');
const hookRanges = others.map((p) => [parseInt(p.address, 16), parseInt(p.address, 16) + p.length, p]);
const divisionSites = new Set(DIVISIONS.map((d) => d.address));
const candidates = [...entries].filter(inStockCode).sort((a, b) => a - b);
// A function can be copied when its extent is clean and other services' hooks inside it are
// re-aimable; it can also be hooked (all its callers sent to the copy) when its prologue can be
// displaced into a stub.
const fns = new Map(), rejected = [];
for (const e of candidates) {
  const f = extent(stockBus, e, entries);
  const why = [...f.bad], noHook = [];
  if (PROTECTED.some(([lo, hi]) => f.start < hi && lo < f.end)) why.push('protected');
  // Other services' hooks inside: each starts on an instruction and covers no branch site other
  // than its own first instruction.
  const sitesStatic = new Set(f.fixups.map((i) => i.pc));
  for (const [lo, hi] of hookRanges) {
    if (!(lo < f.end && f.start < hi)) continue;
    if (lo < f.start || !f.insns.has(lo)) why.push('hook off an instruction boundary');
    for (const x of sitesStatic) if (x > lo && x < hi) why.push('hook covers a branch');
  }
  // The entry hook displaces the first four or six bytes: whole, position-independent instructions.
  const reach = (a) => Math.abs(a - MODULE[0]) < (1 << 24) - 0x10000 && Math.abs(a - MODULE[1]) < (1 << 24) - 0x10000;
  if (!reach(f.start)) noHook.push('entry hook cannot reach the module');
  const displaced = [];
  for (let n = 0; n < 4;) { const i = insn(stockBus, f.start + n); displaced.push(i); n += i.len; }
  const n = displaced.reduce((k, i) => k + i.len, 0);
  if (![4, 6].includes(n) || displaced.some((i) => i.kind !== 'op')) noHook.push('prologue not displaceable');
  for (const i of f.insns.values()) for (const t of [i.target, i.top, i.bottom]) if (t > f.start && t < f.start + n) noHook.push('branch into the prologue');
  for (const [lo] of hookRanges) if (lo >= f.start && lo < f.start + n) noHook.push('hook on the entry');
  f.hookable = !noHook.length; f.prologue = n;
  if (why.length) rejected.push({ entry: hex(e), start: f.start, end: f.end, first: bytesAt(f.start, 8), why: [...new Set(why)] });
  else { fns.set(e, f); if (noHook.length) f.noHook = [...new Set(noHook)]; }
}

// 3. Selection. Each function is left in DDR (0), copied for the copies' own direct calls (1), or
// hooked (2: every caller enters the copy, through the entry stub unless it is a moved function's
// direct CALL/JUMP). The cycle model of a choice (lower is better): each DDR instruction-cache
// fill the copies take instead saves FILL_GAIN (a copy reached only from copies takes the share of
// its fills that its arrivals from copies bring); a stub entry costs two jumps; a 24-bit relative
// CALL/JUMP from a copy to code left outside L2 (L1, the module, stock DDR) goes through a
// trampoline, one jump.
const fnOfPc = new Map(); for (const f of fns.values()) for (const pc of f.insns.keys()) fnOfPc.set(pc, f.entry);
const owner = (pc) => fnOfPc.get(pc);
const gain = new Map();
for (const [pc, n] of fills) { const f = owner(pc); if (f !== undefined) gain.set(f, (gain.get(f) || 0) + n / blocks); }
const DIRECT = new Set(['call24', 'jump24', 'call32', 'jump32', 'callabs', 'jumpabs']);
const moves = [];  // [from function | undefined, from kind, to function | undefined, to is its entry, per block]
for (const [k, n] of transfers) {
  const [from, to] = k.split('>').map(Number);
  const g = owner(from), f = owner(to), kind = from >= 0x80000000 ? insn(stockBus, from).kind : 'l1';
  if (g !== undefined && g === f) continue;  // inside one function
  if (!(f !== undefined && fns.has(to)) && !(g !== undefined && (kind === 'call24' || kind === 'jump24'))) continue;
  moves.push([g, kind, f, f !== undefined && fns.has(to), n / blocks]);
}
const arrivalsAt = new Map();
for (const [, , f, entry, n] of moves) if (entry) arrivalsAt.set(f, (arrivalsAt.get(f) || 0) + n);
const cost = (S) => {
  let c = 0;
  const fromCopies = new Map();
  for (const [g, kind, f, entry, n] of moves) {
    const gIn = g !== undefined && S.get(g), direct = gIn && DIRECT.has(kind);
    const fs = f !== undefined ? S.get(f) || 0 : 0;
    if (entry && fs === 2 && !direct) c += n * 2 * JUMP;
    if (entry && fs && direct) fromCopies.set(f, (fromCopies.get(f) || 0) + n);
    if (gIn && (kind === 'call24' || kind === 'jump24') && !(entry && fs)) c += n * JUMP;
  }
  for (const [e, st] of S) {
    if (!st) continue;
    const share = st === 2 ? 1 : Math.min(1, (fromCopies.get(e) || 0) / (arrivalsAt.get(e) || 1));
    c -= (gain.get(e) || 0) * share * FILL_GAIN;
  }
  return c;
};
// Local search: start with everything that ran hooked where possible, then repeatedly take the
// single change of state that lowers the cost most.
let chosenState = new Map([...fns.keys()].map((e) => [e, fns.get(e).hookable ? 2 : 1]));
for (let best = cost(chosenState); ;) {
  let pick = null;
  for (const e of fns.keys()) for (const st of [0, 1, 2]) {
    if (st === chosenState.get(e) || (st === 2 && !fns.get(e).hookable)) continue;
    const t = new Map(chosenState); t.set(e, st);
    const c = cost(t); if (c < best - 1e-9) { best = c; pick = t; }
  }
  if (!pick) break;
  chosenState = pick;
}
const chosen = new Set([...chosenState].filter(([, st]) => st).map(([e]) => e));
for (const e of chosen) fns.get(e).displaced = chosenState.get(e) === 2 ? fns.get(e).prologue : 0;
const arrivals = moves.filter(([, , , entry]) => entry).map(([g, kind, f, , n]) => [DIRECT.has(kind) ? g : undefined, f, n]);
const tramps = () => moves.filter(([g, kind, f, entry]) => g !== undefined && chosen.has(g) && (kind === 'call24' || kind === 'jump24') && !(entry && chosen.has(f))).reduce((a, m) => a + m[4], 0);

// 4. Layout: copies packed from L2_BASE, each keeping its source address modulo 4.
const chosenFns = [...chosen].sort((a, b) => a - b).map((e) => fns.get(e));
let at = L2_BASE;
// Copies never share a 32-bit word (the runtime copies whole words).
for (const f of chosenFns) { at = ((at + 3) & ~3) + (f.start & 3); f.copy = at; at += f.end - f.start; }
// Sites the runtime re-aims: leaving relative branches, absolute calls/jumps to moved entries, and
// every other profile hook inside the function (its live bytes decide what to do).
for (const f of chosenFns) {
  const sites = new Map();
  for (const i of f.fixups) sites.set(i.pc, i);
  for (const i of f.insns.values()) if ((i.kind === 'callabs' || i.kind === 'jumpabs') && chosen.has(i.target)) sites.set(i.pc, i);
  for (const [lo] of hookRanges) if (lo >= f.start && lo < f.end) sites.set(lo, f.insns.get(lo));
  f.sites = [...sites.keys()].sort((a, b) => a - b);
}
const siteCount = chosenFns.reduce((n, f) => n + f.sites.length, 0);
const trampolines = (at + 7) & ~7, end = trampolines + 8 * siteCount;
if (end > L2_LIMIT) throw new Error('pack exceeds its L2 window');

const fromOutside = chosenFns.filter((f) => f.displaced).reduce((s, f) => s + arrivals.filter(([from, to]) => to === f.entry && !chosen.has(from)).reduce((a, [, , n]) => a + n, 0), 0);
const summary = {
  scenes: Object.keys(SCENES), blocks_per_scene: blocks / Object.keys(SCENES).length,
  executed_stock_functions: candidates.length, eligible: fns.size, chosen: chosenFns.length,
  copy_bytes: at - L2_BASE, l2: [hex(L2_BASE), hex(end)], sites: siteCount,
  ddr_fills_per_block_all_scenes: +[...fills.values()].reduce((a, n) => a + n / blocks, 0).toFixed(1),
  ddr_fills_per_block_moved: +chosenFns.reduce((a, f) => a + (gain.get(f.entry) || 0), 0).toFixed(1),
  entries_from_outside_per_block: +fromOutside.toFixed(1),
  trampoline_jumps_per_block: +tramps().toFixed(1), hooked: chosenFns.filter((f) => f.displaced).length,
  model_cycles_per_block_note: 'ideal-memory cost minus FILL_GAIN per saved DDR fill',
  model_cycles_per_block: Math.round(cost(chosenState)), model_fill_gain: FILL_GAIN,
};
console.error(summary);
for (const r of rejected) { r.fills_per_block = +[...fills].filter(([pc]) => pc >= r.start && pc < r.end).reduce((a, [, n]) => a + n / blocks, 0).toFixed(2); delete r.start; delete r.end; }
summary.ddr_fills_per_block_module = +[...fills].filter(([pc]) => pc >= MODULE[0] && pc < MODULE[1]).reduce((a, [, n]) => a + n / blocks, 0).toFixed(1);
const plan = {
  summary, rejected,
  functions: chosenFns.map((f) => ({ entry: hex(f.entry), bytes: f.end - f.start, copy: hex(f.copy), sites: f.sites.length,
    fills_per_block: +(gain.get(f.entry) || 0).toFixed(2),
    entries_from_outside: +arrivals.filter(([from, to]) => to === f.entry && !chosen.has(from)).reduce((a, [, , n]) => a + n, 0).toFixed(2) })),
  dropped: [...fns.keys()].filter((e) => !chosen.has(e)).map((e) => ({ entry: hex(e), fills_per_block: +(gain.get(e) || 0).toFixed(2),
    entries_per_block: +arrivals.filter(([, to]) => to === e).reduce((a, [, , n]) => a + n, 0).toFixed(2) })),
};
if (args.plan) fs.writeFileSync(args.plan, JSON.stringify(plan, null, 1) + '\n');
if (args['dry-run']) process.exit(0);

// 5. Emit. The k-th hooked function's stub lives in the 16-byte slot at sdk_perfpack_stubs + 16 k:
//      the displaced prologue (the n = 4 or 6 bytes the entry hook replaced), then JUMP.A to
//      entry + n: the rest of the stock function in DDR. The stub starts at slot + 2 when n = 4 and
//      at slot + 0 when n = 6, so the JUMP.A's 32-bit target always sits on an aligned word: the
//      runtime switches it to copy + n with one store, and every fetch sees either target.
//      Unused bytes are NOPs.
const SLOT = 16;
const h16 = (v) => '0x' + (v & 0xffff).toString(16).padStart(4, '0');
const words = (a, n) => Array.from({ length: n / 2 }, (_, k) => h16(stockBus.read16(a + 2 * k)));
let s = `/* GENERATED by xyboy tools/perf/perfpack.mjs from stock OS 1.2.0; do not edit.
 * Perf pack entry stubs (docs/perfpack.md), one ${SLOT}-byte slot per relocated function in
 * table order. The profile's hook on each function's entry jumps to its stub, which replays
 * the displaced prologue and jumps on: to the stock function in DDR until
 * sdk_perfpack_relocate switches the jump's target, to the function's L2 copy after.
 */
.section .text
.p2align 2
.global sdk_perfpack_stubs
.type sdk_perfpack_stubs, STT_OBJECT
sdk_perfpack_stubs:
`;
for (const f of chosenFns.filter((x) => x.displaced)) {
  const n = f.displaced, cont = f.start + n, name = `sdk_perfpack_entry_${f.start.toString(16)}`;
  const lead = n === 4 ? 2 : 0, tail = SLOT - lead - n - 8;
  s += (lead ? '    .short 0x0000\n' : '') + `.global ${name}
.type ${name}, STT_FUNC
${name}:
    .short ${words(f.start, n).join(', ')}
    .short 0xdc00, ${h16(cont >>> 16)}, ${h16(cont)}, 0x0000
.size ${name}, .-${name}
` + (tail ? `    .short ${Array(tail / 2).fill('0x0000').join(', ')}\n` : '');
}
s += `.size sdk_perfpack_stubs, .-sdk_perfpack_stubs\n`;
fs.writeFileSync(path.join(PLATFORM, 'perfpack_stubs.s'), s);

let c = `// GENERATED by xyboy tools/perf/perfpack.mjs from stock OS 1.2.0; do not edit.
// Perf pack relocation table (docs/perfpack.md, perfpack.cpp). Functions ascending by source.
// A function with displaced = 0 is reached only by the other copies' direct calls; the k-th
// function with a displaced prologue (hooked) has its stub slot at sdk_perfpack_stubs + ${SLOT} k.
#include "perfpack.hpp"

namespace sdk_perfpack {
extern const Function functions[] = {
`;
let site = 0;
for (const f of chosenFns) {
  c += `    {${hex(f.start)}u, ${hex(f.copy)}u, ${f.end - f.start}u, ${f.displaced}u, ${site}u, ${f.sites.length}u},\n`;
  site += f.sites.length;
}
c += `};
extern const unsigned function_count = ${chosenFns.length};
// Instruction offsets inside each function that the runtime decodes live and re-aims.
extern const unsigned short sites[] = {
`;
const offs = chosenFns.flatMap((f) => f.sites.map((p) => p - f.start));
if (offs.some((o) => o > 0xffff)) throw new Error('site offset beyond 16 bits');
for (let i = 0; i < offs.length; i += 12) c += '    ' + offs.slice(i, i + 12).map((o) => o + 'u').join(', ') + ',\n';
c += `};
extern const unsigned site_count = ${offs.length};
extern const unsigned slot_bytes = ${SLOT};
extern const unsigned trampolines = ${hex(trampolines)}u;   // 8-byte JUMP.A slots, one per site at most
extern const unsigned end = ${hex(end)}u;
}  // namespace sdk_perfpack
`;
fs.writeFileSync(path.join(PLATFORM, 'perfpack_table.cpp'), c);

// Profile: service `perfpack`, the init hook, the division hooks and one entry hook per function.
const patch = (address, length, symbol, call, name) => ({ kind: 'hook', name, address: hex(address), file_offset: hex(fileOffset(address, length)),
  length, before: bytesAt(address, length), symbol, service: 'perfpack', call });
const mine = [patch(AUDIO_INIT_CALL, 8, 'sdk_perfpack_init', true, 'Perf pack: before the audio engine init (audio role), move the hot stock functions into L2')];
if (bytesAt(AUDIO_INIT_CALL, 8) !== '00de' + '4f8d' + '14ef' + '0000') throw new Error('unexpected audio-init call');
for (const d of DIVISIONS) {
  const i = insn(stockBus, d.address);
  if (i.kind !== 'callabs' || i.target !== d.rom) throw new Error('division site moved: ' + hex(d.address));
  mine.push(patch(d.address, 8, d.symbol, true, d.name));
}
for (const f of chosenFns.filter((x) => x.displaced)) mine.push(patch(f.start, f.displaced, `sdk_perfpack_entry_${f.start.toString(16)}`, false, `Perf pack: ${hex(f.start)} runs from its L2 copy`));
for (const p of mine) for (const [lo, hi] of hookRanges) if (lo < parseInt(p.address, 16) + p.length && parseInt(p.address, 16) < hi) throw new Error('overlap at ' + p.address);
// Before the startup label, which stays the profile's last edit.
const labelAt = others.findIndex((p) => p.kind === 'startup');
profile.patches = labelAt < 0 ? others.concat(mine) : [...others.slice(0, labelAt), ...mine, ...others.slice(labelAt)];
profile.services.perfpack = ['perfpack'];
fs.writeFileSync(PROFILE, JSON.stringify(profile, null, 2) + '\n');
console.error(`wrote ${chosenFns.length} functions, ${offs.length} sites, ${mine.length} hooks into ${SDK}`);
void AUDIO_INIT;
