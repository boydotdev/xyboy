// Sample-screen probe: runs a built firmware's own Blackfin code (stock instrument
// controller + the SDK's sample hooks) in #2637's CPU model, at function level, for a
// sample engine with its own screen (open-xy SDK 1.3, xyboy docs/storage.md). The OS is
// not booted: the project getters the controller reads are answered here, and the
// machine's registration probe is answered "ready", as boot registration would. The
// turn and press handlers, the hooks and the SDK's routing are the firmware's code.
// usage: node tools/sample-screen-probe.mjs <build>/candidate/os.ldr <build>/analysis/module.map <machine id> [xyemu dir]
// Options (environment): PROBE_WAV=table.wav (a real mono table instead of the generated one),
// PROBE_ASSIGN=1 (the GUI snapshot/add/worker chain with real readiness; PROBE_SCREEN=0 has
// no screen in place), PROBE_EXPECT_READY=1 (fail unless the screen gets a ready table),
// PROBE_ALSO=id,id (other analysis machines of the build registered too, as on a device;
// the probe prints the progress popup's last state, which must not say "failed" when this
// machine's own preparation succeeded).
import { pathToFileURL, fileURLToPath } from 'node:url';
import fs from 'node:fs';

const [ldr, mapPath, id, emuArg] = process.argv.slice(2);
// Larger FFT analyzers can exceed the old 100M-instruction worker allowance.
// Still bounded: callers may set this from measured preparation cost.
const preparationBudget = Number(process.env.PROBE_PREPARE_BUDGET || 100e6);
if (!id) { console.error('usage: node tools/sample-screen-probe.mjs <os.ldr> <module.map> <machine id> [xyemu dir]'); process.exit(2); }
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
const value = (name) => {  // an absolute --defsym the linker recorded in the map
  const m = map.match(new RegExp('0x([0-9a-f]{16})\\s+' + name + ' = ', 'm')) ||
            map.match(new RegExp('^\\s*0x([0-9a-f]{16})\\s+' + name + '\\b', 'm'));
  if (!m) throw new Error('number ' + name);
  return parseInt(m[1], 16) >>> 0;
};
const hex = (v) => '0x' + (v >>> 0).toString(16);
const w32 = (a, v) => bus.write32(a >>> 0, v >>> 0), w8 = (a, v) => bus.write8(a >>> 0, v & 0xff);
const r32 = (a) => bus.read32(a >>> 0) >>> 0;

const ENGINE = value(id + '_engine_id'), PAGE = value(id + '_page_id'), OTHER = 18 /* Prism */, TRACK = 0;
const TURN = 0x8c0b1e44, PRESS = 0x8c0b326e, PAGE_OF = 0x8c0b1cf8;
const MODULE = 0x08023c74, SELECTED = 0x8409d2d8, HELD_KEY = 0x8400b1dc, LIVE_FLAG = 0x860d37f8;
const STOP = 0x7ffffff0, SCRATCH = 0x8f100000;
const log = [];
let engine = ENGINE, shiftHeld = 0;
const edits = [];
const ret = (v) => (c) => { c.r[0] = v >>> 0; c.pc = c.r[RETS] >>> 0; };
const answer = (fn) => (c) => { c.r[0] = fn(c.r) >>> 0; c.pc = c.r[RETS] >>> 0; };
const record = (name, fn) => (c) => { log.push(fn(c.r, c)); c.r[0] = 0; c.pc = c.r[RETS] >>> 0; };
// The instrument controller on top of the GUI stack (synth_controls.cpp kInstrumentController).
w32(SCRATCH, 0x8400b208);
const traps = {
  0x8d585eb4: answer(() => engine),             // the track's engine
  0x8d5b5da0: ret(0),                           // no modal state
  0x8d4d7668: ret(60), 0x8d4d7650: ret(60),     // the track's current key
  0x8d51e5bc: answer(() => shiftHeld),           // physical Shift state
  0x8d5b5fac: ret(0),                           // no parameter-lock editing
  0x8c0b1b84: ret(0),
  0x8d532938: ret(0), 0x8d565398: ret(0),       // GUI refreshes on a new encoder
  0x8c095008: ret(SCRATCH),                     // top controller
  0x8d51e634: ret(0),                           // stock click record
  0x8d584584: record('save', () => '  stock: pad record saved'),
  0x8d587904: record('pad', (r) => `  stock: pad record of key ${r[1]} edited (play mode)`),
  0x8d5ab8ec: record('set', (r) => {
    const event = r32(r[SP] + 12);
    edits.push({slot: r[2], delta: bus.read32(event) | 0});
    return `  stock parameter setter: track ${r[1]} slot ${r[2]}`;
  }),
  0x8d4dcab8: record('region', (r) => `  stock region control: key ${r[0]} control ${r[1]}`),
  0x8d4d6d58: record('drum', (r) => `  stock drum region edit: key ${r[0]} control ${r[1]}`),
  0x8d4d6908: record('drum2', () => '  stock drum editor'),
};
for (const [a, f] of Object.entries(traps)) cpu.traps.set(Number(a) >>> 0, f);
cpu.traps.set(sym(id + '_ready'), ret(1));
cpu.traps.set(sym(id + '_record_ready'), ret(1));
if (process.env.PROBE_TIMESTRETCH) {
  cpu.traps.set(sym('timestretch_ready'), ret(1));
  cpu.traps.set(sym('timestretch_record_ready'), ret(1));
}

