// Native Blackfin builds for tools/perfdeep: one module per machine, compiled as the SDK's
// adapters compile it (tooling/native.py CXX_FLAGS, audio and display in separate translation
// units as tooling/adapters.py emits them, every machine.json source its own unit), linked at
// the module base with the SDK's divide helpers. Cached by content under the private work
// directory (never in a checkout). Also returns the function table and a per-PC disassembly
// so the runner can attribute profiled cycles to functions, loops and instruction classes.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';

export const SUPPORT = path.join(process.env.HOME, 'Library/Application Support/OPXY-SDK');
export const PRIVATE = process.env.OPXY_PRIVATE || path.join(SUPPORT, 'private');
export const SDK = path.resolve(process.env.OPEN_XY_SDK || path.join(process.env.HOME, 'code/open-xy'));
export const WORK = process.env.PERFDEEP_WORK || path.join(PRIVATE, 'work/perfdeep');
export const CORE = path.join(SUPPORT, 'core-machines/machines');
const TC = path.join(SUPPORT, 'toolchain/bin');
const PY = path.join(SUPPORT, 'venv/bin/python3');
export const BASE = 0x8d44a000;

let flagsCache = null;
export function cxxFlags() {
  if (!flagsCache) flagsCache = execFileSync(PY, ['-c', 'import sys; sys.path.insert(0, sys.argv[1]); from tooling.native import CXX_FLAGS; print("\\n".join(CXX_FLAGS))', SDK], { encoding: 'utf8' }).trim().split('\n');
  return flagsCache;
}

export function machineInfo(dir) {
  const definition = JSON.parse(fs.readFileSync(path.join(dir, 'definition.json'), 'utf8'));
  const meta = JSON.parse(fs.readFileSync(path.join(dir, 'machine.json'), 'utf8'));
  const has = (f) => fs.existsSync(path.join(dir, f));
  const kind = has('fx.cpp') ? 'fx' : has('sample.cpp') ? 'sample' : 'synth';
  return { id: definition.id, dir, definition, meta, kind, display: has('display.cpp'),
    router: has('router.h') && !!definition.resources?.router, sources: meta.sources || [] };
}

