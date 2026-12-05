<script>
'use strict';
// ---------- Viper voice model (display side) ----------
// Mirrors xyboy machines/viper/engine.cpp + tables.h at task/2726 (c11ff30), with Filter's NEW meaning
// from task 2729: a key-tracked 24 dB/oct low-pass on the tonal path only (after Drive, before the mix),
// 0 = cutoff at the note's fundamental (tamed to a near-sine), 100 = out of circuit, default 100.
// The noise is never filtered, and its modulator reads the clean wave (before Drive and Filter).
const W = 480, H = 220, HEAD = 20, AX = 124, TAU = Math.PI * 2;
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
const lerp = (a, b, k) => a + (b - a) * k;
const fract = x => x - Math.floor(x);
function hash(n) { n = (n | 0) ^ 61 ^ ((n | 0) >>> 16); n = n + (n << 3); n ^= n >>> 4; n = Math.imul(n, 0x27d4eb2d); n ^= n >>> 15; return (n >>> 0) / 4294967296; }
// The palette: white on black, greys only where they earn it. No hue anywhere.
const C = {w: '#f4f4ef', g1: '#c2c2bd', g2: '#8c8c88', g3: '#5c5c59', g4: '#343432', k: '#000000'};
const GREYS = ['g4', 'g3', 'g2', 'g1', 'w'];
const grey = v => GREYS[Math.round(clamp(v) * 4)];

// The bass wave: phase in cycles, rising from 0 (engine: sine, triangle, saw falling at half a cycle, square high first half).
const wSine = p => Math.sin(TAU * p);
const wTri = p => { p = fract(p); return p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4; };
const wSaw = p => 2 * fract(p + 0.5) - 1;
const wSqr = p => fract(p) < 0.5 ? 1 : -1;
const SHAPES = [wSine, wTri, wSaw, wSqr];
function morph(p, s) { const at = s * 3, seg = Math.min(2, Math.floor(at)), b = at - seg; const a = SHAPES[seg](p); return a + (SHAPES[seg + 1](p) - a) * b; }
const waveName = s => ['sine', 'tri', 'saw', 'sqr'][Math.min(3, Math.round(s * 3))];

// Drive (engine.cpp render): push x2/3..x16 along the cube, offset up to 0.12, wet over the first fifth, trim to 0.7.
function driveOf(drive) { const d = drive; return {d, push: (171 + d * d * d * 3925) / 256, bias: d * 0.12, wet: Math.min(1, drive / 0.2), trim: 1 - 0.3 * d}; }
const soft = x => 1.5 * x - 0.5 * x * x * x;

