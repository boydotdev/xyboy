// xyemu harness: link one machine exactly as the builder does (src/core.js linkMachines,
// module_base, relocations), load it into the ISS with a mock OS, and drive the voice /
// effect / display ABIs from docs/abi.md.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { validateKit, linkMachines, alignUp, selectedServices, base64ToBytes } from '../../src/core.js';
import { Cpu, EmuError, SP, RETS } from './cpu.mjs';
import { Memory } from './memory.mjs';

export const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
export const BLOCK = 64, RATE = 44100, OS_VOICES = 27;
export const PITCH_ADDR = 0x11904b00;          // OS 1.2.0 per-voice pitch block (L1)
const L1_BASE = 0x11900000, L1_SIZE = 0x8000;
const HARNESS_BASE = 0x11a00000, HARNESS_SIZE = 0x40000; // emulator-owned: stack + IO buffers
const STOP = 0xfffffff0;                        // return sentinel placed in RETS

export async function loadKit(file = path.join(root, 'build/kit.json')) {
  if (!fs.existsSync(file)) throw new Error(`${path.relative(process.cwd(), file)} missing — run \`make kit\` first`);
  return validateKit(JSON.parse(fs.readFileSync(file, 'utf8')));
}

// Section placement, replicated from linkMachines so local symbols can be named too
// (checked against the linker's own global addresses).
function placeSections(kit, ids) {
  const sel = new Set(ids);
  const services = selectedServices(kit.profile, kit.machines.filter((m) => sel.has(m.id)));
  const objects = kit.objects.filter((o) => (o.owner === null ? !o.service || services.has(o.service) : sel.has(o.owner)));
  const at = new Map();
  let f = kit.profile.module_base;
  for (const group of ['text', 'rodata', 'data', 'bss']) {
    const list = objects.flatMap((o) => o.sections.filter((s) => s.group === group).map((s) => ({ o, s })));
    f = alignUp(f, Math.max(group === 'text' ? 1 : 4, ...list.map(({ s }) => s.alignment)));
    for (const { o, s } of list) { f = alignUp(f, s.alignment); at.set(o.name + ':' + s.index, f); f += s.size; }
  }
  return { objects, at, end: f };
}

