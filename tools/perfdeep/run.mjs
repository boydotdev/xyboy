// Runs one machine's corpus on the ISS: per-path cycle statistics, a sha256 fingerprint per case
// (every voice's audio, every display frame, analysis words, effect output, routed chords) and,
// for the worst case of each path, a profile attributed to functions, hardware loops and
// instruction classes.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { build, disassembly, SUPPORT, WORK } from './build.mjs';
import { Session } from './iss.mjs';
import { synthCases, sampleCases, sampleSources, fxCases, routerCases, increment, noteHz, word } from './corpus.mjs';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const PY = path.join(SUPPORT, 'venv/bin/python3');

class Stat {
  constructor() { this.n = 0; this.sum = 0; this.peak = 0; this.min = Infinity; }
  add(c) { this.n++; this.sum += c; if (c > this.peak) this.peak = c; if (c < this.min) this.min = c; }
  merge(o) { this.n += o.n; this.sum += o.sum; this.peak = Math.max(this.peak, o.peak); this.min = Math.min(this.min, o.min); }
  get mean() { return this.n ? this.sum / this.n : 0; }
  json() { return this.n ? { peak: this.peak, mean: Math.round(this.mean), min: this.min, n: this.n } : null; }
}
const hasher = () => crypto.createHash('sha256');
const short = (h) => h.digest('hex').slice(0, 24);

// ---------------- synths ----------------
function runSynthCase(S, c) {
  S.reset();
  const vb = S.u32('pd_voice_bytes'), sb = Math.max(4, S.u32('pd_shared_bytes'));
  // A stereo synth (#2757) writes 128 words; a mono one's fingerprint is unchanged.
  const outch = S.u32('pd_stereo') ? 2 : 1;
  const shared = S.alloc(sb), out = S.alloc(256 * outch), par = S.alloc(32), pitch = S.alloc(256);
  const voices = Array.from({ length: c.voices }, () => S.alloc(vb));
  const owner = voices.map((_, i) => i + 1); let nextOwner = c.voices + 1;
  const notes = c.notes.slice();
  const st = { render: new Stat(), block: new Stat(), start: new Stat(), retrigger: new Stat(), steal: new Stat(), first: new Stat(), param: new Stat() };
  const h = hasher();
  voices.forEach((v, i) => st.start.add(S.call('pd_initialize', [v, shared, owner[i]], 'start') + S.call('pd_start', [v, shared, owner[i]], 'start')));
  const fresh = new Set(voices.map((_, i) => i));
  let prev = null;
  for (let b = 0; b < c.blocks; b++) {
    const w = c.words(b);
    for (let i = 0; i < 8; i++) S.mem.write32(par + 4 * i, w[i]);
    const changed = prev && w.some((x, i) => x !== prev[i]); prev = w;
    for (const ev of c.events?.(b) || []) {
      const v = voices[ev.v];
      if (ev.kind === 'retrigger') st.retrigger.add(S.call('pd_start', [v, shared, owner[ev.v]], 'start'));
      else {
        let cyc = S.call('pd_destroy', [v, shared, owner[ev.v]], 'start');
        S.mem.bytes(v, vb).fill(0);
        owner[ev.v] = nextOwner++; notes[ev.v] = ev.note;
        cyc += S.call('pd_initialize', [v, shared, owner[ev.v]], 'start') + S.call('pd_start', [v, shared, owner[ev.v]], 'start');
        st.steal.add(cyc);
      }
      fresh.add(ev.v);
    }
    let sum = 0;
    voices.forEach((v, i) => {
      if (c.glide) {
        for (let k = 0; k < 64; k++) { const u = (b * 64 + k) / (c.blocks * 64); S.mem.write32(pitch + 4 * k, increment(noteHz(c.glide[0] + (c.glide[1] - c.glide[0]) * u - i))); }
      } else {
        const inc = c.baseHz ? increment(c.baseHz * 2 ** (i / 12)) : increment(noteHz(notes[i]));
        for (let k = 0; k < 64; k++) S.mem.write32(pitch + 4 * k, inc);
      }
      const cyc = S.call('pd_render', [v, shared, owner[i], out, par, pitch], 'render');
      h.update(S.mem.bytes(out, 256 * outch));
      st.render.add(cyc); sum += cyc;
      if (fresh.has(i)) st.first.add(cyc);
      if (changed) st.param.add(cyc);
    });
    fresh.clear();
    st.block.add(sum);
  }
  return { hash: short(h), st };
}

