<script>
'use strict';
// ---- shared by the Kaleido iterations: the twelve stations exactly as Build 7 computes them ----
// k = 0 (tail) .. 11 (neck), 12 = head. v = the body (Wave, Drive, Filter), tw = Drive's twist (its added harmonics),
// lv = the noise level there (Floor + Buzz x modulator), size = taper x swell, glow = tail-to-head brightness + note.
function station(S, k, n = 12) {
  const p = S.p, en = S.energy, ph = S.scroll - k / n, v = S.body(ph), lv = S.level(ph);
  const tw = clamp((v - S.wave(ph)) * 0.7, -0.785, 0.785), taper = 0.322 + 0.678 * Math.min(k, n - 1) / (n - 1);
  const size = taper * (0.62 + (v + 1) / 2 * 0.75 * (0.55 + 0.45 * en)) * 1.04;
  let glow = (k * 3 / (n - 1) + 0.5) / 3.5 * (0.45 + 0.55 * en);
  const front = (n - 1 - k) * 0.016; if (!S.reduced && S.age >= front && S.age < front + 0.11) glow += 0.34;
  return {k, ph, v, lv, tw, size, glow, taper, x: 52 + 30 * k};
}
const spark = (S, k, lv, salt = 0) => hash(S.seed * 977 + k * 131 + salt) < lv + (S.held ? lv / 2 : 0);
function kHead(X, S, hx, hy, rot, sc, opt = {}) {
  const en = S.energy, hs = (1 + 0.1 * en + 0.15 * pop(S)) * sc;
  X.n(opt.art || 'kOut', hx, hy, hs, rot, en > 0.25 ? 'w' : 'g1', 's');
  if (opt.middle) X.n(opt.art || 'kOut', hx, hy, hs * opt.middle, rot + (opt.tw || 0), 'w', 's');
  X.n(opt.art || 'kOut', hx, hy, hs * (opt.core || 0.45), rot - (opt.tw || 0), 'w', 'f');
  if (!S.reduced && S.age < 0.26) X.n(opt.art || 'kOut', hx, hy, Math.min(2, hs + S.age * 2.3), rot, S.age < 0.13 ? 'w' : 'g3', 's');
}
// Keep consecutive mutable-outline points >= 1 px apart (the device's parser merges closer ones).
function spaced(pts) { for (let i = 1; i < pts.length; i++) { const [x, y] = pts[i - 1]; if (Math.hypot(pts[i][0] - x, pts[i][1] - y) < 1.05) pts[i] = [x + 1.05, y]; } return pts; }
art('kShardN', kite(9, 2, 1.6, 0.8));
art('kStar', {pts: [[16, 0], [3, 3], [0, 12], [-3, 3], [-10, 0], [-3, -3], [0, -12], [3, -3]], lw: 1.4});

// ===================== 02 Swim =====================
DESIGNS.push({name: 'Swim', tag: 'THE RIBBON SWIMS THE WAVE; THE NOISE TRAILS AS A WAKE', snake: 4, scale: 5, noise: 'a wake of shards',
  blurb: 'Kaleido given the snake’s body back: the same twelve facets now ride the wave up and down as well as swelling with it, so the ribbon swims. The noise streams off each facet as a mirrored wake of shards, longer where the gate is open, as if the snake were cutting through water.',
  map: [['wave', 'each facet rides and swells with the wave: the ribbon swims'], ['buzz', 'how many shards trail in each wake (up to three a side) and how wide it fans'],
    ['mod', 'wave: wakes stream off the crests; LFO: every wake opens and closes together'], ['drive', 'the swim’s crests flatten and the cores pack out to the edge, solid white past 60 %'],
    ['tone', 'the wake: dark = big grey shards spaced wide; bright = small white shards packed tight'], ['floor', 'every facet trails a short wake'],
    ['rate', 'the wakes’ pulse (Mod up)'], ['filter', 'the swim and the swell round to a sine; the wakes are untouched'],
    ['notes', 'lights from the head back, the head pops (one overshoot) and flares; held = faster swim'], ['chords', 'brighter, faster'], ['reduced', 'a still ribbon with its true wakes']],
  device: '12 × (outline + core) + up to 72 wake shards + 4 head ≈ 100 nodes, all turned, 0 paths, 5 greys. ≈ 25k at full Buzz. Renderer risk: low (Build 7’s shapes).',
  make() {
    return (g, S, X) => {
      const p = S.p, en = S.energy, d = p.drive, tn = p.tone, A = 26 * (0.7 + 0.3 * en) * (1 + 0.12 * pop(S));
      const core = 0.33 + 0.5 * d, gap = 9 - 5 * tn, sz = 1.3 - 0.7 * tn, sh = tn < 0.4 ? 'g2' : 'w';
      for (let k = 0; k < 12; k++) {
        const s = station(S, k), y = AX - A * s.v, s2 = station(S, k + 0.3), rot = Math.atan2(-A * (s2.v - s.v), 9) * 0.6;
        X.n('kOut', s.x, y, s.size, rot, grey(s.glow), 's');
        X.n('kOut', s.x, y, s.size * core, rot - s.tw, d > 0.6 ? 'w' : grey(s.glow - 0.1), 'f');
        const n = Math.min(3, Math.ceil(s.lv * 3.2));
        for (let j = 0; j < n; j++) {
          if (!spark(S, k, s.lv, j)) continue;
          const dx = -(6 + gap * j) * (0.6 + 0.6 * s.lv), dy = s.size * 12 + 2 + (3 + j * (4 + 8 * s.lv)) * s.lv * 1.6, f = (20 + 18 * j) * Math.PI / 180;
          X.n('kShard', s.x + dx, y - dy, sz * (1 - 0.22 * j), rot - f, sh, 'f'); X.n('kShard', s.x + dx, y + dy, sz * (1 - 0.22 * j), rot + f, sh, 'f');
        }
      }
      const h = station(S, 12), hy = AX - A * h.v;
      kHead(X, S, 420 + 6 * pop(S), hy, 0, 1.5, {core: 0.33 + 0.5 * d});
    };
  }});

