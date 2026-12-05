// A clickable, multi-touch OP-XY faceplate drawn from controls.js. Keys press on pointerdown and
// release on pointerup/cancel (one pointer each, so chords work); encoders turn by vertical drag
// or wheel and press on a tap. Emits 'key' {control, down} and 'knob' {control, delta}.
import { controls, SCREEN, FACE } from './controls.js';

const NS = 'http://www.w3.org/2000/svg';
const el = (tag, attrs = {}, parent) => {
  const e = document.createElementNS(NS, tag);
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
  parent?.append(e); return e;
};

export class Faceplate extends EventTarget {
  constructor(host) {
    super();
    this.host = host; this.nodes = new Map(); this.focus = 0;
    const svg = this.svg = el('svg', { viewBox: `0 0 ${FACE.w} ${FACE.h}`, class: 'face', 'aria-label': 'OP-XY faceplate' });
    const defs = el('defs', {}, svg);
    defs.innerHTML = `
      <linearGradient id="fp-body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1b1b1d"/><stop offset="1" stop-color="#101011"/></linearGradient>
      <linearGradient id="fp-key" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#2a2a2d"/><stop offset="1" stop-color="#1c1c1e"/></linearGradient>
      <linearGradient id="fp-white" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#2c2c2f"/><stop offset=".9" stop-color="#202022"/><stop offset="1" stop-color="#18181a"/></linearGradient>
      <radialGradient id="fp-knob" cx=".38" cy=".3" r=".9"><stop offset="0" stop-color="#fff" stop-opacity=".35"/><stop offset=".55" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".35"/></radialGradient>
      <pattern id="fp-grille" width="9" height="9" patternUnits="userSpaceOnUse"><circle cx="4.5" cy="4.5" r="1.7" fill="#050505"/></pattern>
      <filter id="fp-glow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="3"/></filter>
      <style>
        .fp-label { font: 600 11px Archivo, 'Helvetica Neue', sans-serif; fill: #d8d6d0; text-anchor: middle; letter-spacing: .02em; pointer-events: none; }
        .fp-glyph { font-size: 15px; }
        .fp-white .fp-label { fill: #8b8a86; font-size: 10px; }
        .fp-small { font: 500 9px 'Martian Mono', monospace; fill: #6d6c68; letter-spacing: .08em; }
        .fp-lit { fill: #fff; opacity: 0; pointer-events: none; transition: opacity .25s; }
        .fp-ctl.on .fp-lit { opacity: .2; transition: none; }
        .fp-ctl.note .fp-lit { opacity: .12; fill: #ff5b14; }
        .fp-ctl.on .fp-led, .fp-ctl.note .fp-led { fill: #ff5b14; }
        .fp-focus { stroke: #ff5b14; stroke-width: 2; opacity: 0; stroke-dasharray: 2 5; }
        .fp-ctl.focus .fp-focus { opacity: .9; }
        .fp-ctl { cursor: pointer; }
        .fp-enc { cursor: ns-resize; }
      </style>`;
    el('rect', { x: 2, y: 2, width: FACE.w - 4, height: FACE.h - 4, rx: 22, fill: 'url(#fp-body)', stroke: '#2a2a2c', 'stroke-width': 1.5 }, svg);
    el('rect', { x: 3.5, y: 3.5, width: FACE.w - 7, height: 1.2, rx: 1, fill: '#ffffff12' }, svg);
    // speaker grille + volume, top left
    el('rect', { x: 24, y: 26, width: 172, height: 120, rx: 10, fill: 'url(#fp-grille)' }, svg);
    el('circle', { cx: 46, cy: 175, r: 16, fill: '#2a2a2d', stroke: '#3a3a3d' }, svg);
    el('line', { x1: 46, y1: 175, x2: 46, y2: 163, stroke: '#cfcfcb', 'stroke-width': 2.5, 'stroke-linecap': 'round' }, svg);
    el('text', { x: 72, y: 179, class: 'fp-small' }, svg).textContent = 'vol';
    // screen window
    el('rect', { x: SCREEN.x - 6, y: SCREEN.y - 6, width: SCREEN.w + 12, height: SCREEN.h + 12, rx: 6, fill: '#050505', stroke: '#2a2a2c' }, svg);
    this.screenRect = el('rect', { x: SCREEN.x, y: SCREEN.y, width: SCREEN.w, height: SCREEN.h, fill: '#000' }, svg);
    // labels in the TE manner: tiny lowercase above the step row and track row
    el('text', { x: 24, y: 262, class: 'fp-small' }, svg).textContent = 'sequencer';
    el('text', { x: 592, y: 152, class: 'fp-small' }, svg).textContent = 'tracks';
    for (const c of controls) this.draw(c);
    host.append(svg);
    this.bind();
  }
  draw(c) {
    const g = el('g', { class: `fp-ctl fp-${c.kind} fp-${c.group || c.kind}`, 'data-id': c.id, tabindex: -1, role: 'button', 'aria-label': c.id }, this.svg);
    if (c.kind === 'enc') {
      el('circle', { cx: c.x, cy: c.y, r: c.r + 6, fill: '#0b0b0c' }, g);
      el('circle', { cx: c.x, cy: c.y, r: c.r, fill: c.shade, class: 'fp-cap' }, g);
      el('circle', { cx: c.x, cy: c.y, r: c.r, fill: 'url(#fp-knob)' }, g);
      for (let i = 0; i < 24; i++) {            // knurl
        const a = i / 24 * Math.PI * 2;
        el('line', { x1: c.x + Math.cos(a) * (c.r - 4), y1: c.y + Math.sin(a) * (c.r - 4), x2: c.x + Math.cos(a) * c.r, y2: c.y + Math.sin(a) * c.r, stroke: '#00000030', 'stroke-width': 1.4 }, g);
      }
      const ind = el('g', { class: 'fp-ind' }, g);
      el('line', { x1: c.x, y1: c.y - c.r + 6, x2: c.x, y2: c.y - c.r + 15, stroke: c.enc === 3 ? '#1b1b1d' : '#f2f2ee', 'stroke-width': 3, 'stroke-linecap': 'round' }, ind);
      el('circle', { cx: c.x, cy: c.y, r: c.r + 10, fill: 'none', class: 'fp-focus' }, g);
      this.nodes.set(c.id, { g, ind, angle: 0 });
      return;
    }
    const round = c.group === 'transport' ? 26 : c.group === 'white' ? 5 : c.group === 'black' ? 4 : 5;
    const fill = c.group === 'white' ? 'url(#fp-white)' : 'url(#fp-key)';
    el('rect', { x: c.x, y: c.y, width: c.w, height: c.h, rx: Math.min(round, c.w / 2), fill: c.group === 'black' ? '#0d0d0e' : fill, class: 'fp-cap', stroke: '#00000080' }, g);
    if (c.group === 'step') el('rect', { x: c.x + c.w / 2 - 7, y: c.y + 6, width: 14, height: 3, rx: 1.5, class: 'fp-led', fill: c.quarter ? '#5a5a5d' : '#3a3a3d' }, g);
    el('rect', { x: c.x, y: c.y, width: c.w, height: c.h, rx: Math.min(round, c.w / 2), class: 'fp-lit' }, g);
    const label = c.group === 'white' || c.group === 'black' ? (c.note === 0 || c.note === 12 ? 'c' : '') : c.label;
    if (label) {
      const t = el('text', { x: c.x + c.w / 2, y: c.group === 'white' ? c.y + c.h - 12 : c.y + c.h / 2 + 4, class: `fp-label ${c.group === 'transport' ? 'fp-glyph' : ''}` }, g);
      t.textContent = label;
    }
    this.nodes.set(c.id, { g });
  }
  bind() {
    const active = new Map();   // pointerId → {c, y, moved, acc}
    this.svg.addEventListener('pointerdown', e => {
      const g = e.target.closest('.fp-ctl'); if (!g) return;
      e.preventDefault();
      const c = controls.find(k => k.id === g.dataset.id);
      this.svg.setPointerCapture(e.pointerId);
      active.set(e.pointerId, { c, y: e.clientY, moved: false, acc: 0 });
      if (c.kind === 'key') this.press(c, true);
      else this.setFocus(c.enc);
    });
    const end = e => {
      const a = active.get(e.pointerId); if (!a) return;
      active.delete(e.pointerId);
      if (a.c.kind === 'key') this.press(a.c, false);
      else if (!a.moved) { this.press(a.c, true); setTimeout(() => this.press(a.c, false), 90); }
    };
    this.svg.addEventListener('pointerup', end); this.svg.addEventListener('pointercancel', end);
    this.svg.addEventListener('pointermove', e => {
      const a = active.get(e.pointerId); if (!a || a.c.kind !== 'enc') return;
      const unit = this.svg.getBoundingClientRect().height / FACE.h * 7;   // ~7 viewBox px per detent
      a.acc += (a.y - e.clientY) / unit; a.y = e.clientY;
      const n = Math.trunc(a.acc);
      if (n) { a.acc -= n; a.moved = true; this.turn(a.c, n); }
    });
    this.svg.addEventListener('wheel', e => {
      const g = e.target.closest('.fp-enc'); if (!g) return;
      e.preventDefault();
      const c = controls.find(k => k.id === g.dataset.id);
      this._wheel = (this._wheel || 0) - e.deltaY / (e.deltaMode ? 1 : 25);
      const n = Math.trunc(this._wheel);
      if (n) { this._wheel -= n; this.setFocus(c.enc); this.turn(c, n); }
    }, { passive: false });
  }
  press(c, down) {
    this.lit(c.id, down);
    this.dispatchEvent(new CustomEvent('key', { detail: { control: c, down } }));
  }
  turn(c, delta) {
    const n = this.nodes.get(c.id);
    n.angle += delta * 15; n.ind.setAttribute('transform', `rotate(${n.angle} ${c.x} ${c.y})`);
    this.dispatchEvent(new CustomEvent('knob', { detail: { control: c, delta } }));
  }
  lit(id, on) { this.nodes.get(id)?.g.classList.toggle('on', on); }
  setFocus(i) {
    this.focus = i;
    for (const c of controls) if (c.kind === 'enc') this.nodes.get(c.id).g.classList.toggle('focus', c.enc === i);
  }
  /** Light the keyboard key for a MIDI note (note overlay). */
  noteLight(note, on, octave = 0) {
    const k = controls.find(c => c.note !== undefined && 48 + octave * 12 + c.note === note);
    if (k) this.nodes.get(k.id).g.classList.toggle('note', on);
  }
  /** Screen window rectangle in CSS pixels relative to the host. */
  screenBox() {
    const r = this.svg.getBoundingClientRect(), h = this.host.getBoundingClientRect(), s = r.width / FACE.w;
    return { x: r.left - h.left + SCREEN.x * s, y: r.top - h.top + SCREEN.y * s, w: SCREEN.w * s, h: SCREEN.h * s };
  }
  /** A standalone SVG string (for the recording overlay). */
  svgText() { return new XMLSerializer().serializeToString(this.svg); }
}
