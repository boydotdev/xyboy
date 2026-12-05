// Backgrounds (image, video file, camera, screen capture) and audio-reactive effects, ported from
// Will's M8WebDisplay fork (~/code/m8-share/M8WebDisplay js/main.js; MIT, James Deery + fork).
// Same envelope (smoothed RMS + decaying peak → glitch level) and the same ten effects.

export const FX = [
  { key: 'shake', label: 'shake', group: 'screen' }, { key: 'skew', label: 'skew', group: 'screen' },
  { key: 'zoom', label: 'zoom pulse', group: 'screen' }, { key: 'hue', label: 'hue shift', group: 'screen' },
  { key: 'invert', label: 'invert flash', group: 'screen' }, { key: 'scan', label: 'scanlines', group: 'screen' },
  { key: 'bgBright', label: 'bg pulse', group: 'background' }, { key: 'bgBlur', label: 'bg blur', group: 'background' },
  { key: 'bgZoom', label: 'bg zoom', group: 'background' }, { key: 'bgSat', label: 'bg saturate', group: 'background' },
];

export class Backgrounds {
  constructor(layer, screenEl, scanEl, audio, settings) {
    Object.assign(this, { layer, screenEl, scanEl, audio, settings });
    this.sources = []; this.smooth = 0; this.peak = 0; this.lastHit = 0;
  }
  get fx() { return this.settings.fx; }
  async add(type, file) {
    let el, stream = null, label = type;
    if (type === 'camera' || type === 'screen') {
      stream = type === 'camera' ? await navigator.mediaDevices.getUserMedia({ video: true, audio: false })
                                 : await navigator.mediaDevices.getDisplayMedia({ video: true, audio: false });
      el = document.createElement('video'); el.srcObject = stream; label = stream.getVideoTracks()[0]?.label || type;
    } else if (type === 'video') {
      el = document.createElement('video'); el.src = URL.createObjectURL(file); label = file.name;
    } else {
      el = document.createElement('img'); el.src = URL.createObjectURL(file); label = file.name;
    }
    if (el.tagName === 'VIDEO') Object.assign(el, { loop: true, muted: true, playsInline: true, autoplay: true }), el.play().catch(() => {});
    const wrap = document.createElement('div'); wrap.className = 'bg-src'; wrap.append(el);
    this.layer.append(wrap);
    const src = { id: crypto.randomUUID(), type, label, el, wrap, stream, opacity: 1, invert: false };
    this.sources.push(src);
    stream?.getVideoTracks()[0]?.addEventListener('ended', () => this.remove(src.id));
    return src;
  }
  remove(id) {
    const i = this.sources.findIndex(s => s.id === id); if (i < 0) return;
    const [s] = this.sources.splice(i, 1);
    s.stream?.getTracks().forEach(t => t.stop()); s.wrap.remove();
    if (s.el.src?.startsWith('blob:')) URL.revokeObjectURL(s.el.src);
  }
  set(id, k, v) { const s = this.sources.find(x => x.id === id); if (s) { s[k] = v; s.wrap.style.opacity = s.opacity; } }
  /** One animation frame of the reactive effects (call from rAF). */
  frame(now) {
    const fx = this.fx, rms = this.audio.rms();
    this.smooth = this.smooth * 0.7 + rms * 0.3;
    this.peak = rms > this.peak ? rms * 0.6 + this.peak * 0.4 : this.peak * 0.92;
    const glitch = Math.max(0, (Math.min(this.peak * 2.5, 1) - 0.4) / 0.6);
    const t = [], f = [];
    const shake = fx.shake / 100, skew = fx.skew / 100, zoom = fx.zoom / 100;
    if (shake > 0 && glitch > 0 && Math.random() < glitch * 0.6) t.push(`translate(${(Math.random() - 0.5) * glitch * shake * 12}px, ${(Math.random() - 0.5) * glitch * shake * 6}px)`);
    if (skew > 0 && glitch > 0 && Math.random() < glitch * 0.5) t.push(`skewX(${(Math.random() - 0.5) * glitch * skew * 4}deg)`);
    if (zoom > 0) t.push(`scale(${1 + this.smooth * zoom * 0.3})`);
    if (fx.hue > 0) f.push(`hue-rotate(${this.smooth * fx.hue / 100 * 360}deg)`);
    if (fx.invert > 0 && glitch > 0.3) {
      if (rms > this.peak * 0.8 && now - this.lastHit > 100) this.lastHit = now;
      if (now - this.lastHit < 60 * fx.invert / 100) f.push('invert(1)');
    }
    this.screenEl.style.transform = t.join(' ');
    this.screenEl.style.filter = f.join(' ');
    this.scanEl.style.opacity = fx.scan > 0 ? fx.scan / 100 * 0.5 : 0;
    const bf = [];
    if (fx.bgBright > 0) bf.push(`brightness(${0.6 + this.smooth * fx.bgBright / 100 * 2})`);
    if (fx.bgBlur > 0) bf.push(`blur(${(1 - Math.min(this.smooth * 4, 1)) * fx.bgBlur / 100 * 8}px)`);
    if (fx.bgSat > 0) bf.push(`saturate(${0.5 + this.smooth * fx.bgSat / 100 * 4})`);
    const bs = fx.bgZoom > 0 ? `scale(${1 + this.smooth * fx.bgZoom / 100 * 0.4})` : '';
    for (const s of this.sources) {
      s.wrap.style.filter = [...bf, s.invert ? 'invert(1)' : ''].join(' ');
      s.el.style.transform = bs;
    }
    return { rms, smooth: this.smooth, glitch, transform: t.join(' '), filter: f.join(' '), bgFilter: bf.join(' '), bgScale: 1 + (fx.bgZoom > 0 ? this.smooth * fx.bgZoom / 100 * 0.4 : 0) };
  }
}
