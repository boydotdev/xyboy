// xyscreen protocol v1 (xyboy docs/xyscreen/protocol.md), a line-for-line port of the reference
// tools/xyscreen/xyscreen.py. tests/vectors.test.mjs proves it against docs/xyscreen/vectors.json.
// Pure functions over typed arrays, no DOM: node, the app and the simulator all use this file.

export const WIDTH = 480, HEIGHT = 224, TILE = 16;
export const TILES_X = WIDTH / TILE, TILES_Y = HEIGHT / TILE, TILE_COUNT = TILES_X * TILES_Y;  // 30 × 14 = 420
export const VISIBLE = [0, 2, 480, 220];         // reference default; hosts crop by HELLO_REPLY
export const MAX_MESSAGE = 1024, MAX_TILES_PER_MESSAGE = 127, RUN_MAX = 60;
export const HEADER = [0xf0, 0x7d, 0x58, 0x01];
export const PROTOCOL = 1, FORMAT_RGB565 = 1, MAX_FPS = 60;
export const HELLO = 0x01, START = 0x02, STOP = 0x03, KEEPALIVE = 0x04, KEYFRAME = 0x05, KEY = 0x06, KNOB = 0x07;
export const HELLO_REPLY = 0x41, TILES = 0x42, FRAME = 0x43, STOPPED = 0x44, STATS = 0x45;
// STATS fields in order, with their width in bits (protocol "Device cost"); scan/work/budget in 400 MHz cycles.
export const STATS_FIELDS = [['window_ms', 14], ['presents', 14], ['scans', 14], ['frames', 14], ['tiles', 14], ['bytes', 28],
  ['scan_avg', 28], ['scan_max', 28], ['work_avg', 28], ['work_max', 28], ['ring_min', 14], ['budget', 28]];
export const CYCLES_PER_MS = 400000, BUDGET_STEP_MS = 0.25;
export const STOP_HOST = 0, STOP_TIMEOUT = 1, STOP_DISCONNECT = 2;
export const CAP_FRAMES = 1, CAP_KEYS = 2, CAP_KNOBS = 4, FLAG_COMPLETE = 1;
export const FRAME_BUDGET = 16384;               // bytes of SysEx per frame (device rule)

export const tileHash = c => Math.imul(c, 0x9e3779b1) >>> 26;

/** The 256 pixels of tile t, column-major (x outer, y inner), from a row-major frame. */
export function tilePixels(frame, t, out = new Uint16Array(256)) {
  const x0 = (t % TILES_X) * TILE, y0 = Math.floor(t / TILES_X) * TILE;
  let i = 0;
  for (let x = 0; x < TILE; x++) for (let y = 0; y < TILE; y++) out[i++] = frame[(y0 + y) * WIDTH + x0 + x];
  return out;
}

/** Canonical tile coder. Appends ops to `out` (a plain array) and returns it. */
export function encodeTile(px, out = []) {
  const cache = new Uint16Array(64);
  let prev = 0, run = 0;
  for (let i = 0; i < 256; i++) {
    const c = px[i];
    if (c === prev) { if (++run === RUN_MAX) { out.push(0x40 + run - 1); run = 0; } continue; }
    if (run) { out.push(0x40 + run - 1); run = 0; }
    const h = tileHash(c);
    if (cache[h] === c) out.push(h);
    else { out.push(0x7c | (c >> 14), (c >> 7) & 0x7f, c & 0x7f); cache[h] = c; }
    prev = c;
  }
  if (run) out.push(0x40 + run - 1);
  return out;
}

/** Decode one tile's ops from data[at]; paints into `px` (256, column-major). Returns next offset. */
export function decodeTile(data, at, px = new Uint16Array(256), end = data.length) {
  const cache = new Uint16Array(64);
  let prev = 0, n = 0;
  while (n < 256) {
    if (at >= end) throw new Error('tile data ends early');
    const b = data[at];
    if (b < 0x40) { prev = cache[b]; px[n++] = prev; at += 1; }
    else if (b < 0x7c) {
      const k = b - 0x3f;
      if (n + k > 256) throw new Error('run crosses the tile end');
      px.fill(prev, n, n + k); n += k; at += 1;
    } else if (b < 0x80) {
      if (at + 2 >= end) throw new Error('raw colour ends early');
      const b1 = data[at + 1], b2 = data[at + 2];
      if (b1 > 0x7f || b2 > 0x7f) throw new Error('8-bit byte in tile data');
      prev = ((b & 3) << 14) | (b1 << 7) | b2; cache[tileHash(prev)] = prev; px[n++] = prev; at += 3;
    } else throw new Error('8-bit byte in tile data');
  }
  return at;
}

