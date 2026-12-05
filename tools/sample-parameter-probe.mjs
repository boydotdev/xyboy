// Sample-parameter probe (task 2682): does an M1 knob turn on a sample engine with its
// own screen save its engine parameter the way a synth's turn does? Runs a built
// firmware's own Blackfin code in #2637's CPU model, at function level: stock's
// instrument-controller turn handler, the SDK's turn hooks, stock's parameter setter and
// publisher (0x8d5ab258). The OS is not booted; the project getters are answered here.
//
// For a synth, the publisher writes the live vector (project + 0x4080 + track * 0xe8) and
// the track's saved parameter (track record + 0x3864, through 0x8d5860b8). Stock's sample
// predicate made it skip the saved one for parameters 0..7 of every owned sample engine,
// so Wavefile's and Spectral's knobs did nothing on a device; sdk_sample_parameter_kind
// (open-xy docs/abi-1.2.0.md) answers "no sampler" for an own-screen machine there.
//
// usage: node tools/sample-parameter-probe.mjs <build>/candidate/os.ldr <build>/analysis/module.map <id>... [--synth <id>]
// Every <id> must save all eight M1 parameters, including clicked alternates; --synth names a synth to compare with.
import { pathToFileURL, fileURLToPath } from 'node:url';
import fs from 'node:fs';

const args = process.argv.slice(2);
const at = args.indexOf('--synth');
const synth = at >= 0 ? args.splice(at, 2)[1] : null;
const [ldr, mapPath, ...ids] = args;
if (!ids.length) { console.error('usage: node tools/sample-parameter-probe.mjs <os.ldr> <module.map> <id>... [--synth <id>]'); process.exit(2); }
const emuDir = fileURLToPath(new URL('./xyemu', import.meta.url));
const { createMachine } = await import(pathToFileURL(emuDir + '/boot.mjs'));
const { romName } = await import(pathToFileURL(emuDir + '/rom.mjs'));
const { SP, FP, RETS } = await import(pathToFileURL(emuDir + '/cpu.mjs'));
const { bus, cpu } = createMachine(ldr, { role: 'gui' });
// The boot-ROM helpers stock calls (divides, memcpy) through the CPU's run loop.
for (let a = 0x04020000; a < 0x04024000; a += 2) if (romName(a)) cpu.traps.set(a, (c) => c.romTrap(a));
const map = fs.readFileSync(mapPath, 'utf8');
const sym = (name) => {
  const m = map.match(new RegExp('0x([0-9a-f]{16})\\s+' + name + '\\s*$', 'm'));
  if (!m) throw new Error('symbol ' + name);
  return parseInt(m[1], 16) >>> 0;
};
const value = (name) => {
  const m = map.match(new RegExp('0x([0-9a-f]{16})\\s+' + name + ' = ', 'm')) ||
            map.match(new RegExp('^\\s*0x([0-9a-f]{16})\\s+' + name + '\\b', 'm'));
  if (!m) throw new Error('number ' + name);
  return parseInt(m[1], 16) >>> 0;
};
const hex = (v) => '0x' + (v >>> 0).toString(16);
const w32 = (a, v) => bus.write32(a >>> 0, v >>> 0), w8 = (a, v) => bus.write8(a >>> 0, v & 0xff);
const r32 = (a) => bus.read32(a >>> 0) >>> 0;

const TRACK = 0, TURN = 0x8c0b1e44, MODULE = 0x08023c74, SELECTED = 0x8409d2d8, HELD_KEY = 0x8400b1dc;
const LIVE_FLAG = 0x860d37f8, STOP = 0x7ffffff0, SCRATCH = 0x8f100000, RECORD = 0x8f800000;
const PROJECT = 0x86bd9f38, LIVE = PROJECT + 0x4080 + TRACK * 0xe8, SAVED = RECORD + 0x3864, MID = 0x40000000;
let engine = 0;
const ret = (v) => (c) => { c.r[0] = v >>> 0; c.pc = c.r[RETS] >>> 0; };
const answer = (fn) => (c) => { c.r[0] = fn(c.r) >>> 0; c.pc = c.r[RETS] >>> 0; };
w32(SCRATCH, 0x8400b208);                       // the instrument controller is on top
const traps = {
  0x8d585eb4: answer(() => engine),             // the track's engine
  0x8d585da0: ret(RECORD),                      // the track's record (project state)
  0x8d5b5da0: ret(0),                           // no modal state
  0x8d4d7668: ret(60), 0x8d4d7650: ret(60),     // the track's current key
  0x8d51e5bc: ret(0),                           // Shift up
  0x8d5b5fac: ret(0),                           // no parameter-lock editing
  0x8c0b1b84: ret(0),
  0x8d532938: ret(0), 0x8d565398: ret(0),       // GUI refreshes on a new encoder
  0x8c095008: ret(SCRATCH),                     // top controller
  0x8d51e634: ret(0),                           // stock click record
  0x8d5ab0cc: ret(0),                           // the publisher's notification, after both writes
};
for (const [a, f] of Object.entries(traps)) cpu.traps.set(Number(a) >>> 0, f);
for (const id of [...ids, ...(synth ? [synth] : [])]) {
  cpu.traps.set(sym(id + '_ready'), ret(1));
  cpu.traps.set(sym(id + '_record_ready'), ret(1));
}
function call(fn, a) {
  const r = cpu.r, sp = 0x8f0ff000;
  r[SP] = sp; r[FP] = 0;
  for (let i = 0; i < 3; i++) r[i] = (a[i] ?? 0) >>> 0;
  r[RETS] = STOP; cpu.pc = fn;
  cpu.run(STOP, 2e6);
}
const controller = SCRATCH + 0x100, event = SCRATCH + 0x200;
w32(event, 1); w32(event + 4, 1); w32(event + 8, 0);
w8(SELECTED, TRACK); w8(LIVE_FLAG, 0); w32(HELD_KEY, 0xffffffff); w32(MODULE, 0);
const RECORDS = value('__stock_engine_records');

let failed = false;
for (const id of [...ids, ...(synth ? [synth] : [])]) {
  engine = value(id + '_engine_id');
  const sample = ids.includes(id);
  if (sample) { w32(RECORDS + 48 * engine + 12, value(id + '_page_id')); w32(RECORDS + 48 * engine + 8, 1); }
  for (let i = 0; i < 8; i++) { w32(SAVED + 4 * i, MID); w32(LIVE + 4 * i, MID); }
  for (let knob = 0; knob < 4; knob++) { w32(controller + 0xc, 0xffffffff); call(TURN, [controller, knob, event]); }
  for (let knob = 0; knob < 4; knob++) {
    call(sym('sdk_synth_press'), [knob]);
    w32(controller + 0xc, 0xffffffff);
    call(TURN, [controller, knob, event]);
  }
  const slots = Array.from({length: 8}, (_, i) => i);
  const saved = slots.map(i => r32(SAVED + 4 * i)), live = slots.map(i => r32(LIVE + 4 * i));
  const ok = saved.every((v, i) => v !== MID && v === live[i]);
  console.log(`${id} (engine ${engine}${sample ? ', own screen' : ', synth'}): M1 primaries and clicked alternates turned once`);
  console.log(`  live   ${live.map(hex).join(' ')}`);
  console.log(`  saved  ${saved.map(hex).join(' ')}  ${ok ? 'ok: saved as a synth\'s' : 'FAIL: the saved parameter did not move'}`);
  failed ||= !ok;
}
process.exit(failed ? 1 : 0);
