// Block-quantised performance driver shared by `play` and `compare`: parses the note/param
// script, allocates OS voice slots, applies the preview's audition envelope (5 ms attack,
// 120 ms release, velocity) and mixes. The engine backend is either the emulated Blackfin
// (SynthHost) or the preview WASM (WasmSynth) — same calls, same order.
import { BLOCK, RATE } from './machine.mjs';

const NAMES = { c: 0, d: 2, e: 4, f: 5, g: 7, a: 9, b: 11 };
export function parseNote(s) {
  if (/^\d+$/.test(s)) return Number(s);
  const m = /^([a-gA-G])([#b]?)(-?\d+)$/.exec(s);
  if (!m) throw new Error(`bad note "${s}" (use C4 = MIDI 60, F#2, Bb1, or a MIDI number)`);
  const n = NAMES[m[1].toLowerCase()] + (m[2] === '#' ? 1 : m[2] === 'b' ? -1 : 0) + 12 * (Number(m[3]) + 1);
  if (n < 0 || n > 127) throw new Error(`note ${s} out of MIDI range`);
  return n;
}
export function parseDuration(s) {
  const m = /^(\d+(?:\.\d+)?)(ms|s|b)?$/.exec(s);
  if (!m) throw new Error(`bad duration "${s}" (2s, 500ms, 0.5, or 32b for blocks)`);
  const v = Number(m[1]);
  return m[2] === 'ms' ? Math.round((v / 1000) * RATE / BLOCK) : m[2] === 'b' ? Math.round(v) : Math.round(v * RATE / BLOCK);
}
// Control value: 0..1 fraction, or q31:N raw, or N% percent.
export function parseValue(s) {
  if (/^q31:\d+$/.test(s)) return Math.min(0x7fffffff, Number(s.slice(4)));
  if (/^\d+(\.\d+)?%$/.test(s)) return Math.round(Math.min(1, Number(s.slice(0, -1)) / 100) * 0x7fffffff);
  const v = Number(s);
  if (!(v >= 0 && v <= 1)) throw new Error(`control value "${s}" must be 0..1, N%, or q31:N`);
  return Math.round(v * 0x7fffffff);
}
export function controlIndex(machine, name) {
  const controls = machine.m.controls;
  if (/^\d+$/.test(name) && Number(name) < 8) return Number(name);
  const norm = (x) => x.toLowerCase().replace(/[\s_-]+/g, '');
  const i = controls.findIndex((c) => norm(c) === norm(name));
  if (i < 0) throw new Error(`${machine.id} has no control "${name}" (controls: ${controls.join(', ')})`);
  return i;
}

// Script: whitespace-separated tokens, played in order.
//   C2:2s  C2+E2+G2:1s  A3@0.5:300ms (velocity)  r:1s (rest)  Detune=0.7 (param change)
export function parseScript(machine, text) {
  const events = [];
  let block = 0;
  for (const tok of text.trim().split(/\s+/).filter(Boolean)) {
    if (tok.includes('=')) {
      const [k, v] = tok.split('=');
      events.push({ block, type: 'set', index: controlIndex(machine, k), value: parseValue(v) });
      continue;
    }
    const m = /^([^:@]+)(?:@([\d.]+))?:(.+)$/.exec(tok);
    if (!m) throw new Error(`bad script token "${tok}"`);
    const dur = parseDuration(m[3]);
    if (m[1] !== 'r') {
      const velocity = m[2] ? Number(m[2]) : 0.8;
      if (!(velocity > 0 && velocity <= 1)) throw new Error(`velocity in ${tok} must be in (0, 1]`);
      const notes = m[1].split('+').map(parseNote);
      for (const note of notes) events.push({ block, type: 'on', note, velocity });
      for (const note of notes) events.push({ block: block + dur, type: 'off', note });
    }
    block += dur;
  }
  events.sort((a, b) => a.block - b.block || (a.type === 'off' ? -1 : 1));
  return { events, blocks: block };
}

export const increment = (note) => Math.round((440 * 2 ** ((note - 69) / 12)) / RATE * 0x100000000) >>> 0;

export class Player {
  // backend: SynthHost | WasmSynth; voices = how many of its slots to use.
  constructor(backend, { voices = backend.voices.length, params, peak }) {
    this.be = backend;
    this.slots = backend.voices.slice(0, voices).map((v) => ({ v, active: false, note: -1, age: 0, velocity: 0, amp: 0, releasing: false }));
    this.params = [...params];
    this.be.setParams(this.params);
    this.gain = 0.1 / peak;
    this.clock = 0;
    this.serial = 0;
    this.attack = 1 / (RATE * 0.005);
    this.release = 1 / (RATE * 0.12);
  }
  set(index, value) { this.params[index] = value; this.be.setParams(this.params); }
  noteOn(note, velocity) {
    let s = this.slots.find((x) => x.active && x.note === note) || this.slots.find((x) => !x.active);
    if (!s) s = this.slots.reduce((a, b) => (a.age < b.age ? a : b));
    if (!s.active || s.note !== note) this.be.reinit(s.v);
    this.be.start(s.v);
    Object.assign(s, { active: true, note, age: ++this.clock, velocity, amp: 0, releasing: false });
    this.serial++;
    return s;
  }
  noteOff(note) { for (const s of this.slots) if (s.active && s.note === note) s.releasing = true; }
  // One 64-frame block. Returns {mix: Float64Array, renders: [{slot, out, cycles, insns}]}.
  block() {
    const mix = new Float64Array(BLOCK), renders = [];
    for (const s of this.slots) {
      if (!s.active) continue;
      const r = this.be.render(s.v, increment(s.note));
      renders.push({ slot: s.v.slot ?? this.slots.indexOf(s), note: s.note, ...r });
      for (let i = 0; i < BLOCK; i++) {
        s.amp = s.releasing ? Math.max(0, s.amp - this.release) : Math.min(1, s.amp + this.attack);
        const x = r.channels === 2 ? (r.out[2 * i] + r.out[2 * i + 1]) / 2 : r.out[i];  // stereo voices mixed to mono
        mix[i] += x * this.gain * s.amp * s.velocity;
      }
      if (s.releasing && s.amp === 0) { this.be.destroy(s.v); s.active = false; }
    }
    return { mix, renders };
  }
  get playing() { return this.slots.some((s) => s.active); }
}
