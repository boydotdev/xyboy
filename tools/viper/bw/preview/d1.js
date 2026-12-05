<script>
'use strict';
// Shared artwork (each name = one authored node shape; the device only moves, scales, turns and recolours it).
art('kOut', kite(13, 9, 12, 1.5));
art('kShard', kite(5, 3, 3.2, 1));
art('dia', {pts: [[13, 0], [0, 10], [-13, 0], [0, -10]], lw: 1.6});
art('oct', {pts: [[13, 0], [9, 6], [3, 10], [-3, 10], [-9, 6], [-13, 0], [-9, -6], [-3, -10], [3, -10], [9, -6]], lw: 1.2});
art('star', {pts: [[15, 0], [3, 3], [0, 12], [-3, 3], [-15, 0], [-3, -3], [0, -12], [3, -3]], lw: 2.2});
art('hd', kite(26, 8, 15, 1.8));
art('tongue', {pts: [[0, -0.7], [9, -0.7], [13, -3.6], [13.8, -2.9], [10.6, 0], [13.8, 2.9], [13, 3.6], [9, 0.7], [0, 0.7]], lw: 0.6});
art('dot', {pts: [[2.4, 0], [0, 2.4], [-2.4, 0], [0, -2.4]], lw: 1});
art('sq', {pts: [[1.6, 1.6], [-1.6, 1.6], [-1.6, -1.6], [1.6, -1.6]], lw: 0.6});
const pop = S => 1 - S.landed;  // 1 at a note start, through zero in ~2 frames, one small undershoot, settled

// A body outline in up-to-120 px segments joined by nested chevrons (each segment one closed path of <= 62 points).
function ribbon(X, a0, a1, nseg, yc, hw, shadeOf, lw) {
  const seg = (a1 - a0) / nseg, c = 4, n = 22;
  for (let j = 0; j < nseg; j++) {
    const a = a0 + j * seg, b = a + seg, pts = [];
    for (let i = 0; i < n; i++) { const x = a + seg * i / (n - 1); pts.push([x, yc(x) - hw(x)]); }
    pts.push(j == nseg - 1 ? [b + 1.5, yc(b)] : [b + c, yc(b)]);
    for (let i = n - 1; i >= 0; i--) { const x = a + seg * i / (n - 1); pts.push([x, yc(x) + hw(x)]); }
    pts.push(j == 0 ? [a - 4, yc(a)] : [a + c, yc(a)]);
    X.p(pts, shadeOf(j), lw);
  }
}
function headAndFlare(X, S, x, y, rot, s, shade) {
  X.n('hd', x, y, s, rot, shade, 's');
  X.n('hd', x, y, s * 0.5, rot, shade, 'f');
  if (!S.reduced && S.age < 0.26) X.n('hd', x, y, Math.min(2, s + S.age * 3.2), rot, S.age < 0.13 ? 'w' : 'g3', 's');
}

