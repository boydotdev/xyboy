// Real ABI-2 preview proof: decode, prepare, draw and play every supplied WAV.
// OPEN_XY_SDK=... node preview.mjs PREVIEW_DIR PRIVATE_OUT_DIR table.wav ...
import fs from 'node:fs';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
const [preview, out, ...files] = process.argv.slice(2), sdk = process.env.OPEN_XY_SDK;
const {PreviewEngine} = await import(pathToFileURL(sdk + '/sdk/browser/engine.mjs'));
const {PreviewDisplay} = await import(pathToFileURL(sdk + '/sdk/browser/display.mjs'));
const {decodeWav} = await import(pathToFileURL(sdk + '/sdk/browser/wav.mjs'));
const {shownControls} = await import(pathToFileURL(sdk + '/sdk/browser/controls.mjs'));
const module = await WebAssembly.compile(fs.readFileSync(preview + '/engine.wasm'));
const q = v => Math.round(v * 0x7fffffff), p = [0.15, 0.5, 0, 0, 0, 0.4, 0.5, 0].map(q);
fs.mkdirSync(out, {recursive:true});
const results = [], tour = [], failures = [];
// Quiet in the middle at A4? Then its first frame at A2 must sound: a table whose later
// frames decay (a pluck) or whose energy lies above harmonic 31 (Chord, C Morph: the
// A4 mip level keeps 31) is quiet there by design, not broken.
const audible = (s) => {
  const engine = new PreviewEngine(module, 44100, p.map((v, i) => i === 1 ? 0 : v)), block = new Float32Array(128);
  engine.loadSample(s.pcm, s.rate, s.channels);
  for (let steps = 0; engine.sampleStatus() === 1 && steps < 1000; ++steps) engine.render(block);
  engine.noteOn(45);
  let energy = 0;
  for (let i = 0; i < 345; ++i) { engine.render(block); for (const v of block) energy += v * v; }
  return Math.sqrt(energy / (345 * 128));
};
for (const file of files) try {
  const s = decodeWav(new Uint8Array(fs.readFileSync(file))), name = path.basename(file);
  const display = new PreviewDisplay(module);
  if (display.loadSample(s.pcm, s.rate, s.channels, name) !== 2) throw Error(name + ': display declined');
  const frame = display.tick(shownControls(p, [0,1,2,3]), 17, 1, 0, false, {held_notes:1,note_off_serial:0});
  fs.writeFileSync(out + '/' + name + '.frame', Buffer.from(frame.buffer, frame.byteOffset, frame.byteLength));
  const engine = new PreviewEngine(module, 44100, p), block = new Float32Array(128);
  engine.loadSample(s.pcm, s.rate, s.channels);
  let steps = 0;
  while (engine.sampleStatus() === 1 && steps++ < 1000) engine.render(block);
  if (engine.sampleStatus() !== 2) throw Error(name + ': audio declined');
  engine.noteOn(69);
  const blocks = [];
  for (let i = 0; i < 345; ++i) { engine.render(block); blocks.push(Float32Array.from(block)); }
  const audio = new Float32Array(blocks.length * 128);
  blocks.forEach((b,i) => audio.set(b,i*128));
  let energy = 0, peak = 0;
  for (const v of audio) { energy += v*v; peak=Math.max(peak,Math.abs(v)); }
  const rms = Math.sqrt(energy/audio.length);
  const low = rms > 0.0001 ? null : audible(s);
  if (!((rms > 0.0001 || low > 0.0001) && peak <= 1)) throw Error(name + ': missing/unbounded audio');
  fs.writeFileSync(out + '/' + name + '.f32', Buffer.from(audio.buffer));
  tour.push(audio);
  results.push({file:name, status:'ready', prepareRenderSteps:steps, rms, peak, firstFrameA2rms: low});
} catch (error) { failures.push(error.message); }
const unsupported = new PreviewDisplay(module);
if (unsupported.loadSample(new Int16Array(3001), 44100, 1, 'bad.wav') !== 3) throw Error('unsupported file accepted');
const empty = new PreviewDisplay(module);
const initial = empty.api.opxy_sample_status(); if (initial !== 0) throw Error('empty status');
fs.writeFileSync(out + '/proof.json', JSON.stringify({files:results,failures,empty:initial,unsupported:3},null,2));
const count = tour.reduce((n,a)=>n+a.length+4410,0), wav = Buffer.alloc(44+2*count);
wav.write('RIFF'); wav.writeUInt32LE(wav.length-8,4); wav.write('WAVEfmt ',8); wav.writeUInt32LE(16,16);
wav.writeUInt16LE(1,20);wav.writeUInt16LE(1,22);wav.writeUInt32LE(44100,24);wav.writeUInt32LE(88200,28);
wav.writeUInt16LE(2,32);wav.writeUInt16LE(16,34);wav.write('data',36);wav.writeUInt32LE(count*2,40);
let at=44; for(const a of tour) { for(const v of a) { wav.writeInt16LE(Math.round(Math.max(-1,Math.min(1,v*8))*32767),at);at+=2; } at+=8820; }
fs.writeFileSync(out + '/tables-A4.wav',wav);
console.log(JSON.stringify(results,null,2));
if (failures.length) { console.error(failures.join('\n')); process.exit(1); }