function call(fn, args, maxInsns = 2e6) {
  const r = cpu.r, sp = 0x8f0ff000;
  r[SP] = sp; r[FP] = 0;
  for (let i = 0; i < 3; i++) r[i] = (args[i] ?? 0) >>> 0;
  if (args.length > 3) w32(sp + 12, args[3]);    // the fourth argument, on the stack
  r[RETS] = STOP; cpu.pc = fn;
  cpu.run(STOP, maxInsns);
  return r[0] >>> 0;
}
const controller = SCRATCH + 0x100, event = SCRATCH + 0x200, clicked = SCRATCH + 0x300;
w32(controller + 0xc, 0xffffffff);
w32(event, 1); w32(event + 4, 1); w32(event + 8, 0);
w8(SELECTED, TRACK); w8(LIVE_FLAG, 0); w32(HELD_KEY, 0xffffffff);
const turn = (encoder) => { w32(controller + 0xc, 0xffffffff); call(TURN, [controller, encoder, event]); };
const press = (encoder) => { w32(clicked, 0xffffffff); call(PRESS, [0, encoder + 10, clicked]); };
const show = (title) => { console.log(title); console.log(log.splice(0).join('\n') || '  (nothing reached stock)'); };

// Registration does not run here: write the record's page word (word 3 of 12) as the SDK's
// checked registration would, then ask stock which page M1 shows.
const RECORDS = value('__stock_engine_records');
w32(RECORDS + 48 * ENGINE + 12, PAGE); w32(RECORDS + 48 * ENGINE + 8, 1);
engine = ENGINE; w32(MODULE, 0);
console.log(`${id} (engine ${ENGINE}, flag 1, page ${PAGE}): M1 shows page ${call(PAGE_OF, [])}`);
engine = ENGINE;
w32(MODULE, 0);
turn(0); show(`\n${id} on M1, encoder 1 turned:`);
turn(2); show(`${id} on M1, encoder 3 turned:`);
press(2); show(`${id} on M1, encoder 3 clicked (stock cycles a sampler's play mode here):`);
call(sym('sdk_synth_press'), [0]);
turn(0); show(`${id} on M1, encoder 1 clicked (alternate), then turned:`);
if(process.env.PROBE_ALL_CONTROLS) {
// Reset alternate selection with a click where the examples above left it on.
call(sym('sdk_synth_press'), [0]);
for(let encoder=0;encoder<4;encoder++) {
  log.length=0;turn(encoder);
  if(!log.some(x=>x.endsWith(`slot ${encoder}`)))throw new Error('primary routing '+encoder);
  w32(event,100);shiftHeld=1;turn(encoder);shiftHeld=0;w32(event,1);
  if(edits.at(-1).slot!==encoder || edits.at(-1).delta!==10)throw new Error('primary fine routing '+JSON.stringify(edits.at(-1)));
  log.length=0;call(sym('sdk_synth_press'),[encoder]);turn(encoder);
  if(!log.some(x=>x.endsWith(`slot ${encoder+4}`)))throw new Error('alternate routing '+encoder);
  w32(event,100);shiftHeld=1;turn(encoder);shiftHeld=0;w32(event,1);
  if(edits.at(-1).slot!==encoder+4 || edits.at(-1).delta!==10)throw new Error('alternate fine routing '+JSON.stringify(edits.at(-1)));
  call(sym('sdk_synth_press'),[encoder]);
}
console.log('  PASS all four primary/alternate destinations and Shift fine steps');
log.length=0;
}
w32(MODULE, 1);
turn(0); show(`\n${id} on M2, encoder 1 turned (stock keeps the sample branch):`);
press(2); show(`${id} on M2, encoder 3 clicked:`);