const u14 = v => [(v >> 7) & 0x7f, v & 0x7f];
const u28 = v => [(v >> 21) & 0x7f, (v >> 14) & 0x7f, (v >> 7) & 0x7f, v & 0x7f];

export function message(kind, body = []) {
  const m = new Uint8Array(body.length + 6);
  m.set(HEADER); m[4] = kind; m.set(body, 5); m[m.length - 1] = 0xf7;
  return m;
}

/** Messages for one frame: TILES packing `tiles` in order, then FRAME (reference encode_frame). */
export function encodeFrame(frame, tiles, seq, timeMs, dropped = 0, complete = true) {
  const out = [], px = new Uint16Array(256);
  let records = [], size = 8;
  const flush = () => {
    if (records.length) {
      const body = [seq & 0x7f, records.length];
      for (const r of records) for (const b of r) body.push(b);
      out.push(message(TILES, body));
    }
    records = []; size = 8;
  };
  for (const t of tiles) {
    const record = encodeTile(tilePixels(frame, t, px), u14(t));
    if (size + record.length > MAX_MESSAGE || records.length === MAX_TILES_PER_MESSAGE) flush();
    records.push(record); size += record.length;
  }
  flush();
  out.push(message(FRAME, [seq & 0x7f, ...u14(tiles.length), ...u28((timeMs & 0xfffffff) >>> 0),
    complete ? FLAG_COMPLETE : 0, ...u14(Math.min(dropped, 0x3fff))]));
  return out;
}

export function tileEqual(a, b, t) {
  const x0 = (t % TILES_X) * TILE, y0 = Math.floor(t / TILES_X) * TILE;
  for (let y = y0; y < y0 + TILE; y++) for (let x = x0, o = y * WIDTH; x < x0 + TILE; x++) if (a[o + x] !== b[o + x]) return false;
  return true;
}
export function changedTiles(previous, frame) {
  const out = [];
  for (let t = 0; t < TILE_COUNT; t++) if (!previous || !tileEqual(previous, frame, t)) out.push(t);
  return out;
}

export function helloReply(build, streaming = false, caps = CAP_FRAMES | CAP_KEYS | CAP_KNOBS, visible = VISIBLE) {
  const text = [...build].map(c => c.charCodeAt(0) & 0x7f);
  return message(HELLO_REPLY, [PROTOCOL, ...u14(caps), ...u14(WIDTH), ...u14(HEIGHT), ...visible.flatMap(u14),
    TILE, FORMAT_RGB565, MAX_FPS, ...u14(MAX_MESSAGE), streaming ? 1 : 0, text.length, ...text]);
}
export const stopped = reason => message(STOPPED, [reason]);
export function stats(f = {}) {
  return message(STATS, STATS_FIELDS.flatMap(([k, bits]) => (bits === 14 ? u14 : u28)(f[k] || 0)));
}

/** Host → device. */
export const host = {
  hello: () => message(HELLO), stop: () => message(STOP),
  /** budgetMs: the device's encode time per sent frame, in 0.25 ms steps (0 / omitted = its default, 2 ms). */
  start: (maxFps = 0, budgetMs = 0) => message(START, budgetMs ? [maxFps & 0x7f, Math.min(127, Math.round(budgetMs / BUDGET_STEP_MS))] : [maxFps & 0x7f]),
  keepalive: () => message(KEEPALIVE), keyframe: () => message(KEYFRAME),
  key: (code, down) => message(KEY, [code & 0x7f, down ? 1 : 0]),
  knob: (encoder, delta) => message(KNOB, [encoder & 3, Math.max(-64, Math.min(63, delta)) & 0x7f]),
};

export const isOurs = m => m.length >= 6 && m[0] === 0xf0 && m[1] === 0x7d && m[2] === 0x58;

