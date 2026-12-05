# Viper (`viper`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/viper/`.

**Verdict.** Close to the bar. The controls are four real one-word macros, the default is a preset,
and the six presets sit within 2.7 dB of each other. Shard storm answers seven of the eight knobs.
Fix first: **Filter**. Its meaning was reversed in 8.4, yet its header is still the stock `100.0`
with no unit. On a saw its top quarter does nothing audible, and its screen change is under 1 % of
the panel. Next, the headers mix the stock `60.0` style with the family's `60%`.

## Lane L5 (#2745) status

| # | Status | Commit / branch | Result |
| ---: | --- | --- | --- |
| 1 | **fixed** | `075de62` | Filter reads `open` (≥ 99.5 %) or the cutoff multiple: `1x` `6x` `32x` `181x` `960x` |
| 2 | **partly fixed** | `2f2deb4` | Dimming follows `kFilterTame` (a saw's heard brightness loss through the same filter). Buzz Saw panel change per quarter, attack 0.4 0.3 0.0 0.0 → 0.3 0.4 0.1 0.0 %, held 0.1 0.3 0.0 0.0 → 0.1 0.2 0.1 0.0 %: 50–75 % now moves like the audio, 75–100 % stays still like the audio (fit #5). ≥ 0.3 % every quarter is not reachable with four greys on the facets (~0.7 % of the panel in all) without new art |
| 3 | **fixed** | `50de4d7` | Buzz, Drive, Floor `0%`…`100%`; Mod `wave`, `NN%`, `lfo` |
| 4 | **fixed** (as `lo`/`hi`) | `31d915f` | `lo300`…`lo22k`, `white` (49–51 %), `hi40`…`hi3k`. `hp385` measures 59.6 px of 54, `hi385` 50.4, so `lo`/`hi` replace `lp`/`hp` |
| 5 | **proposed** | `task/2745-viper-filter-taper` | 1× → 64× over 0–95 %, crossfade to bypass over 95–100 %; presets keep their cutoffs |
| 6 | **proposed** | `task/2745-viper-buzz-taper` | Noise level = Buzz^1.5, screen identical; presets re-expressed |
| 7 | **fixed** | `70dc376` | Rate reads `.25hz` at 0, rounded tenths to 10 Hz (`3.2hz` at 50 %, was `3.1hz`) |
| 8 | **proposed** | `task/2745-viper-tone-hp` | High-pass from 200 Hz; default and Viper Sub Tone 0.50 (`white`) |
| 9 | **deferred** | | Tier 3, preset order/name are taste rather than "deep sound"; the lane's three side branches went to #5, #6, #8 |
| 10 | **deferred** | | Tier 3 header style; Will's call |
| 11 | **fixed** | `729b59c` | "A Viperactive sub: a bass wave that plays its own white noise, so the buzz is locked to the note, with drive and a low-pass on the wave alone." (142) |
| 12 | **fixed** | `d3e07b7` | Header column, one-line Filter row led by the old-project warning, preset table, recipes link (see [Manual](#manual)) |

Motion (`bin/motion-audit viper`, #2745 tip): unchanged, every row passes (note/knobs 0 frames, 799 ms / 16 %,
60.1 fps, flicker 0.004 %, raster held 1.76 M / worst 4.05 M); display peak 11,550 → 9,711. Stock
raster stress (`tools/viper/renderer-stress.py`, 580 cases): see docs/machines/viper.md. Raster headroom
was looked for and deferred: the worst frame (eight-note chord, all max, note-start flare) spreads over
~170 strokes (72 shards × ~30 k cycles of stroke + blit at Drive's heaviest weight); no lever keeps the
frames bit-exact, and the cheap ones (fill-only shards, a thinner top weight) change the look of a
Will-picked screen.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S2 | T2 | Header | Filter shows the stock `0.0`…`100.0`. That gives no hint which end is open, and since 8.4 an old project's `0` loads fully closed. | `audit/audit.md` §2 filter rows (all empty); `display.cpp:171-175` (no Filter branch); `docs/device-log.md` 8.4 "Saved projects" | When `in.shown[3] == 7`: show `open` at ≥ 99.5 %, else the cutoff as a multiple of the note, from the engine's own law (2^(10·k) ×: 50 % → `32x`, 30 % → `8x`, 0 → `1x`). Before/after: the audit header rows, `headers.py` ≤ 54 px. |
| 2 | S2 | T2 | Screen | Filter is barely visible even on a bright wave. On Buzz Saw, 0→100 changes 0.4–0.7 % of the panel, and nothing at all from 50 to 100 %, while the audio still moves 0.7→0.4 dB a step there. The dimming follows `kFilterSmooth` (the 5th harmonic's loss), which is ~0 above 50 %. | `audit-saw/audit.md` §4 filter row; §3 filter steps; `sweep-saw/sweep-held-preview.png` row 8; `tables.h:22`, `display.cpp:191` | Generate a 17-point "2nd-harmonic loss" table in `tools/viper/tables.py` from the same filter, and drive `tame` from it (keep `kFilterSmooth` for the swell). Target: every quarter step ≥ 0.3 % on Buzz Saw; a sine stays unchanged (existing test). Before/after: the `audit-saw` row and the sweep sheet. |
| 3 | S2 | T2 | Header | Headers use two styles. Buzz, Drive, Tone, Floor, Filter and Mod at 1–99 % leave the stock text (`60.0`), while 808lab, Maul, Hoover and Reese write `60%`. | `sweep/sweep-held-preview.png` headers; `audit/audit.md` §2; `grep "'%'" machines/*/display.cpp` (viper 0) | Write `NN%` (808lab's `percent()`) for Buzz, Drive, Floor and Mod in the middle. Tone and Filter get #1 and #4. Before/after: audit §2. |
| 4 | S2 | T2 | Header | Tone reads `55.0`, but the knob is bipolar: a low-pass closes to 300 Hz below 50 %, the noise is white at 50 %, and a high-pass rises to 3 kHz above it. Nothing says which side you're on. | `docs/machines/viper.md` Tone row; `tables.h:13-15` | `white` at 49–51 %, else `lp`/`hp` + cutoff (`lp300`, `lp1k`, `hp40`, `hp3k`) from `kToneLow`/`kToneHigh`, ≤ 5 characters. Before/after: audit §2, `headers.py`. |
| 5 | S2 | T3 | Taper | Filter's top quarter is dead. On Buzz Saw the 75–100 % steps are 0.1–0.0 dB, and on the defaults it's the top 31 %, because the cutoff runs up to 1024× the note. | `audit-saw/audit.md` §3 filter; `audit/audit.md` §3 filter | Side branch: map 0–95 % to 1×→64× the note, then crossfade to bypass over 95–100 %, so leaving 100 still makes no step. Move the presets so they keep their cutoffs. Sheet plus audit row. |
| 6 | S2 | T3 | Taper | Buzz is front-loaded. The first 6 % is a 9.2 dB step (3.6 dB on Buzz Saw), and the last steps are 0.4 dB, so about half the audible change happens below 20 %. | `audit/audit.md` §3 buzz; `audit-saw/audit.md` §3 buzz | Side branch: noise level = Buzz^1.5 (or ²), applied identically on screen. Re-express preset Buzz values so the presets sound the same. |
| 7 | S3 | T2 | Header | At 0, Rate reads `0.2hz` but the mapping is 0.25 Hz: `kRateTenths[0] = 2` truncates. | `audit/audit.md` §2 rate 0 %; `tables.h:10` | Show hundredths below 1 Hz (`.25hz`), or round to `0.3hz`. Before/after: audit §2. |
| 8 | S3 | T3 | Taper | Tone has dead travel just above white: 56–62 % on the defaults and 56–75 % on Buzz Saw, because the high-pass starts at 40 Hz. The default (55 %) sits in it rather than on the white home (50 %). | `audit/audit.md` §3 tone; `audit-saw/audit.md` §3 tone; `tables.h:14` | Side branch: start the high-pass at ~200 Hz, and set the default and Viper Sub's Tone to 0.50. |
| 9 | S3 | T3 | Presets | The order isn't generic→extreme. Clean Sub, the gentlest, is last, and Chop LFO (motion 15.7) is mid-list. "Chop LFO" is the one technical name. | `audit/audit.md` §5; `definition.json` presets | Order: Viper Sub, Clean Sub, Buzz Saw, Square Fizz, Dark Rumble, then Chop LFO (or rename it, e.g. "Chopper"). |
| 10 | S3 | T3 | Header | Wave names the nearest pure shape, so 50 % (half triangle, half saw) reads `saw` and the morph is invisible in the header. | `audit/audit.md` §2 wave 50 % / 75 %; `display.cpp:93-96` | Show the name only within ±4 % of a pure point (0, ⅓, ⅔, 1), else `NN%`. |
| 11 | S3 | T2 | Builder | The description is 153 characters and calls Filter a "sub filter". Since 8.4 it low-passes the tonal wave after Drive. | `machine.json` description | E.g. "Viperactive sub: a bass wave that plays its own white noise, so the buzz is pitch-locked and the sub stays clean." |
| 12 | S3 | T2 | Manual | The Filter row carries its history inline (2715/2725/8.4). The table has no "what the header shows" column, presets have no settings, and nothing links to the finish-it recipe. | `docs/machines/viper.md` knob table; no `recipes.md` link | See [Manual](#manual). |

## Controls
| Pos | Control | Mapping (definition) | Header (0/25/50/75/100 %) | Taper (audio step dB, 16 steps) | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Wave | linear 0–1: sine→tri→saw→sqr, pure at 0/⅓/⅔/1 | `sine` `tri` `saw` `saw` `sqr` | 0.4…2.9…0.5; brightness non-monotonic (morph, expected) | 0 (sine) | Home = sine. Header hides the morph (#10). |
| 2 | Buzz | linear 0–1, noise = Floor² + Buzz × modulator | stock `0.0`…`100.0` | 9.2 3.9 2.4 … 0.4: front-loaded | 0.6 | #3, #6 |
| 3 | Mod | linear 0–1, wave ↔ sine LFO | `wave` `25.0` `50.0` `75.0` `lfo` | 0.5…2.1…0.5, even | 0 (wave) | Ends named, which is good. |
| 4 | Drive | linear 0–1, push ×⅔→×16 on the cube, first fifth fades in | stock | 0.6…1.2…0.2 (defaults); 1.8 dB total on a saw | 0.3 | Most-played dirt is last, as the bar asks. |
| 1 alt | Tone | linear 0–1: LP 300 Hz↑open, white at 50 %, HP 40 Hz→3 kHz | stock | 2.9…0.8, **0.2 0.1** at 56–62 %, then 0.4…1.3 | 0.55 | #4, #8. Odd alternate home (it's noise colour, under Wave). The encoder slot is permanent, so this is noted only. |
| 2 alt | Floor | linear 0–1, squared | stock | 0.1 0.2 … 0.7 … 0.4 | 0 | Fine-grained bottom by design (dead 0–6 % is 0.4 % level). |
| 3 alt | Rate | exponential 0.25–40 Hz | `0.2hz` `0.9hz` `3.2hz` `11hz` `40hz` | Chop LFO: 2.6–16 dB a step | 0.5 (3.2 Hz) | Silent with Mod 0 (correct). Header 0 % is wrong (#7). |
| 4 alt | Filter | linear 0–1, LP on the tonal wave, cutoff 2^(10k) × note, 100 = out | stock | saw 0.9…1.2…0.1, **0.0 ×3** at 81–100 % | 1.0 (open) | #1, #2, #5. Old projects load inverted. |

Labels are one word, ≤ 6 characters, and sound like what they are. Widest header string is 52.9 px of 54 (`headers.txt`).

## Presets
| Preset | Headers | RMS dB | Centroid Hz | Promise vs delivery |
|---|---|---|---|---|
| Viper Sub (= default) | sine · 60.0 · wave · 30.0 | −14.6 | 790 | The video's patch. Delivers. |
| Buzz Saw | saw · 80.0 · wave · 40.0 | −14.8 | 1009 | Delivers: a saw edge with fizz. |
| Square Fizz | sqr · 70.0 · wave · 20.0 | −13.4 | 1562 | Delivers: the brightest preset. |
| Chop LFO | sine · 100.0 · lfo · 40.0 | −14.0 | 1636 | Delivers: motion 15.7 (the others ≤ 3.8). |
| Dark Rumble | tri · 50.0 · 30.0 · 60.0 | −14.7 | 162 | Delivers: the darkest noisy preset. |
| Clean Sub | sine · 0.0 · wave · 15.0 | −16.1 | 65 | Delivers: centroid at the fundamental. |

Levels span 2.7 dB (pass ±3 dB). There are six presets with good coverage of shape, Mod and Tone.
No preset shows Floor high, Tone in high-pass, or a fast Rate (Chop LFO is ~5.8 Hz). Order: see #9.

## Screen
- **1 One hero:** the ribbon and its shards. It is long and thin (about 380 × 70 px of 480 × 200,
  roughly a third of the area) with lots of black. Will picked it, so no change.
- **2 Every knob visible:** Wave, Buzz, Drive, Tone and Floor pass at every quarter (`audit/audit.md` §4;
  Floor is the strongest at 2.4 % a step). Filter fails (#2). In the 500 ms held sample, Mod at 50–100 %
  shows no change because the LFO, which restarts at its peak, is near its trough at that moment. The
  shards are correctly shut, so that is truthful, but the sweep can't prove Mod; the motion table must.
  Rate is time-only and correctly flat with Mod at 0.
- **3 Notes as gestures:** the ribbon lights head→tail and the head pops on a 60 rad/s, 0.55-damped
  spring (`tables.h` `kPop`: −13 % undershoot). Chords add brightness. The parent's motion table measures it.
- **4 Motion craft:** `elapsed`-driven. The sparkle reseeds every 33 ms (deterministic hash). That is a
  deliberate texture, but it is per-tick noise like Reese's static: check it in the flicker column.
  Reduced motion freezes travel, sparkle and pop.
- **5 Truth:** the noise gate uses the raw wave like the engine (#2732 fix). Rate averages above ~9 Hz
  instead of aliasing. Filter's dimming tracks the wrong harmonic (#2).
- **6 Flat and bold:** four neutral greys, no hue. At Drive 0 strokes are 1.0 px, under the 2–4 px family
  rule, but Will asked for "Drive makes things thicker", so note only.
- **Family:** no orange anywhere, which matches Hoover's neutral greys and leaves orange to heat.
  The headers break family style (#3).

## Motion (bin/motion-audit)
`bin/motion-audit viper` on `c9a5d9a`; strip of the note gesture: `motion/viper/gesture.png`; all numbers: `motion/viper/motion.json` (under the evidence root).

Passes every motion target: every knob and note on the same frame, 60 fps held with low judder, 1.76 M held (4.05 M worst), mirror 60. The 799 ms settle is the ribbon lighting head to tail by design.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 0) | 0–1 |
| Knob → visible, note held (frames) | Wave 0, Buzz 0, Mod 0, Drive 0 | 0–1 |
| Gesture settle / overshoot | 799 ms / 16 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 60.1 / 0.31 / 0.004 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 60.1; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 11,550 / 10,265 | — |
| Stock raster + display, held median / worst | 1.76 M / 4.05 M (max@0.10s) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 60.1 / 60.1 fps | 60.06 |
| Mirror COMPLETE fps | 60.06 | ≥ 55 |

No motion items.

## Builder listing and thumbnail
- Name **Viper**: good. Description: too long, and out of date about Filter (#11).
- `preview.svg` is a real `display()` frame (defaults, note held 0.45 s; `tools/viper/thumbnail.py`).
  Rendered in Chrome: `preview-chrome.png`. It reads as a lit ribbon with an arrow head and shards on the tail half.
  Note that ImageMagick's MSVG drops its stroked facets; use a browser to judge it.
  It sits well beside the other monochrome thumbnails.

## Manual
`docs/machines/viper.md` can teach every knob (range, unit, what you hear), and its Screen section
says what each knob does on screen. Missing:
- A **header** column: what each knob reads on the device (`sine`/`tri`/`saw`/`sqr`, `wave`/`lfo`,
  `3.2hz`, and plain `60.0` for the rest). This should be updated with #1/#3/#4.
- The Filter row is a paragraph with build history (2715, 2725, 8.4) inside the table. Keep one line:
  range, "100 = open", the 1× note … 1024× note law, "noise never filtered". Move the history and the
  harmonic numbers under the table.
- The presets as a small table with their settings, and what each is for.
- A link to [recipes.md#viper](../../recipes.md#viper) ("finish it on the track"). It isn't linked from the machine doc.
- The project-compatibility warning (old Filter loads inverted) is buried. Put it in one line at the top of the Filter row.
