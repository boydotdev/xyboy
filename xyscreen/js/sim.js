// Simulated OP-XY: a fake MIDIAccess whose "device" draws stock-UI-like pages and real machine
// frames (tools/screens renders, sim/clips), encodes them with the protocol encoder and streams
// SysEx exactly like the firmware will: nothing until START, drop a frame when the link is
// busy, stop after 3 s of host silence. It also answers keys/knobs, sends MIDI notes/CCs and
// renders its own audio, so every app feature works with no hardware.
import * as P from './proto.js';
import { controls, noteName } from './controls.js';

const FPS = 60.06;
const LINK_BYTES_PER_S = 2.4e6;   // usable USB-HS MIDI bulk budget the sim enforces
const TRACKS = ['maul', 'wavestack', 'reese', 'hoover', 'patchboy', 'drum', 'sampler', 'prism'];
const TRACK_COLS = ['#ff5b14', '#4aa3ff', '#d9d9d4', '#ffd23f', '#43d17a', '#d9d9d4', '#4aa3ff', '#ff5b14'];
const PARAM_COLS = ['#5d5d62', '#9a9a9f', '#cfcfd2', '#ffffff'];

class Port extends EventTarget {
  constructor(type, dev) {
    super();
    Object.assign(this, { type, id: `xysim-${type}`, name: 'OP-XY (simulated)', manufacturer: 'teenage engineering',
      version: 'sim', state: 'connected', connection: 'closed', onmidimessage: null, onstatechange: null });
    this.dev = dev;
  }
  open() { this.connection = 'open'; return Promise.resolve(this); }
  close() { this.connection = 'closed'; return Promise.resolve(this); }
  send(data) { if (this.type === 'output') this.dev.receive(Uint8Array.from(data)); }
  _emit(data) {   // USB delivers asynchronously, in order
    (this.q ||= []).push(data);
    if (this.q.length === 1) queueMicrotask(() => { const q = this.q; this.q = []; for (const d of q) this._deliver(d); });
  }
  _deliver(data) {
    if (this.state !== 'connected') return;
    if (this.connection !== 'open') this.connection = 'open';
    const e = new Event('midimessage'); e.data = data; e.receivedTime = performance.now();
    Object.defineProperty(e, 'timeStamp', { value: performance.now() });
    this.onmidimessage?.(e); this.dispatchEvent(e);
  }
}

/** MIDIAccess look-alike. `sim.unplug()` / `sim.plug()` exercise auto-reconnect. */
export class SimAccess extends EventTarget {
  constructor(opts = {}) {
    super();
    this.sysexEnabled = true; this.onstatechange = null;
    this.device = new SimDevice(this, opts);
    this.input = new Port('input', this.device); this.output = new Port('output', this.device);
    this.inputs = new Map([[this.input.id, this.input]]); this.outputs = new Map([[this.output.id, this.output]]);
  }
  _state(port) { const e = new Event('statechange'); e.port = port; this.onstatechange?.(e); this.dispatchEvent(e); }
  unplug() {
    this.device.power(false);
    for (const p of [this.input, this.output]) { p.state = 'disconnected'; p.connection = 'closed'; this.inputs.delete(p.id); this.outputs.delete(p.id); }
    this._state(this.input); this._state(this.output);
  }
  plug() {
    for (const p of [this.input, this.output]) p.state = 'connected';
    this.inputs.set(this.input.id, this.input); this.outputs.set(this.output.id, this.output);
    this.device.power(true);
    this._state(this.input); this._state(this.output);
  }
}

