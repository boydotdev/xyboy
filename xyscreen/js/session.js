// Frame-stream sessions: record every message the OP-XY sends (screen SysEx and MIDI notes/CCs)
// with its arrival time into a small .xysession file, and replay one through a fake MIDIAccess,
// so a session can be shared and replayed with the exact pixels and notes.
//
// File: "XYSESSION1\n" + one JSON line {app, started, visible, build, messages} + "\n", then
// records: u32 LE time (0.1 ms since start) · u16 LE length · the message bytes.
import * as P from './proto.js';

const MAGIC = 'XYSESSION1\n';

export class SessionRecorder {
  constructor(link) { this.link = link; this.chunks = []; this.on = false; }
  start() {
    this.t0 = performance.now(); this.chunks = []; this.count = 0; this.bytes = 0; this.on = true;
    // Start from a full picture: the current screen as one keyframe that continues the live seq,
    // so the next real FRAME follows without a gap.
    const d = this.link.decoder;
    if (d.lastSeq >= 0) for (const m of P.encodeFrame(d.front, [...Array(P.TILE_COUNT).keys()], d.lastSeq & 0x7f, 0)) this._add(m, this.t0);
    this.tap = (data, t) => this._add(data, t);
    this.link.taps.add(this.tap);
  }
  _add(data, t) {
    const rec = new Uint8Array(6 + data.length), dv = new DataView(rec.buffer);
    dv.setUint32(0, Math.max(0, Math.round((t - this.t0) * 10)), true); dv.setUint16(4, data.length, true); rec.set(data, 6);
    this.chunks.push(rec); this.count++; this.bytes += rec.length;
  }
  stop() {
    this.on = false; this.link.taps.delete(this.tap);
    const meta = { app: 'xyscreen', started: new Date(Date.now() - (performance.now() - this.t0)).toISOString(),
      visible: this.link.hello?.visible ?? P.VISIBLE, build: this.link.hello?.build ?? '', messages: this.count,
      duration_ms: Math.round(performance.now() - this.t0) };
    return new Blob([MAGIC, JSON.stringify(meta) + '\n', ...this.chunks], { type: 'application/x-xyscreen-session' });
  }
}

export async function readSession(blob) {
  const buf = new Uint8Array(await blob.arrayBuffer());
  const head = new TextDecoder().decode(buf.subarray(0, 11));
  if (head !== MAGIC) throw new Error('not an xyscreen session file');
  const nl = buf.indexOf(10, 11), meta = JSON.parse(new TextDecoder().decode(buf.subarray(11, nl)));
  const recs = []; const dv = new DataView(buf.buffer, buf.byteOffset);
  for (let i = nl + 1; i + 6 <= buf.length;) {
    const t = dv.getUint32(i, true) / 10, n = dv.getUint16(i + 4, true);
    recs.push([t, buf.slice(i + 6, i + 6 + n)]); i += 6 + n;
  }
  return { meta, recs };
}

/** MIDIAccess look-alike that plays a session. Controls: play(), pause(), seek(ms), speed, loop. */
export class ReplayAccess extends EventTarget {
  constructor(session) {
    super();
    this.session = session; this.sysexEnabled = true; this.speed = 1; this.loop = true;
    const port = this.port = new EventTarget();
    Object.assign(port, { id: 'xyreplay', name: 'xyscreen replay', manufacturer: 'xyscreen', state: 'connected', connection: 'open', type: 'input', open: async () => port, close: async () => port });
    this.inputs = new Map([[port.id, port]]); this.outputs = new Map();
    this.i = 0; this.pos = 0; this.playing = false;
    this.duration = session.recs.length ? session.recs.at(-1)[0] : 0;
  }
  play() { if (this.playing) return; this.playing = true; this.wall = performance.now(); this.base = this.pos; this._loop(); }
  pause() { this.playing = false; cancelAnimationFrame(this.raf); clearTimeout(this.to); }
  stop() { this.pause(); }
  seek(ms) {
    // Re-feed from the start up to ms (cheap: sessions are small) so the picture is right.
    const was = this.playing; this.pause();
    this.i = 0; this.pos = 0;
    this.dispatchEvent(new Event('rewind'));
    while (this.i < this.session.recs.length && this.session.recs[this.i][0] <= ms) this._emit(this.session.recs[this.i++][1]);
    this.pos = ms;
    if (was) this.play();
  }
  _emit(data) { const e = new Event('midimessage'); e.data = data; this.port.dispatchEvent(e); }
  _loop() {
    if (!this.playing) return;
    this.pos = this.base + (performance.now() - this.wall) * this.speed;
    const recs = this.session.recs;
    while (this.i < recs.length && recs[this.i][0] <= this.pos) this._emit(recs[this.i++][1]);
    this.dispatchEvent(new Event('progress'));
    if (this.i >= recs.length) {
      if (!this.loop) { this.playing = false; this.dispatchEvent(new Event('ended')); return; }
      this.dispatchEvent(new Event('rewind'));
      this.i = 0; this.pos = 0; this.base = 0; this.wall = performance.now();
    }
    this.to = setTimeout(() => this._loop(), 4);
  }
}
