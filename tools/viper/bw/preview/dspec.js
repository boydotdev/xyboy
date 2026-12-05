<script>
'use strict';
// ===================== Shard storm, as specified (task 2731 -> xyboy docs/plans/2729-viper-bw-screen.md) =====================
// A float mirror of the spec's display(): Build 7's artwork shapes, node order and station math, the
// four-grey x four-weight palette (Drive picks the weight), shards in three rings, crown, head, pop.
art('FACET', {pts: [[17, 0], [0, -13], [-10, 0], [0, 13]], lw: 1});
art('SPARK', {pts: [[8, 0], [0, -5], [-5, 0], [0, 5]], lw: 1});
art('HEAD', {pts: [[34, 0], [2, -21], [-12, 0], [2, 21]], lw: 1});
const SPEC = {
  greys: ['g3', 'g2', 'g1', 'w'], weights: [1.0, 2.0, 3.2, 4.6], thresholds: [983, 9830, 19661],
  taper: [330, 393, 456, 519, 582, 645, 709, 772, 835, 898, 961, 1024],
  pop: [32767, 22585, 7129, -2008, -4127, -2687, -769, 304, 517, 318, 81, -44, -64, -37, -8, 6, 8],
};
const specPop = ms => { if (ms >= 256) return 0; const x = ms / 16, i = Math.floor(x); return (SPEC.pop[i] + (SPEC.pop[i + 1] - SPEC.pop[i]) * (x - i)) / 32768; };
function drawShardStorm(g, S, X) {
  const p = S.p, en = S.energy, bank = Math.min(3, Math.floor(p.drive * 4 - 1e-9 < 0 ? 0 : p.drive * 4 >= 4 ? 3 : p.drive * 4));
  const lw = SPEC.weights[bank], tone = p.tone, litI = tone < 0.4 ? 1 : tone < 0.66 ? 2 : 3;
  const grain = (1245 - tone * 721) / 1024, fatD = 1 + p.drive * 0.2, ageMs = S.age * 1000, pp = S.reduced ? 0 : specPop(ageMs);
  const swell = 0.72 * (0.549 + 0.4507 * en), sh = i => SPEC.greys[i];
  const st = [];
  for (let k = 0; k <= 12; k++) {
    const ph = S.scroll - k / 12, dw = S.body(ph), lv = S.level(ph);
    st.push({k, ph, dw, lv});
  }
  // shards (behind)
  const facets = [];
  for (let k = 0; k < 12; k++) {
    const s = st[k], x = 52 + 30 * k, y = 128;
    const size = clamp(SPEC.taper[k] / 1024 * (0.62 + (s.dw + 1) / 2 * swell) * 1.043, 0.0625, 2);
    let glow = (k * 3 / 11 + 0.5) * (0.45 + 0.55 * en);
    const front = (11 - k) * 0.016; if (!S.reduced && S.age >= front && S.age < front + 0.11) glow += 1;
    const shade = clamp(Math.floor(glow), 0, 3), fs = clamp(size * 0.693 * fatD, 0.0625, 2);
    facets.push([x, y, fs, shade, k % 3 == 2]);
    const edge = fs * 13 + 2, lv = s.lv;
    for (let j = 0; j < 3; j++) {
      if (lv * 32768 < SPEC.thresholds[j]) break;
      const fan = (18 + 30 * j) * (0.6 + 0.4 * lv) * Math.PI / 180, reach = edge + lv * (16 + 16 * j);
      const lit = hash(S.seed * 977 + k * 131 + Math.min(j, 1) * 7) < lv + (S.held ? lv / 2 : 0), c = sh(lit ? litI : 0), sc = grain * (1 - 0.18 * j);
      X.n('SPARK', x - 2 - 4 * j, y - reach, sc, -fan, c, 'f', lw); X.n('SPARK', x - 2 - 4 * j, y + reach, sc, fan, c, 'f', lw);
    }
  }
  const hx = 420 + 6 * pp, hs = 0.857 + 0.086 * en + 0.129 * pp, hl = st[12].lv;
  for (let j = 0; j < 3; j++) {
    if (hl * 32768 < SPEC.thresholds[j]) break;
    const fan = (25 + 25 * j) * Math.PI / 180, reach = 22 + hl * (14 + 12 * j);
    X.n('SPARK', hx - 6 * j, 128 - reach, grain, -fan, sh(litI), 'f', lw); X.n('SPARK', hx - 6 * j, 128 + reach, grain, fan, sh(litI), 'f', lw);
  }
  for (const [x, y, fs, shade, filled] of facets) X.n('FACET', x, y, fs, 0, sh(shade), filled ? 'f' : 's', lw);
  if (!S.reduced && ageMs < 260) X.n('HEAD', hx, 128, Math.min(2, hs + ageMs * 2.25 / 1024), 0, ageMs < 130 ? 'w' : 'g3', 's', lw);
  X.n('HEAD', hx, 128, hs, 0, en > 8000 / 32768 ? 'w' : 'g1', 's', lw);
  X.n('HEAD', hx, 128, hs * 0.4, 0, 'w', 'f', lw);
}
DESIGNS.push({name: 'Shard storm', tag: 'THE PICK, AS SPECIFIED: DRIVE THICKENS EVERYTHING', snake: 2, scale: 4, noise: 'six-shard fans',
  blurb: 'Round 3’s Shard storm on the OP-XY’s own artwork and numbers, with your change: Drive now thickens every line and shard in four steps and fattens the facets a little, instead of turning them into stars. This is what the next task builds.',
  map: [['wave', 'the facets’ swell along the ribbon, and where the storm is thickest'], ['buzz', 'how many shards each fan opens (1–3 a side) and how far they fly'],
    ['mod', 'wave: the storm rides the swell; LFO: the whole ribbon bursts at Rate'], ['drive', 'line and shard weight in four steps (1.0 → 2.0 → 3.2 → 4.6 px at scale 1), facets up to 20 % fatter; the swell squares'],
    ['tone', 'dark: big grey shards; white: light grey; bright: small white'], ['floor', 'every fan keeps its first shard'],
    ['rate', 'the burst rate (Mod up); above ~9 Hz it holds the average'], ['filter', 'the swell rounds toward a sine as it closes from 100; the storm is untouched'],
    ['notes', 'lights from the head back; the head pops forward, springs back past rest once and settles (~2 frames); an outline flares'], ['chords', 'brighter, faster travel'], ['reduced', 'the storm frozen at its true size']],
  device: '93 nodes (72 shards, 6 crown, 12 facets, flare, head, core), 78 turned, 0 paths, 16 palette (4 greys × 4 weights). Same node and turn count as the live screen (≈ 25k cycles).',
  make() { return drawShardStorm; }});
</script>
