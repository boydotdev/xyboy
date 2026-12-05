// Full-OS boot: load os.ldr into a BF707 bus, run the CPU with the system model attached.
import { Cpu, EmuError } from './cpu.mjs';
import { Bus } from './bus.mjs';
import { System } from './system.mjs';
import { loadLdr } from './ldr.mjs';
import { installRom } from './rom.mjs';
import { attachPeripherals, mmrName } from './peripherals.mjs';

export function createMachine(ldrPath, opts = {}) {
  const bus = new Bus();
  const cpu = new Cpu(bus);
  const sys = new System(cpu, bus, opts);
  const info = loadLdr(bus, ldrPath);
  installRom(cpu, bus);
  const dev = attachPeripherals(bus, sys, opts);
  bus.nameOf = mmrName;
  cpu.pc = info.entry;
  return { bus, cpu, sys, info, dev };
}