export class Machine {
  constructor(kit, id, opts = {}) {
    const m = kit.machines.find((x) => x.id === id);
    if (!m) throw new Error(`unknown machine ${id} (kit has: ${kit.machines.map((x) => x.id).join(', ')})`);
    this.kit = kit; this.m = m; this.id = id; this.prefix = m.prefix ?? id;
    this.link = linkMachines(kit, [id]);
    const base = kit.profile.module_base;
    this.base = base;

    // Symbols (globals from the linker, locals from replicated placement).
    const { objects, at, end } = placeSections(kit, [id]);
    this.symbols = new Map();
    this.funcs = [];
    for (const o of objects)
      for (const s of o.symbols) {
        if (!s.section || !s.name || s.section === 65521 || s.type === 4 || s.type === 3) continue;
        const a = at.get(o.name + ':' + s.section);
        if (a === undefined) continue;
        const addr = a + s.value;
        if (s.binding === 1 && this.link.globals.get(s.name) !== addr)
          throw new Error(`symbol placement drifted from linkMachines for ${s.name}`);
        if (!this.symbols.has(s.name)) this.symbols.set(s.name, addr);
        if (s.type === 2) this.funcs.push({ name: s.name, addr, size: s.size, owner: o.owner ?? 'sdk' });
      }
    this.funcs.sort((a, b) => a.addr - b.addr);
    this.footprint = end - base;

    // Memory: the module reservation (BSS zero, like the stock heap fill), L1 pitch block,
    // and an emulator-owned harness region for the stack and IO buffers.
    this.mem = new Memory();
    const mod = this.mem.map('module', base, kit.profile.reserved_bytes);
    mod.u8.set(this.link.module, 0);
    this.mem.map('l1', L1_BASE, L1_SIZE);
    this.mem.map('harness', HARNESS_BASE, HARNESS_SIZE);
    this.heap = HARNESS_BASE;
    this.stackTop = HARNESS_BASE + HARNESS_SIZE - 64;
    this.cpu = new Cpu(this.mem);
    this.cpu.symbolize = (pc) => this.symbolize(pc);
    this.os = installOs(this);
    this.calls = 0;
  }
  sym(name) {
    const v = this.symbols.get(name) ?? this.link.globals.get(name);
    if (v === undefined) throw new Error(`${this.id}: symbol ${name} not in the linked module`);
    return v;
  }
  has(name) { return this.symbols.has(name) || this.link.globals.has(name); }
  symbolize(pc) {
    let lo = 0, hi = this.funcs.length - 1, best = null;
    while (lo <= hi) { const mid = (lo + hi) >> 1; if (this.funcs[mid].addr <= pc) { best = this.funcs[mid]; lo = mid + 1; } else hi = mid - 1; }
    if (best && pc < best.addr + Math.max(best.size, 2)) return `${best.name}+0x${(pc - best.addr).toString(16)}`;
    if (pc >= this.base && pc < this.base + this.kit.profile.reserved_bytes) return `module+0x${(pc - this.base).toString(16)}`;
    return `0x${(pc >>> 0).toString(16)}`;
  }
  alloc(bytes, align = 4) {
    const a = alignUp(this.heap, align);
    this.heap = a + bytes;
    if (this.heap > this.stackTop - 0x8000) throw new Error('harness memory exhausted');
    return a;
  }
  // Call a function with the Blackfin C ABI (R0-R2, then stack words after a 12-byte
  // argument home area). Returns {r0, cycles, insns}.
  call(addr, args = [], maxInsns) {
    const cpu = this.cpu, r = cpu.r;
    let sp = this.stackTop - 4 * Math.max(0, args.length - 3) - 12;
    sp &= ~3;
    for (let i = 3; i < args.length; i++) this.mem.write32(sp + 12 + 4 * (i - 3), args[i]);
    for (let i = 0; i < 3; i++) r[i] = args[i] ?? 0;
    r[SP] = sp; r[RETS] = STOP; cpu.pc = addr >>> 0;
    const c0 = cpu.cycles, i0 = cpu.insns;
    cpu.run(STOP, maxInsns);
    if (r[SP] !== sp) throw new EmuError(`stack imbalance after ${this.symbolize(addr)}: SP ${r[SP].toString(16)} != ${sp.toString(16)}`);
    this.calls++;
    return { r0: r[0], cycles: cpu.cycles - c0, insns: cpu.insns - i0 };
  }
}

