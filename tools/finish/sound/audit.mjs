#!/usr/bin/env node
// bin/sound-audit: see docs/finish/README.md.
//   node tools/finish/sound/audit.mjs [--machine id[,id...]] [--out DIR] [--wav] [ours|core|all|ID...]
// Renders every machine through the native ISS path bin/perf-deep uses (so the audio is the
// device's integer audio) and measures loudness, peak, crest, DC, clicks, zipper, aliasing,
// tails, 8-voice headroom, mono/poly level and preset spread. Deterministic: same tree, same JSON.
import fs from 'node:fs';
import path from 'node:path';
import { machineInfo, CORE, PRIVATE } from '../../perfdeep/build.mjs';
import { fxCases, positions, noteHz, increment, word } from '../../perfdeep/corpus.mjs';
import { Rig, words8, monoOf, peakOf } from './rig.mjs';
import * as D from './dsp.mjs';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const ROOT = path.resolve(HERE, '../../..');
const OURS = fs.readdirSync(path.join(ROOT, 'machines')).filter((x) => fs.existsSync(path.join(ROOT, 'machines', x, 'definition.json'))).sort();
const COREIDS = ['fm2op', 'karplus', 'macroosc', 'pingpong', 'ringmod', 'timestretch'];

const args = process.argv.slice(2);
const flag = (f) => { const i = args.indexOf(f); if (i >= 0) { args.splice(i, 1); return true; } return false; };
const opt = (f) => { const i = args.indexOf(f); if (i >= 0) { const v = args[i + 1]; args.splice(i, 2); return v; } return null; };
const wav = flag('--wav'), compare = flag('--compare'), update = flag('--update');
const BASELINE = path.join(HERE, 'baseline');
const outDir = path.resolve(opt('--out') || path.join(PRIVATE, 'work/sound-audit'));
const only = opt('--machine');
let ids = [];
for (const a of only ? only.split(',') : args.length ? args : ['all']) {
  if (a === 'ours') ids.push(...OURS); else if (a === 'core') ids.push(...COREIDS); else if (a === 'all') ids.push(...OURS, ...COREIDS);
  else ids.push(a.replace(/^machines\//, '').replace(/\/$/, ''));
}
ids = [...new Set(ids)];
const dirOf = (id) => fs.existsSync(path.join(ROOT, 'machines', id, 'definition.json')) ? path.join(ROOT, 'machines', id) : path.join(CORE, id);
fs.mkdirSync(outDir, { recursive: true });

// ---- the plan ----
const NOTE = 48;                                    // C3: level, transients, zipper
const RANGE = [12, 24, 36, 48, 60, 72, 84, 96, 104]; // lowest octave .. G#7
const CHORD = [36, 43, 48, 52, 55, 60, 64, 67];      // 8-voice poly (first `capacity` notes)
const KNOB = [0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1];
const B = { level: 690, edge: 320, range: 160, poly: 160, trans: 192, sweep: 288, tailMax: 2756 };

function settingsOf(m) {
  const d = m.definition, Dv = d.parameters.map((p) => p.default);
  const pv = (pr) => d.parameters.map((p) => pr[p.id] ?? p.default);
  const main = [['defaults', Dv], ...Object.entries(d.presets || {}).map(([n, pr]) => [`preset:${n}`, pv(pr)]), ['max', d.parameters.map(() => 1)]];
  const edges = [['zeros', d.parameters.map(() => 0)]];
  d.parameters.forEach((p, i) => positions(p).forEach((v) => {
    const x = Dv.slice(); x[i] = v;
    const lab = p.mapping?.kind === 'enum' ? p.mapping.labels[Math.floor(v * p.mapping.labels.length)] : String(v);
    edges.push([`edge:${p.id}=${lab}`, x]);
  }));
  return { main, edges, defaults: Dv };
}

function writeWav(file, chs) {
  const n = chs[0].length, c = chs.length, buf = Buffer.alloc(44 + n * c * 3);
  buf.write('RIFF', 0); buf.writeUInt32LE(36 + n * c * 3, 4); buf.write('WAVEfmt ', 8); buf.writeUInt32LE(16, 16);
  buf.writeUInt16LE(1, 20); buf.writeUInt16LE(c, 22); buf.writeUInt32LE(44100, 24); buf.writeUInt32LE(44100 * 3 * c, 28);
  buf.writeUInt16LE(3 * c, 32); buf.writeUInt16LE(24, 34); buf.write('data', 36); buf.writeUInt32LE(n * c * 3, 40);
  let o = 44; for (let i = 0; i < n; i++) for (let k = 0; k < c; k++) { buf.writeIntLE(Math.max(-8388608, Math.min(8388607, Math.round(chs[k][i] * 8388608))), o, 3); o += 3; }
  fs.writeFileSync(file, buf);
}
const slug = (s) => s.replace(/[^A-Za-z0-9=._-]+/g, '_');
const same = (a, b, n) => { for (let i = 0; i < n; i++) if (a[i] !== b[i]) return false; return true; };

// ---- voices (synths and sample engines) ----
function auditVoice(m, rig, log) {
  const { main, edges } = settingsOf(m);
  const cap = Math.min(8, m.definition.resources?.voiceCapacity || 8);
  const halfDb = D.dba((m.definition.resources?.outputPeakQ31 ?? 1073741824) / 2147483648);
  const R = { settings: {}, edges: {}, sweeps: {} };
  const save = (name, chs) => { if (wav) writeWav(path.join(outDir, m.id, `${slug(name)}.wav`), chs); };
  if (wav) fs.mkdirSync(path.join(outDir, m.id), { recursive: true });
  let defaultsStream = null;
  for (const [name, vals] of main) {
    const w = words8(vals), words = () => w;
    const r = {};
    // Level + tail: one voice at C3 for 1 s; continue to 4 s while it is still decaying.
    let run = rig.play({ voices: [{ note: NOTE }], blocks: B.level, words });
    let x = monoOf(run.voices[0]);
    const br = D.blockRms(x), head = Math.max(...br.slice(0, 64)), last = D.db(D.meanSq(x, x.length - 64 * 64));
    if (last < head - 20 && last > -200) { run = rig.play({ voices: [{ note: NOTE }], blocks: B.tailMax, words }); x = monoOf(run.voices[0]); }
    if (name === 'defaults') defaultsStream = x;
    r.level = { ...D.level(x, 0, Math.min(x.length, B.level * 64)), overHalf: +(D.dba(peakOf(run.voices[0])) - halfDb).toFixed(1) };
    r.dc = D.r1(D.dba(D.mean(x, 64 * 64, Math.min(x.length, B.level * 64))));
    r.tail = tailOf(x, head);
    save(`${name}-C3`, run.voices[0]);
    // Note range, one voice: level per note; aliasing at C6/C7 over the last 8192 frames.
    r.range = {};
    let alone36 = null;
    for (const note of RANGE) {
      const q = rig.play({ voices: [{ note }], blocks: B.range, words }), y = monoOf(q.voices[0]);
      if (note === 36) alone36 = y;
      const e = { lufs: D.r1(D.lufs(y, 32 * 64)), peak: D.r1(D.dba(D.peak(y, 32 * 64))) };
      if ((note === 84 || note === 96) && !m.router && e.lufs > -40) {
        const up = monoOf(rig.play({ voices: [{ note: note + 0.5 }], blocks: B.range, words }).voices[0]);
        Object.assign(e, D.aliasing(y, y.length - 8192, up, up.length - 8192, increment(noteHz(note)) * 44100 / 4294967296));
      }
      r.range[note] = e;
    }
    // Poly: `cap` voices of a spread chord; voice 0 (C2) against the same note alone.
    const pv = CHORD.slice(0, cap).map((note) => ({ note }));
    const p = rig.play({ voices: pv, blocks: B.poly, words });
    const v0 = monoOf(p.voices[0]), mix = monoOf(p.mix);
    r.poly = { voices: cap, sumPeak: D.r1(D.dba(peakOf(p.mix))), sumLufs: D.r1(D.lufs(mix, 32 * 64)), overs: countOver(p.mix, 1),
      voiceJump: D.r1(D.lufs(v0, 32 * 64) - D.lufs(alone36, 32 * 64)), independent: same(v0, alone36, v0.length) };
    save(`${name}-poly`, p.mix);
    // Transients: note-on at 0, retrigger at 64, steal to G3 at 128; release modelled at 176.
    const t = rig.play({ voices: [{ note: NOTE }], blocks: B.trans, words, events: (b) => (b === 64 ? [{ v: 0, kind: 'retrigger' }] : b === 128 ? [{ v: 0, kind: 'steal', note: 55 }] : []) });
    const y = monoOf(t.voices[0]);
    r.clicks = { on: D.click(y, 0, 0, 60 * 64), retrigger: D.click(y, 64 * 64, 24 * 64, 120 * 64), steal: D.click(y, 128 * 64, 100 * 64, 176 * 64), off: offClick(y, 176 * 64) };
    save(`${name}-transients`, t.voices[0]);
    R.settings[name] = r;
  }
  // Edges: each control at each end (enum: each option), others at default; zeros.
  for (const [name, vals] of edges) {
    const w = words8(vals);
    const q = rig.play({ voices: [{ note: NOTE }], blocks: B.edge, words: () => w }), y = monoOf(q.voices[0]);
    R.edges[name] = { ...D.level(y), overHalf: +(D.dba(peakOf(q.voices[0])) - halfDb).toFixed(1), asDefaults: same(y, defaultsStream, y.length) };
  }
  // Sweeps: each continuous control 0 -> 1 over 256 blocks (one step per block, as the OS sends them).
  // A one-shot (defaults decay) is retriggered every 24 blocks so the sweep has sound to judge;
  // those blocks are left out of the edge/interior comparison, and the static reference does the same.
  const dv = settingsOf(m).defaults;
  const oneShot = R.settings.defaults.tail.kind !== 'sustains';
  const evs = (b) => (oneShot && b > 0 && b % 24 === 0 ? [{ v: 0, kind: 'retrigger' }] : []);
  const skip = new Set(oneShot ? Array.from({ length: 13 }, (_, k) => 24 * (k + 1)) : []);
  const dw = words8(dv);
  const staticRef = D.blockEdge(monoOf(rig.play({ voices: [{ note: NOTE }], blocks: B.sweep, words: () => dw, events: evs }).voices[0]), 32 * 64, B.sweep * 64, skip);
  m.definition.parameters.forEach((p, i) => {
    if (p.mapping?.kind === 'enum') return;
    const words = (b) => { const v = dv.slice(); v[i] = Math.min(1, Math.max(0, (b - 32) / 255)); return words8(v); };
    const cache = new Map(); const wf = (b) => { const k = Math.min(288, Math.max(31, b)); if (!cache.has(k)) cache.set(k, words(k)); return cache.get(k); };
    const q = rig.play({ voices: [{ note: NOTE }], blocks: B.sweep, words: wf, events: evs }), y = monoOf(q.voices[0]);
    const z = D.blockEdge(y, 32 * 64, B.sweep * 64, skip);
    // Dead travel with the others at default; if dead there, again with the others at maximum
    // (a control that only works when another is up, e.g. an LFO depth with the LFO off).
    const dead = (base) => D.deadTravel(KNOB.map((pos) => { const v = base.slice(); v[i] = pos; const w = words8(v);
      return D.features(monoOf(rig.play({ voices: [{ note: NOTE }], blocks: 64, words: () => w }).voices[0])); }));
    const flat = dead(dv), flatMax = flat > T.flat ? dead(dv.map(() => 1)) : null;
    R.sweeps[p.id] = { zipper: D.r1(z.edge - staticRef.edge), worstEdge: z.worstEdge, flatTravel: flat, flatTravelOthersMax: flatMax };
    save(`sweep-${p.id}`, q.voices[0]);
  });
  R.staticEdge = staticRef; R.oneShot = oneShot;
  log(`${m.id}: done`);
  return R;
}

function countOver(chs, lim) { let n = 0; for (const c of chs) for (let i = 0; i < c.length; i++) if (Math.abs(c[i]) >= lim) n++; return n; }

// Release modelled as the fastest musical amp release (exponential, 2 ms time constant) from e.
function offClick(y, e) {
  const z = new Float64Array(y.length);
  for (let i = 0; i < y.length; i++) z[i] = i < e ? y[i] : y[i] * Math.exp(-(i - e) / 88.2);
  return D.click(z, e, 140 * 64, 176 * 64);
}

// Does a single voice reach silence? head: loudest early block (dB). A sustaining voice is ended
// by the OS amp envelope; only a voice with its own decay is judged.
function tailOf(x, head) {
  const lastDb = D.db(D.meanSq(x, x.length - 64 * 64));
  if (lastDb > head - 20) return { kind: 'sustains', seconds: +(x.length / 44100).toFixed(2) };
  return { ...D.tail(x), seconds: +(x.length / 44100).toFixed(2) };
}

// ---- send effects ----
function auditFx(m, rig, log) {
  const { main, edges, defaults } = settingsOf(m);
  const R = { settings: {}, edges: {}, sweeps: {} };
  const fresh = () => fxCases(m);   // fresh seeded program per run: identical input every time
  if (wav) fs.mkdirSync(path.join(outDir, m.id), { recursive: true });
  // vals: normalized controls, or b -> normalized controls. Returns the wet return [L, R] and, at
  // full send, what the listener hears: wet + Dry x source (the stock mixer's dryParameter law,
  // open-xy docs/api.md "Effects"; Dry is not the effect's to apply).
  const di = m.definition.parameters.findIndex((p) => p.id === m.meta.dryParameter);
  const run = (vals, blocks, input = 'program', silentAfter = null) => {
    const f = fresh(), fn = typeof vals === 'function' ? vals : () => vals, cache = new Map();
    const words = (b) => { const v = fn(b), k = v.join(','); if (!cache.has(k)) cache.set(k, words8(v)); return cache.get(k); };
    const z = [new Int32Array(64), new Int32Array(64)], src = [new Float64Array(blocks * 64), new Float64Array(blocks * 64)];
    const inp = (b) => { const io = silentAfter != null && b >= silentAfter ? z : f.audio[input](b); for (let c = 0; c < 2; c++) for (let k = 0; k < 64; k++) src[c][b * 64 + k] = io[c][k] / 2147483648; return io; };
    const wet = rig.process({ blocks, words, input: inp, key: m.definition.resources?.sidechain ? f.key : null });
    const heard = wet.map((c) => Float64Array.from(c));
    if (di >= 0) for (let b = 0; b < blocks; b++) { const d = fn(b)[di]; for (let c = 0; c < 2; c++) for (let k = b * 64; k < b * 64 + 64; k++) heard[c][k] += d * src[c][k]; }
    wet.heard = heard;
    return wet;
  };
  // Input program level (reference for gain).
  const f0 = fresh(), inL = new Float64Array(B.level * 64);
  for (let b = 0; b < B.level; b++) { const [l, r] = f0.audio.program(b); for (let k = 0; k < 64; k++) inL[b * 64 + k] = 0.5 * (l[k] + r[k]) / 2147483648; }
  R.input = D.level(inL); R.dryParameter = m.meta.dryParameter ?? null;
  let defaultsOut = null;
  for (const [name, vals] of main) {
    const o = run(vals, B.level), y = monoOf(o.heard);
    if (name === 'defaults') defaultsOut = y;
    const r = { level: { ...D.level(y), gain: D.r1(D.lufs(y) - R.input.lufs), wetGain: D.r1(D.lufs(monoOf(o)) - R.input.lufs), overs: countOver(o, 0.99999) } };
    // Tail: program for 1 s, then silence for 3 s.
    const t = run(vals, B.tailMax, 'program', B.level), ty = monoOf(t);
    r.tail = D.tail(ty.subarray(B.level * 64));
    // Aliasing: a -6 dBFS sine at C6 and C7.
    r.range = {};
    for (const note of [84, 96]) {
      const hz = noteHz(note), sine = (f) => (b) => { const L = new Int32Array(64); for (let k = 0; k < 64; k++) L[k] = word(0.5 * Math.sin(2 * Math.PI * f * (b * 64 + k) / 44100)); return [L, Int32Array.from(L)]; };
      const w = words8(vals), q = rig.process({ blocks: B.range, words: () => w, input: sine(hz), key: null }), qy = monoOf(q);
      const u = monoOf(rig.process({ blocks: B.range, words: () => w, input: sine(hz * D.DETUNE), key: null }));
      r.range[note] = { level: D.r1(D.lufs(qy, 32 * 64)), ...D.aliasing(qy, qy.length - 8192, u, u.length - 8192, hz) };
    }
    if (wav) writeWav(path.join(outDir, m.id, `${slug(name)}-tail.wav`), t);
    R.settings[name] = r;
  }
  for (const [name, vals] of edges) {
    const o = run(vals, B.edge), y = monoOf(o.heard);
    R.edges[name] = { ...D.level(y), gain: D.r1(D.lufs(y) - R.input.lufs), overs: countOver(o, 0.99999), asDefaults: same(y, defaultsOut, y.length) };
  }
  const staticRef = D.blockEdge(defaultsOut, 32 * 64, B.sweep * 64);
  m.definition.parameters.forEach((p, i) => {
    const enumd = p.mapping?.kind === 'enum';
    const o = run((b) => { const v = defaults.slice(); v[i] = enumd ? (b >= 144 ? 1 : 0) : Math.min(1, Math.max(0, (b - 32) / 255)); return v; }, B.sweep), y = monoOf(o.heard);
    const z = D.blockEdge(y, 32 * 64, B.sweep * 64);
    const dead = (base) => D.deadTravel(KNOB.map((pos) => { const v = base.slice(); v[i] = pos; return D.features(monoOf(run(v, 64).heard)); }));
    const flat = enumd ? null : dead(defaults), flatMax = flat > T.flat ? dead(defaults.map(() => 1)) : null;
    R.sweeps[p.id] = enumd ? { step: D.click(y, 144 * 64, 64 * 64, 200 * 64) } : { zipper: D.r1(z.edge - staticRef.edge), worstEdge: z.worstEdge, flatTravel: flat, flatTravelOthersMax: flatMax };
    if (wav) writeWav(path.join(outDir, m.id, `sweep-${p.id}.wav`), o.heard);
  });
  R.staticEdge = staticRef;
  log(`${m.id}: done`);
  return R;
}

// ---- findings ----
// Thresholds (docs/finish/README.md). Each finding: machine, setting, metric, value, why.
const T = { overHalf: 0.1, dc: -60, click: -30, offClick: -30, zipper: 3, worstEdge: 12, line: -45, nonHarm: -30, jump: 1, spread: 6, flat: 34, coreGap: 4, sumOver: 0 };
function findings(id, R, core) {
  const f = [];
  const add = (sev, setting, metric, value, why) => f.push({ machine: id, sev, setting, metric, value, why });
  const S = R.settings;
  for (const [name, r] of Object.entries(S)) {
    if (r.level?.overHalf > T.overHalf) add(r.level.overHalf, name, 'peak over half scale', `+${r.level.overHalf} dB`, 'SDK contract: one voice peaks at most at half scale');
    if (r.dc != null && r.dc > T.dc) add((r.dc - T.dc) / 2, name, 'DC', `${r.dc} dBFS`, 'offset steals headroom and thumps on gate');
    if (r.clicks) for (const [k, v] of Object.entries(r.clicks)) if (v != null && v > (k === 'off' ? T.offClick : T.click)) add((v - T.click) / 4, name, `click at ${k}`, `${v} dB re RMS`, k === 'on' ? 'the voice starts with a step (the OS attack hides it only if attack > 0)' : 'a step sharper than anything the sound does by itself');
    if (r.tail && ['limit-cycle', 'stuck-dc'].includes(r.tail.kind)) add(4, name, 'tail', `${r.tail.kind} ${r.tail.floor} dBFS`, 'never reaches silence and stops falling');
    for (const [note, e] of Object.entries(r.range || {})) {
      if (e.alias != null && e.alias > T.line) add((e.alias - T.line) / 5, name, `aliasing at ${noteName(+note)}`, `${e.alias} dB @ ${e.aliasHz} Hz`, 'a partial that does not follow the pitch (folded at Nyquist)');
    }
    if (r.poly && Math.abs(r.poly.voiceJump) > T.jump) add(Math.abs(r.poly.voiceJump), name, 'mono vs poly', `${r.poly.voiceJump} dB`, 'a voice changes level when others play');
    if (r.poly && core?.sumPeak != null && r.poly.sumPeak > core.sumPeak + 3) add((r.poly.sumPeak - core.sumPeak - 3) / 2, name, '8-voice headroom', `${r.poly.sumPeak} dBFS raw sum (${r.poly.overs} samples >= FS)`, `hotter than the hottest core synth chord (${core.sumPeak} dBFS)`);
  }
  for (const [name, e] of Object.entries(R.edges || {})) {
    if (e.overHalf > T.overHalf) add(e.overHalf, name, 'peak over half scale', `+${e.overHalf} dB`, 'SDK contract: one voice peaks at most at half scale');
    if (e.overs > 0) add(3, name, 'output clips', `${e.overs} samples`, 'effect output reaches full scale');
  }
  for (const [pid, s] of Object.entries(R.sweeps || {})) {
    if (s.zipper > T.zipper) add((s.zipper - T.zipper) / 2 + 1, `sweep ${pid}`, 'zipper', `+${s.zipper} dB at block edges`, 'per-block parameter steps audible as a buzz');
    if (s.flatTravel > T.flat) {
      const both = s.flatTravelOthersMax != null && s.flatTravelOthersMax > T.flat;
      add((s.flatTravel - T.flat) / (both ? 15 : 40), `sweep ${pid}`, both ? 'dead travel' : 'dead travel at defaults', both ? `${s.flatTravel}% at defaults, ${s.flatTravelOthersMax}% with the others at max` : `${s.flatTravel}% of the knob (${s.flatTravelOthersMax}% with the others at max)`,
        both ? 'stretch of the knob that changes neither level nor brightness of a fresh note' : 'does nothing until another control is up: the screen/header should say so');
    }
    if (s.step != null && s.step > T.click) add((s.step - T.click) / 4, `switch ${pid}`, 'click on switch', `${s.step} dB re RMS`, 'enum change clicks');
  }
  const lv = Object.entries(S).filter(([n]) => n !== 'max').map(([n, r]) => [n, R.kind === 'fx' ? r.level?.gain : r.level?.momentary]).filter(([, v]) => v != null && Number.isFinite(v));
  if (lv.length > 1) {
    const vs = lv.map(([, v]) => v), spread = Math.max(...vs) - Math.min(...vs);
    if (spread > T.spread) add((spread - T.spread) / 2, 'presets', 'preset loudness spread', `${D.r1(spread)} LU`, `loudest ${lv.find(([, v]) => v === Math.max(...vs))[0]}, quietest ${lv.find(([, v]) => v === Math.min(...vs))[0]}`);
    if (core?.lufs != null) { const med = median(vs), gap = med - core.lufs; if (Math.abs(gap) > T.coreGap) add((Math.abs(gap) - T.coreGap) / 2, 'presets', 'level vs core', `${gap > 0 ? '+' : ''}${D.r1(gap)} LU`, 'median preset loudness (loudest 400 ms) vs the core synths\' median'); }
  }
  return f.map((x) => ({ ...x, sev: +x.sev.toFixed(2) }));
}
const median = (v) => { const s = v.slice().sort((a, b) => a - b); return s.length % 2 ? s[s.length >> 1] : (s[s.length / 2 - 1] + s[s.length / 2]) / 2; };
const NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const noteName = (n) => `${NAMES[n % 12]}${Math.floor(n / 12) - 1}`;

// ---- run ----
const results = {};
const t00 = Date.now();
for (const id of ids) {
  const t0 = Date.now();
  const m = machineInfo(dirOf(id));
  const rig = new Rig(m);
  const R = m.kind === 'fx' ? auditFx(m, rig, (s) => console.error(s)) : auditVoice(m, rig, (s) => console.error(s));
  R.kind = m.kind; R.core = COREIDS.includes(id); R.prepared = rig.prep ?? null; R.source = rig.source ?? null;
  console.error(`${id}: ${((Date.now() - t0) / 1000).toFixed(1)} s`);
  results[id] = R;
  fs.writeFileSync(path.join(outDir, `${id}.json`), JSON.stringify(R, null, 1) + '\n');
}
// Core reference: median preset loudness of the core synths (from this run, else a prior run's files).
const coreLevels = [], coreSums = [];
for (const id of COREIDS) {
  let R = results[id]; const p = path.join(outDir, `${id}.json`);
  if (!R && fs.existsSync(p)) R = JSON.parse(fs.readFileSync(p, 'utf8'));
  if (R && R.kind === 'synth') for (const [n, r] of Object.entries(R.settings)) {
    if (n !== 'max' && Number.isFinite(r.level?.momentary)) coreLevels.push(r.level.momentary);
    if (Number.isFinite(r.poly?.sumPeak)) coreSums.push(r.poly.sumPeak);
  }
}
// A run without the core machines (--machine) takes the reference from the committed baseline.
const baseSummary = fs.existsSync(path.join(BASELINE, 'summary.json')) ? JSON.parse(fs.readFileSync(path.join(BASELINE, 'summary.json'), 'utf8')) : null;
const coreRef = coreLevels.length ? { lufs: D.r1(median(coreLevels)), sumPeak: Math.max(...coreSums) } : baseSummary?.coreReference ?? null;
const all = [];
for (const [id, R] of Object.entries(results)) { R.findings = findings(id, R, R.kind === 'synth' && !R.core ? coreRef : null); all.push(...R.findings.map((f) => ({ ...f, core: R.core }))); fs.writeFileSync(path.join(outDir, `${id}.json`), JSON.stringify(R, null, 1) + '\n'); }
all.sort((a, b) => b.sev - a.sev || a.machine.localeCompare(b.machine) || a.setting.localeCompare(b.setting));
const summary = { coreReference: coreRef, thresholds: T, machines: Object.fromEntries(Object.entries(results).map(([id, R]) => [id, digest(id, R)])), findings: all };
fs.writeFileSync(path.join(outDir, 'summary.json'), JSON.stringify(summary, null, 1) + '\n');
fs.writeFileSync(path.join(outDir, 'summary.md'), markdown(summary));
if (update) {
  fs.mkdirSync(BASELINE, { recursive: true });
  for (const [id, R] of Object.entries(results)) fs.writeFileSync(path.join(BASELINE, `${id}.json`), JSON.stringify(R, null, 1) + '\n');
  // Merge into the committed summary so a --machine update keeps the other machines.
  const merged = baseSummary && ids.length < OURS.length + COREIDS.length ? { ...baseSummary, machines: { ...baseSummary.machines, ...summary.machines },
    findings: baseSummary.findings.filter((f) => !results[f.machine]).concat(all).sort((a, b) => b.sev - a.sev || a.machine.localeCompare(b.machine) || a.setting.localeCompare(b.setting)) } : summary;
  fs.writeFileSync(path.join(BASELINE, 'summary.json'), JSON.stringify(merged, null, 1) + '\n');
  fs.writeFileSync(path.join(ROOT, 'docs/finish/sound/audit.md'), markdown(merged));
  console.error(`sound-audit: baseline updated (${path.relative(ROOT, BASELINE)}, docs/finish/sound/audit.md)`);
}
if (compare) console.log(comparison(summary, baseSummary)); else console.log(markdown(summary));
console.error(`sound-audit: ${ids.length} machine(s) in ${((Date.now() - t00) / 1000).toFixed(0)} s -> ${outDir}`);

function digest(id, R) {
  const S = R.settings, lv = Object.entries(S).filter(([n]) => n !== 'max').map(([, r]) => r.level?.lufs).filter(Number.isFinite);
  const d = S.defaults;
  if (R.kind === 'fx') return { kind: 'fx', core: R.core, inputLufs: R.input.lufs, defaultsGain: d.level.gain, peak: Math.max(...Object.values(S).map((r) => r.level.peak)),
    tail: d.tail.kind, toQuiet: d.tail.toQuiet, alias: worstOf(S, (r) => Object.values(r.range).map((e) => e.alias)), zipper: worstOf({ x: R.sweeps }, (s) => Object.values(s).map((z) => z.zipper ?? z.step)), findings: R.findings.length };
  const rangeL = d.range ? Object.values(d.range).map((e) => e.lufs) : [];
  const mv = Object.entries(S).filter(([n]) => n !== 'max').map(([, r]) => r.level?.momentary).filter(Number.isFinite);
  return { kind: R.kind, core: R.core, defaultsLufs: d.level.lufs, defaultsMomentary: d.level.momentary, presetMomentaryMin: D.r1(Math.min(...mv)), presetMomentaryMax: D.r1(Math.max(...mv)), presetMin: D.r1(Math.min(...lv)), presetMax: D.r1(Math.max(...lv)), spread: D.r1(Math.max(...lv) - Math.min(...lv)),
    peak: D.r1(Math.max(...Object.values(S).map((r) => r.level.peak), ...Object.values(R.edges).map((e) => e.peak))), crest: d.level.crest, dc: worstOf(S, (r) => [r.dc]),
    clickOn: worstOf(S, (r) => [r.clicks.on]), clickRetrig: worstOf(S, (r) => [r.clicks.retrigger]), clickSteal: worstOf(S, (r) => [r.clicks.steal]), clickOff: worstOf(S, (r) => [r.clicks.off]),
    zipper: worstOf({ x: R.sweeps }, (s) => Object.values(s).map((z) => z.zipper)), alias: worstOf(S, (r) => [r.range[84]?.alias, r.range[96]?.alias]),
    lowToC3: D.r1(rangeL[1] - rangeL[3]), tail: d.tail.kind, sumPeak: worstOf(S, (r) => [r.poly.sumPeak]), voiceJump: worstOf(S, (r) => [Math.abs(r.poly.voiceJump)]), findings: R.findings.length };
}
function worstOf(S, f) { let w = null; for (const r of Object.values(S)) for (const v of f(r)) if (v != null && Number.isFinite(v) && (w == null || v > w)) w = v; return w; }

function markdown(s) {
  const f = (v) => (v == null ? '—' : String(v));
  const L = [];
  L.push(`# bin/sound-audit summary`, '', `Core synth reference: median preset loudness ${f(s.coreReference?.lufs)} LUFS (loudest 400 ms, one voice at C3); hottest 8-voice raw sum ${f(s.coreReference?.sumPeak)} dBFS`, '');
  L.push('## Voices (one voice at C3 unless noted; LUFS-style, dB, dBFS)', '');
  L.push('| machine | defaults LUFS (loudest 400 ms) | presets loudest-400ms min..max | worst peak | crest | worst DC | click on / retrig / steal / off | zipper | aliasing C6/C7 | C1 vs C3 | tail | 8v sum peak | poly jump | findings |');
  L.push('| --- | ---: | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: |');
  for (const [id, x] of Object.entries(s.machines)) if (x.kind !== 'fx')
    L.push(`| ${id}${x.core ? ' (core)' : ''} | ${f(x.defaultsLufs)} (${f(x.defaultsMomentary)}) | ${f(x.presetMomentaryMin)}..${f(x.presetMomentaryMax)} | ${f(x.peak)} | ${f(x.crest)} | ${f(x.dc)} | ${f(x.clickOn)} / ${f(x.clickRetrig)} / ${f(x.clickSteal)} / ${f(x.clickOff)} | ${f(x.zipper)} | ${f(x.alias)} | ${f(x.lowToC3)} | ${x.tail} | ${f(x.sumPeak)} | ${f(x.voiceJump)} | ${x.findings} |`);
  L.push('', '## Effects (program input; gain = output LUFS - input LUFS)', '');
  L.push('| machine | input LUFS | defaults gain | worst peak | tail (defaults) | to -90 dBFS | aliasing | zipper/step | findings |', '| --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |');
  for (const [id, x] of Object.entries(s.machines)) if (x.kind === 'fx')
    L.push(`| ${id}${x.core ? ' (core)' : ''} | ${f(x.inputLufs)} | ${f(x.defaultsGain)} | ${f(x.peak)} | ${x.tail} | ${f(x.toQuiet)} s | ${f(x.alias)} | ${f(x.zipper)} | ${x.findings} |`);
  L.push('', `## Findings, worst first (${s.findings.length})`, '', '| # | machine | setting | metric | value | why |', '| ---: | --- | --- | --- | --- | --- |');
  s.findings.forEach((x, i) => L.push(`| ${i + 1} | ${x.machine}${x.core ? ' (core)' : ''} | ${x.setting} | ${x.metric} | ${x.value} | ${x.why} |`));
  return L.join('\n') + '\n';
}

// --compare: this run against the committed baseline, per machine: every digest number that
// moved, and findings that went away or appeared (keyed by setting + metric).
function comparison(now, base) {
  if (!base) return 'no committed baseline (tools/finish/sound/baseline/summary.json)';
  const L = ['# bin/sound-audit --compare (now vs committed baseline)', ''];
  const key = (f) => `${f.setting} | ${f.metric}`;
  for (const [id, x] of Object.entries(now.machines)) {
    const b = base.machines[id];
    L.push(`## ${id}`, '');
    if (!b) { L.push('not in the baseline', ''); continue; }
    const moved = Object.keys(x).filter((k) => JSON.stringify(x[k]) !== JSON.stringify(b[k]));
    L.push(moved.length ? moved.map((k) => `- ${k}: ${b[k]} -> ${x[k]}`).join('\n') : '- digest unchanged');
    const bf = new Map(base.findings.filter((f) => f.machine === id).map((f) => [key(f), f])), nf = new Map(now.findings.filter((f) => f.machine === id).map((f) => [key(f), f]));
    const gone = [...bf.keys()].filter((k) => !nf.has(k)), added = [...nf.keys()].filter((k) => !bf.has(k)), changed = [...nf.keys()].filter((k) => bf.has(k) && bf.get(k).value !== nf.get(k).value);
    for (const k of gone) L.push(`- FIXED: ${k} (was ${bf.get(k).value})`);
    for (const k of added) L.push(`- NEW: ${k} = ${nf.get(k).value}`);
    for (const k of changed) L.push(`- moved: ${k}: ${bf.get(k).value} -> ${nf.get(k).value}`);
    L.push('');
  }
  return L.join('\n');
}
