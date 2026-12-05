// Router probe: runs a built firmware's own Blackfin code (stock note engine + the SDK router
// + Patchboy) in #2637's CPU model, at function level. The OS is not booted: the few project
// getters the note path reads are answered here, and the router's registration probe is
// answered "ready", as boot registration would. Everything else is the firmware's code.
// usage: node tools/router-probe.mjs <build>/candidate/os.ldr <build>/analysis/module.map [xyemu dir]
// The xyemu directory defaults to tools/xyemu (task #2637). The build is any 'sdk build' with
// Patchboy and the router service (open-xy task/2633 SDK). See docs/patchboy-feasibility.md.
import { pathToFileURL, fileURLToPath } from 'node:url';
import fs from 'node:fs';

const [ldr, mapPath, emuArg] = process.argv.slice(2);
const emuDir = emuArg || fileURLToPath(new URL('./xyemu', import.meta.url));
const { createMachine } = await import(pathToFileURL(emuDir + '/boot.mjs'));
const { SP, FP, RETS } = await import(pathToFileURL(emuDir + '/cpu.mjs'));
const { bus, cpu } = createMachine(ldr, { role: 'gui' });

const map = fs.readFileSync(mapPath, 'utf8');
const sym = (name) => {
  const m = map.match(new RegExp('0x([0-9a-f]{16})\\s+' + name + '\\s*$', 'm'));
  if (!m) throw new Error('symbol ' + name);
  return parseInt(m[1], 16) >>> 0;
};
const hex = (v) => '0x' + (v >>> 0).toString(16);
const rd = (a) => bus.read32 ? bus.read32(a) : bus.ram(a).u32(a);
const w32 = (a, v) => bus.write32(a >>> 0, v >>> 0);
const r32 = (a) => bus.read32(a >>> 0) >>> 0;
const w8 = (a, v) => bus.write8(a >>> 0, v & 0xff);

const ENGINE = 0x860cf9c8, NOTE_ON = 0x8d593a70, NOTE_OFF = 0x8d593758;
const PATCHBOY = 46, ROUTER_TRACK = 0;
const STOP = 0x7ffffff0;  // return sentinel
const log = [];

// A fake per-track record (stock 0x8d585da0) holding the track's engine at +0x18.
const TRACK_RECORDS = 0x8f100000;
for (let t = 0; t < 16; t++) w32(TRACK_RECORDS + t * 0x100 + 0x18, t === ROUTER_TRACK ? PATCHBOY : 18 /* Prism */);
// The router track's parameter vector record {stock0, begin, end} and its eight Q31 words.
const VECTOR = 0x8f110000, WORDS = VECTOR + 0x20;
const q31 = (v) => Math.round(v * 2147483647);
const pick = (i, n) => q31((i + 0.5) / n);
// Chords 7ths, Voicing drop2, Lead 0.7, Strum 0.3, Key C, Scale major, Out t2, Split bass+chord.
const params = [pick(1, 7), pick(1, 4), q31(0.7), q31(0.3), pick(0, 12), pick(0, 5), pick(1, 16), pick(1, 5)];
params.forEach((v, i) => w32(WORDS + 4 * i, v));
w32(VECTOR + 4, WORDS); w32(VECTOR + 8, WORDS + 32);

let shift = 0;
const ret = (v) => (c) => { c.r[0] = v >>> 0; c.pc = c.r[RETS] >>> 0; };
const answer = (fn) => (c) => { c.r[0] = fn(c.r) >>> 0; c.pc = c.r[RETS] >>> 0; };
const traps = {
  0x8d585da0: answer((r) => TRACK_RECORDS + (r[0] & 15) * 0x100),   // per-track record
  0x8d585eb4: answer((r) => (r[0] & 15) === ROUTER_TRACK ? PATCHBOY : 18),  // track engine
  0x8d4d7c60: ret(VECTOR),                                             // GUI parameter vector
  0x8d51e5bc: answer(() => shift),                                     // Shift held
  0x8d5918a4: ret(1000),                                               // note time stamp
  0x8d5860a4: ret(0), 0x8d5829f4: ret(ROUTER_TRACK), 0x8d5935a0: ret(0), 0x8d58aa4c: ret(0),
  0x8d582a00: ret(0), 0x8d4d75ea: ret(0), 0x8d5b5ecc: ret(0), 0x8d5b5ea4: ret(0), 0x8d5b5fac: ret(0),
  0x8d58a860: answer((r) => r[1] & 0xff),                              // pitch after track transpose
  0x8d5b5b38: ret(0), 0x8d5ab990: ret(0), 0x8d5aac40: ret(0), 0x8d588e94: ret(0), 0x8d593698: ret(0),
  0x8d4dc370: ret(0),                                                  // engine configuration message
  0x8d59366c: answer((r) => r[0] & 15),                                // the track's MIDI channel: its number
  0x8d58fdd4: ret(0), 0x8d57dd64: ret(0),
};
// Observed outputs: instrument note messages to the audio chip and MIDI notes.
traps[0x8d4dc240] = (c) => { log.push(`  instrument  T${(c.r[0] & 0xff) + 1} note ${c.r[1] & 0xff} (audio-chip message 0x98)`); c.pc = c.r[RETS] >>> 0; };
traps[0x8d57929c] = (c) => { log.push(`  MIDI out    channel ${c.r[0] + 1} note ${c.r[1] & 0xff} velocity ${c.r[2]}`); c.pc = c.r[RETS] >>> 0; };
traps[0x8d4dc2a0] = (c) => { log.push(`  instrument  T${(c.r[0] & 0xff) + 1} note ${c.r[1] & 0xff} off`); c.pc = c.r[RETS] >>> 0; };
traps[0x8d579228] = (c) => { log.push(`  MIDI out    channel ${(c.r[0] & 0xff) + 1} note ${c.r[1] & 0xff} off`); c.pc = c.r[RETS] >>> 0; };
// Stock players must never be asked for a router track's notes (other tracks' accepts checks pass to stock).
for (const [a, n] of [[0x8d57ddd4, 'player note on'], [0x8d57e294, 'player accepts']]) {
  traps[a] = (c) => { if (n !== 'player accepts' || (c.r[0] & 15) === ROUTER_TRACK) log.push(`  STOCK ${n} T${c.r[0] + 1}`); c.r[0] = 0; c.pc = c.r[RETS] >>> 0; };
}
for (const [a, f] of Object.entries(traps)) cpu.traps.set(Number(a) >>> 0, f);
cpu.traps.set(sym('patchboy_record_ready'), ret(1));

