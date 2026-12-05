// Measurements for bin/sound-audit (docs/finish/README.md). Plain double-precision JS, no
// randomness, so a run is deterministic. Signals are Float64Array with 1.0 = Q31 full scale.
export const FS = 44100;
const EPS = 1e-30;
export const db = (x) => 10 * Math.log10(Math.max(x, EPS));   // power ratio -> dB
export const dba = (x) => 20 * Math.log10(Math.max(Math.abs(x), 1e-15)); // amplitude -> dB
export const r1 = (x) => (x == null || !Number.isFinite(x) ? null : Math.round(x * 10) / 10);

export function peak(x, a = 0, b = x.length) { let p = 0; for (let i = a; i < b; i++) { const v = Math.abs(x[i]); if (v > p) p = v; } return p; }
export function meanSq(x, a = 0, b = x.length) { let s = 0; for (let i = a; i < b; i++) s += x[i] * x[i]; return b > a ? s / (b - a) : 0; }
export function mean(x, a = 0, b = x.length) { let s = 0; for (let i = a; i < b; i++) s += x[i]; return b > a ? s / (b - a) : 0; }

// ---- K-weighting (ITU-R BS.1770 shelf + RLB high-pass, re-derived for 44.1 kHz as pyloudnorm does) ----
function biquad(x, [b0, b1, b2, a0, a1, a2]) {
  const y = new Float64Array(x.length);
  b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let i = 0; i < x.length; i++) { const v = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; }
  return y;
}
const SHELF = (() => { const G = 3.999843853973347, Q = 0.7071752369554196, fc = 1681.974450955533;
  const A = 10 ** (G / 40), w = 2 * Math.PI * fc / FS, al = Math.sin(w) / (2 * Q), c = Math.cos(w), s = 2 * Math.sqrt(A) * al;
  return [A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s]; })();