// The extern "C" entry points the runner calls. One audio unit, one display unit.
function shims(m) {
  const ns = m.id, r = m.definition.resources || {};
  const audio = [];
  const display = [];
  if (m.kind === 'synth') {
    audio.push(`#include "engine.cpp"`, `using namespace opxy;`, `extern "C" {`,
      `extern const u32 pd_voice_bytes = sizeof(${ns}::Voice);`,
      `extern const u32 pd_shared_bytes = sizeof(${ns}::Shared);`,
      `void pd_initialize(${ns}::Voice* v, ${ns}::Shared* s, u32 o) { ${ns}::initialize(*v, *s, o); }`,
      `void pd_start(${ns}::Voice* v, ${ns}::Shared* s, u32 o) { ${ns}::start(*v, *s, o); }`,
      `void pd_destroy(${ns}::Voice* v, ${ns}::Shared* s, u32 o) { ${ns}::destroy(*v, *s, o); }`,
      `void pd_render(${ns}::Voice* v, ${ns}::Shared* s, u32 o, i32* out, const i32* p, const u32* pitch) { ${ns}::render(*v, *s, o, out, p, pitch); }`,
      // A stereo synth (stereoOutput, #2757) writes 64 interleaved L/R frames.
      `extern const u32 pd_stereo = ${(r.stereoOutput ? 1 : 0)};`,
      `}`);
    if (m.router) audio.splice(1, 0, `#include <opxy/router.hpp>`, `namespace ${ns} { void route_press(const opxy::RouteKey&, opxy::RouteChord&); void route_release(const opxy::RouteKey&); }`),
      audio.push(`extern "C" void pd_route_press(const opxy::RouteKey* k, opxy::RouteChord* c) { ${ns}::route_press(*k, *c); }`,
        `extern "C" void pd_route_release(const opxy::RouteKey* k) { ${ns}::route_release(*k); }`);
  } else if (m.kind === 'sample') {
    audio.push(`#include "sample.cpp"`, `using namespace opxy;`, `static ${ns}::Preparation preparation;`, `extern "C" {`,
      `extern const u32 pd_voice_bytes = sizeof(${ns}::Voice);`,
      `u32 pd_words(const SampleView* s) { return ${ns}::analysis_words(*s); }`,
      `u32 pd_begin(const SampleView* s, u32* storage, u32 words) { preparation = ${ns}::Preparation(); return ${ns}::prepare_begin(preparation, *s, storage, words); }`,
      `u32 pd_step(u32 frames, u32* cursor) { return ${ns}::prepare_step(preparation, frames, *cursor); }`,
      `u32 pd_prepared(SampleAnalysis* out) { return ${ns}::prepared(preparation, *out); }`,
      `void pd_sinitialize(${ns}::Voice* v, const SampleView* s) { ${ns}::initialize(*v, *s); }`,
      `void pd_sstart(${ns}::Voice* v) { ${ns}::start(*v); }`,
      `extern const u32 pd_stereo = ${(r.stereoOutput ? 1 : 0)};`,
      // As bin/cycles-sample: the block the SDK's sample voice adapter passes, region = the whole sample.
      `void pd_srender(${ns}::Voice* v, i32* out, const i32* p, const u32* pitch, const SampleAnalysis* a, u32 frames, u32 channels) {`,
      `    const SampleBlock block{out, p, pitch, Transport{1200, 0, false}, SampleRegion{0, frames, sample_unity_level, false, 0}, a, 0, channels, 0, 0};`,
      `    ${ns}::render_sample(*v, block);`,
      `}`,
      `}`);
  } else {
    const args = (r.bufferBytes ? 'opxy::Buffer{pd_buffer_words, pd_buffer_count}, ' : '') +
      (r.transport ? 'pd_transport, ' : '') + (r.sidechain ? 'opxy::Sidechain{pd_key_left, pd_key_right}, ' : '');
    audio.push(`#include "fx.cpp"`, `using namespace opxy;`, `extern "C" {`,
      `extern const u32 pd_state_bytes = sizeof(${ns}::State);`,
      `i32* pd_buffer_words; u32 pd_buffer_count; const i32* pd_key_left; const i32* pd_key_right;`,
      `opxy::Transport pd_transport = {1200, 0, true};`,
      `void pd_fx_initialize(${ns}::State* s) { *s = ${ns}::State(); ${ns}::initialize(*s); }`,
      `void pd_fx_process(${ns}::State* s, i32* l, i32* r, const i32* p) { ${ns}::process(*s, ${args}l, r, p); }`,
      `}`);
  }
  if (m.display) {
    const sample = m.kind === 'sample';
    display.push(`#include "display.cpp"`, `using namespace opxy;`, `extern "C" {`,
      `extern const u32 pd_display_state_bytes = sizeof(${ns}::DisplayState);`,
      `extern const u32 pd_frame_bytes = sizeof(${ns}::Frame);`,
      `void pd_display_reset(${ns}::DisplayState* s, ${ns}::Frame* f) { ${ns}::display_reset(*s); for (u32 i = 0; i < ${ns}::Frame::path_count; ++i) f->paths[i].key = 0; }`,
      sample ? `void pd_display(${ns}::DisplayState* s, const draw::Input* i, const draw::SampleInput* x, ${ns}::Frame* f) { ${ns}::display(*s, *i, *x, *f); }`
        : `void pd_display(${ns}::DisplayState* s, const draw::Input* i, ${ns}::Frame* f) { ${ns}::display(*s, *i, *f); }`,
      `u32 pd_display_valid(const ${ns}::Frame* f) { return draw::valid(*f); }`,
      `}`);
  }
  return { audio: audio.join('\n') + '\n', display: display.length ? display.join('\n') + '\n' : null };
}

