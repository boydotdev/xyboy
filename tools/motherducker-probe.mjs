// Mother Ducker probe (task 2701): runs a built firmware's real audio and GUI code in
// #2637's CPU model and checks the Mother (LFO type 4) / Ducker (type 5) service
// (open-xy docs/motherducker.md).
//
// Audio role: the booted OS renders two synth tracks block by block through stock's
// mixer (0x8d50fc40), with LFOs set through sdk_lfo_set as the 0xa6 message does.
//  - With no Mother/Ducker LFO the build's output is bit-identical to stock's.
//  - A Ducker alone (no Mother on its bus) leaves its track bit-identical.
//  - A Mother on bus 1 ducks a bus-1 Ducker by the configured threshold/ratio; the
//    gain reduction tracks the key and releases to exact unity (bit-identical again)
//    after the Mother's note ends; a Mother on bus 2 does nothing to it.
//  - Stock's own LFO stages stay off for types 4/5 (enable byte 0, type word kept).
//  - The selected track's meter reaches stock's LFO telemetry with slot 0xffff.
// GUI role, function level: the LFO page choice, Shift row, bus detents, preset names.
//
// usage: node tools/motherducker-probe.mjs <build>/candidate/os.ldr <build>/analysis/module.map
import fs from 'node:fs';
import { boot, STOCK } from './perf/harness.mjs';
import { F, CTRL, PARAMS, TESTS, setupTrack, initAudio } from './perf/stock.mjs';
import { createMachine } from './xyemu/boot.mjs';
import { romName } from './xyemu/rom.mjs';
import { SP, FP, RETS } from './xyemu/cpu.mjs';

const [ldr, mapPath] = process.argv.slice(2);
if (!mapPath) { console.error('usage: node tools/motherducker-probe.mjs <os.ldr> <module.map>'); process.exit(2); }
const map = fs.readFileSync(mapPath, 'utf8');
const sym = (name) => {
  const m = map.match(new RegExp('0x([0-9a-f]{16})\\s+' + name + '\\s*$', 'm'));
  if (!m) throw new Error('symbol ' + name);
  return parseInt(m[1], 16) >>> 0;
};
const hex = (v) => '0x' + (v >>> 0).toString(16);
let failures = 0;
const check = (ok, what) => { console.log((ok ? 'ok   ' : 'FAIL ') + what); if (!ok) failures++; };

// ---------------------------------------------------------------- audio role
const LFO_TYPE = 0x11b01cd8, LFO_ON = 0x11b01d18, TRACK_BUFFER = 0x11905500, AFTER_SUM = 0x8d51016a;
const SELECTED_AUDIO = 0x84036284, MAILBOX = 0x0802dcd4;
const q = (x) => Math.round(x * 32767) << 16;          // a 0..1 knob position as a stored word
const bus = (n) => (n << 28) + 0x08000000;              // bucket midpoint, as the bus detents store
// Mother: bus, gain; Ducker: threshold, ratio, attack, release, bus, depth.
const MOTHER = (b = 0, gain = 1) => [bus(b), q(gain), 0, 0, 0, 0, 0, 0];
// The emulator's stock voices are quiet (about -62 dBFS), so the Mother gains +24 dB and the
// Ducker's threshold is at its -60 dB end.
const DUCKER = (b = 0) => [q(0), q(0.291), q(0.0), q(0.25), bus(b), q(1), 0, 0];  // -60 dB, 6:1, 0.1 ms, 22 ms