const RLB = (() => { const Q = 0.5003270373238773, fc = 38.13547087602444, w = 2 * Math.PI * fc / FS, al = Math.sin(w) / (2 * Q), c = Math.cos(w);
  return [(1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al]; })();
export const kweight = (x) => biquad(biquad(x, SHELF), RLB);

// Integrated loudness, mono, gated (400 ms blocks, 75 % overlap, -70 LUFS absolute and -10 LU relative gates).
// Shorter than one gating block: the ungated mean square. Returns LUFS (mono, no channel weighting).
export function lufs(x, a = 0, b = x.length) {
  const k = kweight(x.subarray(a, b));
  const L = (z) => -0.691 + db(z);
  const W = Math.round(0.4 * FS), H = Math.round(0.1 * FS);
  if (k.length < W) return L(meanSq(k));
  const z = [];
  for (let s = 0; s + W <= k.length; s += H) z.push(meanSq(k, s, s + W));
  const abs = z.filter((v) => L(v) > -70);
  if (!abs.length) return -Infinity;
  const rel = L(abs.reduce((p, v) => p + v, 0) / abs.length) - 10;
  const g = abs.filter((v) => L(v) > rel);
  return L(g.reduce((p, v) => p + v, 0) / g.length);
}

// Level summary of a steady segment.
export function level(x, a = 0, b = x.length) {
  const p = peak(x, a, b), ms = meanSq(x, a, b), m = mean(x, a, b);
  return { lufs: r1(lufs(x, a, b)), momentary: momentary(x, a, b), peak: r1(dba(p)), rms: r1(db(ms)), crest: r1(dba(p) - db(ms)), dc: r1(dba(m)), dcOfRms: ms > 0 ? +(Math.abs(m) / Math.sqrt(ms) * 100).toFixed(2) : 0 };
}

// Second difference: removes level and slope, so a step or kink stands out over smooth content.
export function d2(x, pre = 0) {
  const y = new Float64Array(x.length);
  for (let i = 0; i < x.length; i++) { const a = i >= 1 ? x[i - 1] : pre, b = i >= 2 ? x[i - 2] : pre; y[i] = x[i] - 2 * a + b; }
  return y;
}

// Click at event sample e: the step a discontinuity at e leaves in the second difference
// (largest |d2| on e .. e+3), minus the largest |d2| the sound makes anywhere else in [ra, rb)
// (so a bright saw's own edges, or a restarted punchy attack, are not counted), relative to the
// sound's RMS over [ra, rb). dB re RMS; null = no excess at all. A full phase reset of a sub sine
// at its peak is about +3 dB; a sine kinked at a zero crossing at C3 is about -32 dB.
// pre: the value before sample 0 (silence for a note-on).
export function click(x, e, ra, rb, pre = 0) {
  const d = d2(x, pre);
  let ev = 0; for (let i = e; i < Math.min(e + 4, d.length); i++) ev = Math.max(ev, Math.abs(d[i]));
  let ref = 0; for (let i = Math.max(2, ra); i < rb; i++) if (i < e || i >= e + 4) ref = Math.max(ref, Math.abs(d[i]));
  const rms = Math.sqrt(meanSq(x, ra, rb));
  if (rms < 1e-7 || ev <= ref) return null;
  return r1(dba((ev - ref) / rms));
}

// Zipper: mean d2^2 on block edges (n = 64k, 64k+1, where a per-block parameter step lands) over
// the same in block interiors, in dB, over [a, b). ~0 dB = edges look like any other sample.
export function blockEdge(x, a, b, skip = new Set()) {
  const d = d2(x);
  let eb = 0, nb = 0, ei = 0, ni = 0, mb = 0;
  const interior = [], be = blockRms(x);
  for (let i = Math.max(2, a); i < b; i++) {
    if (skip.has(i >> 6)) continue;  // blocks where a note event lands
    if (be[i >> 6] < -80) continue;   // below -80 dBFS: nothing to hear
    const v = d[i] * d[i];
    if ((i & 63) <= 1) { eb += v; nb++; mb = Math.max(mb, Math.abs(d[i])); } else { ei += v; ni++; interior.push(Math.abs(d[i])); }
  }
  if (!nb || !ni) return { edge: 0, worstEdge: 0 };
  interior.sort((p, q) => p - q);
  const p999 = interior[Math.floor(interior.length * 0.999)] || 0;
  return { edge: r1(db((eb / nb) / Math.max(ei / ni, EPS))), worstEdge: r1(p999 > 0 ? dba(mb / p999) : 0) };
}

// Dead travel: features (level dB, brightness = d1 energy over energy, dB) of fresh notes rendered
// at 11 knob positions 0, 0.1 .. 1. The longest run of neighbouring positions whose features all
// stay within 0.2 dB of the run's first, as a share of the knob (0 = every step changes the sound).
export function features(x) { let e = 0, e1 = 0; for (let i = 0; i < x.length; i++) { e += x[i] * x[i]; const q = x[i] - (i ? x[i - 1] : 0); e1 += q * q; } return [db(e / x.length), db(e1 / Math.max(e, EPS))]; }
export function deadTravel(f) {
  let best = 0;
  for (let i = 0; i < f.length; i++) {
    let j = i; while (j + 1 < f.length && f[j + 1].every((v, k) => Math.abs(v - f[i][k]) < 0.2)) j++;
    best = Math.max(best, j - i);
  }
  return Math.round(100 * best / (f.length - 1));
}

// ---- spectrum ----
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) {
    const ang = -2 * Math.PI / len, wr = Math.cos(ang), wi = Math.sin(ang);
    for (let i = 0; i < n; i += len) { let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; k++) { const a = i + k, b = a + len / 2, tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } }
  }
}
export function power(x, a, n = 8192) {
  const re = new Float64Array(n), im = new Float64Array(n);
  for (let i = 0; i < n; i++) { const t = 2 * Math.PI * i / (n - 1); re[i] = (x[a + i] || 0) * (0.35875 - 0.48829 * Math.cos(t) + 0.14128 * Math.cos(2 * t) - 0.01168 * Math.cos(3 * t)); }
  fft(re, im);
  const p = new Float64Array(n / 2); for (let k = 0; k < n / 2; k++) p[k] = re[k] * re[k] + im[k] * im[k];
  return p;
}