// ---------------- displays ----------------
function displayStreams(m) {
  const dir = path.join(WORK, 'streams', m.id);
  fs.rmSync(dir, { recursive: true, force: true });
  execFileSync(PY, [path.join(HERE, 'display_cases.py'), m.dir, dir], { stdio: ['ignore', 'ignore', 'inherit'] });
  const index = JSON.parse(fs.readFileSync(path.join(dir, 'index.json'), 'utf8'));
  return Object.keys(index).map((name) => ({ name, stream: fs.readFileSync(path.join(dir, `${name}.stream`)) }));
}

// sample: null for a synth, else { status, analysis (28 bytes from the prepared snapshot) | null, name }.
function runDisplayCase(S, stream, sample) {
  const stateBytes = S.u32('pd_display_state_bytes'), frameBytes = S.u32('pd_frame_bytes');
  const state = S.alloc(Math.max(4, stateBytes)), input = S.alloc(80), frame = S.alloc(frameBytes);
  let sin = 0;
  if (sample) {
    sin = S.alloc(68);
    S.mem.write32(sin, sample.status); S.mem.write32(sin + 4, 1);
    if (sample.analysis) { S.mem.setBytes(sin + 8, sample.analysis); S.mem.write32(sin + 8, 0); }  // the GUI has no PCM pointer
    S.mem.setBytes(sin + 36, Buffer.from(sample.name.slice(0, 31) + '\0'));
  }
  const st = new Stat(), h = hasher();
  let invalid = 0;
  for (let at = 0; at + 84 <= stream.length; at += 84) {
    const op = stream.readUInt32LE(at);
    S.mem.setBytes(input, stream.subarray(at + 4, at + 84));
    if (op === 0) { S.call('pd_display_reset', [state, frame], 'display'); continue; }
    st.add(S.call('pd_display', sample ? [state, input, sin, frame] : [state, input, frame], 'display'));
    h.update(S.mem.bytes(frame, frameBytes));
    S.call('pd_display_valid', [frame]); if (!S.r0) invalid++;
  }
  return { hash: short(h), st, invalid };
}

// ---------------- sample engines ----------------
export function prepareSource(S, name, src, step = 4096) {
  S.reset();
  const pcmAt = S.dalloc(src.pcm.byteLength);
  S.mem.setBytes(pcmAt, new Uint8Array(src.pcm.buffer, src.pcm.byteOffset, src.pcm.byteLength));
  const view = S.alloc(16);
  [pcmAt, src.frames, src.rate, src.channels].forEach((v, i) => S.mem.write32(view + 4 * i, v));
  S.call('pd_words', [view]);
  const words = S.r0;
  const prep = { total: 0, steps: new Stat(), status: 'declined', words };
  let analysis = 0, h = hasher();
  if (words) {
    const storage = S.dalloc(4 * words), cursor = S.alloc(4);
    prep.total += S.call('pd_begin', [view, storage, words], 'prepare');
    if (S.r0 & 0xff) {
      let status;
      do { const c = S.call('pd_step', [step, cursor], 'prepare'); status = S.r0; prep.steps.add(c); prep.total += c; if (process.env.PD_STEPS) (prep.list ??= []).push(c); } while (status === 2); if (process.env.PD_STEPS) console.error('STEPS', name, JSON.stringify(prep.list));
      const a = S.alloc(28);
      prep.total += S.call('pd_prepared', [a], 'prepare');
      if (status === 1 && (S.r0 & 0xff)) {
        analysis = a; prep.status = 'ready';
        h.update(S.mem.bytes(S.mem.read32(a + 16), 4 * S.mem.read32(a + 20)));
        h.update(S.mem.bytes(a + 20, 8));
      } else prep.status = 'failed';
    } else prep.status = 'refused';
  }
  prep.hash = short(h);
  const snap = { module: Uint8Array.from(S.module.u8), harness: Uint8Array.from(S.harness.u8), data: Uint8Array.from(S.data.u8.subarray(0, S.dataTop - 0x88000000)),
    heap: S.heap, dataTop: S.dataTop, view, analysis, frames: src.frames, channels: src.channels, name };
  return { prep, snap };
}
export function restore(S, snap) {
  S.reset();
  S.module.u8.set(snap.module); S.harness.u8.set(snap.harness); S.data.u8.set(snap.data);
  S.heap = snap.heap; S.dataTop = snap.dataTop;
}

