# Screens, round 3: the plan

Task 2651 (2026-10-26), Will's brief after Build 2: "really precise and beautiful iteration on
animations for wavestack, maul, rupture, hoover and reese. Start from scratch and imagine how they
would look if they were perfect and beautiful after 3 years of TE iterating on the perfect product
and visuals. Make sure that the parameter mapping works as expected." Plus: put open-xy's own
instruments and utilities (the core machines) back into the builder downloads.

This file is the shared brief for every round-3 task. Each machine's finished screen is described
in its own `docs/machines/<id>.md`; the language below is what makes the five read as one product.

## Where Build 2 stands (why start over)

The Build 2 screens are honest but read as instruments under test, not as products: thin 1 px
oscilloscope traces, several small unrelated objects per screen, random speckle as "energy", and
the four knobs mostly change line wiggle, which is hard to see from arm's length. Contact sheets:
`~/Library/Application Support/OPXY-SDK/private/work/2635/*-sheet.png`. Keep what is *true* in
them (the shared DSP math the pictures draw from), throw away the composition.

## Design language

A TE screen is a small, confident illustration of one idea that you can read from a metre away and
that answers every knob within a frame. The rules:

1. **One hero.** One central object per machine, a physical metaphor for the sound, filling about
   two thirds of the 480 × 200 area under the header. Everything else (at most one supporting
   element) is smaller and quieter. Generous black space.
2. **Every knob owns one visible degree of freedom of the hero**, in the same sense as the sound
   (more = bigger, brighter, faster, rougher), over its whole travel, perceptibly different at 0,
   25, 50, 75 and 100 %. No two knobs move the same thing. An alternate owns its own motion; when
   an alternate is shown (`input.shown`), the hero may reveal the part it controls.
3. **Notes are gestures.** A note-on is anticipation → impact → settle (spring, small overshoot),
   held notes sustain a living state, release decays. Use `NoteTracker` (`held_notes`,
   `note_released`); chords and fast arps must look intentional, never like flicker.
