# Reese

The Reese bass for the OP-XY: detuned saws beating against each other, from
Kevin Saunderson's *Just Want Another Chance* (Reese, 1988) to drum-and-bass
and neuro.

Beat now follows pitch at full strength, as Will requested in task 2651. **MIDI 36,
65.406391 Hz** (A4 = 440 Hz) anchors the existing curve. Hold Beat fixed and an octave
up doubles the beating; an octave down halves it. Transpose, tuning, bend, pitch
modulation and glide follow wherever they occur in the public per-sample render pitch.

| Knob | Does |
| --- | --- |
| **Beat** (`BeatR`) | Reference beat rate at MIDI 36 / 65.406391 Hz, 0.1–12 Hz along the voice's own 17-point curve (the builder's mapping is that curve since #2744). The caption suffix `r` means reference Hz, e.g. `2.6r`; above 10 it rounds to whole hertz (`12r`). The effective rate scales with pitch. Drift retains the half-spread cap of one tenth of pitch (maximum reference beat about 13.08 Hz with Drift). |
| **Stack** | The oscillator stack: the classic 2-saw Reese, then a centre saw fades in over the first half (exactly 3 saws at 50 %), then an outer pair beating 3× wider plus a saw an octave down fade in over the second half (the 5-saw neuro stack). Every step of the knob moves a level (no plateaus). Loudness is held steady as saws join. All spacings are multiples of the beat, so the full stack still throbs in time. The caption counts the saws by level: x2, x2.5, x3, x4, x5. |
| **Sub** (%) | A sine an octave down, phase-locked to the centre saw so it never beats: the low end stays solid under the motion. It is mixed in after Grit, so it stays clean. |
| **Grit** (%) | Drive (×1 to ×9) into a soft clipper before the track filter. It squares the wave off where the saws add up and leaves it clean where they cancel, which exaggerates the beat. It also adds a phase-warp that bends the pair's ramps in opposite directions, in time with the beat, for the "growl". Loudness is partly compensated. |
| *Drift* (alternate on Beat: press encoder 1) | A slow random walk of the beat rate, changing direction about three times a second. At full Drift the walk's extremes take the beat from standing still to twice as fast, subject to the spread safety cap; typically it wanders about ±50%. Each voice wanders on its own, like analog oscillators. It's also an LFO target. |
| *Noise* (alternate on Stack: press encoder 2) | A hiss layer above ~900 Hz whose level breathes with the voice's own loudness, so the motion pushes through it. Linear in dB along the knob, from −30 dB at the first detent to 0.45 of the voice. |
| *Haas* (alternate on Sub: press encoder 3; slot 6, Squash's until #2757) | One channel a hair late: the offset is 30 sin(2π·Haas) samples, at most **0.68 ms**, inside the ~1 ms where left and right still fuse into one image that leans toward the earlier side (summing localization, the head's own interaural delay range). 0 and 100 % are centred (left = right = the voice, exactly), 25 % the right leads, 75 % the left; a sweep or an LFO ramp turns through the image without a jump, and the offset glides per sample. Header `mid`, `R.34ms`…`R.68ms`, `L.68ms`. Mono-safe for the bass: at 0.68 ms the first comb notch is at 735 Hz. (The SDK's `opxy/haas.hpp`, shared with 808lab and the Haas effect.) |
| *Drive* (alternate on Grit: press encoder 4) | An asymmetric saturator after Noise (even and odd harmonics, ×1 to ×12 along the square of the knob), DC-blocked and level-matched block by block, so it thickens instead of getting louder (up to +2 dB). The first quarter of the knob crossfades from the dry voice into it, so it never jumps on. |

Every note-on resets the oscillators to the same spread. The saws start around
the middle of their cycle and the sub at zero, so notes start without a click
and every note in a bassline begins at the same point of its beat. Legato
notes (play mode) glide without a reset.

## The screen

**Task 2726: the dirt stage draws on the sum line.** Will: "drive should make lines thicker and
shakier, not add orange dots", "noise should make the lines more staticy or something, not just
random snow", and "tighten up the interactions here until they are on the level of a teenage
engineering motion designer". Drive's orange embers and Noise's air streaks are gone. The dirt stage
works on the summed saws, so Drive and Noise now change the sum line itself. The source ribbons stay
clean like the oscillators, and the sub's dots stay still like the clean sub. Notes land in two frames
with one quick overshoot. Grit no longer roughens the sum's back edge, so a jagged edge always means
Noise. The screen uses greys only. Details are in the knob table and the notes below.

**Round 5 (task 2708): source-wave ribbons.** Will asked to replace the pearls and sheath
(round 4, task 2670) with a few layered waveform ribbons that show the stack's own saws, their
relative phase and the beating they make. The picture follows the oscillators in `core.h` and
`engine.cpp`: two beating saws always, a centre saw, an outer pair and a saw an octave down, with
the sine sub mixed in after the dirt stage.

The window (252 px, centred) holds two cycles of the centre saw, like a scope triggered on it.
Each ribbon is a closed loop out along one saw and back along its partner, drawn at the phase
the voice gives that saw (`shape.h`: the start spread `kStart` plus its slip `kSlipQuarters`
against the centre), each column averaged over 1/16 of a cycle so a drop slides smoothly.

| Lane (top to bottom) | Saws | What moves |
| --- | --- | --- |
| Outer pair (grey, from Stack 50 %) | +3h / −3h | Slides three times as far per beat as the pair |
| **Beating pair** (white, always) | +h / −h | Sharp slides right and flat left; once per beat they line up and the two edges meet |
| Centre lane (grey, from Stack's first detent) | centre; octave-down from 50 % | The centre never moves against the window; the octave saw (one cycle across it) slips a quarter of its own back per beat |
| **Sum** (white double edge) | all of them, with gains | The saws added with their gains, through Grit's warp, drive and clipper and Drive's clipper, scaled by the stack's share against the sub. It swells into a tall saw where the pair line up and halves into a small saw an octave up where they cancel: the interference you hear as the beat |
| Sub (grey dots, whole width) | sine an octave down | Phase-locked to the centre, clean (after the dirt), never slides; height is the sub's share of the output |

Stack reveals lanes with the saws' real levels: a lane's height and its ribbon's amplitude come
from the saw's gain (`kCentre`, `kOuter`, `kOctave` times `kStackNorm`), and its shade steps
through four greys as it fades in. The loudness hold shrinks the earlier saws as others join, as
in the voice. Stack 0 / 50 / 100 % draw 2 / 3 / 6 saws in 1 / 2 / 3 lanes (the header still counts
x2 / x3 / x5: the octave saw is not counted, as before). Until the octave saw sounds the centre
lane is one saw.

| Knob | On screen |
| --- | --- |
| **Beat** (reference Hz) | How fast the ribbons slip against each other: the pair's relative phase advances at the real beat rate of the **highest held MIDI note**, block by block with the voice's keytracking and Drift. The header stays in reference Hz at MIDI 36. A still frame shows one relative phase; the rate is in the motion. |
| **Stack** (x saws) | Reveals lanes and saws as above. |
| **Sub** (%) | The grey dots' height (0 to 0.45 of the sum's full height) and size (1.5–3 px); the sum shrinks to the stack's share (1 to 0.5). |
| **Grit** (%) | Bends the pair's and outer pair's ramps in opposite directions by the pair's phase difference (the voice's warp) and squares off the sum through the clipper. |
| *Drift* | The slip speeds up and stalls with the walk (as the voice's rate does), and the pair lean ahead or behind by up to an eighth of a beat the way the walk is pushing (a picture of the walk). |
| *Noise* | **Static on the sum line.** Both edges fizz: each point jumps up to 7 px either side on a loud note (a third of that at rest), mostly flipping direction column to column so it reads as hash, not wobble. A fresh frame of static comes about 32 times a second; every device frame would smear into grey. Like the hiss, it breathes with the voice: it is stronger while a note sounds and where the pair line up, and half as strong where they cancel. |
| *Haas* | Not drawn: it moves the sound between the speakers, not its shape (the header shows the side and offset). Squash's picture went with it (#2757). |
| *Drive* | **The sum line gets heavier and shakier.** Its ink steps from 2 px to 7 px. The hollow between its edges widens from 3 px to 5 px, so the ribbon closes into a solid bar by about a third of the knob. It is heaviest while a note sounds and where the pair line up. It also trembles like a struck string pinned at the window's ends: six knots bend it, each easing quickly towards a new random pose 10 to 18 times a second (faster with more Drive). The tremble reaches up to 4 px on a loud note and about 8 px in the jolt each note gives it (decaying over about 0.12 s). The sum is drawn through Drive's clipper as before. |

**Notes.** Each note resets the voice's saws, so the slip snaps back to every note's start spread
on a quick spring (12 Hz). The ribbons land at full height within two frames (80 % of the way each
frame, from 70 % at rest), overshoot by about 7 % on an 8 Hz spring and settle within about 0.1 s.
Notes less than 150 ms apart get less. Drive's line jolts on the same note. Release eases everything
down over about 250 ms, following the voice's release tail. Reduced motion holds a still pose at
the note's start, with the static frozen and the tremble at one pose. A track change resets.

**Live note tracking (#2659, retained).** The slip follows the highest held MIDI note from the
track's gate map: MIDI 24/36/48 slips at half/reference/double the rate. Chords use the highest
held note; releasing it switches to the next highest; after all gates close the last note is kept
through release; a track change resets to MIDI 36; missing note input falls back to the reference.

**Limits, honestly.** This is gate-note tracking, not per-voice audio telemetry. Bend, glide,
transpose and tuning move the real beat continuously but are not in the display input, so the
picture holds the gated note's rate. The Drift walk uses the display's own seed and clock: it
illustrates the algorithm, not a particular voice. The shared carrier is drawn scrolling slowly
(one window every four seconds) so the ribbons flow; at the note's real pitch it would be a blur,
and only the saws' positions relative to each other are the sound's. At 60 frames a second the
slip strobes once the pair moves more than about a quarter of a cycle per frame (a beat above
about 30 Hz, e.g. Beat near 12r on notes above C3); the motion then looks slower or reversed.
The sum is drawn at 16 columns per cycle, so the full stack's many drops look jagged.

**Colours.** White for the pair and the sum, four greys for the fading source lanes, one grey
(#8A8A8A) for the sub and clamps. No orange (task 2726).

**Artwork.** `tools/reese/panel.py` writes `panel.svg.fragment` and `preview.svg`: four 64-point
ribbon outlines (all authored points at least 1 px apart, so the device's SVG parser keeps them),
32 sub dots, 2 clamps and a 13-entry palette: pair, grey, clamps, four fade steps and the sum's
six weights from 2 to 7 px. There are 38 nodes (62 before task 2726) and 116 bytes of display state.

**Cost (task 2726).** `bin/perf-deep` measures `display()` at a peak of **45,843** cycles per frame
(extremes) and a mean of 24,886 (was 40,938 / 24,248), about 0.7 % of a frame. The 541-frame native
tour (Drive and Noise ramps, C1/C4, chords, retriggers, reduced motion, track change, dropped frames)
is byte-identical to the host, with a maximum of 50,264 cycles. In the stock polygon probe (every knob
at full, a four-note chord and a Beat ramp, every third frame of 1.5 s), the heavy, fizzing sum line
costs at most 841k modelled cycles for stroke plus blit (547k before). All four ribbons cost at most
1.97M per frame (1.68M before), against a 6.66M frame budget. The probe skips the open clamp brackets.
There were no failures.

**Cost (task 2708).** `display()` on the Blackfin ISS (`bin/perf-deep`, ideal memory): peak **40,938** cycles
per frame (extremes), mean 24,248 over the display corpus, against **218,759** / 155,726 for the
pearls (−81 %): 0.6 % of a 60.06 Hz frame on the GUI core. Native frames are byte-identical to
host frames (721-frame tour of Stack, slow/fast Beat, C1/C4, chords, retriggers; max 32,364).
The stock polygon probe (`bin/check-stock-paths` method, open dashes skipped) strokes all four
ribbons at every knob at full with a four-note Beat ramp: mean 370k / max 591k modeled cycles per
ribbon (stroke + blit), against 304k / 335k for the old sheath edges, with no failures; the 40
filled pearls and 40 beads it no longer draws are not in that probe.

## Presets

| Preset | Beat at MIDI 36 | Stack | Sub | Grit | Drift | Play it as |
| --- | --- | --- | --- | --- | --- | --- |
| DnB | 2.6 Hz | 2 saw | 50 | 35 | 15 | Classic DnB Reese: legato line around F2–C3, short glide |
| Techno | 0.4 Hz | 2 saw | 30 | 12 | 35 | Saunderson's slow phasing: long held notes, slow glide |
| Neuro | 4.6 Hz | 5 saw | 60 | 62 | 20 | Neuro stack: retriggered sixteenths, snappy filter |
| Mid Grit | 1.8 Hz | 3 saw | 15 | 92 | 10 | Gritty mid-bass around C3, sits above a separate sub |
| Filth | 3.5 Hz | 4.4 saw (`x4.4`) | 55 | 55 | 25 | Noise 45, Drive 60: the dirt stage on a near-full stack (Squash 70 until #2757) |

Factory presets start with attack 0, a short decay to 90% sustain and a short
release (tight for bass).

## Finish it on the track

See the [shared recipes](../recipes.md#reese).

## Files

| File | Owns |
| --- | --- |
| [definition.json](../../machines/reese/definition.json), [machine.json](../../machines/reese/machine.json) | Controls, presets, resources, identity (asks engine 40, page 88) |
| [core.h](../../machines/reese/core.h), [engine.cpp](../../machines/reese/engine.cpp) | Voice state and sound |
| [shape.h](../../machines/reese/shape.h) | Each knob's sweep, the clipper and the warp, each saw's start and slip, and Drift's push, shared by the sound and the screen |
| [dirt.h](../../machines/reese/dirt.h), [dirtview.h](../../machines/reese/dirtview.h) | The dirt stage's sound and look, copied verbatim from Hoover |
| [display.h](../../machines/reese/display.h), [display.cpp](../../machines/reese/display.cpp), [panel.svg.fragment](../../machines/reese/panel.svg.fragment), [tools/reese/panel.py](../../tools/reese/panel.py) | The screen and the generator of its artwork |
| [tests/reese.cpp](../../machines/reese/tests/reese.cpp) | Sound checks: tuning, octave beat scaling, per-sample phase integration, chords/arps/glide, peak/clamp/silence at every corner, identical note starts, sub, stack and drift, Drift's product without overflow, Stack without plateaus; the screen's slip against the voice's phases, note tracking, Stack revealing lanes, the pair's edges meeting when the saws line up and the sum swelling there, the dirt parts only with their knobs; Drive's weight and tremble and Noise's two-edged static on the sum only (sources and sub unchanged), static refreshing within two frames |

Host timing estimates varied from about 7.9k to 12.6k Blackfin instructions per
voice block across runs; native simulated cycles below are the useful comparison.
Eight voices of 76 bytes each.

## Dirt stage cost

Noise, Squash and Drive run only when turned up (all at zero is bit-identical to the original voice). On the Blackfin ISS they add about 2.2k (Noise), 2.4k (Squash) and 4k (Drive) cycles per voice block. They work on the saw stack before the sub joins, so the sub stays clean.
With all three at Filth's settings, eight voices measure 35,249 cycles per voice block on the
ISS (was 34,620 with Build 2's dirt stage); with the dirt stage off, this was unchanged before pitch keytracking (task 2669).

## Round 3 mapping changes (task 2658)

- **Stack:** the plateaus at 0–6 %, 44–56 % and 94–100 % are gone (the centre now fades in over
  the whole first half, the outer pair and octave-down saw over the whole second). The definition
  is now an `anchors` mapping in saws (2 → 3 → 5), so the header "x2.5" matches it. Stack at 0,
  50 % and 100 % is bit-identical to Build 2, and so are DnB, Techno, Neuro and Mid Grit.
  Other positions sound slightly different: a project saved with Stack at 30 % now has a little
  more centre saw.
- **Dirt stage:** `dirt.h` is Hoover's fixed copy (Noise audible from the first detent, Squash
  live from its first quarter with no top jump, Drive crossfading in). Projects with Noise,
  Squash or Drive between 0 and 100 %, and Squash at 100 %, sound different: of the presets,
  only Filth.
- **Drift:** half the beat × the walk's push is now taken without 32-bit overflow. It used to
  overflow above about 10.8 Hz on a wide walk, and the beat collapsed for a moment. The result is
  identical wherever it didn't overflow.
- **Headers:** Sub, Grit and every alternate show "%". Beat was in Hz (now explicitly reference Hz, task 2669) and Stack in saws. The
  builder still shows plain percents for these: it has no hertz or count format yet (an SDK gap).

## Pitch keytracking (task 2669)

All eight parameter words, IDs, indices, primary/alternate positions, factory preset
values and engine/page 40/88 are unchanged. The label `BeatR` makes the definition's
0.1–12 exponential mapping explicitly a reference rate; the modulation destination
at index 0 is now labelled `beatr` (same target). Mod-matrix synth1–4 remain
Beat/Stack/Sub/Grit. Drift stays at index 4; the shared Hoover dirt files are untouched.

**Exact integer calculation.** Let `R = 6370029`, the truncated phase increment of
MIDI 36 at 44.1 kHz; `H` is the existing 17-entry half-beat table interpolated with
`along`, and `W,D` the existing random walk and Drift position. Once per block:

```
F = 4096 + ((W * D) >> 19)
A = min(floor(H * F / 4096), floor(R / 10))
Q = floor(A * 2^31 / R)
```

The split Drift multiply retains its overflow fix. Bounded 31-step fractional long
division forms `Q` without 64-bit runtime helpers. Each sample clamps its delivered
pitch increment to `[16384, 0x60000000]`, giving `P`, then computes
`h = floor(P * Q / 2^31)` through the public Q31 multiply. The saw increments are
`P+h, P-h, P, P+3h, P-3h, floor(P/2)-floor(h/2)`; the clean sine gets `floor(P/2)`.
At the reference, `h` differs from the previous half-spread by at most **one phase
unit per sample**. Octave doubling/halving differs by at most two integer phase
units. The guard only affects pathological sub-0.169 Hz or above-16.54 kHz input;
even the widest saw stays positive and below Nyquist. PolyBLEP's reciprocal remains
a block-midpoint approximation as before; phase tracking itself is per sample.

**Saved projects deliberately sound different away from MIDI 36.** Their Beat/preset
values are retained, but a MIDI-24 note now beats half as fast and a MIDI-48 note twice
as fast. Glide/bend also moves the beating continuously. The old low-note spread cap
is now a consistent ratio cap, so strong Drift at high Beat may saturate at a 20%-of-note
pair difference. At MIDI 36 the existing sound is retained apart from integer rounding.
This is the requested sound change, not a backward-compatible optional mode.

**Verification and evidence.** See the task-2669 thread and private work folder
`~/Library/Application Support/OPXY-SDK/private/work/2669/`. SDK tests and explicit
`clang++ -Wall -Wextra` host tests pass. With Drift off and Beat at 75%, the measured
2-second audio envelopes are **1.80 / 3.62 / 7.25 Hz** at MIDI **24 / 36 / 48**
(expected **1.815 / 3.630 / 7.260 Hz**). Tests integrate every active saw's actual
phase against an independent 64-bit rational oracle at Beat endpoints, quarters and
midpoint, Stack 0/50/100%, Drift 0/100%, held notes, pitch movement within blocks,
legato, rapid retriggers, eight-voice chords and pathological pitch buffers. Existing
tuning, sub, stack, peak/clamp/silence and deterministic-start checks still pass.
A display test verifies 120 reference frames against actual engine phase difference,
including maximum Drift and its safety cap.

The mapping audit/sweeps run before/after against task/2658. All 22 compatibility
cases differ as expected from the intentional tracking change (and tiny anchor
rounding). Preset values and routing are unchanged. Existing builder numeric-unit
mismatches remain (SDK percent-only format); Noise/Squash quiet-region, Drive
brightness and ring/clamp ink heuristics remain from the baseline. Those belong
to the unchanged shared dirt implementation; no new mapping error was hidden.

Native/host display comparison passes all 120 frames at both nominal note events,
with zero invalid frames or redraw warnings. The visual's equal rates at those two
notes demonstrate the documented SDK limitation, not successful pitch telemetry.
The full audit's worst display cost is **98,956 cycles/frame** versus **89,889** before
(ideal-memory Blackfin ISS, about 1.49% of a 60.06 Hz GUI frame). Audio cycle results
are below, all at the declared **eight voices**, 700 blocks at 44.1 kHz:

| Patch / base pitch | Before mean / max cycles per voice block | After mean / max | After eight-voice core share (mean) |
| --- | --- | --- | --- |
| Beat 75%, Stack 100%, Sub 50%, Grit 35%, Drift/dirt off; MIDI 24 | 25,176 / 25,363 | 28,069 / 28,264 | 38.7% |
| Same; MIDI 48 | 25,149 / 25,332 | 28,028 / 28,233 | 38.6% |
| All eight controls at 100%; MIDI 36 | 34,306 / 35,818 | 37,049 / 38,567 | 51.1% |

All native first-voice samples match host bit-for-bit. Other seven voices ascend
in semitones in the ISS harness. The ordinary patch adds about 2.9k cycles per
voice block; all-max adds about 2.7k. Eight-voice mean costs exclude the stock
mixer/envelopes/filters/FX. These are ideal-memory simulated costs, not device
qualification. No publishing or installation was performed.

The extra undefined-behavior sanitizer pass caught and fixed an existing test-only
401-bin envelope being written into a 400-bin array; the complete host suite now
passes with `-fsanitize=undefined -fno-sanitize-recover=all`, as well as `-Wall -Wextra`.
No production dirt-stage arithmetic was changed.

Integration follow-up: 450 default/stress and 360 octave-tour frames match native
Blackfin exactly, max 99,562 cycles/frame (1.49%). Tests compare the accumulated
ring phase with the real audio phase at MIDI 24/36/48 for zero/full Drift, and check
chord representative changes, release retention, track reset and reduced motion.
Audio source and saved-project behavior are unchanged by this display follow-up.

## Lane L4 (#2744)

Bit-exact CPU: voice peak 23,514 → 23,128 cycles. Beat's header rounds above 10 Hz (`12r`) and
the builder's Beat mapping is the voice's own curve. Proposal (not merged): `Beat` / `2.6hz`,
branch `task/2744-reese-beat-hz`. Status per item: `docs/finish/fit/reese.md`,
`docs/finish/sound/reese.md`.

## Haas (#2757)

Will asked for a Haas knob in place of Squash ("most with a squash param I'd rather haas"). Slot 6
(encoder 3's alternate) is now **Haas**; the voice is stereo (`stereoOutput`, SDK `opxy/haas.hpp`).
The dirt stage's compressor is off (Noise and Drive unchanged). Old projects keep the slot's value:
Squash was 0 by default, which is Haas centred; a project that had Squash up now has that much
Haas. Checked on the host (centred left = right exactly; 25 % puts the left exactly 30 samples
behind) and, for 808lab's identical stage, through stock's stereo voice mix on the full-OS emulator.

