// ADI BF70x boot stream (os.ldr) reader: the same block format upstream's tooling/formats.py reads.
// Each block is a 16-byte header {code, target, count, argument} plus payload (none for FILL).
import { readFileSync } from 'node:fs';

export const BFLAG = { FILL: 0x100, QUICKBOOT: 0x200, CALLBACK: 0x400, INIT: 0x800, IGNORE: 0x1000, INDIRECT: 0x2000, FIRST: 0x4000, FINAL: 0x8000 };

export function readLdr(path) {
  const data = readFileSync(path);
  const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
  const blocks = [];
  let offset = 0, entry = null;
  while (offset < data.length) {
    if (offset + 16 > data.length) throw new Error(`LDR: truncated header at 0x${offset.toString(16)}`);
    const code = dv.getUint32(offset, true), target = dv.getUint32(offset + 4, true);
    const count = dv.getUint32(offset + 8, true), argument = dv.getUint32(offset + 12, true);
    let x = 0;
    for (let i = 0; i < 16; i++) x ^= data[offset + i];
    if (code >>> 24 !== 0xad || x !== 0) throw new Error(`LDR: bad header/checksum at 0x${offset.toString(16)}`);
    const fill = !!(code & BFLAG.FILL);
    const payload = fill ? null : data.subarray(offset + 16, offset + 16 + count);
    blocks.push({ offset, code, target, count, argument, fill, payload });
    if (code & BFLAG.FIRST) entry = target;
    offset += 16 + (fill ? 0 : count);
    if (code & BFLAG.FINAL) break;
  }
  return { blocks, entry };
}

// Copy every non-IGNORE block into memory; returns {entry, loaded bytes, init blocks}.
export function loadLdr(bus, path) {
  const { blocks, entry } = readLdr(path);
  let bytes = 0;
  const init = [];
  for (const b of blocks) {
    if (b.code & BFLAG.IGNORE || b.count === 0) continue;
    if (b.code & BFLAG.INIT) init.push(b);
    if (b.fill) {
      const v = b.argument >>> 0;
      let a = 0;
      for (; a + 4 <= b.count; a += 4) bus.write32(b.target + a, v);
      for (; a < b.count; a++) bus.write8(b.target + a, (v >>> (8 * (a & 3))) & 0xff);
    } else bus.setBytes(b.target, b.payload);
    bytes += b.count;
  }
  return { entry, bytes, blocks: blocks.length, init };
}