// The tonal body over one cycle: wave -> Drive (DC-blocked) -> Filter (new), as a 256-step table.
const N = 256, NH = 64, bodyCache = new Map();
function bodyTable(shape, drive, filter) {
  const key = [shape, drive, filter].map(v => Math.round(v * 250)).join();
  let e = bodyCache.get(key); if (e) return e;
  const v = new Float32Array(N), dv = driveOf(drive);
  for (let i = 0; i < N; i++) v[i] = morph(i / N, shape);
  const clean = v.slice();
  if (drive > 0) {
    let mean = 0; const sh = new Float32Array(N);
    for (let i = 0; i < N; i++) { sh[i] = soft(clamp((v[i] + dv.bias) * dv.push, -1, 1)); mean += sh[i] / N; }
    for (let i = 0; i < N; i++) v[i] = v[i] + ((sh[i] - mean) * dv.trim - v[i]) * dv.wet;
  }
  // Harmonics of the driven wave (before Filter): how much of it is above the fundamental.
  const re = new Float32Array(NH + 1), im = new Float32Array(NH + 1);
  for (let n = 1; n <= NH; n++) { let a = 0, b = 0; for (let i = 0; i < N; i++) { const w = TAU * n * i / N; a += v[i] * Math.cos(w); b += v[i] * Math.sin(w); } re[n] = 2 * a / N; im[n] = 2 * b / N; }
  const amp = n => Math.hypot(re[n], im[n]);
  let hBefore = 0; for (let n = 2; n <= NH; n++) hBefore += amp(n) ** 2;
  let out = v, hAfter = hBefore;
  if (filter < 0.999) {
    // Four one-poles at a cutoff of 2^(10 x Filter) x the note's pitch; a fixed make-up holds the fundamental.
    const R = Math.pow(2, 10 * filter), Hm = n => 1 / (1 + (n / R) ** 2) ** 2, Hp = n => -4 * Math.atan(n / R);
    const m1 = 1 / Hm(1), p1 = Hp(1);
    out = new Float32Array(N); hAfter = 0;
    let dc = 0; for (let i = 0; i < N; i++) dc += v[i] / N;
    for (let n = 1; n <= NH; n++) {
      const g = Hm(n) * m1, sigma = n == 1 ? 1 : Math.sin(Math.PI * n / (NH + 1)) / (Math.PI * n / (NH + 1));
      const a = amp(n) * g * sigma, ph = Math.atan2(-im[n], re[n]) + Hp(n) - n * p1;
      if (n > 1) hAfter += (amp(n) * g) ** 2;
      for (let i = 0; i < N; i++) out[i] += a * Math.cos(TAU * n * i / N + ph);
    }
    for (let i = 0; i < N; i++) out[i] += dc * Hm(0.0001) ;
  }
  // tame: 0 = all of the wave's harmonics pass, 1 = only the fundamental is left.
  e = {t: out, clean, tame: hBefore > 1e-6 ? 1 - Math.sqrt(hAfter / hBefore) : 0, harm: Math.sqrt(hBefore)};
  if (bodyCache.size > 600) bodyCache.clear();
  bodyCache.set(key, e); return e;
}
const look = (t, p) => { const x = fract(p) * N, i = Math.floor(x), u = x - i; return t[i] + (t[(i + 1) % N] - t[i]) * u; };

// Tone (engine tables): LP 300 Hz..open below 50 %, white at 50 %, HP 40 Hz..3 kHz above.
function toneInfo(tone) {
  if (tone < 0.5) { const hz = 300 * Math.pow(22050 / 300, tone / 0.5); return {kind: tone > 0.49 ? 'white' : 'low', hz, signed: tone * 2 - 1}; }
  if (tone <= 0.505) return {kind: 'white', hz: 0, signed: 0};
  return {kind: 'high', hz: 40 * Math.pow(75, (tone - 0.5) / 0.5), signed: (tone - 0.5) * 2};
}
const rateHz = r => 0.25 * Math.pow(160, r);

// ---------- knobs ----------
const DEFAULTS = {wave: 0, buzz: 0.6, mod: 0, drive: 0.3, tone: 0.55, floor: 0, rate: 0.5, filter: 1};
// Presets as published in Build 8.4 (#2730: Filter 100 = open).
const PRESETS = {
  'Viper Sub': {...DEFAULTS},
  'Buzz Saw': {wave: 0.67, buzz: 0.8, mod: 0, drive: 0.4, tone: 0.62, floor: 0.08, rate: 0.5, filter: 0.5},
  'Square Fizz': {wave: 1, buzz: 0.7, mod: 0, drive: 0.2, tone: 0.72, floor: 0.04, rate: 0.5, filter: 0.3},
  'Chop LFO': {wave: 0.1, buzz: 1, mod: 1, drive: 0.4, tone: 0.55, floor: 0, rate: 0.62, filter: 1},
  'Dark Rumble': {wave: 0.33, buzz: 0.5, mod: 0.3, drive: 0.6, tone: 0.22, floor: 0.15, rate: 0.3, filter: 0.1},
  'Clean Sub': {wave: 0, buzz: 0, mod: 0, drive: 0.15, tone: 0.5, floor: 0, rate: 0.5, filter: 1},
  'Tamed Square': {wave: 1, buzz: 0.7, mod: 0, drive: 0.5, tone: 0.72, floor: 0.04, rate: 0.5, filter: 0.12},
};
const P = {...DEFAULTS};
const KEYS = ['wave', 'buzz', 'mod', 'drive', 'tone', 'floor', 'rate', 'filter'];
const LABEL = {wave: 'Wave', buzz: 'Buzz', mod: 'Mod', drive: 'Drive', tone: 'Tone', floor: 'Floor', rate: 'Rate', filter: 'Filter'};
const ALT = new Set(['tone', 'floor', 'rate', 'filter']);
const pct = v => (Math.round(v * 1000) / 10).toFixed(1);
const fmt = {
  wave: v => waveName(v), buzz: pct, mod: v => v < 0.01 ? 'wave' : v > 0.99 ? 'lfo' : pct(v), drive: pct,
  tone: pct, floor: pct, rate: v => { const hz = rateHz(v); return (hz < 9.95 ? hz.toFixed(1) : Math.round(hz)) + 'hz'; }, filter: pct,
};

