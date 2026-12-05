// Emulator proof for the SDK perf pack (docs/perf-pack.md): two packages built from the same
// source, one without and one with `--perfpack on`.
//
//   node tools/perf/perfpack-check.mjs --off PKG_OFF --on PKG_ON [--json OUT] [--boot-ms 2000]
//
// 1. boot   each package, each chip role, 2 s of device time: the FreeRTOS scheduler runs, and
//           no access lands in the free L2 hole (0x08030000-0x0803f000, the pack's window). The
//           device's L2 ends at 0x0803ffff; the emulator faults on any OS access above it outside
//           the harness scratch (xyemu/bus.mjs).
// 2. scenes the tools/perfdeep full-OS scenes: output hashes and cycles per block, off vs on, with
//           the emulator's real CYCLES register and with a virtual one (the stock mixer reads
//           CYCLES, so with the real register a stock track's output may depend on timing:
//           docs/perf-deep.md, scene:mixed). With the pack on, every entry stub is switched and the
//           block runs code from L2; during the scenes the hole sees only the pack's own extent and
//           the harness scratch only the harness's buffers.
// 3. cache  tools/perf cachesim's L1 model: instruction-cache line fills per block from DDR and from
//           L2, off vs on (the device-only cost the pack removes; the cycle model has no misses).
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { createMachine } from '../xyemu/boot.mjs';
import { boot, hex, PACK_WINDOW } from './harness.mjs';
import { SCRATCH } from '../xyemu/bus.mjs';
import { F, CTRL } from './stock.mjs';
import { attachCaches } from './cachesim.mjs';
import { SCENES, prepareScene } from '../perfdeep/scene.mjs';

const args = Object.fromEntries(process.argv.slice(2).reduce((a, x, i, all) => (x.startsWith('--') ? a.concat([[x.slice(2), all[i + 1]]]) : a), []));
const PKGS = { off: path.resolve(args.off), on: path.resolve(args.on) };
const BOOT_MS = +(args['boot-ms'] || 2000);
const A = 0x080f0000, B = 0x080f0200, BLOCKS = 64, WARM = 16;
// The free L2 hole is the pack's window (tooling/perfpack.py); the pack uses its start, up to the
// generated table's end. Anything else there is 'other'. HARNESS is the emulator-only scratch (call
// sentinel, private stack, output buffers); every other address above the device's L2 faults.
const tableEnd = parseInt(fs.readFileSync(path.join(process.env.OPEN_XY_SDK, 'sdk/platform/opxy-1.2.0/perfpack_table.cpp'), 'utf8')
  .match(/unsigned end = (0x[0-9a-f]+)u;/)[1], 16);
const PACK = [PACK_WINDOW[0], tableEnd], HARNESS = SCRATCH;
const GAPS = [PACK_WINDOW, HARNESS];
const inGap = (a) => GAPS.some(([lo, hi]) => a >= lo && a < hi);
const result = { packages: {}, boot: {}, scenes: {}, cache: {}, l2: {} };
for (const [k, p] of Object.entries(PKGS)) result.packages[k] = crypto.createHash('sha256').update(fs.readFileSync(path.join(p, 'candidate/os.ldr'))).digest('hex').slice(0, 16);
const say = (...x) => console.error(...x);

// Every bus access in the gaps, by region: wraps the bus like tools/perf/cachesim.mjs.
function watchGaps(m) {
  const seen = { pack: { r: 0, w: 0, x: 0 }, harness: { r: 0, w: 0, x: 0 }, other: { r: 0, w: 0, x: 0 }, otherPcs: new Set() };
  const where = (a) => (a >= PACK[0] && a < PACK[1] ? 'pack' : a >= HARNESS[0] && a < HARNESS[1] ? 'harness' : 'other');
  const note = (a, kind) => { a >>>= 0; if (!inGap(a)) return; const w = where(a); seen[w][kind]++; if (w === 'other') seen.otherPcs.add(hex(m.cpu.curPc)); };
  for (const k of ['read8', 'read16', 'read32']) { const o = m.bus[k].bind(m.bus); m.bus[k] = (a) => { note(a, 'r'); return o(a); }; }
  for (const k of ['write8', 'write16', 'write32']) { const o = m.bus[k].bind(m.bus); m.bus[k] = (a, v) => { note(a, 'w'); return o(a, v); }; }
  const prev = m.cpu.onFetch;
  m.cpu.onFetch = (pc, len) => { if (prev) prev(pc, len); if (inGap(pc)) note(pc, 'x'); };
  return seen;
}
const tidy = (seen) => ({ ...seen, otherPcs: [...seen.otherPcs].slice(0, 12) });

// 1. Boot.
for (const [k, p] of Object.entries(PKGS)) for (const role of ['audio', 'gui']) {
  const m = createMachine(path.join(p, 'candidate/os.ldr'), { role });
  const { cpu, sys } = m;
  const tasks = new Set();
  sys.onCec = (kind, ivg, pc) => { if (kind === 'ret' && ivg === 14) tasks.add(pc >>> 0); };
  const seen = watchGaps(m);
  let fault = null, reachedAudioInit = false;
  const t0 = Date.now(), end = BOOT_MS * 400e3;
  try {
    while (cpu.cycles < end) {
      cpu.bpPc = 0x8c0bac10;
      cpu.runOs(Math.max(1e5, Math.min(1e6, Math.ceil((end - cpu.cycles) / 2))));
      if (cpu.pc === 0x8c0bac10) { reachedAudioInit = true; cpu.bpPc = -1; cpu.runOs(1); }
    }
  } catch (e) { fault = e.message; }
  cpu.bpPc = -1;
  const scheduler = sys.counts.interrupts[6] > 10 && tasks.size >= 2;
  result.boot[`${k}:${role}`] = { deviceMs: +(cpu.cycles / 400e3).toFixed(1), pc: hex(cpu.pc), instructions: cpu.insns, scheduler, coreTimerTicks: sys.counts.interrupts[6], tasks: tasks.size,
    reachedAudioInitCall: reachedAudioInit, fault, gaps: tidy(seen), hostMs: Date.now() - t0 };
  say(`boot ${k} ${role}: pc ${hex(cpu.pc)}, scheduler ${scheduler}, ${sys.counts.interrupts[6]} ticks, ${tasks.size} tasks, gaps r/w/x other ${seen.other.r}/${seen.other.w}/${seen.other.x} pack ${seen.pack.r}/${seen.pack.w}/${seen.pack.x}${fault ? ' FAULT ' + fault : ''}`);
}

