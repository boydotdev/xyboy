// Audio scopes: triggered oscilloscope, log spectrum, and XY (L/R Lissajous). Drawn on a 2D canvas
// in the app's ink; scale-aware.
const INK = '#e9e7e1', DIM = '#3a3a3d', ACC = '#ff5b14';

export class Scope {
  constructor(canvas, audio) { this.c = canvas; this.g = canvas.getContext('2d'); this.audio = audio; this.mode = 'wave'; }
  fit() {
    const r = this.c.getBoundingClientRect(), d = devicePixelRatio || 1;
    const w = Math.round(r.width * d), h = Math.round(r.height * d);
    if (this.c.width !== w || this.c.height !== h) { this.c.width = w; this.c.height = h; }
  }
  draw() {
    this.fit();
    const { g, c } = this, W = c.width, H = c.height, d = devicePixelRatio || 1, a = this.audio;
    g.clearRect(0, 0, W, H);
    g.strokeStyle = DIM; g.lineWidth = d; g.beginPath(); g.moveTo(0, H / 2 + .5); g.lineTo(W, H / 2 + .5); g.stroke();
    if (!a.analyser || !a.source) {
      g.fillStyle = DIM; g.font = `${10 * d}px "Martian Mono", monospace`; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.fillText('NO AUDIO', W / 2, H / 2 - 10 * d); return;
    }
    if (this.mode === 'wave') this.wave(W, H, d);
    else if (this.mode === 'spectrum') this.spectrum(W, H, d);
    else this.xy(W, H, d);
  }
  wave(W, H, d) {
    const an = this.audio.analyser, buf = this._w ||= new Float32Array(an.fftSize), g = this.g;
    an.getFloatTimeDomainData(buf);
    let start = 0;  // rising zero-crossing trigger
    for (let i = 1; i < buf.length / 2; i++) if (buf[i - 1] < 0 && buf[i] >= 0) { start = i; break; }
    const n = Math.min(buf.length - start, 1024);
    g.strokeStyle = INK; g.lineWidth = 1.5 * d; g.lineJoin = 'round'; g.beginPath();
    for (let i = 0; i < n; i++) { const x = i / (n - 1) * W, y = H / 2 - buf[start + i] * H * 0.45; i ? g.lineTo(x, y) : g.moveTo(x, y); }
    g.stroke();
  }
  spectrum(W, H, d) {
    const an = this.audio.analyser, buf = this._s ||= new Float32Array(an.frequencyBinCount), g = this.g;
    an.getFloatFrequencyData(buf);
    const sr = this.audio.ctx.sampleRate, bars = Math.max(24, Math.floor(W / (5 * d)));
    const lo = Math.log(30), hi = Math.log(sr / 2);
    for (let b = 0; b < bars; b++) {
      const f0 = Math.exp(lo + (hi - lo) * b / bars), f1 = Math.exp(lo + (hi - lo) * (b + 1) / bars);
      const i0 = Math.floor(f0 / sr * 2 * buf.length), i1 = Math.max(i0 + 1, Math.floor(f1 / sr * 2 * buf.length));
      let m = -140; for (let i = i0; i < i1 && i < buf.length; i++) m = Math.max(m, buf[i]);
      const v = Math.max(0, Math.min(1, (m + 96) / 84)), x = b / bars * W, w = W / bars - 1.5 * d;
      g.fillStyle = v > 0.85 ? ACC : INK; g.fillRect(x, H - v * H, w, v * H);
    }
  }
  xy(W, H, d) {
    const l = this.audio.left, r = this.audio.right, g = this.g;
    const L = this._l ||= new Float32Array(l.fftSize), R = this._r ||= new Float32Array(r.fftSize);
    l.getFloatTimeDomainData(L); r.getFloatTimeDomainData(R);
    const s = Math.min(W, H) * 0.42;
    g.fillStyle = INK; g.globalAlpha = 0.7;
    for (let i = 0; i < L.length; i += 2) {   // mid/side rotation: mono is a vertical line
      const x = W / 2 + (R[i] - L[i]) * s * 0.7071, y = H / 2 - (L[i] + R[i]) * s * 0.7071;
      g.fillRect(x, y, 1.4 * d, 1.4 * d);
    }
    g.globalAlpha = 1;
  }
}
