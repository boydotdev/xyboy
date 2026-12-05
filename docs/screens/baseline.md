# Round 3 baseline: Build 2 screens and mappings

Task 2653, 26 October 2026, xyboy `task/2651` (`d30229b`) with SDK `task/2634` (`2ee44bc`).
Produced with the [screen tools](tools.md):

```sh
OPEN_XY_SDK=… "$PY" tools/screens/screens.py all --out "$OPXY_PRIVATE/work/2653/baseline" --reports docs/screens/audit
```

The full per-machine reports are in [audit/](audit/) (`wavestack.md`, `maul.md`, …). Sweep sheets,
`audit.json`, `presets.png` and the default-timeline GIF/contact sheet are in the private work
directory (`work/2653/baseline/<id>/`). The five Build 2 sweep sheets are posted in task 2653's thread.
Everything below the tables is a finding with a concrete fix, listed by the task that owns it. The
audit's flags are questions, not verdicts; the notes here say which are real.

## Facts every task can rely on

- **Frame cadence 60.06 Hz, `elapsed = 17`.** Stock 1.2.0 draws one GUI frame per tearing-effect
  pulse of its ST7796S panel, which runs at the controller default (no `B1h`/`B5h` writes). The
  timeline uses this; evidence and addresses are in [tools.md](tools.md#the-devices-frame-cadence-6006-hz).
- **`reduced_motion` is always 0 on the device** (stock 1.2.0 via `screen_drawing.hpp`). It still
  matters in the browser, so keep a truthful still pose, but the device never shows it.
- **Native frames are bit-identical to the host build** for all seven machines over both timelines
  (210 + 240 frames each), including displays reading the SDK's 16-bit `draw::sine` (Rupture). The
  "16-bit tables draw as zero" note in `docs/emulator.md` was stale and is corrected.
- **No invalid frames, no path-key warnings** on any machine.
- **Compatibility self-check:** every machine renders bit-identically to `task/2651` (defaults, every
  preset, each parameter at 0 and 1). Machine tasks re-run `audit --against task/2651`.
- **SDK plumbing checks out.** Enum boundaries the voices switch at equal the SDK's
  `floor((word >> 16) × n / 32768)` on every machine (Patchboy's router-only enums aside). Headers follow
  `input.shown` for every alternate, and LFO destinations list every declared parameter in order with
  its own label and owning encoder. **No SDK-level mapping bug found**, so there is no open-xy branch for this task.
  One SDK *gap* (not a bug): display formats have no `hertz`, `decibels` or plain count, so the
  builder's text cannot match device headers such as "2.6hz", "12db" or "x3" (see *Builder text* below).

## Display cost (Blackfin ISS, ideal memory)

Cycles of `display()` per frame. "Stress" ramps all four primaries, holds an eight-note chord, shows
every alternate in turn and changes track. One 60.06 Hz frame on the 400 MHz GUI core is 6.66 M cycles.

| Machine | Default max (mean) | Stress max (mean) | Worst, % of a frame |
|---|---:|---:|---:|
| Wavestack | 98,154 (98,146) | 131,547 (112,246) | 1.98 % |
| Maul | 62,039 (61,854) | 61,968 (61,639) | 0.93 % |
| Rupture | 50,824 (42,925) | 52,672 (44,790) | 0.79 % |
| Hoover | 72,775 (67,085) | 74,347 (65,887) | 1.12 % |
| Reese | 69,542 (69,339) | 89,390 (76,281) | 1.34 % |
| 808lab (reference) | 135,326 (12,276) | 182,057 (137,650) | 2.73 % |
| Patchboy (reference) | 167,589 (164,151) | 253,485 (176,484) | 3.81 % |

Budget room is large: the GUI runs on the other BF707 from audio, so display cost never takes audio
cycles. It competes only with stock's own GUI work. A new screen at 2–3× today's cost is still far
below a frame. Record the number; don't spend design on it.

## Shared patterns (fix once, in the family that owns it)

- **Builder text vs device header.** `definition.json` mappings drive the builder's text and the
  stock fallback; the voices never read them. Three kinds of mismatch recur:
  1. *Wrong unit convention.* SDK `duration` values are milliseconds (core fm2op: 20–4000), but
     Maul Motion (0.04–2) and Rupture Strike (0.02–1.2) declare seconds, so the builder shows
     "0 ms"–"2 ms". **Fix:** `minimum`/`maximum` in ms (40/2000, 20/1200). Same curve, no audio change.
  2. *`percent` shows the knob, not the value.* Maul/Rupture Sub map 0–0.6 and the device shows
     "30" while the builder shows "50.0". **Fix:** the header shows the knob percent (as the builder),
     or a real unit (Sub level in dB). Pick one and use it on both machines.
  3. *No display kind exists* for Hz (Reese Beat, Wavestack Rate), dB (Maul Crush, Rupture Heat,
     shown by the builder as "12.0:1") or counts (Reese Stack, Wavestack Unison/Position). **Fix:**
     keep the mapping numbers physical (so the audit's header check stays meaningful) and leave the
     builder text to an SDK follow-up that adds `hertz`/`decibels` formats. Not round-3 machine work.
- **Headers over 5 characters:** "1998ms" (Maul Motion max), "1198ms" (Rupture Strike max),
  "eh-yea" (Jaw), "double" (Maul Shape, Rupture Pattern), "ratchet". **Fix:** "2.0s"/"1.2s" from 1000 ms
  (the `along()` table also rounds 2000 → 1998), and 4–5 letter words ("eh-ye", "dbl", "ratch").
- **Headers without units** (rule 7): Hoover Morph/Stack/Ensemble ("62"), Dive ("-24" is semitones),
  Rupture Metal/Tear ("65"), Reese Sub/Grit, Wavestack Depth ("-100"). **Fix:** a unit or a "%".
- **Dirt stage (`dirt.h`, identical in Hoover and Reese; Hoover owns it, Reese copies):**
  - *Squash is dead for the first half.* Its threshold falls from the stage's full scale (1.0)
    towards 0.12 (`32768 − squash × 0.88`), but the voices sit around 0.5 of that scale (the make-up
    reference), so nothing happens until the threshold passes 0.5 at ≈ 57 % (Hoover: dead 0–44 %,
    Reese 0–38 % at the defaults). The make-up gain also only starts there. The ratio steps up by
    one at `squash > 65000`, a 2.3–2.6 dB jump in the last 6 %. **Fix:** start the threshold at
    the voices' level and keep the end point, `16384 − (squash × 12451 >> 16)` (0.5 → 0.12), and
    make the ratio continuous, `1 + (squash × 10 >> 16)`. This changes audio for projects saved
    with Squash > 0; at 0 the stage is bypassed and stays bit-identical.
  - *Drive jumps on* (Hoover: a 4.3 dB step from 0 to 6 %). Bias and lift do scale from 0, but any
    nonzero Drive switches in the soft clipper at ×1 push (not transparent at the voices' level),
    the 20 Hz DC blocker and the block-wise level match all at once. **Fix:** crossfade dry → driven
    over the first ~10 % of the knob (`mix = min(1, drive / 6554)`), so 0+ equals off.
  - *Noise is silent for its first 12–19 %.* **Fix:** a curve that is audible from the first
    detent (for example linear in dB from −40 dB).
  - On screen the dirt is nearly invisible: Reese Noise/Squash/Drive change 0.4–0.8 % of the
    picture over their whole travel, Hoover Drive 0.4–0.6 %. Rule 8 wants one shared, visible
    vocabulary: Hoover defines it, Reese reuses it.

## Wavestack (task 2654)

Mapping:
- **Rate caption is off from the voice.** The caption interpolates `kCentiHz` with a truncating
  `>> 4`. It shows "4.3hz" where the voice runs 4.47 Hz (75 %), "19hz" at 20 Hz, and "0.0hz" at
  0.05 Hz. **Fix:** interpolate the caption from the same `kStep` the voice uses (or full-precision
  `part × diff >> 12` on `kCentiHz`), round to nearest, and show two significant digits below 1 Hz (".05hz").
- Depth shows "-100" where the builder shows "-100%". **Fix:** "-100%" (5 characters).
- Table, Position and Unison headers are names, frame numbers and "x1–x4", while the definition
  says linear 0–1 percent. The words are the right units; leave the definition (user tables change
  the count). Table's 50–56 % "dead zone" is two positions on the same table: expected.
- The filter-LFO alternates (Mode/Rate/Depth/Start) are silent at the defaults because Depth
  defaults to its centre (no filter). That's by design; the audit measures them under *Wah Pad*,
  where they all work and Mode's boundaries match the definition.

Screen (Build 2 sweep):
- **Start has no visible effect anywhere** (0.00 % even under Wah Pad). It sets where each note's
  LFO starts, so show it on the note (the lid's starting height).
- Unison: the whole travel changes 0.9–1.1 % of the picture, Wavestack's weakest primary.
- Mode/Rate/Depth only show once Depth is off-centre (1.2–1.7 %). Rule 2: the lid/horizon should
  show its rate and depth even at zero depth (as a still, disengaged lid).
- Table and Position are strong (4–5 %) but their ink reverses (normal for different tables);
  Warp is strong and clean.

## Maul (task 2655)

Mapping:
- Motion: definition in seconds → milliseconds (shared pattern 1); "1998ms" → "2.0s".
- Crush: header "12db" against display `ratio` (builder "12.0:1"). Keep the header; the builder
  waits for an SDK `decibels` format.
- Sub: header "30" (0–60) against builder "50.0" (shared pattern 2).
- Jaw: vowel words are the honest unit; shorten "eh-yea" to 5 characters.
- Shape: "double" is 6 characters.
- Audio: every control is audible and smooth (no dead zones). Bite's brightness dips mid-travel
  (604 Hz at 0 → 315 Hz at 40 % → 746 Hz at 100 %; the folded PM index), and Crush's brightness
  rises and falls as the fold wraps. Both are the instrument; judge them by ear, not as bugs.

Screen:
- **Jaw is invisible at rest and when held** (0.00 %). The vowel shows only during the note's
  contour (2.1 % at attack). Jaw is a main knob: the resting mouth must already be the vowel.
- **Motion is invisible at idle** and its held pose shows no change below 50 % (the contour has
  finished). Draw the chew timing even without a note (e.g. the jaw's travel arc or a time mark).
- Shape: punch/yowl/double look identical outside the attack.
- Sub: all of its change is in the first quarter (the line appears; then 0.2 % per step). Make
  the line's weight follow the whole travel.
- Bite's ink reverses between 75 and 100 %.

## Rupture (task 2657, after Maul)

Mapping:
- Strike: seconds → ms (shared pattern 1); "1198ms" → "1.2s".
- Heat: "12db" vs builder "12.0:1" (as Maul Crush). Sub: as Maul.
- Pattern: "double", "ratchet" over 5 characters ("dbl", "ratch").
- Tear: the second-averaged spectrum alternates step to step (low-band share 0.23 ↔ 0.62): the
  comb's teeth move on and off the harmonics as Tear lifts the strike. Each step is an even ~1 dB
  change, so it may sound right; listen across the travel, and if it alternates hollow/full,
  smooth the delay's dependence on Tear.

Screen:
- **Heat is never read by `display.cpp`** (no `slots[3]`): a main knob with no picture at all.
  It owns the glow (orange = heat on all four dirt machines).
- **Tear shows only during a strike** (1.0 % at attack, 0.00 % idle/held). Cracks should stay
  visible at rest, in proportion to Tear.
- Strike is invisible at idle and its first quarter shows nothing even at attack.
- Pattern: slam and double look the same between strikes.
- Metal (5 %), Hollow, Body and Sub respond cleanly.

## Hoover (task 2656)

Mapping:
- **Dive's definition is not what the voice does.** It declares linear −1…1 `bipolar` (builder
  "−100%"). The voice and header use semitones on a curved table (`kDiveDepth`: ¼ semitone to 24 st)
  with a ±2 % dead centre. **Fix:** an `anchors` mapping that reproduces `kDiveDepth` on both sides
  (−24 … −0.25, 0, +0.25 … +24), display `semitones`, and header "−24st". No audio change.
- Morph/Stack/Ensemble headers are bare numbers: add units.
- Dirt (owner of `dirt.h`): fix Squash's dead first half and top jump, Drive's turn-on jump and
  Noise's silent start (shared patterns). Hoover's Squash is dead 0–44 % at the defaults.
- Morph's brightness is not monotonic (saw → square → narrow pulse); that is the waveform, not a bug.

Screen:
- **Ensemble barely shows** (0.2–0.3 % over the whole travel).
- Dive is invisible at idle, and 25–75 % look the same even on a note (the ±2 % dead centre plus
  ¼-semitone dives are too small to draw). Give small dives a visible minimum.
- Drive 0.4–0.6 %, Squash 0.4 % at idle. The dirt vocabulary needs to read.

## Reese (task 2658, after Hoover)

Mapping:
- **Stack has flat plateaus**: dead zones at 0–6 %, 44–56 % and 94–100 % where a whole number of saws
  is reached (the header names them "2 saw", "3 saw"; "2>3" between). **Fix:** spread the crossfades
  over the whole travel (no plateaus), or make Stack an honest enum.
- Beat "0.1hz" vs builder "0.0" (shared pattern 3).
- Dirt: copy Hoover's fixed `dirt.h` (Squash dead 0–38 %, top jump; Noise silent to 19 %).

Screen:
- **Drift is never read by `display.cpp`** (no `slots[4]`): no picture at all. It owns the wobble.
- Drive is a single palette flip at 50 % (0.6–0.8 % total). Noise and Squash change 0.4–0.6 %.
- Beat's ink dips at 75 % (moiré aliasing at that beat). Check that the moiré speed reads as
  monotonic at the device's 60 Hz.

## Reference machines (no round-3 owner; for integration)

- **808lab:** sets no header text, so stock shows "56.4"-style percentages for Length, Harmonics,
  Drive and Ring. Ring is a 0–25 % wet fade, then five ratio bands: 12–21 dB jumps at band edges
  and dead within bands, while the definition says linear. **Fix:** headers with units, and Ring as
  an enum or with crossfaded bands. Display has the largest spikes (12 k typical, 182 k on a chord).
- **Patchboy:** Lead and Out are router parameters, silent in the audition voice. That's expected;
  router tests cover them. Strum's header is ms ("23ms") against a percent definition. Abbreviated
  headers ("sprd", "hmin", "b+c") are fine against the long labels. Identical audition neighbours
  (Key E = F = G♭, Scale minor = dorian, Split "bass chord" = "bass chord top") come from auditioning
  one note whose triad is the same in those keys/modes. Not a bug. Highest display cost (253 k).

## Presets

All presets carry every parameter and land where their names point as far as headers and
measures show: Wavestack *Super Saw* x4, *Bit Crush* on Bits, *Wah Pad* with the filter LFO on;
Maul *Double Bite* on Shape double; Hoover *Rising* scooping up (−13 st) and *Pad* without dive; Reese
*Techno* at a slow 0.4 Hz beat and *Neuro* 5 saws at 4.6 Hz. Judging by ear belongs to integration.

## Tooling fixed in this task

- `bin/cycles` now calls `display_reset` before its first frame, as the device does at screen init,
  and draws `screen.png` with `tools/screens` (the old `tools/xyemu/screen.py` is removed).
- `docs/emulator.md`: the stale 16-bit-table gap note is replaced.