function key(m, sh, flags) {
  const h = crypto.createHash('sha256');
  const walk = (d) => { for (const f of fs.readdirSync(d).sort()) { const p = path.join(d, f), s = fs.statSync(p);
    if (s.isDirectory()) { if (f !== 'tests' && f !== 'presets') walk(p); } else { h.update(path.relative(m.dir, p)); h.update(fs.readFileSync(p)); } } };
  walk(m.dir);
  for (const d of ['sdk/include/opxy', 'sdk/platform/blackfin']) for (const f of fs.readdirSync(path.join(SDK, d)).sort()) {
    const p = path.join(SDK, d, f); if (fs.statSync(p).isFile()) h.update(fs.readFileSync(p)); }
  h.update(JSON.stringify(sh)); h.update(flags.join(' ')); h.update(fs.readFileSync(new URL(import.meta.url)));
  return h.digest('hex').slice(0, 16);
}

const run = (tool, args) => execFileSync(path.join(TC, tool), args, { encoding: 'utf8', maxBuffer: 1 << 28, stdio: ['ignore', 'pipe', 'pipe'] });

export function build(m) {
  const flags = cxxFlags().filter((f) => f !== '-Werror');
  const sh = shims(m);
  const out = path.join(WORK, 'build', `${m.id}-${key(m, sh, flags)}`);
  if (!fs.existsSync(path.join(out, 'done'))) {
    fs.mkdirSync(out, { recursive: true });
    fs.writeFileSync(path.join(out, 'pd_audio.cpp'), sh.audio);
    const units = [path.join(out, 'pd_audio.cpp')];
    if (sh.display) { fs.writeFileSync(path.join(out, 'pd_display.cpp'), sh.display); units.push(path.join(out, 'pd_display.cpp')); }
    // tooling/native.py includes(): SDK root, headers, platform, the machine, freestanding, extras.
    const inc = ['.', 'sdk/include', 'sdk/platform/opxy-1.2.0'].map((p) => `-I${path.join(SDK, p)}`)
      .concat(`-I${m.dir}`, `-I${path.join(SDK, 'sdk/platform/blackfin/freestanding')}`, ...(m.meta.includes || []).map((p) => `-I${path.join(m.dir, p)}`));
    units.push(path.join(SDK, 'sdk/platform/blackfin/memory.cpp'), ...m.sources.map((s) => path.join(m.dir, s)));
    const objects = units.map((src, n) => {
      const s = path.join(out, `unit${n}.s`), o = path.join(out, `unit${n}.o`);
      execFileSync(path.join(TC, 'bfin-elf-g++'), [...flags, ...inc, '-fstack-usage', '-S', src, '-o', s], { cwd: out, stdio: ['ignore', 'pipe', 'pipe'] });
      run('bfin-elf-as', ['-mcpu=bf707', '-o', o, s]);
      return o;
    });
    run('bfin-elf-as', ['-mcpu=bf707', '-o', path.join(out, 'divide.o'), path.join(SDK, 'sdk/platform/blackfin/divide.s')]);
    run('bfin-elf-ld', [`-Ttext=0x${BASE.toString(16)}`, '-e', '0', '--no-check-sections', '-o', path.join(out, 'mod.elf'), ...objects, path.join(out, 'divide.o')]);
    run('bfin-elf-objcopy', ['-O', 'binary', path.join(out, 'mod.elf'), path.join(out, 'mod.bin')]);
    fs.writeFileSync(path.join(out, 'syms.txt'), run('bfin-elf-objdump', ['-t', path.join(out, 'mod.elf')]));
    fs.writeFileSync(path.join(out, 'sections.txt'), run('bfin-elf-objdump', ['-h', path.join(out, 'mod.elf')]));
    fs.writeFileSync(path.join(out, 'disasm.txt'), run('bfin-elf-objdump', ['-d', path.join(out, 'mod.elf')]));
    fs.writeFileSync(path.join(out, 'done'), '');
  }
  return load(out);
}