// ===================== 03 Tunnel =====================
DESIGNS.push({name: 'Tunnel', tag: 'FOUR KITES DEEP; THE NOISE STROBES INSIDE', snake: 2, scale: 5, noise: 'strobing inner rings',
  blurb: 'Each facet becomes a tunnel of four nested kites. The noise lives inside the facets: the inner rings strobe on and off as fast as the screen allows, more of them lit the more the gate is open, so open stretches of the ribbon flicker deep and shut ones stay hollow.',
  map: [['wave', 'how the tunnels swell along the ribbon'], ['buzz', 'how many inner rings are lit in each tunnel, and how often'],
    ['mod', 'wave: tunnels strobe on the swell; LFO: the whole ribbon strobes together'], ['drive', 'the rings counter-rotate, each further than the last: the kaleidoscope spins'],
    ['tone', 'dark: a tunnel’s rings light together as a block; bright: alternate rings light, a fine shimmer'], ['floor', 'every tunnel keeps a lit ring'],
    ['rate', 'the strobe’s pulse (Mod up)'], ['filter', 'the swell rounds to a sine; the strobe is untouched'],
    ['notes', 'lights from the head back, head pops and flares'], ['chords', 'brighter'], ['reduced', 'rings at their true count, still']],
  device: '12 × 4 rings + 12 cores + 4 head = 64 nodes, 52 turned, 0 paths, 5 greys. ≈ 19k cycles. Renderer risk: low.',
  make() {
    return (g, S, X) => {
      const p = S.p, d = p.drive;
      for (let k = 0; k < 12; k++) {
        const s = station(S, k), n = S.nrow(4, k * 7 + 5);
        for (let r = 0; r < 4; r++) {
          const sc = s.size * (1.35 - 0.28 * r), on = r == 0 || 0.5 + 0.5 * Math.tanh(0.9 * n[r]) < s.lv * 1.4;
          const rot = (r % 2 ? 1 : -1) * r * (d * 0.35 + Math.abs(s.tw) * 0.5);
          if (on) X.n('kOut', s.x, AX, sc, rot, r == 0 ? grey(s.glow) : grey(s.glow + 0.45 + 0.3 * s.lv), r == 3 && s.lv > 0.4 ? 'f' : 's');
        }
        X.n('kOut', s.x, AX, s.size * 0.18, 0, grey(s.glow), 'f');
      }
      kHead(X, S, 420 + 6 * pop(S), AX, 0, 1.5, {middle: 0.7, tw: d * 0.5, core: 0.4});
    };
  }});

