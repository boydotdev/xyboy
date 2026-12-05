// xyemu boot — run the whole OP-XY OS (os.ldr) on the emulated BF707. See docs/emulator-os.md.
import { readFileSync } from 'node:fs';
import { createMachine } from './boot.mjs';
import { romName, ROM } from './rom.mjs';

const hex = (v) => '0x' + (v >>> 0).toString(16);
const USAGE = `usage: xyemu boot <os.ldr> [--role audio|gui] [--ms N] [--script FILE] [--json]

Script lines (# comments): run <N>ms|s|M (M = million instructions), stall, report, mmr [N],
rom, cec, expect scheduler. Without --script: run --ms (default 400), then report.`;

function parseArgs(argv) {
  const o = { role: 'audio', ms: 400, script: null, json: false, ldr: null };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === '--role') o.role = argv[++i];
    else if (a === '--ms') o.ms = +argv[++i];
    else if (a === '--script') o.script = argv[++i];
    else if (a === '--json') o.json = true;
    else if (a === '-h' || a === '--help') { console.log(USAGE); process.exit(0); }
    else if (!o.ldr) o.ldr = a;
    else throw new Error('unexpected argument ' + a);
  }
  if (!o.ldr) { console.error(USAGE); process.exit(2); }
  if (!['audio', 'gui'].includes(o.role)) throw new Error('--role must be audio or gui');
  return o;
}

export function main(argv) {
  const o = parseArgs(argv);
  const m = createMachine(o.ldr, { role: o.role });
  const { cpu, sys, bus } = m;
  const state = { fault: null, taskSwitches: new Set(), firstTask: null, t0: Date.now() };
  sys.onCec = (k, ivg, pc) => {
    if (k !== 'ret') return;
    if (ivg === 15 && state.firstTask === null) state.firstTask = cpu.cycles;
    if (ivg === 14) state.taskSwitches.add(pc >>> 0);
  };
  const run = (insns) => {
    if (state.fault) return;
    try { while (insns > 0) { const n = Math.min(insns, 1e6); cpu.runOs(n); insns -= n; } }
    catch (e) { state.fault = e.message; }
  };
  const runCycles = (cycles) => {
    const end = cpu.cycles + cycles;
    while (!state.fault && cpu.cycles < end) run(Math.max(1e5, Math.min(1e6, Math.ceil((end - cpu.cycles) / 2))));
  };
  const scheduler = () => sys.counts.interrupts[6] > 10 && state.taskSwitches.size >= 2;
  // Stall: profile 2M instructions; report the hottest PCs and the most-polled MMR.
  const stall = () => {
    const before = new Map([...bus.unmodelled].map(([k, e]) => [k, e.count]));
    cpu.profile = new Map(); run(2e6); const prof = cpu.profile; cpu.profile = null;
    const hot = [...prof].sort((a, b) => b[1] - a[1]).slice(0, 4).map(([p]) => hex(p));
    let polled = null;
    for (const [k, e] of bus.unmodelled) { const d = e.count - (before.get(k) || 0); if (d > 0 && (!polled || d > polled.n)) polled = { n: d, addr: e.addr, name: bus.nameOf(e.addr), dir: e.dir }; }
    return { hot, polled: polled && `${hex(polled.addr)} ${polled.name} (${polled.dir} x${polled.n} in 2M instructions)` };
  };
  const report = () => ({
    role: o.role,
    cycles: cpu.cycles, deviceMs: +(cpu.cycles / 400e3).toFixed(1), instructions: cpu.insns, hostMs: Date.now() - state.t0,
    pc: hex(cpu.pc), ipend: hex(sys.ipend), imask: hex(sys.imask),
    interrupts: Object.fromEntries(sys.counts.interrupts.map((n, i) => [`IVG${i}`, n]).filter(([, n]) => n)),
    scheduler: scheduler(), coreTimerTicks: sys.counts.interrupts[6], tasksEntered: [...state.taskSwitches].map(hex),
    exceptions: Object.fromEntries([...sys.counts.exceptions].map(([c, n]) => [hex(c), n])),
    romCalls: cpu.romCounts.size, unmodelledMmrs: bus.unmodelled.size,
    fault: state.fault,
  });
  const out = [];
  const say = (x) => { if (o.json) out.push(x); else console.log(typeof x === 'string' ? x : JSON.stringify(x, null, 1)); };
  const lines = o.script ? readFileSync(o.script, 'utf8').split('\n') : [`run ${o.ms}ms`, 'report'];
  let failed = false;
  for (const raw of lines) {
    const line = raw.replace(/#.*/, '').trim();
    if (!line) continue;
    const [cmd, arg] = line.split(/\s+/);
    if (cmd === 'run') {
      const mm = /^(\d+(?:\.\d+)?)(ms|s|M)$/.exec(arg || '');
      if (!mm) throw new Error('run <N>ms|s|M');
      const v = +mm[1];
      if (mm[2] === 'M') run(v * 1e6); else runCycles(v * (mm[2] === 's' ? 400e6 : 400e3));
    } else if (cmd === 'report') say(report());
    else if (cmd === 'stall') say({ stall: stall() });
    else if (cmd === 'mmr') say({ unmodelled: bus.report(+(arg || 60)) });
    else if (cmd === 'rom') say({ rom: [...cpu.romCounts].sort((a, b) => b[1] - a[1]).map(([p, n]) => `${hex(p)} ${romName(p)} x${n} (${ROM[p][1]})`) });
    else if (cmd === 'cec') say({ evt: [...sys.evt].map(hex), imask: hex(sys.imask), ipend: hex(sys.ipend), ilat: hex(sys.ilat) });
    else if (cmd === 'expect') {
      const ok = arg === 'scheduler' ? scheduler() : false;
      say(`expect ${arg}: ${ok ? 'PASS' : 'FAIL'}`);
      if (!ok) failed = true;
    } else throw new Error('unknown script command ' + cmd);
  }
  if (o.json) console.log(JSON.stringify(out, null, 1));
  if (state.fault && !o.json) console.error('stopped: ' + state.fault);
  process.exitCode = failed ? 1 : 0;
}
