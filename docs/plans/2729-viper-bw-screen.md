# Viper screen, black and white: Shard storm (task 2731 design → 2732 implement → 2733 publish)

Will (#2729): "iterate on the design. I like snakey, I like diamonds. I like a lot about this design.
I want it to be black and white, and I want to explore this design space of snakes, scales, and how
we could represent this noise osc really nicely. I want it to be to the quality of a teenage
engineering motion designer output".

Three study rounds in #2731 (artifacts in the task thread and under
`/Volumes/2TB_WD/OPXY-SDK/private/work/2731/`):

1. Twelve snake/scale studies. Will: "these are too similar, make them more different", "get a bit abstract".
2. Twelve studies with different compositions (ring, cobra, macro skin, perspective, mandala, …).
   Will: "what about ten iterations on the black and white kaleido".
3. Ten iterations of the live Build 7 ribbon ("Kaleido") in black and white. **Will picked 04 Shard
   storm: "Shard storm! Ship it! Have drive make things thicker"** (message 21897).

This file is the implementation spec. #2732 builds it **from this file alone**. The float reference
is `tools/viper/bw/preview/dspec.js` (the page Will saw as the final preview). Where the reference and
this text disagree, this text wins. Report any disagreement in your handoff.

## 0. Scope and base

- **Display only.** Viper's DSP, parameters, presets, mapping, headers, engine 49 / page 97 and every
  other machine stay as they are. Audio stays bit-identical (`bin/perf-deep --check viper` voice
  fingerprints unchanged; `tests/sound.cpp` audio digests unchanged).
- **Base:** xyboy `task/2731` (this commit), which sits on `task/2730` `b57d838` (Build 8.4: Filter on
  the tonal wave only, 0 closed → 100 open, default 100). Branch `task/2732` from `task/2731`.
- Files you change: `machines/viper/display.cpp`, `display.h` (comment only), `tables.h` (add `kPop`),
  `panel.svg.fragment` (regenerate), `preview.svg` (regenerate), `tests/sound.cpp`, `tests/compat.h`
  (only if you re-record its screen golden), `docs/machines/viper.md` ("The screen" section),
  `docs/screens/README.md` (a short "Viper black and white (#2729)" note), the perf-deep baseline for
  viper display frames (deliberate, explained in the commit).
- `definition.json` `resources.display` stays `paths 0, points 0, nodes 93, texts 0, palette 16`;
  `stateBytes` stays 36. `DisplayState` is unchanged.

## 1. What it looks like

Today's ribbon (twelve stations of kite facets, tail at the left, arrow head at the right, the wave
travelling towards the head) in **white, greys and black only**, with three changes:

1. **One facet per station** (no nested middle facet, no separate core). Every third facet
   (stations 2, 5, 8, 11) is filled; the rest are outlines. The facets swell with the wave as today.
2. **The noise is a fan of up to three mirrored shards per side per station** (Build 7 had one or two).
   Ring 0 opens at 3 % noise level, ring 1 at 30 %, ring 2 at 60 %; each ring flies further and fans
   wider. The head carries the same three-ring fan as its crown. Shut, the ribbon is a quiet string of
   small kites; open, a mirrored blizzard that follows the gate exactly.
3. **Drive makes everything thicker.** Every element's stroke weight steps through four banks with
   Drive (palette entries carry the stroke width), and the facets grow up to 20 % fatter. No colour,
   no star shapes, no nesting for Drive.

## 2. Artwork and palette (`tools/viper/bw/panel.py`)

Run `python3 tools/viper/bw/panel.py` to write `machines/viper/panel.svg.fragment`
(`--check` only asserts). It reuses Build 7's three shapes (scale 1, pixels, origin at the shape's
centre of turn):

| Shape | Points | Used by |
|---|---|---|
| `FACET` | (17,0) (0,−13) (−10,0) (0,13): 27 px long, 26 px tall | facets |
| `SPARK` | (8,0) (0,−5) (−5,0) (0,5) | shards, crown |
| `HEAD`  | (34,0) (2,−21) (−12,0) (2,21): 46 px long | flare, head, head core |

Node order (93 nodes; lower index draws first, so shards sit behind facets):

| Nodes | What | Index rule |
|---|---|---|
| 0–71 | shards | `24 * ring + 12 * side + station`, ring 0..2 (0 nearest), side 0 above, 1 below, station 0..11 |
| 72–77 | crown | `72 + 2 * ring + side` |
| 78–89 | facets | `78 + station` (78 = tail) |
| 90 | flare (outline) | |
| 91 | head (outline) | |
| 92 | head core (filled) | |

