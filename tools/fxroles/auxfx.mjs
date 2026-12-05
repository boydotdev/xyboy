// Task 2705: FX III / FX IV (open-xy build option auxfx, docs/auxfx.md) on the real stock mixer.
// Boots two firmware packages built from the same source, auxfx off and on, and checks the
// audio contract: stock role bit-exact, FX III/IV isolation with distinct sources, no cross-bus
// bleed or feedback, scratch halves, switching while playing, missing effect, restore, cost.
// ISS cycles are the ideal-memory model, not device CPU.
// Usage: node tools/fxroles/auxfx.mjs <package auxfx off> <package auxfx on> <out dir>
import fs from 'node:fs';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
import {boot, hex} from '../perf/harness.mjs';
import {F, CTRL, PARAMS, setupTrack, initAudio} from '../perf/stock.mjs';
import {writeWav} from '../perf/wav.mjs';

const [offPkg, onPkg, out] = process.argv.slice(2);
fs.mkdirSync(out, {recursive: true});
const A = 0x080f0000, B = 0x080f0200, MAX = 0x7fffffff, BUDGET = 580499;
const PENDING = 0x8403f808, BUILT = 0x84049c40, OBJECTS = 0x11b01c88, REGIONS = 0x84a583ac, REG = 0x8d4ced60;
const VEC = t => PARAMS + t * 0xe8;
const ROLE = 0x5800, STOCK_TYPE = 19;
const q = v => v >= 1 ? MAX : Math.round(v * MAX);
const results = {};

function scene(pkg, {tracks = [['reese', 45]], sends = {}, words = [], fx = {}} = {}) {
  const m = boot(pkg + '/candidate/os.ldr'); initAudio(m, {post: false});
  const str = a => { let s = ''; for (let i = 0; i < 24 && m.bus.read8(a + i); i++) s += String.fromCharCode(m.bus.read8(a + i)); return s; };
  m.effects = {}; for (let i = 0; i < 63; i++) { const a = REG + 48 * i; if (m.bus.read32(a) && m.bus.read32(a + 12) === 21) m.effects[str(a + 16)] = i; }
  m.set = (t, i, v) => m.call(F.setParam, [PARAMS, t, i, typeof v === 'number' && Math.abs(v) <= 1 ? q(v) : v]);
  const engines = {reese: [40, 'reese', 19, 0x40000000], simple: [32, 'simple', 10, 0x40000000], prism: [18, 'prism', 9, 0x40000000]};
  tracks.forEach(([e], t) => setupTrack(m, t, engines[e]));
  for (let t = 0; t < 16; t++) m.bus.write32(CTRL + 0x48 + 4 * t, MAX);
  m.render = (bp) => { m.bus.bytes(A, 512).fill(0); m.bus.bytes(B, 512).fill(0); return m.call(F.render, [CTRL, A, B], bp ? {bp} : {}); };
  m.render();
  for (let t = 0; t < tracks.length; t++) for (const i of [20, 21, 22, 23]) m.set(t, i, sends[t]?.[i] ?? 0);
  for (const [t, i, v] of words) m.set(t, i, v);
  for (const [slot, name] of Object.entries(fx)) m.call(F.setEngine, [CTRL, +slot, typeof name === 'number' ? name : m.effects[name], 0, 1]);
  tracks.forEach(([, note], t) => m.call(F.noteOn, [CTRL, t, note, 127, 1, 0]));
  m.A = () => Int32Array.from({length: 128}, (_, i) => m.bus.read32(A + 4 * i) | 0);
  m.B = () => Int32Array.from({length: 128}, (_, i) => m.bus.read32(B + 4 * i) | 0);
  m.role = (track, name) => m.call(F.setEngine, [CTRL, track, name === null ? STOCK_TYPE : ROLE | (typeof name === 'number' ? name : m.effects[name]), 0, 1]);
  m.process = slot => { const o = m.bus.read32(OBJECTS + 4 * slot) >>> 0; return o ? m.bus.read32(m.bus.read32(o) + 16) >>> 0 : 0; };
  return m;
}
const hash = (...arrays) => { const h = crypto.createHash('sha256'); for (const a of arrays) h.update(Buffer.from(a.buffer)); return h.digest('hex').slice(0, 16); };
const peak = a => a.reduce((p, x) => Math.max(p, Math.abs(x)), 0);
const rms = a => Math.sqrt(a.reduce((s, x) => s + (x / MAX) ** 2, 0) / a.length);
// Render n blocks; optionally watch one effect slot's process input (peak) via a breakpoint.
function run(m, n, watch = null) {
  const blocks = [];
  for (let b = 0; b < n; b++) {
    let input = null, calls = 0;
    const fn = watch === null || watch === 'join' ? 0 : m.process(watch);
    let join = null;
    const bp = watch === 'join' ? {[m.codeAddress(0x8d5114b2)]: () => { join = Int32Array.from({length: 128}, (_, i) => (m.bus.read32(A + 4 * i) | 0) + (m.bus.read32(0x84cb1960 + 4 * i) | 0) + (m.bus.read32(0x84cb1b60 + 4 * i) | 0)); }} : fn ? {[fn]: c => { if ((c.r[0] - 0x84c6e3b8) / 480 !== watch) return; calls++; input = Math.max(peak(Array.from({length: 64}, (_, i) => m.bus.read32((c.r[1] >>> 0) + 4 * i) | 0)), peak(Array.from({length: 64}, (_, i) => m.bus.read32((c.r[2] >>> 0) + 4 * i) | 0))); }} : null;
    const r = m.render(bp);
    blocks.push({cyc: r.cyc, a: m.A(), b: m.B(), input, calls, join});
  }
  return blocks;
}
const cat = blocks => { const o = new Int32Array(blocks.length * 128); blocks.forEach((b, i) => o.set(b.a, i * 128)); return o; };

