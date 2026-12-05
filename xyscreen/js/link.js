// The link to an OP-XY over (real or simulated) Web MIDI: finds the ports, HELLO → version check →
// START, KEEPALIVE every second, KEYFRAME on any gap, reconnects on unplug/replug, and keeps the
// fps / latency / bandwidth readout. Replays feed the same decoder with no handshake.
import * as P from './proto.js';

const PORT_NAME = /op-?xy/i;

export const midiSupported = () => typeof navigator !== 'undefined' && 'requestMIDIAccess' in navigator;

export class Link extends EventTarget {
  constructor() {
    super();
    this.decoder = new P.Decoder();
    this.state = 'idle'; this.detail = ''; this.hello = null; this.access = null; this.in = null; this.out = null;
    this.kind = null; this.maxFps = 60; this.budgetMs = 0; this.portId = null; this.taps = new Set(); this.cost = null;
    this.stats = { fps: 0, kbps: 0, lat: 0, jitter: 0, dropped: 0, resyncs: 0, frames: 0 };
    this._frames = []; this._bytes = []; this._offsets = []; this._lastResync = 0;
    this.decoder.onFrame = f => this._frame(f);
    this.decoder.onResync = r => this._resync(r);
    this.decoder.onHello = h => this._hello(h);
    this.decoder.onStats = s => { this.cost = s; this.dispatchEvent(new CustomEvent('stats', { detail: s })); };
    this.decoder.onStopped = r => { this._set('stopped', ['stopped by host', 'device timed out', 'USB mode changed'][r] || 'stopped'); if (r) this._retry(); };
    this._onMsg = e => this._message(e);
    this._onState = e => this._statechange(e);
  }
  _set(state, detail = '') { this.state = state; this.detail = detail; this.dispatchEvent(new CustomEvent('state', { detail: { state, detail } })); }

  /** kind: 'device' (navigator MIDI) | 'sim' | 'replay'; access: a MIDIAccess look-alike for sim/replay. */
  async connect(kind, access = null) {
    await this.disconnect();
    this.kind = kind;
    if (kind === 'device') {
      if (!midiSupported()) return this._set('unsupported', 'Web MIDI needs Chrome or Edge');
      this._set('permission', 'asking for MIDI + SysEx');
      try { access = await navigator.requestMIDIAccess({ sysex: true }); }
      catch (e) { return this._set('denied', 'SysEx permission was refused: allow MIDI for this site'); }
    }
    this.access = access;
    access.addEventListener('statechange', this._onState);
    await this._attach();
  }
  async disconnect() {
    clearInterval(this._keep); clearTimeout(this._helloTimer); clearTimeout(this._retryTimer); clearTimeout(this._resyncTimer); this._resyncTimer = 0;
    if (this.out && this.state === 'streaming') try { this.out.send(P.host.stop()); } catch {}
    this.in?.removeEventListener('midimessage', this._onMsg);
    this.access?.removeEventListener('statechange', this._onState);
    this.access?.stop?.();
    this.in = this.out = this.access = this.hello = null; this.decoder.reset();
    this._set('idle');
  }
  ports() {
    if (!this.access) return { inputs: [], outputs: [] };
    return { inputs: [...this.access.inputs.values()], outputs: [...this.access.outputs.values()] };
  }
  _pick(map) {
    const list = [...map.values()].filter(p => p.state !== 'disconnected');
    return list.find(p => p.id === this.portId) || list.find(p => PORT_NAME.test(p.name)) || (this.kind !== 'device' ? list[0] : null);
  }
  async _attach() {
    const input = this._pick(this.access.inputs), output = this._pick(this.access.outputs);
    if (!input || (this.kind !== 'replay' && !output)) return this._set('searching', 'plug in the OP-XY (USB-C)');
    this.in = input; this.out = output;
    input.addEventListener('midimessage', this._onMsg);
    await input.open?.(); await output?.open?.();
    this.decoder.reset();
    if (this.kind === 'replay') return this._set('streaming', 'replay');
    this._set('hello', `found ${input.name}`);
    this._helloTries = 0; this._sendHello();
  }
  _sendHello() {
    if (!this.out) return;
    clearTimeout(this._helloTimer);   // arm before sending: a reply may arrive before send() returns
    this._helloTimer = setTimeout(() => {
      if (++this._helloTries >= 3) this._set('nofirmware', 'no reply: is the xyscreen mirror option in this build?');
      this._sendHello();
    }, this._helloTries < 3 ? 700 : 3000);
    this._send(P.host.hello());
  }
  _hello(h) {
    clearTimeout(this._helloTimer);
    this.hello = h;
    if (h.protocol !== P.PROTOCOL) return this._set('version', `device speaks protocol v${h.protocol}, this app v${P.PROTOCOL}`);
    this.dispatchEvent(new CustomEvent('hello', { detail: h }));
    if (!(h.caps & P.CAP_FRAMES)) return this._set('noframes', 'device has input but no screen mirror');
    this.start();
  }
  start() {
    this.decoder.reset();
    this.cost = null;
    this._send(P.host.start(Math.min(60, this.maxFps), this.budgetMs));
    clearInterval(this._keep);
    this._keep = setInterval(() => this._send(P.host.keepalive()), 1000);
    this._set('streaming', this.hello?.build || '');
  }
  stop() { clearInterval(this._keep); this._send(P.host.stop()); }
  setMaxFps(fps) { this.maxFps = fps; this._restart(); }
  /** The device's encode time per sent frame (ms; 0 = its default). */
  setBudget(ms) { this.budgetMs = ms; this._restart(); }
  _restart() { if (this.state === 'streaming' && this.kind !== 'replay') this._send(P.host.start(Math.min(60, this.maxFps), this.budgetMs)); }
  _retry() { clearTimeout(this._retryTimer); this._retryTimer = setTimeout(() => this.access && this._attach(), 1500); }

