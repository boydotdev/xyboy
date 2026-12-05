// Dense multi-track scenes on the #2637 full-OS emulator: the real OS 1.2.0 audio block (mixer,
// stock filters/envelopes/effects, our machines through the SDK adapters) in a firmware built
// from this worktree's machines plus the pinned core (bin/sdk build, the live layout's numbers).
// Cycles are the emulator's ideal-memory model: no cache misses, no interrupts, no GUI chip.
// They estimate the whole audio block's load, they are not the Projects CPU meter.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { boot } from '../perf/harness.mjs';
import { F, CTRL, PARAMS, TESTS, setupTrack, initAudio } from '../perf/stock.mjs';
import { PRIVATE, WORK, CORE, SDK } from './build.mjs';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const ROOT = path.resolve(HERE, '../..');
const BUDGET = 580499;  // cycles per 64-sample block at 400 MHz, 44.1 kHz

// features: SDK build options to switch on (for example ['perfpack'], docs/perf-pack.md); each set
// of options builds in its own folder.
export function buildPackage(log, { features = [] } = {}) {
  const dir = path.join(WORK, ['scene', ...features].join('-'));
  fs.mkdirSync(dir, { recursive: true });
  const ours = fs.readdirSync(path.join(ROOT, 'machines')).filter((m) => fs.existsSync(path.join(ROOT, 'machines', m, 'definition.json'))).sort();
  const machines = ['fm2op', 'karplus', 'macroosc', 'pingpong', 'ringmod', 'timestretch'].map((m) => path.join(CORE, m)).concat(ours.map((m) => path.join(ROOT, 'machines', m)));
  fs.writeFileSync(path.join(dir, 'collection.json'), JSON.stringify({ schema: 1, machines: machines.map((p) => ({ path: p })) }, null, 2) + '\n');
  fs.rmSync(path.join(dir, 'package'), { recursive: true, force: true });
  execFileSync(path.join(ROOT, 'bin/sdk'), ['build', '--collection', path.join(dir, 'collection.json'), '--stock-os', path.join(PRIVATE, 'stock-1.2.0/os.ldr'),
    '--layout', path.join(PRIVATE, 'current/kit/source/layout.json'), '--out', path.join(dir, 'package'), ...features.flatMap((f) => [`--${f}`, 'on'])],
  { env: { ...process.env, OPEN_XY_SDK: SDK }, stdio: ['ignore', fs.openSync(path.join(dir, 'build.log'), 'w'), fs.openSync(path.join(dir, 'build.log'), 'a')] });
  log('scene: firmware built');
  return path.join(dir, 'package');
}

const MAX = 0x7fffffff;
const A = 0x080f0000, B = 0x080f0200;  // the block's two output buffers (emulator-only harness scratch, xyemu/bus.mjs)
const stock = (name) => TESTS.find((t) => t[1] === name);
// A track: a stock engine by name, or one of ours by id with its eight engine words (Q31).
export const SCENES = {
  // tools/perf busy scene (docs/perf-2638.md): stock reference.
  'stock-busy': { tracks: ['prism', 'epiano', 'organ', 'axis', 'dissolve', 'hardsync', 'simple', 'prism'].map((s) => ({ stock: s })), fx: [5, 0], voices: 4 },
  // Eight of our synths, four-note chords, both sends on OTT and Compactor.
  'ours-dense': { tracks: ['hoover', 'reese', 'maul', 'rupture', 'lab808', 'wavestack', 'hoover', 'reese'].map((id, t) => ({ id, max: t >= 6 })), fx: ['ott', 'compactor'], voices: 4 },
  // Half stock, half ours (the heavy ones at maximum), our effects on the sends.
  'mixed': { tracks: [{ stock: 'prism' }, { stock: 'epiano' }, { stock: 'organ' }, { stock: 'axis' }, { id: 'hoover', max: true }, { id: 'reese', max: true }, { id: 'maul' }, { id: 'wavestack', max: true }], fx: ['ott', 'compactor'], voices: 4 },
  // Worst plausible: eight of ours at maximum, eight voices each.
  'ours-max-8voice': { tracks: ['hoover', 'reese', 'maul', 'rupture', 'lab808', 'wavestack', 'hoover', 'reese'].map((id) => ({ id, max: true })), fx: ['ott', 'compactor'], voices: 8 },
  // #2737: Viper was in no scene. Every one of our synths once (Viper twice), all at maximum, eight voices each.
  'ours-max-8voice-viper': { tracks: ['hoover', 'reese', 'maul', 'rupture', 'lab808', 'wavestack', 'viper', 'viper'].map((id) => ({ id, max: true })), fx: ['ott', 'compactor'], voices: 8 },
};