// ---------- notes ----------
const SCRIPTS = {
  loop: {len: 9, ev: [[0, 0.9, 31], [1.0, 1.12, 31], [1.25, 1.37, 31], [1.5, 2.4, 34], [2.5, 2.62, 36], [2.75, 2.87, 36],
    [3.0, 4.4, 36], [3.0, 4.4, 43], [3.0, 4.4, 48],
    [4.6, 4.7, 36], [4.725, 4.825, 39], [4.85, 4.95, 43], [4.975, 5.075, 46], [5.1, 5.2, 48], [5.225, 5.325, 46],
    [5.6, 7.4, 29]]},
  single: {len: 2.2, ev: [[0, 1.3, 36]]},
  stabs: {len: 1.7143, ev: [0, 1, 2, 3, 4, 5, 6, 7].map(i => [i * 0.2143, i * 0.2143 + 0.11, [36, 36, 36, 36, 39, 39, 41, 43][i]])},
  chord: {len: 3, ev: [[0, 2.0, 36], [0, 2.0, 43], [0, 2.0, 48]]},
  hold: {len: 1e9, ev: [[0, 1e9, 36]]},
  idle: {len: 1e9, ev: []},
};
const noteName = n => ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'][n % 12] + (Math.floor(n / 12) - 1);
// A spring step response: lands in about two frames (60 rad/s, damping 0.55: one ~12 % overshoot, settled by ~0.12 s).
function land(a, w = 60, z = 0.55) { if (a <= 0) return 0; const wd = w * Math.sqrt(1 - z * z); return 1 - Math.exp(-z * w * a) * (Math.cos(wd * a) + z * w / wd * Math.sin(wd * a)); }