// ---------------------------------------------------------------- mock OS
// The OS 1.2.0 entry points and tables machine-side code reaches, as high-level traps and
// small zeroed data windows. Anything else faults with the caller named. Addresses come from
// the shipped SDK's registry tables (kEngines/kEffects/kPages in sdk/registration_stock.o)
// and docs/abi.md; what the stock functions do is modelled from how the SDK calls them.
const OS = {
  nameWindow: 0x846e9000, guiWindow: 0x84ebb000, windowBytes: 0x2000,
  engineNames: 0x846e9f4c, effectNames: 0x846e9f34, effectTable: 0x846e9f58, guiReady: 0x84ebbf84,
  engineLookup: 0x8d506688, effectLookup: 0x8d506764, engineAdd: 0x8d505ecc, effectAdd: 0x8d506054,
  screenSlots: 0x8d51fbb4, screenBaseCtor: 0x8d51fc7c, engineNone: 33, effectNone: 19,
};
function installOs(machine) {
  const os = { log: [], guiRole: 0, engines: new Map(), effects: new Map() };
  const { mem, cpu } = machine;
  const trap = (addr, name, fn) => cpu.traps.set(addr >>> 0, (c) => {
    os.log.push(name);
    const ret = fn(c.r);
    if (ret !== undefined) c.r[0] = ret;
    c.cycles += 5; // call + return; the OS's own work is not modelled
    c.pc = c.r[RETS];
  });
  const defs = machine.kit.definitions;
  if (defs.stock_gui_role !== undefined) trap(defs.stock_gui_role, 'stock_gui_role', () => os.guiRole);
  if (defs.stock_catalog_insert !== undefined) trap(defs.stock_catalog_insert, 'stock_catalog_insert', () => 0);
  cpu.traps.set(STOP, () => { throw new EmuError('return sentinel reached outside run'); });

  mem.map('os-names', OS.nameWindow, OS.windowBytes);
  mem.map('os-gui', OS.guiWindow, OS.windowBytes);
  mem.write32(OS.engineNames + 4, 1); // "name table ready"
  mem.write32(OS.effectNames + 4, 1);
  const pr = machine.kit.profile;
  const slotTable = pr.module_base + pr.reserved_bytes - pr.table_bytes; // 0x8d4cfd60: 128 screen slots
  const engineTable = slotTable + 128 * 4;                                 // 0x8d4cff60: 63 x 48-byte entries
  const stockString = (p) => { // {?, inline chars[16] | ptr, ..., len @0x14, capacity @0x18}
    const len = mem.read32(p + 0x14), cap = mem.read32(p + 0x18);
    const at = cap <= 15 ? p + 4 : mem.read32(p + 4);
    return Buffer.from(mem.bytes(at, len)).toString('latin1');
  };
  const cstr = (p) => { let s = ''; for (let i = 0; i < 32; i++) { const b = mem.read8(p + i); if (!b) break; s += String.fromCharCode(b); } return s; };
  const writeEntry = (table, id, name, factory, paramName, flags, page) => {
    const e = table + id * 48;
    mem.write32(e, factory); mem.write32(e + 4, paramName); mem.write32(e + 8, flags); mem.write32(e + 12, page);
    const b = Buffer.from(name, 'latin1');
    for (let i = 0; i < 32; i++) mem.write8(e + 16 + i, i < b.length ? b[i] : 0);
  };
  trap(OS.engineLookup, 'engine_lookup', (r) => os.engines.get(stockString(r[0])) ?? OS.engineNone);
  trap(OS.effectLookup, 'effect_lookup', (r) => os.effects.get(stockString(r[0])) ?? OS.effectNone);
  trap(OS.engineAdd, 'engine_add', (r) => { // (id, name, factory, [sp+12] parameter_name, [sp+16] flags, [sp+20] page)
    const sp = r[SP], name = cstr(r[1]);
    writeEntry(engineTable, r[0], name, r[2], mem.read32(sp + 12), mem.read32(sp + 16), mem.read32(sp + 20));
    os.engines.set(name, r[0]);
  });
  trap(OS.effectAdd, 'effect_add', (r) => { // (id, name, factory, [sp+12] parameter_name, [sp+16] page)
    const sp = r[SP], name = cstr(r[1]);
    writeEntry(OS.effectTable, r[0], name, r[2], mem.read32(sp + 12), 0, mem.read32(sp + 16));
    os.effects.set(name, r[0]);
  });
  trap(OS.screenSlots, 'screen_slots', () => slotTable); // as kPages[2]
  // Stock GUI-object base constructor (state, page, asset): modelled as storing exactly what
  // registry::add_screen / ready check: the page's slot points at the object, state[1] =
  // asset, state[3] = page, state[2] and state[4] = nonzero OS handles (contents OS-private).
  trap(OS.screenBaseCtor, 'screen_base_ctor', (r) => {
    mem.write32(r[0] + 4, r[2]); mem.write32(r[0] + 8, 0x05c2ee08); mem.write32(r[0] + 12, r[1]); mem.write32(r[0] + 16, 0x05c2ee10);
    if (r[1] < 128) mem.write32(slotTable + 4 * r[1], r[0]);
    return r[0];
  });
  os.engineTable = engineTable;
  os.setGuiReady = (on) => mem.write8(OS.guiReady, on ? 1 : 0);
  return os;
}