function scene(path, { lfo = [], motherOff = Infinity, blocks = 160, setType = null } = {}) {
  const m = boot(path); initAudio(m, { post: false });
  for (let t = 0; t < 2; t++) {
    setupTrack(m, t, TESTS[[0, 1][t]]);
    for (const [i, v] of [[23, 0x7fffffff], [57, 0x40000000], [56, 0x40000000], [55, 0x40000000]]) m.call(F.setParam, [PARAMS, t, i, v]);
  }
  for (let t = 0; t < 16; t++) m.bus.write32(CTRL + 0x48 + 4 * t, 0x7fffffff);
  m.bus.write32(SELECTED_AUDIO, 1);                     // the GUI shows track 1
  for (const [t, type, params] of lfo) {
    params.forEach((v, i) => m.call(F.setParam, [PARAMS, t, 24 + i, v >>> 0]));
    m.call(setType, [CTRL, t, type, 1]);
  }
  m.call(F.noteOn, [CTRL, 0, 48, 110, 1, 0]);
  m.call(F.noteOn, [CTRL, 1, 60, 110, 1, 0]);
  const A = 0x080f0000, B = 0x080f0200, out = [], track1 = [], mailbox = [], cycles = [];
  let capture = null;
  const afterSum = m.codeAddress(AFTER_SUM);  // in the mixer's L2 copy with the perf pack (docs/perf-pack.md)
  m.cpu.onFetch = (pc) => {
    if (pc !== afterSum) return;
    const t = m.bus.read32((m.cpu.r[FP] >>> 0) + 8);
    if (t === 1) { let pk = 0; for (let i = 0; i < 128; i++) pk = Math.max(pk, Math.abs(m.bus.read32(TRACK_BUFFER + 4 * i) | 0)); capture = pk; }
  };
  for (let b = 0; b < blocks; b++) {
    if (b === motherOff) m.call(setType, [CTRL, 0, 4, 0]);   // the Mother's LFO switched off
    capture = null;
    m.bus.bytes(A, 512).fill(0);
    cycles.push(m.call(F.render, [CTRL, A, B]).cyc);
    const block = []; for (let i = 0; i < 128; i++) block.push(m.bus.read32(A + 4 * i) | 0);
    out.push(block); track1.push(capture); mailbox.push([m.bus.read32(MAILBOX) | 0, m.bus.read32(MAILBOX + 4) >>> 0]);
  }
  const lfoState = [0, 1].map((t) => [m.bus.read32(LFO_TYPE + 4 * t) >>> 0, m.bus.read8(LFO_ON + t)]);
  return { out, track1, mailbox, lfoState, cycles };
}
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
const db = (x) => 20 * Math.log10(x);

const setLfo = sym('sdk_lfo_set');
const stockRun = scene(STOCK, { setType: 0x8d50df14 });
const plain = scene(ldr, { setType: setLfo });
check(plain.out.every((b, i) => same(b, stockRun.out[i])), 'no Mother/Ducker: master output bit-identical to stock (160 blocks)');
const alone = scene(ldr, { setType: setLfo, lfo: [[1, 5, DUCKER()]] });
check(alone.out.every((b, i) => same(b, stockRun.out[i])), 'Ducker without a Mother on its bus: output bit-identical to stock');
check(alone.lfoState[1][0] === 5 && alone.lfoState[1][1] === 0, 'type 5 kept in stock\'s type word, stock LFO enable byte 0');
const wrongBus = scene(ldr, { setType: setLfo, lfo: [[0, 4, MOTHER(1)], [1, 5, DUCKER(0)]] });
check(wrongBus.out.every((b, i) => same(b, stockRun.out[i])), 'Mother on bus 2, Ducker on bus 1: output bit-identical (Mother measuring alone is silent)');
check(wrongBus.lfoState[0][0] === 4 && wrongBus.lfoState[0][1] === 0, 'type 4 kept in stock\'s type word, stock LFO enable byte 0');

