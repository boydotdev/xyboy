// OP-XY USB audio passthrough (after M8WebDisplay's audio.js, MIT, James Deery): pick the OP-XY
// input, no browser processing, interactive latency. The same graph feeds the scopes, the
// audio-reactive effects and recordings. The simulator plugs its synth in as the source.
const NAME = /op-?xy/i;

export class Audio extends EventTarget {
  constructor() {
    super();
    this.ctx = null; this.source = null; this.stream = null; this.deviceId = null; this.label = '';
    this.monitor = true; this.volume = 1;
  }
  ensureCtx() {
    if (!this.ctx) {
      this.ctx = new AudioContext({ latencyHint: 'interactive', sampleRate: 48000 });
      const c = this.ctx;
      this.gain = c.createGain(); this.gain.connect(c.destination);
      this.analyser = c.createAnalyser(); this.analyser.fftSize = 4096; this.analyser.smoothingTimeConstant = 0.6;
      this.split = c.createChannelSplitter(2);
      this.left = c.createAnalyser(); this.right = c.createAnalyser(); this.left.fftSize = this.right.fftSize = 2048;
      this.split.connect(this.left, 0); this.split.connect(this.right, 1);
      this.recordDest = c.createMediaStreamDestination();
      this.tap = c.createGain();
      this.tap.connect(this.analyser); this.tap.connect(this.split); this.tap.connect(this.recordDest);
      this.setMonitor(this.monitor); this.setVolume(this.volume);
      for (const ev of ['pointerdown', 'keydown']) addEventListener(ev, () => c.state !== 'running' && c.resume(), { capture: true });
    }
    return this.ctx;
  }
  async inputs() {
    try {
      const probe = await navigator.mediaDevices.getUserMedia({ audio: true });
      probe.getTracks().forEach(t => t.stop());
    } catch { return []; }
    return (await navigator.mediaDevices.enumerateDevices()).filter(d => d.kind === 'audioinput' && d.deviceId !== 'default' && d.deviceId !== 'communications');
  }
  /** Start from a device (null = find the OP-XY). */
  async start(deviceId = this.deviceId) {
    this.ensureCtx();
    await this.stopSource();
    try {
      if (!deviceId) {
        const list = await this.inputs();
        deviceId = list.find(d => NAME.test(d.label))?.deviceId;
        if (!deviceId) { this._state('nodevice', 'no OP-XY audio input found'); return false; }
      }
      this.stream = await navigator.mediaDevices.getUserMedia({ audio: {
        deviceId: { exact: deviceId }, echoCancellation: false, noiseSuppression: false, autoGainControl: false,
        channelCount: { ideal: 2 }, sampleRate: { ideal: 48000 }, latency: { ideal: 0 } } });
      this.deviceId = deviceId;
      this.label = this.stream.getAudioTracks()[0]?.label || 'audio in';
      this.connectStream(this.stream);
      this._state('on', this.label);
      return true;
    } catch (e) { this._state('error', e.message); return false; }
  }
  connectStream(stream, label) {
    this.ensureCtx();
    this.source?.disconnect();
    this.source = this.ctx.createMediaStreamSource(stream);
    this.source.connect(this.gain); this.source.connect(this.tap);
    if (label) { this.label = label; this._state('on', label); }
    if (this.ctx.state !== 'running') this.ctx.resume();
  }
  async stopSource() {
    this.source?.disconnect(); this.source = null;
    this.stream?.getTracks().forEach(t => t.stop()); this.stream = null;
  }
  async stop() { await this.stopSource(); this._state('off', ''); }
  setMonitor(on) { this.monitor = on; if (this.gain) this.gain.gain.value = on ? this.volume : 0; }
  setVolume(v) { this.volume = v; if (this.gain && this.monitor) this.gain.gain.value = v; }
  latencyMs() { return this.ctx ? ((this.ctx.baseLatency || 0) + (this.ctx.outputLatency || 0)) * 1000 : 0; }
  /** RMS of the last block, 0..1 (audio-reactive effects). */
  rms() {
    if (!this.analyser || !this.source) return 0;
    const d = this._td ||= new Float32Array(this.analyser.fftSize);
    this.analyser.getFloatTimeDomainData(d);
    let s = 0; for (let i = 0; i < d.length; i++) s += d[i] * d[i];
    return Math.sqrt(s / d.length);
  }
  _state(state, detail) { this.state = state; this.dispatchEvent(new CustomEvent('state', { detail: { state, detail } })); }
}