Palette (16 entries) = four greys × four stroke weights, **index = 4 × bank + shade**:

| shade | grey | hex | | bank | stroke width (px at scale 1) |
|---|---|---|---|---|---|
| 0 | g3 | `#5C5C59` | | 0 | 1.0 |
| 1 | g2 | `#8C8C88` | | 1 | 2.0 |
| 2 | g1 | `#C2C2BD` | | 2 | 3.2 |
| 3 | white | `#F4F4EF` | | 3 | 4.6 |

Fill and stroke of an entry are the same grey. The old `tools/viper/panel.py` (Build 7, lime/orange)
is superseded: either delete it or make it a two-line wrapper that runs `bw/panel.py`, so nobody
regenerates the green artwork by accident.

## 3. Tables (`tools/viper/bw/tables.py`)

Add to `machines/viper/tables.h` (paste the script's output; the values below are its output):

```cpp
// The note pop (task 2731): 1 - a 60 rad/s, 0.55-damped spring step, Q15, 0..256 ms in 16 ms steps.
const opxy::i32 kPop[17] = {32767, 22585, 7129, -2008, -4127, -2687, -769, 304, 517, 318, 81, -44, -64, -37, -8, 6, 8};
```

Delete nothing else from `tables.h` (the engine uses the rest; `kFilterSmooth` stays for the swell).

## 4. `display.cpp`: exact behaviour

Keep, unchanged, everything in today's `display.cpp` (task/2730) up to and including the header
block: `position`, `along`, the four wave shapes, `shape_at`, `driven`, `digits`, `rate_text`,
`wave_name`, `hash`, `mirror`, `approach`, `display_reset`, and in `display()` the input decoding,
note handling (`fresh`, `age`, LFO restart), `energy`, `clock`/`seed` (30 Hz), LFO advance, `steady`,
travel `scroll`, and the headers. Remove `doubled`, `kTailX`'s tail tip, `lfo_value` (it only drove the
tail tip), `core`, `middle`, `nested`, `hot`, `twist`, `head_twist`, the old node and palette enums.

New constants (namespace `screen`):

```cpp
enum : u32 { kShard = 0, kCrown = 72, kFacet = 78, kFlare = 90, kHead = 91, kCore = 92 };
enum : u32 { kG3 = 0, kG2 = 1, kG1 = 2, kWhite = 3 };   // shade within a weight bank
const i32 kThreshold[3] = {983, 9830, 19661};             // Q15 noise level at which ring 0, 1, 2 opens
inline i32 pop_at(i32 age_ms) { return age_ms < 256 ? along(kPop, static_cast<u32>(age_ms) << 8) : 0; }
```

After the header block (all integer; `unit` = 1024; angles in tenths of a degree):