const ducked = scene(ldr, { setType: setLfo, lfo: [[0, 4, MOTHER(0)], [1, 5, DUCKER(0)]], motherOff: 60, blocks: 220 });
const ref = scene(ldr, { setType: setLfo, lfo: [[1, 5, DUCKER(0)]], motherOff: 60, blocks: 220 });
const mean = (r, a, b) => r.cycles.slice(a, b).reduce((x, y) => x + y, 0) / (b - a);
console.log('     audio block cycles, blocks 20-59: stock', Math.round(mean(stockRun, 20, 60)), '| this build, no Mother/Ducker',
  Math.round(mean(plain, 20, 60)), '| Mother + ducking Ducker', Math.round(mean(ducked, 20, 60)), '(budget 580,352)');
const ratio = (b) => ducked.track1[b] / ref.track1[b];
const steady = [40, 50, 59].map(ratio);
console.log('     track 1 peak ratio while the Mother plays (blocks 40/50/59):', steady.map((r) => db(r).toFixed(2) + ' dB').join(', '));
check(steady.every((r) => r < 0.5), 'Mother on bus 1 ducks the bus-1 Ducker by more than 6 dB');
const grQ12 = ducked.mailbox[59][1] & 0xffff, slot = ducked.mailbox[59][1] >>> 16;
const grDb = grQ12 / 4096 * 6.0206;
console.log('     telemetry block 59: key', (ducked.mailbox[59][0] / 65536 * 6.0206).toFixed(2), 'dB, gain reduction', grDb.toFixed(2), 'dB');
check(slot === 0xffff, 'meter published with slot 0xffff for the selected track');
check(Math.abs(grDb + db(steady[2])) < 0.6, 'published gain reduction matches the measured ducking (±0.6 dB)');
const release = [62, 70, 90, 120].map(ratio);
console.log('     after the Mother switches off (blocks 62/70/90/120):', release.map((r) => db(r).toFixed(2) + ' dB').join(', '));
check(release[0] < release[1] && release[1] < release[2] && release[2] <= release[3], 'release recovers monotonically');
const unityAgain = ducked.track1.slice(200).every((p, i) => p === ref.track1[200 + i]);
check(unityAgain, 'released to exact unity: track 1 bit-identical to the un-ducked run by block 200');

// ---------------------------------------------------------------- GUI role
const { bus: gbus, cpu } = createMachine(ldr, { role: 'gui' });
for (let a = 0x04020000; a < 0x04024000; a += 2) if (romName(a)) cpu.traps.set(a, (c) => c.romTrap(a));
const STOP = 0x7ffffff0;
const ret = (f) => (c) => { c.r[0] = f(c.r) >>> 0; c.pc = c.r[RETS] >>> 0; };
const call = (fn, args) => {
  const r = cpu.r; r[SP] = 0x8f0ff000; r[FP] = 0; r[RETS] = STOP;
  for (let i = 3; i < args.length; i++) gbus.write32(0x8f0ff000 + 12 + 4 * (i - 3), args[i] >>> 0);
  for (let i = 0; i < Math.min(3, args.length); i++) r[i] = args[i] >>> 0;
  cpu.pc = fn; cpu.run(STOP, 5e6); return r[0] >>> 0;
};
let TYPE = 0, SHIFT = 0;
gbus.write32(0x11b01efc, 0);  // stock's log level: no "no screen found" printf
cpu.traps.set(0x8d585fb8, ret(() => TYPE));
cpu.traps.set(0x8d51e5bc, ret(() => SHIFT));
// Page choice: stock pages for stock types; ours only once the page is registered and loaded.
const state = sym('motherducker_screen_state');
const pages = [0, 1, 2, 3, 6].map((t) => call(sym('sdk_lfo_screen'), [t]));
check(same(pages, [26, 27, 28, 29, 30]), 'stock LFO types keep stock pages 26..30');
check(call(sym('sdk_lfo_screen'), [4]) === 81 && call(sym('sdk_lfo_screen'), [5]) === 81, 'before registration types 4/5 keep stock\'s "none" page 81');
// Startup: registration (stock's screen slots stand in as accepted) and the preset names.
cpu.traps.set(sym('sdk_register_screen'), ret(() => 1));
call(sym('sdk_motherducker_startup'), []);
const nameAt = (a) => { let s = ''; for (let i = 0; i < 16; i++) { const c = gbus.read8(a + i); if (!c) break; s += String.fromCharCode(c); } return s; };
check(nameAt(gbus.read32(0x86be4818)) === 'mother' && nameAt(gbus.read32(0x86be4820)) === 'ducker', 'preset name table: id 4 "mother", id 5 "ducker"');
check(call(sym('sdk_lfo_screen'), [4]) === 81, 'registered but artwork not loaded: still page 81');
// Stand in for stock's constructed, loaded page object: vtable, artwork, page.
gbus.write32(state, sym('motherducker_screen_vtable')); gbus.write32(state + 8, 0x8f300000); gbus.write32(state + 12, 127);
check(call(sym('sdk_lfo_screen'), [4]) === 127 && call(sym('sdk_lfo_screen'), [5]) === 127, 'types 4/5 show page 127');
check(call(sym('sdk_lfo_screen'), [6]) === 30, 'duck still shows page 30');
check(call(sym('sdk_screen_owned'), [127]) === 1 && call(sym('sdk_screen_owned'), [126]) === 0, 'compositor: page 127 is the SDK\'s own');
// Shift row: the real turn handler with stock's edit call trapped.
const edits = [];
for (const [a, f] of Object.entries({ 0x8d5b5da0: () => 0, 0x8d585eb4: () => 18, 0x8d5b5b68: () => 0, 0x8c0b1b84: () => 0,
  0x8d5b5fac: () => 0, 0x8d4d7668: () => -1, 0x8d565398: () => 0, 0x8d532938: () => 0 })) cpu.traps.set(Number(a), ret(f));
