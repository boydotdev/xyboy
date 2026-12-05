# Rupture (`rupture`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/rupture/`.

**Verdict.** It is close to the bar. Every header equals the mapping, the enum boundaries match,
the tapers are even (Metal, Tear and Sub steps vary by < 0.3 dB), the presets sit within 2.7 dB
of each other, and Will picked the Seismograph. The screen's weak spots are truth polish within
the picked art. **Heat**, the dirt knob, shows only three ink states and only for ~0.25 s after
a strike. Sub's swell is invisible in most frames. While silent, no knob shows anything. Fix
Heat's ink first (T2), then name Hollow's values once.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S2 | T2 | Screen | **Heat's ink is a three-state switch**: `warmth = heat/2 × glow`, then white / warm (> 0.15) / hot (> 0.4). 12, 18 and 24 dB draw identically. At 100 ms, 6 dB is still white. 500 ms into a held note there is no orange at all (it cools in ~0.25 s). Audio keeps changing through the top half (0.3–0.6 dB per 1/16). | `display.cpp:352-353`; `audit/audit.md` §4 heat row (attack 0.0 0.3 0.0 0.2, held 0.0); `sweep/sweep-attack.png` row 4; `sweep/sweep-held.png` row 4 | Within the Seismograph: make the orange stretch's length (the "newest third") and cooling time scale with Heat, and keep a warm nib while a note is held at Heat > 0, so each Heat quarter changes the attack frame ≥ 0.5 % and the held frame > 0. Proof: audit heat row before/after, plus sweep rows 4; rebaseline only the Heat display cases. |
| 2 | S2 | T2 | Header/builder | Hollow reads "neg"/"pos" on the device but "minus"/"plus" in the definition, the builder and the preset table. Both are abbreviations a musician wouldn't say about a sound. | `audit/audit.md:10`, §2 hollow rows; `display.cpp:222` | T2: set the definition labels to `neg`/`pos` so all three surfaces agree (ids and order stay). T3 option for #2748: real sound words ≤ 5 characters on both, e.g. `dark`/`open`. Proof: audit §2 all "yes". |
| 3 | S2 | T2 | Screen | **Sub is invisible in still frames.** The swell is a 1.25 Hz sine of 0–10 px that eases in over ~0.2 s, so a given frame can catch it near zero: attack 0.0 %, held 0.2 % per quarter. | `display.cpp:304-306`, `:334`; `audit/audit.md` §4 sub row; `sweep/sweep-held.png` last row | Bias the swell to a steady lift plus the oscillation, e.g. `swell·(0.5 + 0.5·sin)`, so every sounding frame shows it. Proof: audit sub held ≥ 1 %/quarter. |
| 4 | S2 | T3 | Screen | While silent, no knob changes anything on screen: every control is 0.00 % at idle, so a tweak between notes reads only in the header. | `audit/audit.md:15-23` | Proposal, without redesigning: on a knob turn while silent, the pen writes a faint one-strike preview burst at the nib with the current Tear/Metal/Heat/Body, and the paper carries it off. A sheet on a side branch. |
| 5 | S2 | T3 | Presets | Only 3 presets (the bar is 4–8). None uses Ring (the drone the recipe recommends), Body ×1/×2, or Metal < 50 %. | `definition.json` presets; `docs/recipes.md:81-82` | Side branch: add a Ring drone, a dry low-Metal ×1 knock and a ×2 plus-Hollow bell. Order generic → extreme; keep RMS within ±3 dB (now −14.4…−17.1). |
| 6 | S3 | T2 | Screen | Roll draws no orange at 100 ms while Slam and Twice do. The glow follows the current strike, and roll's later strikes are 0.55/0.35, so Heat looks off on Roll. | `sweep/sweep-attack.png` row 7 ("roll"); `shape.h` `kRatchet` | Peak-hold the glow across one pattern (decay from the strongest strike). Proof: the sweep pattern row is orange on every pattern at Heat 14 dB. |
| 7 | S3 | T2 | Manual | It explains the DSP but not what you hear. Missing: Metal also brightens the ring (damping 0.6–0.925) and is never dry (wet ≥ 25 %); the header's % is the knob share, not the wet; the notch falls 3.2 kHz → 400 Hz with each strike; Tear 0 still strikes (noise burst plus comb, no sweep); under the strikes the excitation floor is 0.45 (Ring 0.7); Sub lowers the dirty branch 0.8 → 0.56. "Hollow … glides through zero" reads as continuous but is a two-way switch that crossfades. The Audio fix, Mapping changes and Cost sections sit above the presets. | `engine.cpp:503`, `:518-525`; `shape.h:25-29`; `docs/machines/rupture.md` | Add a "what you hear" column to the controls table and move the history under "Finish it on the track". Doc diff. |
| 8 | S3 | T3 | Defaults | Strike 0.4753 (141 ms), Heat 0.5833 (14 dB) and Sub 0.5333 (53 %) are not home positions. | `definition.json` | Side branch with #5: e.g. Strike 0.5 (.16s), Heat 0.5 (12db), Sub 0.5. |
| 9 | S3 | T3 | Taper | Heat sags mid-travel. Steps go 1.0 → 0.3 dB at 37–56 %, then back up to 0.6. | `audit/audit.md` §3 heat row | Side branch: reshape `kHeat` toward even steps. Audit row before/after. |
| 10 | S3 | T3 | Screen | Ink is 1.5 px (palette 0.75 at scale 2), under the family's 2 px floor; only hot ink reaches 2.5 px. | `preview.svg` trace paths (`stroke-width="0.75"`, `matrix(2 …)`) | Try 2 px ink against the raster cost (the heaviest corner is already ~10M modeled cycles per the manual). A sheet for Will; it is his picked look. |
| 11 | S3 | T2 | Builder | Heat shows "14.0:1" in the builder (the `ratio` format) and percents show "65.0". | `audit/audit.md` §2 | The same SDK `decibels`/percent follow-up as Maul #10. |
| 12 | S3 | T2 | Docs | The "Maul/Rupture family" section of `docs/screens/README.md` still gives Rupture the press, embers and slab. The Seismograph uses none of them. | `docs/screens/README.md:120-150` | The same rewrite as Maul #13. |
| 13 | S3 | T3 | Builder | The description is jargon: "phase-warped saw strikes ring through a short saturated comb with a moving notch, squashed in two bands". | `machine.json` | Something like "A metal bass that hits: every note strikes, tears and rings out over a clean sub." |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper (audit, 1/16 steps) | Default | Notes |
|---|---|---|---|---|---|---|
| E1 | Metal | linear 0–1 (percent) | 0% · 25% · 50% · 75% · 100% | 0.2–0.4 dB, even; 0 vs 1 = 4.0 dB | 65 % | Feedback 0.35–0.88 on m(2−m), wet 0.25–0.9, damping 0.6–0.925. Header = knob share. |
| E2 | Tear | linear 0–1 (percent) | 0% … 100% | 0.8–1.2 dB, even | 55 % | Acts within the strike (141 ms by default), so the 1 s spectrum moves only 1.0 dB overall. |
| E3 | Strike | exponential 20–1200 ms | 20ms · 56ms · .16s · .43s · 1.2s | 0.5 → 2.7 dB (the 1 s window favours long times) | 0.4753 = 141 ms | `kStrikeMs` = 20·60^v (155 at 0.5). |
| E4 | Heat | linear 0–24 (ratio display) | 0db · 6db · 12db · 18db · 24db | 1.0 → 0.3 → 0.6 dB (#9) | 14 dB | Builder "14.0:1" (#11). |
| E1 alt | Hollow | enum 2 | neg · pos | 4.4 dB | minus | Labels disagree with the header (#2). |
| E2 alt | Body | enum 6 | x1 x2 x3 x4 x6 x8 (= labels) | 3.8 2.6 2.6 3.3 3.5 dB | x4 | Even steps; boundaries match. |
| E3 alt | Pattern | enum 4 | slam · twice · roll · ring | 1.3 1.3 4.6 dB | slam | Ring is the outlier (it sustains), as intended. |
| E4 alt | Sub | linear 0–1 (percent) | 0% … 100% | 0.3–0.4 dB, even; low ratio 0.17 → 0.75 | 53 % | Builder "53.3". |

The labels are real words of ≤ 7 characters. The order is right: Metal (the character) first,
Heat (dirt) last, alternates under the knob they deepen (Hollow under Metal, Body under Tear,
Pattern under Strike).

## Presets
| Preset | Headers | RMS | Promise vs delivery |
|---|---|---|---|
| Scrap Cannon (default) | 65% · 55% · .14s · 14db | −16.4 dB | One metallic slam: delivers. |
| Faceplate | 85% · 35% · .28s · 18db | −14.4 dB | Ringing plus-Hollow double hit: delivers (the loudest, +2 dB). |
| Laser Teeth | 50% · 95% · 65ms · 12db | −17.1 dB | Fast ×8 ratchet with a big sweep: delivers (centroid 938 Hz, motion 6.41); the most extreme, last. |

The spread is 2.7 dB, inside ±3 dB. Coverage: Slam, Twice and Roll appear but Ring doesn't;
Body ×3/×4/×8; Metal 50–85 % (#5). The names share one voice. At defaults, Rupture is ~4 dB
quieter than its sibling Maul (−16.4 vs −12.3 dB); that is the sound lane's call
(`docs/finish/sound/rupture.md`). Evidence: `audit/audit.md` §5, `audit/presets.png`.

## Screen
The Seismograph was picked by Will. Polish only.
- **1 One hero:** the pen and paper span the full width; the trace band is the hero, with generous black. Passes.
- **2 Knob ↔ freedom (held, 500 ms):** Metal (tail depth and length) and Tear (burst height) read
  clearly on the sheet even at 0.2–0.3 % per quarter (thin lines on black). Strike (burst length,
  up to 1.7 %), Hollow (double line, 1.0 %), Body (grain and ring rate, 0.8–1.1 %) and Pattern
  (rhythm) read too. **Heat fails when held** and is coarse at attack (#1). **Sub fails** (#3). Idle: nothing (#4).
- **3 Gestures:** each strike is a burst from the voice's own `gesture()`. Chords are one gesture.
  Track changes start on clean paper.
- **4 Motion craft:** a steady 160 px/s scroll; the spikes come from a fixed hash, not per-frame
  noise; reduced motion stops the paper. Measured below.
- **5 Truth:** strikes, tail depth and decay come from `gesture`, `comb_wet` and `comb_gain`, shared with the voice.
- **6 Flat/bold:** white ink, grey structure, orange = heat only, dark rules: within 4 colours. Ink 1.5 px (#10).
- **7 Headers:** 442 strings, widest 53.3 px; all equal the mapping except Hollow's words (#2).
- **8 Family:** orange means heat, as on the family spec. The slab, press, embers and strip are
  gone, so beyond the header style little ties it to Maul visually; the README is stale (#12).
- **9 Budget:** display() 5.96k cycles worst (`audit/audit.md`, Display cost). The stock raster corner of ~10M is in the manual and the motion table.

## Motion (bin/motion-audit)
`bin/motion-audit rupture` on `c9a5d9a`; strip of the note gesture: `motion/rupture/gesture.png`; all numbers: `motion/rupture/motion.json` (under the evidence root).

Cheap to draw (2.13 M) and smooth (60 fps, judder 0.04), but the history paper means three of the four knobs don't show until the next strike.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 13) | 0–1 |
| Knob → visible, note held (frames) | Metal 3, Tear —, Strike —, Heat — | 0–1 |
| Gesture settle / overshoot | 0 ms / 40 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 60.1 / 0.04 / 0.21 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 60.1; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 5,835 / 5,409 | — |
| Stock raster + display, held median / worst | 2.13 M / 3.38 M (max@1.10s) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 60.1 / 60.1 fps | 60.06 |
| Mirror COMPLETE fps | 57.95 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S2 | T2 | Knobs answer late or not at all while you play: Metal shows after 3 frames; Tear, Strike and Heat change nothing until the next strike (and nothing without a note). Stock answers a knob on the next frame. | knob rows | Polish inside the Seismograph: let the pen and nib show the live values (nib orange with Heat, arm swing with Tear, the contour strip with Strike) so every knob answers on its frame; the paper keeps its history. After: knob latency ≤ 1 for all four. |
| M2 | S3 | T2 | Scroll judder: 160 px/s is 2.66 px a frame, so the paper steps 3, 3, 2 px; the tool sees period-2 pixel toggling (flicker 0.21 % held, the highest). | held flicker; `rupture/gesture.png` | Scroll a whole number of pixels a frame (180 px/s = 3 px; history 2.0 s) or accumulate the fraction so steps don't alternate. After: held flicker < 0.05 %. |
| M3 | S3 | T2 | Reduced motion shows nothing for a note (no change at all). A still pose should still be true: show the strike state without scrolling. | reduced row (note → none) | Draw the latest burst in place under reduced motion. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder listing and thumbnail
- Name "Rupture": strong. Description: jargon (#13).
- `preview.svg` is a real frame: two strike bursts (Twice-like) with ringing tails, the pen arm
  and nib on the grid (`thumbnail.png`, rendered with Quick Look). It reads at a glance and fits
  the black-and-white family. It shows no orange, so Heat's colour isn't advertised; that is
  fine. `magick` drops the stroked trace entirely, so use `qlmanage -t` or a browser to check it.

## Manual
`docs/machines/rupture.md` has a full controls table (range per knob) and a screen table that
says what each knob draws. A player can learn every knob from it, with these gaps:
- No "what you hear" per knob in plain words. Add, e.g., Metal = how long and bright the metal
  rings, never fully dry; Tear = how far each strike screams down into the note (0 = a plain
  knock); Strike = how long each hit lasts; Heat = grit and density; Hollow = dark/hollow (neg)
  vs bright/bell (pos); Body = how high the ring sits over the note; Sub = clean weight, which
  also thins the dirty layer.
- The missing facts in #7: the damping on Metal, the notch's fall, the excitation floor, Sub's
  ducking, and that Hollow is a two-way crossfading switch. Name its values once (#2).
- The order: the Audio fix, Mapping changes, Cost and Evidence sections go below the presets and
  "Finish it on the track" (bar item 13).

## Status after lane #2743 (Rupture half)

Lane branch xyboy `task/2743-lane-rupture`; evidence under `/Volumes/2TB_WD/OPXY-SDK/private/work/2743/rupture/`.

| # | Status | Result |
|---|---|---|
| 1 | **Fixed** (da60f2e) | Four inks (white, orange 1.5/2/2.5 px), the orange stretch grows into the middle third, cooling 0.15 → 0.6 s with Heat, half of Heat's warmth while a note sounds, nib 3.5 → 6.5 px. Heat row attack 0.0 0.3 0.0 0.2 → 0.3 0.1 0.2 0.1, held 0 0 0 0 → 0.3 0.1 0.0 0.1 (every quarter differs; the 0.5 % bar is not reached because the ink is palette-quantised). |
| 2 | **Fixed** (e2184b8) | Definition labels `neg`/`pos`; screens audit §2 all yes. Sound words stay a #2748 option. |
| 3 | **Fixed, partly** (daacaef) | swell × (1 + sin) / 2: every sounding frame shows the sub. Held 0.1 %/quarter at one decimal; ≥ 1 % would need a much larger swell (a look change, left for Will). |
| 4 | **Partly by M1** | No preview burst; but the pen's arm, pivot and nib now answer all four knobs while silent (motion-audit idle latency 0 for each). |
| 5, 8 | **Proposed** (T3, `task/2743-rupture-presets`) | Defaults Strike .155 s / Heat 12 dB / Sub 50 %; Rivet Knock (dry ×1), Bell Plate (×2 pos), Tin Drone (Ring); six presets −18.5 … −14.8 LUFS. A/B `ab/presets-*`. |
| 6 | **Fixed** (866559a) | A strike loads the glow with its peak, so Roll stays orange. |
| 7 | **Fixed** (docs) | Manual: "what you hear" columns, Metal's damping and wet floor, the notch's fall, Tear 0, the excitation floor, Sub's ducking, Hollow as a crossfading switch; history moved under the presets and "Finish it on the track". |
| 9, 10, 13 | Deferred | Heat taper, 2 px ink and the description are T3; not taken (scope). #10 would add raster cost to an already-over corner. |
| 11 | Deferred | SDK builder formats (`number`/`decibels`), an SDK follow-up. |
| 12 | Fixed d1364af | the shared screens README family section, rewritten by the lane owner. |
| M1 | **Fixed** (435544f, da60f2e) | Knob → visible, note held: Metal 3 → 0, Tear/Strike/Heat — → 0 (silent too). Tear cocks the pivot, Strike sizes it, Metal thickens the arm, Heat grows and lights the nib. |
| M2 | **Fixed, partly** (267e1f3) | Whole pixels a frame (3 at 60 Hz, ~180 px/s, 2.0 s of paper). Held flicker 0.21 → 0.177 %, judder 0.04 → 0.03. The rest is the pen's 1 px hum on the long arm and the 4 px zigzag on 1x pixels (per-pixel ABAB map); < 0.05 % not reached. |
| M3 | **Fixed** (4cb6415) | Reduced motion: a note writes its whole strike in place (note → visible none → 0 frames), then holds. |
| Raster | **Deferred, re-measured** | Ordinary play 2.17 M held / 3.50 M worst (60 fps). The heavy corners are worse than the manual said: retriggered full Tear, ×8, pos, full Heat cost ~9.6 M (Ring), ~12 M (Roll), ~20 M (Slam, Strike 1.2 s). The cost is the stroked zigzag's length (half the amplitude halves it; joins, width, duplicate points < 10 %), so it cannot drop under 6.66 M without changing the look. A look change (e.g. capping spike density at Body ≥ ×4) is Will's call. |
