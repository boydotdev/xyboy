// Cache-pressure profile: the stock render path under the L1 cache model (cachesim.mjs),
// reporting I-cache and D-cache line fills per block by source region and by function.
//
// The emulator's cycle model is ideal memory, so these fills are NOT in the cycle numbers from
// prof.mjs; they are the device-only cost that a relocation perf pack targets. The per-fill
// penalty is a device parameter, unknown here — see docs/perf-2638.md. Line fills are the
// measurable, device-independent quantity.
import { boot, hex } from './harness.mjs';
import { F, CTRL, initAudio } from './stock.mjs';
import { busy } from './scene.mjs';
import { learnFunctions } from './prof.mjs';
import { attachCaches } from './cachesim.mjs';

const m = boot(process.env.OS || undefined); initAudio(m, { post: false });
busy(m, JSON.parse(process.argv[2] || '{}'));
const A = 0x080f0000, B = 0x080f0200;
for (let b = 0; b < 29; b++) m.call(F.render, [CTRL, A, B]);
const starts = learnFunctions(m, () => m.call(F.render, [CTRL, A, B]));
const fnOf = (pc) => { let lo = 0, hi = starts.length - 1; while (lo < hi) { const mid = (lo + hi + 1) >> 1; if (starts[mid] <= pc) lo = mid; else hi = mid - 1; } return starts[lo]; };

const st = attachCaches(m, fnOf);
for (let b = 0; b < 10; b++) m.call(F.render, [CTRL, A, B]); // warm the caches
for (const k of ['i', 'd', 'dw']) for (const r in st[k]) st[k][r] = 0;
st.wb = 0; st.byFn.clear();
const N = 20; for (let b = 0; b < N; b++) m.call(F.render, [CTRL, A, B]);
const per = (o) => Object.fromEntries(Object.entries(o).map(([k, v]) => [k, +(v / N).toFixed(1)]));
console.log('16 KiB 4-way I-cache fills/block', per(st.i));
console.log('16 KiB 2-way D-cache read fills/block', per(st.d), 'write misses', per(st.dw), 'dirty writebacks', (st.wb / N).toFixed(1));
const rows = [...st.byFn].map(([f, e]) => [f, e.i / N, e.d / N]).sort((a, b) => b[1] + b[2] - a[1] - a[2]);
console.log('top functions by cache fills (I, D) per block:');
for (const [f, i, d] of rows.slice(0, 20)) console.log(' ', hex(f).padEnd(12), 'I', i.toFixed(1).padStart(7), 'D', d.toFixed(1).padStart(7));
