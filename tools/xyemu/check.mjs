// Static decode sweep: every instruction of every function in a linked machine, through the
// ISS decoder. Lists encodings the emulator would fault on before anything runs.
import { decode, EmuError } from './cpu.mjs';

export function insnLength(mem, pc) {
  const iw0 = mem.fetch16(pc);
  if ((iw0 & 0xc000) !== 0xc000) return 2;
  if ((iw0 & 0xff00) === 0xda00) return 8;
  if ((iw0 & 0x0800) && (iw0 & 0xe800) !== 0xe800) return 8;
  return 4;
}

export function sweep(machine) {
  const bad = new Map();
  let count = 0;
  for (const f of machine.funcs) {
    for (let pc = f.addr; pc < f.addr + f.size; ) {
      const len = insnLength(machine.mem, pc);
      try { decode(machine.mem, pc); } catch (e) {
        if (!(e instanceof EmuError)) throw e;
        const key = e.message;
        if (!bad.has(key)) bad.set(key, []);
        bad.get(key).push(`${f.name}+0x${(pc - f.addr).toString(16)}`);
      }
      count++; pc += len;
    }
  }
  return { count, functions: machine.funcs.length, unsupported: [...bad].map(([what, at]) => ({ what, count: at.length, at: at.slice(0, 4) })) };
}