// ===================== 04 Shard storm =====================
DESIGNS.push({name: 'Shard storm', tag: 'THE NOISE TAKES OVER: A FAN OF SIX SHARDS PER FACET', snake: 2, scale: 4, noise: 'six-shard fans',
  blurb: 'The kaleidoscope turned up: each facet throws a fan of three shards above and three below, the outer ones further and wider. Shut, the ribbon is a quiet string of small kites. Open, it becomes a blizzard of mirrored shards, and that blizzard follows the gate exactly.',
  map: [['wave', 'where along the ribbon the storm is thickest, and the facets’ swell'], ['buzz', 'how many shards each fan opens (1–3 a side) and how far they fly'],
    ['mod', 'wave: the storm rides the swell; LFO: the whole ribbon bursts at Rate'], ['drive', 'the facets turn into sharp four-point stars; the swell squares'],
    ['tone', 'dark: big grey shards; white: white outlines; bright: tiny solid sparks'], ['floor', 'every fan keeps its first shard'],
    ['rate', 'the burst rate (Mod up)'], ['filter', 'the swell rounds; the storm is untouched'],
    ['notes', 'lights from the head back, head pops and flares'], ['chords', 'brighter'], ['reduced', 'the storm frozen at its true size']],
  device: '12 facets + up to 72 shards + 6 crown + 3 head ≈ 93 nodes, all turned, 0 paths, 5 greys. ≈ 27k at full Buzz (1.1× live). Renderer risk: low.',
  make() {
    return (g, S, X) => {
      const p = S.p, d = p.drive, tn = p.tone, fa = d < 0.5 ? 'kOut' : 'kStar', sz = 1.9 - 1.1 * tn, paint = 'f';
      const lit = tn < 0.4 ? 'g2' : tn < 0.66 ? 'g1' : 'w';
      for (let k = 0; k < 12; k++) {
        const s = station(S, k);
        X.n(fa, s.x, AX, s.size * 0.75, 0, grey(s.glow), k % 3 == 2 ? 'f' : 's');
        const edge = s.size * 9 + 2;
        for (let j = 0; j < 3; j++) {
          if (s.lv < [0.03, 0.3, 0.6][j]) break;
          const f = (18 + 30 * j) * Math.PI / 180 * (0.6 + 0.4 * s.lv), reach = edge + s.lv * (16 + 16 * j), on = spark(S, k, s.lv, j);
          const sh = on ? lit : 'g3', sc = sz * (1 - 0.18 * j);
          X.n('kShard', s.x - 2 - 4 * j, AX - reach, sc, -f, sh, paint); X.n('kShard', s.x - 2 - 4 * j, AX + reach, sc, f, sh, paint);
        }
      }
      const h = station(S, 12), hx = 420 + 6 * pop(S);
      for (let j = 0; j < 3; j++) {
        if (h.lv < [0.03, 0.3, 0.6][j]) break;
        const f = (25 + 25 * j) * Math.PI / 180, reach = 22 + h.lv * (14 + 12 * j);
        X.n('kShard', hx - 6 * j, AX - reach, sz, -f, lit, paint); X.n('kShard', hx - 6 * j, AX + reach, sz, f, lit, paint);
      }
      kHead(X, S, hx, AX, 0, 1.5, {art: fa == 'kStar' ? 'kStar' : 'kOut', core: 0.4});
    };
  }});

