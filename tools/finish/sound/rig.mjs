// One machine on the Blackfin ISS for bin/sound-audit: the module bin/perf-deep builds (same
// compiler flags, separate audio/display units, same shims, same pristine-image reset), driven
// as a performance — voices that start at a block, retriggers, steals, per-block parameter
// words — and returning the audio rather than a fingerprint. The output is the device's own
// integer audio, so it is bit-exact with a perf-deep case on the same setting.
import { build } from '../../perfdeep/build.mjs';
import { Session } from '../../perfdeep/iss.mjs';
import { prepareSource, restore } from '../../perfdeep/run.mjs';
import { sampleSources, increment, noteHz, word } from '../../perfdeep/corpus.mjs';

const SCALE = 1 / 2147483648;
export const words8 = (v) => { const w = new Int32Array(8); for (let i = 0; i < Math.min(8, v.length); i++) w[i] = word(v[i]); return w; };

export class Rig {
  constructor(m) {
    this.m = m; this.b = build(m); this.S = new Session(this.b);
    this.snap = null;
    if (m.kind === 'sample') {
      const src = m.id === 'wavefile' ? 'serum-256' : 'bell';
      this.source = src;
      const { prep, snap } = prepareSource(this.S, src, sampleSources(m)[src]);
      this.prep = prep.status; this.snap = snap;
    }
  }

  // A synth or sample performance. voices: [{ note, on = 0 }]; words(b) -> 8 normalized values;
  // events(b) -> [{ v, kind: 'retrigger' | 'steal', note }]. Returns per-voice channel arrays
  // (Float64Array, 1.0 = full scale; [mono] or [L, R]) and their sum.
  play({ voices, blocks, words, events = () => [] }) {
    const S = this.S, sample = this.m.kind === 'sample';
    if (sample) restore(S, this.snap); else S.reset();
    const vb = S.u32('pd_voice_bytes');
    const shared = sample ? 0 : S.alloc(Math.max(4, S.u32('pd_shared_bytes')));
    const outch = S.u32('pd_stereo') ? 2 : 1;  // sample engines, and synths since #2757
    const out = S.alloc(512), par = S.alloc(32), pitch = S.alloc(256);
    const mem = voices.map(() => S.alloc(vb));
    const owner = voices.map((_, i) => i + 1); let next = voices.length + 1;
    const notes = voices.map((v) => v.note), live = voices.map(() => false);
    const res = voices.map(() => Array.from({ length: outch }, () => new Float64Array(blocks * 64)));
    const startVoice = (i) => {
      if (sample) { S.call('pd_sinitialize', [mem[i], this.snap.view]); S.call('pd_sstart', [mem[i]]); }
      else { S.call('pd_initialize', [mem[i], shared, owner[i]]); S.call('pd_start', [mem[i], shared, owner[i]]); }
      live[i] = true;
    };
    let lastWords = null;
    for (let b = 0; b < blocks; b++) {
      const w = words(b);
      if (w !== lastWords) { for (let i = 0; i < 8; i++) S.mem.write32(par + 4 * i, w[i]); lastWords = w; }
      voices.forEach((v, i) => { if ((v.on || 0) === b) startVoice(i); });
      for (const ev of events(b)) {
        const i = ev.v;
        if (ev.kind === 'retrigger') { if (sample) S.call('pd_sstart', [mem[i]]); else S.call('pd_start', [mem[i], shared, owner[i]]); }
        else if (ev.kind === 'steal') {  // as the SDK voice adapter: destroy, zero, initialize, start
          if (!sample) S.call('pd_destroy', [mem[i], shared, owner[i]]);
          S.mem.bytes(mem[i], vb).fill(0); owner[i] = next++; notes[i] = ev.note; startVoice(i);
        }
      }
      voices.forEach((v, i) => {
        if (!live[i]) return;
        const inc = increment(noteHz(notes[i]));
        for (let k = 0; k < 64; k++) S.mem.write32(pitch + 4 * k, inc);
        if (sample) S.call('pd_srender', [mem[i], out, par, pitch, this.snap.analysis, this.snap.frames, outch]);
        else S.call('pd_render', [mem[i], shared, owner[i], out, par, pitch]);
        const o = S.mem.int32s(out, 64 * outch);
        for (let c = 0; c < outch; c++) { const dst = res[i][c]; for (let k = 0; k < 64; k++) dst[b * 64 + k] = o[k * outch + c] * SCALE; }
      });
    }
    const mix = Array.from({ length: outch }, () => new Float64Array(blocks * 64));
    for (const r of res) for (let c = 0; c < outch; c++) for (let n = 0; n < mix[c].length; n++) mix[c][n] += r[c][n];
    return { voices: res, mix, channels: outch };
  }

  // A send effect: input(b) -> [L, R] Int32Array(64); key(b) -> [L, R] or null. Returns [L, R].
  process({ blocks, words, input, key = null }) {
    const S = this.S, res = this.m.definition.resources || {};
    S.reset();
    const state = S.alloc(S.u32('pd_state_bytes'));
    const L = S.alloc(256), R = S.alloc(256), par = S.alloc(32), kl = S.alloc(256), kr = S.alloc(256);
    if (res.bufferBytes) { S.mem.write32(S.sym('pd_buffer_words'), S.dalloc(res.bufferBytes)); S.mem.write32(S.sym('pd_buffer_count'), res.bufferBytes / 4); }
    if (res.sidechain) { S.mem.write32(S.sym('pd_key_left'), key ? kl : 0); S.mem.write32(S.sym('pd_key_right'), key ? kr : 0); }
    S.call('pd_fx_initialize', [state]);
    const out = [new Float64Array(blocks * 64), new Float64Array(blocks * 64)];
    let lastWords = null;
    for (let b = 0; b < blocks; b++) {
      const w = words(b);
      if (w !== lastWords) { for (let i = 0; i < 8; i++) S.mem.write32(par + 4 * i, w[i]); lastWords = w; }
      const [l, r] = input(b);
      S.mem.setBytes(L, new Uint8Array(l.buffer, l.byteOffset, 256)); S.mem.setBytes(R, new Uint8Array(r.buffer, r.byteOffset, 256));
      if (key && res.sidechain) { const [a, z] = key(b); S.mem.setBytes(kl, new Uint8Array(a.buffer, a.byteOffset, 256)); S.mem.setBytes(kr, new Uint8Array(z.buffer, z.byteOffset, 256)); }
      S.call('pd_fx_process', [state, L, R, par]);
      const ol = S.mem.int32s(L, 64), or = S.mem.int32s(R, 64);
      for (let k = 0; k < 64; k++) { out[0][b * 64 + k] = ol[k] * SCALE; out[1][b * 64 + k] = or[k] * SCALE; }
    }
    return out;
  }
}

export const monoOf = (chs) => { if (chs.length === 1) return chs[0]; const m = new Float64Array(chs[0].length); for (let i = 0; i < m.length; i++) m[i] = 0.5 * (chs[0][i] + chs[1][i]); return m; };
export const peakOf = (chs) => { let p = 0; for (const c of chs) for (let i = 0; i < c.length; i++) p = Math.max(p, Math.abs(c[i])); return p; };