class SimDevice {
  constructor(access, { clipBase = 'sim/clips/', loss = 0, fw = 'xyscreen-sim 1' } = {}) {
    Object.assign(this, { access, clipBase, loss, fw });
    this.fb = new Uint16Array(P.WIDTH * P.HEIGHT); this.mirror = new P.Mirror();
    this.maxFps = 30; this.lastHost = 0; this.on = true; this.lastPresent = -1e9;
    this.canvas = new OffscreenCanvas(P.WIDTH, 220); this.g = this.canvas.getContext('2d', { willReadFrequently: true });
    this.track = 0; this.page = 'machine'; this.params = TRACKS.map(() => [0.5, 0.35, 0.7, 0.2]);
    this.tempo = 120; this.playing = false; this.recording = false; this.shift = false; this.oct = 0;
    this.stepsOn = TRACKS.map((_, t) => Array.from({ length: 16 }, (_, i) => (t === 0 ? i % 4 === 0 : t === 1 ? i % 8 === 4 : t === 2 ? [2, 7, 10, 14].includes(i) : false)));
    this.mixer = TRACKS.map((_, i) => 0.75 - i * 0.05);
    this.held = new Set(); this.touched = -1; this.touchAt = 0; this.pressed = new Set();
    this.clips = {}; this.clipFrames = {}; this.t0 = performance.now(); this.step = -1;
    this.budget = 0; this.lastTick = performance.now(); this.stats = { sent: 0, dropped: 0, bytes: 0 };
    this.audio = null;
    this.timer = setInterval(() => this.tick(), 1000 / FPS);
    this.loadClips();
  }
  async loadClips() {
    try {
      const list = await (await fetch(this.clipBase + 'clips.json')).json();
      for (const c of list) this.clips[c.id] = c;
      await Promise.all(list.map(c => this.loadClip(c)));
    } catch (e) { console.warn('sim clips', e); }
  }
  async loadClip(c) {
    const img = await createImageBitmap(await (await fetch(this.clipBase + c.file)).blob());
    const cv = new OffscreenCanvas(P.WIDTH, img.height), g = cv.getContext('2d', { willReadFrequently: true });
    g.drawImage(img, 0, 0);
    const frames = [];
    for (let i = 0; i < c.frames; i++) frames.push(g.getImageData(0, i * 220, P.WIDTH, 220));
    this.clipFrames[c.id] = frames;
  }
  power(on) { this.on = on; if (!on) this.mirror.stop(); }
  get streaming() { return this.mirror.streaming; }

  // ---------------- host → device ----------------
  receive(msg) {
    if (!this.on) return;
    if (msg[0] !== 0xf0) return this.midiIn(msg);
    if (!P.isOurs(msg) || msg[3] !== P.PROTOCOL) return;
    let m; try { m = P.parse(msg); } catch { return; }
    this.lastHost = performance.now();
    switch (m.type) {
      case 'hello': this.send(P.helloReply(this.fw, this.streaming)); break;
      case 'start':
        this.maxFps = Math.min(60, m.args[0] || 30); this.nextPresent = 0; this.mirror.start();
        this.workBudget = m.args[1] ? Math.min(32, m.args[1]) * 100000 : 800000; this.cost = null; break;
      case 'stop': if (this.streaming) { this.mirror.stop(); this.send(P.stopped(P.STOP_HOST)); } break;
      case 'keyframe': this.mirror.keyframe(); break;
      case 'key': if (m.code < 72) this.key(m.code, m.down); break;
      case 'knob': if (m.encoder < 4) this.knob(m.encoder, m.delta); break;
    }
  }
  send(bytes) {
    if (this.loss && Math.random() < this.loss) return;
    this.access.input._emit(bytes);
  }
  midiOut(...bytes) { this.access.input._emit(Uint8Array.from(bytes)); }
  midiIn() {}

