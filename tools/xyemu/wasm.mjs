// The machine's browser-preview WASM (preview ABI v1, docs/abi.md), driven the same way as
// the native voice so `xyemu compare` can diff them block by block.
import fs from 'node:fs';
import path from 'node:path';
import { root, BLOCK } from './machine.mjs';

export function previewBytes(machine) {
  if (machine.m.preview?.wasm) return Buffer.from(machine.m.preview.wasm, 'base64');
  const file = path.join(root, 'build/preview', machine.id + '.wasm'); // new machines before task D
  return fs.existsSync(file) ? fs.readFileSync(file) : null;
}

export class WasmSynth {
  constructor(bytes) {
    const mod = new WebAssembly.Module(bytes);
    if (WebAssembly.Module.imports(mod).length) throw new Error('preview WASM has imports');
    this.api = new WebAssembly.Instance(mod).exports;
    const a = this.api;
    if (a.opxy_preview_abi() !== 1) throw new Error('unsupported preview ABI');
    this.capacity = a.opxy_voice_capacity();
    this.peak = a.opxy_output_peak_q31();
    this.channels = a.opxy_output_channels ? a.opxy_output_channels() : 1;  // stereo synths, #2757
    let next = Number(a.__heap_base.value);
    const alloc = (n) => { const p = Math.ceil(next / 16) * 16; next = p + n; return p; };
    this.params = alloc(32);
    this.voices = Array.from({ length: this.capacity }, (_, i) => {
      const state = a.opxy_voice_state(i);
      a.opxy_initialize(state);
      return { state, pitch: alloc(BLOCK * 4), out: alloc(BLOCK * 4 * this.channels) };
    });
    if (next > a.memory.buffer.byteLength) throw new Error('preview memory too small for the compare harness');
  }
  view(T, p, n) { return new T(this.api.memory.buffer, p, n); }
  setParams(words) { this.view(Int32Array, this.params, 8).set(words.map((w) => w | 0)); }
  reinit(v) { this.api.opxy_destroy(v.state); this.api.opxy_initialize(v.state); }
  start(v) { this.api.opxy_start(v.state); }
  destroy(v) { this.api.opxy_destroy(v.state); }
  render(v, increments) {
    const pitch = this.view(Uint32Array, v.pitch, BLOCK);
    if (typeof increments === 'number') pitch.fill(increments); else pitch.set(increments);
    this.api.opxy_render(v.state, v.out, this.params, v.pitch);
    return { out: Int32Array.from(this.view(Int32Array, v.out, BLOCK * this.channels)), channels: this.channels };
  }
  // Display kernels (drawing or segments), sizes for the native twin.
  displayLayout() {
    const a = this.api;
    if (a.opxy_display_abi) return { kind: 'drawing', stateBytes: a.opxy_display_state_bytes(), inputBytes: a.opxy_display_input_bytes(), frameBytes: a.opxy_display_frame_bytes() };
    if (a.opxy_segment_render) return { kind: 'segments', inputBytes: a.opxy_segment_input_bytes(), frameBytes: a.opxy_segment_frame_bytes(), characters: a.opxy_segment_characters() };
    return null;
  }
  displayReset() { if (this.api.opxy_display_reset) this.api.opxy_display_reset(); }
  displayTick(words) {
    const a = this.api, L = this.displayLayout();
    if (L.kind === 'drawing') {
      this.view(Uint32Array, a.opxy_display_input(), L.inputBytes / 4).set(words.map((w) => w >>> 0));
      a.opxy_display_render();
      if (a.opxy_display_valid() !== 1) throw new Error('preview display emitted an invalid frame');
      return Int32Array.from(this.view(Int32Array, a.opxy_display_frame(), L.frameBytes / 4));
    }
    this.view(Uint32Array, a.opxy_segment_input(), L.inputBytes / 4).set(words.map((w) => w >>> 0));
    if (a.opxy_segment_render() !== 1) throw new Error('preview segment display failed');
    return Int32Array.from(this.view(Int32Array, a.opxy_segment_frame(), L.frameBytes / 4));
  }
}
