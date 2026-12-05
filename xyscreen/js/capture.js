// Capture: one-click screen + audio video (WebM or MP4, optional faceplate overlay and background),
// exact PNG screenshots (1× or upscaled nearest) and GIF clips of the exact pixels.
import { visibleRGBA } from './display.js';
import { encodeGif } from './gif.js';
import { SCREEN, FACE } from './controls.js';

export function download(blob, name) {
  const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name;
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 30000);
}
export const stamp = () => new Date().toISOString().replace(/[:T]/g, '-').slice(0, 19);

/** Exact pixels → PNG at an integer scale. */
export async function screenshot(fb, vis, scale = 1, order = 'rgb') {
  const [, , w, h] = vis, src = new OffscreenCanvas(w, h);
  src.getContext('2d').putImageData(new ImageData(visibleRGBA(fb, vis, undefined, order), w, h), 0, 0);
  const out = new OffscreenCanvas(w * scale, h * scale), g = out.getContext('2d');
  g.imageSmoothingEnabled = false; g.drawImage(src, 0, 0, w * scale, h * scale);
  return out.convertToBlob({ type: 'image/png' });
}

/** Collect exact frames for a GIF while running; stop() → Blob. */
export class GifClip {
  constructor(vis, { fps = 30, maxSeconds = 10, scale = 1, order = 'rgb' } = {}) { Object.assign(this, { vis, fps, maxSeconds, scale, order }); this.frames = []; this.times = []; this.last = -1e9; }
  offer(fb, now) {
    if (now - this.last < 1000 / this.fps - 1) return true;
    this.last = now; this.frames.push(visibleRGBA(fb, this.vis, undefined, this.order)); this.times.push(now);
    return this.times.length < this.fps * this.maxSeconds;
  }
  async stop() {
    const n = this.frames.length; if (!n) return null;
    const delays = this.times.map((t, i) => Math.max(2, Math.round(((this.times[i + 1] ?? t + 1000 / this.fps) - t) / 10)));
    await new Promise(r => setTimeout(r));
    return encodeGif(this.frames, this.vis[2], this.vis[3], { delays, scale: this.scale });
  }
}

export function videoFormats() {
  const want = { mp4: ['video/mp4;codecs=avc1.640028,mp4a.40.2', 'video/mp4;codecs=avc1,mp4a', 'video/mp4'],
                 webm: ['video/webm;codecs=vp9,opus', 'video/webm;codecs=vp8,opus', 'video/webm'] };
  const out = {};
  for (const [k, list] of Object.entries(want)) out[k] = list.find(t => typeof MediaRecorder !== 'undefined' && MediaRecorder.isTypeSupported(t)) || null;
  return out;
}

/** Composes background + screen (+ notes overlay) (+ faceplate) on a canvas and records it with
 *  the OP-XY audio. `getScene()` supplies the live pieces each frame. */
export class VideoRecorder {
  constructor({ glCanvas, audio, getScene }) { Object.assign(this, { glCanvas, audio, getScene }); this.on = false; }
  async start({ format = 'webm', faceplate = false, background = true, height = 1080, faceSvg = '' }) {
    const types = videoFormats(), mime = types[format] || types.webm || types.mp4;
    if (!mime) throw new Error('this browser cannot record video');
    this.ext = mime.startsWith('video/mp4') ? 'mp4' : 'webm';
    const aspect = faceplate ? FACE.w / FACE.h : 16 / 9;
    const c = this.canvas = document.createElement('canvas');
    c.height = height; c.width = Math.round(height * aspect / 2) * 2;
    this.g = c.getContext('2d'); this.opts = { faceplate, background };
    if (faceplate && faceSvg) {
      this.face = new Image(); this.face.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(faceSvg);
      await this.face.decode().catch(() => { this.face = null; });
    }
    const stream = c.captureStream(60);
    const a = this.audio.recordDest?.stream.getAudioTracks()[0];
    if (a && this.audio.source) stream.addTrack(a);
    this.chunks = [];
    this.rec = new MediaRecorder(stream, { mimeType: mime, videoBitsPerSecond: 12e6, audioBitsPerSecond: 256e3 });
    this.rec.ondataavailable = e => e.data.size && this.chunks.push(e.data);
    this.rec.start(1000); this.on = true; this.t0 = performance.now();
    const loop = () => { if (!this.on) return; this.compose(); this.raf = requestAnimationFrame(loop); };
    loop();
  }
  compose() {
    const { g, canvas: c } = this, s = this.getScene();
    g.fillStyle = s.bgColor || '#0b0b0c'; g.fillRect(0, 0, c.width, c.height);
    if (this.opts.background) for (const src of s.sources) {
      const el = src.el, w = el.videoWidth || el.naturalWidth, h = el.videoHeight || el.naturalHeight;
      if (!w) continue;
      const k = Math.max(c.width / w, c.height / h) * (s.fx?.bgScale || 1);
      g.save(); g.globalAlpha = src.opacity; g.filter = [s.fx?.bgFilter, src.invert ? 'invert(1)' : ''].join(' ').trim() || 'none';
      g.drawImage(el, (c.width - w * k) / 2, (c.height - h * k) / 2, w * k, h * k); g.restore();
    }
    let box;
    if (this.opts.faceplate && this.face) {
      const k = Math.min(c.width / FACE.w, c.height / FACE.h);
      const ox = (c.width - FACE.w * k) / 2, oy = (c.height - FACE.h * k) / 2;
      g.drawImage(this.face, ox, oy, FACE.w * k, FACE.h * k);
      box = { x: ox + SCREEN.x * k, y: oy + SCREEN.y * k, w: SCREEN.w * k, h: SCREEN.h * k };
    } else {
      const k = Math.min(c.width * 0.86 / this.glCanvas.width, c.height * 0.86 / this.glCanvas.height);
      const w = this.glCanvas.width * k, h = this.glCanvas.height * k;
      box = { x: (c.width - w) / 2, y: (c.height - h) / 2, w, h };
    }
    g.save(); g.imageSmoothingEnabled = false; g.filter = s.fx?.filter || 'none';
    g.drawImage(this.glCanvas, box.x, box.y, box.w, box.h); g.restore();
    s.drawOverlay?.(g, box);
  }
  async stop() {
    this.on = false; cancelAnimationFrame(this.raf);
    await new Promise(r => { this.rec.onstop = r; this.rec.stop(); });
    return new Blob(this.chunks, { type: this.rec.mimeType });
  }
}
