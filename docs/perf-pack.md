# Stock-OS perf pack (#2740)

This lands the pack #2638 designed ([perf-2638.md](perf-2638.md)). It is an opt-in SDK build
option, `perfpack`. The builder offers it as **Options → Performance: xyboy perf pack**, and
`bin/sdk build` takes it as `--perfpack on`. It is **off by default**. The SDK side, covering the
mechanism, the hooks and the checks, is open-xy [`docs/perfpack.md`](../../open-xy/docs/perfpack.md).
This page has the evidence, the device A/B steps and how to regenerate the pack.

**In one line.** On the audio chip, the hot stock mixer, track, send and engine code moves out of
DDR into on-chip L2 SRAM that the stock OS never uses. Three boot-ROM divisions also take exact
shortcuts. The sound is the same bit for bit. The speed-up is memory latency, which the emulator
cannot time, so only the CPU meter can size it.

## Builds 9.0 and 9.1 did not boot with the pack (#2754)

Will (task 2754): with **Performance: xyboy perf pack** ticked, the OS did not boot.

**Cause.** The pack put its copies at `0x08040000`–`0x080489c8`, on the assumption (#2638) that the
OP-XY's L2 SRAM is a BF707's 1 MiB, of which "~820 KiB" looked unused. The OP-XY's L2 is **256 KiB,
`0x08000000`–`0x0803ffff`** (a BF702/BF703's size):

- the OS's own address check, `0x8c0433c8` (it walks frame pointers), admits L1 data A/B and scratch,
  the 512 KiB boot ROM, 256 MiB of DDR, and L2 `0x08000000`–`0x0803ffff` only;
- the stock loader's last L2 block is `0x0803f000`–`0x0803fff8`, the top of 256 KiB;
- nothing in the image addresses L2 above `0x0803ffff`: no 64-bit immediate, `.H`/`.L` pair or data
  word (the 768 KiB "gap" was simply memory the part does not have);
- decisively, the stock CPLB tables (`0x840ac010` data, `0x840ac060` instruction) map L2 as **one
  256 KiB page** at `0x08000000`: Blackfin+ page size is 4^(PSIZE+5) bytes and these entries have
  PSIZE 4 (ADSP-BF7xx Programming Reference, `ICPLB_DATA`/`DCPLB_DATA`). #2638 had read them as 1 MiB
  and 4 MiB pages. With CPLBs on, nothing above `0x0803ffff` is mapped for the core at all, whatever
  the chip, so a store there is a CPLB miss the OS cannot resolve.

So the init hook's first store, before the audio engine's init, went past the end of L2, and the
audio chip never started. The emulator modelled 1 MiB, so it could not see this. With L2 modelled at
256 KiB, the 9.1 pack-on firmware faults on exactly that store (`unmapped 4-byte write at
0x08040000`, in `sdk_perfpack_relocate`), and the pack-off firmware from the same source runs on.

**Fix (open-xy and xyboy `task/2754`).**

- The window is now the hole **`0x08030000`–`0x0803efff`** (60 KiB) inside the real L2. The stock
  loader fills L2 up to `0x0802ff00`, its uninitialised variables run to `0x0802ffff`, and its last
  block starts at `0x0803f000`. No immediate, address pair or data word in the image points into the
  hole, and no access lands there in 2 s of emulated boot on either chip role or in any scene. The
  layout is unchanged, only `0x10000` lower: copies and trampolines at `0x08030000`–`0x080389c8`.
- The runtime refuses a table outside the hole (`perfpack.hpp` `window_begin`/`window_end`): then
  nothing moves and every function runs from DDR as stock. `tests/test_perfpack.py` pins the window
  inside the device's L2.
- `tools/xyemu/bus.mjs` models L2 as 256 KiB. Any access above `0x0803ffff` faults, except the
  emulator-only harness scratch (`SCRATCH`, `0x0807f000`–`0x080fffff`: call sentinel, private stack,
  output buffers), which no device has.
- Also checked, because the boot never got this far on the device: with relocation suppressed (the
  GUI chip's case, and the audio chip's before the init hook) every hooked function runs through its
  stub and back to DDR, and all five scenes are bit-identical to the pack-off firmware with a virtual
  `CYCLES` clock. And both division call sites' callers use only `R0`/`R1` (and, after div64, `R2`,
  which gives the same result whether the ROM leaves the divisor there or returns a zero remainder).

## Branches

| Repository | Branch | Base |
| --- | --- | --- |
| open-xy | `task/2740` | `task/2733` `6ff4883` (Build 8.5 SDK) |
| xyboy | `task/2740` | `task/2733` `c9a5d9a` (Build 8.5) |
| open-xy | `task/2754` (window fix) | `task/2748` `7f78f4d` (Build 9.1 SDK) |
| xyboy | `task/2754` (256 KiB L2, checks) | `task/2748` `ffde2e2` (Build 9.1) |

#2747 merged #2740 and shipped the switch in Build 9.0; #2754 fixes the window.

## What moves

`tools/perf/perfpack.mjs` runs the four full-OS scenes from [perf-deep.md](perf-deep.md) on the
emulator, using a package built without the pack: stock-busy, ours-dense, mixed and
ours-max-8voice. The scenes executed 111 stock DDR functions, and 107 of them can be copied. The
other four sit in the pipeline's protected ranges, and the pack does not touch them.

The generator's cost model then picks 99 functions, 33.9 KiB in total, laid out at
`0x08030000`–`0x080389c8` with their trampolines (`0x08040000`–`0x080489c8` until #2754):

- **85 are hooked.** Every caller reaches the L2 copy.
- **14 are copied only.** Only the other copies' direct calls use them, because hooking them would
  cost more jumps than it saves. Most of these have an 8-byte first instruction, which an entry
  hook cannot displace.

All four scenes together take 1,319 DDR instruction-cache fills per block, and the moved code
accounts for 817 of them. Our own machines' code takes another 439, which is the SDK module in
DDR and not part of this pack.

## Proof on the full-OS emulator

`node tools/perf/perfpack-check.mjs --off <pack-off package> --on <pack-on package>` compares two
packages built from the same source with `buildPackage(log, {features: ['perfpack']})` in
`tools/perfdeep/scene.mjs`:

- Pack off: firmware `7a9f5aa4278cae3c`. It is byte-identical to the build from the unchanged
  Build 8.5 SDK, so the option costs nothing when it is off.
- Pack on: firmware `c05a54c7c30a2fde`.

The tables below are #2740's, on Build 8.5. #2754 re-ran the whole check on Build 9.1's source
with the new window and the 256 KiB L2 ([below](#re-run-on-build-91-2754)).

**Boot, 2 s of device time per chip role.**

| | Pack off | Pack on |
| --- | --- | --- |
| Audio role | Reaches the FreeRTOS scheduler (1,880 ticks, 4 tasks). Ends at PC `0x8c04a532` after 413,396,643 instructions. | Identical |
| GUI role | Stalls at `0x8c0c3634` before its scheduler: the known DMA11 wait ([emulator-os.md](emulator-os.md)). 558,264,680 instructions. | Identical |
| Accesses to the free L2 hole (`0x08030000`–`0x0803efff`) and, then, above the device's L2 | 0 reads, 0 writes, 0 fetches on either role | 0 on either role |

Neither role reaches the main-init audio call in 2 s: the audio role waits for its eMMC card. So the
harness calls that call's target itself, which is the pack's init hook when the pack is on, just as
the device's main init would. A static scan of the stock image finds no code immediate and no
`.H`/`.L` pair pointing into the hole. The only loader blocks in L2 end at `0x0802ff00`, plus one
at `0x0803f000`–`0x0803fff8` at the top of the device's 256 KiB.

**Scenes, 64 blocks after 16 warm-up blocks.** Cycle counts use the ideal-memory model, with a
budget of 580,499 cycles per block.

| Scene | Output, off = on | Same with a virtual CYCLES clock | Mean, off → on | Peak, off → on | Stubs switched |
| --- | --- | --- | --- | --- | --- |
| stock-busy | yes (`a9c098bf…`) | yes | 362,646 → 357,206 (−5,440, −0.9 % of budget) | 364,795 → 359,375 | 85/85 |
| ours-dense | yes (`9b17a95a…`) | yes | 528,794 → 528,284 (−510) | 536,506 → 535,996 | 85/85 |
| mixed | yes (`434f059c…`) | yes | 516,599 → 513,002 (−3,597, −0.6 %) | 518,640 → 515,045 | 85/85 |
| ours-max-8voice | yes (`3b37bccb…`) | yes | 625,584 → 625,074 (−510) | 629,773 → 629,263 | 85/85 |

The hashes are `bin/perf-deep`'s scene fingerprints. They are the committed golden ones in
`tools/perfdeep/baseline/scene.json`, so `perf-deep --check scene` passes with the pack on as well
as off.

The stock mixer reads `CYCLES` during the block. If the pack had changed any stock track's output
through timing, the run with a virtual clock (one that advances only per read) would show it. It
matches too, so the documented `scene:mixed` timing artefact does not arise here.

Where the cycles go:

- Each hooked entry from outside the moved code costs two jumps (entry → stub → copy).
- A copy's call to code left outside L2 costs one trampoline jump.
- The division shortcuts save more than both: in stock-busy, divmod-by-100 ROM calls go from 62 to
  0 and div64 calls from 90 to 48 per block.

**L2 during the scenes, pack on.** The only accesses in the gaps are:

- the pack's own window: 9,115 writes and 884 reads once at relocation, then instruction fetches;
- the harness's call sentinel, stack and output buffers (`0x0807f000` and up, emulator-only scratch).

There are 0 accesses anywhere else.

### Re-run on Build 9.1 (#2754)

Same source as the published Build 9.1 (xyboy `ffde2e2`, SDK `7f78f4d` plus the window fix), L2
modelled at 256 KiB. Pack off `f9beeafd1f6cfb5e`, byte-identical to the pack-off build from the
unfixed SDK; pack on `c4d899a3f7ca0e46`. Boot: identical to #2740's table above on both roles,
0 accesses in the hole. Init hook: relocation completes in 124,722 cycles.

| Scene | Output, off = on (and with a virtual clock) | Mean, off → on | Peak, off → on | DDR I-fills, off → on | L2 I-fills | Switched |
| --- | --- | --- | --- | --- | --- | --- |
| stock-busy | yes (`a9c098bf…`) | 362,646 → 357,206 (−5,440) | 364,795 → 359,375 | 1,061.9 → 121.0 | 900.9 | 85/85 |
| ours-dense | yes (`ed6062b3…`) | 510,438 → 509,927 (−511) | 534,674 → 534,144 | 1,547.4 → 868.1 | 581.0 | 85/85 |
| mixed | yes (`a46843a9…`) | 508,482 → 504,888 (−3,594) | 511,221 → 507,646 | 1,489.0 → 638.8 | 762.4 | 85/85 |
| ours-max-8voice | yes (`93becda3…`) | 611,414 → 610,904 (−510) | 612,996 → 612,486 | 1,265.0 → 659.4 | 578.0 | 85/85 |
| ours-max-8voice-viper | yes (`ada896c4…`) | 622,047 → 621,537 (−510) | 623,620 → 623,110 | 1,321.0 → 710.8 | 581.0 | 85/85 |

During every scene the pack's extent sees its 9,115 relocation writes, 884 reads and then
instruction fetches; the rest of the hole sees nothing, and nothing touches L2 above `0x0803ffff`
(it would fault). Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2754/logs/`.

**Cache model (tools/perf cachesim): L1 instruction-cache fills per block, off → on.**

| Scene | From DDR | From L2 | DDR fills saved |
| --- | --- | --- | --- |
| stock-busy | 1,063.9 → 116.2 | 0 → 898.0 | 948 (−89 %) |
| ours-dense | 1,506.4 → 794.3 | 0 → 579.8 | 712 (−47 %) |
| mixed | 1,471.8 → 572.5 | 0 → 759.3 | 899 (−61 %) |
| ours-max-8voice | 1,231.6 → 564.6 | 0 → 578.6 | 667 (−54 %) |

The code still does not fit the 16 KiB instruction cache, so lines still refill, but now from
on-chip L2. The data side does not change. **Estimate, not a measurement:** if an L2 line fill is
about 30 core cycles cheaper than a DDR one (the generator's assumption), the stock-busy block
saves about 28,000 cycles, roughly 5 % of the budget. Ours-dense would save about 21,000 (3.7 %)
and mixed about 27,000 (4.6 %). The real figure depends on the OP-XY's DDR and L2 latencies under
load, which nobody has measured. That is what the device A/B is for.

**Also checked with the pack on.**

- **FX III/IV.** With `auxfx` also on, compared with `auxfx` alone, all four scenes are
  bit-identical, with cycles −320 to −5,249 per block. `tools/fxroles/auxfx.mjs` passes all 7 of
  its checks with the pack in both of its packages (stock roles bit-exact, FX III/IV, isolation,
  switching while playing, missing effect, CV words, cost).
- **Mother Ducker.** `tools/motherducker-probe.mjs` passes all its checks.
- **Browser kit.** `bin/sdk kit --personal` for the 18-machine collection, with the live release's kit passed as `--recover-kit`, builds and verifies.
- **`bin/perf-deep --check all`** (SDK at `task/2740`): every fingerprint is bit-exact, for all 17
  machines, the mirror and the scenes. `--check scene` also passes on a pack-on package.
- **Harness note.** Code that breaks or watches a PC inside a moved stock function must use the
  copy's address. `tools/perf/harness.mjs` `m.codeAddress(addr)` finds it, and the two tools above
  now use it. A breakpoint on a moved function's entry still fires for every caller except a
  direct call from another copy.

**Other numbers.**

- Relocation runs once, before the audio engine initialises: about 121,000 cycles (0.3 ms) on the
  emulator, more on the device for the DDR reads.
- Module footprint about 5.4 KiB:
  - relocation code: 1.2 KiB
  - table: 2.7 KiB
  - 85 stubs: 1.3 KiB
  - init and division routines: 0.2 KiB
- `python sdk.py check` in open-xy passes (238 tests), including the new `tests/test_perfpack.py`.

## Device A/B (Will)

The pack ships switched off, so you check it by building twice and comparing. The integrate node's
build (#2747) provides both images.

1. **Build two OS files from the same machines.** Make one with **Performance: xyboy perf pack**
   ticked and one without. Keep everything else the same: machines, other options, layout.
2. **Make one heavy project.** Put eight tracks of our heaviest synths on it (Hoover, Reese, Maul,
   Rupture, 808lab, Wavestack, plus Hoover and Reese again with every engine knob at maximum).
   Hold four-note chords on all eight, and put OTT and Compactor on the two sends. That is the
   ours-dense scene. Save it.
3. **Make a second project** with half stock engines (prism, e-piano, organ, axis) and half ours
   (Hoover and Reese at maximum, Maul, Wavestack at maximum), with the same chords and sends. That
   is the mixed scene, and stock code is a bigger share of it, so the pack should help more there.
4. **Pack off, then pack on.** For each OS:
   - Install it and boot.
   - Load the heavy project, play the chords, and note the Projects-page CPU meter: the lowest and
     highest you see over about 30 s.
   - Listen for dropouts or crackle, with headphones.
   - Do the same with the second project.
   - Then push one more voice or track until the audio breaks up, and note where that happens.
5. **Also check, with the pack on:**
   - The OS boots normally, with the boot label as usual.
   - The GUI, the sequencer and saving a project behave as usual.
   - Changing an engine or effect on a track mid-playback does not glitch.
   - If FX III/IV is also ticked, both still work.
6. **Report** the four CPU readings (2 projects × off/on), the break-up point both ways, and
   anything that sounds or behaves differently.

The sound should be identical. If anything at all differs, or the OS fails to boot or freezes,
treat it as a pack bug: rebuild with the option off. Nothing the pack does is stored on the device
or in projects.

**What I expect.** The CPU meter should be lower by a few percent with the pack on, and more for
the stock-heavy mixed project than for the all-xyboy one. If it does not move, the DDR penalty on
the device is smaller than assumed. In that case the pack stays an option that does no harm.

## Limits

- **The speed-up is unmeasured.** The emulator charges nothing for a cache miss and does not model
  the cache controller, the CPLBs or L2 ECC.
  - The stock CPLB tables (`0x840ac010`, `0x840ac060`) map L2 as one 256 KiB page from
    `0x08000000` (PSIZE 4), readable, writable, executable and cacheable, which covers the hole, and the stock OS itself runs code
    from L2 (`0x0800f4e0`…). The boot ROM zeroes all L2 with valid ECC at reset (BF70x hardware
    reference, start-up sequence), so reading the hole never raises an ECC error.
  - The pack's relocation code uses only user-mode-safe instructions (`FLUSH`, `IFLUSH`, `SSYNC`,
    `CSYNC`) and never `CLI`.
- **The free-L2 evidence is the emulator plus a static scan.** Neither boot reaches audio start (the
  audio role waits for eMMC; the GUI role for DMA11). If the device's audio role used the hole
  `0x08030000`–`0x0803efff` after audio start, through an address computed at run time rather than
  any constant in the image, the two would collide. If a pack-on device shows anything odd, this is
  the first suspect. (#2740's version of this caveat was about `0x08040000`, which turned out not to
  exist at all: #2754.)
- **The emulator boots neither chip role past main init's audio call**, so relocation is proven by
  calling the init hook as main init would, not by a natural boot.
- **The pack moves only what the four scenes execute.** Stock code these scenes never reach stays in
  DDR and runs as stock. That includes the sample engines, wavetable and chord, which need
  storage, and FX types other than the ones the scenes use.
- **Our machines' code stays in DDR.** It is the SDK module, which is most of the remaining DDR
  fills in our scenes. Moving it would be a separate SDK change.
- **The division shortcuts rest on the emulator's model of the boot-ROM helpers.** For divmod32 the
  identification is "likely"; for div64 it is "sure". The divmod fast path covers only
  `0 <= n < 32768`, where signed and unsigned division agree, and every other input goes to the
  same ROM helper.

## Regenerating (successor notes)

Regenerate whenever a profile hook inside a moved function changes, the scenes change, or the SDK
changes the profile around those functions. `tests/test_perfpack.py` fails when a hook lands inside
a copy without being listed.

```sh
export OPEN_XY_SDK=<open-xy worktree> PERFDEEP_WORK=<scratch>/perfdeep TMPDIR=<scratch>/tmp
node -e "import('./tools/perfdeep/scene.mjs').then(m => m.buildPackage(console.log))"   # pack off
node tools/perf/perfpack.mjs --package $PERFDEEP_WORK/scene/package --plan <scratch>/plan.json
# in open-xy: update PROFILE_SHA256 in builder/core.mjs, then python sdk.py check
node -e "import('./tools/perfdeep/scene.mjs').then(m => m.buildPackage(console.log, {features: ['perfpack']}))"
node tools/perf/perfpack-check.mjs --off $PERFDEEP_WORK/scene/package --on $PERFDEEP_WORK/scene-perfpack/package
```

The generator rewrites the `perfpack` patches in `profiles/opxy-1.2.0.json` (before the startup
label, which stays last) and `sdk/platform/opxy-1.2.0/perfpack_{table.cpp,stubs.s}`. The hooks and
copies change with the tree, and machine numbers are not involved. OS files from releases before
9.0 never contain the pack; 9.0 and 9.1 pack-on files are recognised with their own kits and rebuild
with the current, fixed pack.

`tools/perf/stock.mjs` `initAudio` now calls whatever the image's main init calls at `0x8c0bac10`.
That is stock's audio init, or the pack's init hook, which relocates and then continues into it.
As a result, every tools/perf, perfdeep and fxroles harness exercises the pack whenever the
package has it.
