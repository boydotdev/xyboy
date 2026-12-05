import { writeFileSync } from 'node:fs';
export function writeWav(path, frames, rate = 44100) { // frames: Int32Array interleaved stereo
  const n = frames.length / 2, buf = Buffer.alloc(44 + n * 4);
  buf.write('RIFF', 0); buf.writeUInt32LE(36 + n * 4, 4); buf.write('WAVEfmt ', 8); buf.writeUInt32LE(16, 16);
  buf.writeUInt16LE(1, 20); buf.writeUInt16LE(2, 22); buf.writeUInt32LE(rate, 24); buf.writeUInt32LE(rate * 4, 28);
  buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34); buf.write('data', 36); buf.writeUInt32LE(n * 4, 40);
  for (let i = 0; i < frames.length; i++) buf.writeInt16LE(frames[i] >> 16, 44 + 2 * i);
  writeFileSync(path, buf);
}