  key(code, down) {
    const c = controls.find(k => k.kind === 'key' && k.code === code) || controls.find(k => k.kind === 'enc' && k.code === code);
    if (!c) return;
    if (down) this.pressed.add(c.id); else this.pressed.delete(c.id);
    if (c.id === 'shift') { this.shift = down; return; }
    if (c.note !== undefined) {
      const note = 48 + this.oct * 12 + c.note;
      if (down) { this.held.add(note); this.midiOut(0x90, note, 100); this.audio?.noteOn(note, 0.8, this.track); }
      else { this.held.delete(note); this.midiOut(0x80, note, 0); this.audio?.noteOff(note); }
      return;
    }
    if (!down) return;
    const id = c.id;
    if (id.startsWith('track')) { this.track = +id.slice(5) - 1; this.page = 'machine'; }
    else if (id.startsWith('step')) {
      const i = +id.slice(4) - 1;
      this.stepsOn[this.track][i] = !this.stepsOn[this.track][i]; this.page = this.page === 'machine' ? 'seq' : this.page;
    }
    else if (id === 'm1') this.page = 'machine';
    else if (id === 'm2') this.page = 'env';
    else if (id === 'm3') this.page = 'filter';
    else if (id === 'm4') this.page = 'seq';
    else if (id === 'mixer') this.page = 'mixer';
    else if (id === 'tempo') this.page = 'tempo';
    else if (id === 'play') { this.playing = !this.playing; this.step = -1; this.t0 = performance.now(); this.midiOut(this.playing ? 0xfa : 0xfc); }
    else if (id === 'stop') { this.playing = false; this.midiOut(0xfc); }
    else if (id === 'record') this.recording = !this.recording;
    else if (id === 'octup') this.oct = Math.min(3, this.oct + 1);
    else if (id === 'octdown') this.oct = Math.max(-3, this.oct - 1);
    else if (/^enc\d$/.test(id)) this.page = this.page === 'machine' ? 'seq' : 'machine';
    else this.page = id;
  }
  knob(enc, delta) {
    if (this.page === 'tempo' && enc === 0) { this.tempo = Math.max(40, Math.min(300, this.tempo + delta * (this.shift ? 0.1 : 1))); return; }
    if (this.page === 'mixer') { this.mixer[enc * 2] = clamp01(this.mixer[enc * 2] + delta / 64); return; }
    const p = this.params[this.track];
    p[enc] = clamp01(p[enc] + delta / (this.shift ? 512 : 96));
    this.touched = enc; this.touchAt = performance.now();
    this.midiOut(0xb0 | this.track, 20 + enc, Math.round(p[enc] * 127));
    this.audio?.param(this.track, enc, p[enc]);
  }

  // ---------------- clock, sequencer, frames ----------------
  tick() {
    const now = performance.now();
    this.budget = Math.min(LINK_BYTES_PER_S / 10, this.budget + (now - this.lastTick) / 1000 * LINK_BYTES_PER_S);
    this.lastTick = now;
    if (this.playing) {
      const s = Math.floor((now - this.t0) / (60000 / this.tempo / 4)) % 16;
      if (s !== this.step) {
        this.step = s;
        this.stepsOn.forEach((row, t) => {
          if (!row[s]) return;
          const note = [36, 60, 43, 55, 67, 38, 72, 64][t];
          this.midiOut(0x90 | t, note, 96); this.audio?.hit(t, note, this.params[t]);
          setTimeout(() => this.midiOut(0x80 | t, note, 0), 60000 / this.tempo / 8);
        });
      }
    }
    if (!this.on || !this.streaming) return;
    if (now - this.lastHost > 3000) { this.mirror.stop(); this.send(P.stopped(P.STOP_TIMEOUT)); return; }
    // STATS once a second, like the firmware: every GUI present counts, cycles are modelled on the ISS numbers.
    const c = this.cost ||= { since: now, presents: 0, scans: 0, frames: 0, tiles: 0, bytes: 0, scan: 0, work: 0, workMax: 0 };
    if (now - c.since >= 1000) {
      const n = c.scans || 1;
      this.send(P.stats({ window_ms: Math.round(now - c.since), presents: c.presents, scans: c.scans, frames: c.frames, tiles: c.tiles,
        bytes: c.bytes, scan_avg: Math.round(c.scan / n), scan_max: 278334, work_avg: Math.round(c.work / n), work_max: c.workMax,
        ring_min: 8192, budget: this.workBudget }));
      this.cost = null;
    }
    c.presents++;
    // A GUI present (one per tick, the TE pulse) is sent when 1/max_fps has passed, on a schedule
    // so timer jitter doesn't cost frames.
    const period = 1000 / this.maxFps;
    if (now < this.nextPresent - period / 4) return;
    this.nextPresent = Math.max((this.nextPresent || 0) + period, now - period / 2);
    this.lastPresent = now;
    this.draw(now);
    P.fromRGBA(this.g.getImageData(0, 0, P.WIDTH, 220).data, this.fb);
    const msgs = this.mirror.frame(this.fb, Math.round(now) & 0xfffffff, size => {
      if (size > this.budget) { this.stats.dropped++; return false; }   // link busy: skip, never wait
      this.budget -= size; return true;
    });
    for (const m of msgs) this.send(m);
    const bytes = msgs.reduce((n, m) => n + m.length, 0);
    if (msgs.length) { this.stats.sent++; this.stats.bytes += bytes; }
    const work = 278334 + bytes * 60;
    c.scans++; c.scan += 278334; c.work += work; c.workMax = Math.max(c.workMax, work);
    if (msgs.length) { c.frames++; c.bytes += bytes; c.tiles += P.parse(msgs.at(-1)).tiles; }
  }

