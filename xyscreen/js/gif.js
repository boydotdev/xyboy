// Minimal animated-GIF89a encoder for exact screen pixels: one global palette (the screen's own
// RGB565 colours when ≤ 256, else the 256 most common with nearest mapping), each frame cropped to
// the rectangle that changed, LZW per the spec. No dithering, so UI pixels stay exact.

export function encodeGif(frames, w, h, { delays, loop = 0, scale = 1 } = {}) {
  // frames: Uint8ClampedArray RGBA (w×h); delays: centiseconds per frame
  const counts = new Map();
  for (const f of frames) for (let i = 0; i < f.length; i += 16) {   // sample for palette
    const k = (f[i] << 16) | (f[i + 1] << 8) | f[i + 2]; counts.set(k, (counts.get(k) || 0) + 1);
  }
  // exact pass for small palettes
  const all = new Set();
  outer: for (const f of frames) for (let i = 0; i < f.length; i += 4) { all.add((f[i] << 16) | (f[i + 1] << 8) | f[i + 2]); if (all.size > 256) break outer; }
  const pal = all.size <= 256 ? [...all] : [...counts.entries()].sort((a, b) => b[1] - a[1]).slice(0, 256).map(e => e[0]);
  const index = new Map(pal.map((c, i) => [c, i]));
  const nearest = c => {
    let hit = index.get(c); if (hit !== undefined) return hit;
    let best = 0, bd = 1e9; const r = c >> 16, g = (c >> 8) & 255, b = c & 255;
    for (let i = 0; i < pal.length; i++) { const p = pal[i], d = (r - (p >> 16)) ** 2 + (g - ((p >> 8) & 255)) ** 2 + (b - (p & 255)) ** 2; if (d < bd) { bd = d; best = i; } }
    index.set(c, best); return best;
  };
  const bits = Math.max(1, Math.ceil(Math.log2(Math.max(2, pal.length))));
  const size = 1 << bits;
  const W = w * scale, H = h * scale;
  const out = new ByteOut();
  out.str('GIF89a'); out.u16(W); out.u16(H); out.byte(0xf0 | (bits - 1)); out.byte(0); out.byte(0);
  for (let i = 0; i < size; i++) { const c = pal[i] ?? 0; out.byte(c >> 16); out.byte((c >> 8) & 255); out.byte(c & 255); }
  out.bytes([0x21, 0xff, 11]); out.str('NETSCAPE2.0'); out.bytes([3, 1, loop & 255, loop >> 8, 0]);
  let prev = null;
  for (let f = 0; f < frames.length; f++) {
    const px = new Uint8Array(w * h), cur = frames[f];
    for (let i = 0, j = 0; i < px.length; i++, j += 4) px[i] = nearest((cur[j] << 16) | (cur[j + 1] << 8) | cur[j + 2]);
    let x0 = 0, y0 = 0, x1 = w - 1, y1 = h - 1;
    if (prev) {   // crop to the changed rectangle
      x0 = w; y0 = h; x1 = -1; y1 = -1;
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (px[y * w + x] !== prev[y * w + x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
      if (x1 < 0) { x0 = y0 = x1 = y1 = 0; }
    }
    prev = px;
    const rw = x1 - x0 + 1, rh = y1 - y0 + 1;
    out.bytes([0x21, 0xf9, 4, 0x04, delays[f] & 255, delays[f] >> 8, 0, 0]);   // dispose: leave in place
    out.byte(0x2c); out.u16(x0 * scale); out.u16(y0 * scale); out.u16(rw * scale); out.u16(rh * scale); out.byte(0);
    const sub = new Uint8Array(rw * scale * rh * scale);
    let o = 0;
    for (let y = 0; y < rh * scale; y++) { const row = (y0 + Math.floor(y / scale)) * w; for (let x = 0; x < rw * scale; x++) sub[o++] = px[row + x0 + Math.floor(x / scale)]; }
    lzw(sub, Math.max(2, bits), out);
  }
  out.byte(0x3b);
  return new Blob([out.done()], { type: 'image/gif' });
}

function lzw(data, minBits, out) {
  out.byte(minBits);
  const clear = 1 << minBits, eoi = clear + 1;
  let codeSize = minBits + 1, next = eoi + 1, dict = new Map();
  let cur = 0, curBits = 0; const block = [];
  const emit = code => {
    cur |= code << curBits; curBits += codeSize;
    while (curBits >= 8) { block.push(cur & 255); cur >>>= 8; curBits -= 8; if (block.length === 255) { out.byte(255); out.bytes(block); block.length = 0; } }
  };
  emit(clear);
  let prefix = data[0];
  for (let i = 1; i < data.length; i++) {
    const k = data[i], key = (prefix << 8) | k, hit = dict.get(key);
    if (hit !== undefined) { prefix = hit; continue; }
    emit(prefix);
    if (next < 4096) { dict.set(key, next++); if (next > (1 << codeSize) && codeSize < 12) codeSize++; }
    else { emit(clear); dict = new Map(); codeSize = minBits + 1; next = eoi + 1; }
    prefix = k;
  }
  emit(prefix); emit(eoi);
  if (curBits > 0) block.push(cur & 255);
  if (block.length) { out.byte(block.length); out.bytes(block); }
  out.byte(0);
}

class ByteOut {
  constructor() { this.buf = new Uint8Array(1 << 16); this.n = 0; }
  grow(k) { if (this.n + k > this.buf.length) { const b = new Uint8Array(Math.max(this.buf.length * 2, this.n + k)); b.set(this.buf); this.buf = b; } }
  byte(v) { this.grow(1); this.buf[this.n++] = v; }
  bytes(a) { this.grow(a.length); this.buf.set(a, this.n); this.n += a.length; }
  u16(v) { this.byte(v & 255); this.byte(v >> 8); }
  str(s) { for (const c of s) this.byte(c.charCodeAt(0)); }
  done() { return this.buf.slice(0, this.n); }
}
