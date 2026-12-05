# Deep performance harness and baseline (task 2688)

Will asked (#2686) for a "deep deep perf run for all of our instruments". This is the shared
measuring stick for that run: one command measures every hot path of every machine on the
Blackfin instruction-set simulator, over a seeded worst-case corpus, and fingerprints every
output so a perf lane can prove it changed no sample and no pixel. Lanes #2689–#2695 hill-climb
against it; #2696 integrated them (see [Integration](#integration-2696-round-up-baseline--build-5)). #2688 itself changed no machine code.

## The lane's one command

From your xyboy task worktree, with `OPEN_XY_SDK` pointing at an open-xy worktree of `task/2687`
(0e8b21d) or later (the canonical `~/code/open-xy` `xyboy` branch lacks the SDK 1.3 sample headers
and `bin/perf-deep` refuses it):

```sh
export OPEN_XY_SDK=~/.brain-worktrees/open-xy-task-<id>   # from task/2687 (or #2695's branch)
bin/perf-deep --check <machine> [<machine>...]
```

It rebuilds the machine (content-cached), runs its whole corpus, prints every path's peak/mean
against the committed baseline (`same` or `−12.3% vs baseline 28,100`) and checks every case's
sha256 fingerprint. It exits non-zero on any different, missing or new case, or if the SDK headers
or compiler flags differ from the baseline's (`--allow-sdk-change` only for a deliberate SDK change).

| Lane | Command |
| --- | --- |
| #2689 Wavestack + Wavefile | `bin/perf-deep --check wavestack wavefile` |
| #2690 Spectral | `bin/perf-deep --check spectral` |
| #2691 Maul + Rupture | `bin/perf-deep --check maul rupture` |
| #2692 Hoover + Reese | `bin/perf-deep --check hoover reese` |
| #2693 808lab + Patchboy | `bin/perf-deep --check lab808 patchboy` |
| #2694 OTT + Compactor | `bin/perf-deep --check ott compactor` |
| #2695 SDK runtime + mirror | `bin/perf-deep --check xyscreen scene` and `bin/perf-deep --check all` (add `--allow-sdk-change` if a public header changed) |
| #2696 integrate | `bin/perf-deep --check all` |

A full `all` run (11 machines, 6 core references, mirror, full-OS scenes) takes about 8 minutes;
one machine takes 2–40 s. `--no-profile` skips the profiler re-runs; `--json FILE` writes the raw
results; every run also leaves `$OPXY_PRIVATE/work/perfdeep/runs/<machine>.json`.

**Bit-exactness is the rule.** A lane's commit must leave `--check` passing. A change that alters
sound or frames (DC blocker, antialiasing, FFT rounding, display geometry) is a separate commit with
A/B WAVs, proposed to Will, not merged without his OK. The final integration rewrites the cycle
numbers with `bin/perf-deep all --update` (fingerprints must not change) and then
`node tools/perfdeep/report.mjs`. A lane must not `--update` a baseline to hide a fingerprint change.
If you add a corpus case, say so in the commit: its fingerprint becomes new golden data.

## What is measured

The machine is compiled as the SDK's adapters compile it: `tooling/native.py` CXX_FLAGS and include
order, audio (`engine.cpp`/`sample.cpp`/`fx.cpp`) and `display.cpp` in **separate translation
units** (as `tooling/adapters.py` emits them; #2682 found that a combined unit resolves names
differently), each `machine.json` source its own unit, linked at the module base with the SDK's
divide helpers (`tools/perfdeep/build.mjs`). Every case starts from the module's load image
(data, zeroed BSS, cleared stack and registers), so a case's fingerprint does not depend on what
ran before it.

| Path | Measured as |
| --- | --- |
| Voice render | each voice's `render`/`render_sample` call, peak and mean per 64-frame block |
| All voices, one block | the sum over the case's voices in one block (the per-block load of one track) |
| Note start, retrigger, steal | `initialize`+`start`; `start` on a playing voice; the SDK voice adapter's steal (`destroy`, zero, `initialize`, `start`) |
| First block after a start | render calls in the block following any start/retrigger/steal |
| Parameter step | render/effect calls in blocks where any parameter word changed |
| Display | every frame of each screen-state stream (below), with `draw::valid` checked |
| Sample preparation | `analysis_words`, `prepare_begin`, `prepare_step` in 4096-frame steps (the file worker's), `prepared`; total and worst step |
| Effects | `process` per stereo block, with the SDK's send buffer and sidechain key wiring |
| Router (Patchboy) | `route_press` per key at full chord load, `route_release` |
| Mirror | `sdk_mirror_present` per present (`bin/cycles-mirror` vector cases + 2 s of each display machine's animated screen) |
| Full-OS scenes | the OS 1.2.0 audio block on the #2637 emulator, in firmware built from this tree |

**Corpus** (`tools/perfdeep/corpus.mjs`, seeded per machine id): the bin/cycles legacy setting
(defaults and all-max, 100 blocks, C2 base, voices ascending by semitone), all zeros, every
preset, every control at each edge (0 and 1; every option of an enum), 24 seeded random settings
of all declared words with random notes 12–104, 8 random 0/1 corners, an LFO on every target
(sine over the full range, period 32 blocks; and a square stepping 0↔1 every 4 blocks), all
targets at once (incl. a max/high-note variant), lowest octave, top notes up to G#7 (MIDI 104) and
a wide spread at defaults and max, max polyphony (the declared capacity, at most 8) throughout,
retriggers every 2 blocks, a steal every block, and per-sample pitch glides across six octaves.
#2682's heavy cases are named and reproduce its numbers exactly: Hoover/Reese `legacy-max`
(28,100 / 28,255), `heavy-stack` (18,719 / 19,760), Wavestack `heavy-lfo` 24,080 (plus unison,
sub, sub2, max), 808lab max 17,085. Spectral's `heavy-attack` uses a generated bell (no WAV is
committed) and so measures 30,557 against #2682's 30,466 on its private bell.

Sample engines get generated sources the device loader would hand over (16-bit PCM): Spectral and
Timestretch a hit, a 1.2 s bell, stereo, 48 kHz, a 20 s maximum, full-scale noise and silence;
Wavefile Serum tables of 8/64/256 frames, WaveEdit 64×256, 1024/4096/128-sample cycles, a WAV that
is not a table, and silence. Wavestack's storage tables are build-time objects (no device cost);
the device-side conversion of the same WSTK bank is Wavefile's preparation. Effects get program
material (bass, hats, kick), silence, alternating full scale and a −60 dB tone, every control's
edges and midpoint, presets, 16 seeded settings, square LFOs per control, and for Compactor all
four modes at maximum with the sidechain key present and absent. Patchboy presses all 128 keys for
every chord set × voicing × lead, with strum at maximum, and a captured eight-note chord.

Display streams (`tools/perfdeep/display_cases.py`, tools/screens' timeline language): idle page,
the default note timeline, the stress ramps (primaries then alternates), every control swept,
every preset with its alternates shown, eight held notes with every control ramping, notes to
G#7, all controls at 1 then 0, reduced motion, retriggers, dropped frames (elapsed 34) and a
track change/reset. Sample machines draw them with their main source ready, plus every other
source and the none/pending/failed states.

**Fingerprints**: sha256 (24 hex) over every voice's output of every block (not only voice 0),
every display frame's bytes, the prepared analysis words, every effect output block, every routed
chord, the mirror's decoded screen at every COMPLETE commit (`wire_sha256` of the SysEx bytes is
recorded too, but not checked: a scheduling change may reorder tiles), and the full-OS scenes'
output buffers.

**Hotspots**: the worst case of each path is re-run with the ISS profiler on; cycles are attributed
to functions (demangled), to their innermost `LSETUP` hardware loops and to instruction classes:
`mul32` (32-bit `Rx *= Ry`), `divide` (divide helpers, `DIVS`/`DIVQ`), `stack` (`[SP±]`/`[FP±]`
loads/stores: spills and locals), `call` (calls, prologue/epilogue pushes) and `branch`.
`frame` is the function's `-fstack-usage` frame. Inlined helpers count inside their caller.

## Limits

- Cycles are sim/bfin's **ideal-memory** model: no cache misses, no interrupts, no DMA
  contention. They rank work and prove equivalence; they are not device cycles. The device
  numbers are the Projects-page CPU meter, which Will reads (see below).
- Native output is checked against the golden native output, not against the host/WASM preview
  build; `bin/cycles`/`bin/cycles-sample` still compare native with host for one setting.
- Generated sources and effect material use JavaScript floating point before quantization; the
  fingerprints are golden on this Mini's Node. A Node/V8 upgrade could in principle move a
  rounding: if every case of a machine changes at once without a code change, suspect that.
- Spectral is absent from the mirror streams: `tools/xyscreen/benchmark_frames.py` has a
  SampleInput path only for Wavefile.
- The full-OS scenes cover synth tracks only (sample engines need storage content on the
  emulator). They have no GUI chip, no sequencer, no LFO modulation, and stock voices only on the
  tracks named. Two tracks of the same machine share its eight voices, as on the device.

## For Will (device checks)

The full-OS scenes put eight of our synths with four-note chords and both sends on OTT and
Compactor at about 110% of the audio block even with ideal memory, and the stock busy scene at 62%.
On the device: build a project with eight tracks of our heaviest synths (Hoover, Reese, Maul,
Rupture, 808lab, Wavestack), hold four-note chords on each, put OTT and Compactor on the sends, and
watch the Projects CPU meter and listen for dropouts; then repeat with half stock engines. That
locates the real ceiling the lanes are working against.

## Integration (#2696): round-up baseline → Build 5

xyboy `task/2696` = `task/2688` + lanes `task/2689` … `task/2695`; open-xy `task/2696` = `task/2687` +
`task/2695`. The lanes touched disjoint files; the only conflicts were the lane sections of this
document (each kept whole below). #2694 stopped before committing its section; it is copied verbatim
from that lane's worktree. `bin/merge-audit --min-task 2689 --tip task/2696`: every hunk of every lane
commit is contained in the tip or superseded by a later lane commit (xyboy 139 commits, 352 contained +
113 superseded, 0 unexplained; open-xy 29 contained). The only branches with hunks absent from the tip
are the three unmerged proposals, named in [roundup-notes.json](roundup-notes.json). The full round-up
audit (from #2623) is also 0 unexplained in both repositories.

`bin/perf-deep all --update`: **1,678 of 1,681 fingerprints unchanged**: every voice, effect,
preparation, router and display case of all 17 machines is bit/pixel-exact. The three that moved are
measurement artefacts (commit e699610 has the proofs):

- `scene:mixed`: the stock OS reads `CYCLES` during the audio block, so stock tracks' output depends on
  how long our machines take. Scaling the emulator's `CYCLES` back to the old timing (×1.16)
  reproduces the old golden hash exactly. Treat full-OS scene hashes as timing-dependent.
- `mirror:maul`, `mirror:rupture`: the mirror input is baked through tools/screens, which compiles
  `engine.cpp` and `display.cpp` as one translation unit. The old Maul/Rupture displays drew slightly
  differently there than in the device's separate units. The new code draws the same either way, and
  separate-unit frames are byte-identical before and after.

Also run on the merge: all 11 machine suites (`bin/sdk test`), Spectral's 29 native sample cases
(`tests/native.py`, max callback 22,483), a full 17-machine firmware build with every engine/page
number equal to Build 4's layout.

ISS cycles (ideal memory: they rank work and prove equivalence; they are not device cycles).
"Before" = the round-up baseline (`task/2688`, the code of Build 4); "after" = `task/2696` (Build 5).

| Machine | Path | Before | After | Change |
| --- | --- | ---: | ---: | ---: |
| wavestack | voice render, peak | 25,445 | 20,664 | −18.8% |
| wavestack | voice render, mean | 8,730 | 7,455 | −14.6% |
| wavestack | all voices, one block | 196,813 | 151,704 | −22.9% |
| wavestack | first block after a start | 24,130 | 19,821 | −17.9% |
| wavestack | block with a parameter step | 25,445 | 20,664 | −18.8% |
| wavestack | note start/retrigger/steal (worst) | 133 | 133 | same |
| wavestack | display frame, peak | 141,909 | 135,161 | −4.8% |
| wavestack | display frame, mean | 53,387 | 52,222 | −2.2% |
| wavefile | voice render, peak | 25,037 | 19,810 | −20.9% |
| wavefile | voice render, mean | 7,335 | 6,228 | −15.1% |
| wavefile | all voices, one block | 191,869 | 150,776 | −21.4% |
| wavefile | first block after a start | 21,680 | 19,810 | −8.6% |
| wavefile | block with a parameter step | 25,037 | 18,996 | −24.1% |
| wavefile | note start/retrigger/steal (worst) | 135 | 135 | same |
| wavefile | sample preparation, total (serum-256) | 58,855,855 | 42,250,602 | −28.2% |
| wavefile | sample preparation, worst 4096-frame step | 779,815 | 555,148 | −28.8% |
| wavefile | display frame, peak | 120,616 | 115,481 | −4.3% |
| wavefile | display frame, mean | 55,961 | 54,764 | −2.1% |
| spectral | voice render, peak | 32,655 | 24,664 | −24.5% |
| spectral | voice render, mean | 19,357 | 14,680 | −24.2% |
| spectral | all voices, one block | 129,215 | 96,016 | −25.7% |
| spectral | first block after a start | 30,557 | 22,850 | −25.2% |
| spectral | block with a parameter step | 32,655 | 24,664 | −24.5% |
| spectral | note start/retrigger/steal (worst) | 838 | 838 | same |
| spectral | sample preparation, total (stereo) | 65,371,636 | 65,303,845 | −0.1% |
| spectral | sample preparation, worst 4096-frame step | 760,394 | 760,394 | same |
| spectral | display frame, peak | 28,187 | 13,118 | −53.5% |
| spectral | display frame, mean | 20,287 | 10,453 | −48.5% |
| maul | voice render, peak | 16,222 | 13,188 | −18.7% |
| maul | voice render, mean | 16,031 | 12,926 | −19.4% |
| maul | all voices, one block | 129,594 | 105,229 | −18.8% |
| maul | first block after a start | 16,206 | 13,152 | −18.8% |
| maul | block with a parameter step | 16,198 | 13,163 | −18.7% |
| maul | note start/retrigger/steal (worst) | 53 | 53 | same |
| maul | display frame, peak | 38,489 | 11,383 | −70.4% |
| maul | display frame, mean | 22,513 | 6,521 | −71.0% |
| rupture | voice render, peak | 20,568 | 14,866 | −27.7% |
| rupture | voice render, mean | 19,271 | 13,954 | −27.6% |
| rupture | all voices, one block | 163,246 | 117,724 | −27.9% |
| rupture | first block after a start | 20,501 | 14,808 | −27.8% |
| rupture | block with a parameter step | 20,458 | 14,762 | −27.8% |
| rupture | note start/retrigger/steal (worst) | 1,099 | 331 | −69.9% |
| rupture | display frame, peak | 36,596 | 8,549 | −76.6% |
| rupture | display frame, mean | 15,776 | 3,803 | −75.9% |
| hoover | voice render, peak | 31,334 | 25,635 | −18.2% |
| hoover | voice render, mean | 20,068 | 16,433 | −18.1% |
| hoover | all voices, one block | 243,206 | 200,578 | −17.5% |
| hoover | first block after a start | 30,945 | 25,291 | −18.3% |
| hoover | block with a parameter step | 30,967 | 25,635 | −17.2% |
| hoover | note start/retrigger/steal (worst) | 1,113 | 1,115 | +0.2% |
| hoover | display frame, peak | 51,967 | 49,295 | −5.1% |
| hoover | display frame, mean | 45,672 | 42,896 | −6.1% |
| reese | voice render, peak | 30,284 | 23,827 | −21.3% |
| reese | voice render, mean | 17,840 | 13,797 | −22.7% |
| reese | all voices, one block | 240,306 | 188,591 | −21.5% |
| reese | first block after a start | 30,043 | 23,666 | −21.2% |
| reese | block with a parameter step | 30,209 | 23,822 | −21.1% |
| reese | note start/retrigger/steal (worst) | 309 | 309 | same |
| reese | display frame, peak | 278,483 | 218,759 | −21.4% |
| reese | display frame, mean | 203,080 | 155,726 | −23.3% |
| 808lab | voice render, peak | 17,586 | 14,016 | −20.3% |
| 808lab | voice render, mean | 15,412 | 13,805 | −10.4% |
| 808lab | all voices, one block | 140,412 | 112,128 | −20.1% |
| 808lab | first block after a start | 17,586 | 14,016 | −20.3% |
| 808lab | block with a parameter step | 15,918 | 13,858 | −12.9% |
| 808lab | note start/retrigger/steal (worst) | 37 | 37 | same |
| 808lab | display frame, peak | 182,057 | 46,243 | −74.6% |
| 808lab | display frame, mean | 48,754 | 14,215 | −70.8% |
| patchboy | voice render, peak | 60,106 | 11,797 | −80.4% |
| patchboy | voice render, mean | 9,436 | 2,998 | −68.2% |
| patchboy | all voices, one block | 478,241 | 90,913 | −81.0% |
| patchboy | first block after a start | 60,106 | 11,797 | −80.4% |
| patchboy | block with a parameter step | 15,873 | 5,545 | −65.1% |
| patchboy | note start/retrigger/steal (worst) | 23 | 23 | same |
| patchboy | router key press | 22,934 | 6,020 | −73.8% |
| patchboy | router key release | 255 | 255 | same |
| patchboy | display frame, peak | 263,536 | 40,049 | −84.8% |
| patchboy | display frame, mean | 162,315 | 31,012 | −80.9% |
| ott | effect block (stereo) | 38,631 | 19,152 | −50.4% |
| ott | effect block with a parameter step | 31,187 | 19,063 | −38.9% |
| compactor | effect block (stereo) | 60,381 | 16,232 | −73.1% |
| compactor | effect block with a parameter step | 36,217 | 15,994 | −55.8% |
| fm2op | voice render, peak | 6,457 | 6,457 | same |
| fm2op | voice render, mean | 6,446 | 6,446 | same |
| fm2op | all voices, one block | 51,656 | 51,656 | same |
| fm2op | first block after a start | 6,457 | 6,457 | same |
| fm2op | block with a parameter step | 6,446 | 6,446 | same |
| fm2op | note start/retrigger/steal (worst) | 48 | 48 | same |
| fm2op | display frame, peak | 24,173 | 24,173 | same |
| fm2op | display frame, mean | 11,153 | 11,153 | same |
| karplus | voice render, peak | 445,150 | 445,150 | same |
| karplus | voice render, mean | 20,199 | 20,199 | same |
| karplus | all voices, one block | 3,467,133 | 3,467,133 | same |
| karplus | first block after a start | 445,150 | 445,150 | same |
| karplus | block with a parameter step | 16,679 | 16,679 | same |
| karplus | note start/retrigger/steal (worst) | 4,137 | 4,137 | same |
| karplus | display frame, peak | 876,324 | 876,324 | same |
| karplus | display frame, mean | 133,181 | 133,181 | same |
| macroosc | voice render, peak | 42,369 | 42,369 | same |
| macroosc | voice render, mean | 13,431 | 13,431 | same |
| macroosc | all voices, one block | 330,590 | 330,590 | same |
| macroosc | first block after a start | 41,712 | 41,712 | same |
| macroosc | block with a parameter step | 34,291 | 34,291 | same |
| macroosc | note start/retrigger/steal (worst) | 1,040 | 1,040 | same |
| macroosc | display frame, peak | 9,734 | 9,734 | same |
| macroosc | display frame, mean | 4,565 | 4,565 | same |
| pingpong | effect block (stereo) | 32,093 | 32,093 | same |
| pingpong | effect block with a parameter step | 22,634 | 22,634 | same |
| ringmod | effect block (stereo) | 42,987 | 42,987 | same |
| ringmod | effect block with a parameter step | 42,299 | 42,299 | same |
| timestretch | voice render, peak | 65,741 | 65,741 | same |
| timestretch | voice render, mean | 11,702 | 11,702 | same |
| timestretch | all voices, one block | 525,928 | 525,928 | same |
| timestretch | first block after a start | 58,003 | 58,003 | same |
| timestretch | block with a parameter step | 42,310 | 42,310 | same |
| timestretch | note start/retrigger/steal (worst) | 516 | 516 | same |
| timestretch | sample preparation, total (max20s) | 64,053,618 | 64,053,618 | same |
| timestretch | sample preparation, worst 4096-frame step | 364,078 | 364,078 | same |

| Full-OS scene (audio block, budget 580,352) | Before peak | After peak | Change | After, % of block |
| --- | ---: | ---: | ---: | ---: |
| stock-busy (prism epiano organ axis dissolve hardsync simple prism, 4 voices, sends 5+0) | 364,345 | 364,345 | same | 62.8% |
| ours-dense (hoover reese maul rupture lab808 wavestack hoover(max) reese(max), 4 voices, sends ott+compactor) | 646,004 | 536,058 | −17.0% | 92.3% |
| mixed (prism epiano organ axis hoover(max) reese(max) maul wavestack(max), 4 voices, sends ott+compactor) | 601,167 | 518,192 | −13.8% | 89.3% |
| ours-max-8voice (hoover(max) reese(max) maul(max) rupture(max) lab808(max) wavestack(max) hoover(max) reese(max), 8 voices, sends ott+compactor) | 781,246 | 629,325 | −19.4% | 108.4% |

| Mirror stream (cycles per present, mean) | Before | After | Change | COMPLETE frames/s before → after |
| --- | ---: | ---: | ---: | --- |
| hoover | 941,738 | 449,170 | −52.3% | 60.06 → 60.06 |
| 808lab | 974,788 | 480,055 | −50.8% | 43.2 → 59.01 |
| maul | 808,357 | 429,523 | −46.9% | 11.06 → 32.14 |
| patchboy | 258,244 | 149,085 | −42.3% | 0.53 → 0.53 |
| reese | 973,247 | 576,487 | −40.8% | 0 → 55.32 |
| rupture | 521,464 | 326,835 | −37.3% | 40.04 → 60.06 |
| wavefile | 622,068 | 323,139 | −48.1% | 60.06 → 60.06 |
| wavestack | 622,106 | 323,209 | −48.0% | 60.06 → 60.06 |

The before mirror numbers for Maul and Rupture are from the combined-unit frames (see above).
Patchboy's screen changes too rarely to commit many frames, so its rate is unchanged.

**#2737 (fit-and-finish audit):** a fifth scene, `ours-max-8voice-viper`, adds Viper (it was in no
scene): 641,230 peak, 110.5 % of the block. Firmware from the Build 8.5 tree runs every scene 448
cycles slower than the #2688 numbers, with every fingerprint unchanged, so the scene baseline was
rewritten. Per-machine and scene targets, and who picks up each proposal below:
[docs/finish/README.md](finish/README.md#targets).

**Not merged (proposals for Will):**

1. **Maul high-note aliasing** (sound-changing; `task/2691-maul-alias` cb0218a). Above C5, Crush's
   drive and fold ease off with pitch. Notes up to C5 are bit-identical and there is no per-sample
   cost. At C6, aliasing drops from −21 to −58 dB on Jawbreaker, −18 to −35 dB on Acid Goblin and
   −10 to −35 dB on Double Bite. A/B WAVs: `maul-highnotes-A-current.wav` and
   `maul-highnotes-B-tamed-crush.wav`, in task 2691's thread and re-sent in #2696's.
2. **Sound-changing ideas, not built** (#2692): update Hoover's ensemble sweep every 8 samples
   (about −10 cycles a sample), and draw Reese's display with half the columns (about −40% display
   work, visibly coarser).
3. **Blackfin-specific kernels, bit-exact but blocked by the SDK's machine-source rule** (no asm,
   `__bfin__` or `#if` in `machines/`). They need SDK helpers first:
   - `task/2689-sdk-primitives`: 16×16 multiply, min/max and two-sample crossfade. Brings Wavestack's
     voice peak to 18,408 (measured before the lane's later work).
   - `task/2690-asm`: Spectral's partial loop (render 24,664 → 22,120) and preparation butterfly
     (−24%).
   - A 16-bit multiply would take 808lab's voice from 14,016 to about 12,600.
   - Hand-written loops for Hoover's saw pair, ensemble and Drive: estimated peak about 19–20k.
4. **OTT 64-frame passes** (bit-exact, −3.8%): doubles OTT's stack to about 1.9 KB. Kept at 32
   frames until the device's audio stack budget is known.

## Results

<!-- BEGIN GENERATED -->
<!-- tools/perfdeep/report.mjs from tools/perfdeep/baseline/*.json; do not edit by hand -->

Baseline: xyboy `8c422bde6fda`, SDK `bbf2ff84bb74` (headers 96ffb6ed92ec8a58). 1,786 fingerprinted cases.

### Every machine × path

Cycles are per call: a voice render is one voice, one 64-frame block; "all voices" is the sum over the case's voices in one block; display is one frame on the GUI chip; preparation is a whole sample in 4096-frame steps on a file worker. **vs 24k** is the peak against the repository's 24,000-cycle voice caution target (SDK `tooling/cpu.py`: aim under 15k, drop risk above 24k per voice; effects aim under 30k, risk above 48k per block).

| Machine | Path | Peak | Mean | Worst case | vs 24k |
| --- | --- | ---: | ---: | --- | ---: |
| **hoover** | voice render | 24,141 | 16,198 | lfo-all-max-high | 1.01× ⚠ |
| **hoover** | all voices, one block | 188,591 | 129,583 | lfo-all-max-high |  |
| **hoover** | first block after a start | 23,788 | 16,939 | steal-max | 0.99× |
| **hoover** | block with a parameter step | 24,141 | 16,345 | lfo-all-max-high | 1.01× ⚠ |
| **hoover** | note start (initialize + start) | 1,110 | 1,110 |  |  |
| **hoover** | retrigger (start on a playing voice) | 8 | 8 |  |  |
| **hoover** | steal (destroy, zero, initialize, start) | 1,115 | 1,115 |  |  |
| **hoover** | display frame (worst state) | 32,962 | 25,153 | presets-alternates |  |
| **reese** | voice render | 23,128 | 13,502 | sweep-22 | 0.96× |
| **reese** | all voices, one block | 183,019 | 108,015 | lfo-all-max-high |  |
| **reese** | first block after a start | 22,990 | 14,310 | sweep-22 | 0.96× |
| **reese** | block with a parameter step | 23,109 | 12,209 | lfo-all-max-high | 0.96× |
| **reese** | note start (initialize + start) | 304 | 304 |  |  |
| **reese** | retrigger (start on a playing voice) | 135 | 135 |  |  |
| **reese** | steal (destroy, zero, initialize, start) | 309 | 309 |  |  |
| **reese** | display frame (worst state) | 43,955 | 24,616 | extremes |  |
| **maul** | voice render | 13,766 | 13,253 | lfo-all-max-high | 0.57× |
| **maul** | all voices, one block | 109,977 | 106,026 | high-default |  |
| **maul** | first block after a start | 13,386 | 13,160 | high-default | 0.56× |
| **maul** | block with a parameter step | 13,766 | 13,358 | lfo-all-max-high | 0.57× |
| **maul** | note start (initialize + start) | 49 | 49 |  |  |
| **maul** | retrigger (start on a playing voice) | 14 | 14 |  |  |
| **maul** | steal (destroy, zero, initialize, start) | 54 | 54 |  |  |
| **maul** | display frame (worst state) | 11,191 | 6,429 | sweep |  |
| **rupture** | voice render | 13,953 | 13,028 | sweep-18 | 0.58× |
| **rupture** | all voices, one block | 109,666 | 104,224 | high-max |  |
| **rupture** | first block after a start | 13,864 | 13,289 | high-max | 0.58× |
| **rupture** | block with a parameter step | 13,756 | 12,993 | lfo-all-max-high | 0.57× |
| **rupture** | note start (initialize + start) | 330 | 330 |  |  |
| **rupture** | retrigger (start on a playing voice) | 291 | 283 |  |  |
| **rupture** | steal (destroy, zero, initialize, start) | 335 | 335 |  |  |
| **rupture** | display frame (worst state) | 7,843 | 5,391 | reduced |  |
| **lab808** | voice render | 13,614 | 11,683 | lfo-all | 0.57× |
| **lab808** | all voices, one block | 108,912 | 93,462 | lfo-all |  |
| **lab808** | first block after a start | 12,938 | 12,233 | retrigger-max | 0.54× |
| **lab808** | block with a parameter step | 13,614 | 12,712 | lfo-all | 0.57× |
| **lab808** | note start (initialize + start) | 38 | 38 |  |  |
| **lab808** | retrigger (start on a playing voice) | 19 | 19 |  |  |
| **lab808** | steal (destroy, zero, initialize, start) | 43 | 43 |  |  |
| **lab808** | display frame (worst state) | 59,422 | 30,766 | presets-alternates |  |
| **patchboy** | voice render | 11,834 | 3,009 | corner-1 | 0.49× |
| **patchboy** | all voices, one block | 90,250 | 24,075 | corner-1 |  |
| **patchboy** | first block after a start | 11,834 | 5,865 | corner-1 | 0.49× |
| **patchboy** | block with a parameter step | 5,545 | 3,220 | lfo-all-max-high | 0.23× |
| **patchboy** | note start (initialize + start) | 18 | 18 |  |  |
| **patchboy** | retrigger (start on a playing voice) | 9 | 9 |  |  |
| **patchboy** | steal (destroy, zero, initialize, start) | 23 | 23 |  |  |
| **patchboy** | router key press (full chord) | 6,069 | 2,549 | capture-then-play |  |
| **patchboy** | router key release | 260 | 50 | capture-then-play |  |
| **patchboy** | display frame (worst state) | 30,340 | 7,456 | extremes |  |
| **wavestack** | voice render | 17,851 | 7,602 | sweep-06 | 0.74× |
| **wavestack** | all voices, one block | 135,012 | 60,816 | lfo-all |  |
| **wavestack** | first block after a start | 17,781 | 8,682 | sweep-10 | 0.74× |
| **wavestack** | block with a parameter step | 17,646 | 6,276 | lfo-all | 0.74× |
| **wavestack** | note start (initialize + start) | 148 | 148 |  |  |
| **wavestack** | retrigger (start on a playing voice) | 117 | 16 |  |  |
| **wavestack** | steal (destroy, zero, initialize, start) | 153 | 153 |  |  |
| **wavestack** | display frame (worst state) | 74,532 | 33,025 | dropped-frames |  |
| **wavefile** | voice render | 17,096 | 6,368 | sweep-02 | 0.71× |
| **wavefile** | all voices, one block | 126,172 | 50,942 | sweep-02 |  |
| **wavefile** | first block after a start | 16,193 | 7,670 | sweep-02 | 0.67× |
| **wavefile** | block with a parameter step | 15,891 | 5,161 | lfo-all | 0.66× |
| **wavefile** | note start (initialize + start) | 155 | 155 |  |  |
| **wavefile** | retrigger (start on a playing voice) | 117 | 16 |  |  |
| **wavefile** | steal (destroy, zero, initialize, start) | 155 | 155 |  |  |
| **wavefile** | sample preparation (whole sample) | 22,373,709 | — | serum-256 |  |
| **wavefile** | preparation, worst 4096-frame step | 280,483 | — | serum-256 |  |
| **wavefile** | display frame (worst state) | 74,675 | 34,384 | default-cycle-4096x16 |  |
| **spectral** | voice render | 21,200 | 13,519 | lfo-all | 0.88× |
| **spectral** | all voices, one block | 84,472 | 54,074 | lfo-all |  |
| **spectral** | first block after a start | 20,612 | 14,458 | extreme-smear-1.000 | 0.86× |
| **spectral** | block with a parameter step | 21,200 | 15,365 | lfo-all | 0.88× |
| **spectral** | note start (initialize + start) | 615 | 615 |  |  |
| **spectral** | retrigger (start on a playing voice) | 245 | 74 |  |  |
| **spectral** | steal (destroy, zero, initialize, start) | 615 | 615 |  |  |
| **spectral** | sample preparation (whole sample) | 47,053,837 | — | stereo |  |
| **spectral** | preparation, worst 4096-frame step | 667,345 | — | full-scale-noise |  |
| **spectral** | display frame (worst state) | 14,661 | 11,451 | default-full-scale-noise |  |
| **ott** | effect block (stereo) | 18,320 | 17,709 | sweep-07 |  |
| **ott** | effect block with a parameter step | 18,069 | 17,634 | lfo-square-gain |  |
| **compactor** | effect block (stereo) | 25,875 | 9,516 | sweep-14 |  |
| **compactor** | effect block with a parameter step | 18,412 | 13,511 | lfo-square-range |  |
| **compactor** | sidechain on (all max, by mode) | 13,907 | 6,807 | max-mode1-sidechain-on |  |
| **compactor** | sidechain off (all max, by mode) | 13,987 | 6,830 | max-mode1-sidechain-off |  |
| fm2op (core, reference) | voice render | 6,457 | 6,446 | legacy-default | 0.27× |
| fm2op (core, reference) | all voices, one block | 51,656 | 51,571 | legacy-default |  |
| fm2op (core, reference) | first block after a start | 6,457 | 6,457 | legacy-default | 0.27× |
| fm2op (core, reference) | block with a parameter step | 6,446 | 6,446 | lfo-sine-ratio | 0.27× |
| fm2op (core, reference) | note start (initialize + start) | 43 | 43 |  |  |
| fm2op (core, reference) | retrigger (start on a playing voice) | 24 | 24 |  |  |
| fm2op (core, reference) | steal (destroy, zero, initialize, start) | 48 | 48 |  |  |
| fm2op (core, reference) | display frame (worst state) | 24,179 | 11,157 | retrigger |  |
| karplus (core, reference) | voice render | 375,476 | 19,399 | sweep-03 | 15.64× ⚠ |
| karplus (core, reference) | all voices, one block | 2,929,608 | 155,188 | low-default |  |
| karplus (core, reference) | first block after a start | 375,476 | 112,947 | sweep-03 | 15.64× ⚠ |
| karplus (core, reference) | block with a parameter step | 16,544 | 15,629 | lfo-sine-bright | 0.69× |
| karplus (core, reference) | note start (initialize + start) | 4,132 | 4,132 |  |  |
| karplus (core, reference) | retrigger (start on a playing voice) | 8 | 8 |  |  |
| karplus (core, reference) | steal (destroy, zero, initialize, start) | 4,137 | 4,137 |  |  |
| karplus (core, reference) | display frame (worst state) | 860,079 | 126,046 | retrigger |  |
| macroosc (core, reference) | voice render | 40,279 | 13,290 | sweep-20 | 1.68× ⚠ |
| macroosc (core, reference) | all voices, one block | 317,197 | 106,322 | sweep-20 |  |
| macroosc (core, reference) | first block after a start | 39,915 | 12,947 | sweep-20 | 1.66× ⚠ |
| macroosc (core, reference) | block with a parameter step | 31,272 | 13,977 | lfo-sine-model | 1.30× ⚠ |
| macroosc (core, reference) | note start (initialize + start) | 525 | 525 |  |  |
| macroosc (core, reference) | retrigger (start on a playing voice) | 10 | 10 |  |  |
| macroosc (core, reference) | steal (destroy, zero, initialize, start) | 555 | 555 |  |  |
| macroosc (core, reference) | display frame (worst state) | 9,686 | 4,487 | chord8-ramps |  |
| timestretch (core, reference) | voice render | 65,741 | 11,689 | sweep-18 | 2.74× ⚠ |
| timestretch (core, reference) | all voices, one block | 525,928 | 93,515 | sweep-18 |  |
| timestretch (core, reference) | first block after a start | 57,830 | 9,380 | sweep-18 | 2.41× ⚠ |
| timestretch (core, reference) | block with a parameter step | 42,132 | 12,966 | lfo-all | 1.76× ⚠ |
| timestretch (core, reference) | note start (initialize + start) | 422 | 385 |  |  |
| timestretch (core, reference) | retrigger (start on a playing voice) | 11 | 11 |  |  |
| timestretch (core, reference) | steal (destroy, zero, initialize, start) | 386 | 386 |  |  |
| timestretch (core, reference) | sample preparation (whole sample) | 64,040,610 | — | max20s |  |
| timestretch (core, reference) | preparation, worst 4096-frame step | 364,042 | — | full-scale-noise |  |
| pingpong (core, reference) | effect block (stereo) | 32,040 | 22,189 | zeros |  |
| pingpong (core, reference) | effect block with a parameter step | 22,546 | 21,730 | lfo-square-feedback |  |
| ringmod (core, reference) | effect block (stereo) | 42,691 | 32,421 | sweep-07 |  |
| ringmod (core, reference) | effect block with a parameter step | 42,222 | 27,203 | lfo-square-low_cut |  |
| **xyscreen mirror** | present, hoover screen (2 s animated) | 574,282 | 283,894 | 58.48 sent / 58.48 complete fps |  |
| **xyscreen mirror** | present, lab808 screen (2 s animated) | 189,754 | 173,317 | 59.53 sent / 59.53 complete fps |  |
| **xyscreen mirror** | present, maul screen (2 s animated) | 829,531 | 352,311 | 25.29 sent / 24.76 complete fps |  |
| **xyscreen mirror** | present, patchboy screen (2 s animated) | 136,430 | 135,625 | 0.53 sent / 0.53 complete fps |  |
| **xyscreen mirror** | present, reese screen (2 s animated) | 501,343 | 472,600 | 60.06 sent / 60.06 complete fps |  |
| **xyscreen mirror** | present, rupture screen (2 s animated) | 751,907 | 564,997 | 59.01 sent / 57.95 complete fps |  |
| **xyscreen mirror** | present, viper screen (2 s animated) | 385,605 | 340,627 | 60.06 sent / 60.06 complete fps |  |
| **xyscreen mirror** | present, wavefile screen (2 s animated) | 467,880 | 401,171 | 60.06 sent / 60.06 complete fps |  |
| **xyscreen mirror** | present, wavestack screen (2 s animated) | 377,757 | 309,440 | 60.06 sent / 60.06 complete fps |  |

### Display peak cycles per screen state

Frame-callback cycles on the GUI chip (a 60.06 Hz frame is 6.66 M cycles). Sample machines draw with their main source ready; their extra states (other sources, none/pending/failed) are in the baseline JSON.

| State | hoover | reese | maul | rupture | lab808 | patchboy | wavestack | wavefile | spectral | fm2op | karplus | macroosc |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| idle | 30,119 | 20,786 | 10,495 | 5,285 | 1,858 | 26,440 | 50,601 | 48,654 | 10,797 | 23,897 | 49,166 | 9,307 |
| default | 30,164 | 21,022 | 10,495 | 5,654 | 58,218 | 26,440 | 50,601 | 48,654 | 11,026 | 23,981 | 187,976 | 9,307 |
| stress | 30,119 | 32,223 | 10,495 | 5,950 | 56,392 | 28,047 | 74,388 | 74,514 | 14,553 | 24,049 | 255,800 | 9,643 |
| sweep | 32,030 | 32,207 | 11,191 | 5,706 | 34,232 | 28,618 | 58,673 | 56,553 | 12,987 | 24,014 | 118,570 | 9,462 |
| presets-alternates | 32,962 | 43,741 | 10,914 | 5,769 | 59,422 | 28,328 | 58,621 | 58,261 | 13,374 | 24,057 | 188,027 | 9,161 |
| chord8-ramps | 31,819 | 36,676 | 10,897 | 5,911 | 56,107 | 26,440 | 71,839 | 60,182 | 13,383 | 23,971 | 118,321 | 9,686 |
| high-notes | 30,119 | 32,187 | 10,495 | 5,911 | 59,331 | 26,440 | 61,512 | 60,182 | 13,096 | 23,971 | 117,787 | 9,686 |
| extremes | 32,160 | 43,955 | 11,110 | 5,841 | 58,388 | 30,340 | 66,919 | 66,417 | 12,185 | 23,447 | 118,856 | 9,201 |
| reduced | 30,008 | 28,158 | 10,310 | 7,843 | 55,553 | 28,047 | 60,042 | 59,459 | 14,429 | 23,616 | 118,302 | 9,643 |
| retrigger | 30,143 | 21,170 | 10,495 | 5,683 | 20,936 | 26,440 | 50,601 | 48,654 | 11,010 | 24,179 | 860,079 | 9,307 |
| dropped-frames | 30,470 | 35,848 | 10,577 | 6,022 | 57,105 | 28,047 | 74,532 | 74,648 | 14,633 | 24,059 | 264,462 | 9,643 |
| track-change | 30,144 | 21,128 | 10,548 | 5,690 | 28,588 | 26,521 | 50,610 | 48,660 | 11,026 | 23,963 | 117,506 | 9,307 |

### Sample preparation

Whole-sample cycles (ms at 400 MHz) and the worst 4096-frame step. Sources are generated by `corpus.mjs` (no WAVs are committed).

| Machine | Source | Total | ms | Worst step | Status |
| --- | --- | ---: | ---: | ---: | --- |
| wavefile | serum-8 | 3,291,717 | 8.2 | 277,558 | ready |
| wavefile | serum-64 | 22,373,558 | 55.9 | 280,473 | ready |
| wavefile | serum-256 | 22,373,709 | 55.9 | 280,483 | ready |
| wavefile | waveedit-64x256 | 11,730,751 | 29.3 | 146,074 | ready |
| wavefile | cycle-1024x32 | 5,600,991 | 14.0 | 277,973 | ready |
| wavefile | cycle-4096x16 | 11,191,687 | 28.0 | 278,804 | ready |
| wavefile | cycle-128x64 | 1,407,914 | 3.5 | 277,302 | ready |
| wavefile | not-a-table | 0 | 0.0 | 0 | declined |
| wavefile | silence-2048x8 | 7,217,090 | 18.0 | 105,729 | ready |
| spectral | hit | 10,116,152 | 25.3 | 601,232 | ready |
| spectral | bell | 42,992,126 | 107.5 | 638,610 | ready |
| spectral | stereo | 47,053,837 | 117.6 | 650,198 | ready |
| spectral | rate48k | 43,269,544 | 108.2 | 641,476 | ready |
| spectral | max20s | 42,788,723 | 107.0 | 624,324 | ready |
| spectral | full-scale-noise | 42,945,319 | 107.4 | 667,345 | ready |
| spectral | silence | 31,326,286 | 78.3 | 548,286 | ready |
| timestretch (core) | hit | 387,131 | 1.0 | 299,852 | ready |
| timestretch (core) | bell | 3,894,165 | 9.7 | 306,234 | ready |
| timestretch (core) | stereo | 7,752,388 | 19.4 | 304,096 | ready |
| timestretch (core) | rate48k | 4,221,351 | 10.6 | 303,220 | ready |
| timestretch (core) | max20s | 64,040,610 | 160.1 | 303,176 | ready |
| timestretch (core) | full-scale-noise | 3,909,933 | 9.8 | 364,042 | ready |
| timestretch (core) | silence | 1,711,761 | 4.3 | 317,856 | ready |

### Full-OS scenes (#2637 emulator)

Whole OS audio block (mixer, stock envelopes/filters/effects, our machines through the SDK adapters) in firmware `ec6d4b88c10b6702` built from this tree. Budget: 580,499 cycles per block at 400 MHz.

| Scene | Tracks | Voices/track | Sends | Mean | Peak | Mean % | Peak % |
| --- | --- | ---: | --- | ---: | ---: | ---: | ---: |
| stock-busy | prism epiano organ axis dissolve hardsync simple prism | 4 | 5+0 | 362,646 | 364,795 | 62.5% | 62.8% |
| ours-dense | hoover reese maul rupture lab808 wavestack hoover(max) reese(max) | 4 | ott+compactor | 510,438 | 534,674 | 87.9% | 92.1% |
| mixed | prism epiano organ axis hoover(max) reese(max) maul wavestack(max) | 4 | ott+compactor | 508,482 | 511,221 | 87.6% | 88.1% |
| ours-max-8voice | hoover(max) reese(max) maul(max) rupture(max) lab808(max) wavestack(max) hoover(max) reese(max) | 8 | ott+compactor | 611,414 | 612,996 | 105.3% | 105.6% ⚠ |
| ours-max-8voice-viper | hoover(max) reese(max) maul(max) rupture(max) lab808(max) wavestack(max) viper(max) viper(max) | 8 | ott+compactor | 622,047 | 623,620 | 107.2% | 107.4% ⚠ |

### Mirror vector cases (bin/cycles-mirror)

| Case | Cycles |
| --- | ---: |
| idle-option-built-in-no-host | 35 |
| keyframe-maul-start-first-frame | 944,450 |
| rate-limited-present-30-of-60-hz | 182 |
| static-screen-scan-only | 135,612 |
| busy-ring-no-work-should-reach-ddr | 296 |
| knob-turn-maul-45-46-typical | 220,006 |
| full-redraw-black-red-all-tiles | 663,191 |
| full-redraw-red-maul-worst-real-screen | 955,770 |
| full-redraw-noise-768-byte-tiles | 476,714 |

### Top 10 audio-chip hotspots

Ranked by cycles per 64-frame block at stake in the worst case found: a voice function's cycles per call times the voices playing, an effect's per block. Classes are cycles per call spent in 32-bit multiplies (`Rx *= Ry`), divide helpers/`DIVS`/`DIVQ`, stack (`[SP±]`/`[FP±]`, i.e. spills and locals), call/prologue overhead and conditional branches.

| # | Lane | Machine | Path (worst case) | Function | Cycles/call | ×voices | Hottest loop | Classes |
| ---: | --- | --- | --- | --- | ---: | ---: | --- | --- |
| 1 | #2691 | maul | render (lfo-all-max-high) | `maul::render` | 9,799 | 8 | loop +0x8b8..+0x970 (79 insns): 3,486/call, 7 stack ops, 2 mul32 | call 39, stack 579, branch 235, mul32 528, divide 10 |
| 2 | #2689 | wavefile | render (sweep-02) | `wavestack::{anonymous}::dispatch` | 8,168 | 8 | loop +0x50..+0x9a (31 insns): 7,936/call, 3 stack ops | call 84, stack 824, branch 4 |
| 3 | #2692 | hoover | render (lfo-all-max-high) | `hoover::{anonymous}::layer_block<true>` | 7,833 | 8 | loop +0x30..+0x6a (26 insns): 6,256/call | call 73, stack 49, branch 1,406, mul32 207 |
| 4 | #2689 | wavestack | render (sweep-06) | `wavestack::{anonymous}::dispatch` | 7,740 | 8 | loop +0x1a4..+0x1e8 (27 insns): 6,932/call | call 84, stack 52, branch 1,922 |
| 5 | #2692 | reese | render (sweep-22) | `dirt::process` | 6,297 | 8 | loop +0x1b2..+0x22e (48 insns): 3,072/call | call 34, stack 21, branch 83, mul32 30, divide 10 |
| 6 | #2690 | spectral | render (lfo-all) | `spectral::render_sample` | 12,546 | 4 | loop +0xc00..+0xcb2 (69 insns): 4,413/call, 1 stack ops | call 93, stack 652, branch 1,361, divide 15, mul32 553 |
| 7 | #2692 | hoover | render (lfo-all-max-high) | `dirt::process` | 5,805 | 8 | loop +0x3c8..+0x42e (39 insns): 2,087/call | call 34, stack 21, branch 79, mul32 29, divide 10 |
| 8 | #2692 | reese | render (sweep-22) | `reese::render` | 5,714 | 8 | loop +0x1f0..+0x208 (11 insns): 704/call | call 89, stack 123, branch 955, mul32 117, divide 30 |
| 9 | #2692 | hoover | render (lfo-all-max-high) | `hoover::{anonymous}::ensemble_block` | 5,308 | 8 | loop +0x7e..+0x94 (10 insns): 640/call, 1 stack ops | call 21, stack 73, branch 683, mul32 24 |
| 10 | #2693 | patchboy | render (corner-1) | `patchboy::add_note` | 5,248 | 8 | loop +0xb8..+0xcc (9 insns): 4,198/call | call 168, branch 57, mul32 27, stack 64 |

### Top GUI-chip hotspots (display, preparation, routing)

| # | Lane | Machine | Path (worst case) | Function | Cycles/call | Hottest loop | Classes |
| ---: | --- | --- | --- | --- | ---: | --- | --- |
| 1 | #2693 | lab808 | display (display:presets-alternates) | `lab808::display` | 36,829 | loop +0x8e6..+0x914 (24 insns): 115/call, 1 stack ops | call 54, branch 4,893, stack 2,192, mul32 338, divide 20 |
| 2 | #2689 | wavestack | display (display:dropped-frames) | `wavestack::{anonymous}::draw` | 33,782 | loop +0x100a..+0x108a (60 insns): 4,031/call, 2 stack ops, 1 mul32 | call 159, stack 1,352, branch 6,293, mul32 3,627, divide 48 |
| 3 | #2689 | wavefile | display (display:default-cycle-4096x16) | `wavestack::{anonymous}::draw` | 33,492 | loop +0x1040..+0x10c0 (60 insns): 4,539/call, 2 stack ops, 1 mul32 | call 157, stack 1,548, branch 6,258, mul32 3,605, divide 49 |
| 4 | #2690 | spectral | prepare (prepare:stereo) | `spectral::fft` | 26,950,556 (whole sample) | loop +0x306..+0x3ea (65 insns): 7,794,048/call, 2 stack ops | call 4,032, stack 118,752, branch 1,319,728 |
| 5 | #2689 | wavefile | prepare (prepare:serum-256) | `wavefile::prepare_step` | 22,359,239 (whole sample) | loop +0x62a..+0x6ac (54 insns): 6,621,504/call, 2 stack ops | call 2,624, stack 317,411, branch 1,163,846, mul32 8,544, divide 320 |
| 6 | #2692 | reese | display (display:extremes) | `reese::display` | 21,828 | loop +0x4d0..+0x4dc (7 insns): 1,257/call | call 280, stack 906, branch 4,852, mul32 3,091, divide 222 |
| 7 | #2692 | hoover | display (display:presets-alternates) | `hoover::display` | 20,467 | loop +0xdb2..+0xe2a (57 insns): 8,408/call, 3 stack ops, 3 mul32 | call 150, stack 658, branch 5,122, divide 33, mul32 1,932 |
| 8 | #2690 | spectral | prepare (prepare:stereo) | `spectral::prepare_step` | 19,923,706 (whole sample) | loop +0x402..+0x420 (14 insns): 5,421,556/call | call 17,403, stack 12,540, divide 11,790, mul32 12,090, branch 5,511,823 |
| 9 | #2690 | spectral | display (display:default-full-scale-noise) | `spectral::display` | 13,580 | loop +0x5e0..+0x664 (56 insns): 6,561/call | call 57, stack 274, branch 4,297, mul32 371, divide 4 |
| 10 | #2689 | wavestack | display (display:dropped-frames) | `wavestack::{anonymous}::slice_points` | 10,580 | loop +0x144..+0x1d6 (65 insns): 1,319/call, 2 stack ops, 2 mul32 | call 192, stack 272, branch 484, mul32 888 |

### Ranked hotspots per machine

For each path, the worst case re-run under the ISS profiler; the top functions with cycles per call, share of the path, stack frame (`-fstack-usage`), code bytes, instruction-class cycles and their hottest hardware loops (offsets into the function; read them in the build's `unit*.s` / `disasm.txt` under `$OPXY_PRIVATE/work/perfdeep/build/<machine>-<hash>/`).

#### hoover — lane #2692

- **render** — worst case `lfo-all-max-high`: 21,423 cycles/call over 1024 calls
  - `hoover::{anonymous}::layer_block<true>` 7,833 (36.6%), 280 B code; call 73, stack 49, branch 1,406, mul32 207; loop +0x30..+0x6a (26 insns): 6,256/call
  - `dirt::process` 5,805 (27.1%), frame 4 B, 1200 B code, 2 divide call sites; call 34, stack 21, branch 79, mul32 29, divide 10; loop +0x3c8..+0x42e (39 insns): 2,087/call; loop +0x2a8..+0x2e2 (24 insns): 1,536/call; loop +0xce..+0x104 (21 insns): 1,344/call
  - `hoover::{anonymous}::ensemble_block` 5,308 (24.8%), frame 256 B, 670 B code; call 21, stack 73, branch 683, mul32 24; loop +0x7e..+0x94 (10 insns): 640/call, 1 stack ops; loop +0x174..+0x184 (7 insns): 448/call
  - `hoover::render` 2,042 (9.5%), frame 632 B, 1844 B code, 4 divide call sites; call 74, stack 84, branch 538, mul32 147, divide 22; loop +0x278..+0x392 (129 insns): 569/call, 5 stack ops, 7 mul32; loop +0x48c..+0x490 (3 insns): 192/call; loop +0x3a2..+0x3a2 (1 insns): 64/call
  - `___udivsi3` 409 (1.9%), 212 B code; branch 77, call 57, stack 13
- **display** — worst case `display:presets-alternates`: 25,266 cycles/call over 1055 calls
  - `hoover::display` 20,467 (81%), frame 268 B, 5784 B code, 7 divide call sites; call 150, stack 658, branch 5,122, divide 33, mul32 1,932; loop +0xdb2..+0xe2a (57 insns): 8,408/call, 3 stack ops, 3 mul32; loop +0x9be..+0xa60 (74 insns): 2,774/call, 4 mul32; loop +0xea2..+0xea6 (3 insns): 159/call, 1 mul32
  - `hoover::{anonymous}::cells` 2,622 (10.4%), frame 276 B, 1026 B code, 1 divide call sites; call 55, stack 82, branch 888, mul32 150, divide 40; loop +0x14c..+0x1de (66 insns): 1,244/call, 2 stack ops, 3 mul32
  - `hoover::{anonymous}::log2q8` 1,080 (4.3%), frame 0 B, 110 B code; branch 168, call 93
  - `___udivsi3` 756 (3%), 212 B code; branch 124, call 100, stack 13; loop +0x36..+0x40 (5 insns): 115/call
  - `___divsi3` 234 (0.9%), 34 B code, 1 divide call sites; call 136, divide 49, stack 19

#### reese — lane #2692

- **render** — worst case `sweep-22`: 22,112 cycles/call over 320 calls
  - `dirt::process` 6,297 (28.5%), frame 4 B, 1200 B code, 2 divide call sites; call 34, stack 21, branch 83, mul32 30, divide 10; loop +0x1b2..+0x22e (48 insns): 3,072/call; loop +0x2a8..+0x2e2 (24 insns): 1,536/call; loop +0xce..+0x104 (21 insns): 1,344/call
  - `reese::render` 5,714 (25.8%), frame 884 B, 1986 B code, 1 divide call sites; call 89, stack 123, branch 955, mul32 117, divide 30; loop +0x1f0..+0x208 (11 insns): 704/call; loop +0x1bc..+0x1ca (8 insns): 248/call; loop +0x36a..+0x36a (1 insns): 64/call
  - `reese::{anonymous}::layer_block<-3l, 0ul>` 1,946 (8.8%), 314 B code; call 21, stack 12, branch 151, mul32 6; loop +0x30..+0x70 (29 insns): 1,863/call
  - `reese::{anonymous}::layer_block<3l, 0ul>` 1,821 (8.2%), 312 B code; call 21, stack 12, branch 152, mul32 6; loop +0x2e..+0x6a (27 insns): 1,735/call
  - `reese::{anonymous}::layer_block<1l, 0ul>` 1,747 (7.9%), 284 B code; call 17, stack 10, branch 151, mul32 6; loop +0x2c..+0x66 (26 insns): 1,671/call
- **display** — worst case `display:extremes`: 29,661 cycles/call over 73 calls
  - `reese::display` 21,828 (73.6%), frame 1428 B, 7724 B code, 24 divide call sites; call 280, stack 906, branch 4,852, mul32 3,091, divide 222; loop +0x4d0..+0x4dc (7 insns): 1,257/call; loop +0x15a4..+0x1600 (43 insns): 1,147/call, 2 mul32; loop +0x9ce..+0x9d6 (5 insns): 896/call, 1 mul32
  - `reese::{anonymous}::saw_columns` 4,151 (14%), frame 0 B, 114 B code; call 52, stack 20, branch 900, mul32 195; loop +0x28..+0x6c (30 insns): 4,047/call, 1 mul32
  - `___udivsi3` 2,624 (8.8%), 212 B code; branch 492, call 372, stack 73; loop +0x36..+0x40 (5 insns): 71/call
  - `___divsi3` 622 (2.1%), 34 B code, 1 divide call sites; call 363, divide 130, stack 52
  - `reese::{anonymous}::percent` 216 (0.7%), frame 8 B, 234 B code, 2 divide call sites; call 34, branch 36, stack 13, divide 5; loop +0x76..+0x80 (6 insns): 48/call; loop +0x9e..+0x9e (1 insns): 10/call

#### maul — lane #2691

- **render** — worst case `lfo-all-max-high`: 13,583 cycles/call over 1024 calls
  - `maul::render` 9,799 (72.1%), frame 1244 B, 2808 B code, 2 divide call sites; call 39, stack 579, branch 235, mul32 528, divide 10; loop +0x8b8..+0x970 (79 insns): 3,486/call, 7 stack ops, 2 mul32; loop +0x5e8..+0x644 (32 insns): 2,048/call, 1 stack ops; loop +0x44c..+0x4fa (71 insns): 1,694/call, 6 stack ops, 3 mul32
  - `maul::{anonymous}::finish` 3,653 (26.9%), frame 4 B, 286 B code; call 21, stack 144; loop +0x7c..+0x10c (56 insns): 3,584/call, 2 stack ops
  - `___udivsi3` 126 (0.9%), 212 B code; branch 23, call 18, stack 4; loop +0x36..+0x40 (5 insns): 2/call
- **display** — worst case `display:sweep`: 5,883 cycles/call over 2100 calls
  - `maul::display` 4,061 (69%), frame 336 B, 6546 B code, 9 divide call sites; call 89, stack 270, branch 966, mul32 195, divide 22; loop +0xfac..+0x1058 (67 insns): 412/call, 1 stack ops, 1 mul32; loop +0xc72..+0xc82 (7 insns): 207/call; loop +0xe28..+0xe38 (7 insns): 207/call
  - `maul::{anonymous}::family::root` 478 (8.1%), frame 0 B, 164 B code; call 43, branch 201, mul32 15, stack 10
  - `maul::{anonymous}::ring` 475 (8.1%), frame 0 B, 482 B code; call 41, stack 29, branch 145, mul32 29; loop +0x6e..+0x7c (8 insns): 6/call
  - `maul::{anonymous}::headers` 281 (4.8%), frame 24 B, 2508 B code; call 21, branch 105, stack 11, mul32 10; loop +0x2f6..+0x32a (25 insns): 1/call; loop +0x3a2..+0x3ac (6 insns): 1/call; loop +0x616..+0x622 (7 insns): 1/call
  - `___udivsi3` 246 (4.2%), 212 B code; branch 42, call 33, stack 6; loop +0x36..+0x40 (5 insns): 26/call

#### rupture — lane #2691

- **render** — worst case `sweep-18`: 13,056 cycles/call over 320 calls
  - `rupture::{anonymous}::finish` 3,452 (26.4%), frame 4 B, 280 B code; call 21, stack 271; loop +0xb2..+0x104 (30 insns): 1,920/call, 3 stack ops; loop +0x42..+0x82 (23 insns): 1,472/call, 1 stack ops
  - `rupture::{anonymous}::comb_pass<` 2,946 (22.6%), 218 B code; call 21, stack 12; loop +0x50..+0xbc (42 insns): 1,420/call
  - `rupture::render` 2,446 (18.7%), frame 636 B, 2934 B code, 2 divide call sites; call 62, stack 98, branch 387, mul32 79, divide 10; loop +0x456..+0x488 (21 insns): 1,365/call
  - `rupture::{anonymous}::split_bands` 1,574 (12.1%), frame 0 B, 122 B code; call 19, stack 9; loop +0x28..+0x66 (24 insns): 1,536/call
  - `rupture::{anonymous}::drive_exciter` 1,363 (10.4%), frame 0 B, 88 B code; call 11, stack 3; loop +0x20..+0x52 (21 insns): 1,344/call
- **display** — worst case `display:reduced`: 5,016 cycles/call over 241 calls
  - `rupture::display` 4,871 (97.1%), frame 112 B, 5978 B code, 9 divide call sites; call 35, branch 1,146, mul32 45, stack 107, divide 11; loop +0xc14..+0xc4a (25 insns): 2,357/call; loop +0xd22..+0xd3e (11 insns): 340/call; loop +0xe46..+0xe56 (9 insns): 72/call
  - `___udivsi3` 106 (2.1%), 212 B code; branch 23, call 16, stack 2; loop +0x36..+0x40 (5 insns): 6/call
  - `___divsi3` 33 (0.7%), 34 B code, 1 divide call sites; call 19, divide 7, stack 3

#### lab808 — lane #2693

- **render** — worst case `lfo-all`: 13,510 cycles/call over 1024 calls
  - `___udivsi3` 66 (0.5%), 212 B code; branch 10, call 9, stack 1; loop +0x36..+0x40 (5 insns): 8/call
  - `___divsi3` 31 (0.2%), 34 B code, 1 divide call sites; call 18, divide 6, stack 3
- **display** — worst case `display:presets-alternates`: 37,241 cycles/call over 1055 calls
  - `lab808::display` 36,829 (98.9%), frame 148 B, 3508 B code, 8 divide call sites; call 54, branch 4,893, stack 2,192, mul32 338, divide 20; loop +0x8e6..+0x914 (24 insns): 115/call, 1 stack ops; loop +0x85c..+0x878 (14 insns): 95/call; loop +0x86a..+0x874 (6 insns): 91/call
  - `___udivsi3` 217 (0.6%), 212 B code; branch 32, call 28, stack 4; loop +0x36..+0x40 (5 insns): 25/call
  - `lab808::{anonymous}::percent` 134 (0.4%), frame 0 B, 120 B code; call 14, mul32 6, branch 26, stack 2
  - `___divsi3` 32 (0.1%), 34 B code, 1 divide call sites; call 18, divide 7, stack 3
  - `___modsi3` 25 (0.1%), 36 B code, 1 divide call sites; call 14, divide 5, stack 2

#### patchboy — lane #2693

- **render** — worst case `corner-1`: 5,633 cycles/call over 320 calls
  - `patchboy::add_note` 5,248 (93.2%), frame 0 B, 246 B code; call 168, branch 57, mul32 27, stack 64; loop +0xb8..+0xcc (9 insns): 4,198/call; loop +0x6a..+0x82 (9 insns): 410/call
  - `patchboy::render` 262 (4.6%), frame 128 B, 772 B code; call 64, stack 11, branch 50, mul32 1; loop +0x30..+0x30 (1 insns): 64/call; loop +0x1fc..+0x256 (40 insns): 10/call, 2 mul32
  - `patchboy::{anonymous}::voiced_chord` 107 (1.9%), frame 204 B, 1562 B code, 4 divide call sites; call 1, stack 4, branch 40, mul32 3; loop +0x340..+0x3a6 (49 insns): 24/call, 1 stack ops, 3 mul32; loop +0x1d4..+0x1ea (10 insns): 4/call; loop +0x15e..+0x17a (15 insns): 2/call, 1 stack ops
  - `patchboy::chord_notes` 11 (0.2%), frame 28 B, 534 B code, 2 divide call sites; call 1, branch 3; loop +0x112..+0x13c (22 insns): 3/call
- **press** — worst case `router:capture-then-play`: 3,210 cycles/call over 138 calls
  - `patchboy::{anonymous}::voiced_chord` 2,353 (73.3%), frame 204 B, 1562 B code, 4 divide call sites; call 23, stack 92, branch 892, mul32 54; loop +0x340..+0x3a6 (49 insns): 550/call, 1 stack ops, 3 mul32; loop +0x1d4..+0x1ea (10 insns): 128/call; loop +0x1b4..+0x1c8 (11 insns): 53/call
  - `patchboy::route_press` 496 (15.5%), frame 128 B, 806 B code, 2 divide call sites; call 29, stack 35, branch 93, mul32 17
  - `patchboy::chord_notes` 356 (11.1%), frame 28 B, 534 B code, 2 divide call sites; call 28, branch 96, stack 18; loop +0x112..+0x13c (22 insns): 100/call; loop +0x7a..+0x7c (2 insns): 8/call; loop +0x98..+0x9a (2 insns): 8/call
- **display** — worst case `display:extremes`: 7,413 cycles/call over 73 calls
  - `patchboy::display` 6,353 (85.7%), frame 340 B, 10164 B code, 17 divide call sites; call 67, stack 232, branch 1,469, mul32 6, divide 37; loop +0x39a..+0x4d6 (132 insns): 3,467/call, 6 stack ops; loop +0x470..+0x476 (4 insns): 331/call; loop +0x446..+0x456 (9 insns): 207/call
  - `___udivsi3` 307 (4.1%), 212 B code; branch 72, call 52; loop +0x36..+0x40 (5 insns): 65/call
  - `patchboy::{anonymous}::voiced_chord` 269 (3.6%), frame 204 B, 1562 B code, 4 divide call sites; call 8, stack 8, branch 118; loop +0x1d4..+0x1ea (10 insns): 47/call; loop +0x1b4..+0x1c8 (11 insns): 21/call; loop +0x15e..+0x17a (15 insns): 17/call, 1 stack ops
  - `___divsi3` 130 (1.8%), 34 B code, 1 divide call sites; call 76, divide 27, stack 11
  - `___modsi3` 125 (1.7%), 36 B code, 1 divide call sites; call 70, divide 25, stack 10

#### wavestack — lane #2689

- **render** — worst case `sweep-06`: 13,989 cycles/call over 320 calls
  - `wavestack::{anonymous}::dispatch` 7,740 (55.3%), frame 4 B, 1220 B code; call 84, stack 52, branch 1,922; loop +0x1a4..+0x1e8 (27 insns): 6,932/call
  - `wavestack::{anonymous}::render_voice` 2,795 (20%), frame 676 B, 3348 B code, 8 divide call sites; call 91, stack 211, branch 748, mul32 144, divide 26; loop +0xa00..+0xa4e (37 insns): 1,236/call, 3 stack ops, 2 mul32; loop +0x2ca..+0x2ca (1 insns): 64/call
  - `wavestack::{anonymous}::filter_block<false, ` 1,421 (10.2%), 130 B code; call 21, stack 12; loop +0x24..+0x74 (32 insns): 1,362/call; loop +0x36..+0x6e (21 insns): 1,319/call
  - `wavestack::{anonymous}::remove_dc` 652 (4.7%), frame 0 B, 44 B code; call 5; loop +0x10..+0x24 (10 insns): 640/call
  - `wavestack::{anonymous}::add_table<true>` 463 (3.3%), 44 B code; call 5; loop +0xe..+0x1c (7 insns): 448/call
- **display** — worst case `display:dropped-frames`: 46,787 cycles/call over 241 calls
  - `wavestack::{anonymous}::draw` 33,782 (72.2%), frame 440 B, 14640 B code, 27 divide call sites; call 159, stack 1,352, branch 6,293, mul32 3,627, divide 48; loop +0x100a..+0x108a (60 insns): 4,031/call, 2 stack ops, 1 mul32; loop +0xdce..+0xdee (13 insns): 1,514/call, 4 mul32; loop +0x2310..+0x231a (6 insns): 677/call
  - `wavestack::{anonymous}::slice_points` 10,580 (22.6%), frame 0 B, 2440 B code; call 192, stack 272, branch 484, mul32 888; loop +0x144..+0x1d6 (65 insns): 1,319/call, 2 stack ops, 2 mul32; loop +0x218..+0x2b4 (66 insns): 1,283/call, 2 stack ops, 2 mul32; loop +0x548..+0x5d2 (56 insns): 1,257/call, 2 mul32
  - `wavestack::{anonymous}::append` 1,081 (2.3%), frame 0 B, 108 B code; call 87, branch 461, stack 24
  - `___udivsi3` 660 (1.4%), 212 B code; branch 99, call 83, stack 13; loop +0x36..+0x40 (5 insns): 100/call
  - `wavestack::{anonymous}::number` 276 (0.6%), frame 12 B, 126 B code; call 47, branch 48, stack 15; loop +0x16..+0x4e (22 insns): 127/call

#### wavefile — lane #2689

- **prepare** — worst case `prepare:serum-256`: 22,373,709 cycles/sample over 1 calls
  - `wavefile::prepare_step` 22,359,239 (99.9%), frame 76 B, 5864 B code, 1 divide call sites; call 2,624, stack 317,411, branch 1,163,846, mul32 8,544, divide 320; loop +0x62a..+0x6ac (54 insns): 6,621,504/call, 2 stack ops; loop +0x664..+0x6a2 (24 insns): 6,340,608/call; loop +0x6fc..+0x75c (41 insns): 2,169,408/call
  - `_memset` 8,798 (0%), 108 B code; call 11, branch 28, mul32 3, stack 3; loop +0x46..+0x46 (1 insns): 8,720/call
  - `___udivsi3` 4,216 (0%), 212 B code; branch 681, call 539, stack 102; loop +0x36..+0x40 (5 insns): 470/call
  - `wavefile::prepare_begin` 320 (0%), frame 40 B, 764 B code, 3 divide call sites; call 39, stack 12, branch 119, divide 15, mul32 3
  - `wavefile::prepared` 175 (0%), frame 8 B, 186 B code; call 11, stack 5, branch 37; loop +0x28..+0x28 (1 insns): 16/call
- **render** — worst case `sweep-02`: 15,127 cycles/call over 320 calls
  - `wavestack::{anonymous}::dispatch` 8,168 (54%), frame 4 B, 1220 B code; call 84, stack 824, branch 4; loop +0x50..+0x9a (31 insns): 7,936/call, 3 stack ops
  - `wavefile::render_sample` 2,986 (19.7%), frame 716 B, 3490 B code, 8 divide call sites; call 88, branch 857, stack 283, mul32 144, divide 23; loop +0xbf0..+0xc40 (38 insns): 1,240/call, 3 stack ops, 2 mul32; loop +0x394..+0x394 (1 insns): 64/call, 1 stack ops; loop +0xcc..+0xcc (1 insns): 7/call
  - `wavestack::{anonymous}::filter_block<false, ` 1,387 (9.2%), 130 B code; call 21, stack 12; loop +0x24..+0x74 (32 insns): 1,180/call; loop +0x36..+0x6e (21 insns): 1,142/call
  - `wavestack::{anonymous}::finish_block` 865 (5.7%), frame 0 B, 112 B code; call 13, branch 7, stack 4; loop +0x22..+0x58 (23 insns): 741/call; loop +0x66..+0x6a (3 insns): 95/call
  - `wavestack::{anonymous}::remove_dc` 652 (4.3%), frame 0 B, 44 B code; call 5; loop +0x10..+0x24 (10 insns): 640/call
- **display** — worst case `display:default-cycle-4096x16`: 46,268 cycles/call over 241 calls
  - `wavestack::{anonymous}::draw` 33,492 (72.4%), frame 440 B, 14610 B code, 27 divide call sites; call 157, stack 1,548, branch 6,258, mul32 3,605, divide 49; loop +0x1040..+0x10c0 (60 insns): 4,539/call, 2 stack ops, 1 mul32; loop +0xe04..+0xe24 (13 insns): 1,514/call, 4 mul32; loop +0xda2..+0xdc2 (13 insns): 669/call, 4 mul32
  - `wavestack::{anonymous}::slice_points` 10,429 (22.5%), frame 0 B, 2440 B code; call 191, stack 242, branch 495, mul32 879; loop +0x218..+0x2b4 (66 insns): 1,004/call, 2 stack ops, 2 mul32; loop +0x144..+0x1d6 (65 insns): 989/call, 2 stack ops, 2 mul32; loop +0x6d2..+0x758 (61 insns): 980/call, 2 mul32
  - `wavestack::{anonymous}::append` 942 (2%), frame 0 B, 108 B code; call 74, branch 401, stack 20
  - `___udivsi3` 620 (1.3%), 212 B code; branch 94, call 77, stack 13; loop +0x36..+0x40 (5 insns): 98/call
  - `wavefile::display` 403 (0.9%), frame 148 B, 832 B code; call 27, branch 138, mul32 3, stack 22; loop +0x28c..+0x298 (7 insns): 102/call; loop +0x256..+0x260 (6 insns): 35/call, 1 stack ops; loop +0x232..+0x232 (1 insns): 7/call

#### spectral — lane #2690

- **prepare** — worst case `prepare:stereo`: 47,053,837 cycles/sample over 1 calls
  - `spectral::fft` 26,950,556 (57.3%), frame 40 B, 1282 B code; call 4,032, stack 118,752, branch 1,319,728; loop +0x306..+0x3ea (65 insns): 7,794,048/call, 2 stack ops; loop +0x360..+0x3a4 (12 insns): 6,186,240/call; loop +0x234..+0x29c (41 insns): 4,765,284/call
  - `spectral::prepare_step` 19,923,706 (42.3%), frame 156 B, 1500 B code, 6 divide call sites; call 17,403, stack 12,540, divide 11,790, mul32 12,090, branch 5,511,823; loop +0x402..+0x420 (14 insns): 5,421,556/call; loop +0x3ae..+0x3cc (16 insns): 466,998/call, 1 mul32; loop +0x462..+0x4ae (38 insns): 282,462/call
  - `___udivsi3` 125,597 (0.3%), 212 B code; branch 19,612, call 15,970, stack 2,090; loop +0x36..+0x40 (5 insns): 23,110/call
  - `___divsi3` 38,160 (0.1%), 34 B code, 1 divide call sites; call 22,260, divide 7,950, stack 3,180
  - `_memset` 7,970 (0%), 108 B code; call 110, branch 280, mul32 30, stack 30; loop +0x46..+0x46 (1 insns): 7,190/call
- **render** — worst case `lfo-all`: 17,853 cycles/call over 512 calls
  - `spectral::render_sample` 12,546 (70.3%), frame 48 B, 4014 B code, 3 divide call sites; call 93, stack 652, branch 1,361, divide 15, mul32 553; loop +0xc00..+0xcb2 (69 insns): 4,413/call, 1 stack ops; loop +0x106..+0x10c (4 insns): 256/call; loop +0xbe..+0xc4 (4 insns): 16/call
  - `spectral::partial` 5,026 (28.1%), frame 0 B, 100 B code; call 140, stack 75; loop +0x18..+0x5c (14 insns): 4,811/call
  - `___udivsi3` 192 (1.1%), 212 B code; branch 36, call 27, stack 6
  - `___divsi3` 48 (0.3%), 34 B code, 1 divide call sites; call 28, divide 10, stack 4
  - `_memset` 1 (0%), 108 B code; no flagged classes
- **display** — worst case `display:default-full-scale-noise`: 14,097 cycles/call over 241 calls
  - `spectral::display` 13,580 (96.3%), frame 84 B, 3972 B code, 1 divide call sites; call 57, stack 274, branch 4,297, mul32 371, divide 4; loop +0x5e0..+0x664 (56 insns): 6,561/call; loop +0x346..+0x510 (186 insns): 3,944/call, 13 stack ops, 7 mul32; loop +0x8b6..+0x8e8 (24 insns): 820/call
  - `spectral::{anonymous}::lane_at` 170 (1.2%), frame 0 B, 106 B code; call 21, branch 56, mul32 8, stack 3
  - `_memset` 167 (1.2%), 108 B code; call 22, branch 56, mul32 6, stack 6; loop +0x46..+0x46 (1 insns): 12/call
  - `spectral::{anonymous}::number` 110 (0.8%), frame 4 B, 130 B code; call 12, mul32 5, branch 26, stack 4; loop +0x20..+0x3a (14 insns): 34/call, 1 mul32; loop +0x10..+0x10 (1 insns): 7/call
  - `___udivsi3` 48 (0.3%), 212 B code; branch 9, call 7, stack 1

#### ott — lane #2694

- **process** — worst case `sweep-07`: 18,115 cycles/call over 32 calls
  - `ott::{anonymous}::block<false>` 10,399 (57.4%), 862 B code; call 39, stack 205, branch 125; loop +0x54..+0xd8 (55 insns): 3,520/call; loop +0x10c..+0x18e (54 insns): 3,456/call; loop +0x2b8..+0x33a (46 insns): 2,944/call, 2 stack ops
  - `ott::{anonymous}::band` 7,438 (41.1%), frame 256 B, 498 B code; call 63, stack 42, branch 902, mul32 360; loop +0x3c..+0x6a (20 insns): 3,840/call; loop +0xe6..+0x1c0 (91 insns): 3,071/call, 5 mul32
  - `ott::process` 269 (1.5%), frame 20 B, 722 B code, 4 divide call sites; call 29, stack 19, branch 76, mul32 6
  - `___udivsi3` 4 (0%), 212 B code; branch 1, call 1

#### compactor — lane #2694

- **process** — worst case `sweep-14`: 23,177 cycles/call over 32 calls
  - `compactor::{anonymous}::run<false>` 16,449 (71%), 1152 B code; call 34, stack 493, mul32 1,931, branch 2,406; loop +0x80..+0x190 (128 insns): 2,752/call, 3 stack ops, 8 mul32
  - `compactor::{anonymous}::channel<false>` 6,356 (27.4%), 160 B code; call 42, stack 30, mul32 768; loop +0x30..+0x92 (45 insns): 6,272/call, 2 mul32
  - `compactor::process` 267 (1.2%), frame 40 B, 856 B code, 6 divide call sites; call 34, stack 27, branch 59, divide 5, mul32 9; loop +0x10c..+0x10c (1 insns): 8/call
  - `___udivsi3` 68 (0.3%), 212 B code; branch 13, call 10, stack 2
  - `___divsi3` 1 (0%), 34 B code, 1 divide call sites; no flagged classes

#### fm2op (core, reference)

- **render** — worst case `legacy-default`: 6,446 cycles/call over 800 calls
- **display** — worst case `display:retrigger`: 8,240 cycles/call over 91 calls
  - `___udivsi3` 253 (3.1%), 212 B code; branch 24, call 30; loop +0x36..+0x40 (5 insns): 69/call
  - `___modsi3` 74 (0.9%), 36 B code, 1 divide call sites; call 42, divide 15, stack 6
  - `___divsi3` 71 (0.9%), 34 B code, 1 divide call sites; call 42, divide 15, stack 6

#### karplus (core, reference)

- **render** — worst case `sweep-03`: 18,237 cycles/call over 320 calls
  - `___udivsi3` 1,270 (7%), 212 B code; branch 237, call 178, stack 39; loop +0x36..+0x40 (5 insns): 9/call
  - `___divsi3` 97 (0.5%), 34 B code, 1 divide call sites; call 57, divide 20, stack 8
- **display** — worst case `display:retrigger`: 518,040 cycles/call over 91 calls
  - `karplus::{anonymous}::displacement` 294,891 (56.9%), frame 0 B, 134 B code, 1 divide call sites; call 47,179, divide 8,946, branch 100,430, stack 14,313
  - `___udivsi3` 74,375 (14.4%), 212 B code; branch 23,573, call 14,885, stack 649; loop +0x36..+0x40 (5 insns): 7,728/call
  - `___modsi3` 54,724 (10.6%), 36 B code, 1 divide call sites; call 30,646, divide 10,945, stack 4,378
  - `karplus::{anonymous}::wave` 14,900 (2.9%), frame 0 B, 158 B code, 6 divide call sites; call 5,938, divide 3,958, branch 2,764, mul32 792, stack 660
  - `___divsi3` 12,681 (2.4%), 34 B code, 1 divide call sites; call 7,397, divide 2,642, stack 1,057

#### macroosc (core, reference)

- **render** — worst case `sweep-20`: 39,558 cycles/call over 320 calls
  - `braids::AnalogOscillator::RenderSquare` 26,997 (68.2%), frame 44 B, 584 B code, 5 divide call sites; call 713, stack 4,025, branch 10,362, divide 137, mul32 93
  - `braids::MacroOscillator::RenderTriple` 4,056 (10.3%), frame 4 B, 306 B code; call 312, stack 192, branch 1,312, mul32 48; loop +0xca..+0xca (1 insns): 64/call
  - `braids::AnalogOscillator::Render` 3,870 (9.8%), frame 0 B, 212 B code; call 336, stack 264, branch 1,529, mul32 72
  - `macroosc::render` 1,852 (4.7%), frame 64 B, 1160 B code, 1 divide call sites; call 104, stack 81, branch 534, mul32 171
  - `___udivsi3` 1,756 (4.4%), 212 B code; branch 329, call 247, stack 55
- **display** — worst case `display:chord8-ramps`: 5,562 cycles/call over 181 calls
  - `___udivsi3` 1,937 (34.8%), 212 B code; branch 225, call 217, stack 9; loop +0x36..+0x40 (5 insns): 637/call
  - `___divsi3` 519 (9.3%), 34 B code, 1 divide call sites; call 303, divide 108, stack 43
  - `___modsi3` 457 (8.2%), 36 B code, 1 divide call sites; call 256, divide 91, stack 37

#### timestretch (core, reference)

- **prepare** — worst case `prepare:max20s`: 64,040,610 cycles/sample over 1 calls
  - `___udivsi3` 13,824 (0%), 212 B code; branch 2,592, call 1,944, stack 432
  - `_memset` 197 (0%), 108 B code; call 22, branch 56, mul32 6, stack 6; loop +0x46..+0x46 (1 insns): 41/call
- **render** — worst case `sweep-18`: 55,792 cycles/call over 320 calls
  - `timestretch::render` 36,590 (65.6%), frame 492 B, 8356 B code, 26 divide call sites; call 117, stack 4,603, branch 13,534, mul32 1,884, divide 2; loop +0x165c..+0x167e (16 insns): 444/call; loop +0x69a..+0x69a (1 insns): 24/call; loop +0xb3a..+0xb3a (1 insns): 24/call
  - `timestretch::stretch::cursor` 10,299 (18.5%), frame 8 B, 2652 B code; call 381, branch 2,874, stack 354, mul32 300; loop +0x63e..+0x674 (27 insns): 3,001/call, 1 stack ops, 1 mul32; loop +0x49e..+0x4c4 (19 insns): 109/call; loop +0x3fc..+0x41e (17 insns): 41/call
  - `timestretch::gain` 8,310 (14.9%), frame 0 B, 136 B code; call 15, branch 2,410, mul32 1,536, stack 5
  - `timestretch::render_sample` 490 (0.9%), frame 8 B, 1204 B code; call 36, branch 142, mul32 39, stack 14
  - `timestretch::region` 40 (0.1%), frame 0 B, 134 B code; branch 27, stack 1, call 5

#### pingpong (core, reference)

- **process** — worst case `zeros`: 29,662 cycles/call over 64 calls
  - `pingpong::process` 18,135 (61.1%), frame 32 B, 856 B code, 3 divide call sites; call 679, stack 918, branch 8,205, mul32 3, divide 15
  - `pingpong::{anonymous}::tap` 11,294 (38.1%), frame 0 B, 138 B code; call 1,152, branch 4,717, stack 256, mul32 665
  - `___udivsi3` 192 (0.6%), 212 B code; branch 36, call 27, stack 6
  - `___umodsi3` 13 (0%), 12 B code, 1 divide call sites; call 12, divide 5, stack 1

#### ringmod (core, reference)

- **process** — worst case `sweep-07`: 42,121 cycles/call over 32 calls
  - `ringmod::process` 17,825 (42.3%), frame 36 B, 680 B code; call 2,274, stack 1,294, branch 5,071, mul32 192
  - `ringmod::{anonymous}::blend` 9,655 (22.9%), frame 0 B, 68 B code; call 2,254, branch 2,249, mul32 1,932, stack 322
  - `ringmod::{anonymous}::lowpass` 7,424 (17.6%), frame 0 B, 122 B code; call 3,456, branch 1,408, stack 768
  - `ringmod::{anonymous}::modulate` 4,611 (10.9%), frame 0 B, 60 B code; call 896, branch 1,349, mul32 766, stack 128
  - `ringmod::{anonymous}::blep` 2,473 (5.9%), frame 0 B, 90 B code, 2 divide call sites; call 906, branch 399, divide 10, mul32 6, stack 128

<!-- END GENERATED -->

## Lane #2689: Wavestack + Wavefile

Branch `task/2689` (from `task/2688`). Every step was kept only if `bin/perf-deep --check wavestack
wavefile` stayed bit-exact (audio, analysis words) and pixel-exact (frames). The final check passes
120/120 and 151/151. `bin/sdk test` passes for both machines, `bin/sdk kit --personal` builds with
both, and `bin/cycles` / `bin/cycles-sample` show native and host output bit-identical. The nine
twin headers (`bank.h core.h frame.h voice.h screen.h warp.h unison.h lfo.h sub.h`) are still
identical. No corpus case was added and no baseline was rewritten.

| Path | Wavestack before → after | Wavefile before → after |
| --- | ---: | ---: |
| voice render, peak | 25,445 → **20,664** (−18.8%) | 25,037 → **19,810** (−20.9%) |
| voice render, mean | 8,730 → 7,455 | 7,335 → 6,228 |
| all voices, one block (peak) | 196,813 → 151,704 (−22.9%) | 191,869 → 150,776 (−21.4%) |
| first block after a start | 24,130 → 19,821 | 21,680 → 19,810 |
| block with a parameter step | 25,445 → 20,664 | 25,037 → 18,996 |
| #2682 `heavy-lfo` | 24,080 → 16,787 | — |
| display frame, peak | 141,909 → 135,161 (−4.8%) | 120,616 → 115,481 (−4.3%) |
| preparation, serum-256 total | — | 58,855,855 → 42,250,602 (−28.2%) |
| preparation, worst 4096-frame step | — | 779,815 → 555,148 |

Start, retrigger and steal did not change (128/101/133 and 135/101/135).

**What worked.** All of these are exact rewrites:
- **Branches.** The ISS charges 9 cycles for a mispredicted branch, and GCC marks the common
  case of `limit()`, the fold warp, the bend warp and the filter clamp as predicted-taken. Fixes:
  bend now uses `p − 2·h·d` with no branch; fold uses `min(t, 131071 − t)`; the limiter uses masks.
- **The knee test is per block.** The voice scales the block once and keeps its peak, and only
  a block that reaches the knee goes through `limit()`. Below the knee `limit()` is the identity.
  The unison gain table proves that a single copy can never reach the knee, so a single copy skips
  even the scaling pass.
- **Fused filter.** limit, the SVF tick and the clamp run in one hardware loop per 16-sample step.
  `lfo::plan` replaces `lfo::process`, which only the voice used; it computes the coefficients
  for every step first. The limiter gets its own pass, because fused into the filter loop GCC
  spills to B/I/M registers (53 cycles a sample instead of 46).
- **The sub's sum and its peak get their own small loop** (`add_table`). Inside render_table it
  was not a hardware loop.
- **Crossfade as `(a·(32768−m) + b·m) >> 15`.** With i16 operands at least one of the products
  is a 1-cycle 16×16 multiply. It is a separate noinline function, because inlined it ran out of
  registers. This loop is 9 cycles a sample, down from 11.
- **Formant uses 16×16 products** (every factor fits 16 bits), and the WarpSetup is copied
  locally so that the stores to `acc` cannot alias it.
- **FFT (Wavefile preparation).** Butterflies now run twiddle by twiddle: a stage's butterflies are
  independent, so the arithmetic is the same in any order. The inner loop is a clean
  hardware loop, each twiddle is read once, and the direction is a template parameter.
  Bit reversal comes from a 256-byte table and replaces a branchy loop.
- **Display.** Each slice gets one warp dispatch (`slice_points<Mode>`), where before every point
  made two switch jumps.

**What didn't work, and why.**
- **Portable 16×16 multiplies.** If GCC can prove that both operands fit 16 bits, it drops the
  sign-extension and emits the 3-cycle `R *= R`. It also re-factors `x1·p − x0·p` into `(x1−x0)·p`.
  Routing a value through `u16` only helps when the value's range is really unknown, which is
  true of bend's `h` and not of most other values.
- **Plain ternary min/max.** In register-starved loops GCC turns these back into branches (jump
  threading), so neither `max32` nor `draw::clamp` in `put()` helps there. `put()` compiled to
  identical code.
- **Mask selects for pwm, mirror and asym** (`−(p < a)`): they came out longer than GCC's own
  branch. These modes keep their original form. A two-loop hybrid FFT order was 7% slower than
  twiddle-outer for every stage.
- **Two samples per 32-bit word for the crossfade, in portable C:** 11 cycles a sample against 9.

**For the integrator: an SDK proposal (not merged).** `tooling/contributors.py` forbids
`__bfin__`, asm and `#if` in machine code. The fastest version therefore needs three primitives in
an SDK header, each with a portable fallback:
1. `mul16(a, b)`, using `__builtin_bfin_mulhisill`
2. `min/max`, using `__builtin_bfin_min_fr1x32` / `max_fr1x32`
3. a two-sample crossfade in one dual fractional MAC: `A1 = a.H*n.H, A0 = a.L*n.L;
   r.H = (A1 += b.H*m.H), r.L = (A0 += b.L*m.L) (T)`. This is exact: the truncated top half
   is `floor((a·(32768−m) + b·m) / 2^15)`, which lies between a and b, so it never saturates.

The xyboy branch `task/2689-sdk-primitives` (49d988e) carries that version. It is bit-exact on the
corpus and measured Wavestack's voice peak at **18,408** (mean 7,326), before this lane's later
portable steps. The crossfade alone goes from 9 to 2.5 cycles a sample, so re-mixing a Wavefile
1024-sample frame drops from about 9.2k to about 2.6k.

**Remaining ideas.** Each is under 2–3% of the worst case, or needs more code size:
- a constant-pitch variant of every copy loop (about 3%, doubles `dispatch`)
- copy 0 writing `acc` instead of adding to it (about 1%)
- crossfading inline in the copy loop when a frame is longer than copies × 114 samples (Wavefile)
- the `sum / weight` division in the outline (about 1.5k per frame)

The voice worst case is a 4-copy fm or fold voice with a sub, the filter and a Position LFO on a
512-sample frame. It now spends about 8.4k in the copies, 4.6k on the crossfade, 1.8k on the
filter and 1.5k in the limiter. No sound-changing proposal was made.

## Lane results

### Spectral (#2690)

`bin/perf-deep --check spectral`: 121/121 bit-exact after every kept step. ISS cycles (ideal memory).
Branch `task/2690` holds only portable C++; the asm kernels are on `task/2690-asm` (see below).

| Path (worst case) | Baseline | `task/2690` | `task/2690-asm` |
| --- | ---: | ---: | ---: |
| voice render peak (lfo-sine-position) | 32,655 | 24,664 (−24.5%) | 22,120 (−32.3%) |
| voice render mean | 19,357 | 14,680 | 13,491 |
| first block after a start | 30,557 | 22,850 | 20,306 |
| all voices, one block | 129,215 | 96,016 | 85,840 |
| display peak (default-full-scale-noise) | 28,187 | 13,118 (−53.5%) | 13,118 |
| display mean | 20,287 | 10,453 | 10,453 |
| preparation, stereo (whole sample) | 65,371,636 | 65,303,845 | 49,845,391 (−23.8%) |
| preparation, worst 4096-frame step | 760,394 | ≈760k | 664,949 |
| note start / retrigger / steal | 838 / 172 / 838 | same | same |

**What worked (voice render).**
- Partial oscillator in difference form (`d -= 4ky; y += d`, the same modulo-2^32 sums as the
  three-term recurrence, one operation fewer), in its own `noinline` function: inside
  `render_sample` GCC gave the 32-sample loop no hardware loop. Lanes are summed at half scale and
  doubled once on OTT's input read (`process_block<1>`), which modulo 2^32 equals doubling each
  lane. 32,655 → 27,439.
- OTT: gains and steps kept ×256 (|gain| < 2^20, so >> 8 restores them exactly), all state in
  locals across the 8-sample runs, `__builtin_expect` on the rare silence snap. → 26,987.
- Control loop: retarget split into its own loop; branchless ratio smoothing (truncating /4 by
  `(c + ((u32)(c >> 31) >> 30)) >> 2`), branchless audibility, `exp2q16` shift as
  `(v << 14) >> (14 - e)` (v ≤ 2^17, −16 ≤ e ≤ 10). GCC's (BP) hints were wrong on most of these
  branches, costing ~9 cycles each per partial. Each lane is rendered straight from the partial loop
  (no `Lane` array). → 25,015.
- `log2q16` via SIGNBITS (`__builtin_clrsb`, branchless normalisation) and 16×16 products for the
  kLog/kExp interpolation (neighbour differences < 2^9). → (24,664 without asm).

**What worked (display, by a hill-climb subagent, committed per step).** Shared time interpolation
and divide-free `x_of`/height/glow in the partial loop (28,187 → 22,392); divide-free time rail,
position marks and OTT clamps (→ 14,694); headers written in place, divide-free percent/stretch,
only unused text slots blanked (→ 13,118). Divides were 43% of the frame.

**What did not work.** A two-pass OTT (bands to a scratch array, then mix) was slower (register
pressure moved, did not drop). Making the OTT saturation path branchless/16-bit in C, and 16-bit
products in `bank.h`/`focus_gain`, each made GCC's allocation of the OTT loop worse (+16 to +700
on the peak). Pairing two partials per oscillator pass: more register traffic than the shared
load/store saved.

**Not mergeable: asm kernels (`task/2690-asm`, proposal for the SDK).** The SDK's source-boundary
lint (`tooling/contributors.py`) rejects `asm`/`__bfin__`/`#if` in machine code, so both kernels
live on `task/2690-asm` (= `task/2690` before the two reverts): a hand-scheduled partial loop
(loads/stores issued beside the multiplies, 19 → 14 cycles per sample pair: render peak
24,664 → 22,120) and a software-pipelined FFT butterfly kernel (preparation −24%). Both are
bit-exact on the ISS and assembler-legal. The general lesson: GCC cannot bundle its own
inline-asm `q31::multiply`, so every Q31 inner loop pays for its loads separately. An SDK-side fix
(a builtin/intrinsic fractional multiply GCC can schedule, or SDK kernel headers such as a
"Q31 oscillator/butterfly line") would give these gains to every machine.

**Remaining ideas (each ≥ 2% on the voice peak, all need asm or the SDK fix above).** OTT wet loop
hand-scheduled: at the peak block 46 of 64 samples saturate and the C loop costs ~107 cycles/sample
(~82 unsaturated); a scheduled version is estimated at ~60, ≈ −2.5k on the peak. Lane setup
(~220 cycles per partial: `half_angle_sine`, three `sine()` reads, re-materialised constants) is
the next C target (~3%). Nothing sound-changing was needed or proposed.

**Checks.** `bin/sdk test --machine machines/spectral` PASS; `tests/native.py` 29 native cases
PASS (max callback 22,483 at poly 4); `bin/sdk kit --personal --machine machines/spectral` builds.
The full-collection kit/recovery verification is #2696's publish `--build-only` (needs the 23 GiB
reserve; the Mini had 21 GiB free).
## Lane #2691: Maul + Rupture

Branch xyboy `task/2691` (from `task/2688`), four Codex `gpt-6.1-sol` hill-climbers on separate
worktrees and work directories (Maul voice, Rupture voice, Maul display, Rupture display), two rounds
each, reviewed and merged here. Every kept step passed `bin/perf-deep --check`; the merged tip
passes `bin/perf-deep --check maul rupture` (206/206 bit-exact), both machine suites, `bin/cycles`
native-vs-host bit-identity, and a personal kit of both machines (5 selections recovered in both
profiling modes; the live release, Build 1/2 and earlier kits recognized). Cycles are ISS peak/mean
per call; display rows are per frame.

| Machine | Path | Peak before → after | Mean before → after | Peak change |
| --- | --- | ---: | ---: | ---: |
| maul | voice.render | 16,222 → 13,188 | 16,031 → 12,926 | -18.7% |
| maul | voice.block | 129,594 → 105,229 | 128,248 → 103,411 | -18.8% |
| maul | voice.first-block | 16,206 → 13,152 | 16,048 → 12,995 | -18.8% |
| maul | voice.param-step | 16,198 → 13,163 | 16,012 → 12,810 | -18.7% |
| maul | voice.start | 48 → 48 | 48 → 48 | +0.0% |
| maul | voice.retrigger | 14 → 14 | 14 → 14 | +0.0% |
| maul | voice.steal | 53 → 53 | 53 → 53 | +0.0% |
| maul | display | 38,489 → 11,383 | 22,513 → 6,521 | -70.4% |
| maul | display.chord8-ramps | 37,260 → 10,970 | 27,686 → 8,493 | -70.6% |
| maul | display.default | 34,525 → 10,688 | 22,151 → 6,192 | -69.0% |
| maul | display.dropped-frames | 34,617 → 10,770 | 22,027 → 7,536 | -68.9% |
| maul | display.extremes | 38,489 → 11,185 | 22,698 → 6,045 | -70.9% |
| maul | display.high-notes | 34,525 → 10,688 | 22,241 → 7,857 | -69.0% |
| maul | display.idle | 34,525 → 10,688 | 22,401 → 4,191 | -69.0% |
| maul | display.presets-alternates | 35,679 → 11,023 | 22,006 → 6,244 | -69.1% |
| maul | display.reduced | 34,034 → 10,488 | 21,571 → 7,323 | -69.2% |
| maul | display.retrigger | 34,525 → 10,688 | 22,621 → 7,345 | -69.0% |
| maul | display.stress | 34,525 → 10,688 | 21,954 → 7,467 | -69.0% |
| maul | display.sweep | 38,155 → 11,383 | 22,482 → 6,085 | -70.2% |
| maul | display.track-change | 34,525 → 10,688 | 22,665 → 7,046 | -69.0% |
| rupture | voice.render | 20,568 → 14,866 | 19,271 → 13,954 | -27.7% |
| rupture | voice.block | 163,246 → 117,724 | 154,168 → 111,636 | -27.9% |
| rupture | voice.first-block | 20,501 → 14,808 | 19,606 → 14,248 | -27.8% |
| rupture | voice.param-step | 20,458 → 14,762 | 19,148 → 13,890 | -27.8% |
| rupture | voice.start | 1,094 → 326 | 1,094 → 326 | -70.2% |
| rupture | voice.retrigger | 534 → 289 | 534 → 281 | -45.9% |
| rupture | voice.steal | 1,099 → 331 | 1,099 → 331 | -69.9% |
| rupture | display | 36,596 → 8,549 | 15,776 → 3,803 | -76.6% |
| rupture | display.chord8-ramps | 29,539 → 7,229 | 19,388 → 5,292 | -75.5% |
| rupture | display.default | 29,539 → 7,229 | 16,875 → 3,395 | -75.5% |
| rupture | display.dropped-frames | 29,564 → 7,229 | 14,173 → 4,758 | -75.5% |
| rupture | display.extremes | 28,595 → 8,499 | 14,741 → 3,931 | -70.3% |
| rupture | display.high-notes | 29,539 → 7,229 | 15,457 → 5,142 | -75.5% |
| rupture | display.idle | 29,539 → 7,229 | 17,374 → 3,023 | -75.5% |
| rupture | display.presets-alternates | 29,621 → 7,346 | 14,826 → 3,311 | -75.2% |
| rupture | display.reduced | 28,848 → 7,105 | 13,786 → 4,435 | -75.4% |
| rupture | display.retrigger | 29,539 → 7,229 | 14,201 → 4,193 | -75.5% |
| rupture | display.stress | 29,539 → 7,229 | 14,086 → 4,737 | -75.5% |
| rupture | display.sweep | 36,596 → 8,549 | 16,397 → 3,463 | -76.6% |
| rupture | display.track-change | 29,539 → 7,229 | 16,745 → 3,753 | -75.5% |

Neither voice is under half the 24k caution target (12k); both stopped on the < 2% rule: the
remaining measured candidates are 60–300 cycles each, or regress.

**What worked (voices).** The render loops were losing cycles to GCC 8's register allocation, not
to arithmetic: SP-relative array addresses recomputed every sample, spilled loop state, and one pass
compiled as a compare-and-branch loop instead of `LSETUP`. Running pointers, storing finished
state early (shorter lifetimes), and re-balancing work between passes fixed those. Then: tanh as
one packed word (value | slope) per segment; exact Q31-product forms of the `x * k >> n` gain,
drive and ramp scalings that fold away shifts and clamps (each proven equal over its bounded
input range, not just the corpus); `i16` storage for the Q15 sub; Maul's settled-snap (`snap == 0`)
pass-1 specialisation. Rupture additionally: settled integer comb delays specialised, comb writes
streamed with shared wrap taps, the sub moved into `finish`, the exciter bias folded into the
saturation bounds, fractional taps carried instead of recomputed, and the ring cleared as aligned
words (note start 1,094 → 326). Voice sizes are unchanged (84 / 1,112 bytes).

**What didn't (voices).** Fusing the formant passes (+2,756), extracting the operator loop into a
helper (+761), interleaved buffers (+382), a separate sub pass (+165), 16-bit tanh (+271), dense
or merged PolyBLEP windows (+308 … +1,764), tanh endpoint branches (+2,899), Rupture unity-lift
specialisation (+61): each added spills or lost the hardware loop. A wider sine table saved only
64 cycles for 4 KiB.

**What worked (displays).** Both screens were dominated by divide helpers and square roots
(`___udivsi3` 23–30%): exact reciprocal multiplies with a one-step correction, table-seeded integer
roots corrected by squaring (slab chords, truss/ellipse), sine tables for the truss vertices and
the family sine reused, bounded clamps removed, and correctly keyed retained geometry (strip,
ring, captions, comb tips, ghosts) so a frame whose inputs did not change does not recompute them.
Rupture keeps one pure-function cache in `.bss` (172 B, the comb geometry keyed by Metal,
stretch, Body and Hollow; valid across tracks and resets). Display state sizes are unchanged
(64 / 72 bytes). Code+rodata grew by 2.5 KiB (Maul) and 5.2 KiB (Rupture).

**Dropped on review.** A Maul display step that tabulated packed slab-root corrections added
15 KiB of rodata (to both family twins) for ~1.3k GUI cycles per frame; reverted with the
30-cycle step after it. Rupture now draws its own slab (seeded chords), so `family::root` is
marked unused for the host `-Werror` build; `family.h` twins remain identical.

**Sound proposal (not merged): Maul's high-register aliasing.** Branch `task/2691-maul-alias`
(cb0218a, on top of this lane): above a quarter-tone over C5, Crush's pre-drive boost falls as
1/f and the fold's extra turns as 1/f² (per-block cost only; every note up to C5 bit-identical).
Host alias scan (non-harmonic power below 15 kHz relative to harmonic power, 1 s into the note):

| Setting | C5 | C6 | C7 | G#7 |
| --- | ---: | ---: | ---: | ---: |
| Jawbreaker (default) | −39.7 | −21.0 → −57.8 | −17.9 → −48.9 | −2.3 → −55.9 |
| Acid Goblin | −25.2 | −18.5 → −34.5 | −12.8 → −42.3 | −4.4 → −42.8 |
| Double Bite | −12.2 | −10.2 → −34.9 | −13.0 → −36.2 | −8.2 → −43.0 |
| All max | −12.8 | −12.4 → −13.2 | −10.5 → −13.9 | −3.7 → −7.7 |

All-max settings stay bound by the ratio-8 PM sidebands. A/B WAVs (C5, C6, C7 for the three
presets and a Hold/max setting) are in task 2691's thread. Recommendation: take it if the high
notes sound less fizzy and not thinner on the device.

**For the integration task.** No shared files were touched beyond the family twins. Will should
check on the device: both screens animate exactly as before (any visual difference is a bug), and
the Projects CPU meter with eight Maul/Rupture voices held.
## Lane #2692: Hoover + Reese

Branch `task/2692` (from `task/2688`). Touches only `machines/hoover/` and `machines/reese/`;
`dirt.h` and `dirtview.h` are still byte-identical between them (`dirtview.h` is unchanged). Every
case of both machines passes `bin/perf-deep --check` bit-exact (audio) and pixel-exact
(frames). The baseline JSON was **not** updated: #2696 rewrites the cycle numbers with `--update`,
and the fingerprints must not change.

### Before → after (ISS cycles, peak per call)

| Machine | Path | Baseline | Now | Change |
| --- | --- | ---: | ---: | ---: |
| hoover | voice render (peak) | 31,334 | 25,635 | −18.2% |
| hoover | voice render (mean) | 20,068 | 16,433 | −18.1% |
| hoover | all voices, one block | 243,206 | 200,578 | −17.5% |
| hoover | first block after a start | 30,945 | 25,291 | −18.3% |
| hoover | block with a parameter step | 30,967 | 25,635 | −17.2% |
| hoover | note start / steal | 1,108 / 1,113 | 1,110 / 1,115 | +2 cycles |
| hoover | display (worst state) | 51,967 | 49,295 | −5.1% |
| reese | voice render (peak) | 30,284 | 23,827 | −21.3% |
| reese | voice render (mean) | 17,840 | 13,797 | −22.7% |
| reese | all voices, one block | 240,306 | 188,591 | −21.5% |
| reese | first block after a start | 30,043 | 23,666 | −21.2% |
| reese | block with a parameter step | 30,209 | 23,822 | −21.1% |
| reese | display (worst state) | 278,483 | 218,759 | −21.4% |
| reese | display (idle / default) | 185,811 | 142,161 | −23.5% |

Hotspots now (worst cases): Hoover render (`lfo-all-max-high`, 22,731 cycles/call in the profile run) =
`layer_block` 8,943, `dirt::process` 5,933 (was 9,165), `ensemble_block` 5,308 (was 7,627),
`render` 1,891, `__udivsi3` 630. Reese render (`sweep-22`, 22,831 cycles/call) = `dirt::process`
6,425 (was 9,179), `reese::render` 5,580 (was 8,032), six saw loops at about 1,800–2,000 each.
Reese display (`extremes`) = `reese::display` 116k (was 212k), the saw-column loops 46k,
`__udivsi3` 6.6k.

Hoover is still over the 24k caution target, and Reese is just under it. Neither is under half of it.

### What worked

The cost model drives everything: `tools/xyemu/cpu.mjs` charges 1 cycle per issue, **3 for a 32-bit
`R *= R`**, 1 for the `q31::multiply` `(T)` multiply and for 16×16 multiplies, and 5/9 cycles for a
predicted-taken/predicted-wrong conditional branch (1 for a not-taken unpredicted one).

- **Exact q31 forms for plain products.** `x * k >> s` equals
  `q31::multiply(x << p, k << q)` with `p + q = 31 − s`, whenever both pre-scaled operands fit in 32
  bits (`q31::multiply` is `floor(a·b / 2^31)` on both Blackfin and host). The source comments
  give each one's ranges. This applies to dirt's Squash gain, the Drive push, `soft()`'s square and
  cube, the level match and the wet mix, Reese's grit clipper, trim, sub mix and sine, and the
  display's clipper, rotor points and quarter-sine.
- **16-bit products where both factors are 16-bit**: the ensemble's dry mix, Reese's phasor sums,
  and the saw's PolyBLEP square, `(i16)y * (i16)y`. That last one is exact for 0 ≤ y ≤ 32768 because
  −32768² = 32768². The phase-warp hump `x(65536 − x)` becomes `2^30 − (x − 32768)²`. Caution: GCC
  drops an `(i16)`/`(u16)` cast that it can prove is a no-op, and then emits a 32-bit multiply
  anyway. The cast has to change the value's range for the 16-bit multiply to survive.
- **Branchless selects**: Squash's follower as the sum of its two one-sided parts
  (`max(rise,0) >> 3 − max(fall,0) >> 11`), clips written as two ternaries (GCC emits `min`/`max`),
  `soft()` applied to the input clipped at ±1 (it is flat beyond, so the result is identical), the
  final clip folded into the last stage's store, Drive's loop templated on a full wet share, Reese's
  `beat_ratio` long division with an arithmetic mask, and the display isqrt/root.
- **Hoover ensemble.**
  - Two passes: the block's stack goes into the line first. The taps reach 52–627 samples back, so
    no tap reads a sample written later in its own block, and none reads a slot this block
    overwrites.
  - A guard sample after the line, so a tap's two neighbours sit at one address. The voice keeps
    its declared 2,128 bytes; `fresh` became 16-bit to make room.
  - Tap offsets as induction variables: the 1.2 ms constant is folded in, and the fractional part
    comes from the same word.
  - A branchless triangle, and the sweep computed in its own pass.
  - Result: 109 → about 75 cycles a sample.
- **Reese display.**
  - The per-audio-block catch-up computes one ratio per frame when Drift is 0.
  - The eight smoothed saw samples share their integrals (9 squares instead of 16).
  - Bent and plain saws run as separate **noinline** loops. Inlined into the 63-column loop, GCC kept
    the `if (bend)` test inside it as a taken branch and spilled. Standalone, the loop is 11 cycles
    a sample.
  - The edge paths no longer branch inside their loop.
- **Hoover display**: running quotient/remainder for the blade profiles (two divisions per ramp
  instead of one per point), q31 rotor points.
- A Morph-0 instance of Hoover's `layer_block` skips the PWM saw (its share is exactly 0). This helps
  the mean, not the peak.

### What didn't (reverted, measured)

GCC 4.x for bfin at `-O2` has 8 data registers and gives up quickly. Most failures were register
pressure or block layout, not arithmetic:

- **Hoover `layer_block`, the largest remaining cost** (31 instructions per sample-layer). These were
  all bit-exact, and all slower at peak:
  - a single wrap test `|phase| <= increment`: common path 24 cycles, but the rare path grew to about
    36, and at high notes about 30% of samples are rare;
  - an exact one's-complement test `f = s ^ (s >> 31) < increment` with a branchless correction:
    GCC spilled the second saw into I/M registers;
  - splitting the two saws into two passes, inline or as noinline functions: about 30 cycles plus
    call overhead;
  - offsetting the phase by 2^31: GCC moved the rare path inline behind a predicted-taken branch.
- Splitting Drive's loop into clipper and filter passes: slower.
- The exact one-test wrap check in Reese's saws: GCC laid the rare path inline (common path behind a
  5-cycle branch); 24.1k → 25.6k.
- Changing `dirtview::sin14` to q31 helped Reese by 0.4% and cost Hoover's display 0.7%: reverted
  (it is a twin file).
- Masking the quadrant select in Hoover's `rotor_angle`: 49.3k → 52.2k.
- The per-layer reciprocal divisions (4 for Hoover, 6 for Reese) cost about 100 cycles each with the
  SDK's quotient-width `__udivsi3`. An exact faster form was not worth the risk at about 2–3%.

### Open ideas, none implemented

1. **Hand-scheduled Blackfin loops** (`#if __bfin__` asm, with the existing C as the portable
   twin): Hoover's `layer_block`, the ensemble taps and Drive's loop. These are bit-exact by
   construction and the C path stays the reference. By instruction count, Hoover's saw pair would
   go from about 31 to about 18 cycles a sample-layer, and the ensemble from about 75 to about 40,
   which would put Hoover's peak around 19–20k. This is a repository-policy question (machines
   currently contain no asm; `bin/cycles` already proves native = host), not a sound change. It
   needs Will's OK.
2. Sound-changing proposals (each would need A/B WAVs and Will's OK):
   - Hoover ensemble sweep at control rate (once every 8 samples, interpolated): saves about
     10 cycles a sample. The change is sub-sample tap-position steps, likely inaudible but not
     bit-exact.
   - Reese display with half as many columns (31): about −40% on the GUI chip. Visibly coarser.
3. Shared-file notes for #2696: none. No file outside `machines/hoover` and `machines/reese` was
   edited.

### Checks run

`bin/perf-deep --check hoover reese`: 95/95 and 99/99 bit-exact. `bin/sdk test --machine` passes for
both (preview ABI, declared sizes, host test). `bin/cycles` at defaults and all-max: native and host
bit-identical for both. `sdk.py kit --personal` with both machines and `--recover-kit` of the live
release (20261027-092034-14d6k8f4): Builds 1–2 and three xyboy releases recognized, browser and
GNU/Python verification pass for 5 selections. These are synth machines, so there are no
native sample cases.

**For Will (device):** in a project with Hoover and Reese at maximum settings, hold four-note chords
and compare the Projects CPU meter against Build 4. Expect roughly a fifth less per voice. Listen
for any difference: there should be none, since every output sample is bit-identical.
## Lane #2693: 808lab + Patchboy

Branch `task/2693` (from `task/2688`). Only `machines/lab808/` and `machines/patchboy/` changed.
Every step was kept only if `bin/perf-deep --check lab808 patchboy` stayed bit-exact (81/81 and
195/195 cases). Baseline cycle numbers are not updated here; #2696 runs `--update`.

| Machine | Path | Before | After | Change |
| --- | --- | ---: | ---: | ---: |
| lab808 | voice render, peak (first block) | 17,586 | 14,016 | −20.3% |
| lab808 | voice render, mean | 15,412 | 13,805 | −10.4% |
| lab808 | block with a parameter step, peak | 15,918 | 13,858 | −12.9% |
| lab808 | display frame, peak (stress) | 182,057 | 46,243 | −74.6% |
| lab808 | display frame, mean | 48,754 | 14,215 | −70.8% |
| patchboy | voice render, peak (first block) | 60,106 | 11,797 | −80.4% |
| patchboy | voice render, mean | 9,436 | 2,998 | −68.2% |
| patchboy | router key press, peak | 22,934 | 6,020 | −73.8% |
| patchboy | router key press, mean | 12,392 | 2,693 | −78.3% |
| patchboy | router key release, peak | 255 | 255 | same |
| patchboy | display frame, peak (extremes) | 263,536 | 40,049 | −84.8% |
| patchboy | display frame, mean | 162,315 | 31,012 | −80.9% |

Patchboy's voice is now under half the 24k caution target. lab808's is at 0.58× of it. On the
device, Patchboy's voice never starts: the router plays other tracks. What did not work, and the
ideas that are left, are listed below.

**What worked**

- 808lab voice: the 1 ms click is a 44-entry table (it was a sine, a multiply and a reciprocal
  divide per sample). The attack ramp is a table indexed by the click count: `start()` zeroes both,
  and they step together, so the ramp is always `min(1489 (n + 1), 32767)`. The onset frames are
  split from a branch-free steady loop. Signed divides by 8, 4, 2 and 1024 are branchless biased
  shifts (GCC emitted a mispredicting branch for each one). The interpolation steps are a 16-bit
  table (`kSteps`), so GCC emits `R.L * R.L (IS)`: one cycle instead of the 32-bit `Rx *= Ry`, which
  costs about 3 on the ISS.
- 808lab display: every divide-helper call is gone from the shot. `quotient()` is a reciprocal
  estimate plus one correction step. It is exact for 0 ≤ x < 2^30, and every dividend there is below
  2^29. Per-drawing divisors (window, τ·100, drop·100) are set up once. `sine()`'s two inner
  divides are fixed reciprocal multiplies, proven over their full range (16t/225 for t < 3600, and
  |step·r|/225 ≤ 180,096). The halves of the shot share their middle point (63 shots, not 64), and
  `sine`/`decay` are force-inlined. `tests/sound.cpp` checks `sine` and `quotient` against plain C++
  division (±200k exhaustively plus 2M random values).
- Patchboy harmony (`harmony.h`), which serves the router, the display and the audition. `voice()`
  is translation-equivariant, and an inversion of distinct ascending classes is a window `ext[k..k+n-1]`
  of a doubled class array that spans less than an octave. So every voicing is a fixed reordering
  (Drop 2's lowered note first, Open/Spread evens then raised odds) with no sort, and every
  candidate's sum is `sums[0] + 12k`. `lead()` keeps the best candidate by index and builds only the
  winner. Movement is computed only when Lead > 0. Pitch classes use `(n·43) >> 9` = n/12 for MIDI
  notes, a 12-bit mask and subtraction loops (no `%`). Strum `/65025` is `x >> 16` plus one
  correction. An exhaustive host comparison against the original header found no difference over
  400k random settings, keys, captured chords and commits: notes, tracks, strum order, leading
  state, names and numerals.
- Patchboy audition: `note_of` is a binary search, because note steps rise strictly. It was a
  128-iteration loop with a `%` and a `/` each. The strum wait is `44k + k/10`. Each note's block is
  wait, fade (`ceil((4096 − level)/18)` frames, computed exactly) and held, as two counted loops in a
  separate non-inlined function, so both become hardware loops. The triangle × level product is a
  16×16 multiply.
- Patchboy display: the key map calls `plain_chord_notes()` (lead 0, no previous chord) instead of
  copying a zeroed `TrackState` per column.

**What did not work** (reverted)

- Casting 808lab's multiplies to `i16` in place: GCC emitted sign extensions plus 32-bit multiplies
  (+6%). Only a 16-bit table load, or values GCC already holds as halves, produce `(IS)`.
- Keeping the 808lab state in locals with the attack ramp unchanged: register allocation got worse
  (+1.5%) until the onset/steady split. A branchless attack cost every frame.
- An exact 4-instruction `third()`: no change.
- `pitch_class()` in `route_release`: +7% there, so `key % 12` stays.

**For the integration task / SDK (#2695/#2696)**

- An SDK 16×16 multiply helper (`opxy::q31.hpp`-style inline asm, `%0 = %1.L * %2.L (IS)`) would
  cut 808lab's voice from 14,016 to about 12,600 (−10% more; measured with a local asm `mul16` over
  the shaper's provably 16-bit products: `/tmp` diff only, not committed, because machines must not
  carry asm). It applies to any machine whose Q15 products fit 16 bits.
- A Patchboy display cache (the map changes only with settings or captures) would drop the mean
  frame to about the cost of the node writes. It needs a `DisplayState` cache. It was not done: on
  the GUI chip, 40k cycles is 0.6% of a frame.

**Sound-changing proposals:** none. Both machines meet the targets bit-exact. The next 808lab lever
(control-rate body/sweep decay) would change sound for under 3% and is not worth an A/B.

**For Will (device):** load Patchboy and play chords with Lead and Strum up while watching the
Projects CPU meter (routing cost is on the GUI chip). Hold 808lab chords at full Harmonics/Drive/Ring
and check the CPU meter against the live release.
## Lane #2695: SDK runtime + screen mirror

Branches: open-xy `task/2695` (947311f, 2f711ce, bcbb974, from `task/2687`), xyboy `task/2695`
(6b3cffa, eb94f2e, this section). Will's complaint: our animated screens mirror "slow, chuggy,
choppy" while stock animations look great.

**Why.** On the baked animated streams our screens change 90–130 tiles a frame with ~23
antialiased colours per tile (a stock page changes a few flat tiles). Coded, Reese needs
~19.4 KB a frame and Maul 21–31 KB, against mirror 3's 16 KiB-per-frame budget (what one
present can put on the USB ring), and coding cost 6–9k cycles a tile against a 2 ms budget. So
mirror 3 never committed a COMPLETE Reese frame and only 11 Maul frames a second: the browser
showed tiles of different instants mixed (torn), which is the chop. The protocol's coding is
already near-optimal for this content (a left-copy op would save 5–12 %, a previous-frame op
8–26 %), so bytes weren't the lever; coherence and coder speed were.

**What changed** (all byte-exact coding; no protocol change):

1. *Tile coder, digest and packet conversion in scheduled Blackfin assembly*
   (`mirror_codec_bfin.hpp`). GCC branched per pixel (a taken branch is 5–9 cycles). The
   coder rotates `pixel == previous` into a mask (2 cycles a pixel), finds each literal with
   SIGNBITS and writes run/index/raw ops branch-free in a hardware loop (literal count from a
   popcount table); the digest issues loads beside 1-cycle `(IS,NS)` 32×32 multiplies; packets
   take 6 cycles instead of 14. Equal to the portable coder on all vector tiles, 3,000 random
   tiles at both strides, and every message the ISS decoder reads.
2. *Mirror 4: whole frames staged across presents.* Tiles are coded in place into a 32 KiB
   stage; its messages go on the ring over as many presents as stock's 2048-packet reserve
   allows, FRAME last, and nothing is rescanned until it is committed. A big screen arrives
   whole at the rate the link carries. BSS 8.6 → 41.7 KiB (only with the option on).
3. *Sample cache (2682's open finding):* the IPC priority marker now carries the machines
   whose tracks hold the sample, so the audio role, which has no track snapshot, prepares it
   only for them instead of for every registered analysis machine (file-worker time and the
   shared 2 MiB analysis heap). Host tests cover one/two machines and unlisted priorities.

| Mirror path (ISS, 60 fps requested) | Before (mirror 3) | After (mirror 4) | COMPLETE frames/s |
| --- | ---: | ---: | --- |
| Reese, mean per present | 973,247 | 576,487 (−41 %) | 0 → 55.3 |
| Maul | 808,357 | 429,046 (−47 %) | 11.1 → 31.1 |
| 808lab | 974,788 | 480,055 (−51 %) | 43.2 → 59.0 |
| Hoover | 941,738 | 449,170 (−52 %) | 60.1 → 60.1 |
| Rupture | 521,464 | 271,776 (−48 %) | 40.0 → 40.0 |
| Wavefile / Wavestack | 622,068 | 323,139 (−48 %) | 60.1 → 60.1 |
| Static screen (scan only) | 258,245 | 149,071 (−42 %) | |
| Knob turn, Maul | 448,029 | 233,623 (−48 %) | |
| Full redraw black→red | 954,383 | 679,991 (−29 %) | |
| Keyframe, Maul (first present) | 887,998 | 947,114 (+7 %) | 3 partial frames → 1 whole frame over 2 presents |
| Per tile: encode (Reese) / digest | 7,112 / 493 | 3,222 / 231 | |

Mirror fingerprints change (deliberately, own commit eb94f2e): they hash the screen at each
COMPLETE commit and there are now more of them; the ISS decoder checks every COMPLETE frame
against the frame scanned for it. `perf-deep --check all`: all 11 machines, 6 core references
and the 4 full-OS scenes bit-exact and unchanged (SDK runtime glue is not on their paths).
`sdk.py check` passes (229 Python + 104 browser tests, private TMPDIR); xyscreen vector test
passes; a 17-machine `sdk.py build --mirror on` links and verifies. Not run: `bin/publish-kit
--build-only` (needs 23 GiB free; the Mini had 20).

**Tried / not done, and why.**
- Remaining mirror ideas are each under ~5 % per present: per-tile `sdk_benchmark_cycles()`
  calls in the scan loop (~32k of 149k), the record move when a message closes. The scan's
  real cost on the device is DDR (215 KB read per scan), which the ISS doesn't model; staging
  helps it too, since a frame spread over several presents scans only once.
- Protocol v2 (left-copy / previous-frame ops, cross-tile palette): 5–26 % fewer bytes on these
  streams. Not worth a protocol revision now; revisit only if STATS shows the link is the limit.
- Display present path (`screen_drawing.hpp`) and per-voice adapter glue: neither is in the
  harness's worst cases (voice glue is a slot lookup plus a call; note-start zeroing is
  byte-wise but runs once per note). No measured lever above 2 %.
- The 2638 L2 relocation pack stays out: still unmeasurable on the ideal-memory ISS.

**For Will (device).** Flash a mirror-on build from this chain, open `/screen/` on Reese and
Maul with notes moving: frames should look whole (no strips of old frame), Reese near-smooth,
Maul about half rate but clean. `/screen/diag.html` → *copy report* gives STATS (presents/s =
the GUI's real frame rate; scan/work cycles; ring low-water mark); if presents drop below ~60
while mirroring or `ring_min` sits near 2048, the link or DDR is the limit and that report
says which. Spectral/Wavefile/Timestretch: load samples on several tracks and check nothing
reports "Sample failed" and voices sound as before.

## Lane #2694: OTT + Compactor

Branch `task/2694` (from `task/2688`), files `machines/ott/fx.cpp`, `machines/compactor/fx.cpp` and
the two machines' `tests/sound.cpp` only (`dynamics.h` and both `core.h` are unchanged, so the
`ott_dsp` per-sample API and both `State` layouts are as before). `bin/perf-deep --check ott compactor`
passes: 62/62 and 73/73 fingerprints bit-exact. ISS cycles per stereo effect block:

| Machine | Path | Before peak | After peak | Before mean | After mean | Peak change |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| ott | effect block (stereo) | 38,631 (silence-max) | 19,152 (sweep-13) | 30,861 | 18,680 | −50.4% |
| ott | block with a parameter step | 31,187 | 19,063 | 30,311 | 18,585 | −38.9% |
| compactor | effect block (stereo) | 60,381 (Kick Duck) | 16,232 (sweep-07) | 21,419 | 8,908 | −73.1% |
| compactor | block with a parameter step | 36,217 | 15,994 | 31,166 | 12,422 | −55.8% |
| compactor | sidechain on (all max, by mode) | 41,817 | 14,200 | 15,180 | 6,763 | −66.0% |
| compactor | sidechain off (all max, by mode) | 28,441 | 14,280 | 12,111 | 6,786 | −49.8% |

Both are now well under the effect aim (30k): OTT is 0.80× and Compactor 0.68× of the 24k voice caution figure.
Stack: OTT ≈1.0 KB (two 32-frame band scratch passes), Compactor ≈0.6 KB (a 2×64 target block);
code: OTT 2.9 KB text, Compactor 2.4 KB text + 0.8 KB rodata (a 129-word reciprocal table).

**Equivalence beyond the corpus.** Every step was also run through a native differential fuzzer
(old vs new `process`, random controls changing mid-stream, program/extreme/silent/anti-phase
inputs, dirty scratch, missing keys and buffers, random OTT sample phase): 4.1M Compactor and 3.0M
OTT blocks, outputs and whole `State` identical. The new arithmetic was proven exhaustively: both
Compactor divides over every reachable divisor and numerator, OTT's log2 over all 2^31 inputs,
its lift/cut over every level × control, exp2 over its whole input range. `tests/sound.cpp` of
each machine now keeps a sampled form of those proofs (each caught a planted off-by-one).

### Compactor steps (peak, worst case)

| Step | Peak | Change |
| --- | ---: | ---: |
| baseline | 60,381 | |
| duck mode's two per-sample `udivsi3` (by the block's threshold and range) → exact reciprocal multiply + one remainder test; mode, key-null and delay branches hoisted (template per mode) | 32,455 | −46.2% |
| compress mode's per-sample `threshold/peak` → 129-entry interpolated reciprocal of the SIGNBITS-normalized peak, one Q31 multiply, ±1 remainder fix (exhaustively within ±1 over top 32..32767 × peak top..32768); detect once when both channels' linked peaks match | 22,935 | −29.3% |
| detect both channels into a 2×64 target block, then one gain/delay loop per channel (GCC was spilling both channels' state) | 21,018 | −8.4% |
| branch-free gain computer and gain apply (gain is provably in 0..unity, where the split product equals the old ±x/0 branches, INT_MIN included) | 18,784 | −10.6% |
| explicit masks / MIN / MAX in the gain computer (GCC still branched on `?:`) | 17,592 | −6.3% |
| lookahead path only: delay-line write and delayed apply as two short loops after the gains | 16,232 | −7.7% |

Tried and dropped: the same three-loop split for `ahead == 0` too (−0.6% peak but +5.6% parameter
step, +2% mean); a branchy or select-based portable normalize instead of SIGNBITS (+21% / +17%).
Machine source may not use `#if` (`bin/sdk test`: "conditional compilation belongs in SDK support
code"), so both machines use `__builtin_clrsb`, which Blackfin GCC emits as one `SIGNBITS` and Clang
supports for the host and preview builds.

What is left (sweep-07, lookahead on): the detector pass (two linked peaks, two table divides,
≈100 cycles/frame) and the gain computer (≈23 instructions/sample/channel, a hardware loop). The
remaining ideas are each estimated under 2%: a fully-linked (`stereo = 0`, the default) template
with one detector, unswitching the hold counter, constant multiply forms.

### OTT steps (peak, worst case)

| Step | Peak | Change |
| --- | ---: | ---: |
| baseline (no hardware loop at all; silence-max worst: every snap branch taken) | 38,631 | |
| block loop with state in locals; each band's `gain/256 * colour/256` Q31 factor rebuilt only at the eighth-sample gain update instead of per sample; silence snaps as masks; route-through as a template | 28,444 | −26.4% |
| crossover pass, then one envelope/gain loop per band (a band's detector only sees its band; the output adds the same three products) in 32-frame passes | 27,224 | −4.3% |
| per-channel crossover loops; per-band envelope loop with the gain computer only at segment starts; one fused output loop per 8-sample segment with constant factors | 25,993 | −4.5% |
| each silence snap as one unsigned compare (`x == 0 && |low| < 256` ⇔ `(|x|<<8 | |low|) < 256`; `env < 4 && peak == 0` ⇔ `(env | 4·peak) < 4`), branch-free attack/release select, coefficients in registers | 23,059 | −11.3% |
| envelope as one flat hardware loop that keeps every sample's envelope; gain computer afterwards on the segment-start envelopes (the 7-sample inner loops were branch loops) | 21,367 | −7.3% |
| gain computer: SIGNBITS exponent for log2, `>>15`/`>>2`/`>>8` for its non-negative quotients, `>>8`/`&255` for exp2's floor division and remainder (each exhaustively equal) | 19,188 | −10.2% |
| band factor `gain>>8 * colour>>8` (both are exp2 results ≥ 256) | 19,152 | −0.2% |

Tried and dropped: zero tests as `(x != 0) << 8` ternaries (+1.8%: GCC branched); branching around
the snaps when the input is non-zero (saves ≈20 cycles/channel-sample on program material but costs
more on silence and decaying tails, which would become the worst case).

What is left (sweep-13): the crossover (two loops, ≈55 instructions per channel-sample: two Q31
multiplies and four silence snaps, near what the C expresses), the output loop (46/sample: six
band products, two clamps, the output gain), the envelope loop (20/sample per band) and the gain
computer (≈130 cycles × 24 updates). **Option for integration (bit-exact, a stack trade):** 64-frame
passes instead of 32 measure −3.8% (19,152 → 18,421) but the band scratch doubles OTT's stack to
≈1.9 KB; kept at 32 until the device's audio stack budget is known.

### For the Spectral lane / integration

- Spectral's `ott.h` (`spectral_ott`, a separate mono block implementation) has the same patterns:
  `spectral::log2q16`'s binary search (one `__builtin_clrsb` gives the exponent), `if (!x)` silence
  snaps per sample (one-compare masks), and per-sample `tick & 7` / `tick & 31` checks inside the
  loop (segment loops keep the inner loop a hardware loop). Not edited here.
- An SDK helper for leading zeros (`opxy::` wrapper over `__builtin_clrsb`/SIGNBITS) would let other
  machines use the normalized-reciprocal divide without repeating the builtin; not needed for this lane.
- `bin/sdk test`'s host-timed "CPU estimate" is not usable for these effects: it read 36,400 to
  53,300 on identical OTT code across runs. Use the ISS numbers.
- No sound-changing proposal from this lane: every win was exact. The one sound-changing idea worth
  measuring later is OTT's silence snaps (≈40% of the crossover): they only shape decays below
  about −90 dBFS (256 in Q23), so a cheaper settling rule would be inaudible but changes bits; not tried.

Device checks for Will: OTT and Compactor on both sends (Kick Duck preset with a sidechain key, and
a lookahead > 0 setting) should sound as before, and the Projects CPU meter should drop with them
on the sends.

### 808lab Transfer screen (#2717)

The selected XY tracer replaces the woofer illustration. Its callback costs
115,767 peak / 48,654 mean ISS cycles in the same deep corpus; a separate
four-preset native motion review peaks at 117,556. All 69 audio cases retain
their hashes and cycle counts. Only the 12 lab808 display cases and
`mirror:lab808` changed; every other mirror fingerprint is unchanged.
The simpler screen reduces lab808 mirror presentation to 204,496 peak /
186,744 mean cycles. [Geometry, behavior, evidence and limits](machines/lab808.md).

## SDK primitives + runtime (#2739)

Branches: open-xy `task/2739` (66d02b2 helpers, fe29d09 `__udivsi3`, 551d8c3 memset/memcpy +
voice clears, dc66e6f mirror counter; from `task/2733` 6ff4883), xyboy `task/2739` (harness, ISS,
this section, re-recorded baseline). Lanes: set `OPEN_XY_SDK` to an open-xy worktree at
`task/2739` or later; the baseline now carries that SDK's header hash, so `--check` needs no
`--allow-sdk-change`. No machine code changed.

**Helpers** (`#include <opxy/dsp.hpp>`, API, costs and examples in open-xy `docs/dsp.md`):
`mul16`, `mul32` (1 cycle vs `*=` 3), `mul_high` (1 vs ~29), `min`/`max`/`clamp`, `add_sat`/`sub_sat`,
`abs_sat`/`neg_sat`, `shift_sat`, `sign_bits`, `leading_zeros`, `Pair` + `pack`/`low`/`high`/
`add2_sat`/`sub2_sat`/`min2`/`max2`/`mul2_q15`/`dot2`, `mul_q15`, `reciprocal` + `divide` (exact,
6 cycles), `crossfade` (1.1 cycles/sample vs 10), `dot16` (0.6 vs 4). `bin/perf-deep dsp` runs each
on the ISS and the host over 6,729 edge/random inputs and requires equality (all equal).

**Runtime, all bit-exact** (`bin/perf-deep --check all --allow-sdk-change` on the old baseline: every
case of 12 ours + 6 core + xyscreen + the 4 scenes unchanged, scene hashes included):
- `__udivsi3` reciprocal path for quotients ≥ 64: ~78 cycles flat (was 80 + 5/bit, 154 at 21 bits).
  1.4M ISS divisions exact (unsigned/signed, quotient/remainder), callee-saved registers kept.
- `memset`/`memcpy` and the voice adapters' note-start clear: a word a store (13 KB clear
  13,015 → 3,333). Voice steal/start: Spectral 838 → 562, Macro Osc 1,040 → 555, Timestretch
  480 → 386.
- Mirror present loop reads CYCLES in place (−3.5% per present on the vector cases).
- Peaks: Karplus render −15.7%, Macro Osc −4.9%, Reese display −4.4%, Hoover/Reese/OTT/Compactor
  −1.0 to −1.4%, Lab808 +1 cycle (small-quotient path). Scenes: ours-max-8voice 108.5% → 107.1%,
  ours-dense 92.4% → 91.6%, mixed 89.3% → 88.6%, stock-busy unchanged.
- Reviewed, no change: voice adapter render/steal glue (~250–600 cycles/block per track), display
  adapter (already skips unchanged nodes, paint and text), Mother Ducker hook (~56 cycles/track/block
  idle; lane L6 owns it). `node tools/perfdeep/sdkprof.mjs <scene package>` gives the per-function
  module cost in the scenes.

**Trial for lane #2741**: `task/2739-wavestack-helpers-demo` (0315a1e) swaps Wavestack/Wavefile's
crossfade and `bank.h` mul16/min32/max32 for the helpers: 271/271 bit-exact, Wavestack voice peak
20,664 → 17,957, Wavefile 19,810 → 17,928. Not merged; the lane adopts it.

**Limits.** ISS cycles are ideal memory. The `(TFU)`/`(IS,NS)` Blackfin+ multiplies are modelled per
the BF707 manual and are what the stock firmware's own compiler emits (~160 / ~860 sites), but no
device run has checked them; Will's device test of the next build is the proof. The ISS gained two
instruction forms for the helpers (dual saturating halfword add/sub, `Dreg = (A0 += A1)`), with tests.

## Lane L6 (#2746): Patchboy, OTT, Compactor

| Path | Build 8.5 (b95f598) | #2746 | |
| --- | ---: | ---: | --- |
| patchboy display, mean | 31,000 | 7,430 | tier 1 (lead() fast path, key map kept between frames) |
| patchboy display, peak | 40,011 | 30,340 | the setting-change frame |
| patchboy voice / router press | 11,797 / 6,020 | 11,818 / 6,038 | held |
| ott fx.process, peak | 18,970 | 18,269 | Time coefficients cached; one 64-frame pass (stack bound 1,048 → 1,840 B) |
| compactor fx.process, peak | 16,005 | 15,860 | release coefficient cached |
| scene ours-dense / mixed / max-8voice / max-8voice-viper | 531,886 / 514,412 / 621,776 / 641,230 | 530,894 / 513,418 / 620,784 / 632,155 | ours-dense hash: the CYCLES timing artefact above |

Audio stack budget (for OTT's 64-frame passes): the live Build 8.5 compile report
(`kit/source/analysis/compile-report.json`, `audio_stack_bytes`) already ships Reese 2,704,
Wavefile 2,660, Wavestack 2,576 and core Macro Osc 1,872 bytes, all played on the device. OTT at
1,840 stays under every one; the firmware's own audio-task stack size was not extracted.

## Build 8.5 → 9.0 (#2747 integrate)

The integrate node merged the six lanes (#2741–#2746), the perf pack (#2740) and the FX III/IV fix
(#2750) on open-xy `task/2747` and re-recorded every baseline (`bin/perf-deep all --update
--allow-sdk-change`). Build 8.5 = the committed baseline at `task/2737` (Build 8.5's tree plus the
Viper scene). Against it **631 case fingerprints moved, and every one equals the owning lane's own
re-recording** (the lanes named each as a tier-2 fix); the other 12 machines' cases, all 6 core
machines and `scene:stock-busy` are unchanged. Mirror cases moved for lab808, maul, patchboy,
rupture, viper, wavefile and wavestack (their screens changed) and four scenes moved (their
machines' sound changed).

Peak cycles, ISS ideal memory (voice = worst 64-frame voice block; FX = worst block; display =
worst frame over every display path):

| Machine | Voice/FX 8.5 | Voice/FX 9.0 | Change | Display 8.5 | Display 9.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| wavestack | 20,664 | 17,851 | −13.6% | 135,134 | 74,532 |
| wavefile | 19,810 | 17,096 | −13.7% | 115,632 | 74,675 |
| spectral (4 voices) | 24,664 | 22,013 | −10.7% | 13,118 | 14,656 |
| maul | 13,188 | 13,495 | +2.3% (DC fix) | 11,269 | 11,121 |
| rupture | 14,866 | 13,884 | −6.6% | 5,963 | 7,843 |
| hoover | 25,635 | 24,141 | −5.8% | 32,613 | 32,962 |
| reese | 23,827 | 23,128 | −2.9% | 45,843 | 43,942 |
| viper | 15,353 | 12,733 | −17.1% | 11,624 | 9,822 |
| lab808 | 14,016 | 12,607 | −10.0% | 115,767 | 58,395 |
| patchboy | 11,797 | 11,834 | +0.3% | 40,049 | 30,340 |
| ott (fx) | 19,152 | 18,269 | −4.6% | — | — |
| compactor (fx) | 16,232 | 15,860 | −2.3% | — | — |
| karplus (core) | 445,150 | 375,476 | −15.7% (SDK divide) | 876,324 | 860,079 |
| macroosc (core) | 42,369 | 40,279 | −4.9% (SDK clears) | 9,734 | 9,686 |

fm2op, timestretch, ringmod and pingpong move by under 1%.

Full-OS scenes, share of the 580,499-cycle audio block (pack off):

| Scene | Peak 8.5 | Peak 9.0 | Mean 8.5 | Mean 9.0 |
| --- | ---: | ---: | ---: | ---: |
| stock-busy | 62.8% | 62.8% | 62.5% | 62.5% |
| ours-dense | 92.4% | 91.7% | 91.1% | 87.7% |
| mixed | 89.3% | 87.5% | 89.0% | 87.1% |
| ours-max-8voice | 108.5% | **105.2%** | 107.8% | 104.6% |
| ours-max-8voice-viper | 110.5% | **107.0%** | 109.7% | 106.4% |

The all-max eight-voice scenes are still over the block on this model (target ≤ 90%); Hoover and
Reese (two tracks each at max) remain the largest share, and their lane found no further exact
cuts in plain C.

**Perf pack, pack off vs on** (`node tools/perf/perfpack-check.mjs` on the final tree, firmware off
`e15013bf…`, on `f2a18fcd…`): both chips boot as stock (audio role reaches the scheduler; GUI stops at the known
DMA11 wait), 0 accesses to the free L2 gaps outside the pack's window, 85/85 stubs switched.
Mean cycles per block, off → on: stock-busy −5,440, mixed −3,597, ours-dense −514, both
ours-max scenes −510. DDR instruction-cache fills per block drop 47–88% (stock-busy 1,045 → 123).
Output is bit-identical in all five scenes, with the real and with the virtual CYCLES clock. (An
earlier run on the merge, before `d304ffa`, saw ours-dense differ with the real clock only: the
stock mixer's CYCLES read described above, `scene:mixed`, not a change in what the pack computes.) With `auxfx` also on, all 8
`tools/fxroles/auxfx.mjs` checks pass with the pack off and on with identical send-travel tables
(the probe now finds the mixer's L2 copy, `47ca8c4`), `auxfx-gui.mjs` passes, and the Mother
Ducker probe passes on both packages.

Every firmware variant (options off, perfpack, auxfx, auxfx+perfpack) keeps all 18 machines'
engine/page numbers of the live layout.