function runSampleCase(S, c, snaps) {
  const snap = snaps[c.source];
  restore(S, snap);
  const vb = S.u32('pd_voice_bytes'), stereo = S.u32('pd_stereo'), outch = stereo ? 2 : 1;
  const out = S.alloc(512), par = S.alloc(32), pitch = S.alloc(256);
  const analysis = c.noAnalysis ? 0 : snap.analysis;
  const voices = Array.from({ length: c.voices }, () => S.alloc(vb));
  const notes = c.notes.slice();
  const st = { render: new Stat(), block: new Stat(), start: new Stat(), retrigger: new Stat(), steal: new Stat(), first: new Stat(), param: new Stat() };
  const h = hasher();
  voices.forEach((v) => st.start.add(S.call('pd_sinitialize', [v, snap.view], 'start') + S.call('pd_sstart', [v], 'start')));
  const fresh = new Set(voices.map((_, i) => i));
  let prev = null;
  for (let b = 0; b < c.blocks; b++) {
    const w = c.words(b);
    for (let i = 0; i < 8; i++) S.mem.write32(par + 4 * i, w[i]);
    const changed = prev && w.some((x, i) => x !== prev[i]); prev = w;
    for (const ev of c.events?.(b) || []) {
      const v = voices[ev.v];
      if (ev.kind === 'retrigger') st.retrigger.add(S.call('pd_sstart', [v], 'start'));
      else {
        S.mem.bytes(v, vb).fill(0); notes[ev.v] = ev.note;
        st.steal.add(S.call('pd_sinitialize', [v, snap.view], 'start') + S.call('pd_sstart', [v], 'start'));
      }
      fresh.add(ev.v);
    }
    let sum = 0;
    voices.forEach((v, i) => {
      if (c.glide) {
        for (let k = 0; k < 64; k++) { const u = (b * 64 + k) / (c.blocks * 64); S.mem.write32(pitch + 4 * k, increment(noteHz(c.glide[0] + (c.glide[1] - c.glide[0]) * u - i))); }
      } else {
        const inc = c.baseHz ? increment(c.baseHz * 2 ** (i / 12)) : increment(noteHz(notes[i]));
        for (let k = 0; k < 64; k++) S.mem.write32(pitch + 4 * k, inc);
      }
      const cyc = S.call('pd_srender', [v, out, par, pitch, analysis, snap.frames, outch], 'render');
      h.update(S.mem.bytes(out, 256 * outch));
      st.render.add(cyc); sum += cyc;
      if (fresh.has(i)) st.first.add(cyc);
      if (changed) st.param.add(cyc);
    });
    fresh.clear();
    st.block.add(sum);
  }
  return { hash: short(h), st };
}

// ---------------- effects ----------------
function runFxCase(S, m, c, fx) {
  S.reset();
  const res = m.definition.resources || {};
  const state = S.alloc(S.u32('pd_state_bytes'));
  const L = S.alloc(256), R = S.alloc(256), par = S.alloc(32), kl = S.alloc(256), kr = S.alloc(256);
  if (res.bufferBytes) { S.mem.write32(S.sym('pd_buffer_words'), S.dalloc(res.bufferBytes)); S.mem.write32(S.sym('pd_buffer_count'), res.bufferBytes / 4); }
  if (res.sidechain) { S.mem.write32(S.sym('pd_key_left'), c.key ? kl : 0); S.mem.write32(S.sym('pd_key_right'), c.key ? kr : 0); }
  S.call('pd_fx_initialize', [state]);
  const st = { process: new Stat(), param: new Stat() }, h = hasher();
  let prev = null;
  for (let b = 0; b < c.blocks; b++) {
    const w = c.words(b);
    for (let i = 0; i < 8; i++) S.mem.write32(par + 4 * i, w[i]);
    const changed = prev && w.some((x, i) => x !== prev[i]); prev = w;
    const [l, r] = fx.audio[c.input](b);
    S.mem.setBytes(L, new Uint8Array(l.buffer)); S.mem.setBytes(R, new Uint8Array(r.buffer));
    if (c.key) { const [a, z] = fx.key(b); S.mem.setBytes(kl, new Uint8Array(a.buffer)); S.mem.setBytes(kr, new Uint8Array(z.buffer)); }
    const cyc = S.call('pd_fx_process', [state, L, R, par], 'process');
    st.process.add(cyc); if (changed) st.param.add(cyc);
    h.update(S.mem.bytes(L, 256)); h.update(S.mem.bytes(R, 256));
  }
  return { hash: short(h), st };
}

