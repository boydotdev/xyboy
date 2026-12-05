// Task 2705: FX III / FX IV GUI role (open-xy auxfx, docs/auxfx.md) on the built firmware's GUI
// code, function by function (like tools/effects/controls.mjs): the Shift + aux picker gate, the
// picker's choice and restore, the type getter, the aux page choice, the shown values and the
// encoder turns. Part 1 stubs project storage, the picker UI and GUI->audio messages at their
// stock entry points and records them; everything between runs as built Blackfin code.
// Part 2 (task 2750) runs UNSTUBBED through the full-OS system model (runOs, boot-ROM HLE): the
// real project record, stock's turn handler and its publication, stock's effect page (21) draw
// method and its routing page (66, M2) draw method, which write their meters into a frame buffer.
// Only UI leaf primitives (widget text, widget/icon draw, number formatting, present) and the
// inter-chip queue are replaced, by recording leaf functions; a black page (8.5: the page's
// effect helper answered -1 for tracks 9-12 and the draw returned before drawing) fails here.
// Usage: node tools/fxroles/auxfx-gui.mjs <package auxfx on> <package auxfx off> <out dir>
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {createMachine} from '../xyemu/boot.mjs';
import {SP, FP, RETS} from '../xyemu/cpu.mjs';
import {ROM} from '../xyemu/rom.mjs';

const [onPkg, offPkg, out] = process.argv.slice(2);
fs.mkdirSync(out, {recursive: true});
const MARK = 0x5800, Q = v => Math.round(v * 2147483647);
const SELECTED = 0x8409d2d8, PAGE_MODE = 0x0801eea4, PICKED = 0x0801eea8;

function machine(pkg) {
  const {bus, cpu, sys} = createMachine(pkg + '/candidate/os.ldr', {role: 'gui'});
  sys.imask = 0x1f; sys.checkPending();  // function-level calls: no interrupts
  const stop = 0x7ffffff0, area = 0x8f100000, records = area + 0x1000, params = area + 0x4000, shown = area + 0x8000, ctrl = area + 0x9000;
  const log = {browser: [], engine: [], apply: [], turns: [], values: []};
  const ret = fn => c => { c.r[0] = (typeof fn === 'function' ? fn(c) : fn) >>> 0; c.pc = c.r[RETS] >>> 0; };
  const arg4 = c => bus.read32((c.r[SP] >>> 0) + 12);
  for (const [addr, fn] of Object.entries({
    0x8d585da0: c => records + 0x40 * c.r[0],               // track record (type word at +0x18)
    0x8d5846ac: c => params + 0x4000 * (c.r[0] & 15) - 0x3864 + 0x100,  // parameter record: words at +0x3864
    0x8d4dc370: c => { log.engine.push({track: c.r[0], type: c.r[1] >>> 0}); return 0; },
    0x8d4e1dec: c => { log.apply.push({track: c.r[0], effect: c.r[1]}); return 1; },
    0x8c0a1690: c => { log.browser.push({current: c.r[2] >>> 0}); return 0; },
    0x8d550288: 0, 0x8d551060: 0, 0x8c09e728: area, 0x8d4e0d60: 0,
    0x8d527198: c => 0x1000 + c.r[0],                       // effect -> page (stub: recognizable)
    0x8d5aad0c: c => (c.r[1] << 16) | c.r[2],               // shown value of (track, word)
    0x8d5ab8ec: c => { log.turns.push({track: c.r[1], word: c.r[2]}); return 0; },
    0x8c08ff3c: 0, 0x8d51e5bc: 0,
  })) cpu.traps.set(+addr, ret(fn));
  const call = (addr, args = []) => {
    cpu.r[SP] = 0x8f0ff000; cpu.r[FP] = 0; cpu.r[RETS] = stop;
    for (let i = 0; i < 3; i++) cpu.r[i] = (args[i] ?? 0) >>> 0;
    for (let i = 3; i < args.length; i++) bus.write32(0x8f0ff000 + 12 + 4 * (i - 3), args[i]);
    cpu.pc = addr; cpu.run(stop, 2e6); return cpu.r[0] >>> 0;
  };
  // A stock-role type word for the aux tracks; whatever stock stores, it must survive a round trip.
  for (const t of [8, 9, 10, 11, 12, 13]) bus.write32(records + 0x40 * t + 0x18, 0x21 + t);
  for (const t of [14, 15]) bus.write32(records + 0x40 * t + 0x18, 5);
  const word = (t, i) => bus.read32(params + 0x4000 * t + 0x100 + 4 * i) | 0;
  const type = t => bus.read32(records + 0x40 * t + 0x18) >>> 0;
  // The shown-values getter's static (0x0802e0f8, guard byte 0x0802e0b8) as stock leaves it after
  // its first use: values array at +4.
  bus.write8(0x0802e0b8, 1); bus.write32(0x0802e0f8 + 4, shown + 0x40);
  return {bus, cpu, call, log, ctrl, word, type, shown};
}