/** Decode any v1 message into an object (reference parse). Throws on anything malformed. */
export function parse(msg) {
  if (msg.length < 6 || HEADER.some((b, i) => msg[i] !== b) || msg[msg.length - 1] !== 0xf7) throw new Error('not an xyscreen v1 message');
  const kind = msg[4], body = msg.subarray(5, msg.length - 1);
  for (const b of body) if (b > 0x7f) throw new Error('8-bit byte in body');
  const g14 = i => (body[i] << 7) | body[i + 1];
  switch (kind) {
    case TILES: {
      const seq = body[0], n = body[1], tiles = [];
      let at = 2;
      for (let k = 0; k < n; k++) {
        const t = g14(at);
        if (t >= TILE_COUNT) throw new Error('tile index out of range');
        const px = new Uint16Array(256);
        at = decodeTile(body, at + 2, px);
        tiles.push([t, px]);
      }
      if (at !== body.length) throw new Error('trailing bytes after tiles');
      return { type: 'tiles', seq, tiles };
    }
    case FRAME: return { type: 'frame', seq: body[0], tiles: g14(1),
      time_ms: ((body[3] << 21) | (body[4] << 14) | (body[5] << 7) | body[6]) >>> 0,
      complete: !!(body[7] & FLAG_COMPLETE), dropped: g14(8) };
    case HELLO_REPLY: {
      const n = body[21];
      return { type: 'hello_reply', protocol: body[0], caps: g14(1), width: g14(3), height: g14(5),
        visible: [g14(7), g14(9), g14(11), g14(13)], tile: body[15], format: body[16], max_fps: body[17],
        max_message: g14(18), streaming: !!body[20], build: String.fromCharCode(...body.subarray(22, 22 + n)) };
    }
    case STOPPED: return { type: 'stopped', reason: body[0] };
    case STATS: {
      const out = { type: 'stats' }; let at = 0;
      for (const [k, bits] of STATS_FIELDS) {
        out[k] = bits === 14 ? g14(at) : ((body[at] << 21) | (body[at + 1] << 14) | (body[at + 2] << 7) | body[at + 3]) >>> 0;
        at += bits / 7;
      }
      if (at !== body.length) throw new Error('STATS length');
      return out;
    }
    case HELLO: case START: case STOP: case KEEPALIVE: case KEYFRAME:
      return { type: { 1: 'hello', 2: 'start', 3: 'stop', 4: 'keepalive', 5: 'keyframe' }[kind], args: [...body] };
    case KEY: return { type: 'key', code: body[0], down: !!body[1] };
    case KNOB: return { type: 'knob', encoder: body[0], delta: body[1] & 0x40 ? body[1] - 128 : body[1] };
  }
  throw new Error('unknown message type 0x' + kind.toString(16));
}

/** Paint a TILES message's tiles into a row-major frame. */
export function paint(frame, tiles) {
  for (const [t, px] of tiles) {
    const x0 = (t % TILES_X) * TILE, y0 = Math.floor(t / TILES_X) * TILE;
    for (let i = 0; i < 256; i++) frame[(y0 + (i & 15)) * WIDTH + x0 + (i >> 4)] = px[i];
  }
}

/** Host side. Paints TILES into a back buffer, presents at FRAME, and asks for a keyframe
 *  (`onResync(reason)`) on a seq gap, a short frame or a malformed message. */
export class Decoder {
  constructor() {
    this.back = new Uint16Array(WIDTH * HEIGHT); this.front = new Uint16Array(WIDTH * HEIGHT);
    this.onFrame = () => {}; this.onResync = () => {}; this.onHello = () => {}; this.onStopped = () => {}; this.onStats = () => {};
    this.reset();
  }
  reset() { this.lastSeq = -1; this.got = 0; this.gotSeq = -1; this.bytes = 0; this.expectAll(); }
  /** Damaged until every tile has arrived again (a keyframe may span several frames). */
  expectAll() { this.fresh = new Uint8Array(TILE_COUNT); this.missing = TILE_COUNT; this.damaged = true; }
  /** Feed one MIDI message; returns false if it isn't xyscreen. */
  push(msg) {
    if (!isOurs(msg)) return false;
    if (msg[3] !== PROTOCOL) return true;               // another version: ignore
    this.bytes += msg.length;
    let m;
    try { m = parse(msg); } catch (e) {
      // A torn TILES message damages only its own tiles, but we can't trust which: resync.
      this.expectAll(); this.onResync('malformed: ' + e.message); return true;
    }
    if (m.type === 'tiles') {
      if (m.seq !== this.gotSeq) { this.gotSeq = m.seq; this.got = 0; }
      paint(this.back, m.tiles); this.got += m.tiles.length;
      if (this.missing) for (const [t] of m.tiles) if (!this.fresh[t]) { this.fresh[t] = 1; this.missing--; }
    } else if (m.type === 'frame') {
      const got = m.seq === this.gotSeq ? this.got : 0;
      const gap = this.lastSeq >= 0 && m.seq !== ((this.lastSeq + 1) & 0x7f);
      const short = got < m.tiles;
      this.lastSeq = m.seq; this.got = 0; this.gotSeq = -1;
      if (gap || short) { this.expectAll(); this.onResync(gap ? 'sequence gap' : 'lost tiles'); }
      else if (!this.missing) this.damaged = false;
      this.front.set(this.back);
      const bytes = this.bytes; this.bytes = 0;
      this.onFrame({ ...m, bytes, damaged: this.damaged });
    } else if (m.type === 'hello_reply') this.onHello(m);
    else if (m.type === 'stopped') { this.reset(); this.onStopped(m.reason); }
    else if (m.type === 'stats') this.onStats(m);
    return true;
  }
}