// 1. Stock roles: auxfx on is bit-exact with auxfx off (A and B), for each send case.
{
  const cases = {'word20 (audio out)': {0: {20: 1}}, 'word20 + t12 w3': {0: {20: 1}}, 'word22 FX I': {0: {22: 1}}, 'all sends': {0: {20: .5, 21: .5, 22: .5, 23: .5}}};
  const extra = {'word20 + t12 w3': [[12, 3, 1]]};
  const rows = {};
  for (const [name, sends] of Object.entries(cases)) {
    const cfg = {tracks: [['reese', 45], ['simple', 69]], sends, words: extra[name] ?? [], fx: {14: 'delay', 15: 'reverb'}};
    const off = run(scene(offPkg, cfg), 60), on = run(scene(onPkg, cfg), 60);
    rows[name] = {off: hash(...off.map(b => b.a), ...off.map(b => b.b)), on: hash(...on.map(b => b.a), ...on.map(b => b.b)),
      cycles_off: Math.max(...off.map(b => b.cyc)), cycles_on: Math.max(...on.map(b => b.cyc))};
    assert.equal(rows[name].on, rows[name].off, 'stock role bit-exact: ' + name);
  }
  results.stock_roles = rows; console.log('PASS 1 stock roles bit-exact with auxfx on', JSON.stringify(rows));
}

// 2. FX III on the audio track: word 20 feeds slot 12; B is silent; the return reaches A.
const fx3words = [[12, 48, .75], [12, 49, .75], [12, 50, .75], [12, 51, .75], [12, 41, 1], [12, 40, .5]];
{
  const m = scene(onPkg, {tracks: [['reese', 45]], sends: {0: {20: 1}}, words: fx3words});
  m.role(12, 'dist');
  const warm = run(m, 30);
  assert.equal(m.bus.read32(BUILT + 48), m.effects.dist, 'slot 12 built dist');
  const blocks = run(m, 20, 12);
  assert(blocks.every(b => b.calls === 1), 'slot 12 processed once per block');
  assert(blocks.every(b => b.input > 0), 'word-20 audio reaches FX III');
  assert(blocks.every(b => peak(b.b) === 0), 'audio-out jack silent in FX role');
  const wet = rms(cat(blocks));
  m.set(12, 41, 0); run(m, 8); const muted = rms(cat(run(m, 10)));
  // Dist's dry query is unity: the source stays in main, so level 0 leaves the source alone.
  const ref = scene(onPkg, {tracks: [['reese', 45]], sends: {0: {20: 0}}}); run(ref, 30 + 20 + 8);
  const dryOnly = run(ref, 10);
  m.set(12, 41, 1); m.set(0, 20, 0); run(m, 8);
  const zero = run(m, 10, 12);
  assert(zero.every(b => b.input === 0), 'send 0: FX III input silent');
  results.fx3 = {wet_rms: +wet.toFixed(5), muted_rms: +muted.toFixed(5), dry_only_rms: +rms(cat(dryOnly)).toFixed(5), process_calls: 20};
  console.log('PASS 2 FX III', JSON.stringify(results.fx3));
}