// Stock note_on / note_off: logged at entry, then run for real (their LINK done here).
const entry = (name, link) => (c) => {
  const r = c.r, sp = r[SP] >>> 0;
  const fromModule = (r[RETS] >>> 0) < 0x8d400000 && (r[RETS] >>> 0) >= 0x8d200000;
  if (name === 'note_on') {
    const flags = r32(sp + 0x28), vel = r32(sp + 0x14);
    log.push(`${fromModule ? ' router ->' : 'keyboard ->'} note_on  T${r[1] + 1} pitch ${r[2]} velocity ${vel} flags ${hex(flags)}`);
  } else {
    log.push(`${fromModule ? ' router ->' : 'keyboard ->'} note_off T${r[1] + 1} pitch ${r[2]} flags ${hex(r32(sp + 0x10))}`);
  }
  // LINK n: [--SP] = RETS; [--SP] = FP; FP = SP; SP -= n.
  let s = sp - 4; w32(s, r[RETS]); s -= 4; w32(s, r[FP]); r[FP] = s; r[SP] = s - link;
  c.pc = (name === 'note_on' ? NOTE_ON : NOTE_OFF) + 4;
};
cpu.traps.set(NOTE_ON, entry('note_on', 0x4c));
cpu.traps.set(NOTE_OFF, entry('note_off', 0x48));

function call(fn, args) {
  const r = cpu.r;
  const sp = 0x8f0ff000;
  r[SP] = sp; r[FP] = 0;
  r[0] = args[0] >>> 0; r[1] = args[1] >>> 0; r[2] = args[2] >>> 0;
  for (let i = 3; i < args.length; i++) w32(sp + 4 * i, args[i]);
  r[RETS] = STOP;
  cpu.pc = fn;
  cpu.run(STOP, 2e6);
  return r[0] >>> 0;
}
// The keyboard's note start for the selected track (stock 0x8d5925a0's call): live (source 1),
// flags 0x03 = live | via the track's player, as it sets when player_accepts(track) holds.
const keyOn = (track, pitch) => call(NOTE_ON, [ENGINE, track, pitch, -1, -1, 100, 0, 1, 1000, 0, 0x03, 0]);
const keyOff = (track, pitch) => call(NOTE_OFF, [ENGINE, track, pitch, 1, 0x03, 0]);
const tick = (ms) => { cpu.cycles += ms * 400000; call(sym('sdk_router_tick'), [ROUTER_TRACK, 24]); };
const accepts = (t) => call(sym('sdk_router_accepts'), [t]);

console.log(`player_accepts via the router hook: T1 (Patchboy) -> ${accepts(0)}, T2 (Prism) -> stock`);
console.log(log.splice(0).join('\n') || '  (stock player_accepts not consulted for T1)');
console.log('\nKey D4 (62) pressed on T1 = Patchboy (7ths, drop2, Strum 30% -> 9 ms per voice, Out t2, bass+chord):');
keyOn(ROUTER_TRACK, 62);
console.log(log.splice(0).join('\n'));
for (const ms of [5, 5, 5, 5, 5, 5]) { tick(ms); const l = log.splice(0); if (l.length) console.log(`after ${ms} ms more:\n` + l.join('\n')); }
console.log('\nKey D4 released:');
keyOff(ROUTER_TRACK, 62);
console.log(log.splice(0).join('\n'));
console.log('\nKey G4 (67) then A4 (69) with Lead (voice-led):');
keyOn(ROUTER_TRACK, 67); for (let i = 0; i < 8; i++) tick(5);
keyOff(ROUTER_TRACK, 67);
keyOn(ROUTER_TRACK, 69); for (let i = 0; i < 8; i++) tick(5);
console.log(log.splice(0).filter((l) => /note_on|note_off/.test(l)).join('\n'));
console.log(`\nemulated: ${cpu.insns} Blackfin instructions, ${cpu.cycles} modelled cycles`);