class Clock {
  constructor() { this.t = -0.02; this.prev = -0.03; this.manual = []; this.mode = 'loop'; this.sweep = ''; this.sweepT = 0; this.altUntil = -9;
    this.energy = 0; this.lastOn = -9; this.scroll = 0; this.lfo = 0.25; this.hi = 36; this.serial = 0; this.reduced = false; }
  events() {
    const sc = SCRIPTS[this.mode], out = [], cyc = Math.floor(this.t / sc.len);
    for (let c = Math.max(0, cyc - 1); c <= cyc; c++) for (const [on, off, n] of sc.ev) out.push({on: c * sc.len + on, off: c * sc.len + off, note: n});
    for (const m of this.manual) out.push(m);
    return out;
  }
  state(p) {
    const t = this.t, prev = this.prev, dt = Math.max(0, Math.min(0.2, t - prev)), red = this.reduced;
    const held = new Set(); let hit = [];
    for (const e of this.events()) {
      if (e.on > prev && e.on <= t) hit.push(e.note);
      if (t >= e.on && t < e.off) held.add(e.note);
    }
    if (hit.length) { this.lastOn = t; this.serial += hit.length; this.lfo = 0.25; }  // the screen's LFO restarts at its peak, as the voice's does
    const n = held.size;
    if (n) this.hi = Math.max(...held);
    // Activity: rises within a frame or two of a hold (25 ms), more for a chord, falls through the release (260 ms).
    const target = n ? 0.82 + 0.058 * Math.min(n, 3) : 0;
    if (red) this.energy = target; else this.energy += (target - this.energy) * (1 - Math.exp(-dt / (target > this.energy ? 0.025 : 0.26)));
    const hz = rateHz(p.rate), mv = red ? 0 : dt;
    this.lfo = fract(this.lfo + hz * mv);
    // Travel towards the head: about a third of a cycle a second at rest, 1.2 held, faster for a higher note.
    const pf = clamp(1 + (this.hi - 36) * 20 / 1024, 0.625, 2), speed = 0.35 + (1.2 * pf - 0.35) * this.energy;
    this.scroll += speed * mv;
    // An LFO faster than ~9 Hz cannot be shown at 60 Hz: by 21 Hz the screen draws the level it averages.
    const steady = clamp((21 - hz) / 12);
    const B = bodyTable(p.wave, p.drive, p.filter), lfoV = Math.sin(TAU * this.lfo), fl = p.floor * p.floor;
    const seed = red ? 1 : Math.floor(t * 30);  // texture re-seeds at 30 Hz, never per frame
    const ti = toneInfo(p.tone), age = red ? 4 : Math.min(4, t - this.lastOn);
    const S = {
      t, dt: mv, p, held: n, hi: this.hi, hit: hit.length ? hit : null, energy: this.energy, age, reduced: red,
      landed: land(age), scroll: this.scroll, lfo: lfoV, lfoPhase: this.lfo, hz, steady, seed, tone: ti, grain: ti.signed,
      tame: B.tame, harm: B.harm, dv: driveOf(p.drive), fl,
      body: ph => look(B.t, ph), wave: ph => look(B.clean, ph),
      // The noise's level at a point of the wave: Floor^2 + Buzz x (wave crossfaded to the LFO by Mod), held to 0..1.
      level(ph) {
        const w = look(B.clean, ph), m = w + (lfoV - w) * p.mod;
        let lv = clamp(fl + p.buzz * m);
        if (steady < 1) { const avg = clamp(fl + p.buzz * w * (1 - p.mod) + p.mod * p.buzz / Math.PI); lv = avg + (lv - avg) * steady; }
        return lv;
      },
      // A row of noise coloured by Tone, unit RMS: low-passed (neighbours move together) to high-passed (neighbours alternate).
      nrow(len, salt = 0) {
        const r = new Float32Array(len), s = seed * 7919 + salt * 104729;
        let lp = 0, ms = 0;
        const a = p.tone < 0.5 ? 0.1 + 0.9 * Math.pow(p.tone / 0.5, 1.6) : 1, b = p.tone > 0.5 ? 0.85 * (p.tone - 0.5) / 0.5 : 0;
        for (let i = -8; i < len; i++) {
          const w = 2 * hash(s + i * 2654435761) - 1;
          let y;
          if (a < 1) { lp += (w - lp) * a; y = lp; } else if (b > 0) { lp += (w - lp) * b; y = w - lp; } else y = w;
          if (i >= 0) { r[i] = y; ms += y * y; }
        }
        const k = 1 / Math.sqrt(ms / len + 1e-9);
        for (let i = 0; i < len; i++) r[i] *= k;
        return r;
      },
    };
    S.urow = (len, salt) => S.nrow(len, salt).map(v => 0.5 + 0.5 * Math.tanh(0.85 * v));
    return S;
  }
}