// 3. Isolation: two distinct sources, track 0 -> FX III only, track 1 -> FX IV only.
//    Each bus hears only its own source; FX I and FX II hear exactly what they hear without III/IV.
{
  const base = {tracks: [['reese', 45], ['simple', 81]], fx: {14: 'delay', 15: 'reverb'},
    sends: {0: {20: 1, 22: .5}, 1: {23: .5}}, words: [...fx3words, [11, 48, .5], [11, 49, .5], [11, 50, .5], [11, 51, .5], [11, 41, 1], [11, 40, .5], [11, 33, 1]]};
  const both = scene(onPkg, base); both.role(12, 'lofi'); both.role(11, 'chorus'); run(both, 30);
  const in3 = run(both, 12, 12), in4 = run(both, 12, 11);
  assert(in3.every(b => b.input > 0) && in4.every(b => b.input > 0), 'both buses fed');
  const only = (keep) => {
    const m = scene(onPkg, base); m.role(12, 'lofi'); m.role(11, 'chorus');
    if (keep !== 0) m.call(F.noteOff, [CTRL, 0, 45, 1]);
    if (keep !== 1) m.call(F.noteOff, [CTRL, 1, 81, 1]);
    run(m, 300);  // past both releases
    return {three: run(m, 8, 12), four: run(m, 8, 11)};
  };
  const t0 = only(0), t1 = only(1);
  assert(t0.four.every(b => b.input === 0), 'track 0 (no CV send) never reaches FX IV');
  assert(t1.three.every(b => b.input === 0), 'track 1 (no word 20) never reaches FX III');
  // FX I/II inputs and their delay/reverb memory: identical with III/IV active and in stock role.
  const watchFx = (m, slot) => run(m, 30, slot).map(b => b.input);
  const ref = scene(onPkg, {...base, sends: {0: {20: 0, 22: .5}, 1: {23: .5}}});
  const act = scene(onPkg, {...base, sends: {0: {20: 0, 22: .5}, 1: {23: .5}}}); act.role(12, 'delay'); act.role(11, 'reverb');
  act.set(0, 20, 0);
  assert.deepEqual(watchFx(act, 14), watchFx(ref, 14), 'FX I input unchanged by III/IV');
  assert.deepEqual(watchFx(act, 15), watchFx(ref, 15), 'FX II input unchanged by III/IV');
  const regionHash = (m, idx, upper) => { const base = m.bus.read32(REGIONS + 4 * idx) + (upper ? 0x80000 : 0); return crypto.createHash('sha256').update(m.bus.bytes(base, 0x80000)).digest('hex').slice(0, 16); };
  const lower = m => [regionHash(m, 0, false), regionHash(m, 1, false)];
  assert.deepEqual(lower(act), lower(ref), 'FX I and FX II delay memory bit-identical with FX III/IV delay+reverb active');
  // FX III/IV used their halves: delay (III) wrote FX II's upper half, reverb (IV) FX I's.
  act.set(0, 20, 1); act.set(11, 32, 1); run(act, 60);
  const upper = [regionHash(act, 0, true), regionHash(act, 1, true)], refUpper = [regionHash(ref, 0, true), regionHash(ref, 1, true)];
  assert.notEqual(upper[0], refUpper[0], 'FX III delay writes FX II region + 512 KiB');
  assert.notEqual(upper[1], refUpper[1], 'FX IV reverb writes FX I region + 512 KiB');
  results.isolation = {three_only_four_input: 0, four_only_three_input: 0, fx1_fx2_inputs_identical: true, fx1_fx2_memory_identical: true, regions: {fx2: hex(act.bus.read32(REGIONS)), fx1: hex(act.bus.read32(REGIONS + 4))}};
  console.log('PASS 3 isolation, no bleed into FX I/II, scratch halves', JSON.stringify(results.isolation));
}