const results = {};
let m = machine(onPkg);
// 1. Gate: Shift + aux 4, 5, 7, 8 open the fx picker; aux 1-3 and 6 do not.
for (const t of [8, 9, 10, 11, 12, 13, 14, 15]) { m.log.browser.length = 0; m.call(0x8c090164, [m.ctrl, t]); results['gate_' + t] = m.log.browser.length === 1; }
assert.deepEqual([8, 9, 10, 11, 12, 13, 14, 15].map(t => results['gate_' + t]), [false, false, false, true, true, false, true, true]);
console.log('PASS gate: picker on aux 4, 5, 7, 8 only');


// 2. Choice: FX I/II keep stock's apply; aux 5 -> FX III (dist), switch to reverb, restore.
const pick = (t, id) => { m.bus.write8(SELECTED, t); m.bus.write32(PICKED, id); try { return m.call(0x8c090b70, [m.ctrl]); } catch (e) { console.log("pick failed", t, id); throw e; } };
pick(14, 11); assert.deepEqual(m.log.apply, [{track: 14, effect: 11}], 'FX I choice is stock');
const stock12 = m.type(12);
pick(12, 14);
assert.equal(m.type(12), (stock12 << 16 | MARK | 14) >>> 0, 'FX III type: stock type kept in the upper half');
assert.deepEqual(m.log.engine.at(-1), {track: 12, type: m.type(12)}, '0xa0 sent with the FX role');
assert.deepEqual(Array.from({length: 8}, (_, i) => m.word(12, 48 + i)), Array(8).fill(Q(.5)), 'controls start centred');
assert.equal(m.word(12, 40), Q(.5)); assert.equal(m.word(12, 41), 0x5999999a, 'stock return level 0.7');
for (let i = 0; i < 32; i++) assert.equal(m.word(12, i), 0, 'stock audio words untouched');
pick(12, 5); assert.equal(m.type(12), (stock12 << 16 | MARK | 5) >>> 0, 'switch effect keeps the stash');
// 3. Getter: the GUI sees the effect, as on FX I/II; the stock role is untouched.
assert.equal(m.call(0x8d585eb4, [12]), 5); assert.equal(m.call(0x8d585eb4, [11]), m.type(11)); assert.equal(m.call(0x8d585eb4, [14]), 5);
// The picker opens on the current effect.
m.log.browser.length = 0; m.call(0x8c090164, [m.ctrl, 12]); assert.equal(m.log.browser[0].current, 5, 'picker highlights FX III effect');
// 4. Pages: M1 of aux 5 in FX role is the effect's page; M2 stays routing; aux 4 stays CV.
const page = (t, mode) => { m.bus.write8(SELECTED, t); m.bus.write32(PAGE_MODE, mode); return m.call(0x8c090094, [0, 0, mode]); };
results.pages = {fx3_m1: page(12, 0), fx3_m2: page(12, 1), cv_m1: page(11, 0), fx1_m1: page(14, 0)};
assert.equal(results.pages.fx3_m1, 0x1000 + 5); assert.equal(results.pages.fx3_m2, 66); assert.equal(results.pages.cv_m1, 62); assert.equal(results.pages.fx1_m1, 0x1000 + 5);
// 5. Shown values: words 48..55 in FX role, stock words for CV.
const values = t => { const s = m.call(0x8d4d7c60, [t]); const p = m.bus.read32(s + 4); return Array.from({length: 8}, (_, i) => m.bus.read32(p + 4 * i) >>> 0); };
assert.deepEqual(values(12), Array.from({length: 8}, (_, i) => (12 << 16 | (48 + i)) >>> 0), 'FX III page shows words 48..55');
assert.deepEqual(values(11), Array.from({length: 8}, (_, i) => (11 << 16 | i) >>> 0), 'CV page shows its stock words');
// 6. Turns: M1 encoders edit words 48..51; FX III M2 stays stock (instrument word 20).
const turn = (t, mode, enc, shiftRow = 0) => { m.log.turns.length = 0; m.bus.write8(SELECTED, t); m.bus.write32(PAGE_MODE, mode); m.bus.write32(m.ctrl + 0x10, shiftRow); m.call(0x8c090564, [m.ctrl, enc, 0x8f0fe000]); return m.log.turns.slice(); };
assert.deepEqual([0, 1, 2, 3].map(e => turn(12, 0, e)[0]), [0, 1, 2, 3].map(e => ({track: 12, word: 48 + e})));
assert.deepEqual(turn(12, 1, 2), [{track: 2, word: 20}], 'FX III sends are instrument word 20 (stock routing page)');
// 7. FX IV on aux 4: M2 edits CV word 32 + instrument, both rows.
pick(11, 12);
assert.equal(m.type(11), (0x21 + 11 << 16 | MARK | 12) >>> 0);
assert.deepEqual(turn(11, 1, 1), [{track: 11, word: 33}]); assert.deepEqual(turn(11, 1, 3, 1), [{track: 11, word: 39}]);
assert.deepEqual(turn(11, 0, 0), [{track: 11, word: 48}]);
// 8. Restore: the effect a track has, chosen again, returns the stock role and type exactly.
pick(12, 5); assert.equal(m.type(12), stock12, 'FX III restored to the stock type');
assert.deepEqual(m.log.engine.at(-1), {track: 12, type: stock12});
assert.equal(page(12, 0), 63, 'audio page back'); assert.deepEqual(values(12), Array.from({length: 8}, (_, i) => (12 << 16 | i) >>> 0));
const stockTurn = turn(12, 0, 0); assert(!stockTurn.some(x => x.word >= 48), 'stock-role turns never reach FX words');
pick(11, 12); assert.equal(m.type(11), 0x21 + 11);
results.restore = true;