// ===================== 01 Kaleido =====================
DESIGNS.push({name: 'Kaleido', tag: 'THE BASE: TODAY’S KALEIDO, WHITE ON BLACK', snake: 2, scale: 5, noise: 'flung shards',
  blurb: 'Build 7 kept whole and taken to white on black. Twelve nested kite facets taper from tail to arrow head. The noise is a kaleidoscope of mirrored shards flung off each facet, as far as it is open there.',
  map: [['wave', 'how the facets swell along the ribbon: sine and triangle roll, a saw ramps and drops, a square is blocks of big then small'],
    ['buzz', 'how far the shards fly from each facet; past a quarter open a second, smaller ring at twice the reach'],
    ['mod', 'wave: shards open on the swell; LFO: every station opens together'], ['drive', 'depth: a middle facet nests in and twists by the harmonics Drive adds; the core packs out; past 60 % the core goes solid white with a black pupil'],
    ['tone', 'grain: dark = big grey shards, white = white outlines, bright = tiny solid sparks'], ['floor', 'shards never fold home; gaps fill'],
    ['rate', 'how fast the stations open together (Mod up); above ~9 Hz they hold the average'], ['filter', 'rounds the swell back toward a sine; the shards do not move with it'],
    ['notes', 'lights from the head back, the head pops (one overshoot), an outline flares; held = brighter and faster travel'], ['chords', 'brighter still, travel follows the highest note'], ['reduced', 'travel, sparkle and flare freeze on a true still pose']],
  device: '≈106 nodes, 0 paths, 6 greys. The live screen’s structure re-shaded, so cost stays at today’s ≈25k. Renderer risk: low (passed 576 poses as Build 7).',
  make() {
    return (g, S, X) => {
      const p = S.p, en = S.energy, d = p.drive, wet = S.dv.wet;
      const core = 0.33 + 0.35 * d, middle = (1 + core) / 2, nested = wet >= 0.25, hot = d > 0.6;
      const swell = 0.75 * (0.55 + 0.45 * en), tn = p.tone, grain = 1.5 - 0.85 * tn;
      const shardPaint = 'f';
      const litS = tn < 0.4 ? 'g2' : tn < 0.66 ? 'g1' : 'w', dimS = tn < 0.4 ? 'g4' : 'g3';
      let hl = 0, htw = 0;
      for (let k = 0; k <= 12; k++) {
        const ph = S.scroll - k / 12, v = S.body(ph), tw = clamp((v - S.wave(ph)) * 0.7, -0.785, 0.785), lv = S.level(ph);
        if (k == 12) { hl = lv; htw = tw; break; }
        const x = 52 + 30 * k, taper = 0.322 + 0.678 * k / 11;
        const size = taper * (0.62 + (v + 1) / 2 * swell) * 1.04;
        let glow = (k * 3 / 11 + 0.5) / 3.5 * (0.45 + 0.55 * en);
        const front = (11 - k) * 0.016; if (S.age >= front && S.age < front + 0.11) glow += 0.34;
        X.n('kOut', x, AX, size, 0, grey(glow), 's');
        if (nested) X.n('kOut', x, AX, size * middle, tw, grey(glow + 0.25), 's');
        X.n('kOut', x, AX, size * core, -tw, hot ? 'w' : grey(glow - 0.1), 'f');
        if (hot) X.n('kOut', x, AX, size * core * 0.42, -tw, 'k', 'f');
        if (lv < 0.02) continue;
        const lit = hash(S.seed * 977 + k * 131) < lv + (S.held ? lv / 2 : 0) ? litS : dimS;
        const edge = size * 12 + 2, sc = grain * (0.7 + 0.3 * lv), fan = (25 + 30 * lv) * Math.PI / 180;
        const reach = edge + lv * 18;
        X.n('kShard', x - 2, AX - reach, sc, -fan, lit, shardPaint); X.n('kShard', x - 2, AX + reach, sc, fan, lit, shardPaint);
        if (lv < 0.25) continue;
        const far = edge + lv * 36;
        X.n('kShard', x - 6, AX - far, sc / 2, -2 * fan, lit, shardPaint); X.n('kShard', x - 6, AX + far, sc / 2, 2 * fan, lit, shardPaint);
      }
      // tail tip quivers with the LFO as far as Mod brings it in
      X.n('kShard', 44, AX, 1, S.lfo * S.steady * p.mod * 0.21, en > 0.5 ? 'g2' : 'g3', 'f');
      const hx = 420 + 6 * pop(S) * (S.age < 0.3 ? 1 : 0), hs = 1 + 0.1 * en + 0.15 * pop(S);
      X.n('kOut', hx, AX, hs * 1.5, 0, en > 0.25 ? 'w' : 'g1', 's');
      if (nested) X.n('kOut', hx, AX, hs * 1.5 * middle, htw, 'w', 's');
      X.n('kOut', hx, AX, hs * 1.5 * core, -htw, 'w', 'f');
      if (hot) X.n('kOut', hx, AX, hs * 1.5 * core * 0.42, -htw, 'k', 'f');
      if (!S.reduced && S.age < 0.26) X.n('kOut', hx, AX, Math.min(2, hs * 1.5 + S.age * 2.3), 0, S.age < 0.13 ? 'w' : 'g3', 's');
      if (hl >= 0.02) {
        const lit = hash(S.seed * 977 + 12 * 131) < hl + (S.held ? hl / 2 : 0) ? litS : dimS, sc = grain * (0.7 + 0.3 * hl), fan = (30 + 30 * hl) * Math.PI / 180;
        for (let L = 0; L < 2; L++) {
          const reach = L ? 36 + hl * 36 : 24 + hl * 18, x = hx - (L ? 18 : 6), s = L ? sc / 2 : sc, f = L ? 2 * fan : fan;
          X.n('kShard', x, AX - reach, s, -f, lit, shardPaint); X.n('kShard', x, AX + reach, s, f, lit, shardPaint);
        }
      }
    };
  }});

</script>
