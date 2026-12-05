// Per-function exclusive profile of the stock render path (emulated cycles).
//
// Function boundaries are learned at runtime, not from an external table: every CALL target
// seen during a warm render is a function entry, so a PC is attributed to the greatest entry
// at or below it. No firmware addresses are checked in; the set is derived from the image under
// test. Costs are the emulator's ideal-memory cycle model (tools/xyemu); they rank the audio
// block's work and do not include cache-miss or interrupt time (see docs/perf-2638.md).
import { boot, hex } from './harness.mjs';
import { F, CTRL, initAudio } from './stock.mjs';
import { busy } from './scene.mjs';

// Observe CALL targets: a call writes RETS = return address and redirects, so the instruction
// landed on next is a function entry. onFetch fires before each issue; compare RETS to its prior.
export function learnFunctions(m, render) {
  const starts = new Set();
  let prevNext = -1;
  m.cpu.onFetch = (pc, len) => {
    // A CALL just executed when control did not fall through and RETS points at the fall-through
    // of the previous instruction. That makes pc the callee's entry. (ROM-window calls bypass
    // onFetch, so only real Blackfin functions are recorded.)
    if (pc !== prevNext && (m.cpu.r[39] >>> 0) === prevNext) starts.add(pc);
    prevNext = (pc + len) >>> 0;
  };
  render();
  m.cpu.onFetch = null;
  return [...starts].sort((a, b) => a - b);
}

export function profile(opts = {}, { warm = 50, blocks = 100, path } = {}) {
  const m = boot(path); initAudio(m, { post: false });
  const A = 0x080f0000, B = 0x080f0200;
  busy(m, opts);
  for (let b = 0; b < warm - 1; b++) m.call(F.render, [CTRL, A, B]);
  const starts = learnFunctions(m, () => m.call(F.render, [CTRL, A, B]));
  const fnOf = (pc) => { let lo = 0, hi = starts.length - 1; while (lo < hi) { const mid = (lo + hi + 1) >> 1; if (starts[mid] <= pc) lo = mid; else hi = mid - 1; } return starts[lo]; };
  m.fnOf = fnOf; m.functionStarts = starts;
  m.cpu.profile = new Map();
  const romBefore = new Map(m.cpu.romCounts);
  let total = 0, ins = 0;
  for (let b = 0; b < blocks; b++) { const r = m.call(F.render, [CTRL, A, B]); total += r.cyc; ins += r.ins; }
  const prof = m.cpu.profile; m.cpu.profile = null;
  const fn = new Map();
  for (const [pc, c] of prof) { const f = fnOf(pc); fn.set(f, (fn.get(f) || 0) + c); }
  const rom = [...m.cpu.romCounts].map(([pc, n]) => [pc, n - (romBefore.get(pc) || 0)]).filter(([, n]) => n);
  return { m, total: total / blocks, ins: ins / blocks, fn: [...fn].map(([f, c]) => [f, c / blocks]).sort((a, b) => b[1] - a[1]), rom: rom.map(([p, n]) => [p, n / blocks]).sort((a, b) => b[1] - a[1]), prof };
}
import { pathToFileURL } from 'node:url';
if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const r = profile(JSON.parse(process.argv[2] || '{}'));
  console.log('cycles/block', Math.round(r.total), 'instructions/block', Math.round(r.ins), `(${(r.total / 580352 * 100).toFixed(1)}% of budget)`);
  let cum = 0;
  for (const [f, c] of r.fn.slice(0, 45)) { cum += c; console.log(hex(f).padEnd(12), String(Math.round(c)).padStart(8), (c / r.total * 100).toFixed(1).padStart(5) + '%', (cum / r.total * 100).toFixed(1).padStart(6) + '%'); }
  console.log('ROM calls per block:'); for (const [p, n] of r.rom.slice(0, 25)) console.log(' ', hex(p), n.toFixed(1));
}