// 4. Switching while playing: dist -> reverb -> pingpong -> stock role, bounded steps, then
//    after the fade the mix is bit-identical to a run that never left the stock role.
{
  const cfg = {tracks: [['reese', 45]], sends: {0: {20: 1}}, words: [...fx3words, [12, 3, .5]]};
  const m = scene(onPkg, cfg), ref = scene(onPkg, cfg);
  // Steps are measured on the mix auxfx controls: what stock sums before its master stage
  // (8d5114bc: main + FX I + FX II, FX III/IV already added). The master stage after it has its
  // own dynamics. A Reese source has its own steps, so a switch is bounded by the settled
  // configurations around it: before, after, and the source alone at full level in main (the
  // state while a new effect is being built), all from this run.
  const steady = run(m, 20, 'join'); run(ref, 20);
  const step = blocks => { const a = cat(blocks.map(b => ({a: b.join}))); let s = 0; for (let i = 2; i < a.length; i += 2) s = Math.max(s, Math.abs(a[i] - a[i - 2])); return s; };
  const fullSource = step(steady.map(b => ({join: b.b})));
  let before = step(steady);
  const timeline = [], wav = [...steady.map(b => ({a: b.join}))];
  for (const target of ['dist', 'reverb', 'pingpong', null]) {
    m.role(12, target);
    const bl = run(m, 40, 'join'); run(ref, 40); wav.push(...bl.map(b => ({a: b.join})));
    const window = step(bl.slice(0, 24)), settled = step(bl.slice(28));
    const bound = Math.max(before, settled, fullSource);
    timeline.push({to: target ?? 'audio (stock)', switch_step: window, settled_step: settled, bound, built: m.bus.read32(BUILT + 48),
      switch_peak_cycles: Math.max(...bl.slice(0, 24).map(b => b.cyc)), settled_peak_cycles: Math.max(...bl.slice(28).map(b => b.cyc)),
      jack_silent_from_block: bl.findIndex(b => peak(b.b) === 0)});
    assert(window <= bound, `switch to ${target} bounded by its settled neighbours (${window} > ${bound})`);
    before = settled;
  }
  // After the fade the mix stock sums before its master stage (8d5114bc: main + FX I + FX II)
  // and the jack are bit-exact with a run that never left the stock role. (The master stage
  // after it keeps its own history of whatever FX III played, as after any stock edit.)
  const after = run(m, 20, 'join'), refAfter = run(ref, 20, 'join');
  assert(peak(cat(refAfter.map(b => ({a: b.join})))) > 0, 'reference main carries audio (word 3 keeps half in main)');
  assert.equal(hash(...after.map(b => b.join), ...after.map(b => b.b)), hash(...refAfter.map(b => b.join), ...refAfter.map(b => b.b)), 'restored stock role bit-exact (pre-master mix and jack)');
  const base = fullSource;
  writeWav(out + '/fx3-switch-premaster.wav', cat([...wav, ...after.map(b => ({a: b.join}))]));
  results.switching = {steady_step: base, timeline, restored_bit_exact: true};
  console.log('PASS 4 switching while playing', JSON.stringify(results.switching));
}

// 5. Missing effect: FX role with an effect ID this build lacks: silent return, jack silent,
//    source kept in main (bit-exact with word 20 = 0).
{
  const m = scene(onPkg, {tracks: [['reese', 45]], sends: {0: {20: 1}}, words: fx3words});
  m.role(12, 62);
  const got = run(m, 30);
  const ref = run(scene(onPkg, {tracks: [['reese', 45]], sends: {0: {20: 0}}}), 30);
  assert(got.every(b => peak(b.b) === 0), 'jack silent');
  assert.equal(hash(...got.map(b => b.a)), hash(...ref.map(b => b.a)), 'main = source alone');
  assert.equal(m.bus.read32(PENDING + 48), STOCK_TYPE, 'no slot requested');
  results.missing = {jack_silent: true, main_equals_source: true};
  console.log('PASS 5 missing effect bypasses');
}