// Boot-time audio init, then one scene's tracks, sends and held chords (as the stock benchmark does).
export function prepareScene(m, s, layout) {
  const fxType = (f) => (typeof f === 'number' ? f : layout[f].effect);
  initAudio(m, { post: false });
  s.tracks.forEach((tr, t) => {
    if (tr.stock) setupTrack(m, t, stock(tr.stock));
    else {
      setupTrack(m, t, [layout[tr.id].engine, tr.id, 19, 0x40000000]);
      if (tr.max) for (let i = 0; i < 8; i++) m.call(F.setParam, [PARAMS, t, i, MAX]);
    }
    for (const [i, v] of [[23, MAX], [57, 0x40000000], [56, 0x40000000], [55, 0x40000000], [20, 0x30000000], [21, 0x30000000]]) m.call(F.setParam, [PARAMS, t, i, v]);
  });
  for (let t = 0; t < 16; t++) m.bus.write32(CTRL + 0x48 + 4 * t, MAX);
  m.call(F.setEngine, [CTRL, 14, fxType(s.fx[0]), 0, 1]); m.call(F.setEngine, [CTRL, 15, fxType(s.fx[1]), 0, 1]);
  for (const t of [14, 15]) for (const [i, v] of [[0, 0x40000000], [1, 0x40000000], [2, 0x40000000], [3, 0x40000000], [23, MAX]]) m.call(F.setParam, [PARAMS, t, i, v]);
  const chord = [0, 4, 7, 11, 14, 17, 21, 24];
  s.tracks.forEach((_, t) => { for (let v = 0; v < s.voices; v++) m.call(F.noteOn, [CTRL, t, 36 + 2 * t + chord[v], 110, 1, 0]); });
}

export function runScenes({ log = () => {}, packageDir = null, blocks = 64, warm = 16 } = {}) {
  const pkg = packageDir || buildPackage(log);
  const layout = JSON.parse(fs.readFileSync(path.join(pkg, 'layout.json'), 'utf8')).machines;
  const result = { machine: 'scene', kind: 'scene', paths: {}, cases: {}, hotspots: {}, firmware: crypto.createHash('sha256').update(fs.readFileSync(path.join(pkg, 'candidate/os.ldr'))).digest('hex').slice(0, 16) };
  for (const [name, s] of Object.entries(SCENES)) {
    const m = boot(path.join(pkg, 'candidate/os.ldr'));
    prepareScene(m, s, layout);
    const h = crypto.createHash('sha256');
    const cyc = [];
    for (let b = 0; b < warm + blocks; b++) {
      m.bus.bytes(A, 512).fill(0); m.bus.bytes(B, 512).fill(0);
      const r = m.call(F.render, [CTRL, A, B]);
      if (b >= warm) { cyc.push(r.cyc); h.update(m.bus.bytes(A, 512)); h.update(m.bus.bytes(B, 512)); }
    }
    const peak = Math.max(...cyc), mean = Math.round(cyc.reduce((a, c) => a + c, 0) / cyc.length);
    result.paths[`scene.${name}`] = { peak, mean, peakPercent: +(100 * peak / BUDGET).toFixed(1), meanPercent: +(100 * mean / BUDGET).toFixed(1),
      tracks: s.tracks.map((t) => t.stock || `${t.id}${t.max ? '(max)' : ''}`).join(' '), voices: s.voices, fx: s.fx.join('+') };
    result.cases[`scene:${name}`] = { hash: h.digest('hex').slice(0, 24), peak, mean };
    log(`scene: ${name} ${mean} mean / ${peak} peak cycles per block (${(100 * mean / BUDGET).toFixed(1)}% / ${(100 * peak / BUDGET).toFixed(1)}%)`);
  }
  return result;
}
