// Native Blackfin display frames for tools/screens: runs a machine's display() compiled with
// the SDK's native flags (screens.py builds mod.bin/syms.txt as bin/cycles does) on the
// BF707 ISS (tools/xyemu/cpu.mjs), over the same input stream as `host display`, and writes
// the same FRAMES format plus per-call cycle counts.
//   node native.mjs BUILD_DIR STREAM FRAMES CYCLES_JSON FRAME_BYTES STATE_BYTES
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url));
const { Cpu, SP, RETS } = await import(path.join(here, '../xyemu/cpu.mjs'));
const { Memory } = await import(path.join(here, '../xyemu/memory.mjs'));
const [build, streamPath, framesPath, cyclesPath, frameBytesArg, stateBytesArg] = process.argv.slice(2);
const frameBytes = +frameBytesArg, stateBytes = +stateBytesArg;
const syms = new Map();
for (const l of fs.readFileSync(path.join(build, 'syms.txt'), 'utf8').split('\n')) {
  const t = l.trim().split(/\s+/);
  if (t.length >= 4) syms.set(t[t.length - 1], parseInt(t[0], 16));
}
const sym = (s) => { if (syms.has(s)) return syms.get(s); throw new Error('missing symbol ' + s); };
const BASE = 0x8d44a000, HB = 0x11a00000, HS = 0x80000, STOP = 0xfffffff0;
const mod = fs.readFileSync(path.join(build, 'mod.bin'));
const mem = new Memory();
mem.map('module', BASE, Math.max(0x80000, (mod.length + 0xffff) & ~0xffff)).u8.set(mod, 0);
mem.map('harness', HB, HS);
const cpu = new Cpu(mem);
cpu.traps.set(STOP, () => { throw new Error('return sentinel reached outside a call'); });
const top = HB + HS - 64;
const call = (addr, args) => {
  const r = cpu.r, sp = (top - 12) & ~3;
  for (let i = 0; i < 3; i++) r[i] = args[i] ?? 0;
  r[SP] = sp; r[RETS] = STOP; cpu.pc = addr >>> 0;
  const c0 = cpu.cycles, i0 = cpu.insns;
  cpu.run(STOP);
  return { cycles: cpu.cycles - c0, insns: cpu.insns - i0, r0: r[0] };
};
let heap = HB;
const alloc = (n) => { const a = (heap + 7) & ~7; heap = a + n; return a; };
const state = alloc(Math.max(stateBytes, 4)), input = alloc(80), frame = alloc(frameBytes);
const fReset = sym('_screens_reset'), fDisplay = sym('_screens_display'), fValid = sym('_screens_valid');
const stream = fs.readFileSync(streamPath);
const out = [Buffer.from(new Uint32Array([frameBytes]).buffer)];
const cycles = [];
for (let at = 0; at + 84 <= stream.length; at += 84) {
  const op = stream.readUInt32LE(at);
  mem.setBytes(input, stream.subarray(at + 4, at + 84));
  if (op === 0) { call(fReset, [state, frame]); continue; }
  const r = call(fDisplay, [state, input, frame]);
  cycles.push(r.cycles);
  const valid = call(fValid, [frame]).r0 ? 1 : 0;
  out.push(Buffer.from(mem.bytes(frame, frameBytes)), Buffer.from(new Uint32Array([valid]).buffer));
}
fs.writeFileSync(framesPath, Buffer.concat(out));
fs.writeFileSync(cyclesPath, JSON.stringify(cycles));
