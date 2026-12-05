# Blackfin and browser-preview toolchains

Work in a checkout of xyboy. `make toolchain-check` compiles freestanding C++, runs
its object through **the browser's actual** `parseBlackfinElf` and `linkMachines`
from `src/core.js`, links it with only the kit's `sdk/divide.o`, then links it with
the complete original kit. It also compiles and executes import-free WASM.
Generated objects, disassembly and `report.json` are under ignored `build/toolchain/`.
No firmware input or device is involved.

## Installation and invocation

```
./toolchain/build-remote.sh
./toolchain/install-wasi.sh
make toolchain-check
```

Blackfin builds on `user@build-host` (Will's Lenovo) in the separate image
`xyboy-bfin:e4408a1`. Docker is not installed on the Mini. `BFIN_HOST` and
`BFIN_IMAGE` override the wrapper defaults. The recipe pins its base image digest
and Blackfin source commit; Debian build-dependency packages follow Bookworm.
The already-cached Node Bookworm base supplies GCC 12 and build essentials; Node
itself is not part of the target toolchain. The FM-1 image is untouched.

`bin/bfin-elf-{gcc,g++,objdump,readelf,nm,as,ld,ar,size}` stage the checkout into a
unique remote temporary directory, execute Docker with networking disabled,
copy explicit `-o FILE` / `-MF FILE` outputs back, and remove the staging directory.
Invoke from inside this checkout, keep inputs/outputs here, and always name output
files explicitly. Stdout/stderr and exit status are preserved. Firmware (`*.ldr`,
`*.tfw`), Git metadata, node_modules and dist are excluded. This is a checkout
build adapter, not a transparent compiler for arbitrary paths outside the repo.

WASM runs natively on the Mini through `bin/wasm-clang` / `bin/wasm-clang++`; set `WASI_SDK_PATH` for
another installation. Default is `~/.cache/xyboy-toolchain/wasi-sdk-34.0-arm64-macos`.
The installer verifies the downloaded SDK archive SHA-256. No WASI runtime is
used: `--target=wasm32 -nostdlib` plus explicit exports produces a browser module.

## Provenance and host choice

* Source: [deanm1278/blackfin-plus-gnu](https://github.com/deanm1278/blackfin-plus-gnu/tree/e4408a15b9be6cd911283f103a1a3f69e9a6b8c0),
  commit `e4408a15b9be6cd911283f103a1a3f69e9a6b8c0`.
* GCC source `BASE-VER`, `DATESTAMP`, `DEV-PHASE`: `8.0.0`, `20171013`, `experimental`.
* [wasi-sdk 34](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-34):
  clang `23.1.0-wasi-sdk`, LLVM `895aa2c896ada719451be2e3673c83da8ddf1141`.
  ARM64 macOS archive SHA-256:
  `9c59398106b417f8f14913380fdf0097a8cc0ff4af9eb3ce0065a859e88d49e9`.

Native feasibility was checked first. The pinned GCC `config.sub` rejects
`arm64-apple-darwin25` (`machine arm64-apple not recognized`); its host support
predates Apple Silicon and its Darwin PCH mapping assumes 4096-byte alignment.
Porting the host is unrelated to the target ABI and would add untested changes.
Linux x86-64 is an upstream-documented build platform, so it is the reliable path.
Apple's installed clang has no WASM target. A native wasi-sdk avoids a Homebrew
LLVM installation and uses less than 1 GiB. Mini free space remained above 30 GiB.

## Flags and supported source subset

`flags.mk` is the authoritative flag list. This is ordinary non-PIC, non-FDPIC
BF707 code with 32-bit ints, longs and pointers. No target libc, libstdc++ or
libgcc archive is built or implicitly linked.

* `-ffreestanding -fno-common`: explicit BSS definitions; no COMMON symbols.
* `-fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-weak`: avoid exception,
  RTTI, static-guard and weak/template runtime mechanisms.
* No unwind tables or stack protector: no `.eh_frame` or canary dependencies.
* No function/data section splitting, jump tables, sibling-call optimization or
  hot/cold partitioning: keep local branches in one text section and avoid
  cross-section short PCREL12 relocations. Local short jumps resolved by the
  assembler are fine. Do not use arbitrary `section` attributes.
* No PIC/PIE, small-data/shared-library model or FDPIC. The Blackfin backend has
  no generic `-G0` small-data flag; do not import MIPS-style options.

**No compiler flag set guarantees acceptance of arbitrary C++.** Global dynamic
constructors, TLS, virtual/template runtime features, explicit weak/section
attributes, inline assembly, floating-point operations, 64-bit division and
compiler-generated memory operations can add unsupported sections/imports.
Use POD state, explicit initialization, fixed-point/integer DSP and reviewed
runtime routines. Validate and link every final object with the browser core;
passing the smoke is a toolchain check, not proof of any future machine's code.
Do not add `-g` to browser objects: debug RELA targets are not allocated sections.

## Helpers

Blackfin ELF adds an underscore to C symbols. GCC's `__divsi3`, `__udivsi3`,
`__modsi3` therefore appear as `___divsi3`, `___udivsi3`, `___modsi3` in `nm` and
the browser linker. `check.mjs` requires exactly these three undefined symbols
in the fixture, checks that shipped `sdk/divide.o` defines them and has no imports,
and links with an empty absolute-symbol map. Any extra libc/libgcc requirement
fails that isolated link. This does not promise arbitrary floating-point or
64-bit C++ can run without additional helpers.

The upstream kit also uses unsigned remainder `___umodsi3` (Macro Osc and
Timestretch); `sdk/divide.o` exports it too. `fm2op/voice.o` itself does not import
integer division helpers: its only import is `sdk_synth_title_slot`. The smoke
intentionally forces three requested helpers instead of claiming FM2op uses them.

The source ABI specifies integer arguments in `R0`, `R1`, `R2`, additional words
on the stack, and scalar return values in `R0`. Stack alignment is 32 bits and the
caller provides the register-argument save area. Ordinary C symbols acquire one
leading underscore; SDK assembly labels can deliberately override that convention.
Use explicit `extern "C"` and, where the kit requires it, an `asm("symbol")` name.

For a quick parser gate on another object:

```
node toolchain/validate-object.mjs path/to/machine.o
```

This gate reports imports but intentionally does not pretend to resolve them.
The actual machine/SDK combination must also pass `linkMachines`.

## Verified result (task 2624)

`make toolchain-check` passes using the unmodified target sources at the pinned
commit. **No additional GCC/binutils patch is needed for this tested freestanding
subset.** The public profile's unpublished `toolchain/gcc patches` could contain
other fixes; this is not a claim to have recovered them, reproduced all original
machine source builds, or proved target execution on the device.

Built versions:

```
bfin-elf-gcc (GCC) 8.0.0 20171013 (experimental)
GNU objdump (GNU Binutils) 2.29.51.20171011
```

The smoke object is ELF32 LE, machine 106, RELA only, with relocation types
`{6,7,10,18}`, no COMMON and only `.text/.rodata/.data/.bss` allocated sections.
The isolated smoke + divide link is 352 initialized bytes. The complete four-machine
kit also links with the new object. Its exact `.comment` matches upstream:
`GCC: (GNU) 8.0.0 20171013 (experimental)`.

Disassembling `kit/objects/fm2op/voice.o` revealed the frame-pointer choice:
without explicit `-fomit-frame-pointer`, even the trivial guessed destroy routine
has `LINK 0; UNLINK;`. With that flag, `int xy_destroy(void*) { return 0; }` emits
exactly upstream `_fm2op_destroy`'s four bytes `00 60 10 00` (`R0 = 0; RTS`).
The test asserts this byte equality. `xy_add(a,b,c)` emits `R0 = R0 + R1;
R0 = R0 + R2; RTS`, confirming the three register argument convention. Calls to
helpers save RETS, reserve 12 bytes for argument homes, issue a PCREL24 CALL,
restore the stack/RETS and return in R0, matching upstream non-leaf style.

`-mno-long-calls` explicitly selects this PCREL24 model. The browser linker checks
call displacement bounds. `-mlong-calls` is not needed for this kit-sized module;
if later calls require it, validate the resulting objects and integration again.
Do not infer optimization flags for whole upstream machines from one leaf match.

The WASM module has zero imports and executes addition, signed division, unsigned
division and signed remainder correctly in Node. All 19 existing golden tests
also pass. Blackfin execution, CPU load and device behavior remain later tasks.

## Machine builds (task 2625)

`tools/xykit.mjs` compiles machines and generated SDK sources with `BFIN_FLAGS` minus
`-fno-optimize-sibling-calls` (upstream tail-calls; `R_BFIN_PCREL24_JUMP_L` links) plus
`-fno-merge-constants`: GCC's mergeable `.rodata.str1.4` (`AMS`) is rejected by the
browser linker, and upstream's own objects have that section as plain `A`. `(int64_t)a*b`
needs `___muldi3`, which the kit lacks; use `opxy::mul_q31`. See docs/abi.md.
Remote builds rsync the whole checkout: keep firmware-derived files out of the tree.