  draw(now) {
    const g = this.g, W = P.WIDTH, H = 220, t = (now - this.t0) / 1000;
    const name = TRACKS[this.track], clip = this.clipFrames[name];
    g.fillStyle = '#000'; g.fillRect(0, 0, W, H);
    if (this.page === 'machine' && clip) {
      // One clip frame per presented frame: the GUI draws a new frame on every TE pulse.
      this.clipAt = ((this.clipAt ?? 0) + this.clips[name].fps / FPS * (1000 / this.maxFps) / (1000 / FPS));
      g.putImageData(clip[Math.floor(this.clipAt) % clip.length], 0, 0);
    } else {
      this.header(g, now);
      ({ machine: this.drawSynth, env: this.drawEnv, filter: this.drawFilter, seq: this.drawSeq,
        mixer: this.drawMixer, tempo: this.drawTempo }[this.page] || this.drawPlaceholder).call(this, g, now, t);
    }
    if (this.touched >= 0 && now - this.touchAt < 1200) this.drawParamPopup(g, now);
  }
  header(g, now) {
    g.font = '600 15px Archivo, sans-serif'; g.textBaseline = 'middle';
    g.fillStyle = TRACK_COLS[this.track]; g.fillRect(10, 8, 22, 18);
    g.fillStyle = '#000'; g.textAlign = 'center'; g.fillText(String(this.track + 1), 21, 17.5);
    g.textAlign = 'left'; g.fillStyle = '#e8e8e4'; g.fillText(this.page === 'machine' ? TRACKS[this.track] : `${TRACKS[this.track]} · ${this.page}`, 40, 17.5);
    g.textAlign = 'right'; g.font = '500 13px "Martian Mono", monospace';
    const bar = this.playing ? `${1 + Math.floor(this.step / 4)}.${1 + (this.step % 4)}` : '1.1';
    g.fillStyle = this.recording ? '#ff3b30' : '#8d8d90'; g.fillText(this.recording ? '● rec' : this.playing ? '▶' : '■', 330, 17.5);
    g.fillStyle = '#e8e8e4'; g.fillText(bar, 390, 17.5); g.fillText(this.tempo.toFixed(1), 468, 17.5);
    g.fillStyle = '#2a2a2c'; g.fillRect(10, 32, 460, 1);
  }
  drawSynth(g, now, t) { // a stock-like synth page for tracks without a machine clip
    const p = this.params[this.track];
    for (let i = 0; i < 4; i++) {
      const x = 70 + i * 113, y = 120, r = 34 + 8 * (this.touched === i && now - this.touchAt < 1200);
      g.strokeStyle = '#2a2a2c'; g.lineWidth = 6; g.beginPath(); g.arc(x, y, r, Math.PI * 0.75, Math.PI * 2.25); g.stroke();
      g.strokeStyle = PARAM_COLS[i]; g.beginPath(); g.arc(x, y, r, Math.PI * 0.75, Math.PI * (0.75 + 1.5 * p[i])); g.stroke();
      g.fillStyle = '#e8e8e4'; g.font = '500 12px "Martian Mono", monospace'; g.textAlign = 'center';
      g.fillText(Math.round(p[i] * 100), x, y + 1);
    }
    const n = this.held.size;
    g.fillStyle = n ? TRACK_COLS[this.track] : '#2a2a2c';
    for (let i = 0; i < 24; i++) { const on = [...this.held].some(h => (h - 48) % 24 === i); g.fillStyle = on ? TRACK_COLS[this.track] : '#1d1d1f'; g.fillRect(20 + i * 18.4, 196, 15, 12); }
  }
  drawEnv(g) {
    const p = this.params[this.track], x0 = 30, y0 = 190, w = 420, h = 130;
    const a = p[0] * 0.25, d = p[1] * 0.25, s = p[2], r = p[3] * 0.25;
    const pts = [[0, 0], [a, 1], [a + d, s], [0.75 - r, s], [0.75, 0]];
    g.fillStyle = '#ffffff10'; g.strokeStyle = '#e8e8e4'; g.lineWidth = 3; g.beginPath();
    pts.forEach(([u, v], i) => (i ? g.lineTo : g.moveTo).call(g, x0 + u / 0.75 * w, y0 - v * h)); g.stroke();
    pts.forEach(([u, v], i) => { g.fillStyle = PARAM_COLS[Math.max(0, i - 1)]; g.beginPath(); g.arc(x0 + u / 0.75 * w, y0 - v * h, 6, 0, 7); g.fill(); });
  }
  drawFilter(g, now, t) {
    const p = this.params[this.track], fc = 0.08 + p[0] * 0.9, q = 1 + p[1] * 8;
    g.strokeStyle = '#ffd23f'; g.lineWidth = 3; g.beginPath();
    for (let i = 0; i <= 440; i += 4) {
      const f = i / 440, x = f / fc, mag = 1 / Math.sqrt((1 - x * x) ** 2 + (x / q) ** 2);
      const y = 170 - Math.min(110, 60 * Math.log10(1 + mag * 3));
      i ? g.lineTo(20 + i, y) : g.moveTo(20 + i, y);
    }
    g.stroke(); g.fillStyle = '#2a2a2c'; g.fillRect(20, 190, 440, 2);
  }
  drawSeq(g) {
    const row = this.stepsOn[this.track];
    for (let i = 0; i < 16; i++) {
      const x = 20 + i * 28, on = row[i], cur = this.playing && i === this.step;
      g.fillStyle = cur ? '#ffffff' : on ? TRACK_COLS[this.track] : i % 4 ? '#1d1d1f' : '#2c2c2e';
      g.fillRect(x, 70, 22, 90);
      if (on && !cur) { g.fillStyle = '#000'; g.fillRect(x + 8, 150, 6, 4); }
    }
    g.fillStyle = '#8d8d90'; g.font = '500 11px "Martian Mono", monospace'; g.textAlign = 'left';
    g.fillText(`${row.filter(Boolean).length} steps · 1/16`, 20, 190);
  }
  drawMixer(g) {
    for (let i = 0; i < 8; i++) {
      const x = 22 + i * 57, v = this.mixer[i];
      g.fillStyle = '#1d1d1f'; g.fillRect(x, 50, 40, 140);
      g.fillStyle = i === this.track ? TRACK_COLS[i] : '#9a9a9f'; g.fillRect(x, 50 + 140 * (1 - v), 40, 140 * v);
      g.fillStyle = '#e8e8e4'; g.font = '600 12px Archivo, sans-serif'; g.textAlign = 'center'; g.fillText(String(i + 1), x + 20, 205);
    }
  }
  drawTempo(g, now) {
    const beat = (now - this.t0) / (60000 / this.tempo) % 1;
    g.fillStyle = '#e8e8e4'; g.font = '300 92px Archivo, sans-serif'; g.textAlign = 'center';
    g.fillText(this.tempo.toFixed(1), 240, 118);
    g.fillStyle = this.playing && beat < 0.15 ? '#ff5b14' : '#2a2a2c'; g.beginPath(); g.arc(240, 185, 9, 0, 7); g.fill();
  }
  drawPlaceholder(g) {
    g.fillStyle = '#8d8d90'; g.font = '500 14px "Martian Mono", monospace'; g.textAlign = 'center';
    g.fillText(this.page, 240, 120);
  }
  drawParamPopup(g, now) {
    const i = this.touched, v = this.params[this.track][i], a = Math.min(1, (1200 - (now - this.touchAt)) / 200);
    g.globalAlpha = a; g.fillStyle = '#000'; g.fillRect(0, 186, 480, 34);
    g.fillStyle = '#1d1d1f'; g.fillRect(14, 198, 452, 10);
    g.fillStyle = PARAM_COLS[i]; g.fillRect(14, 198, 452 * v, 10);
    g.fillStyle = '#e8e8e4'; g.font = '500 11px "Martian Mono", monospace'; g.textAlign = 'right'; g.fillText(`P${i + 1} ${Math.round(v * 100)}`, 466, 192);
    g.globalAlpha = 1;
  }
}
const clamp01 = v => Math.max(0, Math.min(1, v));

