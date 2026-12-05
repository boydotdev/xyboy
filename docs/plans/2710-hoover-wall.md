# Hoover wall, Build 8: the massif (task 2711 design → 2712 implement → 2713 publish)

> **Superseded.** This massif spec was not built. During #2712 Will picked study **09 Raked map**
> instead; it shipped in Build 8 (#2713). The current screen and its numbers are in
> [docs/machines/hoover.md](../machines/hoover.md). `tools/hoover/wallmock.py` is this spec's
> throwaway prototype, kept for the record only.

Will (#2710): "Let's fix the art. It's not great. Find a really efficient way to represent the same
type of wall of sound idea." This is the implementation spec for the chosen design. It is written so
that #2712 can build it **from this file alone**. The reference prototype is
`tools/hoover/wallmock.py` (floats, concept `massif`). When this text and the prototype disagree,
this text wins; tell #2713 in your handoff.

Scope: display only. Hoover's DSP and audio stay sample-identical (`bin/perf-deep --check hoover`
voice fingerprints unchanged). Its controls, presets, parameter indices, engine 41 / page 89, the
headers (`percent`, `semitones` in `display.cpp`) and every other machine stay as they are. Start
from xyboy `task/2711` (this commit), which branches from `task/2709` `7f0d32c`.

## 1. Why the massif (the design decision)

Build 7's wall is 224 thin stroked segments that all move every frame. On screen it reads as
scattered dashes. Its `display()` peaks at 60,039 ISS cycles. Task 2711 measured its stock-renderer
cost for the first time: the stock 1.2.0 tessellator in the Blackfin ISS, `tools/screens/stock-paths.mjs`.
Each frame costs **5.5–7.7 M cycles** (held Mentasm 5.46 M, Pad chord 5.66 M, dry saw on C1 7.38 M,
all-dirt chord 7.75 M). A GUI frame at 60.06 Hz on the 400 MHz core is 6.66 M cycles, so the heavy
poses are already over budget, if the compositor redraws the scene every frame.

Four concepts were mocked at device size with the real voice tables:

| Concept | What it is | Stock renderer (cycles a frame) | Verdict |
|---|---|---|---|
| A ridge waterfall | 4 filled 64-point ridges, 256 px each, oblique depth | 4.1–6.1 M (fill only; 12–19 M stroked) | Busy saw blades; the back slabs read as grey blocks; as costly as Build 7 |
| B moiré curtain | 3–4 static dense gratings, drift = beating | **fails**: stock "too many blocks 128 >= 128" | Reads as a fence; Morph has no honest place; Reese's idea |
| C column wall | 32 static filled columns | 5.3–7.3 M | Very solid, but 32 tall polygons cost the most; no history |
| **D massif** | one full-width filled silhouette (2 half-paths) + a dark peak-hold echo (2 half-paths) | **1.37–1.88 M** at the four stills, **2.82 M** worst stress pose | **Pick** |

The cost model the probe revealed (`work/2711/concepts`, micro-benchmarks below) is the reason for
the pick. Stock fill and blit time is about **175 k cycles per large polygon plus about 1,000 cycles
per pixel of vertical edge**. Painted area is nearly free: a 448 × 150 rectangle costs 224 k. A
2 px stroke more than doubles a shape's cost. So the cheapest solid wall is **one wide filled shape
with a toothed top and no strokes**. Many tall shapes (columns, sticks) or deep teeth (the
waterfall) are what cost.

| Micro-benchmark (fill only unless noted) | draw cycles |
|---|---|
| 448 × 150 rectangle | 224 k |
| 224 px half, 16 teeth, 0 / 10 / 30 / 60 / 100 px deep | 175 k / 391 k / 674 k / 1.11 M / 1.70 M |
| 224 px half, 31 teeth, 30 px deep | 1.12 M |
| same 16 × 30 px half, stroked 2 px only / fill + stroke | 1.46 M / 2.13 M |

The massif reads as a wall at every state: a mass from edge to edge whose top is the spectrum.
The wall is idle at the −12 dB ghost, rises on a note, and the echo shows where it just was.

Evidence (outside the checkout): `~/Library/Application Support/OPXY-SDK/private/work/2711/concepts/`
- `comparison-sheet.png`: the four concepts × idle / held Mentasm / Pad chord / Warehouse
- `<concept>-stills.png`, `<concept>-motion.png`: Morph sweep, Ensemble sweep, attack (Dive +7st) and release
- `massif-motion.gif`, `massif-preview.gif`: the default timeline
- `probe.json`, `probe-summary.txt`: per-still renderer cycles; `../stress/stress-massif.json`

## 2. Frame, nodes, palette

```cpp
// display.h
using Frame = opxy::draw::Frame<4, 64, 34, 0, 7>;   // paths, points, nodes, texts, palette
```
`definition.json` `resources.display`: `paths 4, points 64, nodes 34, texts 0, palette 7`, and
`stateBytes` = `sizeof(DisplayState)` (the test prints it; update the JSON to match).

| Node | What | Paint |
|---|---|---|
| 0, 1 | **echo** left / right half (mutable paths 0, 1) | `fill_and_stroke`, palette 0 |
| 2, 3 | **wall** left / right half (mutable paths 2, 3) | `fill_and_stroke`, palette 1–4 (heat) |
| 4 … 23 | 20 **air streaks** (Noise) | `fill_and_stroke`, palette 5 or 6 |
| 24 | **lid** (Squash) | `fill_and_stroke`, palette 5 |
| 25 | **note caret** under the fundamental | `fill_and_stroke`, palette 6 |
| 26 | **dive chevron** where the next note's swoop starts | `fill_and_stroke`, palette 5 |
| 27 … 33 | 7 **chord dots** | `fill_and_stroke`, palette 6 |

Draw order is artwork document order: echo L, echo R, wall L, wall R, streaks, lid, caret,
chevron, dots. Hidden nodes use `hide()`.

Palette (`<p>_palette_i`, all **stroke-width 0**, stroke = fill, so nothing is ever stroked; no
`stroke-linejoin` needed). Check in the probe that width 0 means no stroke pass. If the device
SVG parser rejects width 0, use `0.01`.

| i | colour | use |
|---|---|---|
| 0 | `#363636` | echo |
| 1 | `#A6A6A6` | wall |
| 2 | `#8E3C14` | wall, heat 1 |
| 3 | `#C4561C` | wall, heat 2 |
| 4 | `#FF6A1F` | wall, heat 3 |
| 5 | `#8A8A8A` | structure: lid, chevron, dim air |
| 6 | `#F0F0F0` | note caret, chord dots, bright air |

At most four colours show at once: black, wall, echo, plus one of grey structure or orange. Orange
means heat only.

### Artwork (generated by `tools/hoover/panel.py`, which you rewrite)

- **Paths 0–3**: authored at rest as a closed outline of exactly 64 points, **every point ≥ 1 px
  from every other** (the #2700 point-merge trap), for example a flat 120 × 4 unit band:
  `M -60 30 L … Z` with 31 points along the top 4 units apart and 31 along the bottom, plus the
  2 ends. Use `transform` to hide (parked like Build 7). Fill/stroke as palette 0 (echo) or 1 (wall).
  Do not author open paths.
- **Streak**: `M -1 -6 L 1 -6 L 1 6 L -1 6 Z` (2 × 12 px, filled).
- **Lid**: `M -226 8 L -226 -1 L 226 -1 L 226 8 L 224 8 L 224 1 L -224 1 L -224 8 Z`: a 452 px bar,
  2 px thick, with 8 px clamp ends turned down.
- **Caret**: `M -4 2 L 0 -4 L 4 2 Z` (filled).
- **Chevron**: `M -4 3 L 0 -3 L 4 3 L 2.5 3 L 0 -0.5 L -2.5 3 Z` (a hollow caret drawn as one filled shape, no stroke).
- **Dot**: `M -1.5 -1.5 L 1.5 -1.5 L 1.5 1.5 L -1.5 1.5 Z`.

Delete the Build 7 segment nodes and `wall.h`'s segment tables (`kCos`, `kSin`, `kSecant`,
`kGlyph`, `kSegments`). Keep `kLog`, `kWarp`, `kInverse`, `kLogFraction` and `kTopIncrement`.

## 3. Geometry (screen pixels; Q10 in code)

- **Frequency axis**: Build 7's, unchanged. x of `u` half-fundamentals is
  `x(u) = A·log2(1 + u/4) + B`, with A = 448 / (log2 9 − log2 1.25) ≈ 157.30 and
  B = 16 − A·log2 1.25 ≈ −34.64. Line k (1..32, frequency k·f/2) at rest sits at x(k): 16 … 464.
  In code this is the existing `axis(octave)` over `kWarp`, called with `kLog[k] + shift` where
  shift is the swoop in octaves Q12 (`octaves(state.dive)`). Beyond the table, `axis()` returns
  −64 or 640 px; treat those as off the wall.
- **Height**: −40 dB (and quieter) is the **floor at y = 208**. Each dB is 150 / 40 = 3.75 px up, so
  0 dB is at y = 58, and heights clamp to 0 … 150 px (Drive's lift and loud chords flatten at the
  top). The wall body's bottom edge is **y = 211**.
- **Halves**: left covers x ∈ [16, 242], right covers [238, 464]. The 4 px overlap hides the seam
  (same fill, no stroke). Path node transforms: left (128, 146), right (352, 146), **scale 2.0**
  (`2 * unit`), no turn. A screen point (X, Y) is local ((X − node_x)/2, (Y − 146)/2), always
  inside ±64. The echo uses the same transforms.
- **Carets**: the note caret at (x(2·2^shift), 216), under the fundamental now. The chevron at
  (x(2·2^(start/12)), 215) when Dive ≠ 0, where `start` is the next note's swoop in semitones
  (`dive.direction * along(kDiveDepth, dive.amount)`, as Build 7). Hide either if it falls outside
  [18, 462]. Chord dots: dot i (0-based) at (caret_x + 9 + 6 i, 216) for i < min(7, held − 1),
  otherwise hidden.
- **Lid**: x = 240, y = 208 − lid_h − 3 (§5, Squash).

### The contour (each frame, for the wall; §6 for the echo)

Inputs: `h[k]` (0..150 px, k = 1..32) from §4–§5, `X[k] = x(k·2^shift)`, the valley notch depth
`notch` px (§5, Ensemble) and the hiss floor `fl[k]` px (§4).

1. **Present lines**: k with h[k] > 0. A line with no partial gets **no point**, so Stack 0 has 16
   teeth, not 32 deep notches.
2. Build one ordered list L of (x, height):
   - (x(0.5·2^shift), 0), a floor point just below the sub octave;
   - for each present line k in order: (X[k], h[k]). Then, if the next present line j exists and
     X[j] − X[k] ≥ **6 px**, add the valley ((X[k] + X[j])/2, max(min(h[k], h[j]) − notch, fl[k], fl[j], 0));
   - (x(34·2^shift), 0), a floor point above the top line.
3. `H(x)`: L interpolated linearly in x, 0 outside its first and last point.
4. For each half [a, b]: points = (a, BOTTOM), (a, 208 − H(a)), then every L entry with a < x < b
   as (x, 208 − height), then (b, 208 − H(b)), (b, BOTTOM). Pad the rest of the 64 points with points evenly spaced
   along the bottom edge from b back towards a (collinear; never duplicates). **Budget rule**: if a
   half would need more than 64 points, drop valley points from the highest x downwards until it
   fits. The prototype never needs more than 53 (scoop −24st); assert this in the tests.
5. Both halves evaluate the same H at the seam, so their tops meet exactly.

Lines with X outside [16, 464] simply fall outside both halves. When a scoop or dive moves them,
H at the edge interpolates from the lines just outside.

## 4. The spectrum (per line, every frame)

Reuse Build 7's `sample()` arithmetic (`display.cpp`) **for one row, all 32 lines, every frame**,
with these changes:
- **Drop** the pairwise beating (the `coherence`/`beat`/`cross` block), the `alone >> 2` 6 dB
  clamp, the ensemble comb (`h2`, `comb`) and the hiss speckle (`speckle` is 1.0, so drop
  `seed`).
- **Notch floor**: Morph's notch is held at no less than −15 dB: `notch[m] = max(…, 2914)` (Q14,
  0.178). Without it a square wave (Morph 100 % at the sweep's centre) carves every even line to
  the floor, which costs renderer time and reads as broken.
- **Chord energy**: add `10·log10(min(held, 8))` dB (Q8: a 9-entry table, 0 … 2312) to `offset_db`.
  The voices sum in power. Their pitches are unknown, so this is all a chord can honestly add to
  the spectrum (dots show the count).
- Keep everything else: the layer gains and `norm`, `scaled()` ceiling silencing, Nyquist break,
  `kReference`, `kSlope` (+5 dB an octave), the loudness + Squash `offset_db`, Drive's `tilt` /
  `tilt_share` lift and the `heat` level (lift ≥ 4/7/10 dB → 1/2/3).
- h[k] = clamp((db + 40 dB) × 3.75, 0, 150) px. In Q8 dB: `h = clamp((db + (40 << 8)) * 15 >> 10, 0, 150)` px.
- **Hiss floor** `fl[k]`: the hiss term alone (`floor * share`) through the same dB conversion,
  offsets and slope, → px. Lines below 450 Hz have 0.

## 5. Every control → one visible degree of freedom

| Control | Visible DOF | Formula (all from `shape.h` / `dirt.h` / `dirtview.h`) |
|---|---|---|
| **Morph** | the **tooth pattern and its motion**: saw = even teeth falling smoothly; towards pulse, alternate teeth dip (up to 15 dB) and the pattern slides at the PWM rate | §4's notch \|1 − blend·e^(i2πm·w)\|, blend = morph/2 Q15, w = `pwm_width(state.pwm, morph)`, state.pwm advanced by `per_unit(along(kPwmRate, morph))` |
| **Stack** | **tooth density**: 16 teeth at 0; the sub's teeth rise between them over the first third (32 teeth), then the octave (every 4th taller), then the fifth (every 3rd) | §4 layer levels `layer_level(stack, l)`, spacing `kEvery = {2,1,4,3}`; spread detune is no longer drawn (beating removed) |
| **Dive** | **horizontal travel**: on a note start every tooth jumps to where the swoop starts and slides home as the swoop falls; the chevron marks the next note's start at rest | `state.dive` falls by `swoop_fall` per 1,451 µs block (Build 7 code); shift = `octaves(state.dive)` into every X and the caret |
| **Ensemble** | **tooth sharpness**: dry = crisp 9 dB valleys; turning up blurs neighbours and fills the valleys until the top is a smooth ridge; the blur breathes at the chorus rate | S = `kSmear[17]` along the knob (wall.h, Q12, generated: S = ln(1 + Δ/0.002) / ln(1 + Δmax/0.002), Δ = 4·(kChorusDepth/256)·(kChorusRate·44100/2³²)/44100, the taps' pitch swing; 0 where kChorusWet = 0). Values at 0/25/50/55/75/85/100 %: 0, .172, .453, .513, .741, .849, 1. S_now = S·(0.8 + 0.2·\|2·tri − 1\|), tri = triangle of `state.chorus` (0..1). Blur: h'k = (1 − 0.6 S_now) hk + 0.3 S_now (hk−1 + hk+1), with the edge lines repeating themselves. notch = 9 dB·(1 − S_now) = 33.75·(1 − S_now) px |
| *Noise* | **air drawn in**: 4 → 20 streaks fall into the wall's top above the hiss band, faster while a note sounds (also lifts the hiss floor `fl`, mostly hidden) | dirtview's numbers: shown = 4 + noise·16/65536; flow += (2995931 + loud·1317)·elapsed (one pass 1.4 s at rest, 0.5 s held). Streak k: p = frac(flow/2³² + k·0.7071); size = (1 + noise/2 + loud/8)·4p(1−p) (Q10 scale, hide below 0.25); x = x0 + (460 − x0)·frac(k·0.618034), where x0 = max(16, x(450 Hz / (f/2) half-fundamentals)) with f the swooping note; y = (208 − h at the line nearest x) − 56 + 52p; palette 6 if (5k mod 8) < 1 + noise·4/65536, else 5. Hide all if x0 ≥ 460 |
| *Squash* | **a clamp lid** pressing the top: rests lower as the threshold falls, bites down on notes (spring), teeth above it are pressed by the ratio | lid_h = clamp((20·log10(thr) + 40)·3.75, 0, 150) − 4·bite px, thr = `squash_threshold(squash)`/16384, bite = `state.dirt.bite` (Q8 px → px); for h > lid_h: h = lid_h + (h − lid_h)·slope, slope = `kSquashSlope` Q12. Lid hidden at 0. The make-up/bite gain stays in §4's `offset_db` |
| *Drive* | **heat colour**: the wall turns dark → mid → bright orange as the clipper lifts the upper lines by 4/7/10 dB (more while loud); the tilt also raises the upper teeth | wall palette = 1 + heat (§4) |
| **Note on / hold** | the wall **rises** from the −12 dB ghost over about 60 ms (dirtview loudness), the swoop restarts | `state.dirt.loud` in `offset_db` (Build 7) |
| **Release** | the wall **sinks** over about 250 ms; the echo hangs above it and falls at 60 px/s | §6 |
| **Chords** | **dots** beside the caret, one per extra held note (up to 7), plus the summed energy | §3, §4 |
| **Reduced motion** | a **still**: PWM and chorus at their centres (`0x40000000`), no swoop, loudness and bite at their targets, echo = wall, streaks at flow 0 | `input.reduced_motion` |

Pitch is the highest held note, kept through release (Build 7's `state.note`). The axis is
relative to the note, as in Build 7.

## 6. State and motion

```cpp
struct DisplayState {
    opxy::i16 hold[32];      // the echo: each line's held height, Q4 px
    opxy::u32 pwm, chorus;   // the sweeps, as Build 7
    opxy::i32 dive, land, blocks, since;
    opxy::u32 serial, track, initialized, note;
    opxy::u32 flow;          // or reuse dirt.flow (dirtview::update advances it)
    opxy::u32 key;           // path key, never 0
    dirtview::State dirt;
};
```
- Keep Build 7's note, swoop, sweep and `dirtview::update` code as it is (§5 table). Drop
  `rows`, `newest`, `age`, `clock` and `seed`.
- **Echo**: hold[k] = max(h[k], hold[k] − 60 px/s × elapsed). In Q4 px with elapsed Q10:
  `hold - (60*16*elapsed >> 10)`. On reset or a track change, hold = 0. In reduced motion, hold = h.
  The echo contour uses §3 with hold instead of h, **no valley points**, and the same present rule.
- **Keys**: give all four paths a new key (`++key`, skipping 0) on every frame whose points changed.
  When nothing moved (reduced motion, identical inputs), keep the key so the device need not
  re-prepare.
- Remove all history and sampling code. Every frame works out the whole wall; nothing is spread
  over two frames.

## 7. Costs (targets for #2712, checked by #2713)

| Measure | Build 7 | Target | How |
|---|---|---|---|
| `display()` peak, ISS cycles | 60,039 | **≤ 35,000** (estimate ≈ 25–30 k: 32 lines without beating/comb ≈ 15 k, notches 2.5 k, two contours + echo ≈ 6 k, streaks ≈ 3 k) | `bin/perf-deep --check hoover`, then `--update` the display golden deliberately; `screens.py cycles` |
| `display()` mean | 35,578 | ≤ 25,000 | same |
| Stock renderer, the four stills | 5.46 M (Mentasm) | **≤ 2.0 M** draw cycles | `bin/check-stock-paths machines/hoover '<timeline>'` sum of fill + blit (prototype: 1.37–1.88 M) |
| Stock renderer, stress poses | 7.75 M | **≤ 3.0 M**, no block-limit failure | a `tools/hoover/renderer-stress.py` modelled on `tools/viper/renderer-stress.py`, over wallmock's `STRESS` cases plus parameter corners (prototype worst 2.82 M: dry saw, full Stack) |
| Nodes moving a frame | 228 | ≤ 34 (4 paths + ≤ 30 small) | |
| Module size | 48.8 KiB | ≤ 45 KiB (wall.h shrinks) | builder output |

If `display()` exceeds 35 k, first fall back to working out odd lines on odd frames and even lines
on even frames, holding the other half (contour every frame). Record which you did.

## 8. Tests (`machines/hoover/tests/hoover.cpp`; replace Build 7's screen checks, keep every sound check)

1. Every frame valid (`opxy::draw::valid`) at all 2⁷ knob corners × {idle, note 0.05 s, held 0.5 s,
   released 0.3 s, 8-note chord, reduced}, on notes C0, C2, C5, G9.
2. Each half uses ≤ 64 points before padding, and ≤ 56 at the corners (prototype max 53). Padding
   points sit on y = 211 with no two equal. All points lie within ±64 local.
3. Seam: left and right halves give the same top y at x = 240 (±1 Q10).
4. Stack: at morph 0, ensemble 0, held C2: Stack 0 → 16 local maxima in the wall's top (present
   lines), Stack 1 → 32 present lines; at Stack 0.5 the odd lines' heights are > 0 and below their
   even neighbours.
5. Morph (Stack 0, Ensemble 0, held C2, so only the note's harmonics m on lines 2m): with the
   sweep at w = ½ (morph 1), line 4 (m = 2, notched to the −15 dB floor) is ≥ 56 px (15 dB) below
   lines 2 and 6. At morph 0, lines 2, 4, 6 … fall monotonically (a saw).
6. Ensemble: mean valley depth (peak − valley over present pairs) strictly decreases across
   0/25/50/75/100 %, and is 33.75 px ± 1 at 0 % (no smear) for a dry saw.
7. Dive: the caret x jumps right of rest on a note start with Dive +24st and is back within 1 px
   of rest after 1 s; with Dive −24st it starts left. The chevron is hidden only at 0st.
8. Squash: lid hidden at 0; with Squash 1 held, no wall top point is above the lid by more than
   (150 − lid)·slope + 1 px; the lid's y moves down within 50 ms of a note-on (bite).
9. Drive: wall palette 1 at Drive 0; 2–4 (heat) at Drive 1 held C2; never orange elsewhere.
10. Noise: visible streaks between 4 and 20, rising with the knob; none at 0.
11. Chords: dots shown = min(7, held − 1).
12. Reduced motion: two consecutive frames are byte-identical, and the path key does not change.
13. Echo: after a release, hold ≥ wall at every line, and it falls by 60 px/s ± 2.

Also, before handing on:
- `tools/screens/screens.py frames machines/hoover --native` (native frames byte-identical to
  host), `sweep`, and `audit --against task/2651`. Expect Morph/Stack/Ensemble/Dive visible at idle
  and held, and alternates visible when held; explain any flag.
- `tools/screens/headers.py hoover`: unchanged headers, all ≤ 54 px.
- `bin/perf-deep --check hoover`: voice fingerprints 95/95 bit-exact. Update only the display
  golden, and say so.
- The renderer stress script passes with no stock assertion or block-limit failure.
- Post stills for idle / held Mentasm / Pad chord / Warehouse next to `work/2711/concepts/massif-stills.png`.
  They should match within a couple of pixels; integer rounding differs.

## 9. Docs and files to change

- `machines/hoover/display.h`, `display.cpp`, `wall.h` (regenerated, + `kSmear`, − segment
  tables), `panel.svg.fragment` and `preview.svg` (regenerated), `definition.json` (display
  resources only), `tests/hoover.cpp`.
- `tools/hoover/panel.py` (new artwork + tables) and `thumbnail.py` (the massif silhouette).
- `docs/machines/hoover.md` "The screen": rewrite to this design, with the honest limits (below)
  and the measured costs. `docs/screens/README.md` Round 5 Hoover bullet → "Build 8 massif (#2710)".

## 10. Honest limits (carry into hoover.md)

- Worked out from what the voice is made of, not measured: no audio reaches a synth screen
  (unchanged from Build 7).
- Not drawn: the stack's beating between coincident layers, and the ensemble's comb. They were
  costly and read as flicker. Ensemble is shown as the smear of its pitch swing, on a log display
  scale.
- Morph notches are held to −15 dB. Valleys between partials are a display convention: 9 dB when
  dry, an analyzer's resolution rather than the true silence between partials.
- Chords: the top note's spectrum plus the summed energy; lower notes' pitches are unknown, so they
  show only as dots.
- Loudness is the display's easing of the gate (60 ms in, 250 ms out, −12 dB ghost), not the
  track's amp envelope. The echo is a display peak-hold.
- Renderer costs come from the function-level stock probe (ideal memory). The device's compositor
  caching and scheduling are not covered.

## 11. Prototype commands

```sh
PY="$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3"
W="$HOME/Library/Application Support/OPXY-SDK/private/work/<id>"
$PY tools/hoover/wallmock.py --out "$W/concepts" [--concept massif] [--probe]   # stills, motion strips, probe JSON
$PY tools/hoover/wallmock.py --gif --out "$W/concepts"                          # massif default timeline
$PY tools/hoover/wallmock.py --stress --out "$W/stress"                          # stress poses → stress-massif.json
# sum probe cycles per pose: feed the JSON's polygons to tools/screens/stock-paths.mjs in batches of ≤ 20
```
`wallmock.py` reads `shape.h` and `dirt.h` at run time. It is floats, with no Q formats; treat its
pixels as the visual reference, not as golden values.