// "void ns::f<8ul, 0ul>(args) [clone .constprop.3]" -> "ns::f<8ul, 0ul>": drop the arguments and
// the return type (the last space outside template brackets).
function bareName(name) {
  const s = name.replace(/\(anonymous namespace\)/g, '{anonymous}').replace(/\(.*$/, '');
  let depth = 0, cut = -1;
  for (let i = 0; i < s.length; i++) { if (s[i] === '<') depth++; else if (s[i] === '>') depth--; else if (s[i] === ' ' && depth === 0) cut = i; }
  return s.slice(cut + 1);
}

function demangle(names) {
  try {
    return execFileSync('/opt/homebrew/opt/llvm/bin/llvm-cxxfilt', ['-_'], { input: names.join('\n'), encoding: 'utf8' }).split('\n');
  } catch { return names; }
}

function load(out) {
  const syms = new Map(), funcs = [];
  for (const l of fs.readFileSync(path.join(out, 'syms.txt'), 'utf8').split('\n')) {
    const t = l.trim().split(/\s+/);
    if (t.length < 4 || !/^[0-9a-f]{8}$/.test(t[0])) continue;
    const addr = parseInt(t[0], 16), name = t[t.length - 1];
    syms.set(name, addr);
    const size = parseInt(t[t.length - 2], 16);
    if (l.includes(' F ') && size) funcs.push({ addr, size, name });
  }
  const nice = demangle(funcs.map((f) => f.name));
  funcs.forEach((f, i) => { f.pretty = bareName(nice[i] || f.name); });
  funcs.sort((a, b) => a.addr - b.addr);
  let end = BASE;
  for (const l of fs.readFileSync(path.join(out, 'sections.txt'), 'utf8').split('\n')) {
    const m = l.trim().split(/\s+/);
    if (m.length >= 4 && /^\d+$/.test(m[0])) end = Math.max(end, parseInt(m[3], 16) + parseInt(m[2], 16));
  }
  const textBytes = fs.readFileSync(path.join(out, 'sections.txt'), 'utf8').split('\n')
    .map((l) => l.trim().split(/\s+/)).filter((t) => t.length >= 4 && /^\.text/.test(t[1])).reduce((a, t) => a + parseInt(t[2], 16), 0);
  return { out, syms, funcs, end, textBytes, bin: fs.readFileSync(path.join(out, 'mod.bin')) };
}

// pc -> {text, cls[]} from objdump -d, plus LSETUP hardware-loop ranges.
export function disassembly(b) {
  if (b.dis) return b.dis;
  const ins = new Map(), loops = [];
  for (const l of fs.readFileSync(path.join(b.out, 'disasm.txt'), 'utf8').split('\n')) {
    const m = /^([0-9a-f]{8}):\t[0-9a-f ]+\t(.*)$/.exec(l);
    if (!m) continue;
    const pc = parseInt(m[1], 16), text = m[2].replace(/\s+/g, ' ').trim();
    if (!text || text.startsWith('ILLEGAL')) continue;
    ins.set(pc, { text, cls: classify(text) });
    const lp = /LSETUP\s*\(\s*0x([0-9a-f]+)\s*(?:<[^>]*>)?\s*,\s*0x([0-9a-f]+)/i.exec(text);
    if (lp) loops.push({ setup: pc, start: parseInt(lp[1], 16), end: parseInt(lp[2], 16) });
  }
  return (b.dis = { ins, loops });
}

// Instruction classes the lanes care about (docs/perf-deep.md, "Reading a hotspot").
export function classify(t) {
  const c = [];
  if (/\bR\d\s*\*=\s*R\d/.test(t)) c.push('mul32');
  if (/\bDIV[SQ]\b/.test(t) || /CALL.*__u?(div|mod)si3/.test(t)) c.push('divide');
  if (/\[\s*(FP|SP)\s*[+-]/.test(t) || /\[\s*(FP|SP)\s*\]/.test(t)) c.push('stack');
  if (/\[--SP\]|\[SP\+\+\]|\bLINK\b|\bUNLINK\b|\bRTS\b|\bCALL\b/.test(t)) c.push('call');
  if (/\bIF !?CC JUMP\b/.test(t)) c.push('branch');
  return c;
}
