// Busy-project scene for the stock render path: 8 synth tracks, chords, filters, both FX sends.
import { F, CTRL, PARAMS, TESTS, setupTrack } from './stock.mjs';
export const BUSY_ENGINES = [0, 6, 5, 4, 3, 2, 1, 0]; // TESTS indices: prism epiano organ axis dissolve hardsync simple prism (wavetable/chord need storage content)
export function busy(m, { voices = 4, sends = true, fx = [5, 0], tracks = 8 } = {}) {
  for (let t = 0; t < tracks; t++) {
    setupTrack(m, t, TESTS[BUSY_ENGINES[t]]);
    for (const [i, v] of [[23, 0x7fffffff], [57, 0x40000000], [56, 0x40000000], [55, 0x40000000]]) m.call(F.setParam, [PARAMS, t, i, v]);
    if (sends) { m.call(F.setParam, [PARAMS, t, 20, 0x30000000]); m.call(F.setParam, [PARAMS, t, 21, 0x30000000]); }
  }
  for (let t = 0; t < 16; t++) m.bus.write32(CTRL + 0x48 + 4 * t, 0x7fffffff);
  if (fx) { m.call(F.setEngine, [CTRL, 14, fx[0], 0, 1]); m.call(F.setEngine, [CTRL, 15, fx[1], 0, 1]);
    for (const t of [14, 15]) for (const [i, v] of [[0, 0x40000000], [1, 0x40000000], [2, 0x40000000], [3, 0x40000000], [23, 0x7fffffff]]) m.call(F.setParam, [PARAMS, t, i, v]); }
  const chord = [0, 4, 7, 11, 14, 17];
  for (let t = 0; t < tracks; t++) for (let v = 0; v < voices; v++) m.call(F.noteOn, [CTRL, t, 48 + t + chord[v], 110, 1, 0]);
}