// ---------------- routers ----------------
function runRouterCase(S, c) {
  S.reset();
  const par = S.alloc(32), key = S.alloc(20), chord = S.alloc(68);
  for (let i = 0; i < 8; i++) S.mem.write32(par + 4 * i, c.words[i]);
  const st = { press: new Stat(), release: new Stat() }, h = hasher();
  const send = (k, velocity, live, shift) => {
    S.mem.write32(key, 0); S.mem.write32(key + 4, k); S.mem.write32(key + 8, velocity);
    S.mem.write8(key + 12, live); S.mem.write8(key + 13, shift); S.mem.write32(key + 16, par);
    if (velocity) {
      S.mem.bytes(chord, 68).fill(0);
      st.press.add(S.call('pd_route_press', [key, chord], 'press'));
      h.update(S.mem.bytes(chord, 68));
    } else st.release.add(S.call('pd_route_release', [key], 'release'));
  };
  if (c.capture) {
    send(60, 100, 1, 1);
    for (const off of [-24, -12, 0, 4, 7, 11, 14, 21, 26]) { send(60 + off, 100, 1, 0); send(60 + off, 0, 1, 0); }
    send(60, 0, 1, 1);
  }
  for (const k of c.keys) { send(k, 100, 1, 0); send(k, 0, 1, 0); }
  return { hash: short(h), st };
}

// ---------------- hotspots ----------------
function stackSizes(b) {
  const sizes = new Map();
  for (const f of fs.readdirSync(b.out).filter((f) => f.endsWith('.su'))) for (const l of fs.readFileSync(path.join(b.out, f), 'utf8').split('\n')) {
    const t = l.split('\t'); if (t.length < 2) continue;
    const sig = t[0].replace(/^[^:]*:\d+:\d+:/, ''), name = sig.slice(0, sig.indexOf('(')).split(' ').pop();
    sizes.set(norm(name), Math.max(sizes.get(norm(name)) || 0, +t[1]));
  }
  return sizes;
}
const norm = (n) => n.replace(/\{anonymous\}|\(anonymous namespace\)/g, 'anon').replace(/\s+/g, '');

