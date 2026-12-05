// Note/CC overlay from the OP-XY's MIDI out: held notes as chips coloured by channel, recent CCs as
// bars that fade. One drawing function serves the live overlay canvas and video recordings.
import { noteName } from './controls.js';

const CH = ['#ff5b14', '#4aa3ff', '#e9e7e1', '#ffd23f', '#43d17a', '#b9b8b3', '#7fc2ff', '#ff8a52',
  '#ff5b14', '#4aa3ff', '#e9e7e1', '#ffd23f', '#43d17a', '#b9b8b3', '#7fc2ff', '#ff8a52'];

export class Notes {
  constructor() { this.held = new Map(); this.cc = new Map(); this.clock = null; this.playing = false; this.listeners = new Set(); }
  midi(d, t = performance.now()) {
    const st = d[0] & 0xf0, ch = d[0] & 15;
    if (d[0] === 0xfa || d[0] === 0xfb) this.playing = true;
    else if (d[0] === 0xfc) this.playing = false;
    else if (st === 0x90 && d[2] > 0) { this.held.set(ch * 128 + d[1], { ch, note: d[1], vel: d[2], t }); this._emit(d[1], true, ch); }
    else if (st === 0x80 || (st === 0x90 && d[2] === 0)) { this.held.delete(ch * 128 + d[1]); this._emit(d[1], false, ch); }
    else if (st === 0xb0) this.cc.set(ch * 128 + d[1], { ch, cc: d[1], v: d[2], t });
  }
  _emit(note, on, ch) { for (const f of this.listeners) f(note, on, ch); }
  clear() { this.held.clear(); this.cc.clear(); }
  /** Draw under `box` (the screen rect) on a 2D context; `k` = scale of one UI px. */
  draw(g, box, now = performance.now(), k = box.h / 220) {
    const y = box.y + box.h + 10 * k, h = 18 * k;
    g.save(); g.textBaseline = 'middle'; g.font = `600 ${11 * k}px Archivo, sans-serif`;
    let x = box.x;
    const notes = [...this.held.values()].sort((a, b) => a.note - b.note);
    for (const n of notes) {
      const label = noteName(n.note), w = g.measureText(label).width + 16 * k;
      const age = Math.min(1, (now - n.t) / 120);
      g.globalAlpha = 0.65 + 0.35 * age; g.fillStyle = CH[n.ch];
      g.beginPath(); g.roundRect(x, y - 2 * k * (1 - age), w, h, 3 * k); g.fill();
      g.fillStyle = '#0a0a0b'; g.fillText(label, x + 8 * k, y + h / 2 - 2 * k * (1 - age));
      x += w + 4 * k;
      if (x > box.x + box.w * 0.6) break;
    }
    g.globalAlpha = 1;
    let rx = box.x + box.w;
    g.font = `500 ${9 * k}px "Martian Mono", monospace`; g.textAlign = 'right';
    for (const c of [...this.cc.values()].sort((a, b) => b.t - a.t).slice(0, 4)) {
      const a = 1 - Math.max(0, (now - c.t - 1200) / 600);
      if (a <= 0) { this.cc.delete(c.ch * 128 + c.cc); continue; }
      g.globalAlpha = a;
      const w = 64 * k;
      g.fillStyle = '#2a2a2c'; g.fillRect(rx - w, y + h - 4 * k, w, 3 * k);
      g.fillStyle = CH[c.ch]; g.fillRect(rx - w, y + h - 4 * k, w * c.v / 127, 3 * k);
      g.fillStyle = '#b9b8b3'; g.fillText(`cc${c.cc} ${c.v}`, rx, y + 5 * k);
      rx -= w + 10 * k;
    }
    g.restore();
  }
}