// Boot the way the profile hooks do: audio role (effects, then engines), then GUI role
// (screens, then engines again → "already present"). Reports each step's return code.
export function boot(machine) {
  const os = machine.os, p = machine.prefix, out = { steps: [] };
  const step = (name, fn) => {
    const { r0, cycles } = machine.call(machine.sym(fn));
    out.steps.push({ name, fn, result: r0 | 0, cycles });
    return r0 | 0;
  };
  os.guiRole = 0;
  step('audio-role startup', 'sdk_startup_synth');
  os.guiRole = 1; os.setGuiReady(true);
  step('GUI-role startup', 'sdk_startup_screen');
  if (machine.m.kind === 'effect') step('ready', `${p}_ready`);
  else {
    step('register (again)', `${p}_register`);
    step('ready', `${p}_ready`);
  }
  const m = machine.mem;
  if (machine.m.kind !== 'effect') {
    const id = machine.m.identity.engine, e = os.engineTable + id * 48;
    let name = ''; for (let i = 0; i < 32; i++) { const b = m.read8(e + 16 + i); if (!b) break; name += String.fromCharCode(b); }
    out.entry = { id, name, factory: machine.symbolize(m.read32(e)), parameterName: machine.symbolize(m.read32(e + 4)), flags: m.read32(e + 8), page: m.read32(e + 12) };
  } else {
    out.entry = { id: machine.m.identity.effect, name: [...os.effects].find(([, v]) => v === machine.m.identity.effect)?.[0] ?? null };
  }
  out.osCalls = [...new Set(os.log)];
  return out;
}

// ---------------------------------------------------------------- synth voices
// The OS allocates 27 voice objects at boot and passes the slot index to the factory;
// render(self, out[64], params[8]) reads its pitch block from L1 0x11904b00.
export class SynthHost {
  constructor(machine) {
    if (machine.m.kind !== 'synth') throw new Error(`${machine.id} is a ${machine.m.kind}, not a synth`);
    this.mc = machine;
    const p = machine.prefix;
    this.factory = machine.sym(`${p}_factory`);
    this.out = machine.alloc(2 * BLOCK * 4);  // a stereo voice (method +32 = 1, #2757) writes 128 words
    this.params = machine.alloc(8 * 4);
    this.voices = [];
    this.factoryCycles = [];
    for (let slot = 0; slot < OS_VOICES; slot++) this.voices.push(this.create(slot));
  }
  create(slot) {
    const { r0, cycles } = this.mc.call(this.factory, [slot]);
    if (!r0) throw new EmuError(`${this.mc.id}_factory(${slot}) returned null — the OS would store it and crash later`);
    this.factoryCycles[slot] = cycles;
    const vt = this.mc.mem.read32(r0);
    // Method +32: stock's stereo voice flag (1 = 64 interleaved L/R frames).
    const channels = this.mc.call(this.mc.mem.read32(vt + 32), [r0]).r0 ? 2 : 1;
    return { slot, obj: r0, vt, channels, render: this.mc.mem.read32(vt + 8), start: this.mc.mem.read32(vt + 16), destroy: this.mc.mem.read32(vt) };
  }
  setParams(words) { for (let i = 0; i < 8; i++) this.mc.mem.write32(this.params + 4 * i, words[i] ?? 0); }
  reinit(v) { this.mc.call(v.destroy, [v.obj]); Object.assign(v, this.create(v.slot)); }
  start(v) { return this.mc.call(v.start, [v.obj]).cycles; }
  destroy(v) { return this.mc.call(v.destroy, [v.obj]).cycles; }
  // Render one block for voice v with a per-frame phase increment array (or constant).
  render(v, increments) {
    const mem = this.mc.mem;
    for (let i = 0; i < BLOCK; i++) mem.write32(PITCH_ADDR + 4 * i, typeof increments === 'number' ? increments : increments[i]);
    for (let i = 0; i < 2 * BLOCK; i++) mem.write32(this.out + 4 * i, 0);
    const { cycles, insns } = this.mc.call(v.render, [v.obj, this.out, this.params]);
    return { out: mem.int32s(this.out, BLOCK * v.channels), channels: v.channels, cycles, insns };
  }
}

