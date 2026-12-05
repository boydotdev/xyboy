// Stock OS 1.2.0 audio-path entry points (from benchmark-one 0x8d57b8f0 and the audio block handler 0x11a0232c).
export const CTRL = 0x84c70fac, PARAMS = 0x84eb3bc8;
export const F = {
  audioInit: 0x8d4fef14, synthInit: 0x8d506184, postInit1: 0x8d5bec7c, postInit2: 0x8d5122fc, fxInit: 0x8d5063bc,
  setEngine: 0x8d50e0c4,   // (ctrl, track, type, 0, 1)
  setParam: 0x8d518188,    // (params, track, index, value)
  setMode: 0x8d50e552,     // (ctrl, track, setup, flag)
  noteOn: 0x8d50e19c,      // (ctrl, track, note, velocity, 1, 0)
  noteOff: 0x8d50e2e4,     // (ctrl, track, note, 1)
  render: 0x8d50fc40,      // (ctrl, bufA[128], bufB[128])
};
export const TESTS = [[18,'prism',9,0x40000000],[32,'simple',10,0x40000000],[19,'hardsync',16,0x40000000],[20,'dissolve',17,0x40000000],
  [22,'axis',19,0x40000000],[6,'organ',19,0x40000000],[7,'epiano',19,0x40000000],[31,'wavetable',19,0x40000000],[13,'chord',10,0x5999999a]];
// Stock benchmark-one's track setup, verbatim.
export function setupTrack(m, track, [engine, , setup, parameter]) {
  m.call(F.setEngine, [CTRL, track, engine, 0, 1]);
  for (let i = 0; i < 4; i++) m.call(F.setParam, [PARAMS, track, i, 0x40000000]);
  for (const [i, v] of [[8, 0], [9, 0x26666666], [10, 0xccccccd], [11, 0x60000000], [15, 0x7fffffff], [41, 0x7fffffff], [39, 0x40000000], [40, parameter], [38, 0x40000000], [52, 0x40000000]])
    m.call(F.setParam, [PARAMS, track, i, v]);
  if (setup < 19) {
    for (const [i, v] of [[16, 0x33333333], [17, 0x26666666], [18, 0], [19, 0]]) m.call(F.setParam, [PARAMS, track, i, v]);
    m.call(F.setMode, [CTRL, track, setup, 1]);
  } else m.call(F.setMode, [CTRL, track, 9, 0]);
}

// The audio role's init order (main init 0x8c0baa8c): audio engine, synths, effects, then two finishing calls.
// The first is whatever the image's main init calls at 0x8c0bac10: stock's audio engine init, or a
// build option's hook that runs before it (the perf pack, docs/perf-pack.md) and then continues there.
export const AUDIO_INIT_CALL = 0x8c0bac10;
export function audioInitTarget(m) {
  const w = [0, 2, 4, 6].map((k) => m.bus.read16(AUDIO_INIT_CALL + k));
  if (w[0] !== 0xde00 || w[3] !== 0) throw new Error('main init: expected CALL.A at 0x8c0bac10');
  return ((w[1] << 16) | w[2]) >>> 0;
}
export function initAudio(m, { post = true } = {}) {
  m.call(audioInitTarget(m)); m.call(F.synthInit); m.call(F.fxInit);
  if (post) { m.call(F.postInit1); m.call(F.postInit2); }
}