  _send(m) { try { this.out?.send(m); } catch (e) { this._set('searching', 'send failed: ' + e.message); this._retry(); } }
  key(code, down) { if (this.kind !== 'replay') this._send(P.host.key(code, down)); }
  knob(enc, delta) {
    if (this.kind === 'replay') return;
    while (delta) { const d = Math.max(-64, Math.min(63, delta)); this._send(P.host.knob(enc, d)); delta -= d; }
  }

  _message(e) {
    const data = e.data, t = e.timeStamp ?? performance.now();
    for (const tap of this.taps) tap(data, t);
    if (data[0] === 0xf0) { this._lastRecv = t; this.decoder.push(data); return; }
    this.dispatchEvent(new CustomEvent('midi', { detail: { data, t } }));
  }
  _frame(f) {
    const now = performance.now();
    if (f.tiles) this._frames.push(now);
    this._bytes.push([now, f.bytes]);
    this.stats.dropped += f.dropped; this.stats.frames++;
    // Latency: arrival minus device clock, relative to the best arrival seen in the window (a
    // shared clock is unknowable over MIDI); the simulator's clock is ours, so it's absolute there.
    const off = now - f.time_ms;
    this._offsets.push([now, off]);
    while (this._offsets.length && this._offsets[0][0] < now - 10000) this._offsets.shift();
    const best = this.kind === 'sim' ? 0 : Math.min(...this._offsets.map(o => o[1]));
    if (f.tiles) this.stats.lat = this.stats.lat * 0.8 + (off - best) * 0.2;
    this.dispatchEvent(new CustomEvent('frame', { detail: f }));
  }
  _resync(reason) {
    this.stats.resyncs++;
    this.dispatchEvent(new CustomEvent('resync', { detail: reason }));
    // At most one KEYFRAME per 250 ms, but a request inside the window is deferred, never dropped.
    const wait = this._lastResync + 250 - performance.now();
    if (this._resyncTimer) return;
    const go = () => { this._resyncTimer = 0; this._lastResync = performance.now(); this.decoder.expectAll(); this._send(P.host.keyframe()); };
    if (wait <= 0) go(); else this._resyncTimer = setTimeout(go, wait);
  }
  /** Rolling readout, call ~4×/s. */
  tick() {
    const now = performance.now();
    while (this._frames.length && this._frames[0] < now - 1000) this._frames.shift();
    while (this._bytes.length && this._bytes[0][0] < now - 1000) this._bytes.shift();
    this.stats.fps = this._frames.length;
    this.stats.kbps = this._bytes.reduce((n, b) => n + b[1], 0) / 1024;
    if (this.state === 'streaming' && this.kind !== 'replay' && this._lastRecv && now - this._lastRecv > 2500) {
      this._set('searching', 'stream went quiet: reconnecting'); this._lastRecv = 0; this._sendHello();
    }
    return this.stats;
  }
  _statechange(e) {
    const p = e.port;
    if (p.state === 'disconnected' && (p === this.in || p === this.out)) {
      clearInterval(this._keep); this.in?.removeEventListener('midimessage', this._onMsg);
      this.in = this.out = null; this._set('searching', 'OP-XY unplugged: waiting for it');
    } else if (p.state === 'connected' && !this.in) this._retry();
  }
}
