// Bit-exact check of js/proto.js against the shared vectors (docs/xyscreen/vectors.json):
// every tile's ops, every frame case's messages (encode) and its painted result (decode),
// every host command and device message. Run: node xyscreen/tests/vectors.test.mjs
import fs from 'node:fs';
import crypto from 'node:crypto';
import * as P from '../js/proto.js';

const path = new URL('../../docs/xyscreen/vectors.json', import.meta.url);
const v = JSON.parse(fs.readFileSync(path, 'utf8'));
const hex = u8 => Buffer.from(u8).toString('hex');
const unhex = s => Uint8Array.from(Buffer.from(s, 'hex'));
let checks = 0, fails = 0;
const ok = (cond, what) => { checks++; if (!cond) { fails++; console.error('FAIL', what); } };

function xorshift(seed) {
  const px = new Uint16Array(P.WIDTH * P.HEIGHT); let s = seed >>> 0;
  for (let i = 0; i < px.length; i++) { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; px[i] = s & 0xffff; }
  return px;
}
const frames = {};
for (const [k, b] of Object.entries(v.frames)) {
  const buf = Buffer.from(b, 'base64');
  ok(crypto.createHash('sha256').update(buf).digest('hex') === v.frame_sha256[k], `frame ${k} sha256`);
  frames[k] = new Uint16Array(buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.length));
}
for (const t of v.tiles) {
  const b = unhex(t.pixels), px = new Uint16Array(b.buffer.slice(0));
  ok(hex(P.encodeTile(px)) === t.encoded, `tile encode ${t.name}`);
  const got = new Uint16Array(256), enc = unhex(t.encoded), end = P.decodeTile(enc, 0, got);
  ok(end === enc.length && got.every((c, i) => c === px[i]), `tile decode ${t.name}`);
}
for (const c of v.frames_cases) {
  const frame = typeof c.frame === 'object' ? xorshift(c.frame.xorshift32) : frames[c.frame];
  const msgs = P.encodeFrame(frame, c.tiles, c.seq, c.time_ms, c.dropped, c.complete);
  ok(msgs.length === c.messages.length && msgs.every((m, i) => hex(m) === c.messages[i]), `frame encode ${c.name}`);
  ok(JSON.stringify(P.changedTiles(c.previous ? frames[c.previous] : null, frame)) === JSON.stringify(c.tiles) || !c.complete,
     `changed tiles ${c.name}`);
  // Decode through the host Decoder, starting from the previous frame.
  const d = new P.Decoder();
  if (c.previous) d.back.set(frames[c.previous]);
  d.lastSeq = (c.seq - 1) & 0x7f;
  let shown = null, resync = null;
  d.onFrame = f => { shown = f; }; d.onResync = r => { resync = r; };
  for (const m of c.messages) d.push(unhex(m));
  ok(shown && shown.seq === c.seq && shown.tiles === c.tiles.length && shown.time_ms === c.time_ms &&
     shown.dropped === Math.min(c.dropped, 0x3fff) && shown.complete === c.complete && !resync, `frame decode ${c.name}`);
  const a = new Uint16Array(256), b = new Uint16Array(256);
  ok(c.tiles.every(t => { P.tilePixels(d.front, t, a); P.tilePixels(frame, t, b); return a.every((x, i) => x === b[i]); }), `frame pixels ${c.name}`);
  if (c.complete) ok(d.front.every((x, i) => x === frame[i]), `frame complete ${c.name}`);
}
const cmd = {
  'hello': P.host.hello(), 'start 30 fps': P.host.start(30), 'start default': P.host.start(0), 'start 30 fps, budget 4 ms': P.host.start(30, 4), 'stop': P.host.stop(),
  'keepalive': P.host.keepalive(), 'keyframe': P.host.keyframe(), 'key 10 down': P.host.key(10, true),
  'key 10 up': P.host.key(10, false), 'knob 0 -3': P.host.knob(0, -3), 'knob 3 +5': P.host.knob(3, 5),
  'knob 1 -64': P.host.knob(1, -64), 'knob 2 +63': P.host.knob(2, 63),
};
for (const [k, h] of Object.entries(v.host_commands)) {
  ok(cmd[k] && hex(cmd[k]) === h, `host ${k}`);
  const p = P.parse(unhex(h));
  if (k.startsWith('knob')) ok(p.delta === +k.split(' ')[2], `knob delta ${k}`);
}
const dev = { 'hello_reply idle': P.helloReply('open-xy mirror 4', false), 'hello_reply streaming': P.helloReply('open-xy mirror 4', true),
  'stopped host': P.stopped(0), 'stopped timeout': P.stopped(1), 'stopped disconnect': P.stopped(2),
  'stats': P.stats({ window_ms: 1000, presents: 60, scans: 30, frames: 30, tiles: 517, bytes: 104857, scan_avg: 700000,
    scan_max: 1234567, work_avg: 1100000, work_max: 3400000, ring_min: 6100, budget: 800000 }),
  'stats saturated': P.stats({ window_ms: 0x3fff, presents: 0x3fff, bytes: 0x0fffffff, work_max: 0x0fffffff }) };
for (const [k, h] of Object.entries(v.device_messages)) {
  ok(dev[k] && hex(dev[k]) === h, `device ${k}`);
  const p = P.parse(unhex(h));
  if (k === 'stats') ok(p.type === 'stats' && p.scan_max === 1234567 && p.ring_min === 6100 && p.budget === 800000, 'stats parse');
  if (k.startsWith('hello')) ok(p.build === 'open-xy mirror 4' && p.visible.join() === '0,2,480,220' && p.streaming === k.endsWith('streaming'), `hello parse ${k}`);
}
// Loss: dropping one TILES message of the keyframe must trigger a resync, never a silent bad frame.
{
  const c = v.frames_cases[0], d = new P.Decoder(); let r = null, f = null;
  d.onResync = x => { r = x; }; d.onFrame = x => { f = x; };
  c.messages.forEach((m, i) => i !== 3 && d.push(unhex(m)));
  ok(r === 'lost tiles' && f.damaged, 'lost TILES → resync');
}
console.log(`${checks - fails}/${checks} vector checks passed`);
process.exit(fails ? 1 : 0);