// 2 + 3. Scenes.
const layoutOf = (p) => JSON.parse(fs.readFileSync(path.join(p, 'layout.json'), 'utf8')).machines;
const entryHooks = JSON.parse(fs.readFileSync(path.join(process.env.OPEN_XY_SDK, 'profiles/opxy-1.2.0.json'), 'utf8')).patches
  .filter((p) => p.service === 'perfpack' && p.symbol.startsWith('sdk_perfpack_entry_')).map((p) => [parseInt(p.address, 16), p.length]);
function run(k, name, s, { virtualClock = false, cache = false, watch = false } = {}) {
  const m = boot(path.join(PKGS[k], 'candidate/os.ldr'));
  if (virtualClock) { let t = 0; m.cpu.readCycles = function () { t += 4096; this.cycles2 = 0; return t >>> 0; }; }
  const seen = watch ? watchGaps(m) : null;
  prepareScene(m, s, layoutOf(PKGS[k]));
  // With the pack on, each relocated entry's hook (JUMP.L) leads to a stub that replays the
  // displaced prologue and then jumps (JUMP.A) into the L2 window once switched.
  let switched = 0;
  for (const [e, n] of entryHooks) {
    const w0 = m.bus.read16(e), w1 = m.bus.read16(e + 2);
    if ((w0 & 0xfe00) !== 0xe200) continue;
    const stub = (e + ((((w0 & 0xff) << 16 | w1) << 8) >> 7)) >>> 0;
    const target = (m.bus.read16(stub + n + 2) << 16 | m.bus.read16(stub + n + 4)) >>> 0;
    if (m.bus.read16(stub + n) === 0xdc00 && target >= PACK[0] && target < PACK[1]) switched++;
  }
  const h = crypto.createHash('sha256'), cyc = [];
  for (let b = 0; b < WARM + BLOCKS; b++) {
    m.bus.bytes(A, 512).fill(0); m.bus.bytes(B, 512).fill(0);
    const r = m.call(F.render, [CTRL, A, B]);
    if (b >= WARM) { cyc.push(r.cyc); h.update(m.bus.bytes(A, 512)); h.update(m.bus.bytes(B, 512)); }
  }
  const out = { hash: h.digest('hex').slice(0, 24), mean: Math.round(cyc.reduce((a, c) => a + c, 0) / cyc.length), peak: Math.max(...cyc), switched };
  if (seen) out.gaps = tidy(seen);
  if (cache) {
    const st = attachCaches(m); let l2x = 0; const f = m.cpu.onFetch; m.cpu.onFetch = (pc, len) => { f(pc, len); if (pc >= PACK[0] && pc < PACK[1]) l2x++; };
    for (let b = 0; b < 10; b++) m.call(F.render, [CTRL, A, B]);
    for (const kk of ['i', 'd', 'dw']) for (const r in st[kk]) st[kk][r] = 0; st.wb = 0; l2x = 0;
    const N = 20; for (let b = 0; b < N; b++) m.call(F.render, [CTRL, A, B]);
    const per = (o) => Object.fromEntries(Object.entries(o).map(([r, v]) => [r, +(v / N).toFixed(1)]));
    out.cache = { ifills: per(st.i), dfills: per(st.d), l2InstructionsPerBlock: Math.round(l2x / N) };
  }
  return out;
}
for (const [name, s] of Object.entries(SCENES)) {
  const r = {};
  for (const k of ['off', 'on']) {
    r[k] = run(k, name, s, { cache: true, watch: k === 'on' });
    r[k + 'Virtual'] = run(k, name, s, { virtualClock: true });
  }
  r.identical = r.off.hash === r.on.hash;
  r.identicalVirtualClock = r.offVirtual.hash === r.onVirtual.hash;
  r.cycleChange = r.on.mean - r.off.mean;
  r.cycleChangeVirtualClock = r.onVirtual.mean - r.offVirtual.mean;
  result.scenes[name] = r;
  say(`scene ${name}: identical ${r.identical} (virtual clock ${r.identicalVirtualClock}); mean ${r.off.mean} -> ${r.on.mean} (${r.cycleChange >= 0 ? '+' : ''}${r.cycleChange}); ` +
    `DDR I-fills ${r.off.cache.ifills.ddr} -> ${r.on.cache.ifills.ddr}, L2 ${r.off.cache.ifills.l2} -> ${r.on.cache.ifills.l2}; switched ${r.on.switched}/${entryHooks.length}; ` +
    `gaps other r/w/x ${r.on.gaps.other.r}/${r.on.gaps.other.w}/${r.on.gaps.other.x}`);
}
if (args.json) fs.writeFileSync(args.json, JSON.stringify(result, null, 1) + '\n');
