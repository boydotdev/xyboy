// The xyscreen mirror per present (open-xy sdk/platform/opxy-1.2.0/mirror.cpp) as a perf-deep
// "machine": bin/cycles-mirror's vector cases plus two seconds of each display machine's real
// animated screen (tools/xyscreen/benchmark_frames.py: held notes, flipbook position sweeps).
// Spectral is absent: the frame baker has no SampleInput path for it (only Wavefile's).
// Fingerprints: the decoded screen at every COMPLETE commit (what the browser may show) per
// machine stream. wire_sha256 (every SysEx byte) is recorded but not checked: a scheduling change
// may legitimately reorder tiles; say so in the commit when complete_sha256 changes.
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { SUPPORT, WORK, SDK } from './build.mjs';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const ROOT = path.resolve(HERE, '../..');
export const MIRROR_MACHINES = ['wavestack', 'wavefile', 'maul', 'rupture', 'hoover', 'reese', 'lab808', 'patchboy', 'viper'];

export function runMirror({ log = () => {} } = {}) {
  const frames = path.join(WORK, 'mirror-frames');
  fs.rmSync(frames, { recursive: true, force: true });
  execFileSync(path.join(SUPPORT, 'venv/bin/python3'), [path.join(ROOT, 'tools/xyscreen/benchmark_frames.py'), '--out', frames, ...MIRROR_MACHINES],
    { env: { ...process.env, OPEN_XY_SDK: SDK }, stdio: ['ignore', 'ignore', 'inherit'] });
  log('xyscreen: frames baked');
  const text = execFileSync(path.join(ROOT, 'bin/cycles-mirror'), ['--frames', frames], { encoding: 'utf8', env: { ...process.env, OPEN_XY_SDK: SDK } });
  const result = { machine: 'xyscreen', kind: 'mirror', paths: {}, cases: {}, hotspots: {} };
  for (const l of text.split('\n')) {
    const v = /^(.{44}) +(\d+) cycles/.exec(l);
    if (v) { const name = v[1].trim().replace(/[^A-Za-z0-9]+/g, '-').replace(/-+$/, '').toLowerCase(); result.paths[`mirror.vector.${name}`] = { peak: +v[2] }; continue; }
    if (l.startsWith('{')) {
      const j = JSON.parse(l), id = j.case.replace(/\.565$/, '');
      result.paths[`mirror.${id}`] = { peak: j.max, mean: j.cycles, p95: j.p95, presents: j.presents, sent_fps: +j.sent_fps.toFixed(2), complete_fps: +j.complete_fps.toFixed(2) };
      result.cases[`mirror:${id}`] = { hash: j.complete_sha256, wire: j.wire_sha256, peak: j.max, mean: j.cycles };
    }
  }
  return result;
}
