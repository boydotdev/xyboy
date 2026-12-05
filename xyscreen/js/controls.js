// Every OP-XY control: protocol key code, faceplate geometry (viewBox 1000×470, after the TE
// layout guide: approximate, not measured) and laptop keys.
// Encoder ids 0–3 and press codes 10–13 come from #2674's RE (stock key queue 0x8c0b6e94);
// the remaining codes follow the protocol's key table (docs/xyscreen/protocol.md).

const WHITE = ['C', 'D', 'E', 'F', 'G', 'A', 'B'];
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

// Laptop layout. PLAY layer: a tracker-style 2-octave keyboard. CTRL layer (Tab): steps, tracks, modes.
const PLAY_KEYS = ['KeyZ', 'KeyS', 'KeyX', 'KeyD', 'KeyC', 'KeyV', 'KeyG', 'KeyB', 'KeyH', 'KeyN', 'KeyJ', 'KeyM',
  'KeyQ', 'Digit2', 'KeyW', 'Digit3', 'KeyE', 'KeyR', 'Digit5', 'KeyT', 'Digit6', 'KeyY', 'Digit7', 'KeyU'];
const STEP_KEYS = ['KeyQ', 'KeyW', 'KeyE', 'KeyR', 'KeyT', 'KeyY', 'KeyU', 'KeyI',
  'KeyA', 'KeyS', 'KeyD', 'KeyF', 'KeyG', 'KeyH', 'KeyJ', 'KeyK'];

export const controls = [];
const add = c => (controls.push(c), c);

// --- encoders (dark grey → white), above the track buttons, right of the screen
const ENC_SHADES = ['#3a3a3c', '#6d6d70', '#a9a9ac', '#f2f2ee'];
for (let i = 0; i < 4; i++) add({ id: `enc${i + 1}`, kind: 'enc', enc: i, code: 10 + i, label: `${i + 1}`,
  x: 622 + i * 82, y: 84, r: 31, shade: ENC_SHADES[i] });

// --- track buttons 1–8 under the encoders
for (let i = 0; i < 8; i++) add({ id: `track${i + 1}`, kind: 'key', code: 0, label: `${i + 1}`, group: 'track',
  x: 592 + i * 39.5, y: 160, w: 33, h: 26, ctrl: `Digit${i + 1}` });

// --- M1–M4 under the screen
for (let i = 0; i < 4; i++) add({ id: `m${i + 1}`, kind: 'key', code: 0, label: `M${i + 1}`, group: 'mode',
  x: 214 + i * 91, y: 222, w: 87, h: 24, ctrl: ['KeyZ', 'KeyX', 'KeyC', 'KeyV'][i] });

// --- function keys (left of the screen / right column)
const FN = [
  ['instrument', 'instr', 0, 24, 222, 'KeyB'], ['aux', 'aux', 0, 84, 222, 'KeyN'],
  ['mixer', 'mixer', 0, 144, 222, 'KeyM'],
  ['sample', 'sample', 0, 924, 26, 'KeyL'], ['project', 'project', 0, 924, 60, 'Comma'],
  ['tempo', 'tempo', 0, 924, 94, 'Period'], ['com', 'com', 0, 924, 128, 'Slash'],
  ['players', 'players', 0, 924, 160, 'Semicolon'], ['bar', 'bar', 0, 924, 222, 'Quote'],
];
for (const [id, label, code, x, y, ctrl] of FN) add({ id, kind: 'key', code, label, group: 'fn', x, y, w: x > 900 ? 54 : 52, h: x > 900 ? 26 : 24, ctrl });

// --- step sequencer: 16 across the middle
for (let i = 0; i < 16; i++) add({ id: `step${i + 1}`, kind: 'key', code: 0, label: `${i + 1}`, group: 'step',
  x: 24 + i * 60, y: 268, w: 52, h: 40, ctrl: STEP_KEYS[i], quarter: i % 4 === 0 });

// --- transport, bottom left
const TR = [
  ['record', '●', 0, 24, 336, 'Enter'], ['play', '▶', 0, 84, 336, 'Space'], ['stop', '■', 0, 144, 336, 'Backspace'],
  ['octdown', '−', 0, 24, 400, 'Minus'], ['octup', '+', 0, 84, 400, 'Equal'], ['shift', 'shift', 0, 144, 400, 'ShiftLeft'],
];
for (const [id, label, code, x, y, key] of TR) add({ id, kind: 'key', code, label, group: 'transport', x, y, w: 52, h: 52, key, alt: id === 'shift' ? 'ShiftRight' : undefined });

// --- 2-octave keyboard, right of the transport
let white = 0;
for (let n = 0; n < 24; n++) {
  const name = NOTE_NAMES[n % 12], black = name.includes('#');
  const k = { id: `key${n}`, kind: 'key', code: 0, note: n, label: name, group: black ? 'black' : 'white', play: PLAY_KEYS[n] };
  const kw = 766 / 14;
  if (black) Object.assign(k, { x: 214 + white * kw - 17, y: 336, w: 34, h: 68 });
  else Object.assign(k, { x: 214 + white * kw + 2, y: 336, w: kw - 4, h: 116 }), white++;
  add(k);
}
// Key codes: encoder presses are 10–13 (RE); the other 67 buttons fill 0–71 in this order until
// protocol.md's key table pins each one (then this loop becomes that table).
{ let next = 0; for (const c of controls) if (c.kind === 'key') { while (next >= 10 && next <= 13) next++; c.code = next++; } }

export const byId = Object.fromEntries(controls.map(c => [c.id, c]));
export const encoders = controls.filter(c => c.kind === 'enc');

/** Map a KeyboardEvent.code to a control for the current layer ('play' | 'ctrl'). */
export function keyFor(code, layer) {
  for (const c of controls) {
    if (c.key === code || c.alt === code) return c;
    if (layer === 'play' && c.play === code) return c;
    if (layer === 'ctrl' && c.ctrl === code) return c;
  }
  return null;
}
export const noteName = n => NOTE_NAMES[n % 12] + Math.floor(n / 12 - 1);
export { WHITE };
/** The screen window on the faceplate (same viewBox). */
export const SCREEN = { x: 214, y: 26, w: 360, h: 165 };
export const FACE = { w: 1000, h: 470 };

// User remaps (protocol.md: only 10–13 are pinned). Saved by the KEY CODES panel.
export function applyCodeOverrides(map = {}) {
  for (const c of controls) { c.defaultCode ??= c.code; c.code = map[c.id] ?? c.defaultCode; }
}