// ===================== 05 Prism =====================
DESIGNS.push({name: 'Prism', tag: 'SOLID WHITE FACETS; THE NOISE CUTS INTO THEM', snake: 2, scale: 5, noise: 'black cuts',
  blurb: 'Every facet becomes a solid white prism with a black kite at its heart. The noise does not fly off: it cuts into the drawing itself, slicing mirrored black slivers through each prism where the gate is open. Shut, the ribbon is a row of clean white solids; open, it fractures.',
  map: [['wave', 'the prisms’ swell along the ribbon'], ['buzz', 'how many black cuts slice each prism (up to two mirrored pairs) and how long they are'],
    ['mod', 'wave: the cuts follow the swell; LFO: every prism fractures together'], ['drive', 'the black heart shrinks and twists: the prisms get heavier, solid by the top'],
    ['tone', 'the cuts: dark = broad, slow-turning wedges; bright = hairline cracks that flicker'], ['floor', 'each prism keeps a crack'],
    ['rate', 'the fracture rate (Mod up)'], ['filter', 'the swell rounds; the cuts are untouched'],
    ['notes', 'lights from the head back (a white flash), head pops and flares'], ['chords', 'the prisms stay full white'], ['reduced', 'still prisms with their true cuts']],
  device: '12 × (prism + heart) + up to 48 cuts + 4 head ≈ 76 nodes, all turned, 0 paths, 4 greys. ≈ 23k cycles. Renderer risk: low (overlapping fills cost a little more raster).',
  make() {
    art('cutW', kite(13, 13, 3, 0.3)); art('cutT', kite(14, 14, 1.3, 0.3));
    return (g, S, X) => {
      const p = S.p, d = p.drive, tn = p.tone, cut = tn < 0.5 ? 'cutW' : 'cutT', heart = 0.55 - 0.45 * d;
      for (let k = 0; k < 12; k++) {
        const s = station(S, k);
        X.n('kOut', s.x, AX, s.size * 1.15, 0, S.held > 1 ? 'w' : grey(s.glow + 0.3), 'f');
        if (heart > 0.06) X.n('kOut', s.x, AX, s.size * heart, s.tw * 1.4, 'k', 'f');
        const n = S.nrow(2, k * 3 + 11);
        for (let j = 0; j < 2; j++) {
          if (s.lv < (j ? 0.45 : 0.04)) continue;
          const a = (0.5 + 0.5 * Math.tanh(n[j])) * Math.PI * 0.8 + 0.3, len = s.size * (0.5 + 0.7 * s.lv);
          X.n(cut, s.x, AX - 3 * j * s.size, len, a, 'k', 'f'); X.n(cut, s.x, AX + 3 * j * s.size, len, -a, 'k', 'f');
        }
      }
      kHead(X, S, 420 + 6 * pop(S), AX, 0, 1.5, {core: 0.75});
      if (heart > 0.06) X.n('kOut', 420 + 6 * pop(S), AX, 1.5 * 0.75 * heart, 0, 'k', 'f');
    };
  }});

// ===================== 06 Emblem =====================
DESIGNS.push({name: 'Emblem', tag: 'MIRRORED LEFT TO RIGHT: TWO TAILS, ONE HEAD', snake: 1, scale: 5, noise: 'vertical spikes',
  blurb: 'The kaleidoscope folded once more, left onto right: two ribbons run from tails at the edges into a single head in the middle, like a heraldic emblem. The noise stands up as tall mirrored spikes above and below each facet, as long as the gate is open there.',
  map: [['wave', 'the facets’ swell, running in from both tails to the head'], ['buzz', 'how tall the spikes stand'],
    ['mod', 'wave: spikes stand on the swell, mirrored left and right; LFO: they all rise together'], ['drive', 'the facets’ front points stretch: kite → arrow → long dart'],
    ['tone', 'spikes: dark = broad grey blades; bright = hairline white needles that flicker'], ['floor', 'spikes never sink'],
    ['rate', 'the spikes’ rise rate (Mod up)'], ['filter', 'the swell rounds; the spikes are untouched'],
    ['notes', 'lights from the head outwards to both tails; head pops and flares'], ['chords', 'brighter'], ['reduced', 'a still emblem']],
  device: '2 × 7 facets + 2 × 7 cores + up to 28 spikes + 4 head ≈ 60 nodes, 0 paths, 5 greys. ≈ 18k cycles. Renderer risk: low.',
  make() {
    art('kArrow', kite(18, 7, 11, 1.5)); art('kDart', kite(24, 6, 9, 1.6));
    art('spikeW', kite(14, 14, 2.4, 0.4)); art('spikeT', kite(15, 15, 0.8, 0.3));
    return (g, S, X) => {
      const p = S.p, d = p.drive, tn = p.tone, fa = d < 0.25 ? 'kOut' : d < 0.6 ? 'kArrow' : 'kDart', spk = tn < 0.5 ? 'spikeW' : 'spikeT';
      for (const side of [-1, 1]) for (let k = 0; k < 7; k++) {
        const s = station(S, k + 5), x = 240 + side * (200 - 27 * k), rot = side < 0 ? 0 : Math.PI;
        X.n(fa, x, AX, s.size * 0.95, rot, grey(s.glow), 's');
        X.n(fa, x, AX, s.size * 0.4, rot, grey(s.glow), 'f');
        if (s.lv < 0.03) continue;
        const L = 0.3 + s.lv * 1.2, on = spark(S, k + side * 50, s.lv), edge = s.size * 12 + 2;
        const sh = on ? (tn < 0.5 ? 'g1' : 'w') : 'g3';
        X.n(spk, x, AX - edge - 14 * L, L, Math.PI / 2, sh, 'f'); X.n(spk, x, AX + edge + 14 * L, L, Math.PI / 2, sh, 'f');
      }
      kHead(X, S, 240, AX - 4 * pop(S), -Math.PI / 2, 1.3, {art: fa, core: 0.4});
    };
  }});
</script>