// ---------------------------------------------------------------- effects
// <id>_fx_factory(storage) constructs in place; vtable[4] = process(self, a, b, params)
// over 64 frames in place; vtable[7] = dry_level(self, params).
export class EffectHost {
  constructor(machine, storageBytes = 256) {
    if (machine.m.kind !== 'effect') throw new Error(`${machine.id} is not an effect`);
    this.mc = machine;
    this.storage = machine.alloc(storageBytes, 8);
    this.a = machine.alloc(BLOCK * 4);
    this.b = machine.alloc(BLOCK * 4);
    this.params = machine.alloc(32);
    const { r0, cycles } = machine.call(machine.sym(`${machine.prefix}_fx_factory`), [this.storage]);
    if (r0 !== this.storage) throw new EmuError(`fx_factory returned 0x${r0.toString(16)}, expected the storage pointer`);
    this.factoryCycles = cycles;
    // Bytes the constructor touched (vtable + state): report so the OS storage limit can be checked.
    const u = machine.mem.bytes(this.storage, storageBytes);
    let used = 0; for (let i = 0; i < u.length; i++) if (u[i]) used = i + 1;
    this.constructedBytes = used;
    this.vt = machine.mem.read32(this.storage);
    this.process = machine.mem.read32(this.vt + 16);
    this.dry = machine.mem.read32(this.vt + 28);
  }
  setParams(words) { for (let i = 0; i < 8; i++) this.mc.mem.write32(this.params + 4 * i, words[i] ?? 0); }
  run(left, right) {
    const mem = this.mc.mem;
    for (let i = 0; i < BLOCK; i++) { mem.write32(this.a + 4 * i, left[i]); mem.write32(this.b + 4 * i, right[i]); }
    const { cycles, insns } = this.mc.call(this.process, [this.storage, this.a, this.b, this.params]);
    const dry = this.mc.call(this.dry, [this.storage, this.params]).r0;
    return { a: mem.int32s(this.a, BLOCK), b: mem.int32s(this.b, BLOCK), dry, cycles, insns };
  }
}

// ---------------------------------------------------------------- displays
// The screen's display kernel (the same C++ the preview WASM carries): drawing machines
// export _<id>_display_reset(state, frame) / _render(state, input, frame) /
// _validate(frame); segment machines export _<id>_display_render(input, frame).
// Sizes come from the preview WASM metadata of the same machine.
export class DisplayHost {
  constructor(machine, layout) {
    this.mc = machine; this.layout = layout;
    const p = '_' + machine.prefix + '_display_';
    this.kind = layout.kind;
    this.input = machine.alloc(layout.inputBytes);
    this.frame = machine.alloc(layout.frameBytes);
    if (this.kind === 'drawing') {
      this.state = machine.alloc(layout.stateBytes);
      this.fnRender = machine.sym(p + 'render');
      this.fnValidate = machine.has(p + 'validate') ? machine.sym(p + 'validate') : null;
      if (machine.has(p + 'reset')) machine.call(machine.sym(p + 'reset'), [this.state, this.frame]);
    } else this.fnRender = machine.sym(p + 'render');
  }
  tick(words) {
    const mem = this.mc.mem;
    words.forEach((w, i) => mem.write32(this.input + 4 * i, w >>> 0));
    let res;
    if (this.kind === 'drawing') {
      res = this.mc.call(this.fnRender, [this.state, this.input, this.frame]);
      if (this.fnValidate && this.mc.call(this.fnValidate, [this.frame]).r0 === 0) throw new EmuError('display emitted an invalid drawing frame');
    } else {
      res = this.mc.call(this.fnRender, [this.input, this.frame]);
      if (res.r0 !== 1) throw new EmuError('segment display returned ' + res.r0);
    }
    return { frame: mem.int32s(this.frame, this.layout.frameBytes / 4), cycles: res.cycles };
  }
}

export const previewWasm = (m) => (m.preview?.wasm ? base64ToBytes(m.preview.wasm) : null);
