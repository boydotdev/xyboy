import fs from 'node:fs';
import crypto from 'node:crypto';
import { PresentationGate } from '../../xyscreen/js/presentation.js';
import { Cache } from '../perf/cachesim.mjs';
const [xyemu, work, vectorsFile, framesFile, legacyBudget] = process.argv.slice(2);
const { Cpu, SP, RETS } = await import(xyemu + '/cpu.mjs');
const { Memory } = await import(xyemu + '/memory.mjs');
const syms = new Map();
for (const l of fs.readFileSync(work + '/syms.txt', 'utf8').split('\n')) { const t = l.trim().split(/\s+/); if (t.length >= 4) syms.set(t[t.length - 1], parseInt(t[0], 16)); }
const W = 480, H = 224, FB = 0x8c000000, RING = 0x84286060, STOP = 0xfffffff0;
const mem = new Memory();
// The shared BF707 model: 16 KiB, 2-way, 32-byte data lines. Include service
// data in cache replacement, count framebuffer and other DDR fills separately.
// Cold per present; no memory latency is added to ideal-memory ISS cycles.
let fbBytes = 0, lineFills = 0, otherLineFills = 0, tracking = false;
let dataCache = new Cache(16384, 2);
// Instruction decoding must not be mistaken for a data read.
mem.fetch16 = mem.read16.bind(mem);
for (const [method, size] of [['read8', 1], ['read16', 2], ['read32', 4]]) {
  const original = mem[method].bind(mem);
  mem[method] = a => {
    const addr = a >>> 0, fb = addr >= FB && addr < FB + W * 512;
    if (tracking && addr >= 0x80000000 && addr < 0x90000000) {
      if (fb) fbBytes += size;
      if (dataCache.access(addr, false)) {
        if (fb) lineFills++; else otherLineFills++;
      }
    }
    return original(a);
  };
}
for (const method of ['write8', 'write16', 'write32']) {
  const original = mem[method].bind(mem);
  mem[method] = (a, v) => {
    const addr = a >>> 0;
    if (tracking && addr >= 0x80000000 && addr < 0x90000000) dataCache.access(addr, true, false);
    return original(a, v);
  };
}
const statsAddress = [...syms].find(([k]) => /statsE$/.test(k))?.[1];
if (!statsAddress) throw new Error('STATS state symbol missing');
const statsScan = () => mem.read32(statsAddress + 24);
mem.map('module', 0x8d44a000, 0x80000).u8.set(fs.readFileSync(work + '/mod.bin'), 0);
mem.map('harness', 0x11a00000, 0x80000);
mem.map('framebuffer', FB, W * 512);
mem.map('display', 0x08026000, 0x100);
mem.map('gui', 0x8400b800, 0x200);
mem.map('usb', 0x84015600, 0x100);
mem.map('ring', RING, 0x8030);
mem.write32(0x84015678, 1);                 // device mode
mem.write8(RING + 0x8028, 1);               // ring open
mem.write32(0x0802606c, FB);
const cpu = new Cpu(mem);
cpu.traps.set(STOP, () => { throw new Error('sentinel'); });
const ret = c => { c.pc = c.r[RETS]; };
// tools/perfdeep fingerprints per --frames file: every SysEx byte sent, and the decoded screen at
// every COMPLETE commit (what the browser may present).
let wireDigest = null, completeDigest = null;
let packets = 0, messages = 0, wireBytes = 0, tiles = [], complete = false, commits = 0;
let activeCase = 'vectors', activeFrame = 0;
// A frame's messages may span presents (open-xy mirror 4 stages whole frames): its bytes
// count until its FRAME, and COMPLETE is checked against the frame presented when its
// first message went out (the frame the device scanned).
let partial = [], screenBytes = 0, maxFrameBytes = 0, expectedFrame = null, openSeq = -1, scannedFrame = null;
const FRAME_BYTES = 32768;
const canvas = new Uint16Array(W * H);
let collisionTiles = new Set();
const tileDigest = (px, t) => {
  let h = 0x811c9dc5;
  const x0 = t % 30 * 16, y0 = Math.floor(t / 30) * 16;
  for (let x = x0; x < x0 + 16; x++) for (let y = y0; y < y0 + 16; y += 4) {
    const a = px[y * W + x] | (px[(y + 1) * W + x] << 16);
    const b = px[(y + 2) * W + x] | (px[(y + 3) * W + x] << 16);
    h = Math.imul((h ^ a) + b, 0x01000193);
  }
  return h >>> 0;
};
cpu.traps.set(0x8c0608c0, c => { c.r[0] = 1; ret(c); });                  // USB configured
cpu.traps.set(0x8d4d27b8, c => {                                            // stock enqueue
  const n = c.r[2], free = mem.read32(RING + 4) + 8192 - mem.read32(RING + 0x8024);
  if (n < free) { mem.write32(RING + 0x8024, mem.read32(RING + 0x8024) + n); packets += n; messages++;
    for (let i = 0; i < n; i++) {
      const p = mem.read32(c.r[1] + 4 * i), cin = p & 15, count = cin === 4 ? 3 : cin - 4;
      for (let j = 0; j < count; j++) partial.push((p >>> (8 + 8 * j)) & 255);
      if (cin !== 4) {
        if (partial.length > 1024 || partial.slice(3, -1).some(b => b > 127)) throw new Error('bad SysEx');
        wireBytes += partial.length;
        wireDigest?.update(Uint8Array.from(partial));
        if (partial[4] === 0x42 || partial[4] === 0x43) {
          screenBytes += partial.length;
          if (partial[5] !== openSeq) { openSeq = partial[5]; scannedFrame = expectedFrame; }
        }
        if (partial[4] === 0x42) {
          let at = 7;
          for (let t = 0; t < partial[6]; t++) {
            const tile = (partial[at] << 7) | partial[at + 1]; at += 2;
            tiles.push(tile);
            if (tile >= 420) throw new Error('invalid tile');
            const cache = new Uint16Array(64), x0 = tile % 30 * 16, y0 = Math.floor(tile / 30) * 16;
            let pixels = 0, prev = 0;
            const paint = c => {
              canvas[(y0 + pixels % 16) * W + x0 + Math.floor(pixels / 16)] = c; pixels++;
            };
            while (pixels < 256) {
              const op = partial[at++];
              if (op < 64) { prev = cache[op]; paint(prev); }
              else if (op < 124) {
                const n = op - 63;
                if (pixels + n > 256) throw new Error('run crosses tile');
                for (let k = 0; k < n; k++) paint(prev);
              } else {
                prev = ((op & 3) << 14) | (partial[at++] << 7) | partial[at++];
                cache[Math.imul(prev, 0x9e3779b1) >>> 26] = prev; paint(prev);
              }
            }
          }
        } else if (partial[4] === 0x43) {
          complete = !!(partial[12] & 1); commits++;
          if (complete) completeDigest?.update(new Uint8Array(canvas.buffer));
          maxFrameBytes = Math.max(maxFrameBytes, screenBytes);
          if (screenBytes > (legacyBudget === 'legacy' ? 16384 + 16 : FRAME_BYTES)) throw new Error(`frame exceeds its budget: ${screenBytes}`);
          screenBytes = 0; openSeq = -1;
          const expectedFrame = scannedFrame;
          if (complete && expectedFrame) {
            const mismatch = new Set();
            for (let i = 0; i < W * H; i++) if (canvas[i] !== expectedFrame[i]) {
              mismatch.add(Math.floor(i / W / 16) * 30 + Math.floor(i % W / 16));
            }
            for (const t of mismatch) {
              if (tileDigest(canvas, t) !== tileDigest(expectedFrame, t)) {
                throw new Error(`${activeCase} f${activeFrame}: COMPLETE left tile ${t} pending`);
              }
              collisionTiles.add(t); // existing digest collision; rotating refresh heals it
            }
          }
        }
        partial = [];
      }
    } }
  ret(c);
});
for (const a of [0x8c0b6e94, 0x8c0b6e6c, 0x8c0b7000, 0x8d575f46]) cpu.traps.set(a, ret);
const top = 0x11a80000 - 64;
const call = (addr, args = []) => { const r = cpu.r; r[SP] = (top - 4 * Math.max(0, args.length - 3) - 12) & ~3;
  for (let i = 3; i < args.length; i++) mem.write32(r[SP] + 12 + 4 * (i - 3), args[i]);
  for (let i = 0; i < 3; i++) r[i] = args[i] ?? 0; r[RETS] = STOP; cpu.pc = addr >>> 0;
  const c0 = cpu.cycles; cpu.run(STOP); return cpu.cycles - c0; };