// 6. CV settings untouched: FX IV role never writes CV words 0..31 or the aux words stock uses.
{
  const m = scene(onPkg, {tracks: [['reese', 45]], words: [[11, 0, .3], [11, 1, .6], [11, 33, .5]]});
  const before = Array.from({length: 58}, (_, i) => m.bus.read32(VEC(11) + 4 * i) >>> 0);
  m.role(11, 'ott'); run(m, 40); m.role(11, null); run(m, 20);
  const after = Array.from({length: 58}, (_, i) => m.bus.read32(VEC(11) + 4 * i) >>> 0);
  assert.deepEqual(after, before, 'CV vector unchanged by FX IV role and restore');
  results.cv_untouched = true; console.log('PASS 6 CV words untouched');
}

// 7. Cost: the busiest scene, then + FX III and + FX III & IV with dist / reverb / ott.
{
  const rows = [];
  const dense = {tracks: [['reese', 45], ['prism', 57], ['simple', 64], ['reese', 69]], fx: {14: 'ott', 15: 'compactor'},
    sends: Object.fromEntries([0, 1, 2, 3].map(t => [t, {20: .5, 22: .5, 23: .5}])), words: [...fx3words, [11, 41, 1], [11, 40, .5], [11, 32, .5], [11, 33, .5], [11, 34, .5], [11, 35, .5]]};
  const measure = (label, three, four) => {
    const m = scene(onPkg, dense); if (three) m.role(12, three); if (four) m.role(11, four);
    run(m, 40); const c = run(m, 64).map(b => b.cyc);
    rows.push({label, mean: Math.round(c.reduce((a, b) => a + b, 0) / c.length), peak: Math.max(...c), peak_pct: +(100 * Math.max(...c) / BUDGET).toFixed(1)});
  };
  measure('stock roles', null, null);
  for (const e of ['dist', 'reverb', 'ott']) { measure('FX III ' + e, e, null); measure('FX III+IV ' + e, e, e); }
  const base = rows[0].peak; rows.forEach(r => { r.added_peak = r.peak - base; r.added_pct = +(100 * (r.peak - base) / BUDGET).toFixed(1); });
  results.cost = rows; console.log('PASS 7 cost', JSON.stringify(rows));
}

