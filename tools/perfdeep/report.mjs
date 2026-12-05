#!/usr/bin/env node
// Regenerates the generated part of docs/perf-deep.md from tools/perfdeep/baseline/*.json
// (between the BEGIN/END GENERATED markers). Run after bin/perf-deep --update.
import fs from 'node:fs';
import path from 'node:path';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const ROOT = path.resolve(HERE, '../..');
const DOC = path.join(ROOT, 'docs/perf-deep.md');
const CAUTION = 24000;
const LANES = { wavestack: 2689, wavefile: 2689, spectral: 2690, maul: 2691, rupture: 2691, hoover: 2692, reese: 2692, lab808: 2693, patchboy: 2693, ott: 2694, compactor: 2694, xyscreen: 2695, scene: 2696 };
const ORDER = ['hoover', 'reese', 'maul', 'rupture', 'lab808', 'patchboy', 'wavestack', 'wavefile', 'spectral', 'ott', 'compactor', 'fm2op', 'karplus', 'macroosc', 'timestretch', 'pingpong', 'ringmod'];
const B = Object.fromEntries(fs.readdirSync(path.join(HERE, 'baseline')).filter((f) => f.endsWith('.json')).map((f) => [f.slice(0, -5), JSON.parse(fs.readFileSync(path.join(HERE, 'baseline', f), 'utf8'))]));
const n = (x) => (x == null ? '—' : Math.round(x).toLocaleString('en-US'));
const vs = (x) => { const r = x / CAUTION; return `${r.toFixed(2)}×${r > 1 ? ' ⚠' : ''}`; };
const L = [];
const src = Object.values(B)[0]?.source || {};
L.push(`Baseline: xyboy \`${src.xyboy}\`, SDK \`${src.sdk}\` (headers ${src.sdkHeaders}). ${Object.values(B).reduce((a, r) => a + Object.keys(r.cases).length, 0).toLocaleString('en-US')} fingerprinted cases.`, '');

// ---- the table ----
L.push('### Every machine × path', '',
  'Cycles are per call: a voice render is one voice, one 64-frame block; "all voices" is the sum over the case\'s voices in one block; display is one frame on the GUI chip; preparation is a whole sample in 4096-frame steps on a file worker. **vs 24k** is the peak against the repository\'s 24,000-cycle voice caution target (SDK `tooling/cpu.py`: aim under 15k, drop risk above 24k per voice; effects aim under 30k, risk above 48k per block).', '',
  '| Machine | Path | Peak | Mean | Worst case | vs 24k |', '| --- | --- | ---: | ---: | --- | ---: |');
const row = (m, p, peak, mean, c, cmp = '') => L.push(`| ${m} | ${p} | ${n(peak)} | ${n(mean)} | ${c || ''} | ${cmp} |`);
for (const id of ORDER) {
  const r = B[id]; if (!r) continue;
  const label = r.core ? `${id} (core, reference)` : `**${id}**`;
  const P = r.paths;
  if (P['voice.render']) {
    row(label, 'voice render', P['voice.render'].peak, P['voice.render'].mean, P['voice.render'].peakCase, vs(P['voice.render'].peak));
    row(label, 'all voices, one block', P['voice.block'].peak, P['voice.block'].mean, P['voice.block'].peakCase);
    row(label, 'first block after a start', P['voice.first-block'].peak, P['voice.first-block'].mean, P['voice.first-block'].peakCase, vs(P['voice.first-block'].peak));
    if (P['voice.param-step']) row(label, 'block with a parameter step', P['voice.param-step'].peak, P['voice.param-step'].mean, P['voice.param-step'].peakCase, vs(P['voice.param-step'].peak));
    row(label, 'note start (initialize + start)', P['voice.start'].peak, P['voice.start'].mean, '');
    if (P['voice.retrigger']) row(label, 'retrigger (start on a playing voice)', P['voice.retrigger'].peak, P['voice.retrigger'].mean, '');
    if (P['voice.steal']) row(label, 'steal (destroy, zero, initialize, start)', P['voice.steal'].peak, P['voice.steal'].mean, '');
  }
  const preps = Object.entries(P).filter(([k]) => k.startsWith('prepare.'));
  if (preps.length) {
    const w = preps.reduce((a, b) => (b[1].total > a[1].total ? b : a));
    const ws = preps.reduce((a, b) => (b[1].worstStep > a[1].worstStep ? b : a));
    row(label, 'sample preparation (whole sample)', w[1].total, null, w[0].slice(8));
    row(label, 'preparation, worst 4096-frame step', ws[1].worstStep, null, ws[0].slice(8));
  }
  if (P['fx.process']) {
    row(label, 'effect block (stereo)', P['fx.process'].peak, P['fx.process'].mean, P['fx.process'].peakCase);
    if (P['fx.param-step']) row(label, 'effect block with a parameter step', P['fx.param-step'].peak, P['fx.param-step'].mean, P['fx.param-step'].peakCase);
    if (P['fx.sidechain-on']) row(label, 'sidechain on (all max, by mode)', P['fx.sidechain-on'].peak, P['fx.sidechain-on'].mean, P['fx.sidechain-on'].peakCase);
    if (P['fx.sidechain-off']) row(label, 'sidechain off (all max, by mode)', P['fx.sidechain-off'].peak, P['fx.sidechain-off'].mean, P['fx.sidechain-off'].peakCase);
  }
  if (P['router.press']) {
    row(label, 'router key press (full chord)', P['router.press'].peak, P['router.press'].mean, P['router.press'].peakCase);
    row(label, 'router key release', P['router.release'].peak, P['router.release'].mean, P['router.release'].peakCase);
  }
  if (P.display) row(label, 'display frame (worst state)', P.display.peak, P.display.mean, P.display.peakCase);
}
if (B.xyscreen) for (const [k, p] of Object.entries(B.xyscreen.paths)) if (!k.startsWith('mirror.vector.')) row('**xyscreen mirror**', `present, ${k.slice(7)} screen (2 s animated)`, p.peak, p.mean, `${p.sent_fps} sent / ${p.complete_fps} complete fps`);
L.push('');