const present = syms.get('sdk_mirror_present'), sysex = syms.get('sdk_mirror_sysex');
let clock = 0x10000000;
const tick = (cycles) => { clock = (clock + cycles) >>> 0; cpu.writeCycles(clock); };
const host = (hex) => { const b = Buffer.from(hex, 'hex'); for (let i = 0; i < b.length; i++) mem.write8(0x11a00000 + i, b[i]); return call(sysex, [0x11a01000, 0x11a00000, b.length, 0, 0, 0]); };
const load = (px) => { expectedFrame = px; for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) mem.write16(FB + ((W - 1 - x) * 256 + y) * 2, px[y * W + x]); };
const drain = () => mem.write32(RING + 4, mem.read32(RING + 0x8024));
const frame60 = 6660000;                     // 400 MHz / 60.06 Hz
const run = (px) => {
  if (px) load(px);
  tick(frame60); packets = messages = wireBytes = commits = fbBytes = lineFills = otherLineFills = maxFrameBytes = 0;
  tiles = []; complete = false; dataCache = new Cache(16384, 2); collisionTiles = new Set();
  const scan0 = statsScan();
  tracking = true;
  const c = call(present);
  tracking = false;
  const scan1 = statsScan(), scan = scan1 >= scan0 ? scan1 - scan0 : scan1;
  drain();
  return {c, scan, packets, messages, bytes: wireBytes, tiles: [...tiles], complete, commits, collisions: collisionTiles.size, fbBytes, maxFrameBytes, lineBytes: lineFills * 32, otherLineBytes: otherLineFills * 32};
};
const v = JSON.parse(fs.readFileSync(vectorsFile, 'utf8'));
const decode = (b64) => Array.from(new Uint16Array(Uint8Array.from(Buffer.from(b64, 'base64')).buffer));
const maul45 = decode(v.frames.maul45), maul46 = decode(v.frames.maul46);
let s = 2675; const noise = Array.from({length: W * H}, () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s & 0xffff; });
const solid = (c) => new Array(W * H).fill(c);
const report = (name, r, note = '') => console.log(`${name.padEnd(44)} ${String(r.c).padStart(8)} cycles ${(r.c / 400).toFixed(0).padStart(5)} us ${(r.c / frame60 * 100).toFixed(1).padStart(5)}% of a 60 Hz frame ${String(r.messages).padStart(3)} msgs ${String(r.packets).padStart(5)} pkts ${r.scan} scan ${r.bytes} B ${r.fbBytes} FB-load B ${r.lineBytes} line B ${note}`);
const keepalive = () => host(v.host_commands.keepalive);
// The next frame the rate limit lets through (30 fps: every other 60 Hz present).
const next = (px) => { let r = run(px); while (r.c < 2000) r = run(null); return r; };
// Frames until every changed tile is out; returns the first, the worst and the count.
const change = (px) => {
  keepalive();
  const first = next(px); let worst = first, frames = 1;
  for (let r = next(null); r.messages; r = next(null)) { frames++; if (r.c > worst.c) worst = r; }
  keepalive();
  return {first, worst, frames};
};
const settle = () => { keepalive(); for (let i = 0; i < 12; i++) run(null); keepalive(); };
report('idle: option built in, no host', run(maul45));
host(v.host_commands['start 30 fps']);
let k = change(maul45);
report('keyframe, Maul (START), first frame', k.first, `(${k.frames} frames to complete)`);
report('rate-limited present (30 of 60 Hz)', run(null));
settle();
report('static screen: scan only', next(null));
mem.write32(RING + 0x8024, mem.read32(RING + 4) + 6000);
tick(frame60);
report('busy ring: no work should reach DDR', run(maul46));
settle(); change(maul45);
settle();
k = change(maul46);
report('knob turn, Maul 45 -> 46 (typical)', k.first, `(${k.frames} frame)`);
settle(); change(solid(0x0000)); settle();
k = change(solid(0xf800));
report('full redraw, black -> red (all tiles)', k.worst, `(${k.frames} frames)`);
settle();
k = change(maul45);
report('full redraw, red -> Maul (worst real screen)', k.worst, `(${k.frames} frames)`);
settle();
k = change(noise);
report('full redraw, noise (768-byte tiles)', k.worst, `(${k.frames} frames)`);
if (framesFile) {
  const files = fs.statSync(framesFile).isDirectory()
    ? fs.readdirSync(framesFile).filter(f => f.endsWith('.565')).sort().map(f => framesFile + '/' + f) : [framesFile];
  for (const file of files) {
    const raw = fs.readFileSync(file), n = raw.length / (W * H * 2);
    if (!Number.isInteger(n) || n < 6) throw new Error('need >=6 complete 480x224 RGB565 LE frames');
    // App requests 60 fps. Default START (30 fps) remains covered by vectors above.
    host('f07d5801023cf7');
    // START drops any frame still staged from the previous file (mirror.cpp: seq and staging
    // reset) without its FRAME, so its bytes are not this stream's (#2709).
    screenBytes = 0; openSeq = -1;
    wireDigest = crypto.createHash('sha256'); completeDigest = crypto.createHash('sha256');
    const costs = [];
    let shown = 0, steadyShown = 0;
    const presentation = new PresentationGate();
    for (let f = 0; f < n; f++) {
      const px = new Uint16Array(raw.buffer, raw.byteOffset + f * W * H * 2, W * H);
      activeCase = file; activeFrame = f;
      const r = run(px);
      if (f % 30 === 0) keepalive();
      if (f < 6) continue; // exclude warm-up/keyframe
      costs.push(r);
      if (r.commits) {
        if (presentation.accept(r.complete, f / 60.06 * 1000)) {
          shown++; if (f >= n - 60) steadyShown++;
        }
      }
    }
    const avg = k => Math.round(costs.reduce((a, r) => a + r[k], 0) / costs.length);
    const ordered = costs.map(r => r.c).sort((a, b) => a - b), seconds = costs.length / 60.06;
    console.log(JSON.stringify({case: file.split('/').pop(), presents: costs.length,
      cycles: avg('c'), scan: avg('scan'), encode: avg('c') - avg('scan'),
      p95: ordered[Math.floor(ordered.length * .95)], max: ordered.at(-1), bytes: avg('bytes'),
      fb_load_bytes: avg('fbBytes'), estimated_ddr_bytes: avg('lineBytes'),
      other_ddr_read_bytes: avg('otherLineBytes'), max_frame_bytes: Math.max(...costs.map(r => r.maxFrameBytes)),
      sent_fps: costs.reduce((a, r) => a + r.commits, 0) / seconds,
      complete_fps: costs.filter(r => r.commits && r.complete).length / seconds,
      exact_complete_fps: costs.filter(r => r.commits && r.complete && !r.collisions).length / seconds,
      collision_tile_events: costs.reduce((a, r) => a + r.collisions, 0), browser_fps: shown / seconds,
      browser_last_second_fps: steadyShown / (Math.min(60, n - 6) / 60.06),
      wire_sha256: wireDigest.digest('hex').slice(0, 24), complete_sha256: completeDigest.digest('hex').slice(0, 24)}));
    wireDigest = completeDigest = null;
  }
}