// 9. Without the option the same GUI code is stock: aux 4/5 never open the picker.
const o = machine(offPkg);
assert.deepEqual([11, 12].map(t => { o.log.browser.length = 0; o.call(0x8c090164, [o.ctrl, t]); return o.log.browser.length; }), [0, 0]);
results.off_build_gate_closed = true;

// ---- Part 2: unstubbed (task 2750) ----
// The boot ROM's 64-bit shift (parameter-lock bitmasks, 1 << word), met by stock's turn handler.
ROM[0x04022340] ??= ['shl64: R1:R0 = R1:R0 << R2', 'likely', (r) => { const v = ((BigInt(r[1] >>> 0) << 32n) | BigInt(r[0] >>> 0)) << BigInt(r[2] & 63); r[0] = Number(BigInt.asUintN(32, v)); r[1] = Number(BigInt.asUintN(32, v >> 32n)); return 10; }];
const PROJ = 0x85106258, SCREEN_TRACK = 0x84036350, HELD_STEP = 0x86be3d84, FRAME = 0x86c0f994, CONTROLLER = 0x08015170;
const FILL = 0x1234, FB = 0x8f600000;
function full(pkg) {
  const {bus, cpu, sys} = createMachine(pkg + '/candidate/os.ldr', {role: 'gui'});
  sys.imask = 0x1f; sys.checkPending();
  const STOP = 0x7ffffff0;
  const call = (addr, args = []) => {
    cpu.r[SP] = 0x8f0ff000; cpu.r[FP] = 0; cpu.r[RETS] = STOP;
    for (let i = 0; i < 3; i++) cpu.r[i] = (args[i] ?? 0) >>> 0;
    cpu.pc = addr; cpu.stopPc = STOP; cpu.runOs(2e7);
    assert.equal(cpu.pc, STOP, 'returned from ' + addr.toString(16));
    return cpu.r[0] >>> 0;
  };
  // Leaf functions: the decode cache is consulted first, so an entry runs `fn` and returns.
  const leaf = (addr, fn) => cpu.cache.set(addr, {len: 2, cyc: 1, par: false, ex: (c, r) => { const v = fn(c); r[0] = (v ?? 0) >>> 0; c.npc = r[RETS] >>> 0; }});
  const str = a => { let s = ''; try { for (let i = 0; i < 32 && bus.read8(a + i); i++) s += String.fromCharCode(bus.read8(a + i)); } catch (e) {} return s; };
  const log = [];
  leaf(0x8d5ff080, c => { log.push('text ' + str(c.r[1])); });                   // widget text
  leaf(0x8d5ee7de, () => { log.push('widget'); });                              // widget draw
  leaf(0x8d51fa40, () => { log.push('icon'); });
  leaf(0x8d5fcf88, () => { log.push('bar'); });
  leaf(0x8d51f254, () => { log.push('present'); });
  leaf(0x8c04c4b0, c => { const v = bus.read32((c.r[SP] >>> 0) + 12) | 0, t = String(v).slice(0, Math.max(0, (c.r[1] | 0) - 1)); for (let i = 0; i < t.length; i++) bus.write8(c.r[0] + i, t.charCodeAt(i)); bus.write8(c.r[0] + t.length, 0); return t.length; });
  const sent = [];
  leaf(0x11a00ed8, c => { const p = c.r[2] >>> 0; sent.push({type: c.r[1] >>> 0, track: bus.read8(p), word: bus.read8(p + 1), value: (bus.read16(p + 2) | bus.read16(p + 4) << 16) | 0}); return 1; });
  // The project: one pattern per track (stock asserts the current one exists), no step held.
  for (let t = 0; t < 16; t++) bus.write32(PROJ + 0xd7c + t * 343876 + 343872, 1);
  bus.write32(HELD_STEP, 0xffffffff);
  const record = t => call(0x8d585da0, [t]);
  const words = t => call(0x8d5846ac, [t]) + 0x3864;
  const select = t => { bus.write8(SELECTED, t); bus.write32(SCREEN_TRACK, t); };
  const setType = (t, type) => bus.write32(record(t) + 0x18, type);
  const frame = () => { bus.write32(FRAME, FB); for (let i = 0; i < 480 * 240; i++) bus.write16(FB + 2 * i, FILL); };
  const pixels = () => { let n = 0; for (let i = 0; i < 480 * 240; i++) if (bus.read16(FB + 2 * i) !== FILL) n++; return n; };
  // A page object from its stock singleton; widget pointers it would load from SVG point at scratch.
  const page = (getter, limit) => {
    const o = call(getter);
    for (let i = 0; 0x18 + 4 * i < limit; i++) if (!bus.read32(o + 0x18 + 4 * i)) bus.write32(o + 0x18 + 4 * i, 0x8f200000 + 0x1000 * i);
    for (let i = 0; i < 0x40; i++) for (let j = 0; j < 0x100; j++) if (!bus.read32(0x8f200000 + 0x1000 * i + 4 * j)) bus.write32(0x8f200000 + 0x1000 * i + 4 * j, 0x8f400000 + 0x1000 * i);
    return o;
  };
  return {bus, cpu, call, log, sent, record, words, select, setType, frame, pixels, page, str};
}
const STOCK_CV = 0x21, STOCK_AUDIO = 0x22;
const fx = (stockType, effect) => ((stockType << 16) | MARK | effect) >>> 0;
results.unstubbed = {};
for (const [label, pkg] of [['on', onPkg], ['off', offPkg]]) {
  const u = full(pkg);
  const draw21 = (track) => {
    u.select(track); u.frame(); u.log.length = 0;
    const o = u.page(0x8d53a868, 0x120);
    u.call(0x8d53a9cc, [o]);
    return {log: u.log.slice(), pixels: u.pixels(), texts: u.log.filter(x => x.startsWith('text')).length};
  };
  const effects = {delay: 0, reverb: 5, chorus: 12, dist: 14, lofi: 15, ott: 11, compactor: 21};
  const rows = {};
  for (const [name, id] of Object.entries(effects)) {
    u.setType(14, id); u.setType(12, fx(STOCK_AUDIO, id)); u.setType(11, fx(STOCK_CV, id));
    const fx1 = draw21(14), three = draw21(12), four = draw21(11);
    rows[name] = {fx1: {texts: fx1.texts, pixels: fx1.pixels}, fx3: {texts: three.texts, pixels: three.pixels}, fx4: {texts: four.texts, pixels: four.pixels}};
    assert(fx1.texts > 0 && fx1.pixels > 0, 'FX I page draws ' + name);
    if (label === 'on') {
      // FX III/IV draw the page as FX I does: the same widgets, titles, values and meter pixels.
      for (const r of [three, four]) {
        assert.equal(r.texts, fx1.texts, name + ': FX III/IV page sets every title and value');
        assert.deepEqual(r.log.map(x => x.split(' ')[0]), fx1.log.map(x => x.split(' ')[0]), name + ': same draw sequence as FX I');
        assert.equal(r.pixels, fx1.pixels, name + ': meters drawn into the frame buffer');
      }
      // The page's effect helpers answer the effect (21, 6, 5), and its title helper names it as for FX I.
      for (const t of [11, 12]) {
        for (const h of [0x8d53a92c, 0x8d537ed4, 0x8d53b234]) assert.equal(u.call(h, [t]) | 0, id, 'effect helper ' + h.toString(16));
        assert.equal(u.call(0x8d53a972, [t]), u.call(0x8d53a972, [14]), 'title helper names the effect');
      }
    } else {
      // Without the option a type word on 11/12 is ignored, as stock: the page draws nothing.
      assert(three.texts === 0 && three.pixels === 0 && four.pixels === 0);
    }
  }
  // Stock role: the helpers keep stock's answer (-1, nothing drawn) and every other track is stock.
  u.setType(12, STOCK_AUDIO); u.setType(11, STOCK_CV);
  for (const t of [11, 12]) { assert.equal(u.call(0x8d53a92c, [t]) | 0, -1); assert.equal(draw21(t).pixels, 0, 'stock role draws nothing on page 21, as stock'); }
  for (const t of [0, 3, 8, 13, 15]) assert.equal(u.call(0x8d53a92c, [t]), u.call(0x8d537ed4, [t]));
  results.unstubbed[label] = {effect_page: rows};
  if (label === 'off') break;

  // Routing page (66, M2): FX III shows each instrument's word 20, FX IV the CV track's words 32..39.
  const q = v => Math.round(v * 0x7fffffff);
  for (let i = 0; i < 8; i++) { u.bus.write32(u.words(i) + 4 * 19, q(0.03 * (i + 1))); u.bus.write32(u.words(i) + 4 * 20, q(0.1 * (i + 1))); u.bus.write32(u.words(11) + 4 * (32 + i), q(0.11 * (i + 1))); }
  const draw66 = (track) => { u.select(track); u.frame(); u.log.length = 0; const o = u.page(0x8d5543f4, 0x110); u.call(0x8d5544bc, [o]); return u.log.slice(); };
  const levels = log => log.filter(x => /^text \d+$/.test(x)).map(x => +x.slice(5));
  u.setType(12, fx(STOCK_AUDIO, 5)); u.setType(11, fx(STOCK_CV, 5));
  const r3 = draw66(12), r4 = draw66(11);
  assert.deepEqual(levels(r3), [9, 19, 29, 39, 50, 59, 69, 79], 'FX III M2: instrument word 20');
  assert.deepEqual(levels(r4), [10, 21, 32, 43, 54, 65, 76, 87], 'FX IV M2: CV words 32..39');
  assert.equal(r4.filter(x => x === 'bar').length, 8, 'FX IV M2: eight level bars');
  u.setType(11, STOCK_CV);
  assert.deepEqual(levels(draw66(11)), [], 'CV stock role: routing page as stock (no levels)');
  results.unstubbed.routing = {fx3: levels(r3), fx4: levels(r4)};

  // Turns through stock's handler and its publication (0xa1 to the audio role).
  const ev = 0x8f0fe000; u.bus.write32(ev, 1 << 24); u.bus.write32(ev + 4, 0); u.bus.write32(ev + 8, 0);
  const value = (t, w) => u.bus.read32(u.words(t) + 4 * w) | 0;
  const turnU = (t, mode, enc, row, watch) => {
    u.select(t); u.bus.write32(PAGE_MODE, mode); u.bus.write32(CONTROLLER + 0x10, row); u.sent.length = 0;
    const before = watch.map(([tt, w]) => value(tt, w)); u.call(0x8c090564, [CONTROLLER, enc, ev]);
    return {steps: watch.map(([tt, w], i) => (value(tt, w) - before[i]) / (1 << 24)), sent: u.sent.slice()};
  };
  u.setType(11, fx(STOCK_CV, 5));
  const m1 = turnU(12, 0, 1, 0, [[12, 49]]);
  assert.deepEqual(m1.steps, [1]); assert.deepEqual(m1.sent.map(x => [x.type, x.track, x.word]), [[0xa1, 12, 49]], 'FX III M1 turn published');
  const sends4 = [];
  for (let i = 0; i < 8; i++) {
    const r = turnU(11, 1, i & 3, i >> 2, [[11, 32 + i]]);
    sends4.push(r.steps[0]);
    assert.deepEqual(r.sent.map(x => [x.type, x.track, x.word, x.value]), [[0xa1, 11, 32 + i, value(11, 32 + i)]], 'FX IV send published');
  }
  assert.deepEqual(sends4, Array(8).fill(1), 'all eight FX IV sends step alike (stock halves words 32..35)');
  const m2 = turnU(12, 1, 2, 0, [[2, 20]]);
  assert.deepEqual(m2.steps, [1]); assert.deepEqual(m2.sent.map(x => [x.track, x.word]), [[2, 20]], 'FX III M2 edits instrument word 20');
  results.unstubbed.turns = {fx3_m1: m1.steps, fx4_sends: sends4, fx3_m2: m2.steps};
}
console.log('PASS unstubbed: effect page draws for FX III/IV like FX I (7 effects), routing page levels, turns published', JSON.stringify(results.unstubbed.routing));
fs.writeFileSync(out + '/auxfx-gui.json', JSON.stringify({results, engine_messages: m.log.engine}, null, 2));
console.log('ALL PASS', JSON.stringify(results));