// The screen's view of its track's sample, through the firmware's own cache and display
// binding: the GUI's file worker prepares an assigned key with the machine's analysis
// (stock's heap, locks and sample reference are answered here), then the display asks
// sdk_sample_display for track 0, whose first region names that file.
const HEAP = 0x8f200000, PCM = 0x8f600000, OBJECT = SCRATCH + 0x400, RECORD = 0x8f800000;
// PROBE_WAV: a real table file, decoded as the OP-XY's loader leaves it (sdk/browser/wav.mjs, 16-bit).
const wavFile = process.env.PROBE_WAV, base = wavFile ? wavFile.split('/').pop().replace(/\.wav$/i, '') : 'sine2saw';
const PATH = 'samples/wavetables/' + base + '.wav', expectedName = base.replace(/[^\x20-\x7e]/g, '_').slice(0, 31);
let heap = HEAP;
// PROBE_PAIR exercises two different maximum-length Serum files in the same cache.
const count = process.env.PROBE_PAIR ? 256 : 16;
let frames = count * 2048;
if (wavFile) {
  const { decodeWav } = await import(pathToFileURL((process.env.OPEN_XY_SDK || process.env.HOME + '/code/open-xy') + '/sdk/browser/wav.mjs'));
  const s = decodeWav(new Uint8Array(fs.readFileSync(wavFile)));
  if (s.channels !== 1 || s.pcm.length > (RECORD - PCM) / 2) throw new Error('PROBE_WAV: mono, at most 1 Mi samples');
  frames = s.frames;
  for (let i = 0; i < frames; i++) bus.write16(PCM + 2 * i, s.pcm[i] & 0xffff);
} else for (let i = 0; i < frames; i++) {
  const c = i >> 11, x = (i % 2048) / 2048;
  bus.write16(PCM + 2 * i, Math.round(28000 * ((1 - c / (count - 1)) * Math.sin(2 * Math.PI * x) + (c / (count - 1)) * (2 * x - 1))) & 0xffff);
}
w32(OBJECT, 1); w32(OBJECT + 8, PCM); w32(OBJECT + 0x30, frames); w32(OBJECT + 0x38, 44100); w8(OBJECT + 0x3c, 0);
for (let i = 0; i < PATH.length; i++) w8(RECORD + 0x396c + i, PATH.charCodeAt(i));
w8(RECORD + 0x396c + PATH.length, 0);
cpu.traps.set(sym('sdk_sample_cache_alloc'), answer((r) => { const a = heap; heap += (r[0] + 7) & ~7; return a; }));
cpu.traps.set(sym('sdk_sample_cache_free'), ret(0));
cpu.traps.set(sym('sdk_sample_cache_keys_lock'), ret(0));
cpu.traps.set(sym('sdk_sample_cache_keys_unlock'), ret(0));
cpu.traps.set(sym('sdk_sample_cache_sample_acquire'), ret(OBJECT));
cpu.traps.set(sym('sdk_sample_cache_sample_release'), ret(0));
const popups = [];
cpu.traps.set(sym('sdk_sample_progress_update'), (c) => { popups.push(['idle', 'preparing', 'ready', 'failed', 'cache full'][c.r[0]] ?? c.r[0]); c.pc = c.r[RETS] >>> 0; });
for (const other of (process.env.PROBE_ALSO || '').split(',').filter(Boolean)) {
  cpu.traps.set(sym(other + '_ready'), ret(1));
  cpu.traps.set(sym(other + '_record_ready'), ret(1));
}
cpu.traps.set(0x8d585da0, ret(RECORD));        // the track's record (project state)
const key = (() => { const at = SCRATCH + 0x800; for (let i = 0; i <= PATH.length; i++) w8(at + i, i < PATH.length ? PATH.charCodeAt(i) : 0);
  return call(0x8d4e7e9a, [at]); })();          // stock's own path key
