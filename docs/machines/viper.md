# Viper

A sub bass after Viperactive's sub method (task 2700, from
[his short](https://www.youtube.com/shorts/94ks70thHTo)). The old buzz-bass move distorts a sub
and a noise layer together, then has to cut most of the noise to get a clean sub back. Viper
modulates the **noise's volume with the bass oscillator itself**, at audio rate. The noise opens on
the wave's upper half and shuts on its lower half, once per cycle. The buzz is locked to the
note's pitch, and the sub underneath stays clean. An LFO can do the modulating instead.

```text
wave (sine > triangle > saw > square, band-limited)
  |-- Drive (saturation, sub harmonics) --> Filter (low-pass) --+
  |                                                            +--> soft ceiling
  +--> modulator --+                                            |
       LFO (Rate) -+-- Mod --> level = Floor + Buzz x modulator --> x white noise (Tone)
```

Requested identity: engine 49, page 97 (the published layout is authoritative). Eight voices,
at most 12.7k Blackfin cycles per voice block on the ISS (ideal memory; perf-deep's worst case,
#2745), against an aim of 15k. To finish a Viper part on the track (amp envelope, M4 LFO chops,
glide), see [recipes.md#viper](../recipes.md#viper).

| Knob | Header | Does |
| --- | --- | --- |
| **Wave** | `sine` `tri` `saw` `sqr` (nearest) | The bass oscillator, morphing sine → triangle → saw → square (each pure at 0, ⅓, ⅔ and 1). Saw and square are band-limited. A new note starts the wave at zero; a retrigger of a sounding voice keeps its phase. |
| **Buzz** | `0%`…`100%` | How far the modulator opens the noise, as the mod amount does in Serum. The noise level is `Floor + Buzz × modulator`, held to 0–1. With no Floor, a sine lets the noise through on its upper half only; a square chops it hard on and off. |
| **Mod** | `wave`, `1%`…`99%`, `lfo` | The modulator: the wave itself at 0, a sine LFO at 1, crossfaded between. The LFO restarts at its peak on every note, so each note opens the same way. Needs Buzz. |
| **Drive** | `0%`…`100%` | Saturates the sub alone, never the noise: offset slightly (even harmonics), pushed ×⅔ to ×16 along the cube of the knob into a soft clipper, DC-blocked, trimmed toward the clean level; the first fifth fades it in. Gentle up to about 35 %, square by the top. Above C5 it eases off as (C5 / f)². |
| *Tone* (alt on Wave) | `lo300`…`lo22k`, `white`, `hi40`…`hi3k` | The noise's colour: below 50 % a one-pole low-pass closes from open to 300 Hz (`lo` + cutoff); 49–51 % plain white; above, a one-pole high-pass rises from 40 Hz to 3 kHz (`hi` + cutoff). Make-up keeps the noise's level (at most ×4). |
| *Floor* (alt on Buzz) | `0%`…`100%` | Constant noise under the modulation ("bring up the actual white noise a little"). Squared, so the bottom is fine-grained. Alone it is a steady noise layer. |
| *Rate* (alt on Mod) | `.25hz`…`3.2hz`…`40hz` | The LFO's rate, 0.25–40 Hz, exponential. Free-running (synth engines get no tempo). Does nothing with Mod at 0. |
| *Filter* (alt on Drive) | `1x`…`32x`…`960x`, `open` | **Projects saved before Build 8.4 load inverted (an old 0, open, now loads closed).** 0–100, default 100 = open (out of circuit). A 24 dB/octave low-pass on the tonal wave alone, after Drive; the noise is never filtered. Cutoff = 2^(10 × knob) × the note: 1× at 0, 32× at 50, ~1000× just below 100. |

Filter in detail. The cutoff follows the note, so the fundamental loses the same on every key and
a fixed make-up holds the sub's level; a sine passes unchanged. For a 55 Hz note it is about
1.8 kHz at 50 %, 440 Hz at 30 % and 55 Hz at 0. At 0 a saw's 2nd harmonic is −6 → −22 dB and a
square's 3rd −9.5 → −38 dB; a fully driven saw's 2nd and 3rd fall to −31 and −39 dB. Leaving 100
makes no step. The noise (the white source, Tone, Floor, Buzz and the gate) is the same samples at
every setting, and the modulator reads the unfiltered wave, so a square chops the noise as hard at
0 as at 100. Its top quarter does little on most notes (the cutoff is above the band); see
[fit #5](../finish/fit/viper.md). History: #2715 filtered the oscillator before Drive with 0 open;
#2725 moved it after the mix, where it darkened the noise too; #2730 (Build 8.4) put it on the
tonal wave alone and turned it around (100 = open).

After the mix there is a soft ceiling, linear up to half the output and a knee above. The clean sub
(Wave sine, no Buzz, Floor or Drive) sits below the knee and stays a pure sine: 2nd and 3rd
harmonics below −89 dB.

| Preset | Wave · Buzz · Mod · Drive | Tone · Floor · Rate · Filter | For |
| --- | --- | --- | --- |
| **Viper Sub** (default) | sine · 60% · wave · 30% | hi62 · 0% · 3.2hz · open | The video's patch: a sine sub with wave-gated noise and a little drive |
| **Buzz Saw** | saw · 80% · wave · 40% | hi113 · 8% · 3.2hz · 32x | A saw edge with fizz; the cutoff only shaves the grit Drive adds |
| **Square Fizz** | sqr · 70% · wave · 20% | hi267 · 4% · 3.2hz · 8x | A hollow, woody square sub under untouched fizz (the brightest) |
| **Chop LFO** | sine · 100% · lfo · 40% | hi62 · 0% · 5.8hz · open | Noise chopped by the LFO at about 6 Hz |
| **Dark Rumble** | tri · 50% · 30% · 60% | lo2k · 15% · 1.2hz · 2x | A dark, driven near-sine rumble under low-passed, LFO-moved noise |
| **Clean Sub** | sine · 0% · wave · 15% | white · 0% · 3.2hz · open | A clean sub with a touch of drive, no noise |

## The screen

**Shard storm**, Will's pick from the black-and-white Kaleido studies (#2731), implemented in
#2732. Twelve single kite facets taper towards an arrow head; every third facet is filled.
Three mirrored pairs of noise shards per station open into a fan. The palette is four neutral
greys (`#5C5C5C`, `#8C8C8C`, `#C2C2C2`, `#F4F4F4`; no hue) with four stroke-weight banks, with no
green or orange. This replaces the nested facets, rotating cores and tail tip, rather than layering
new art over them. Reviewed and polished in #2733 (below).

- **Wave** sets the travelling swell along the facets. **Drive** squares that swell and thickens
  all strokes and shards in four banks: 1.0, 2.0, 3.2, 4.6 px at authored scale. Facets also
  fatten up to 20 %. Their instantaneous size still follows the driven wave, so a facet on the
  negative half-cycle can shrink as Drive squares it; the stroke weight always increases.
- **Filter** acts on the body only. Closing it from 100 to 0 rounds the facets' swell toward the
  sine and dims the facets by up to four greys, in proportion to how bright the wave is
  (`shape + drive²`: a saw or square dims fully, a clean sine not at all, matching the sound). The
  dimming follows the wave's heard brightness loss through the same filter (`kFilterTame`, #2745:
  a 128-harmonic saw's mean log-harmonic), so it moves from 0 up to about 75 % and is still above
  it, like the audio; the rounding follows the 5th harmonic's loss (`kFilterSmooth`). The
  head keeps its greys.
  Noise follows the raw wave, independent of Filter. Shards remain outside the facet edge, so they move with that edge but
  their additional reach, ring count, rotation, grain and shade never depend on Filter.
- **Buzz**, **Mod** and **Floor** set the noise level as `clamp(Floor² + Buzz × modulator, 0, 1)`.
  The modulator crosses from the raw wave to the sine LFO. Rings open at 3 %, 30 % and 60 %;
  each reaches further and fans wider. The head carries the same three-ring crown.
- **Tone** changes coarse grey shards to fine white ones. Texture is deterministic, reseeded
  every 33 ms. The outer ring shares the middle ring's sparkle to reduce calculation.
- **Rate** controls the LFO with Mod up. Between about 9 and 21 Hz the screen blends to its
  average noise level rather than showing an aliased slow beat. Rate correctly does nothing
  with Mod at zero. Filter correctly does nothing to a clean sine; its upper range is almost
  open, so the sweep's 50/75/100 % images can be very close.
- **Notes** light the ribbon from head to tail and pop the head on a 60 rad/s, 0.55-damped
  spring. It lands in about two frames, undershoots by less than a pixel, then settles. A flare
  lasts 260 ms. Held notes brighten and speed the ribbon, with more brightness for chords and
  faster travel at higher notes. Release dims and slows it. Reduced motion freezes travel,
  sparkle, pop and flare while preserving the controls' pose.

There are 93 fixed closed artwork nodes, no mutable paths, no text nodes, 16 palette entries
and 36 bytes of display state. Points are at least 1 px apart; SVG point merging cannot affect
this screen. The display follows note gates rather than audio, so bend, glide and the amplitude
envelope are not represented. Headers (#2745): 585 strings over the header sweep, widest 53.7 px
of 54 (`white`).

### Review and polish (#2733)

A fresh-eyes review at device size, stills and motion, found three things and fixed them:

- **Filter was nearly invisible.** Closing it on Buzz Saw changed 0.3 % of the screen (swell
  rounding only), so the control read as broken. It now also dims the facets (the tonal body) by
  up to four greys, scaled by the wave's brightness. The shards keep every grey, so a closed Filter
  shows a calm grey body under bright white noise, which is what you hear. Nodes 0–77 are
  untouched by Filter (existing test), and two new checks hold: a saw or square, clean or driven,
  loses at least six greys over its twelve facets at Filter 0 while the head keeps its greys; a
  clean sine's facets keep theirs.
- **The solid facets never drew.** The spec and #2731's previews fill every third facet, and
  `display.cpp` asked for it, but the facet artwork was authored with `fill="none"`. The device
  (`screen.hpp` `paint`) and the host renderer only recolour a fill the artwork already has, so they
  drew hollow. Facets 80, 83, 86 and 89 are now authored filled.
- **A faint hue.** The greys were warm (`#F4F4EF`); they are now neutral, matching the stock
  headers and Hoover.

Frames at Filter 100 are byte-identical to #2732's (`kBuild85Screen` is unchanged); only poses with
Filter below 100 differ, plus the artwork's fill and palette. Display cost: perf-deep peak/mean
11,624 / 10,141 cycles (#2732: 11,596 / 10,110). Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2733/`.

### Verification and handoff (#2732)

Base `e54bac6` already includes filter node `b57d838` (Build 8.4) and the picked design spec.
No audio code, existing audio table value, controls, preset, identity or other machine changed.
SDK used read-only: `/path/to/open-xy`, commit `2f8877a`.
Nothing was published or installed. #2733 reviews this branch and publishes Build 8.5.

The literal spec initially cost 37,990 display cycles. Its prescribed outer-ring hash reuse plus
an exact first-quadrant sine lookup reduced the perf-deep peak to **11,596** and mean to **10,110**,
versus **25,284 / 19,939** before (54.1 % / 49.3 % lower). The lookup is tested against all 901
SDK rotation angles; it changes no geometry. The expanded contextual sweeps reach 12,453 cycles,
still below the old perf-deep peak. These are ideal-memory Blackfin ISS measurements, not device
CPU measurements.

One inherited/spec mismatch was corrected: the old loop fed the Filter-rounded `w` into the
noise gate and high-rate average despite its comments. Both now use `raw`, matching the engine
and the spec's noise-independence requirement. The 4.6 px stroke passed, so no reduction to 3.8
was needed. The float preview retains its original floating-point drawing/model approximations;
integer device frames are the verified output.

All 87 non-display perf-deep cases retain their Build 8.4 fingerprints and timings. Only the 12
existing display cases were re-recorded: each draws the replacement nodes and palette; note
streams also exercise the spring, and Filter sweeps exercise the corrected raw-wave gate. There
are no added or removed corpus cases. Peak / mean cycles by display stream:

| Stream | Build 8.4 | Shard storm |
| --- | ---: | ---: |
| `idle` | 20,534 / 20,228 | 10,174 / 10,137 |
| `default` | 20,853 / 20,179 | 10,351 / 10,219 |
| `stress` | 24,939 / 19,032 | 10,412 / 9,735 |
| `sweep` | 24,947 / 20,358 | 11,488 / 10,243 |
| `presets-alternates` | 25,284 / 19,371 | 11,596 / 10,068 |
| `chord8-ramps` | 24,678 / 20,515 | 11,195 / 10,131 |
| `high-notes` | 24,404 / 19,639 | 10,348 / 9,817 |
| `extremes` | 23,620 / 19,131 | 11,521 / 10,610 |
| `reduced` | 24,457 / 20,779 | 10,103 / 9,767 |
| `retrigger` | 20,834 / 20,313 | 10,327 / 10,208 |
| `dropped-frames` | 24,966 / 18,965 | 10,416 / 9,737 |
| `track-change` | 20,902 / 20,467 | 10,337 / 10,215 |

`--update` also records the changed display hotspot, module text size, source revision and run
time metadata. Voice paths, fingerprints and hotspots are unchanged. Perf harness text is 7,364
bytes (was 8,808). The SDK native compile allocates 54,652 bytes total (53.4 KiB), including
22,424 bytes for Viper (16,608 initialized + 5,816 state) and the SDK. The padded development
`module.bin` is 2,088,960 bytes; that is the reserved container, not Viper's occupied size.

Evidence is under `/Volumes/2TB_WD/OPXY-SDK/private/work/2732/`:

- `test-final.log`: `bin/sdk test --machine machines/viper` passed, including audio digests,
  all 3^8 control combinations, headers, bounds, Drive weights, raw-wave gate, all ring thresholds,
  Filter independence, Tone, pop and reduced motion. The SDK's host CPU estimate is not the
  measured ISS result; audio cost is unchanged from Build 8.4.
- `perf-update.log`, `perf-check.log`, `perf-final.json`: update then check, 99/99 fingerprints
  pass. `xyemu.log`: eight voices × 100 blocks native/host sample-identical.
- `frames.log`, `evidence/evidence.json`, `clip-final.log`: native/host frame bytes identical for
  the default timeline (210), three control sweep contexts (5,880), 12 states/presets (533),
  and the 60 fps movie (600). Zero invalid frames.
- `stock-report.json`: 580 cases / 4,060 frames through `tools/screens/stock-paths.py` and the
  stock rasterizer. Includes the original 576 plus full-noise, full-Drive eight-note chords at
  both Tone ends. Peak 5,708,285 of 6,660,000 cycles. No block/join limit failures.
- `evidence/evidence.json`: all 372 chosen sweep/state poses also pass stock rasterization,
  peak 4,958,427 cycles. These totals include polygon preparation, fill/stroke and blits;
  SVG parsing, cache lifetime, OS scheduling and the header renderer are not measured.
- `sweep/`, `sweep-saw/`, `sweep-lfo/`: all eight controls at 0/25/50/75/100 % in idle, attack
  and held poses. Flat Rate at Mod 0 and Filter on sine are intentional. Mod and Floor can
  saturate or shut the gate at sampled phases; Rate changes time rather than monotonic ink.
  Read those sheets with the motion clip. Filter's upper range is almost fully open.
- `evidence/before-after.png`, `evidence/states.png`: same-clock comparison and state sheets.
  `viper-shard-storm-60fps.mp4`: 10 seconds, all six presets then Drive rising through its banks.
  `compile/compile-report.json`: engine 49, page identity unchanged, memory report above.

Reproduce from the task worktree (set `OPEN_XY_SDK` as above, use the shared SDK venv Python,
and keep `SCREENS_WORK` and every output under private work):

```sh
python3 tools/viper/panel.py
python3 tools/viper/tables.py
python3 tools/viper/bw/panel.py --check
python3 tools/viper/thumbnail.py
bin/sdk test --machine machines/viper
bin/xyemu compare machines/viper --poly 8 --blocks 100 --out "$E/xyemu"
bin/perf-deep --update viper
bin/perf-deep --check viper
python3 tools/viper/renderer-stress.py --out "$E/stock-report.json"
python3 tools/viper/evidence.py --out "$E/evidence" --before /path/to/xyboy-prev/machines/viper
python3 tools/screens/headers.py viper
python3 tools/screens/screens.py sweep machines/viper --out "$E/sweep"
python3 tools/screens/screens.py sweep machines/viper --preset 'Buzz Saw' --out "$E/sweep-saw"
python3 tools/screens/screens.py sweep machines/viper --preset 'Chop LFO' --out "$E/sweep-lfo"
python3 tools/screens/screens.py frames machines/viper --native --timeline "$E/clip.timeline" --out "$E/clip-final"
bin/sdk compile --machine machines/viper --out "$E/compile"
```

The panel wrapper forwards to `tools/viper/bw/panel.py`; the old green generator is gone.
`tools/viper/tables.py` imports the pop/fan generators from `bw/tables.py` and regenerates all
shared tables without changing any audio entries. `thumbnail.py` samples a real display frame.

## Fit and finish (#2745)

Lane L5 against the [sound](../finish/sound/viper.md) and [fit](../finish/fit/viper.md) punch lists.

- **CPU** (bit-exact): the output ceiling is branch-free (`dsp::min/max/mul32`), and the display's
  divisions by constants are exact reciprocal multiplies. Voice peak 15,282 → 12,733 cycles
  (12,830 before the sound fixes); display peak 11,376 → 9,822 (9,398 before the header fixes).
- **DC**: Drive's DC blocker rounded down every sample, which the blocker's gain turned into a
  −35.7 to −41.8 dBFS offset on every driven note (it was not the noise gate). Its state keeps 12
  fraction bits now: worst DC −65 dBFS.
- **Retrigger**: `start()` keeps a sounding voice's phase (a mono line no longer restarts the sub
  mid-cycle); `destroy()` and `initialize()` still start a new voice at zero. A steal still cuts
  the old note: the machine cannot tell a steal from a note end, so a fade belongs to the SDK's
  voice adapter.
- **Aliasing**: above C5 the saw/square step correction widens to two samples a side (the
  integrated cubic B-spline, crossfaded in from C5 to C6), and Drive eases off as (C5 / f)². Up to
  C5 nothing changed. Tonal aliasing at C6 / C7: Buzz Saw −34.7 / −30.3 → −51.1 / −53.1 dB.
- **Headers**: Filter `open`/`NNx`, Tone `lo`/`white`/`hi` + Hz, Buzz/Drive/Floor/Mod `NN%`, Rate
  `.25hz` at 0 (was `0.2hz`).
- **Screen**: Filter's dimming follows the brightness loss (above).

## Checks

`bin/sdk test --machine machines/viper` runs `tests/sound.cpp`. It checks that every corner is
bounded and sounding from 27.5 Hz to 3.5 kHz, and that the clean sub is clean. With the wave as
modulator, the noise must sit in the wave's upper half (over 50× the energy of the lower half), for
sine and square. Floor must be steady alone and fill the gaps with Buzz. The LFO must throb at Rate
whatever the note (2, 4 and 9 Hz). Drive must add the 2nd and 3rd harmonics. Tone must darken.
Filter (task 2730): at 100 the audio must match a golden over `tests/compat.h`'s corpus
(Build 8.3's with its Filter at 0, re-recorded in #2745 only for the DC blocker, the retrigger
phase and the band-limiting above C5) (every other control at 0, 50 % and 100 % on five
notes, 300 seeded settings with glide and retriggers, and the screen through attack, retrigger,
chord and release). Coming down from 100 the harmonics must fall steadily, the same on every key
from 27.5 to 440 Hz. At 0 a saw's 2nd harmonic must be below −20 dB and a square's 3rd below −35 dB,
with the fundamental's level held. A sine must pass at its level and stay clean, and a fully
driven saw must be tamed. The noise must be identical samples at every Filter value: the voice
minus its sub alone, wherever the output is below the ceiling's knee, over six noisy settings,
three notes and four Filter values. A square must still chop the noise hard at 0. Leaving 100 must
change next to nothing (−47 dB at 27.5 Hz, below −76 dB from 55 Hz), with no kink along the
knob, and a live 100 → 0 → 100 sweep must never jump further than the open saw itself does.
The saw must be band-limited. Screen frames
must be valid and the headers must read correctly. Every control at 0, 50 % and 100 % in every
combination (3^8), through attack, retrigger, an eight-note chord and release, must give valid
frames on screen, with the head furthest right, largest and brightest. The screen golden is intentionally replaced for Shard storm (#2732). `bin/xyemu play` / `compare` gives bit-identical
native and host output.