/** A tiny synth standing in for the OP-XY's USB audio, as a MediaStream. */
export class SimAudio {
  constructor(ctx) {
    this.ctx = ctx; this.out = ctx.createGain(); this.out.gain.value = 0.5;
    this.dest = ctx.createMediaStreamDestination(); this.out.connect(this.dest);
    this.stream = this.dest.stream; this.voices = new Map(); this.cut = TRACKS.map(() => 0.5);
  }
  noteOn(note, vel, track) {
    const c = this.ctx, o = c.createOscillator(), o2 = c.createOscillator(), f = c.createBiquadFilter(), g = c.createGain();
    o.type = 'sawtooth'; o2.type = 'square'; o.frequency.value = 440 * 2 ** ((note - 69) / 12); o2.frequency.value = o.frequency.value * 1.005;
    f.type = 'lowpass'; f.frequency.value = 300 + 5000 * this.cut[track]; f.Q.value = 4;
    g.gain.setValueAtTime(0, c.currentTime); g.gain.linearRampToValueAtTime(vel * 0.25, c.currentTime + 0.01);
    o.connect(f); o2.connect(f); f.connect(g); g.connect(this.out); o.start(); o2.start();
    this.voices.get(note)?.stop(); this.voices.set(note, { stop: () => { g.gain.setTargetAtTime(0, c.currentTime, 0.08); o.stop(c.currentTime + 0.5); o2.stop(c.currentTime + 0.5); } });
  }
  noteOff(note) { this.voices.get(note)?.stop(); this.voices.delete(note); }
  param(track, enc, v) { if (enc === 0) this.cut[track] = v; }
  hit(track, note, p) {
    const c = this.ctx, t = c.currentTime, g = c.createGain();
    if (track === 0 || track === 5) { // kick / snare-ish
      const o = c.createOscillator(); o.frequency.setValueAtTime(track ? 220 : 140, t); o.frequency.exponentialRampToValueAtTime(track ? 120 : 42, t + 0.12);
      g.gain.setValueAtTime(0.9, t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.35); o.connect(g); o.start(t); o.stop(t + 0.4);
    } else {
      const o = c.createOscillator(), f = c.createBiquadFilter(); o.type = 'sawtooth'; o.frequency.value = 440 * 2 ** ((note - 69) / 12);
      f.type = 'lowpass'; f.frequency.setValueAtTime(400 + 6000 * p[0], t); f.frequency.exponentialRampToValueAtTime(200, t + 0.25); f.Q.value = 2 + p[1] * 10;
      g.gain.setValueAtTime(0.22, t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.3); o.connect(f); f.connect(g); o.start(t); o.stop(t + 0.35);
    }
    g.connect(this.out);
  }
}
export { noteName, TRACKS };