```cpp
    // Drive: the engine's curve and fade-in (they shape the swell), and how thick everything is drawn.
    const i32 d = static_cast<i32>(drive >> 1);
    const i32 d2 = opxy::q31::multiply(d, d << 16);
    const i32 push = 171 + (opxy::q31::multiply(d2, d << 16) * 3925 >> 15);
    const i32 wet = drive >= 13107 ? 16384 : static_cast<i32>(drive * 16384 / 13107);
    const u32 ink = (drive >> 14) * 4;                                   // the weight bank's first palette entry
    const i32 fat_drive = 1024 + static_cast<i32>(drive * 205 >> 16);   // facets up to 20 % fatter
    const i32 swell = 23591 * (18000 + (energy * 14767 >> 15)) >> 15;   // unchanged
    const i32 fat = 1068;                                                 // unchanged
    const u32 closed = 65535 - filter;                                    // unchanged (#2730)
    const i32 smooth = closed ? screen::along(kFilterSmooth, closed) : 0;
    const i32 mix = static_cast<i32>(mod >> 1);
    const i32 b = static_cast<i32>(buzz >> 1);
    const i32 base = static_cast<i32>((floor >> 8) * (floor >> 8) >> 1);
    // Tone: the lit shard's grey and the shards' grain (SPARK scale, Q10: 1.22 dark .. 0.51 bright).
    const u32 lit = tone < 26214 ? kG2 : tone < 43254 ? kG1 : kWhite;
    const i32 grain = 1245 - static_cast<i32>(tone * 721 >> 16);
    const i32 pop = reduced ? 0 : screen::pop_at(s.age);                 // Q15, 32767 on a note start

    i32 head_level = 0;
    for (u32 k = 0; k <= kStations; ++k) {
        // phase, raw, w (rounded by smooth), dw = driven(w, push, wet), m, level, steady averaging:
        // exactly as task/2730's loop (the noise never sees Filter).
        ...
        if (k == kStations) { head_level = level; break; }
        const i32 x = (52 + static_cast<i32>(k) * 30) * unit, y = 128 * unit;
        i32 size = kTaper[k] * (20316 + (((dw + 32768) >> 1) * swell >> 15)) >> 15;   // unchanged
        size = opxy::draw::clamp(size * fat >> 10, 64, 2048);                        // unchanged
        i32 glow = (static_cast<i32>(k) * 3072 / 11 + 512) * (14746 + (energy * 18022 >> 15)) >> 15;  // unchanged
        const i32 front = static_cast<i32>(kStations - 1 - k) * 16;
        if (s.age >= front && s.age < front + 110) glow += 1024;                     // unchanged
        const u32 shade = static_cast<u32>(opxy::draw::clamp(glow >> 10, 0, 3));
        const i32 facet = opxy::draw::clamp((size * 710 >> 10) * fat_drive >> 10, 64, 2048);
        place(f, kFacet + k, x, y, facet, ink + shade, k % 3 == 2 ? fill_and_stroke : stroke);
        // The noise: up to three rings of mirrored shards beyond the facet's edge.
        const i32 edge = facet * 13 + 2 * unit;
        for (u32 j = 0; j < 3; ++j) {
            const u32 up = kShard + 24 * j + k, down = up + 12;
            if (level < kThreshold[j]) { hide(f, up); hide(f, down); continue; }
            const i32 J = static_cast<i32>(j);
            const i32 fan = (180 + 300 * J) * (19661 + (level * 13107 >> 15)) >> 15;   // 18°/48°/78° x (0.6 + 0.4 level)
            const i32 reach = edge + (level * (16 + 16 * J) >> 5);                     // + 16/32/48 px x level
            const i32 sx = x - (2 + 4 * J) * unit;
            const i32 sparkle = static_cast<i32>(screen::hash(s.seed ^ (k * 0x85ebca6bu) ^ (j * 0x27d4eb2fu)) >> 17);
            const u32 paint = ink + (sparkle < level + (held ? level >> 1 : 0) ? lit : kG3);
            const i32 scale = grain * (1024 - 184 * J) >> 10;
            const Turn wing = rotation(fan);
            place(f, up, sx, y - reach, scale, paint, fill_and_stroke);
            turn(f, up, screen::mirror(wing));
            place(f, down, sx, y + reach, scale, paint, fill_and_stroke);
            turn(f, down, wing);
        }
    }

    // The head: nudged forward by the pop, which springs back once past rest and settles.
    const i32 hx = 420 * unit + (pop * 6 >> 5), hy = 128 * unit;
    const i32 hs = 878 + (energy * 88 >> 15) + (pop * 132 >> 15);
    if (!reduced && s.age < 260)
        place(f, kFlare, hx, hy, opxy::draw::clamp(hs + s.age * 9 / 4, 64, 2048), ink + (s.age < 130 ? kWhite : kG3), stroke);
    else
        hide(f, kFlare);
    place(f, kHead, hx, hy, hs, ink + (energy > 8000 ? kWhite : kG1), stroke);
    place(f, kCore, hx, hy, hs * 410 >> 10, ink + kWhite, fill_and_stroke);
    // The crown: the head's noise as the same three rings, always lit.
    for (u32 j = 0; j < 3; ++j) {
        const u32 up = kCrown + 2 * j, down = up + 1;
        if (head_level < kThreshold[j]) { hide(f, up); hide(f, down); continue; }
        const i32 J = static_cast<i32>(j);
        const Turn wing = rotation(250 + 250 * J);                                     // 25°/50°/75°
        const i32 reach = 22 * unit + (head_level * (14 + 12 * J) >> 5);
        place(f, up, hx - 6 * J * unit, hy - reach, grain, ink + lit, fill_and_stroke);
        turn(f, up, screen::mirror(wing));
        place(f, down, hx - 6 * J * unit, hy + reach, grain, ink + lit, fill_and_stroke);
        turn(f, down, wing);
    }
```

Notes on the listing:

- `place()` resets the turn, so facets and the head need no `turn()`.
- `fill_and_stroke` and `stroke` are `opxy::draw::Paint`; `paint` above is the shade, keep the names
  distinct if your compiler complains about shadowing.