// Spectral lines: local maxima standing 15 dB over the median of their +-48-bin neighbourhood.
// Only up to 16 kHz: folded partials above that are inaudible on the device's converter.
function lines(p, hiHz = 16000, floorRel = 1e-9) {
  const top = Math.max(...p.subarray(4)), out = [], hi = Math.min(p.length - 1, Math.floor(hiHz / (FS / (2 * p.length))));
  for (let k = 4; k < hi; k++) {
    if (p[k] < p[k - 1] || p[k] < p[k + 1] || p[k] < top * floorRel) continue;
    const nb = Array.from(p.subarray(Math.max(4, k - 48), Math.min(p.length, k + 48))).sort((u, v) => u - v);
    if (p[k] > 31.6 * nb[nb.length >> 1]) out.push(k);
  }
  return { top, ks: out };
}
// Aliasing: the same note at f0 (stream a) and 50 cents higher (stream b). Every partial the
// machine means to make, harmonic or not (ring, comb, detune), moves up in proportion to pitch; a
// fixed resonance stays put; a partial folded at Nyquist moves the wrong way. A line of `a` (<= 16 kHz) with no
// line near f*r or f in `b` is aliasing. alias: the strongest such line, dB re the strongest line
// (> -90 dB considered), with its frequency; aliasEnergy: all of them over all line energy (dB).
// nonHarmonic: energy off a f0/2 grid over energy on it (info: noise and design partials count).
export const DETUNE = 2 ** (0.5 / 12);
export function aliasing(xa, a, xb, b, f0, n = 8192) {
  const pa = power(xa, a, n), pb = power(xb, b, n), df = FS / n, g = f0 / 2;
  let H = 0, E = 0;
  for (let k = 0; k < pa.length; k++) { const f = k * df; if (f < 20) continue; const m = Math.round(f / g); if (m >= 1 && Math.abs(f - m * g) <= 5 * df) H += pa[k]; else E += pa[k]; }
  const A = lines(pa), Bl = lines(pb, 16000 * DETUNE + 200), bset = new Set(Bl.ks);
  const near = (k) => { for (let j = k - 3; j <= k + 3; j++) if (bset.has(j)) return true; return false; };
  let worst = 0, worstHz = null, al = 0, tot = 0;
  for (const k of A.ks) {
    tot += pa[k];
    if (near(Math.round(k * DETUNE)) || near(k)) continue;
    al += pa[k];
    if (pa[k] > worst) { worst = pa[k]; worstHz = Math.round(k * df); }
  }
  return { alias: worst ? r1(db(worst / A.top)) : null, aliasHz: worstHz, aliasEnergy: al ? r1(db(al / tot)) : null, nonHarmonic: H > 0 ? r1(db(E / H)) : null };
}

// Loudest momentary loudness (400 ms window, 100 ms hop): how loud a note seems, for sustained
// and one-shot sounds alike.
export function momentary(x, a = 0, b = x.length) {
  const k = kweight(x.subarray(a, b)), W = Math.round(0.4 * FS), H = Math.round(0.1 * FS);
  if (k.length < W) return r1(-0.691 + db(meanSq(k)));
  let best = 0; for (let s = 0; s + W <= k.length; s += H) best = Math.max(best, meanSq(k, s, s + W));
  return r1(-0.691 + db(best));
}

// Tail of a stream rendered in 64-frame blocks: block RMS (dBFS) per block.
export function blockRms(x) { const n = Math.floor(x.length / 64), o = new Float64Array(n); for (let k = 0; k < n; k++) o[k] = db(meanSq(x, 64 * k, 64 * k + 64)); return o; }

// Tail after the sound should die away (x from the release point / input end): 'ends' (digital
// zero), 'quiet' (< -90 dBFS by the end), 'decaying' (still falling >= 3 dB/s: a long design
// tail), 'settles' (holds a steady audible level above -60 dBFS: a sustained layer or full
// feedback, by design), 'stuck-dc' (a constant offset), 'limit-cycle' (a steady buzz or hiss
// between -90 and -60 dBFS that does not fall: arithmetic that never reaches zero).
export function tail(x) {
  const br = blockRms(x), n = br.length;
  let zeroAt = null; for (let k = n - 1; k >= 0 && br[k] < -300; k--) zeroAt = k;
  let quietAt = null; for (let k = n - 1; k >= 0 && br[k] < -90; k--) quietAt = k;
  const end = x.length - 4096, m = mean(x, end), ms = meanSq(x, end);
  const before = meanSq(x, Math.max(0, end - 44100), Math.max(4096, end - 44100 + 4096));
  const fall = db(before) - db(ms);   // dB per second over the last second
  const floor = r1(db(ms));
  const kind = zeroAt != null ? 'ends' : db(ms) < -90 ? 'quiet' : m * m > 0.5 * ms ? 'stuck-dc' : fall >= 3 ? 'decaying' : db(ms) > -60 ? 'settles' : 'limit-cycle';
  return { kind, toQuiet: quietAt != null ? +(quietAt * 64 / FS).toFixed(2) : null, toZero: zeroAt != null ? +(zeroAt * 64 / FS).toFixed(2) : null, floor, fallPerSecond: r1(fall) };
}