/** Device side, the firmware's rules (protocol.md "Rate control"): sends only tiles changed since
 *  last *queued*, keeps unqueued tiles pending, heals one tile per frame in rotation, a heartbeat
 *  FRAME per second when idle, ≤ FRAME_BUDGET per frame, and never waits on a busy link. */
export class Mirror {
  constructor() {
    this.sent = new Uint16Array(WIDTH * HEIGHT); this.pending = new Uint8Array(TILE_COUNT);
    this.since = new Uint32Array(TILE_COUNT); this.n = 0;   // frame each tile became pending
    this.seq = 0; this.rot = 0; this.dropped = 0; this.lastSend = -1e9; this.streaming = false;
  }
  start() { this.streaming = true; this.seq = 0; this.keyframe(); this.lastSend = -1e9; }
  stop() { this.streaming = false; }
  keyframe() { for (let t = 0; t < TILE_COUNT; t++) if (!this.pending[t]) { this.pending[t] = 1; this.since[t] = this.n; } }
  /** Oldest pending tile's age in frames (starvation check). */
  maxPendingAge() { let a = 0; for (let t = 0; t < TILE_COUNT; t++) if (this.pending[t]) a = Math.max(a, this.n - this.since[t]); return a; }
  /** A presented frame. `room(bytes)` says whether the link can take a message now.
   *  Returns the messages queued (possibly none). */
  frame(fb, nowMs, room) {
    this.n++;
    for (let t = 0; t < TILE_COUNT; t++) if (!this.pending[t] && !tileEqual(fb, this.sent, t)) { this.pending[t] = 1; this.since[t] = this.n; }
    // Oldest first (then index): under the per-frame budget a busy region must not starve the rest.
    const list = [];
    for (let t = 0; t < TILE_COUNT; t++) if (this.pending[t]) list.push(t);
    list.sort((a, b) => this.since[a] - this.since[b] || a - b);
    if (!list.length && nowMs - this.lastSend < 1000) return [];
    if (list.length) { const heal = this.rot; this.rot = (this.rot + 1) % TILE_COUNT; if (!this.pending[heal]) list.push(heal); }
    // Fit the per-frame budget: encode greedily, keep what doesn't fit pending.
    let take = list.length, msgs, size;
    for (;;) {
      msgs = encodeFrame(fb, list.slice(0, take), this.seq, nowMs, this.dropped, take === list.length);
      size = msgs.reduce((n, m) => n + m.length, 0);
      if (size <= FRAME_BUDGET || take === 0) break;
      take = Math.max(0, Math.floor(take * FRAME_BUDGET / size) - 1);
    }
    if (!room(size)) { this.dropped = Math.min(0x3fff, this.dropped + 1); return []; }
    for (const t of list.slice(0, take)) {
      this.pending[t] = 0;
      const x0 = (t % TILES_X) * TILE, y0 = Math.floor(t / TILES_X) * TILE;
      for (let y = y0; y < y0 + TILE; y++) this.sent.set(fb.subarray(y * WIDTH + x0, y * WIDTH + x0 + TILE), y * WIDTH + x0);
    }
    this.seq = (this.seq + 1) & 0x7f; this.dropped = 0; this.lastSend = nowMs;
    return msgs;
  }
}

// ---------- pixel helpers ----------
export const rgb565 = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
/** RGBA8 image (w×h) → rows oy.. of a device framebuffer. */
export function fromRGBA(rgba, fb, w = WIDTH, h = 220, oy = 2) {
  for (let y = 0; y < h; y++) {
    let s = y * w * 4; const o = (y + oy) * WIDTH;
    for (let x = 0; x < w; x++, s += 4) fb[o + x] = ((rgba[s] >> 3) << 11) | ((rgba[s + 1] >> 2) << 5) | (rgba[s + 2] >> 3);
  }
  return fb;
}
