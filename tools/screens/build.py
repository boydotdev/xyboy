"""Compile one machine for tools/screens: a clang host build (host.cpp) and a native
Blackfin module (the SDK's CXX_FLAGS, linked at the module base as bin/cycles does) for the
ISS. Builds are cached by content under the private work directory, never in a checkout."""
import hashlib, json, os, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SUPPORT = Path.home() / 'Library/Application Support/OPXY-SDK'
PRIVATE = Path(os.environ.get('OPXY_PRIVATE', SUPPORT / 'private'))
TOOLCHAIN = SUPPORT / 'toolchain/bin'
MODULE_BASE = 0x8d44a000


def sdk_root():
    return Path(os.environ.get('OPEN_XY_SDK', Path.home() / 'code/open-xy')).resolve()


def work_root():
    return Path(os.environ.get('SCREENS_WORK', PRIVATE / 'work/screens'))


def machine_sources(folder):
    meta = json.loads((folder / 'machine.json').read_text())
    return [folder / s for s in meta.get('sources', [])]


def _key(folder, extra):
    h = hashlib.sha256()
    for f in sorted(folder.rglob('*')):
        if f.is_file() and 'tests' not in f.relative_to(folder).parts:
            h.update(str(f.relative_to(folder)).encode()); h.update(f.read_bytes())
    for f in (HERE / 'host.cpp', HERE / 'build.py'):
        h.update(f.read_bytes())
    for f in sorted((sdk_root() / 'sdk/include/opxy').glob('*.hpp')):
        h.update(f.read_bytes())
    h.update(extra.encode())
    return h.hexdigest()[:16]


def _run(cmd, **kw):
    p = subprocess.run([str(c) for c in cmd], text=True, capture_output=True, **kw)
    if p.stderr.strip():
        sys.stderr.write(p.stderr)  # -Wall warnings stay visible
    if p.returncode:
        raise SystemExit(f'build failed: {" ".join(map(str, cmd))}')
    return p.stdout


def host(folder):
    """Path to the host binary for machine folder `folder` (cached)."""
    folder = Path(folder).resolve()
    out = work_root() / '.build' / f'{folder.name}-host-{_key(folder, "host")}'
    binary = out / 'host'
    if not binary.exists():
        out.mkdir(parents=True, exist_ok=True)
        _run(['clang++', '-std=c++17', '-O2', '-Wall', f'-DMACHINE_NS={folder.name}',
              '-I', sdk_root() / 'sdk/include', '-I', folder, HERE / 'host.cpp',
              *machine_sources(folder), '-o', binary])
    return binary


def native(folder):
    """Directory holding mod.bin + syms.txt of the native display module (cached)."""
    folder = Path(folder).resolve()
    sdk = sdk_root()
    sys.path.insert(0, str(sdk))
    from tooling.native import CXX_FLAGS  # noqa: E402  (the SDK's own native flags)
    flags = [f for f in CXX_FLAGS if f != '-Werror']
    out = work_root() / '.build' / f'{folder.name}-native-{_key(folder, " ".join(flags))}'
    if (out / 'mod.bin').exists():
        return out
    out.mkdir(parents=True, exist_ok=True)
    ns = folder.name
    (out / 'shim.cpp').write_text(f'''#include "engine.cpp"
#include "display.cpp"
extern "C" void screens_reset({ns}::DisplayState* state, {ns}::Frame* frame) {{
    {ns}::display_reset(*state);
    for (opxy::u32 i = 0; i < {ns}::Frame::path_count; ++i) frame->paths[i].key = 0;
}}
extern "C" void screens_display({ns}::DisplayState* state, const opxy::draw::Input* input, {ns}::Frame* frame) {{
    {ns}::display(*state, *input, *frame);
}}
extern "C" unsigned screens_valid(const {ns}::Frame* frame) {{ return opxy::draw::valid(*frame); }}
''')
    objects = []
    for n, src in enumerate([out / 'shim.cpp', sdk / 'sdk/platform/blackfin/memory.cpp', *machine_sources(folder)]):
        asm, obj = out / f'unit{n}.s', out / f'unit{n}.o'
        _run([TOOLCHAIN / 'bfin-elf-g++', *flags, '-I', sdk / 'sdk/include', '-I', folder, '-S', src, '-o', asm])
        _run([TOOLCHAIN / 'bfin-elf-as', '-mcpu=bf707', '-o', obj, asm])
        objects.append(obj)
    _run([TOOLCHAIN / 'bfin-elf-as', '-mcpu=bf707', '-o', out / 'divide.o', sdk / 'sdk/platform/blackfin/divide.s'])
    _run([TOOLCHAIN / 'bfin-elf-ld', f'-Ttext=0x{MODULE_BASE:x}', '-e', '0', '--no-check-sections',
          '-o', out / 'mod.elf', *objects, out / 'divide.o'])
    _run([TOOLCHAIN / 'bfin-elf-objcopy', '-O', 'binary', out / 'mod.elf', out / 'mod.bin'])
    (out / 'syms.txt').write_text(_run([TOOLCHAIN / 'bfin-elf-objdump', '-t', out / 'mod.elf']))
    (out / 'sections.txt').write_text(_run([TOOLCHAIN / 'bfin-elf-objdump', '-h', out / 'mod.elf']))
    return out
