# Hoover

The rave hoover for the OP-XY: the Roland Alpha Juno's "What the" patch
behind Human Resource's *Dominator*, Joey Beltram's *Mentasm* and a decade of
hardcore stabs. One PWM-saw, stacked in octaves, smeared by an ensemble inside
the voice, swooping into every note.

Stock Simple has a PWM'd saw and Prism detuned saws; neither has the octave
stack, the ensemble smear or the per-note swoop that make the hoover scream.

| Knob | Does |
| --- | --- |
| **Morph** | The Alpha Juno PWM-saw: a plain saw, then a saw with a sliding notch (a second saw an offset behind it, pulled out of the first), then a hollow pulse. The pulse-width sweep deepens and speeds up (0.3 → 6 Hz) as you turn: that motion is the instrument. |
| **Stack** | Octave stack: one oscillator, then the sub octave fades in, then the octave up, then the fifth, spreading apart up to 18 cents as it grows. |
| **Dive** | A pitch swoop on every note-on. Centre: none. Right: the classic dive down into the note from up to two octaves above. Left: a scoop up from below. Further from centre swoops further and longer (6 ms to 180 ms time constant). The caption shows where it starts, in semitones. |
| **Ensemble** | A BBD-style ensemble inside each voice: two taps of a short delay line sweeping in opposite directions, darkened like a bucket brigade and summed to mono. Subtle shimmer to seasick. It needs no FX send. |
| *Noise* (alternate on Stack: press encoder 2) | A hiss layer above ~900 Hz whose level breathes with the voice's own loudness, so the motion pushes through it. Linear in dB along the knob, from -30 dB at the first detent up to 0.45 of the voice. |
| *Haas* (alternate on Dive: press encoder 3; slot 5, Squash's until #2757) | One channel a hair late: the offset is 30 sin(2π·Haas) samples, at most **0.68 ms**, inside the ~1 ms where left and right still fuse into one image that leans toward the earlier side (summing localization, the head's own interaural delay range). 0 and 100 % are centred (left = right = the voice, exactly), 25 % the right leads, 75 % the left; a sweep or an LFO ramp turns through the image without a jump, and the offset glides per sample. Header `mid`, `R.34ms`…`R.68ms`, `L.68ms`. Mono-safe for the bass: at 0.68 ms the first comb notch is at 735 Hz. (The SDK's `opxy/haas.hpp`, shared with 808lab and the Haas effect.) |
| *Drive* (alternate on Ensemble: press encoder 4) | An asymmetric saturator after Noise (even and odd harmonics, ×1 to ×12 along the square of the knob), DC-blocked and level-matched block by block, so it thickens instead of getting louder (up to +2 dB). The first quarter of the knob crossfades from the dry voice into it. |

## The screen

**Raked map**, study 09 selected by Will in task 2712: a 16 × 8 carpet of energy
receding into perspective. The front edge is now; older sound retreats toward
the narrower, dimmer back edge. The old 224 moving wall segments are removed.
The 128 closed cells keep their authored outlines; Drive transforms them as a group
and insets each cell to strengthen the grid seams. Two small
carets mark the current fundamental and the next note's Dive starting point.

This is a model of the voice, not an audio measurement. Each sample sums the
PWM-saw harmonics from `shape.h` and the voice's layer weights and normalization.
The 32 half-fundamental lines (f/2 through 16f) are resampled into 16 columns on
the same mel-like frequency axis. Energy spans 40 dB, with a +5 dB/octave display
slope and the study's energy^1.3 contrast curve. Seven greys keep the field
legible at device size: depth dims the back row to 0.75 of the front, and a loud
held voice reaches the top two greys. The field stays monochrome at every Drive
setting. Drive enlarges it continuously from 1× to 1.20× about the front centre
(240, 208), so the back edge approaches the header and the sides fill the screen.
A simultaneous 0–4% inset around each cell's centre widens the dark grid seams
from about half a pixel to roughly 1–2 pixels. The two pitch carets follow the
zoomed frequency axis while remaining below the front edge.

| Knob | On screen |
| --- | --- |
| **Morph** | The second saw's moving notch changes the energy pattern, at the voice's PWM depth and rate. |
| **Stack** | Sub, octave and fifth fill and strengthen their partials at the voice's layer levels; chord count raises modeled energy. |
| **Dive** | The frequency pattern travels with the voice's block-by-block swoop. Solid caret: now; hollow caret: next start (a start beyond the screen sits on its edge, #2744). |
| **Ensemble** | Neighbouring energies blur together, with smear derived from the voice's chorus depth and rate and breathing at that rate. |
| *Noise* | A high-frequency floor, plus coherent grain inside the high-end cells, front-loaded along the knob so the first quarter shows (#2744). No floating particles or shared streak overlay. |
| *Haas* | Not drawn: it moves the sound between the speakers, not its shape (the header shows the side and offset). Squash's picture went with it (#2757). |
| *Drive* | Draws the grey grid closer and slightly thickens its dark seams; the modeled high-frequency tilt still raises energy. |

Loudness eases from the GUI gate map (about 60 ms attack, 250 ms release, a
−12 dB ghost at rest); it is not the track's amp envelope. The highest held
note supplies pitch, retained through release, C3 before the first note.
A chord adds modeled power, not individually resolved lower notes. No audio,
filter, LFO, glide, pitch bend, transpose or track detune reaches this display.
Ensemble smear, Drive tilt and Noise grain are illustrations, not exact spectra.
Nothing is added to the audio callback.

The two halves of the harmonic model alternate: all bins refresh within two
frames (about 33 ms at 60 Hz), and the sixteen columns are resampled only once
both halves are fresh (30 Hz), so a column fed by both halves does not step
twice per refresh and flicker at the front edge. Eight snapshots are retained at 230 ms intervals;
colour interpolation moves the history smoothly between them, reaching about
1.6 seconds into the past. Only the newest row is immediate. Reset primes both
halves within two frames. Reduced motion fills the field with the current voice,
PWM/chorus centred, no travel or grain evolution; allow two frames to settle.

Compared with the HTML study, Squash compresses energy without moving the back
edge. Drive uses per-cell transforms on the fixed outlines; it does not add
mutable paths or strokes. Sampling is quantized to two-frame model updates and 230 ms history,
rather than retaining every browser frame. The first real-frame version used
thin strokes around the cells; removing them cut worst summed stock drawing
cost from 8.13M to 2.65M ISS cycles in Build 8. The current Drive zoom keeps
zero-width strokes and uses the dark space between filled cells as grid lines.

`tools/hoover/panel.py` generates `panel.svg.fragment` and `wall.h`;
`tools/hoover/thumbnail.py` generates `preview.svg` from a real Mentasm frame.
Resources: **130 nodes, 0 mutable paths, 0 texts, 9 palette entries, 344 bytes
of state**. All cell polygons are closed and have four well-separated points.
The SDK task/2712 change only permits explicitly zero-width palette strokes;
no runtime, firmware address, audio or public-header change is needed. The earlier
filled-mutable-path experiment was reverted.

### Drive zoom (task 2724, live since 0.8.1)

Will requested that Drive zoom in and make the grid lines slightly thicker instead of turning
orange. The audio, controls and presets are unchanged. Evidence under
`/Volumes/2TB_WD/OPXY-SDK/private/work/2724/hoover-update/`:

- Machine tests pass across every knob corner, note range and lifecycle state, including
  monochrome paint, original zero-Drive geometry, monotonic zoom/seam growth and reduced motion.
- All **83 audio/lifecycle corpus cases remain bit-exact**, with identical audio costs; only the
  12 display fingerprints change. Display callback: **32,613 peak / 25,010 mean** ISS cycles,
  versus Build 8's 28,547 / 20,816.
- All **360 frames** of a six-second Drive sweep up and down match the native ISS byte-for-byte,
  with no invalid frames or retained-geometry warnings. The preview is rendered C++, not device
  footage.
- Stock rasterizer stress: **578 poses / 7,681 distinct polygons** pass. Worst summed drawing
  cost is **3,049,474 cycles**, plus **150,290** preparation cycles, against 2,654,833 + 150,290
  before zoom. This is a bounded function probe, not a measured device frame rate.

### Review and polish (task 2713, Build 8)

Reviewed with fresh eyes at device size, as stills and motion. Four display-only changes
(xyboy `d9aa426`):

- **Contrast.** A held Mentasm used only greys 1–4 of 7; the field read as a grey floor.
  The depth factor is now 0.75 → 1.19 (was 0.59 → 1.25) and energy spans all seven greys,
  so the spectral columns stay visible in the history rows.
- **Squash.** The threshold lid also subtracted the jaws' bite, counting the gain reduction a
  second time (it is already in the field's offset) and in mismatched units; full Squash went
  nearly black on a held note and brighter on release. The lid now only flattens what stands
  above the threshold.
- **Drive** zooms the map (see Drive zoom above).
- **Noise** grain inside the high-end cells is twice as strong (an illustration, as before).
- **Flicker.** Columns resample at 30 Hz (above). One-frame reversals fell from 0.12 % to 0.05 %
  of pixels per frame on the same eight-second tour; the display's mean cost fell too.

| Check (task 2713, evidence in `private/work/2713/`) | Result |
| --- | --- |
| `bin/sdk test --machine machines/hoover` | Pass |
| `bin/perf-deep --update hoover`, then `--check all` | Only the 12 Hoover display fingerprints differ from #2712's golden; all 83 audio/lifecycle cases bit-exact |
| `verify-native.py` | All **4,217** native ISS frames byte-identical to host |
| `tools/hoover/renderer-stress.py --out .../stock` | **578/578 poses**, 205 polygons; geometry unchanged, worst 2,654,833 draw + 150,290 prepare cycles |
| `tools/screens/headers.py hoover` | 463 strings, widest 52.6 px |

Display callback over the perf corpus: **28,547 peak / 20,816 mean** ISS cycles (#2712 30,082 /
24,798; Build 7 60,042 / 35,578).

### Validation (task 2712)

All evidence is outside the checkout at
`~/Library/Application Support/OPXY-SDK/private/work/2712/`.
Use `OPEN_XY_SDK=~/.brain-worktrees/open-xy-task-2712` and the shared SDK venv.

| Check | Result |
| --- | --- |
| `bin/sdk test --machine machines/hoover` | Pass; 128 control corners × 4 note pitches × 75 frames, retained geometry/heat constraints, stable reduced motion, harmonic-model checks; audio tests unchanged. |
| `verify-raked.py` in evidence directory | All **4,217** native ISS frames byte-identical to host across all 12 perf display streams, including complete control sweep, presets, high notes, chords, retriggers, dropped frames and resets. |
| `tools/hoover/renderer-stress.py --out .../raked-stock-final` | **578 poses**, including 128 corners, 64 seeded settings and every control at five stops; all map to **205** unique geometry probes. No aborts or block/join-limit failures. Coverage is recorded in `pose-coverage.json`. |
| `tools/screens/screens.py sweep machines/hoover --out .../raked-sweep-final` | All 7 controls at 0/25/50/75/100%, each shown in its header, at idle/attack/held. |
| `tools/screens/headers.py hoover` | 463 strings; widest **52.6 px**, within 54 px. |
| `bin/perf-deep --update hoover`, then `--check hoover` | Only the 12 Hoover display fingerprints change from Build 7; all **83** audio/lifecycle cases remain exactly equal, including timing. |
| SDK `sdk.py check` | 235 Python tests in normal and optimized mode (11 standard private-fixture skips), 104 JS tests pass. |

Sweep caveats: Dive is a note-start gesture; small depths have landed by the
100 ms attack snapshot and show mainly in the caret, so the sweep flags its
middle steps. Noise's dB curve and seven-level palette can quantize adjacent
low settings to the same cell colours at a single instant. Stack's first quarter
adds the sub and changes the picture most; Squash make-up precedes strong
compression. Their brightness/ink curves are not expected to be monotonic.

Blackfin ISS callback cost over the same 4,217-frame corpus: **30,082 peak /
24,798 mean cycles**, versus Build 7 **60,042 / 35,578** (49.9% lower peak,
30.3% lower mean). The retained field meets the earlier 35k/25k targets.
Stock path probe worst summed drawing is **2,654,833** cycles plus **150,290**
prepare cycles for all 130 visible polygons. It excludes stock SVG parsing,
cache lifetime, composition, headers and scheduling; this is not an on-device
frame-rate measurement. No OP-XY installation or publication was performed.

The isolated native module has **36,412 initialized bytes + 38,964 BSS =
75,376 allocated bytes** including SDK services; Hoover's attributed allocation
is **43,152 bytes (42.1 KiB)** (Build 7 about 48.8 KiB). The perf harness's Hoover code size is
11,372 bytes versus 12,776. `raked-compile-final/compile-report.json` holds the
exact module attribution; `module.bin` is a padded 2,088,960-byte development
image, not an installable OS. Sound sources, controls, presets, parameter indices,
engine 41 and page 89 remain unchanged.

Successor review: use `raked-before-after.png`, `raked-states.png`,
`raked-tour-final/motion.gif` and `raked-map.mp4`; read `raked-golden-check.log`,
`raked-native/results.json`, `raked-stock-final/summary.json` and the sweep logs.
Integrate the SDK zero-width-donor validation commit before building. The
separate parent-task preset fix (`open-xy` task/2710 `773d58f`) remains for the
publisher to integrate. Recheck native module/kit generation after combining
SDK branches; physical screen, cadence and preset discovery remain device checks.

## Presets

| Preset | Morph | Stack | Dive | Ensemble | Play it as |
| --- | --- | --- | --- | --- | --- |
| Mentasm | 62 | 72 | +7 | 55 | Low riff, mono legato, short glide |
| Dominator | 55 | 42 | +2 | 45 | Lead line, legato, slower glide |
| Rising | 70 | 85 | -13 | 60 | Retriggered notes, each scooping up |
| Warehouse | 62 | 80 | +7 | 60 | Mentasm with Noise 35, Drive 50: the rave stab, dirtier (Squash 60 until #2757) |
| Pad | 82 | 100 | 0 | 85 | Chords, slow attack and long release |

Factory presets start with a fast attack, full sustain and a medium release.

## Finish it on the track

See the [shared recipes](../recipes.md#hoover).

## Files

| File | Owns |
| --- | --- |
| [definition.json](../../machines/hoover/definition.json), [machine.json](../../machines/hoover/machine.json) | Controls, presets, resources, identity (asks engine 41, page 89) |
| [core.h](../../machines/hoover/core.h), [engine.cpp](../../machines/hoover/engine.cpp) | Voice state and sound |
| [shape.h](../../machines/hoover/shape.h) | Each knob's sweep, shared by the sound and the screen |
| [dirt.h](../../machines/hoover/dirt.h), [dirtview.h](../../machines/hoover/dirtview.h) | The dirt stage's sound and its motion (Reese copies both verbatim; Hoover's wall uses dirtview's loudness and bite, not its drawing) |
| [display.h](../../machines/hoover/display.h), [display.cpp](../../machines/hoover/display.cpp), [wall.h](../../machines/hoover/wall.h), [panel.svg.fragment](../../machines/hoover/panel.svg.fragment), [preview.svg](../../machines/hoover/preview.svg) | The screen (generated by `tools/hoover/panel.py`, `thumbnail.py`) |
| [tests/hoover.cpp](../../machines/hoover/tests/hoover.cpp) | Screen checks (valid frames at every corner, zero-Drive geometry, monochrome paint, zoom and seam growth, Stack's lines, Morph's square) and sound checks: tuning, peak and clamp at every corner, the stack's layers, dive and scoop landing, ensemble level, every dirt knob heard from its first detent without a jump |

CPU: about 6,000 Blackfin instructions per voice block (host estimate) with
every knob up, against an aim of 15,000. Eight voices of 2 KiB each.

## Dirt stage cost

Noise, Squash and Drive (after the ensemble, on the whole voice) run only when turned up; all at zero is bit-identical to the original voice. Blackfin ISS: Mentasm 28.2k cycles per voice block; about +2.2k Noise, +2.4k Squash, +4k Drive. Task 2656's mapping fixes cost about 1 % more with the stage on (8 voices, Warehouse: 36,906 → 37,289 mean) and nothing with it off.

## Mapping (task 2656)

- Dive's definition is an `anchors` mapping (129 points sampled from the voice's `kDiveDepth`, −24 … +24 st, the ±2 % dead centre held at 0) shown as `semitones`; the header reads "+7st", "+.3st", "0st". No audio change.
- Headers carry units: "62%" for Morph, Stack, Ensemble and the alternates (the builder's `percent` text has no sign: an SDK format, not a mapping difference).
- Dirt (`dirt.h`): Noise was silent for its first 12 %, Squash dead for its first 44 % with a 2.6 dB jump at the top (its gain also could not glide by less than one Q12 step a sample), Drive jumped 4.3 dB as it switched on. All fixed above. **Saved projects with Noise, Squash or Drive between 0 and 100 % sound different** (Warehouse included); at 0 they are bit-identical, and Noise and Drive at 100 % are unchanged.
- Remaining audit notes, by design: Morph's brightness turns (saw → square → narrow pulse), Stack's falls as the sub comes in, Drive's "brightness" dips before rising while its centroid rises steadily (110 → 298 Hz).

## Lane L4 (#2744)

Bit-exact CPU: voice peak 25,388 → 24,141 cycles (saw offsets folded out of the loop, 1-cycle
gain and noise products). Screen: Dive's start caret now sits on the screen edge when the start
is off-screen; Noise grain is front-loaded along the knob. Proposal (not merged): default =
Mentasm, branch `task/2744-hoover-mentasm-default`. Status per item: `docs/finish/fit/hoover.md`,
`docs/finish/sound/hoover.md`.

## Haas (#2757)

Will asked for a Haas knob in place of Squash ("most with a squash param I'd rather haas"). Slot 5
(encoder 3's alternate) is now **Haas**; the voice is stereo (`stereoOutput`, SDK `opxy/haas.hpp`).
The dirt stage's compressor is off (Noise and Drive unchanged). Old projects keep the slot's value:
Squash was 0 by default, which is Haas centred; a project that had Squash up now has that much
Haas. Checked on the host (centred left = right exactly; 25 % puts the left exactly 30 samples
behind) and, for 808lab's identical stage, through stock's stereo voice mix on the full-OS emulator.