export function hotspots(b, prof, calls) {
  const { ins, loops } = disassembly(b);
  const fn = (pc) => { let lo = 0, hi = b.funcs.length - 1, at = null;
    while (lo <= hi) { const mid = (lo + hi) >> 1; if (b.funcs[mid].addr <= pc) { at = b.funcs[mid]; lo = mid + 1; } else hi = mid - 1; }
    return at && pc < at.addr + at.size ? at : null; };
  const sizes = stackSizes(b);
  const byFn = new Map();
  let total = 0;
  for (const [pc, cyc] of prof) {
    total += cyc;
    const f = fn(pc); const k = f ? f.pretty : '?';
    let e = byFn.get(k);
    if (!e) byFn.set(k, e = { f, cycles: 0, cls: {}, pcs: [] });
    e.cycles += cyc; e.pcs.push([pc, cyc]);
    for (const c of ins.get(pc)?.cls || []) e.cls[c] = (e.cls[c] || 0) + cyc;
  }
  if (process.env.PD_PCS) for (const [name, e] of byFn) if (/prepare_step/.test(name) && e.f) fs.writeFileSync(process.env.PD_PCS, JSON.stringify(e.pcs.map(([pc, c]) => [pc - e.f.addr, c / calls])));
  const rows = [...byFn.entries()].sort((a, b2) => b2[1].cycles - a[1].cycles).slice(0, 8).map(([name, e]) => {
    const per = (x) => Math.round(x / calls);
    // Innermost hardware loops of this function by cycles inside them.
    const ls = loops.filter((l) => e.f && l.start >= e.f.addr && l.end < e.f.addr + e.f.size).map((l) => {
      let cyc = 0; for (const [pc, c] of e.pcs) if (pc >= l.start && pc <= l.end) cyc += c;
      const body = [...ins.entries()].filter(([pc]) => pc >= l.start && pc <= l.end);
      const count = (cls) => body.filter(([, i]) => i.cls.includes(cls)).length;
      return { at: `+0x${(l.start - e.f.addr).toString(16)}..+0x${(l.end - e.f.addr).toString(16)}`, cycles: per(cyc), insns: body.length,
        stack: count('stack'), mul32: count('mul32'), divide: count('divide'), calls: body.filter(([, i]) => /\bCALL\b/.test(i.text)).length };
    }).filter((l) => l.cycles > 0).sort((a, b2) => b2.cycles - a.cycles).slice(0, process.env.PD_STEPS ? 30 : 3);
    const divCalls = e.f ? [...ins.entries()].filter(([pc, i]) => pc >= e.f.addr && pc < e.f.addr + e.f.size && /CALL.*__u?(div|mod)si3/.test(i.text)).length : 0;
    return { function: name, cycles: per(e.cycles), share: +(100 * e.cycles / total).toFixed(1),
      frame: e.f ? sizes.get(norm(name)) ?? null : null, bytes: e.f?.size ?? null,
      classes: Object.fromEntries(Object.entries(e.cls).map(([k, v]) => [k, per(v)])), divideCallSites: divCalls, loops: ls };
  });
  return { calls, cyclesPerCall: Math.round(total / calls), functions: rows };
}