4. **Motion craft.** Critically damped or lightly under-damped springs and eased curves, driven by
   `elapsed` so the speed is the same at any frame rate. No per-frame random noise; texture comes
   from deterministic, slowly evolving patterns. Idle breathes gently; `reduced_motion` shows a
   truthful still pose. (One deliberate exception: Will asked for Reese's Noise to look like
   static, #2726. It is seeded and refreshed on a 31 ms clock, not every frame.)
5. **Truth.** The picture draws from the same functions the voice uses (shared headers inside the
   machine folder), so what you see is what you hear: the same curve, the same rate, the same
   amount. Never a second, drifting copy of a constant.
6. **Flat and bold.** 2–4 px strokes, flat fills, at most four colours on screen at once: a light
   neutral for the hero, a grey for structure, and one or two accents. A machine's accent means one
   thing everywhere on its screen (for example orange = heat/drive across Maul and
   Rupture). Accent colours stay in the OP-XY family: white, warm grey, orange, blue, green, yellow.
7. **Headers are instruments too.** ≤ 5 characters, real units (Hz, ms, st, dB, ×), the alternate's
   own value when an alternate is shown, matching the definition's mapping exactly.
8. **Families.** Reese and Hoover share the dirt vocabulary (noise, squash, drive must look the
   same on both). Maul and Rupture share squash and sub. All five share header style, stroke
   weights and the meaning of colours.
9. **Budget.** Within the frame limits (4 paths × 64 points, ≤ 256 nodes, ≤ 4 texts, ≤ 16
   palette) and cheap: measure `display()` on the Blackfin ISS (`bin/xyemu`) and record it. A
   screen must never cost audio.

## Concept seeds (starting points, not specs)

Each machine task starts by drawing two or three concepts of its own as still frames, picks one
and writes down why. These seeds are only one possible direction.

- **Wavestack**: the table as a deck of glass cards in perspective. Table riffles the deck to a
  new one; Position lifts one card out of the stack (neighbours crossfade as it travels); Warp
  bends the lifted card; Unison fans it into ghost copies. The filter LFO is a lid or horizon that
  lowers onto the card and rounds off its corners: loop rocks it, once drops it once from Start.
- **Maul**: a chunky geometric jaw. Bite = tooth length/sharpness, Jaw = the vowel the mouth
  shapes (oh → yeah), Motion = chew time, Crush = cracked, glowing teeth; Shape = the chew
  choreography, Throat = the tongue, Ratio = gear teeth, Sub = the weight under the jaw. Every note
  is a chomp.
- **Rupture**: metal under a hammer. Metal = the plate turns from dull to ringing, Tear = cracks
  spreading, Strike = hammer travel/time, Heat = glow; Hollow ±, Body (comb ratio) = the
  resonating tube, Pattern = the hammer's rhythm (slam, double, ratchet, ring). Each strike flexes
  the plate and the cracks flare.
- **Hoover**: a turbine of stacked blades. Morph = blade shape saw → pulse, Stack = blade count,
  Dive = the whole rotor dives or rises with each note, Ensemble = counter-rotating copies; the dirt
  stage is dust drawn in (Noise), rings that clamp (Squash), heat (Drive).
  *History: replaced by Round 5's spectral wall and then Round 6's Raked map (Build 8), below.*
- **Reese**: two combs or discs beating against each other: their moiré is the beat. Beat = the
  moiré's speed, Stack = layers, Sub = the solid core, Grit = serrated edges, Drift = wobble; dirt
  as on Hoover.

## Reese/Hoover dirt

Settled by Hoover (task 2656); Reese copies `machines/hoover/dirt.h` (sound) and
`machines/hoover/dirtview.h` (drawing) **verbatim** and passes its own layout: the hero's
centre and outer radius, the first of 25 nodes (20 streaks, 4 jaws, 1 core) and four palette
entries. Everything is drawn round a round hero from `dirt.h`'s own numbers.

| Knob | Sound (`dirt.h`) | Look (`dirtview.h`) |
|---|---|---|
| Noise | Hiss above ~900 Hz breathing with the voice; linear in dB from −30 dB to 0.45 | **Air drawn in**: 4 → 20 grey/white streaks (12 px dashes, 2 px) fly inward on golden-angle lanes from 56 px beyond the edge and vanish into it, turning 30°; longer with the knob, faster (1.4 s → 0.5 s a pass) and longer while a note sounds |
| Squash | Threshold 0.5 → 0.12, ratio 1:1 → 10:1 as 10^knob, make-up to +4.5 dB | **Clamp jaws**: four grey 44° arcs on the diagonals, resting 30 → 8 px beyond the edge; on a note they bite in by the gain taken off a loud voice (`reduction()`, up to ~18 px, 6 Hz spring), the hero squeezes its outline by `squeeze()`, release lets go |
| Drive | Asymmetric clipper ×1 → ×12, level-matched, first quarter crossfades from dry | **Heat**: an orange filled core at the centre, 2.5 → 19 px, swelling 12 % while a note sounds; the hero draws its outline through `heated()` (the voice's clipper and level match), so edges square off |

Colours: white hero, one grey (#8A8A8A) for air (dim streaks), jaws and structure, orange
only for heat. Two machine-side duties: call `update()` once a frame (held notes, elapsed,
reduced motion) and pass a radius that follows the hero's real edge.

Since Build 7 only Reese draws `dirtview::draw`. Hoover's Raked map (Round 6) uses `dirtview`'s
`update()` loudness and bite as inputs to its energy model and draws no jaws, streaks or core.
Since #2726 Reese draws no streaks or embers either. Its dirt is drawn on its sum line (see below),
and it still uses `dirtview`'s `update()`, `heat()`/`heated()` and the Squash numbers.

## Parameter mapping

"Works as expected" means, for every parameter of every machine (primaries and alternates):

1. The definition's mapping (linear/exponential/power/enum, range) is what the voice uses.
2. The header shows that mapped value with the right unit at every position, for the primary and
   for the alternate, and enum labels match their audible settings in order.
3. The sound changes monotonically and audibly across the whole travel; no dead zone, no jump.
4. The screen changes visibly and in the same sense across the whole travel.
5. Presets land on what their names promise; the track's M4 LFO and the mod matrix (synth1–4)
   drive the parameter the label says.
6. New parameters stay appended: saved projects keep their sounds (bit-identical where a default
   is unchanged).

The audit tool built by the foundation task checks 1–4 mechanically and reports 5–6: see
[tools.md](tools.md) for the tools and [baseline.md](baseline.md) for Build 2's findings by machine.

## Maul/Rupture family

Settled by Maul (#2655), rewritten in #2743 to describe what the two screens share **now**. Since
Rupture became the Seismograph (#2716, Will's pick), the siblings share a voice vocabulary
(dirt = squash and drive, a clean sub under a dirty branch, a note-reset gesture), a header style
and the colour rule, not a set of drawn pieces.

- **Code.** `machines/maul/family.h` is Maul's; Rupture keeps a verbatim copy (namespace renamed)
  but uses only its maths helpers (`clampi`, `sine`). Keep the two copies byte-identical apart
  from the namespace.
- **Colour.** Orange `#FF6A1F` means heat and nothing else. On Rupture it is the trace's ink,
  scaled with Heat (#2743): 1.5 / 2 / 2.5 px orange as it gets hotter, cooling in 0.15–0.6 s, half
  warm while a note is held, and a nib that grows and glows with Heat. Maul (since #2680) draws its
  hero in Feed Me's lavender `#D9D5FF` on navy `#0B0C26` with amber `#FFB52E` eyes, and shows dirt
  (Crush) in the lids and the fry flecks, not in orange. Rupture is black and white plus orange.
- **Clean sub.** Maul: the slab, a capsule 168 px long under the hero (centre y = 178), 1.5–12.5 px
  thick, linear in Sub, grey while silent and light while a note sounds (+0.2 s after release); it
  never jolts or takes orange. Rupture: the trace's baseline lifts by the sub on every sounding
  frame (`swell × (1 + sin) / 2`, 0–10 px, #2743). Header "50%" = share of the full sub on both.
- **Note-reset gesture.** Maul: the jolt, the hero kicked down by the voice's own pitch snap
  (620 px/s for jab, 300 otherwise ≈ 8 / 4 px) on a spring (40 rad/s, damping 0.55), one ~13 %
  overshoot; between gestures the rig holds still (#2743, no breath). Rupture: each strike from
  the voice's `gesture()` is a burst the pen writes onto paper that moves 3 whole px a frame.
  Chords are one gesture on both; reduced motion has no jolt (Maul) and writes the strike in
  place (Rupture).
- **Contour strip.** Maul only: the Shape contour as a 2 px grey line 16 px tall at the bottom
  (base y = 212), 40–256 px long on Motion's log scale, with a light playhead while a note sounds.
- **Knobs answer on their frame.** Every main knob changes the picture within one frame, with or
  without a note (Rupture's pen arm, pivot and nib carry Metal, Tear, Strike and Heat live, #2743).
- **Raster.** Both stay under the stock 6.66 M frame in ordinary play (Maul 5.2 M held after
  #2743's fill-only art; Rupture 2.2 M). Rupture's dense-spike corners (Slam/Roll at Strike 1.2 s)
  still exceed it; see `docs/machines/rupture.md`.
- **Headers.** Times "40ms" … "960ms", then "1.0s" … "2.0s" (`family::duration`); enum words of 5
  characters at most ("twice", "jab"); 0 st reads "0st".

## Task graph

```
 core ─────────────────────────────────────────────────┐
 foundation ─┬─ wavestack ─────────────────────────────┤
             ├─ maul ── rupture ───────────────────────┼─ integrate + publish + review with Will
             └─ hoover ── reese ───────────────────────┘
```

| Role | Does | Starts from (xyboy) | Depends on |
|---|---|---|---|
| core | Core machines in the downloads: SDK recovery/verification that scales past 10 machines, publish core + Build 2 | — (SDK `task/2634`) | — |
| foundation | Review tools (frames → GIF/contact sheet, sweep sheets), parameter-mapping audit, baseline report | `task/2651` | — |
| wavestack | New screen + its mapping fixes | foundation | foundation |
| maul | New screen + its mapping fixes, sets the Maul/Rupture family pieces | foundation | foundation |
| rupture | New screen + its mapping fixes, reuses Maul's family pieces | maul | maul |
| hoover | New screen + its mapping fixes, sets the dirt vocabulary | foundation | foundation |
| reese | New screen + its mapping fixes, reuses Hoover's dirt vocabulary | hoover | hoover |
| integrate | Merge, re-audit, full-polyphony review, publish core + all, device log, Build 3 review with Will | foundation | all above |

Machine tasks change only `machines/<id>/` and `docs/machines/<id>.md` (and `docs/recipes.md` only
for their own section). They do not publish and do not edit `docs/device-log.md`; integration does.

Todo ids: see the table at the end of this file.

| Role | Todo | xyboy branch |
|---|---|---|
| core | #2652 | `task/2652` (+ open-xy `task/2652`) |
| foundation | #2653 | `task/2653` |
| wavestack | #2654 | `task/2654` |
| maul | #2655 | `task/2655` |
| hoover | #2656 | `task/2656` |
| rupture | #2657 | `task/2657` |
| reese | #2658 | `task/2658` |
| integrate | #2659 | `task/2659` |

All subtasks were requested on opus. Later model switches explicitly made by Will take precedence
(for example integration #2659 now runs on astra). Planned by #2651.

## Added after the plan (Will, msg 20939)

"lets add a subosc to the wavetable machine that optionally tracks amp to the lfo. lets see if we
can get to (b) the new sdk work to let it load from storage."

```
 foundation ── wavestack sub (#2660) ── wavestack screen (#2654) ──┐
 storage SDK (#2661) ──────────────────────────────────────────────┴─ wavestack storage (#2662) ── integrate (#2659)
```

| Role | Todo | Does | Depends on |
|---|---|---|---|
| wavestack sub | #2660 | Sub-oscillator whose level can follow the filter LFO, fitted into the 8 parameter words without breaking saved sounds | #2653 |
| storage SDK | #2661 | Feasibility + SDK service so the 3D Wavestack can play a table chosen from device storage | — |
| wavestack storage | #2662 | Wavestack side of that service, starting from the new screen | #2661, #2654 |

#2654 now starts from `task/2660` and draws the sub; #2659 merges `task/2662` (which contains
#2660 and #2654) and the storage SDK branch, and waits for all three.

## Maul as a character (Will, msg 21056)

"I want maul the mouth one to look more a character like feedme with eyes etc instead of a bare
mouth." #2655 (talking mouth) and #2657 (Rupture) had already landed, so **#2664** starts from
`task/2657` and turns the mouth into an original creature's face (eyes, lids, brows, head), keeping
every knob's truth. #2659 merges `task/2664` in place of `task/2657`.


## Reese beat keytracking (Will, msg 21127)

"ah reese needs keytracking on the beating." The completed Reese screen task #2658 used a fixed
beat in hertz at every pitch. **#2669**, requested on opus and based on `task/2658`, changes that to
full pitch keytracking and updates the slip-ring animation to follow it.

```
 foundation (#2653) ── hoover (#2656) ── reese (#2658) ── keytracking (#2669) ── integrate (#2659)
```

| Role | Todo | Does | Depends on |
|---|---|---|---|
| reese keytracking | #2669 | Beat doubles an octave up and halves an octave down; matching ring speed, truthful headers, pitch-safety and mapping checks | #2658 |

The brief anchors the current 0.1–12 Hz curve at MIDI 36 (65.406 Hz), subject to the implementing
task documenting its exact reference and rounding. Full tracking uses the public audio pitch
stream, including glide and pitch modulation; it does not consume a ninth parameter or replace
Drift. Parameter order and engine/page identity stay permanent. Saved sounds intentionally beat
faster above the reference and slower below it. The task must explain any limitation in the
screen's note/pitch input, especially for polyphony, and verify the actual detune at multiple
pitches rather than only testing a helper formula.

#2659 was already running when this request arrived. Its dependency graph and brief now include
#2669, and require the follow-up to be merged before final publication and the device-review
request. It merges `task/2669` in place of `task/2658`, or after its existing Reese merge, then
reruns Reese's tests, mapping audit, frame equivalence and full-polyphony cycle checks. Other
independent integration checks may continue meanwhile. This is a queued implementation plan;
keytracking is not claimed as built here.

## Round 4 (task 2670): distinct identities and a 3D table

Will, after Build 3: "Reese and Hoover need distinct visual identities" and "the wavetable synths
should show a cool 3D wavetable view like Serum 2, it's ok if we have to quantize a bit."

- **Reese is now horizontal** (a string of pearls in a glass sheath; see
  [reese.md](../machines/reese.md)); Hoover keeps its round turbine. The family rule above changes
  from "dirt looks the same" to "dirt *means* the same": grey air streaks drawn in (Noise), grey
  clamps that bite on notes (Squash), orange heat (Drive), with motion and numbers still from the
  shared `dirt.h`/`dirtview.h` (both copies stay verbatim). Hoover draws them round its rotor
  (`dirtview::draw`); Reese lays them along its string (its own `display.cpp`).
- **Wavestack and Wavefile draw the table in 3D** (`screen.h`, shared): up to twelve real frames
  as slices standing in depth, 16 points each, and the playing cycle bright among them at
  Position's depth (see [wavestack.md](../machines/wavestack.md)).

## Round 5 (#2703 → #2706–#2709): spectral wall, diamond facets, source ribbons

Will (#2703) replaced three screens; Round 4's turbine and pearls above are history.

- **Hoover** ([hoover.md](../machines/hoover.md), #2706): a scrolling spectral wall of 32 partial
  lines, *computed* from the voice's harmonics and controls (a synth screen gets no audio, so it
  is not a measured spectrum). Energy is grey level and stroke width (1.75–5 px since #2709).
  Dirt keeps its meaning: Noise speckles the upper lines, Squash pumps rows and adds jaws,
  Drive lifts upper lines in orange. *Replaced in Build 8 by the Raked map (Round 6).*
- **Viper** ([viper.md](../machines/viper.md), #2707): nested diamond/kite facets taper from a
  thin tail (left) to a crowned arrow head (right), with mirrored kaleidoscope satellites; no
  mutable outlines (0 paths), 93 nodes. Stock-rasterizer stress: 576/576 poses (#2709).
  *Replaced in Build 8.5 by Shard storm (below).*
- **Reese** ([reese.md](../machines/reese.md), #2708): up to four lanes of source-wave
  ribbons (outer pair, beating pair, centre/octave, sum) over grey sub dots; Stack 0/50/100 %
  shows 2/3/6 saws.

All three: audio bit-exact against the live baseline, native ISS frames byte-identical to host
frames, headers fit (widest 52.9 px). Display goldens changed deliberately in xyboy `0f086bd`
(Hoover) and `9e6f9c4` (Reese, Viper, mirror streams).

## Round 6 (#2710 → #2711–#2713): Hoover's Raked map (Build 8)

Will (#2710): "Let's fix the art. It's not great. Find a really efficient way to represent the same
type of wall of sound idea." Build 7's wall (224 stroked segments, all moving every frame) read as
scattered dashes and cost 60k ISS cycles a frame. Will picked study **09 Raked map** from fifteen
(#2712): a 16 × 8 carpet of filled cells in perspective, the front edge now, older sound receding.
The 128 cells are authored once; only their palette entry changes. 130 nodes, 0 mutable paths,
0 texts, 16 palette entries. The model is the voice's own harmonics (`shape.h`, layer levels,
dirt numbers), not a measurement. Seven greys span the energy range; Drive warms one to three
front rows in orange; Squash flattens the peaks; Noise brightens the high-end cells. #2713
reviewed it at device size, widened the grey range, corrected Squash and graded Drive (see
[hoover.md](../machines/hoover.md)). Display callback 28.5k peak / 20.8k mean ISS cycles
(Build 7 60.0k / 35.6k); renderer stress 578/578 poses; audio bit-exact.


### Hoover Drive follow-up (#2724, unpublished)

Will replaced the orange response with a continuous 1×–1.20× zoom toward the front of the
grid and slightly thicker dark seams. Filled-cell transforms provide the zoom and 0–4%
inset; no strokes or mutable paths are added. The palette is now nine greys (seven field
shades plus two caret entries), with 130 nodes and 344 bytes of state. Audio is unchanged.
Current mapping and verification: [Hoover](../machines/hoover.md#drive-zoom-task-2724-unpublished-installer).

### Reese Drive and Noise on the line (#2726)

Will: "drive should make lines thicker and shakier, not add orange dots", "noise should make the
lines more staticy or something, not just random snow", "tighten up the interactions here until
they are on the level of a teenage engineering motion designer". The dirt stage works on the sum,
so it draws on the sum line and nowhere else. **Drive** steps the line's ink from 2 px to 7 px,
closing its hollow into a solid bar. It also makes the line tremble like a string pinned at both
ends: six random knots, re-posed 10 to 18 times a second, up to 4 px, with a jolt on each note.
**Noise** is two-edged static, up to 7 px, refreshed about 32 times a second. Both breathe with
the note and the beat, as the voice's clipper and hiss do. Notes land in two frames with one quick
overshoot. The source ribbons, the sub's dots and the Squash clamps stay steady. There is no orange
and no Grit serration. The screen has 38 nodes, a 13-entry palette and 116 bytes of state. Audio is
bit-exact; native frames are byte-identical. Details: [reese.md](../machines/reese.md#the-screen).

### Viper black and white: Shard storm (#2729 → #2731–#2733, Build 8.5)

Will (#2729): "I like snakey, I like diamonds … I want it to be black and white … explore this
design space of snakes, scales, and how we could represent this noise osc really nicely", to "the
quality of a teenage engineering motion designer output". From three rounds of studies (#2731) he
picked **Shard storm**: twelve single kites taper to an arrow head, every third one solid, and the
noise is three rings of mirrored shards per facet that fan out as the gate opens. Four neutral
greys × four stroke weights; no hue. Drive thickens every stroke and fattens the facets; Filter
rounds and dims only the body; Tone turns coarse grey shards into fine white ones; texture reseeds
at 30 Hz; a note lights the ribbon from the head back and pops the head on a damped spring. 93
artwork nodes, 0 mutable paths, 0 texts, 16 palette entries. Built in #2732, reviewed and polished
in #2733 (visible Filter, solid facets drawn, neutral greys). Audio bit-exact against Build 8.4.
Details: [viper.md](../machines/viper.md#the-screen).
