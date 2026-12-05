# Patchboy (`patchboy`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/patchboy/`.

**Verdict.** The harmony is sound and the routing is honest. Will tested it on Build 1 ("went great"),
and it has had no screen pass since. Against the TE bar it reads like a diagnostic. Two of the four
primaries (Lead, Strum) have no visible degree of freedom, and a key press is an instant swap with no
gesture. Lead's travel is mostly dead: its default (70 %) and every preset sit in a flat stretch. Fix
first: give Lead even travel. Then make Strum and the played key visible.

Evidence: `audit/audit.md` (mapping, headers, audio, screen response, presets; `screens.py audit`),
`sweep/sweep-{idle,attack,held}.png` (+ `*-preview.png`), `preview.png` (the builder thumbnail rendered),
and `lead-scan.txt` (Lead 0–100 % in 5 % steps over I–IV–V–I–vi–ii–V–I in C, every set × voicing,
from `lead_scan.cpp` against `harmony.h`). The host tools drive the audition voice, not the router, so
played-key frames are read from `display.cpp`.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S2 | T2 | Taper | Lead's travel is mostly dead. Triads: the voicings are identical over 0–25 % and again over 50–95 % (steps only at 30, 45 and 100 %; total motion 126 → 36 → 24 st). 7ths: 0–20 % flat, steps at 25–60 %, then flat 65–100 %. The default 70 % and the five triad/7th presets with Lead (Bass and Pad 70, Pop Triads 60, SATB 100, Strummer 50, Minor Drama 80 %) all sit on a plateau (neo/jazz not scanned) | `lead-scan.txt` | Rescale the weight so the steps spread over the travel, e.g. `lead_weight = min(256, lead × 256 / 0.6)` with home weight `256 − lead_weight` (`harmony.h:223`). Before/after `lead-scan.txt` (steps spread across 0–100 %). Name the presets whose voicing changes |
| 2 | S2 | T2 | Screen | Strum has no visible degree of freedom (screen step 0.00 % in idle, attack and held). Lead is invisible on the key map, which is drawn with `lead = 0` by design and shows Lead only through the four leading lines after two keys | `audit/audit.md` §4; `display.cpp:111-114` | Strum: stagger the lit column's dots in time (or offset each dot by `order × strum_ms`, e.g. 1 px per 3 ms) so the roll is seen. Before/after: sweep row Strum > 0.5 % per step |
| 3 | S2 | T2 | Screen: notes | Notes are not gestures. `display()` never reads `elapsed`, `held_notes` or a NoteTracker. The played key's column jumps to ×1.5 in one frame and stays lit after release until another key; the leading lines swap instantly | `display.cpp:102-157` | Spring the lit column's scale 1.0 → 1.5 (5–20 % overshoot, 80–250 ms, by `elapsed`); ease it back after `held_notes` falls to 0; ease the lines from old to new. Prove with `motion-audit` rows |
| 4 | S2 | T3 | Presets | 5 of 8 presets change the song's Key/Scale (Neo Soul E♭ dorian, Jazz Comp F, Power A minor, Strummer G mixolydian, Minor Drama A harmonic). Browsing presets retunes the part | `definition.json` presets; `audit/audit.md` §5 | Sheet: every preset in C major (Key/Scale at defaults) except one that is about the scale (Minor Drama: C harmonic) |
| 5 | S3 | T2 | Header | Lead writes an empty header, so stock text shows (`70.0` in the builder) where every other machine shows `70%` | `display.cpp:62`; `audit/audit.md` §2 lead | `header_for` writes `NN%` for Lead. Before/after header table |
| 6 | S3 | T2 | Truth | Out near the top routes past t16: Out t16 + bass chord reads "bass t16 chord t17" and Split voices "voices t15-18". The router silently drops notes for tracks ≥ 16 | `sweep/sweep-held.png` Out row; `router.cpp:86`; `display.cpp:67-80` | Show only existing tracks in the routing text (e.g. "chord —") and grey the dots that won't sound; one line in the manual |
| 7 | S3 | T2 | Header / manual | Header words differ from the definition labels the builder and LFO pages show: 5th/power, drp2/drop2, sprd/spread, hmin/harmonic, all/chord, b+c, bc+t, satb/voices. The manual explains only some (no `b+c`, `satb`, `maj/min/dor/mix/hmin`, `triad/7th/9th`) | `audit/audit.md` §2; `patchboy.md:19` | T2: the manual lists every header word. T3 sheet: rename the definition labels to the header words so builder and device agree (indices unchanged) |
| 8 | S3 | T3 | Screen: colour | Up to 8 hues on screen (palette 10). Orange means both "Out track" (palette 0) and "captured key" (palette 6, the same #FF6A1F), and the family's orange means heat | `panel.svg.fragment:114-123`; `docs/screens/README.md` rule 6 | Sheet: captured key = white ring; track colours in the light/grey family plus at most two accents |
| 9 | S3 | T3 | Presets | Coverage gaps: 9ths, sus and Split layer appear in no preset. "SATB" is an acronym in an otherwise word-named set | `definition.json` presets | Sheet: replace a 7ths duplicate with a 9ths or sus preset, add one layer preset, rename SATB (e.g. "Choir") |
| 10 | S3 | T3 | Builder | The description is 154 characters with a parenthesis; the thumbnail is triads/close with no played key, not the default (7ths drp2) | `machine.json`; `preview.png` | "Every key its own chord, voice-led and fanned out to your other tracks." Regenerate the thumbnail from the default with one lit column and lines |
| 11 | S3 | T2 | Manual | No presets section; Strum's curve not given; Lead has no header note; nothing on Out past t16; colour meanings omit the orange double use | `docs/machines/patchboy.md` | See Manual below |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Chords | enum 7: triads…jazz | `triad` `7th` `9th` `sus` `5th` `neo` `jazz` | Even enum steps; audio switches match the definition exactly | 7ths (0.2143, mid-step) | `5th` ≠ label "power" (#7) |
| 2 | Voicing | enum 4: close, drop2, open, spread | `close` `drp2` `open` `sprd` | Even; centroid 335 → 706 Hz | drop2 | Abbreviations a musician says, barely (#7) |
| 3 | Lead | linear 0–1, percent | empty → stock `70.0` | Mostly dead: 2–6 effective steps (#1) | 70 % (on the dead plateau) | Not on the map; only the leading lines (#2) |
| 4 | Strum | linear 0–1, percent | `0ms` `6ms` `23ms` `50ms` `90ms` | Quadratic by design (`harmony.h:48-53`): `0ms` up to ~6 % | 20 % = `4ms` | Header true to the router's `delay_ms`; no picture (#2) |
| alt 1 | Key | enum 12: C…B | `C` `Db` … `B` | Even; audit's "E=F, F=Gb identical" is the C key's chord being the same major, not a dead step | C | Flats only (no sharps); fine |
| alt 2 | Scale | enum 5 | `maj` `min` `dor` `mix` `hmin` | Even; minor = dorian on the C key is correct theory (both Cm7) | major | `hmin` ≠ "harmonic" (#7) |
| alt 3 | Out | enum 16: t1–t16 | `t1`…`t16` | Even; no audio in the preview by design | t2 | Screen shows it only in the routing text (0.09 %); past t16 (#6) |
| alt 4 | Split | enum 5 | `all` `b+c` `bc+t` `satb` `layer` | Even; the audit's "bass chord = bass chord top" is the preview playing all tracks alike | bass chord | Dot colours show the routing well |

Header widths: widest 53.3 px of 54 (`headers.py patchboy`), so there's no room to lengthen any word.

## Presets
The device has no sound of its own; the RMS is the browser audition (C, 1 s) from `audit/audit.md` §5 (span 4.8 dB).

| Preset | Headers (Chords · Voicing · Lead · Strum / Key Scale · Out · Split) | Audition RMS | Promises vs delivers |
|---|---|---|---|
| Bass and Pad | 7th · drp2 · 70 · 4ms / C maj · t2 · b+c | −21.9 | The default; delivers |
| Pop Triads | triad · close · 60 · 1ms / C maj · t2 · b+c | −23.0 | Delivers |
| Neo Soul | neo · drp2 · 90 · 11ms / E♭ dor · t2 · b+c | −22.0 | Delivers, but moves the key (#4) |
| Jazz Comp | jazz · drp2 · 100 · 2ms / F maj · t2 · bc+t | −21.1 | Delivers; key moves |
| SATB | 7th · open · 100 · 0ms / C maj · t2 · satb | −22.8 | Four voices on four tracks; name is an acronym |
| Power | 5th · close · 0 · 0ms / A min · t2 · all | −25.9 | Delivers; key moves |
| Strummer | triad · sprd · 50 · 50ms / G mix · t2 · all | −24.2 | The only audible roll; key moves |
| Minor Drama | 7th · drp2 · 80 · 8ms / A hmin · t2 · bc+t | −21.9 | Delivers; key moves |

Order runs default → genre → extreme, which is reasonable. Eight is at the limit. Gaps are in #9.

## Screen
- **1 One hero:** the 12-column key map fills x 26–312 and the bottom ~110 px. The right panel carries
  four lines of 12 px text plus a 92 × 88 box. The hero holds ⅔ of the width but is a chart more than an
  illustration. A new concept is T3 only.
- **2 Every knob a visible DOF:** Chords, Voicing, Key, Scale and Split change the map (1–3 % per step,
  `audit.md` §4). Lead, Strum and Out don't (#2, #6).
- **3 Notes are gestures:** no (#3). A chord is one change (good); fast arps are instant swaps.
- **4 Motion craft:** none; the screen is static between router events. Reduced motion is truthful
  because nothing moves.
- **5 Truth:** good. The dots come from the router's own `plain_chord_notes` and `place`. The lines come
  from the router's `before`/`previous`. The text names the chord and numeral from `chord_for`.
- **6 Flat and bold:** dots r = 4 (×1.5 lit), lines 2 px, structure lines 1 px #2E2E2E (below the
  2 px rule). Too many hues (#8).
- **8 Families:** Patchboy's orange (Out track) collides with the family's heat orange (#8).
- **9 Budget:** 4 paths × 8 points, 100 nodes, 4 texts, 10 palette; display max 38,449 ISS cycles
  (0.6 % of a frame).

## Motion (bin/motion-audit)
`bin/motion-audit patchboy` on `c9a5d9a`; strip of the note gesture: `motion/patchboy/gesture.png`; all numbers: `motion/patchboy/motion.json` (under the evidence root).

Static screen (mirror 0.53 fps because nothing changes); its note response comes from the router, which this harness does not drive.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | router (chord None, release None) | 0–1 |
| Knob → visible, note held (frames) | Chords 0, Voicing 0, Lead —, Strum — | 0–1 |
| Gesture settle / overshoot | 0 ms / none | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 0.0 / 0.0 / 0.0 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 0.0; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 40,049 / 31,447 | — |
| Stock raster + display, held median / worst | 4.79 M / 6.16 M (max@0.00s) (96 circles modeled; paths only 0.20 M / 0.20 M) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 60.1 / 60.1 fps | 60.06 |
| Mirror COMPLETE fps | 0.53 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S3 | T2 | The 96 key dots make up nearly all of the modeled draw: 4.79 M held with circles modeled, 0.20 M paths only (worst 6.16 M, 93 % of the frame). | raster row | Fill-only dots, park hidden ones off-screen. Note: this tool doesn't drive the router, so a played key's look is not measured here. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder listing and thumbnail
- Name "Patchboy": fits the xyboy naming and reads as a utility.
- Description: accurate but long and parenthetical (#10).
- Thumbnail (`preview.png`): a real frame layout (dots, keys, panel) but a non-default set with no lit
  key and empty lines box. Its 12 px text is unreadable at card size. It is the best of the
  idle frames; regenerate from the default with a played key.

## Manual
`docs/machines/patchboy.md` explains the idea, every control's meaning, the Split table, capture and
"set the tracks up" (finish it on the track). Missing to learn every knob:
- A **presets** section (none today), noting which presets change Key/Scale.
- Every header word per control (`triad/7th/9th/sus/5th/neo/jazz`, `close/drp2/open/sprd`,
  `maj/min/dor/mix/hmin`, `all/b+c/bc+t/satb/layer`) and that Lead shows the stock number.
- Strum's curve: `6ms` at 25 %, `23ms` at 50 %, `50ms` at 75 %, `90ms` at 100 %; the first ~6 % is `0ms`.
- Lead's real behaviour: where it starts and stops changing the voicing (after fix #1, the new ranges).
- What happens past t16 (dropped notes) and that Out is the track of the first colour (orange).
- That the screen's orange means both "Out track" and "programmed key" (until #8 lands).

## Status after lane L6 (#2746, xyboy `task/2746`)

| # | Status | Commit / branch | Notes |
| --- | --- | --- | --- |
| 1 | fixed | `3bb50eb` | Lead weight 38..187 between 0 and the top: longest flat run 8 % (was 35–40 %). Default 70 → 90 % and presets re-picked so every preset voices exactly as before; saved projects at 1–99 % follow the new taper |
| 2 | fixed | `47ea145` | Played column's dots spring at their strum times; Strummer's roll is one dot every 3 frames |
| 3 | fixed (lines: deferred) | `47ea145` | Spring 1.0 → 1.5, 9 % overshoot, settled ~120 ms; eases back over 120 ms when held_notes reports the release. The leading lines still swap instantly (easing them rewrites four paths a frame) |
| 4 | proposed | `task/2746-patchboy-presets` | All presets in C (Minor Drama C harmonic) |
| 5 | fixed | `cca582b` | Lead header `0%`…`100%` (widest 51.2 px) |
| 6 | fixed | `3bddfbf` | Tracks past t16 read `-`, their dots grey |
| 7 | fixed (T2 manual) / deferred (T3 renames) | `06d46cd` | Manual lists every header word; label renames left for #2748 |
| 8 | deferred | — | Colour proposal not made (one-hue sheet needs Will's eye; lower value than presets) |
| 9 | proposed | `task/2746-patchboy-presets` | Sus Strum, Power Layer, SATB → Choir |
| 10 | deferred | — | Description/thumbnail rewrite left for #2748 |
| 11 | fixed | `06d46cd` | Presets section, Strum curve, Lead, Out past t16, orange double use |
| M1 | deferred | — | The SDK has no fill-only paint (`Paint`: keep, stroke, fill_and_stroke) and hidden dots are already parked off-screen; raster held 4.79 M → 4.76 M |

Motion after: `bin/motion-audit patchboy`: display peak 30,340, raster 4.76 M / 6.15 M, 60.1 fps (still cannot drive the router; played-key frames are from the host harness in `/Volumes/2TB_WD/OPXY-SDK/private/work/2746/pb/evidence/gesture-*.txt`).