// ---------------- one machine ----------------
export function runMachine(m, { profile = true, log = () => {} } = {}) {
  const b = build(m);
  const S = new Session(b);
  const result = { machine: m.id, kind: m.kind, router: m.router, display: m.display, textBytes: b.textBytes, paths: {}, cases: {}, hotspots: {} };
  const paths = new Map();
  const P = (name) => { let s = paths.get(name); if (!s) paths.set(name, s = { stat: new Stat(), peakCase: null }); return s; };
  const record = (name, stat, caseName) => { if (!stat || !stat.n) return; const p = P(name); if (stat.peak > p.stat.peak) p.peakCase = caseName; p.stat.merge(stat); };
  const worst = {};  // path -> {case, peak, rerun}
  const noteWorst = (kind, caseName, peak, rerun) => { if (!worst[kind] || peak > worst[kind].peak) worst[kind] = { case: caseName, peak, rerun }; };
  const voicePaths = (name, r, voices) => {
    record('voice.render', r.st.render, name); record('voice.block', r.st.block, name); record('voice.start', r.st.start, name);
    record('voice.retrigger', r.st.retrigger, name); record('voice.steal', r.st.steal, name);
    record('voice.first-block', r.st.first, name); record('voice.param-step', r.st.param, name);
    result.cases[name] = { hash: r.hash, peak: r.st.render.peak, mean: Math.round(r.st.render.mean), block: r.st.block.peak, voices };
  };
  let snaps = null;
  if (m.kind === 'synth') {
    for (const c of synthCases(m)) {
      const r = runSynthCase(S, c); voicePaths(c.name, r, c.voices);
      noteWorst('render', c.name, r.st.render.peak, () => runSynthCase(S, c));
      noteWorst('start', c.name, Math.max(r.st.start.peak, r.st.steal.peak), () => runSynthCase(S, c));
    }
    log(`${m.id}: voice corpus done`);
  } else if (m.kind === 'sample') {
    snaps = {};
    for (const [name, src] of Object.entries(sampleSources(m))) {
      const { prep, snap } = prepareSource(S, name, src);
      snaps[name] = snap;
      result.paths[`prepare.${name}`] = { total: prep.total, worstStep: prep.steps.peak, steps: prep.steps.n, status: prep.status, words: prep.words };
      result.cases[`prepare:${name}`] = { hash: prep.hash, total: prep.total, worstStep: prep.steps.peak, status: prep.status };
      noteWorst('prepare', `prepare:${name}`, prep.total, () => prepareSource(S, name, src));
    }
    log(`${m.id}: preparation done`);
    for (const c of sampleCases(m, snaps)) {
      const r = runSampleCase(S, c, snaps); voicePaths(c.name, r, c.voices);
      noteWorst('render', c.name, r.st.render.peak, () => runSampleCase(S, c, snaps));
    }
    log(`${m.id}: voice corpus done`);
  } else {
    const fx = fxCases(m);
    for (const c of fx.cases) {
      const r = runFxCase(S, m, c, fx);
      record('fx.process', r.st.process, c.name); record('fx.param-step', r.st.param, c.name);
      if (/sidechain-on/.test(c.name)) record('fx.sidechain-on', r.st.process, c.name);
      if (/sidechain-off/.test(c.name)) record('fx.sidechain-off', r.st.process, c.name);
      result.cases[c.name] = { hash: r.hash, peak: r.st.process.peak, mean: Math.round(r.st.process.mean) };
      noteWorst('process', c.name, r.st.process.peak, () => runFxCase(S, m, c, fx));
    }
    log(`${m.id}: effect corpus done`);
  }
  if (m.router) {
    for (const c of routerCases(m)) {
      const r = runRouterCase(S, c);
      record('router.press', r.st.press, c.name); record('router.release', r.st.release, c.name);
      result.cases[`router:${c.name}`] = { hash: r.hash, peak: r.st.press.peak, mean: Math.round(r.st.press.mean) };
      noteWorst('press', `router:${c.name}`, r.st.press.peak, () => runRouterCase(S, c));
    }
    log(`${m.id}: router corpus done`);
  }
  if (m.display) {
    const streams = displayStreams(m);
    const variants = [];
    if (m.kind === 'sample') {
      const main = m.id === 'wavefile' ? 'serum-256' : 'bell';
      const ready = (src) => ({ status: snaps[src].analysis ? 2 : 3, analysis: snaps[src].analysis ? Buffer.from(sliceAnalysis(snaps[src])) : null, name: src, src });
      for (const s of streams) variants.push({ name: s.name, stream: s.stream, sample: ready(main) });
      for (const src of Object.keys(snaps)) if (src !== main) variants.push({ name: `default-${src}`, stream: streams.find((s) => s.name === 'stress').stream, sample: ready(src) });
      for (const [status, label] of [[0, 'none'], [1, 'pending'], [3, 'failed']]) variants.push({ name: `stress-${label}`, stream: streams.find((s) => s.name === 'stress').stream, sample: { status, analysis: null, name: main, src: main } });
    } else for (const s of streams) variants.push({ ...s, sample: null });
    for (const v of variants) {
      const go = () => { if (v.sample) restore(S, snaps[v.sample.src]); else S.reset(); return runDisplayCase(S, v.stream, v.sample); };
      const r = go();
      result.paths[`display.${v.name}`] = { ...r.st.json(), invalid: r.invalid };
      record('display', r.st, v.name);
      result.cases[`display:${v.name}`] = { hash: r.hash, peak: r.st.peak, mean: Math.round(r.st.mean), frames: r.st.n, invalid: r.invalid };
      noteWorst('display', `display:${v.name}`, r.st.peak, go);
    }
    log(`${m.id}: display corpus done`);
  }
  for (const [name, p] of paths) result.paths[name] = { ...p.stat.json(), peakCase: p.peakCase };
  if (profile) {
    for (const [kind, w] of Object.entries(worst)) {
      S.profileKind = kind; S.profileMap = new Map(); S.profileCalls = 0;
      w.rerun();
      // Per call for voice/display/effect/router paths; preparation is reported per sample (total).
      const prof = S.profileMap, calls = kind === 'prepare' ? 1 : S.profileCalls;
      S.profileKind = null; S.profileMap = null;
      if (calls) result.hotspots[kind] = { case: w.case, ...hotspots(b, prof, calls) };
    }
    log(`${m.id}: profiles done`);
  }
  return result;
}

export function sliceAnalysis(snap) {
  // The 28-byte SampleAnalysis the preparation wrote, read from the snapshot's harness image.
  const off = snap.analysis - 0x11a00000;
  return snap.harness.subarray(off, off + 28);
}
