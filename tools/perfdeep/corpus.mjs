// The worst-case corpus: deterministic (seeded per machine) cases per machine kind. Every case is
// pure data plus closures over block index, so the runner can replay it identically.
// Changing a case changes its fingerprint: regenerate the baseline (bin/perf-deep --update) only
// in a commit that says why.

export const Q31 = 2147483647;
export const word = (v) => Math.max(-2147483648, Math.min(Q31, Math.round(v * Q31)));
// Same increment formula as bin/cycles (65.406 Hz = C2 = MIDI 36), so legacy cases reproduce.
export const BASE_HZ = 65.406;
export const increment = (hz) => Math.floor(hz / 44100 * 4294967296) >>> 0;
export const noteHz = (note) => BASE_HZ * 2 ** ((note - 36) / 12);

export function rng(seedText) {
  let s = 0x811c9dc5;
  for (const ch of seedText) s = Math.imul(s ^ ch.charCodeAt(0), 0x01000193) >>> 0;
  return () => { s = (s + 0x6d2b79f5) >>> 0; let t = s; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}

const declared = (d) => d.parameters.length;
const defaults = (d) => d.parameters.map((p) => p.default);
const pad8 = (v) => [...v, ...Array(8).fill(0)].slice(0, 8);
const words8 = (v) => Int32Array.from(pad8(v).map(word));
const isEnum = (p) => p.mapping?.kind === 'enum';
// Every position a control can take that matters at its edges: enum options, else 0 and 1.
export const positions = (p) => isEnum(p) ? p.mapping.labels.map((_, k) => (k + 0.5) / p.mapping.labels.length) : [0, 1];
const presetValues = (d, preset) => d.parameters.map((p) => preset[p.id] ?? p.default);
const chord = (base, n, step = 1) => Array.from({ length: n }, (_, i) => base + i * step);

// Known heavy settings from #2682 (docs/review-2682.md): carried as named cases so their numbers
// stay comparable. Voices ascend by semitone from the base frequency, as bin/cycles plays them.
const HEAVY = {
  hoover: { 'heavy-stack': null },
  reese: { 'heavy-stack': null },
  wavestack: {
    'heavy-unison': null,
    'heavy-sub': [0.09375, 0.35, 0.25, 1, 0.1667, 1, 1, 0],
    'heavy-sub2': [0.09375, 0.35, 0.25, 1, 0.2778, 1, 1, 0],
    'heavy-lfo': [0.09375, 0.35, 0.25, 1, 0.5, 1, 1, 0],
  },
};

// ---- synths (and the voice side of routers) ----
export function synthCases(m) {
  const d = m.definition, n = declared(d), D = defaults(d), poly = Math.min(8, d.resources.voiceCapacity || 8);
  const r = rng(m.id + ':synth');
  const out = [];
  const fixed = (name, values, opts = {}) => {
    const w = words8(values);
    out.push({ name, voices: poly, blocks: opts.blocks ?? 64, notes: opts.notes ?? chord(36, poly), words: () => w, ...opts });
  };
  // The bin/cycles setting: 100 blocks, C2 base, voices ascending by semitone.
  fixed('legacy-default', D, { blocks: 100, tags: ['legacy'] });
  fixed('legacy-max', Array(n).fill(1), { blocks: 100, tags: ['legacy', 'heavy'] });
  fixed('zeros', Array(n).fill(0));
  for (const [name, preset] of Object.entries(d.presets || {})) fixed(`preset-${name}`, presetValues(d, preset));
  d.parameters.forEach((p, i) => positions(p).forEach((v) => {
    const values = D.slice(); values[i] = v;
    fixed(`extreme-${p.id}-${v.toFixed(3)}`, values, { blocks: 48 });
  }));
  // Heavy named cases.
  const heavy = HEAVY[m.id] || {};
  for (const [name, values] of Object.entries(heavy)) {
    let v = values;
    if (!v && name === 'heavy-stack') { v = D.slice(); v[1] = 1; }
    if (!v && name === 'heavy-unison') { v = D.slice(); v[3] = 1; }
    fixed(name, v, { blocks: 100, tags: ['legacy', 'heavy'] });
  }
  // Notes: lowest octave and the top up to G#7 (MIDI 104), at defaults and maximum.
  for (const [label, values] of [['default', D], ['max', Array(n).fill(1)]]) {
    fixed(`low-${label}`, values, { notes: chord(12, poly) });
    fixed(`high-${label}`, values, { notes: chord(104 - poly + 1, poly) });
    fixed(`wide-${label}`, values, { notes: Array.from({ length: poly }, (_, i) => 12 + Math.round(i * 92 / Math.max(1, poly - 1))) });
  }
  // Seeded sweep over all eight words (declared ones), random notes 12..104.
  for (let k = 0; k < 24; k++) {
    const values = d.parameters.map(() => r());
    fixed(`sweep-${String(k).padStart(2, '0')}`, values, { blocks: 40, notes: Array.from({ length: poly }, () => 12 + Math.floor(r() * 93)) });
  }
  for (let k = 0; k < 8; k++) fixed(`corner-${k}`, d.parameters.map(() => (r() < 0.5 ? 0 : 1)), { blocks: 40 });
  // LFO on every target: one control swept by a sine over its whole range (32-block period),
  // and a square LFO stepping it between 0 and 1 every 4 blocks (the parameter-change path).
  d.parameters.forEach((p, i) => {
    out.push({ name: `lfo-sine-${p.id}`, voices: poly, blocks: 96, notes: chord(36, poly), tags: ['lfo'],
      words: (b) => { const v = D.slice(); v[i] = 0.5 - 0.5 * Math.cos(2 * Math.PI * b / 32); return words8(v); } });
    out.push({ name: `lfo-square-${p.id}`, voices: poly, blocks: 64, notes: chord(36, poly), tags: ['lfo', 'step'],
      words: (b) => { const v = D.slice(); v[i] = (b >> 2) & 1; return words8(v); } });
  });
  const phases = d.parameters.map(() => r()), periods = d.parameters.map(() => 7 + Math.floor(r() * 40));
  out.push({ name: 'lfo-all', voices: poly, blocks: 128, notes: chord(36, poly), tags: ['lfo'],
    words: (b) => words8(d.parameters.map((_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * (b / periods[i] + phases[i])))) });
  out.push({ name: 'lfo-all-max-high', voices: poly, blocks: 128, notes: chord(104 - poly + 1, poly), tags: ['lfo'],
    words: (b) => words8(d.parameters.map((_, i) => b % 2 ? 1 : 0.5 + 0.5 * Math.sin(2 * Math.PI * (b / periods[i] + phases[i])))) });
  // Fast retriggers (start on a playing voice) and voice stealing (destroy, zero, initialize,
  // start), as the SDK voice adapter does for a ninth note.
  for (const [label, values] of [['default', D], ['max', Array(n).fill(1)]]) {
    fixed(`retrigger-${label}`, values, { tags: ['transient'], events: (b) => (b % 2 ? [] : Array.from({ length: poly }, (_, v) => ({ v, kind: 'retrigger' }))) });
    fixed(`steal-${label}`, values, { tags: ['transient'], events: (b) => [{ v: b % poly, kind: 'steal', note: 24 + ((b * 7) % 72) }] });
  }
  // A per-sample pitch glide across six octaves (pitch buffer changing inside the block).
  fixed('glide', D, { blocks: 64, glide: [24, 96] });
  fixed('glide-max', Array(n).fill(1), { blocks: 64, glide: [24, 104] });
  return out;
}

// ---- sample engines: test sources the device loader would hand over (16-bit PCM) ----
export function sampleSources(m) {
  const r = rng('samples');
  const tonal = (t, decay) => [1, 2.01, 2.73, 4.08, 5.41, 6.82, 9.3].reduce((a, ratio, k) =>
    a + 0.23 / (1 + 0.45 * k) * Math.sin(2 * Math.PI * 261.6255653 * ratio * t + 0.13 * k) * Math.exp(-t * (1 + 0.12 * k) / decay), 0);
  const make = (frames, rate, channels, f) => {
    const pcm = new Int16Array(frames * channels);
    for (let i = 0; i < frames; i++) for (let c = 0; c < channels; c++) pcm[i * channels + c] = Math.max(-32767, Math.min(32767, Math.round(f(i / rate, c, i) * 32767)));
    return { frames, rate, channels, pcm };
  };
  const out = {};
  if (m.id === 'wavefile') {
    // Wavetables: Serum 2048-sample frames (8, 64, 256 frames = the largest), WaveEdit 64 x 256,
    // 1024/512/128/4096-sample cycles, an odd length that is not a table, and silence.
    const table = (cycle, count) => make(cycle * count, 44100, 1, (_, __, i) => {
      const f = Math.floor(i / cycle), x = (i % cycle) / cycle, u = f / Math.max(1, count - 1);
      let y = 0; for (let h = 1; h <= 24; h++) y += Math.sin(2 * Math.PI * h * x + u * h) * (1 - u + u / h) / h ** (0.6 + 0.6 * u);
      return 0.45 * y;
    });
    out['serum-8'] = table(2048, 8);
    out['serum-64'] = table(2048, 64);
    out['serum-256'] = table(2048, 256);
    out['waveedit-64x256'] = table(256, 64);
    out['cycle-1024x32'] = table(1024, 32);
    out['cycle-4096x16'] = table(4096, 16);
    out['cycle-128x64'] = table(128, 64);
    out['not-a-table'] = make(5000, 44100, 1, (t) => Math.sin(2 * Math.PI * 440 * t) * 0.5);
    out['silence-2048x8'] = make(2048 * 8, 44100, 1, () => 0);
    return out;
  }
  out.hit = make(5292, 44100, 1, (t) => tonal(t, 0.025) + (r() * 0.3 - 0.15) * Math.exp(-t / 0.003));
  out.bell = make(52920, 44100, 1, (t) => tonal(t, 0.65) + (r() * 0.24 - 0.12) * Math.exp(-t / 0.006));
  out.stereo = make(52920, 44100, 2, (t, c) => c ? tonal(t, 0.5) * 0.8 + Math.sin(2 * Math.PI * 933 * t) * Math.exp(-t / 0.6) * 0.14 : tonal(t, 0.65));
  out.rate48k = make(57600, 48000, 1, (t) => tonal(t, 0.65));
  out['max20s'] = make(882000, 44100, 1, (t) => 0.4 * Math.sin(2 * Math.PI * (261.6255653 * t + 5 * t * t)) + 0.14 * Math.sin(2 * Math.PI * 1573 * t) * (0.5 + 0.5 * Math.cos(2 * Math.PI * t)));
  out['full-scale-noise'] = make(44100, 44100, 1, () => (r() < 0.5 ? -1 : 1));
  out.silence = make(22050, 44100, 1, () => 0);
  return out;
}

export function sampleCases(m, sources) {
  const d = m.definition, n = declared(d), D = defaults(d), poly = Math.min(8, d.resources.voiceCapacity || 8);
  const r = rng(m.id + ':sample');
  const names = Object.keys(sources);
  const main = m.id === 'wavefile' ? 'serum-256' : 'bell';
  const out = [];
  const fixed = (name, values, opts = {}) => {
    const w = words8(values);
    out.push({ name, voices: poly, blocks: opts.blocks ?? 64, notes: opts.notes ?? chord(36, poly), source: opts.source ?? main, words: () => w, ...opts });
  };
  fixed('legacy-default', D, { blocks: 100, tags: ['legacy'] });
  fixed('legacy-max', Array(n).fill(1), { blocks: 100, tags: ['legacy', 'heavy'] });
  fixed('zeros', Array(n).fill(0));
  if (m.id === 'spectral') {
    // #2682's variants (bin/cycles-sample, 4 voices, bell): attack is the 30,466 case.
    fixed('heavy-attack', [0, 1 / 3, 0, 0, 1, 1, 1, 0], { blocks: 100, baseHz: 261.6255653, tags: ['legacy', 'heavy'] });
    fixed('heavy-high', [0.1, 1, 0, 0, 0, 0, 0, 0], { blocks: 100, baseHz: 12000, tags: ['legacy'] });
  }
  for (const s of names) fixed(`source-${s}`, D, { source: s, blocks: 48 });
  for (const s of names) fixed(`source-${s}-max`, Array(n).fill(1), { source: s, blocks: 48 });
  for (const [name, preset] of Object.entries(d.presets || {})) fixed(`preset-${name}`, presetValues(d, preset));
  d.parameters.forEach((p, i) => positions(p).forEach((v) => {
    const values = D.slice(); values[i] = v;
    fixed(`extreme-${p.id}-${v.toFixed(3)}`, values, { blocks: 48 });
  }));
  for (const [label, values] of [['default', D], ['max', Array(n).fill(1)]]) {
    fixed(`low-${label}`, values, { notes: chord(12, poly) });
    fixed(`high-${label}`, values, { notes: chord(104 - poly + 1, poly) });
  }
  for (let k = 0; k < 24; k++) {
    fixed(`sweep-${String(k).padStart(2, '0')}`, d.parameters.map(() => r()), { blocks: 40,
      notes: Array.from({ length: poly }, () => 12 + Math.floor(r() * 93)), source: names[Math.floor(r() * names.length)] });
  }
  d.parameters.forEach((p, i) => {
    out.push({ name: `lfo-sine-${p.id}`, voices: poly, blocks: 96, notes: chord(36, poly), source: main, tags: ['lfo'],
      words: (b) => { const v = D.slice(); v[i] = 0.5 - 0.5 * Math.cos(2 * Math.PI * b / 32); return words8(v); } });
    out.push({ name: `lfo-square-${p.id}`, voices: poly, blocks: 64, notes: chord(36, poly), source: main, tags: ['lfo', 'step'],
      words: (b) => { const v = D.slice(); v[i] = (b >> 2) & 1; return words8(v); } });
  });
  const phases = d.parameters.map(() => r()), periods = d.parameters.map(() => 7 + Math.floor(r() * 40));
  out.push({ name: 'lfo-all', voices: poly, blocks: 128, notes: chord(36, poly), source: main, tags: ['lfo'],
    words: (b) => words8(d.parameters.map((_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * (b / periods[i] + phases[i])))) });
  for (const [label, values] of [['default', D], ['max', Array(n).fill(1)]]) {
    fixed(`retrigger-${label}`, values, { tags: ['transient'], events: (b) => (b % 2 ? [] : Array.from({ length: poly }, (_, v) => ({ v, kind: 'retrigger' }))) });
    fixed(`steal-${label}`, values, { tags: ['transient'], events: (b) => [{ v: b % poly, kind: 'steal', note: 24 + ((b * 7) % 72) }] });
  }
  fixed('glide', D, { glide: [24, 104] });
  fixed('no-analysis', D, { source: main, noAnalysis: true });
  return out;
}

// ---- send effects ----
export function fxCases(m) {
  const d = m.definition, n = declared(d), D = defaults(d), res = d.resources || {};
  const r = rng(m.id + ':fx');
  const noise = rng(m.id + ':fx-audio');
  // Program material: bass + hats + kick per block; a separate kick for the sidechain key.
  const program = (b, i) => { const t = (b * 64 + i) / 44100, ph = t % 0.5;
    const bass = 0.25 * Math.sin(2 * Math.PI * (55 * t + 2 * Math.sin(2 * Math.PI * 2 * t))) + 0.06 * Math.sin(2 * Math.PI * 1760 * t);
    const kick = 0.55 * Math.sin(2 * Math.PI * (50 * ph + 3 * (1 - Math.exp(-ph * 30)))) * Math.exp(-ph * 25);
    return { bass, kick, t }; };
  const audio = {
    program: (b) => { const L = new Int32Array(64), R = new Int32Array(64);
      for (let i = 0; i < 64; i++) { const { bass, kick } = program(b, i), h = (noise() * 2 - 1) * 0.09; L[i] = word(bass + h + kick); R[i] = word(bass - 0.6 * h + kick); } return [L, R]; },
    silence: () => [new Int32Array(64), new Int32Array(64)],
    'full-scale': () => { const L = new Int32Array(64), R = new Int32Array(64); for (let i = 0; i < 64; i++) { L[i] = i % 2 ? -2147483648 : Q31; R[i] = -L[i] | 0; } return [L, R]; },
    'tone-quiet': (b) => { const L = new Int32Array(64); for (let i = 0; i < 64; i++) L[i] = word(0.001 * Math.sin(2 * Math.PI * 800 * (b * 64 + i) / 44100)); return [L, Int32Array.from(L)]; },
  };
  const key = (b) => { const L = new Int32Array(64); for (let i = 0; i < 64; i++) L[i] = word(program(b, i).kick * 1.2); return [L, Int32Array.from(L)]; };
  const out = [];
  const fixed = (name, values, opts = {}) => { const w = words8(values); out.push({ name, blocks: 64, input: 'program', key: res.sidechain ? 'kick' : null, words: () => w, ...opts }); };
  fixed('defaults', D);
  fixed('max', Array(n).fill(1), { tags: ['heavy'] });
  fixed('zeros', Array(n).fill(0));
  for (const [name, preset] of Object.entries(d.presets || {})) fixed(`preset-${name}`, presetValues(d, preset));
  d.parameters.forEach((p, i) => positions(p).concat([0.5]).forEach((v) => { const values = D.slice(); values[i] = v; fixed(`extreme-${p.id}-${v.toFixed(3)}`, values, { blocks: 32 }); }));
  for (const input of ['silence', 'full-scale', 'tone-quiet']) { fixed(`${input}-defaults`, D, { input, blocks: 32 }); fixed(`${input}-max`, Array(n).fill(1), { input, blocks: 32 }); }
  for (let k = 0; k < 16; k++) fixed(`sweep-${String(k).padStart(2, '0')}`, d.parameters.map(() => r()), { blocks: 32 });
  d.parameters.forEach((p, i) => out.push({ name: `lfo-square-${p.id}`, blocks: 64, input: 'program', key: res.sidechain ? 'kick' : null, tags: ['step'],
    words: (b) => { const v = D.slice(); v[i] = (b >> 2) & 1; return words8(v); } }));
  if (res.sidechain) {
    // Compactor's mode word (p[7] >> 29): 0 compress, 1 duck (sidechain), 2 mute, 3 bypass.
    for (let mode = 0; mode < 4; mode++) for (const k of ['kick', null]) {
      const v = Array(n).fill(1); v[7] = (mode + 0.5) / 4;
      fixed(`max-mode${mode}-sidechain-${k ? 'on' : 'off'}`, v, { key: k, tags: mode < 2 ? ['heavy'] : [] });
    }
  }
  return { cases: out, audio, key };
}

// ---- routers (Patchboy): every chord set x voicing at full load over all 128 keys ----
export function routerCases(m) {
  const d = m.definition, D = defaults(d);
  const out = [];
  const enumIdx = (id) => d.parameters.findIndex((p) => p.id === id);
  const chords = d.parameters[enumIdx('chords')], voicing = d.parameters[enumIdx('voicing')];
  for (const c of positions(chords)) for (const v of positions(voicing)) for (const lead of [0, 1]) {
    const values = D.slice(); values[enumIdx('chords')] = c; values[enumIdx('voicing')] = v; values[enumIdx('lead')] = lead;
    if (enumIdx('strum') >= 0) values[enumIdx('strum')] = 1;
    out.push({ name: `press-${chords.mapping.labels[Math.floor(c * chords.mapping.labels.length)]}-${voicing.mapping.labels[Math.floor(v * voicing.mapping.labels.length)]}-lead${lead}`, words: words8(values), keys: Array.from({ length: 128 }, (_, k) => k) });
  }
  // Shift + key captures an eight-note chord, then the key plays it across the keyboard.
  out.push({ name: 'capture-then-play', words: words8(D), capture: true, keys: Array.from({ length: 128 }, (_, k) => k) });
  return out;
}