// ---- display states ----
const disp = ORDER.filter((id) => B[id]?.paths?.display);
const states = [...new Set(disp.flatMap((id) => Object.keys(B[id].paths).filter((k) => k.startsWith('display.')).map((k) => k.slice(8))))]
  .filter((s) => !s.startsWith('default-') && !s.startsWith('stress-'));
L.push('### Display peak cycles per screen state', '', 'Frame-callback cycles on the GUI chip (a 60.06 Hz frame is 6.66 M cycles). Sample machines draw with their main source ready; their extra states (other sources, none/pending/failed) are in the baseline JSON.', '',
  `| State | ${disp.join(' | ')} |`, `| --- |${disp.map(() => ' ---: |').join('')}`);
for (const s of states) L.push(`| ${s} | ${disp.map((id) => n(B[id].paths[`display.${s}`]?.peak)).join(' | ')} |`);
L.push('');

// ---- preparation ----
const prepIds = ORDER.filter((id) => B[id] && Object.keys(B[id].paths).some((k) => k.startsWith('prepare.')));
L.push('### Sample preparation', '', 'Whole-sample cycles (ms at 400 MHz) and the worst 4096-frame step. Sources are generated by `corpus.mjs` (no WAVs are committed).', '',
  '| Machine | Source | Total | ms | Worst step | Status |', '| --- | --- | ---: | ---: | ---: | --- |');
for (const id of prepIds) for (const [k, p] of Object.entries(B[id].paths).filter(([k]) => k.startsWith('prepare.')))
  L.push(`| ${id}${B[id].core ? ' (core)' : ''} | ${k.slice(8)} | ${n(p.total)} | ${(p.total / 4e5).toFixed(1)} | ${n(p.worstStep)} | ${p.status} |`);
L.push('');

// ---- scenes ----
if (B.scene) {
  L.push('### Full-OS scenes (#2637 emulator)', '', `Whole OS audio block (mixer, stock envelopes/filters/effects, our machines through the SDK adapters) in firmware \`${B.scene.firmware}\` built from this tree. Budget: 580,499 cycles per block at 400 MHz.`, '',
    '| Scene | Tracks | Voices/track | Sends | Mean | Peak | Mean % | Peak % |', '| --- | --- | ---: | --- | ---: | ---: | ---: | ---: |');
  for (const [k, p] of Object.entries(B.scene.paths)) L.push(`| ${k.slice(6)} | ${p.tracks} | ${p.voices} | ${p.fx} | ${n(p.mean)} | ${n(p.peak)} | ${p.meanPercent}% | ${p.peakPercent}%${p.peakPercent > 100 ? ' ⚠' : ''} |`);
  L.push('');
}
if (B.xyscreen) {
  L.push('### Mirror vector cases (bin/cycles-mirror)', '', '| Case | Cycles |', '| --- | ---: |');
  for (const [k, p] of Object.entries(B.xyscreen.paths)) if (k.startsWith('mirror.vector.')) L.push(`| ${k.slice(14)} | ${n(p.peak)} |`);
  L.push('');
}

