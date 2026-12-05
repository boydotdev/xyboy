#!/usr/bin/env node
// bin/perf-deep: see docs/perf-deep.md.
//   node tools/perfdeep/perfdeep.mjs [--check | --update] [--no-profile] [--json FILE] [MACHINE...]
// MACHINE: an id (machines/<id> or a core machine), "ours" (default), "core", "all", "xyscreen" (mirror),
// "scene" (dense multi-track scenes on the full-OS emulator; --package DIR reuses a built package).
import fs from 'node:fs';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';
import path from 'node:path';
import { machineInfo, CORE, WORK, SDK, cxxFlags } from './build.mjs';
import { runMachine } from './run.mjs';
import { runMirror } from './mirror.mjs';
import { runScenes } from './scene.mjs';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const ROOT = path.resolve(HERE, '../..');
const BASELINE = path.join(HERE, 'baseline');
const OURS = fs.readdirSync(path.join(ROOT, 'machines')).filter((x) => fs.existsSync(path.join(ROOT, 'machines', x, 'definition.json'))).sort();
const COREIDS = ['fm2op', 'karplus', 'macroosc', 'pingpong', 'ringmod', 'timestretch'];

const args = process.argv.slice(2);
const flag = (f) => { const i = args.indexOf(f); if (i >= 0) { args.splice(i, 1); return true; } return false; };
const opt = (f) => { const i = args.indexOf(f); if (i >= 0) { const v = args[i + 1]; args.splice(i, 2); return v; } return null; };
const allowSdk = flag('--allow-sdk-change'), check = flag('--check'), update = flag('--update'), noProfile = flag('--no-profile'), quiet = flag('--quiet');
const jsonOut = opt('--json'), packageDir = opt('--package');
let ids = [];
for (const a of args.length ? args : ['ours']) {
  if (a === 'ours') ids.push(...OURS); else if (a === 'core') ids.push(...COREIDS); else if (a === 'all') ids.push(...OURS, ...COREIDS, 'xyscreen', 'scene');
  else ids.push(a.replace(/^machines\//, '').replace(/\/$/, ''));
}
ids = [...new Set(ids)];
const dirOf = (id) => fs.existsSync(path.join(ROOT, 'machines', id, 'definition.json')) ? path.join(ROOT, 'machines', id) : path.join(CORE, id);

// What the machine code is compiled against: public headers, freestanding/blackfin units, flags.
function sdkInfo() {
  const h = crypto.createHash('sha256');
  for (const d of ['sdk/include/opxy', 'sdk/platform/blackfin', 'sdk/platform/blackfin/freestanding']) for (const f of fs.readdirSync(path.join(SDK, d)).sort()) {
    const p = path.join(SDK, d, f); if (fs.statSync(p).isFile()) { h.update(f); h.update(fs.readFileSync(p)); } }
  h.update(cxxFlags().join(' '));
  const git = (...a) => { try { return execFileSync('git', ['-C', ...a], { encoding: 'utf8' }).trim(); } catch { return null; } };
  return { sdk: git(SDK, 'rev-parse', '--short=12', 'HEAD'), sdkHeaders: h.digest('hex').slice(0, 16), xyboy: git(ROOT, 'rev-parse', '--short=12', 'HEAD'),
    dirty: !!git(ROOT, 'status', '--porcelain', '--', 'machines', 'tools/perfdeep') };
}
const SDKINFO = sdkInfo();
const fmt = (n) => (n == null ? '—' : Math.round(n).toLocaleString('en-US'));
let failed = false;
const results = {};
for (const id of ids) {
  const t0 = Date.now();
  const log = quiet ? () => {} : (s) => console.error(s);
  const r = id === 'xyscreen' ? runMirror({ log }) : id === 'scene' ? runScenes({ log, packageDir })
    : runMachine(machineInfo(dirOf(id)), { profile: !noProfile, log: quiet ? () => {} : (s) => console.error(s) });
  r.core = COREIDS.includes(id);
  r.source = SDKINFO;
  r.seconds = +((Date.now() - t0) / 1000).toFixed(1);
  results[id] = r;
  fs.mkdirSync(path.join(WORK, 'runs'), { recursive: true });
  fs.writeFileSync(path.join(WORK, 'runs', `${id}.json`), JSON.stringify(r, null, 1) + '\n');
  const basePath = path.join(BASELINE, `${id}.json`);
  const base = fs.existsSync(basePath) ? JSON.parse(fs.readFileSync(basePath, 'utf8')) : null;
  console.log(`\n== ${id} (${r.kind}, ${Object.keys(r.cases).length} cases, ${r.seconds}s)`);
  // Path table, against the baseline when there is one.
  for (const [name, p] of Object.entries(r.paths)) {
    if (name.startsWith('display.') && !check) continue;
    const b = base?.paths?.[name];
    const peak = p.peak ?? p.total, bpeak = b ? (b.peak ?? b.total) : null;
    const delta = bpeak ? ` (${peak === bpeak ? 'same' : `${((peak / bpeak - 1) * 100).toFixed(1)}% vs baseline ${fmt(bpeak)}`})` : '';
    const mean = p.mean != null ? ` mean ${fmt(p.mean)}` : p.worstStep != null ? ` worst step ${fmt(p.worstStep)}, ${p.status}` : '';
    console.log(`  ${name.padEnd(28)} ${p.peak != null ? 'peak' : 'total'} ${fmt(peak).padStart(12)}${mean}${p.peakCase ? `  [${p.peakCase}]` : ''}${delta}`);
  }
  if (check || base) {
    if (!base) { console.log(`  no baseline for ${id}: run with --update first`); failed = true; continue; }
    if (base.source?.sdkHeaders && base.source.sdkHeaders !== SDKINFO.sdkHeaders) {
      console.log(`  SDK headers/flags differ from the baseline's (${base.source.sdk} ${base.source.sdkHeaders} vs ${SDKINFO.sdk} ${SDKINFO.sdkHeaders}): wrong OPEN_XY_SDK?` +
        (allowSdk ? ' (--allow-sdk-change: comparing anyway)' : ' Pass --allow-sdk-change for a deliberate SDK change.'));
      if (!allowSdk) { failed = true; continue; }
    }
    const bad = [], missing = [], extra = [];
    for (const [k, c] of Object.entries(base.cases)) { if (!r.cases[k]) missing.push(k); else if (r.cases[k].hash !== c.hash) bad.push(k); }
    for (const k of Object.keys(r.cases)) if (!base.cases[k]) extra.push(k);
    const ok = !bad.length && !missing.length && !extra.length;
    console.log(`  fingerprints: ${Object.keys(base.cases).length - bad.length - missing.length}/${Object.keys(base.cases).length} bit-exact` +
      (bad.length ? `; DIFFERENT: ${bad.join(', ')}` : '') + (missing.length ? `; missing: ${missing.join(', ')}` : '') + (extra.length ? `; new cases: ${extra.join(', ')}` : ''));
    if (check && !ok) failed = true;
  }
  if (update) {
    fs.mkdirSync(BASELINE, { recursive: true });
    fs.writeFileSync(basePath, JSON.stringify(r, null, 1) + '\n');
    console.log(`  baseline written: ${path.relative(ROOT, basePath)}`);
  }
}
if (jsonOut) fs.writeFileSync(jsonOut, JSON.stringify(results, null, 1) + '\n');
if (check) console.log(failed ? '\nCHECK FAILED: output differs from the golden corpus (or a baseline is missing)' : '\nCHECK PASSED: every case bit-exact');
process.exit(failed ? 1 : 0);