cpu.traps.set(0x8d5ab8ec, ret((r) => { edits.push(r[2]); return 0; }));
cpu.traps.set(0x8d5ab894, ret((r) => { edits.push('p' + r[2]); return 0; }));
gbus.write32(0x8023c74, 3); gbus.write8(0x8409d2d8, 0); gbus.write32(0x8400b1dc, 0); gbus.write8(0x860d37f8, 0);
const CTL = 0x8f400000; for (let i = 0; i < 64; i += 4) gbus.write32(CTL + i, 0); gbus.write32(CTL + 0xc, -1);
const EV = 0x8f401000; gbus.write32(EV, 1); gbus.write32(EV + 4, 1); gbus.write32(EV + 8, 0);
const turns = (type) => {
  TYPE = type; const out = [];
  for (const sh of [0, 1]) for (let e = 0; e < 4; e++) { SHIFT = sh; edits.length = 0; call(0x8c0b1e44, [CTL, e + (sh ? 4 : 0), EV]); out.push(edits.join('/') || '-'); }
  return out.join(' ');
};
const t5 = turns(5), t4 = turns(4), t6 = turns(6), t0 = turns(0);
console.log('     turns (M1..M4, then Shift+M1..M4): ducker', t5, '| mother', t4, '| duck', t6, '| tremolo', t0);
check(t5 === '24 25 26 27 28 29 30 31' && t4 === '24 25 26 27 28 29 30 31', 'Mother/Ducker: M1..M4 edit 24..27, Shift+M1..M4 edit 28..31');
check(t6 === '24 25 26 27 - - - -' && t0 === '24 25 26 27 - - - 31', 'stock types keep stock Shift rows (duck none, tremolo Shift+M4)');
// Bus detents through the live stepping hook: eight buckets, one per detent.
const step = (type, index, value, delta) => { TYPE = type; gbus.write32(EV, 1); gbus.write32(EV + 4, delta); gbus.write32(EV + 8, 0); return call(sym('sdk_lfo_step'), [0, index, value, EV]); };
const walk = [];
let v = bus(0); for (let i = 0; i < 9; i++) { v = step(4, 24, v, 1); walk.push(v >>> 28); }
check(same(walk, [1, 2, 3, 4, 5, 6, 7, 7, 7]), 'Mother bus (24) steps one bus per detent and stops at 8');
check((step(5, 28, bus(3), -1) >>> 28) === 2, 'Ducker bus (Shift row, 28) steps by detent');