- Ranges: `level` is Q15 0..32767 (clamped as today); `fan` ≤ 780 tenths; `reach` ≤ ~66 px, so shards
  stay inside y 63..193; facet scale ≤ 1.17 (1190), head scale 0.84..1.07 (861..1098, the low end in
  the pop's undershoot), crown x ≥ 408 px; every scale stays in 64..2048 (grain × 0.64 ≥ 335).
- Rewrite the file's head comment and `display.h`'s Frame comment to describe the new screen
  (93 fixed nodes, 0 paths, 16 palette entries = 4 greys × 4 stroke weights).

## 5. Every control (formula → what moves)

| Control | Formula (from core.h/engine.cpp via display.cpp) | On screen |
|---|---|---|
| **Wave** | `shape_at(phase, shape)`: sine → tri → saw → square, one cycle over the 12 stations, travelling to the head | the facets' swell along the ribbon, and so where the storm sits |
| **Buzz** | `level = clamp(base + m * (buzz>>1) >> 15, 0, 32767)` | how many rings open (3 / 30 / 60 %), their reach (+16/32/48 px × level) and fan width |
| **Mod** | `m = w + (lfo_raw - w) * (mod>>1) >> 15` (LFO restarts at its peak on each note start) | 0: the storm rides the swell's upper half; 1: every station opens together at Rate |
| **Drive** | `driven(w, push, wet)` (engine's push 171..4096 Q8, wet over the first fifth) squares the swell; `ink = (drive >> 14) * 4`; `fat_drive = 1 + 0.2 drive` | swell squares; **all strokes and shards thicken in 4 steps (1.0, 2.0, 3.2, 4.6 px)**; facets up to 20 % fatter |
| *Tone* | `lit` (g2 / g1 / white at < 40 %, < 66 %, above) and `grain = 1.22 - 0.70 tone` | dark: big grey shards; white: mid light-grey; bright: small white |
| *Floor* | `base = (floor>>8)^2 >> 1` (the knob squared, as the engine) | rings never close (ring 0 is open everywhere once base ≥ 3 %) |
| *Rate* | `kRateInc` 0.25–40 Hz; `steady` fades to the average `base + wave part + mix·b/π` between 9 and 21 Hz | the burst rate with Mod up; above ~9 Hz the storm holds its average |
| *Filter* | `smooth = along(kFilterSmooth, 65535 - filter)` rounds `w` toward its sine (0 closed → 100 open, #2730) | the swell rounds; the shards' count, reach beyond the facet edge, fan, grain and grey never change |
| Note on | `age` → 0, LFO → peak; `pop = along(kPop, age << 8)` | lights from the head back (16 ms a station, 110 ms each); the head is ~4 px forward and ~9 % larger on the first frame (pop 22585 at 16 ms; 6 px / 13 % at pop 1), ~1 px by the second, past rest by the third (−0.4 px), undershoots at most 0.8 px once, settles by ~200 ms; outline flare 260 ms (white for 130) |
| Held / chord | `energy` → 27000 + 1900·min(held,3), 25 ms rise; travel speed up to 1.2 cycle/s × pitch | brighter (glow), bigger swell, faster travel (highest note); chord brighter still |
| Release | `energy` falls with a 260 ms time constant | dims and slows to rest |
| Reduced motion | `elapsed` 0, `age` 4000, seed frozen, `pop` 0 | travel, sparkle, pop and flare stop; a still true pose |

## 6. Cost and renderer

- Node budget: 93 placed at worst (72 shards + 6 crown + 12 facets + 3 head), 78 turned (every shard and
  crown shard), 0 paths, 0 texts, 16 palette. The live screen also places 93 and turns 78, with more
  per-node math, so the target is **display peak ≤ 25,284 ISS cycles** (Build 8.4's, perf-deep #2730).
  Measure with `bin/perf-deep viper` (needs `OPEN_XY_SDK` at open-xy `task/2687` or later) and report
  peak and mean. If it is above 25,284, first drop the per-station `hash` for ring 2 (reuse ring 1's
  sparkle), then report.
- **Stock raster:** thicker strokes cost the stock tessellator more (task 2711: a 2 px stroke more
  than doubles a shape's cost). Run `OPEN_XY_SDK=... python3 tools/viper/renderer-stress.py`. All 576
  poses must pass. Its cases include Drive 1 (bank 3). Then measure the worst frames with
  `tools/screens/stock-paths.py` (or `bin/check-stock-paths machines/viper '<timeline>'`) at Drive 1,
  Buzz 1, Floor 1, an eight-note chord, Tone 0 and Tone 1. Every frame must stay **under 6.66 M stock
  cycles**. If bank 3 fails the 128-block limit or the 6.66 M frame, lower bank 3's width (4.6 → 3.8)
  in `bw/panel.py` and the reference. Say so in the handoff.
- Headers unchanged: `python3 tools/screens/headers.py viper` must still report nothing over 54 px.

## 7. Tests (`machines/viper/tests/sound.cpp`) and goldens

Change:

1. **"filter 100 draws exactly as Build 8.3's 0"**: the screen deliberately changes. Keep the audio
   identity check as it is. Replace the screen check with a digest of the new screen over the same
   `compat::screen(kFull)` corpus, recorded once from your implementation (`kBuild85Screen`), and add a
   comment that #2731/#2732 changed the screen on purpose. The audio golden must not change.
2. **"head leads"**: head = `nodes[91]`, facets = `nodes[78 + k]`. Every visible node's x ≤ head x,
   except nodes 90–92. Every visible node's x ≥ `nodes[78].x − 10 px` (no tail tip any more). Keep
   `station.shade <= h.shade && station.scale * 27 < h.scale * 46`. Keep the on-screen bounds (10..470 × 44..212).

Add:

3. **Drive thickens:** for Drive at 0, 30, 60, 100 % (bank 0, 1, 2, 3) over a held note with Buzz 100,
   every visible node's `shade >> 2` equals the bank, and `nodes[78 + k].scale` grows with Drive at a
   fixed pose (seeded, same frame index).
4. **Filter never moves the noise:** for Filter at 0, 50 and 100 % (others fixed, same frame index),
   the set of visible shard nodes 0–77, their scale, shade and turn, and each shard's distance beyond
   its facet's edge (`|node.y − y| − (facet*13 + 2*unit)`) are identical.
5. **The gate:** Mod 0, Floor 0, sine. Visible shards only at stations whose wave value is > 0 (the
   upper half). With Buzz 100, ring 2 appears at the crest. Mod 100 at Rate ≤ 4 Hz: all twelve stations
   have the same ring count within a frame. Floor 100 with Buzz 0: ring 0 shown at every station.
6. **Pop:** a note start at `elapsed = 17`. The head's x offset from rest (420 px) is positive on the
   first frame, back within 1 px by the third, never below −1 px, and exactly 0 from 256 ms. With
   reduced motion it is always 0 and the flare is hidden.
7. **Tone:** at Tone 0 / 50 / 100 % the lit shard shade is bank + 1 / + 2 / + 3, and the ring-0 scale
   falls (1245 → 885 → 524 in Q10).

Then run `bin/sdk test --machine machines/viper` (all pass), `bin/perf-deep --check viper` (voice
fingerprints identical; display frames differ on purpose). Update the viper display entries of the
baseline with `bin/perf-deep viper --update` (or the documented equivalent) and say in the commit
that only the display fingerprints changed and why. `bin/xyemu compare` must show native frames
byte-identical to host frames.

## 8. Thumbnail, docs, preview

- `tools/viper/thumbnail.py` regenerates `machines/viper/preview.svg` from a real frame. Its pose
  (defaults, note held from 0.3 s, at 0.75 s) is fine.
- `docs/machines/viper.md`: rewrite "The screen" for the above, including measured cycles and
  renderer results; drop the Build 7 nesting/orange text.
- Generate frames and a GIF with `tools/screens/screens.py frames machines/viper` (Viper Sub) and
  `--preset 'Buzz Saw'`. Compare them with the reference: `sh tools/viper/bw/preview/build.sh /tmp/x.html`
  and open it. The reference uses floats and Build 8.4's Filter after Drive, so expect pixel-level,
  not structural, differences. Put evidence under `~/Library/Application Support/OPXY-SDK/private/work/2732/`
  (or the 2TB_WD equivalent when the internal disk is short), never in a checkout.
- Publishing is #2733's job, not #2732's.

## 9. Reference files (this commit)

- `tools/viper/bw/panel.py`: the artwork and palette above.
- `tools/viper/bw/tables.py`: `kPop`.
- `tools/viper/bw/preview/`: the float reference and the preview page Will approved. `dspec.js` holds
  `drawShardStorm`, the spec in floats. `model.js` mirrors core.h/engine.cpp. `d2.js` holds round
  3's study 04 as Will first saw it, with star facets for Drive. `build.sh OUT.html` assembles the
  page.