const state = SCRATCH + 0x1000, input = SCRATCH + 0x2000, frame = SCRATCH + 0x3000, sample = SCRATCH + 0x900;
const status = () => { call(sym('sdk_sample_display'), [ENGINE, TRACK, sample]); call(sym('sdk_sample_display_done'), []);
  return ['none', 'pending', 'ready', 'failed'][r32(sample)] + (r32(sample) === 2 ? `, ${r32(sample + 28)} words, info ${r32(sample + 32)}` : ''); };
console.log(`\nScreen of track 0 (first region ${PATH}, stock key ${hex(key)}):`);
console.log(`  before the worker: ${status()}`);
let before;
if (process.env.PROBE_ASSIGN) {
  // The whole assignment chain with the machine's real readiness answers: the GUI's
  // gather snapshot (the track's engine at +24, its region path), the GUI's
  // desired-list add, then the file worker. The engine record is registered;
  // PROBE_SCREEN=0 is the screen not (yet) in place: the audio role, which has no
  // screens, or a GUI whose page artwork has not loaded.
  const screen = Number(process.env.PROBE_SCREEN ?? 1);
  cpu.traps.set(sym(id + '_ready'), ret(screen));
  cpu.traps.set(0x8d50b1a4, ret(0));            // stock's desired-list add (after the hook)
  cpu.traps.set(0x8d50b620, ret(0));            // stock's file worker pass (after which the hook prepares)
  w32(RECORD + 24, ENGINE);
  const pending = SCRATCH + 0x5000;
  w32(pending, RECORD); w32(pending + 4, 5);
  call(sym('sdk_sample_cache_snapshot_keys'), [2, 1, pending, 1]);
  const priority = call(sym('sdk_sample_cache_gui_add'), [SCRATCH + 0x5100, SCRATCH + 0x5200, key, 5]);
  console.log(`  ${screen ? 'screen in place' : 'no screen (audio role, or artwork not loaded)'}: desired-list add of the track's key${''}`);
  before = cpu.cycles;
  call(sym('sdk_sample_cache_worker'), [SCRATCH + 0x5100], preparationBudget);
  void priority;
} else {
  call(sym('sdk_sample_cache_accept_key'), [key, 128]);
  before = cpu.cycles;
  call(sym('sdk_sample_cache_prepare_keys'), [], preparationBudget);
}
console.log(`  the file worker prepared it in ${cpu.cycles - before} modelled cycles (${((cpu.cycles - before) / 400000).toFixed(2)} ms at 400 MHz)`);
console.log(`  then: ${status()}`);
call(sym('sdk_sample_gui_tick'), []);
console.log(`  progress popup after the worker: ${popups.at(-1) ?? '(none)'}`);
for (const other of (process.env.PROBE_ALSO || '').split(',').filter(Boolean)) {
  const e = value(other + '_engine_id');
  const found = call(sym('sdk_sample_cache_find'), [OBJECT, e]), failed = call(sym('sdk_sample_cache_failed'), [OBJECT, e]);
  console.log(`  ${other} (on no track with this sample): ${found ? 'PREPARED it' : failed ? 'DECLINED it' : 'left it alone'}`);
  if (found || failed) process.exitCode = 1;
}
if (process.env.PROBE_ALSO && popups.includes('failed') && r32(sample) === 2) {
  console.error('FAIL: "Sample failed" announced over a ready preparation');
  process.exitCode = 1;
}
const displayName = Array.from({length: 32}, (_, i) => bus.read8(sample + 36 + i)).filter((v, i, a) =>
  i < (a.indexOf(0) < 0 ? a.length : a.indexOf(0))).map(v => String.fromCharCode(v)).join('');