// The page itself: the real init and frame methods on a stand-in stock object. Stock's
// text, paint, matrix, lookup and draw calls are recorded; their leaves are fakes with
// stock's text/path vtables, and the artwork's palette vectors are long enough.
{
  const TEXT_LEAF = 0x840c1ecc, PATH_LEAF = 0x840c1a40, FAKE = 0x8f500000, DOC = 0x8f4f0000;
  let next = FAKE; const nodes = new Map(), texts = new Map(), paint = new Map(), moved = new Map();
  const leaf = (vt) => { const a = next; next += 256; for (let i = 0; i < 256; i += 4) gbus.write32(a + i, 0); gbus.write32(a, vt);
    gbus.write32(a + 4, 1024); gbus.write32(a + 16, 1024); return a; };
  const readStr = (a) => { let t = ''; for (let i = 0; i < 64; i++) { const c = gbus.read8(a + i); if (!c) break; t += String.fromCharCode(c); } return t; };
  for (let i = 0; i < 4; i++) { const n = leaf(PATH_LEAF); gbus.write16(n + 112, i + 1); gbus.write16(n + 114, i + 1); nodes.set('md_palette_' + i, n); }
  for (let i = 0; i < 7; i++) nodes.set('md_text_' + i, leaf(TEXT_LEAF));
  for (const k of ['key', 'gr']) for (let i = 0; i < 24; i++) { const n = leaf(PATH_LEAF); gbus.write16(n + 112, 1); gbus.write16(n + 114, 1); nodes.set(`md_${k}_${i}`, n); }
  nodes.set('md_tick', leaf(PATH_LEAF));
  const header = [...Array(8)].map(() => leaf(TEXT_LEAF));
  for (let i = 0; i < 200; i += 4) gbus.write32(DOC + i, 0);
  gbus.write32(DOC + 100, 0x8f4f1000); gbus.write32(DOC + 104, 0x8f4f1000 + 64); gbus.write32(DOC + 108, 0x8f4f1000 + 64);
  gbus.write32(DOC + 132, 0x8f4f2000); gbus.write32(DOC + 136, 0x8f4f2000 + 200); gbus.write32(DOC + 140, 0x8f4f2000 + 200);
  const names = new Map([...nodes].map(([k, v]) => [v, k]));
  cpu.traps.set(0x8d51f740, ret((r) => nodes.get(readStr(r[1] >>> 0)) ?? 0));
  cpu.traps.set(0x8d520b3c, ret((r) => { for (let i = 0; i < 8; i++) gbus.write32((r[0] >>> 0) + 4 * i, header[i]); return 0; }));
  cpu.traps.set(0x8d5ff080, ret((r) => { texts.set(r[0] >>> 0, readStr(r[1] >>> 0)); return 0; }));
  cpu.traps.set(0x8d5f8abe, ret((r) => { paint.set(r[0] >>> 0, r[1] & 0xffff); gbus.write16((r[0] >>> 0) + 112, r[1]); return 0; }));
  cpu.traps.set(0x8d5f8a9e, ret((r) => { gbus.write16((r[0] >>> 0) + 114, r[1]); return 0; }));
  cpu.traps.set(0x8d5f8afc, ret(() => 0));
  cpu.traps.set(0x8d5ee7de, ret((r) => { const n = r[0] >>> 0, mtx = r[1] >>> 0;
    for (let i = 0; i < 9; i++) gbus.write32(n + 4 + 4 * i, gbus.read32(mtx + 4 * i));
    moved.set(n, [gbus.read32(mtx + 24) | 0, gbus.read32(mtx + 28) | 0].map((v) => v / 1024)); return 0; }));
  let draws = 0; cpu.traps.set(0x8d51f254, ret(() => { draws++; return 0; }));
  cpu.traps.set(0x8d4d78cc, ret(() => 0));
  let WORDS = [];
  cpu.traps.set(0x8d5aac40, ret((r) => WORDS[r[2] - 24] ?? 0));
  const vt = sym('motherducker_screen_vtable'), frame = gbus.read32(vt + 12), init = gbus.read32(vt + 16);
  gbus.write32(state + 8, DOC);
  call(init, [state]);
  const telemetry = (levelDb, grDb) => { gbus.write32(0x0802dd5c, Math.round(levelDb / 6.0206 * 65536));
    gbus.write32(0x0802dd60, (0xffff << 16 | Math.round(grDb / 6.0206 * 4096)) >>> 0); };
  // Shades: 0 = untouched artwork (dim), 1 dim, 2 lit, 3 reduction, 4 above threshold.
  const show = () => ({ titles: header.slice(4).map((n) => texts.get(n) ?? ''), values: header.slice(0, 4).map((n) => texts.get(n) ?? ''),
    texts: [...Array(7)].map((_, i) => texts.get(nodes.get('md_text_' + i)) ?? ''),
    key: [...Array(24)].map((_, i) => paint.get(nodes.get('md_key_' + i)) ?? 0).join(''),
    gr: [...Array(24)].map((_, i) => paint.get(nodes.get('md_gr_' + i)) ?? 0).join(''),
    tick: moved.get(nodes.get('md_tick')), grRow: moved.get(nodes.get('md_gr_0')) });
  TYPE = 5; SHIFT = 0; WORDS = DUCKER(0).map((w, i) => i === 0 ? q(0.6) : w);   // threshold -24 dB
  telemetry(-12, 6);
  call(frame, [state, 17]);
  let v = show();
  console.log('     ducker page:', JSON.stringify(v));
  check(v.titles.join('|') === 'thresh dB|ratio|attack ms|release ms' && v.values.join('|') === '-24|6.0:1|0.1|22', 'Ducker header: full-word titles with units, ratio as n:1');
  check(v.texts[0] === 'ducker' && v.texts[1] === 'bus 1' && v.texts[5] === '-12.0 dB' && v.texts[6] === '-6.0 dB', 'Ducker texts: name, bus, key and gain-reduction readouts');
  check(v.key === '222222222222224444440000' && v.gr === '333333000000000000000000', 'meters: key lit to -12 dB (grey below the -24 dB threshold, white above), 6 dB of reduction');
  check(v.tick && v.tick[0] === 80 - 2 + Math.trunc(360 * 384 / 600) && draws === 1, 'threshold tick at -24 dB; the page draws once per frame');
  SHIFT = 1; call(frame, [state, 17]); v = show();
  check(v.titles.join('|') === 'bus|depth dB||' && v.values.join('|') === '1|60||', 'Shift shows the Ducker\'s bus and depth');
  TYPE = 4; SHIFT = 0; WORDS = MOTHER(2, 0.5); telemetry(-30, 0); call(frame, [state, 17]); v = show();
  console.log('     mother page:', JSON.stringify(v));
  check(v.titles.join('|') === 'bus|gain dB||' && v.values.join('|') === '3|0||' && v.texts[0] === 'mother' && v.texts[1] === 'bus 3',
    'Mother header and texts: bus 3, gain 0 dB');
  check(v.grRow && v.grRow[0] === 640 && v.tick[0] === 640 && v.texts[3] === '' && v.texts[6] === '', 'Mother hides the gain-reduction row and the threshold tick');
  check(v.key === '444444444444111111110000', 'Mother level meter lit white to -30 dB (12 of 24 segments)');
}

console.log(failures ? failures + ' failed' : 'all passed');
process.exit(failures ? 1 : 0);
