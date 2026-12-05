import { boot } from './harness.mjs';
import { F, CTRL, initAudio } from './stock.mjs';
import { busy } from './scene.mjs';
import { writeWav } from './wav.mjs';
const m = boot(); initAudio(m, { post: false });
busy(m, { voices: 4 });
const A = 0x080f0000, B = 0x080f0200;
const N = 350, out = new Int32Array(N * 128);
for (let b = 0; b < N; b++) { if (b === 240) { for (let t = 0; t < 8; t++) for (const n of [48 + t, 52 + t, 55 + t, 59 + t]) m.call(F.noteOff, [CTRL, t, n, 1]); } m.bus.bytes(A, 512).fill(0); m.call(F.render, [CTRL, A, B]); for (let i = 0; i < 128; i++) out[b * 128 + i] = m.bus.read32(A + 4 * i) | 0; }
writeWav('/tmp/p2638/busy-8track.wav', out);
console.log('wrote busy-8track.wav', (N * 128 / 2 / 44100).toFixed(2), 's');