// ---- hotspots ----
const fnRows = [];
for (const id of ORDER) {
  const r = B[id]; if (!r || r.core) continue;
  for (const [kind, h] of Object.entries(r.hotspots)) for (const f of h.functions) {
    if (/^_pd_|^_memset$|^_memcpy$/.test(f.function)) continue;
    const audio = kind === 'render' || kind === 'process';
    const voices = kind === 'render' ? r.cases[h.case]?.voices ?? 1 : 1;
    fnRows.push({ id, kind, case: h.case, audio, f, voices, weight: f.cycles * voices });
  }
}
const loopText = (l) => l ? `loop ${l.at} (${l.insns} insns): ${n(l.cycles)}/call${l.stack ? `, ${l.stack} stack ops` : ''}${l.mul32 ? `, ${l.mul32} mul32` : ''}${l.divide ? `, ${l.divide} divide` : ''}${l.calls ? `, ${l.calls} calls` : ''}` : 'no hardware loop';
const cls = (c) => Object.entries(c).filter(([, v]) => v).map(([k, v]) => `${k} ${n(v)}`).join(', ');
L.push('### Top 10 audio-chip hotspots', '', 'Ranked by cycles per 64-frame block at stake in the worst case found: a voice function\'s cycles per call times the voices playing, an effect\'s per block. Classes are cycles per call spent in 32-bit multiplies (`Rx *= Ry`), divide helpers/`DIVS`/`DIVQ`, stack (`[SP±]`/`[FP±]`, i.e. spills and locals), call/prologue overhead and conditional branches.', '',
  '| # | Lane | Machine | Path (worst case) | Function | Cycles/call | ×voices | Hottest loop | Classes |', '| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |');
fnRows.filter((r) => r.audio).sort((a, b) => b.weight - a.weight).slice(0, 10).forEach((r, i) =>
  L.push(`| ${i + 1} | #${LANES[r.id]} | ${r.id} | ${r.kind} (${r.case}) | \`${r.f.function}\` | ${n(r.f.cycles)} | ${r.voices} | ${loopText(r.f.loops[0])} | ${cls(r.f.classes)} |`));
L.push('', '### Top GUI-chip hotspots (display, preparation, routing)', '',
  '| # | Lane | Machine | Path (worst case) | Function | Cycles/call | Hottest loop | Classes |', '| ---: | --- | --- | --- | --- | ---: | --- | --- |');
fnRows.filter((r) => !r.audio && r.kind !== 'start').sort((a, b) => b.f.cycles / (b.kind === 'prepare' ? 1000 : 1) - a.f.cycles / (a.kind === 'prepare' ? 1000 : 1)).slice(0, 10).forEach((r, i) =>
  L.push(`| ${i + 1} | #${LANES[r.id]} | ${r.id} | ${r.kind} (${r.case}) | \`${r.f.function}\` | ${n(r.f.cycles)}${r.kind === 'prepare' ? ' (whole sample)' : ''} | ${loopText(r.f.loops[0])} | ${cls(r.f.classes)} |`));
L.push('');

L.push('### Ranked hotspots per machine', '', 'For each path, the worst case re-run under the ISS profiler; the top functions with cycles per call, share of the path, stack frame (`-fstack-usage`), code bytes, instruction-class cycles and their hottest hardware loops (offsets into the function; read them in the build\'s `unit*.s` / `disasm.txt` under `$OPXY_PRIVATE/work/perfdeep/build/<machine>-<hash>/`).', '');
for (const id of ORDER) {
  const r = B[id]; if (!r) continue;
  L.push(`#### ${id}${r.core ? ' (core, reference)' : ''}${LANES[id] ? ` — lane #${LANES[id]}` : ''}`, '');
  for (const [kind, h] of Object.entries(r.hotspots)) {
    if (kind === 'start') continue;
    L.push(`- **${kind}** — worst case \`${h.case}\`: ${n(h.cyclesPerCall)} cycles/${kind === 'prepare' ? 'sample' : 'call'} over ${h.calls} calls`);
    for (const f of h.functions.filter((f) => !/^_pd_/.test(f.function)).slice(0, 5))
      L.push(`  - \`${f.function}\` ${n(f.cycles)} (${f.share}%)${f.frame != null ? `, frame ${f.frame} B` : ''}${f.bytes ? `, ${f.bytes} B code` : ''}${f.divideCallSites ? `, ${f.divideCallSites} divide call sites` : ''}; ${cls(f.classes) || 'no flagged classes'}${f.loops.length ? '; ' + f.loops.map(loopText).join('; ') : ''}`);
  }
  L.push('');
}

const doc = fs.readFileSync(DOC, 'utf8');
const a = doc.indexOf('<!-- BEGIN GENERATED -->'), z = doc.indexOf('<!-- END GENERATED -->');
if (a < 0 || z < 0) throw new Error('docs/perf-deep.md lacks the GENERATED markers');
fs.writeFileSync(DOC, doc.slice(0, a) + '<!-- BEGIN GENERATED -->\n<!-- tools/perfdeep/report.mjs from tools/perfdeep/baseline/*.json; do not edit by hand -->\n\n' + L.join('\n') + '\n' + doc.slice(z));
console.log(`docs/perf-deep.md: ${L.length} generated lines`);