// ---------- the device's drawing contract, enforced ----------
// Nodes are authored artwork: they only move, scale uniformly (<= 2), turn and take a palette entry (stroke, or fill+stroke).
// Paths are mutable stroke-only CLOSED outlines: at most 4, 64 points each, within +-64 px of their origin,
// consecutive points at least 1 px apart (the device's SVG parser merges closer ones). Every study draws through this.
const ART = {};
const kite = (f, b, h, lw = 1.5) => ({pts: [[f, 0], [0, h], [-b, 0], [0, -h]], lw});
function art(name, def) { ART[name] = def; }
class Device {
  constructor(g) { this.g = g; this.reset(); this.peak = {nodes: 0, turned: 0, paths: 0, pts: 0, pal: 0}; this.warn = new Set(); }
  reset() { this.f = {nodes: 0, turned: 0, paths: 0, pts: 0, pal: new Set()}; }
  end() { const f = this.f, k = this.peak; k.nodes = Math.max(k.nodes, f.nodes); k.turned = Math.max(k.turned, f.turned); k.paths = Math.max(k.paths, f.paths); k.pts = Math.max(k.pts, f.pts); k.pal = Math.max(k.pal, f.pal.size); this.last = f; }
  n(name, x, y, s, rot, shade, paint = 's', lw = 0) {
    const A = ART[name]; if (!A) throw new Error('no art ' + name);
    if (!(s > 0.004)) return;
    if (s > 2.0001) this.warn.add('scale>2 ' + name);
    const f = this.f; f.nodes++; if (rot) f.turned++; f.pal.add(shade);
    const g = this.g; g.save(); g.translate(x, y); if (rot) g.rotate(rot); g.scale(s, s);
    g.beginPath();
    if (A.circle) g.arc(0, 0, A.circle, 0, TAU); else A.pts.forEach(([px, py], i) => i ? g.lineTo(px, py) : g.moveTo(px, py));
    g.closePath(); g.lineJoin = 'miter'; g.miterLimit = 6; g.lineWidth = lw || A.lw || 1.5; g.strokeStyle = C[shade];
    if (paint == 'f') { g.fillStyle = C[shade]; g.fill(); }
    g.stroke(); g.restore();
  }
  p(pts, shade, lw = 2) {
    const f = this.f; f.paths++; f.pts += pts.length; f.pal.add(shade);
    if (f.paths > 4) this.warn.add('more than 4 paths');
    if (pts.length > 64) this.warn.add('path over 64 points');
    let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (let i = 0; i < pts.length; i++) {
      const [x, y] = pts[i]; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
      const [u, v] = pts[(i + 1) % pts.length]; if (Math.hypot(u - x, v - y) < 0.999) this.warn.add('points closer than 1 px');
    }
    if (x1 - x0 > 128 || y1 - y0 > 128) this.warn.add('path wider than 128 px');
    const g = this.g; g.beginPath(); pts.forEach(([x, y], i) => i ? g.lineTo(x, y) : g.moveTo(x, y)); g.closePath();
    g.lineJoin = 'miter'; g.miterLimit = 4; g.lineWidth = lw; g.strokeStyle = C[shade]; g.stroke();
  }
}
// Rough display cost on the Blackfin, calibrated on Build 7 Viper (93 nodes ~ 25.0k ISS cycles peak):
// ~3k fixed + 170 per placed node + 100 per turned node + 95 per rewritten path point + the study's own math.
const estimate = (k, extra = 0) => Math.round((3000 + 170 * k.nodes + 100 * k.turned + 95 * k.pts + extra) / 100) / 10;

// Stock header: four value slots (label cell, value cell), greys left to right.
const HEAD_FILL = ['#000000', '#313031', '#4a494a', '#636163', '#7b7973', '#9c9a94', '#b5b6b5', '#d6d7de'];
function header(g, p, alt) {
  const keys = alt ? ['tone', 'floor', 'rate', 'filter'] : ['wave', 'buzz', 'mod', 'drive'];
  for (let i = 0; i < 4; i++) {
    g.fillStyle = HEAD_FILL[2 * i]; g.fillRect(i * 120, 0, 60, HEAD);
    g.fillStyle = HEAD_FILL[2 * i + 1]; g.fillRect(i * 120 + 60, 0, 60, HEAD);
    g.textBaseline = 'top'; g.textAlign = 'left';
    g.fillStyle = i < 2 ? '#c9c9c4' : '#111'; g.font = '9px "Helvetica Neue",Arial'; g.fillText(keys[i], i * 120 + 3, 3);
    g.fillStyle = i < 3 ? '#f4f4f0' : '#000'; g.font = '300 19px "Helvetica Neue",Arial'; g.fillText(fmt[keys[i]](p[keys[i]]), i * 120 + 65, 1);
  }
}
// Helpers shared by the studies.
const slope = (f, x, h = 2) => Math.atan2(f(x + h) - f(x - h), 2 * h);
const DESIGNS = [];
</script>
