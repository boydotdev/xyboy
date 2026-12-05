#!/usr/bin/env node
// SDK runtime cost inside the full-OS scenes (task 2739): per-block cycles of every module
// function (the SDK adapters, memset/memcpy, service hooks, and each machine's own code), plus
// the cost of a note start that steals a voice, on the #2637 emulator (ideal memory).
//   node tools/perfdeep/sdkprof.mjs PACKAGE [scene...]
// PACKAGE: a bin/sdk build output (as tools/perfdeep/scene.mjs builds under $PERFDEEP_WORK/scene).
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { boot } from '../perf/harness.mjs';
import { F, CTRL, PARAMS, TESTS, setupTrack, initAudio } from '../perf/stock.mjs';

const [pkg, ...names] = process.argv.slice(2);
const layout = JSON.parse(fs.readFileSync(path.join(pkg, 'layout.json'), 'utf8')).machines;
const syms = [];
const objdump = path.join(process.env.HOME, 'Library/Application Support/OPXY-SDK/toolchain/bin/bfin-elf-objdump');
for (const l of execFileSync(objdump, ['-t', path.join(pkg, 'analysis/module.elf')], { encoding: 'utf8', maxBuffer: 1 << 28 }).split('\n')) {
  const m = /^([0-9a-f]{8}) (.{7}) \.text\S*\s+[0-9a-f]+\s+(\S+)$/.exec(l);
  if (m && !m[2].includes('d') && !m[3].startsWith('.L')) syms.push([parseInt(m[1], 16), m[3]]);
}
{ // demangle (c++filt strips the ABI underscore)
  const out = execFileSync('c++filt', ['-_'], { input: syms.map((x) => x[1]).join('\n'), encoding: 'utf8', maxBuffer: 1 << 28 }).split('\n');
  syms.forEach((x, i) => { x[1] = (out[i] || x[1]).replace(/^_/, '').replace(/\(anonymous namespace\)::/g, '').slice(0, 60); });
}
syms.sort((a, b) => a[0] - b[0]);
const lo = syms[0][0], hi = syms[syms.length - 1][0] + 0x10000;
const symOf = (pc) => { if (pc < lo || pc > hi) return null; let a = 0, b = syms.length - 1; while (a < b) { const m = (a + b + 1) >> 1; if (syms[m][0] <= pc) a = m; else b = m - 1; } return syms[a][1]; };
const MAX = 0x7fffffff;
const SCENES = {
  'ours-dense': { tracks: ['hoover', 'reese', 'maul', 'rupture', 'lab808', 'wavestack', 'hoover', 'reese'].map((id, t) => ({ id, max: t >= 6 })), fx: ['ott', 'compactor'], voices: 4 },
  'ours-max-8voice': { tracks: ['hoover', 'reese', 'maul', 'rupture', 'lab808', 'wavestack', 'hoover', 'reese'].map((id) => ({ id, max: true })), fx: ['ott', 'compactor'], voices: 8 },
};
const A = 0x080f0000, B = 0x080f0200;
for (const name of names.length ? names : Object.keys(SCENES)) {
  const s = SCENES[name];
  const m = boot(path.join(pkg, 'candidate/os.ldr'));
  initAudio(m, { post: false });
  s.tracks.forEach((tr, t) => {
    setupTrack(m, t, [layout[tr.id].engine, tr.id, 19, 0x40000000]);
    if (tr.max) for (let i = 0; i < 8; i++) m.call(F.setParam, [PARAMS, t, i, MAX]);
    for (const [i, v] of [[23, MAX], [57, 0x40000000], [56, 0x40000000], [55, 0x40000000], [20, 0x30000000], [21, 0x30000000]]) m.call(F.setParam, [PARAMS, t, i, v]);
  });
  for (let t = 0; t < 16; t++) m.bus.write32(CTRL + 0x48 + 4 * t, MAX);
  m.call(F.setEngine, [CTRL, 14, layout[s.fx[0]].effect, 0, 1]); m.call(F.setEngine, [CTRL, 15, layout[s.fx[1]].effect, 0, 1]);
  for (const t of [14, 15]) for (const [i, v] of [[0, 0x40000000], [1, 0x40000000], [2, 0x40000000], [3, 0x40000000], [23, MAX]]) m.call(F.setParam, [PARAMS, t, i, v]);
  const chord = [0, 4, 7, 11, 14, 17, 21, 24];
  const noteOn = [];
  s.tracks.forEach((_, t) => { for (let v = 0; v < s.voices; v++) noteOn.push(m.call(F.noteOn, [CTRL, t, 36 + 2 * t + chord[v], 110, 1, 0]).cyc); });
  for (let b = 0; b < 16; b++) m.call(F.render, [CTRL, A, B]);
  // Per-function profile over 16 blocks.
  m.cpu.profile = new Map();
  let total = 0;
  const N = 16;
  for (let b = 0; b < N; b++) total += m.call(F.render, [CTRL, A, B]).cyc;
  const prof = m.cpu.profile; m.cpu.profile = null;
  const by = new Map();
  let module = 0;
  for (const [pc, c] of prof) { const f = symOf(pc); if (!f) continue; module += c; by.set(f, (by.get(f) || 0) + c); }
  console.log(`\n== ${name}: ${Math.round(total / N)} cycles/block, module code ${Math.round(module / N)} (${(100 * module / total).toFixed(1)}%)`);
  const sdk = (f) => /^(sdk_|memset|memcpy|__|_?[a-z0-9]+_(render|start|destroy|factory|process|title|vtable|parameter_name)$)/.test(f) || /motherducker|lfo|mirror|router|auxfx/.test(f);
  const rows = [...by].sort((a, b) => b[1] - a[1]);
  console.log('  SDK runtime functions (cycles/block):');
  let sdkTotal = 0;
  for (const [f, c] of rows) if (sdk(f)) { sdkTotal += c; if (c / N >= 1) console.log(`    ${f.padEnd(44)} ${String(Math.round(c / N)).padStart(9)}`); }
  console.log(`    ${'total'.padEnd(44)} ${String(Math.round(sdkTotal / N)).padStart(9)}  (${(100 * sdkTotal / total).toFixed(2)}% of the block)`);
  console.log('  top machine functions:');
  for (const [f, c] of rows.filter(([f]) => !sdk(f)).slice(0, 8)) console.log(`    ${f.padEnd(44)} ${String(Math.round(c / N)).padStart(9)}`);
  // A steal: one more note on every track (all voices busy), profiled.
  m.cpu.profile = new Map();
  const steal = [];
  s.tracks.forEach((_, t) => { steal.push(m.call(F.noteOn, [CTRL, t, 90 + t, 110, 1, 0]).cyc); });
  const after = m.call(F.render, [CTRL, A, B]).cyc;
  const sp = m.cpu.profile; m.cpu.profile = null;
  const sby = new Map();
  for (const [pc, c] of sp) { const f = symOf(pc); if (f) sby.set(f, (sby.get(f) || 0) + c); }
  console.log(`  note-on calls: initial mean ${Math.round(noteOn.reduce((a, b) => a + b, 0) / noteOn.length)}; steal (8 tracks) ${steal.join(' ')}; next block ${after}`);
  console.log('  module functions during 8 steals + the next block:');
  for (const [f, c] of [...sby].sort((a, b) => b[1] - a[1]).slice(0, 14)) console.log(`    ${f.padEnd(44)} ${String(c).padStart(9)}`);
}
