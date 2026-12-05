// Native display frames for bin/motion-audit: runs a machine's real display() on the BF707 ISS
// through tools/perfdeep's build and session (the SDK's adapters' flags, separate translation
// units), over display streams in tools/screens' 84-byte record format, and writes per stream
// the frames file tools/screens/raster.py reads plus the cycles of every display() call.
// Sample machines draw with their main generated source ready, as perf-deep's display cases do.
//   node frames.mjs MACHINE_DIR STREAMS_DIR OUT_DIR
import fs from 'node:fs';
import path from 'node:path';
import { build, machineInfo } from '../../perfdeep/build.mjs';
import { Session } from '../../perfdeep/iss.mjs';
import { sampleSources } from '../../perfdeep/corpus.mjs';
import { prepareSource, restore, sliceAnalysis } from '../../perfdeep/run.mjs';

const [dir, streams, out] = process.argv.slice(2);
const m = machineInfo(path.resolve(dir));
if (!m.display) throw new Error(`${m.id} has no display`);
const b = build(m);
const S = new Session(b);
let snap = null, sample = null;
if (m.kind === 'sample') {
  const main = m.id === 'wavefile' ? 'serum-256' : 'bell';
  ({ snap } = prepareSource(S, main, sampleSources(m)[main]));
  if (!snap.analysis) throw new Error(`${m.id}: ${main} did not prepare`);
  sample = { analysis: Buffer.from(sliceAnalysis(snap)), name: main };
}
fs.mkdirSync(out, { recursive: true });
for (const f of fs.readdirSync(streams).filter((x) => x.endsWith('.stream')).sort()) {
  const stream = fs.readFileSync(path.join(streams, f));
  if (snap) restore(S, snap); else S.reset();
  const stateBytes = S.u32('pd_display_state_bytes'), frameBytes = S.u32('pd_frame_bytes');
  const state = S.alloc(Math.max(4, stateBytes)), input = S.alloc(80), frame = S.alloc(frameBytes);
  let sin = 0;
  if (sample) {
    sin = S.alloc(68);
    S.mem.write32(sin, 2); S.mem.write32(sin + 4, 1);
    S.mem.setBytes(sin + 8, sample.analysis); S.mem.write32(sin + 8, 0);
    S.mem.setBytes(sin + 36, Buffer.from(sample.name.slice(0, 31) + '\0'));
  }
  const chunks = [Buffer.from(new Uint32Array([frameBytes]).buffer)], cycles = [];
  for (let at = 0; at + 84 <= stream.length; at += 84) {
    const op = stream.readUInt32LE(at);
    S.mem.setBytes(input, stream.subarray(at + 4, at + 84));
    if (op === 0) { S.call('pd_display_reset', [state, frame], 'display'); continue; }
    cycles.push(S.call('pd_display', sample ? [state, input, sin, frame] : [state, input, frame], 'display'));
    const bytes = Buffer.from(S.mem.bytes(frame, frameBytes));
    S.call('pd_display_valid', [frame]);
    chunks.push(bytes, Buffer.from(new Uint32Array([S.r0 ? 1 : 0]).buffer));
  }
  const name = f.replace(/\.stream$/, '');
  fs.writeFileSync(path.join(out, `${name}.frames`), Buffer.concat(chunks));
  fs.writeFileSync(path.join(out, `${name}.cycles.json`), JSON.stringify(cycles));
}
