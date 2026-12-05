import { boot, hex } from './harness.mjs';
import { F, CTRL, PARAMS, TESTS, setupTrack, initAudio } from './stock.mjs';
import { createHash } from 'node:crypto';
// Deterministic per-engine render fingerprint: each stock synth, C4, 120 blocks incl. release.
const A = 0x080f0000, B = 0x080f0200;
for (let ti = 0; ti < 7; ti++) {
  const m = boot(); initAudio(m, { post: false });
  setupTrack(m, 0, TESTS[ti]);
  m.call(F.setParam, [PARAMS, 0, 23, 0x7fffffff]);
  for (let t = 0; t < 16; t++) m.bus.write32(CTRL + 0x48 + 4 * t, 0x7fffffff);
  m.call(F.noteOn, [CTRL, 0, 60, 127, 1, 0]);
  const h = createHash('sha256');
  for (let b = 0; b < 120; b++) { if (b === 80) m.call(F.noteOff, [CTRL, 0, 60, 1]); m.bus.bytes(A, 512).fill(0); m.call(F.render, [CTRL, A, B]); h.update(Buffer.from(m.bus.bytes(A, 512))); }
  console.log(TESTS[ti][1].padEnd(10), h.digest('hex').slice(0, 32));
}