console.log(`  file name: ${displayName}`);
if (displayName !== expectedName) throw new Error('assigned file name was not passed to the screen');
if (process.env.PROBE_EXPECT_READY && r32(sample) !== 2) throw new Error('the screen did not get a ready table');
const q31 = (v) => Math.round(v * 0x7fffffff);
const knobs = [0.6, 0.8, 0.5, 1, 0, 0, 0, 0];
knobs.slice(0, 4).forEach((v, i) => w32(input + 4 * i, q31(v)));
knobs.forEach((v, i) => w32(input + 36 + 4 * i, q31(v)));
w32(input + 16, 34); w32(input + 20, TRACK); for (let i = 0; i < 4; i++) w8(input + 32 + i, i);
call(sym(id + '_display_reset'), [state, frame]);
const c0 = cpu.cycles;
call(sym(id + '_display_render'), [state, input, frame]);
console.log(`  display (with the lookup): ${cpu.cycles - c0} modelled cycles; frame valid: ${call(sym(id + '_display_validate'), [frame]) === 1}`);
if (process.env.PROBE_FRAME) fs.writeFileSync(process.env.PROBE_FRAME, Buffer.from(bus.bytes(frame, 32768)));
if (process.env.PROBE_PAIR) {
  const path2 = 'samples/wavetables/saw2sine.wav', object2 = OBJECT + 0x100, pcm2 = PCM + 2 * frames;
  for (let i = 0; i < frames; ++i) bus.write16(pcm2 + 2 * i, -bus.read16(PCM + 2 * i) & 0xffff);
  w32(object2, 1); w32(object2 + 8, pcm2); w32(object2 + 0x30, frames); w32(object2 + 0x38, 44100); w8(object2 + 0x3c, 0);
  const setPath = text => { for (let i = 0; i <= text.length; ++i) w8(RECORD + 0x396c + i, i < text.length ? text.charCodeAt(i) : 0); };
  setPath(path2);
  const key2 = call(0x8d4e7e9a, [RECORD + 0x396c]);
  cpu.traps.set(sym('sdk_sample_cache_sample_acquire'), answer(r => r[0] === key2 ? object2 : OBJECT));
  call(sym('sdk_sample_cache_accept_key'), [key2, 128]);
  const before2 = cpu.cycles;
  call(sym('sdk_sample_cache_prepare_keys'), [], preparationBudget);
  console.log(`  second maximum table: ${status()}, prepared in ${((cpu.cycles - before2) / 400000).toFixed(2)} ms`);
  if (r32(sample) !== 2) throw new Error('second table was not cached');
  setPath(PATH);
  console.log(`  first maximum table retained: ${status()}`);
  if (r32(sample) !== 2) throw new Error('first table was evicted');
}
console.log(`\nemulated: ${cpu.insns} Blackfin instructions, ${cpu.cycles} modelled cycles`);

if(process.env.PROBE_VOICES) {
  // Exercise the built SDK pooled sample adapter and real cache on the ISS.
  // The OS owns the gate/envelope after this callback; destroy is its release
  // endpoint. This is an ABI/lifetime check, not a complete sequencer boot.
  w32(0x8404fb1c,OBJECT);w32(0x84ebba70,0);
  const param=SCRATCH+0xa000,audio=SCRATCH+0xa100;
  [0.1,1/3,0,0,.7,.8,.9,.3].forEach((x,i)=>w32(param+4*i,q31(x)));
  for(let n=0;n<64;n++)w32(0x11904b00+4*n,Math.floor(261.6255653/44100*2**32));
  const slots=[];
  for(let n=0;n<6;n++) {
    const slot=call(sym(id+'_factory'),[n,0]);slots.push(slot);
    call(r32(r32(slot)+16),[slot,60+n]);
  }
  const values=[];let maxCycles=0;
  for(let n=0;n<6;n++) {
    const c0=cpu.cycles;call(r32(r32(slots[n])+8),[slots[n],audio,param]);maxCycles=Math.max(maxCycles,cpu.cycles-c0);
    values.push(Array.from({length:64},(_,i)=>bus.read32(audio+4*i)|0).some(x=>x!==0));
  }
  // Explicitly four voices for the spectral review; other capacities use the
  // same probe with PROBE_CAPACITY rather than assumptions about the SDK.
  const capacity=Number(process.env.PROBE_CAPACITY||4);
  if(values.some((x,i)=>x!==(i>=6-capacity)))throw new Error('pool ownership '+values);
  for(const slot of slots) {call(r32(r32(slot)),[slot]);call(r32(r32(slot)+8),[slot,audio,param]);
    for(let n=0;n<64;n++)if(r32(audio+4*n))throw new Error('destroyed voice sounded');}
  const reused=call(sym(id+'_factory'),[0,0]);call(r32(r32(reused)+16),[reused,60]);call(r32(r32(reused)+8),[reused,audio,param]);
  if(!Array.from({length:64},(_,i)=>r32(audio+4*i)).some(x=>x!==0))throw new Error('released slot could not be reused');
  console.log(`  PASS sample adapter: ${capacity} voices, oldest-note stealing, destroy/reuse; max callback ${maxCycles} cycles`);
}