// 8. Send travel (task 2750). Each send fades what its effect hears from full to silent, at the
//    scale FX I and FX II hear: the effect's input over the instrument's post-fader block (the
//    buffer stock's sends and the jack read, 0x11905500, still holding track 0's block when the
//    sends process; read at the mixer's tap call 8d510820, R0 = 0) is word 20 (FX III, linear like stock's audio-out send), stock's send taper
//    of CV word 32 + track (FX IV) and of word 22 (FX I, stock). In 8.5 FX III read the jack bus,
//    which stock keeps at 2048x that scale: its input clipped above word 20 = 0.47 and was still
//    +40 dB or more below it. The dry source in the main mix (pre-master, returns muted) follows
//    stock's law for the effect's own dry level, as on FX I/II; the jack stays silent.
{
  const taperOf = x => x <= 0 ? 0 : 0.2 * x + 0.8 * x * x;
  const travel = [1, .75, .5, .25, .1, .05, 0];
  const rmsOf = (addr, n, stride = 2) => { let e = 0; for (let i = 0; i < n; i++) e += ((m0.bus.read32(addr + 4 * stride * i) | 0) / MAX) ** 2; return Math.sqrt(e / n); };
  let m0;
  // Observe registers at a PC without changing what runs there (wraps the decoded instruction).
  const watch = (m, pc, fn) => { const o = m.cpu.decodeAt(pc); m.cpu.cache.set(pc, {...o, ex: (c, a, b) => { fn(c); return o.ex(c, a, b); }}); };
  let source = 0;
  // With the perf pack the mixer runs from its L2 copy, and the copy's CALL at 8d510820 carries a
  // rewritten offset, so m.codeAddress (a 12-byte match) can't find that instruction itself: find
  // the copy through the unchanged bytes beside it.
  const copyOf = (m, addr) => { for (const k of [0, 4, -4, 8, -8, 12, -12]) { const c = m.codeAddress(addr + k); if (c !== addr + k) return c - k; } return addr; };
  const tapSource = m => watch(m, copyOf(m, 0x8d510820), c => { if (c.r[0] === 0) source = rmsOf(c.r[1] >>> 0, 64); });
  const sweep = (bus, effect) => {
    const slot = bus === 'III' ? 12 : bus === 'IV' ? 11 : 14;
    const words = [[12, 41, 1], [12, 40, .5], [11, 41, 1], [11, 40, .5], ...[48, 49, 50, 51].flatMap(w => [[12, w, .5], [11, w, .5]])];
    const m = scene(onPkg, {tracks: [['reese', 45]], words, fx: bus === 'I' ? {14: effect} : {}}); m0 = m; tapSource(m);
    if (bus === 'III') m.role(12, effect); if (bus === 'IV') m.role(11, effect);
    const setSend = v => bus === 'III' ? m.set(0, 20, v) : bus === 'IV' ? m.set(11, 32, v) : m.set(0, 22, v);
    setSend(1); run(m, 30);
    const rows = [];
    for (const v of travel) {
      setSend(v); run(m, 6);
      const obj = m.bus.read32(OBJECTS + 4 * slot) >>> 0, proc = m.process(slot);
      let ratio = null, peakIn = 0, jack = 0;
      m.render({[proc]: c => { if ((c.r[0] >>> 0) !== obj) return; ratio = source ? rmsOf(c.r[1] >>> 0, 64, 1) / source : null; for (let i = 0; i < 64; i++) peakIn = Math.max(peakIn, Math.abs(m.bus.read32((c.r[1] >>> 0) + 4 * i) | 0) / MAX); }});
      jack = peak(m.B());
      rows.push({send: v, input_over_source: ratio === null ? 0 : +ratio.toFixed(4), input_peak: +peakIn.toFixed(4), jack_peak: jack});
    }
    return rows;
  };
  const law = {III: x => x, IV: taperOf, I: taperOf};
  results.send_travel = {};
  for (const effect of ['reverb', 'dist', 'delay']) for (const bus of ['III', 'IV', 'I']) {
    const rows = sweep(bus, effect);
    results.send_travel[`FX ${bus} ${effect}`] = rows;
    for (const r of rows) {
      assert(Math.abs(r.input_over_source - law[bus](r.send)) < 0.01, `FX ${bus} ${effect}: input at send ${r.send} = ${r.input_over_source}, want ${law[bus](r.send).toFixed(4)}`);
      assert(r.input_peak < 0.5, `FX ${bus} ${effect}: input far from clipping at send ${r.send}`);
      if (bus !== 'I') assert.equal(r.jack_peak, 0, 'jack silent in FX role');
    }
    assert.equal(rows.at(-1).input_over_source, 0, `FX ${bus} ${effect}: send 0 is silent`);
  }
  // Dry source: main mix before master (8d5114b2: main + FX III/IV returns, before FX I/II are
  // added) with the return muted, over the post-fader block: 1 - send x (1 - the effect's dry).
  results.dry = {};
  for (const effect of ['reverb', 'dist']) for (const bus of ['III', 'I']) {
    const words = [[12, 41, 0], [14, 41, 0], ...[0, 1, 2, 3].map(w => [14, w, .5]), ...[48, 49, 50, 51].map(w => [12, w, .5])];
    const m = scene(onPkg, {tracks: [['reese', 45]], words, fx: bus === 'I' ? {14: effect} : {}}); m0 = m; tapSource(m);
    if (bus === 'III') m.role(12, effect);
    run(m, 30);
    const row = [];
    for (const v of travel) {
      bus === 'III' ? m.set(0, 20, v) : m.set(0, 22, v); run(m, 6);
      let ratio = 0; m.render({[copyOf(m, 0x8d5114b2)]: () => { ratio = rmsOf(A, 64) / source; }});
      row.push(+ratio.toFixed(4));
    }
    results.dry[`FX ${bus} ${effect}`] = row;
    for (let i = 1; i < row.length; i++) assert(row[i] >= row[i - 1] - 1e-3, `FX ${bus} ${effect}: dry grows as the send comes down`);
    assert(Math.abs(row.at(-1) - 1) < 0.01, `FX ${bus} ${effect}: send 0 leaves the source untouched`);
  }
  console.log('PASS 8 send travel', JSON.stringify(Object.fromEntries(Object.entries(results.send_travel).map(([k, r]) => [k, r.map(x => x.input_over_source)]))), 'dry', JSON.stringify(results.dry));
}
fs.writeFileSync(out + '/auxfx.json', JSON.stringify(results, null, 2));
console.log('ALL PASS ->', out + '/auxfx.json');
