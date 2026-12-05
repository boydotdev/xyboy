# Maul (`maul`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/maul/`.

**Verdict.** The voice is solid: presets sit within 0.5 dB of each other, Crush, Throat and Ratio
move the sound evenly, and every header is the mapped value. It falls short of the TE bar in
three places. **Jaw, the second main knob, does nothing to the sound once a note's contour has
ended** (with every shape but Hold), yet the screen keeps moving with it. Crush, the loudest knob,
is the hardest to see. The manual can't teach the machine on its own (#2698). Fix the Jaw story
first: say it plainly in the manual and the recipe now (T2), and give Will a voice option (T3).
The Feed Me art stays as it is; a redesign is only listed below as a T3 proposal.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S1 | T3 | Controls | **Jaw is dead after the contour.** The formants are `rest + (vowel − rest) × open` and `open` returns to 0 when Motion ends for Punch/Yowl/Twice. At the default (Yowl, 220 ms), Jaw 0→100 % moves the 1 s note by only 1.0 dB (steps 0.1–0.3 dB). Its own alternate, Throat, moves it 7.0 dB. Turning Jaw on a held note does nothing. | `machines/maul/shape.h:82` (`kRest[k] + ((vowel - kRest[k]) * open >> 15)`); `kContour[*][32] = 0` (`shape.h:30-40`); `audit/audit.md:125` vs `:129` | Side branch `task/<lane>-maul-jaw-rest`: let the rest pose lean toward Jaw's vowel, e.g. `open` floors at 0.25 instead of 0. Sheet: audit Jaw 0 vs 1 dB before and after, plus Jawbreaker before/after renders. Changes saved sounds, so Will picks in #2748. |
| 2 | S2 | T2 | Manual | The manual never says that Jaw (and an LFO on Jaw) only acts while the contour is open, or that Hold is the way to hear it sustained. `recipes.md#maul` step 4 says "for a wobble, put the Value LFO … on **Jaw**". With the default Yowl that wobble is silent after 220 ms. | `docs/recipes.md:34`; item 1's code lines | Add to the Jaw row: "sets the vowel each note opens to; between gestures the mouth rests on 'oo', so use Hold (or retrigger) to hear Jaw sustained". Change recipe step 4 to "set Shape to hold, then LFO Jaw". Before/after: doc diff. |
| 3 | S2 | T2 | Manual | It doesn't answer #2698. There is no plain "what you hear" per knob. Missing facts: the rest index is half of Bite; the non-Punch shapes snap ×1.3 (~4.5 st) (the manual implies only Punch snaps); the 1.5× key-tracked high-pass; the sub is at the note's pitch, not an octave down; raising Sub lowers the dirty branch from 0.8 to 0.56; a fixed sine feed into the drive stays even at Sub 0; Crush 0 still has a 0.25 squash, a ×1.5 glue and one fold; the rest and vowel formant frequencies; Throat's 180 Hz–6.5 kHz clamp; Hold plateaus at 25 % of Motion. | `engine.cpp:344` (snap 1229 = ×1.3), `:376` (high-pass ~1.5× note), `:502` (dirty share 0.8→0.56), `:409` (`kFeed` 0.4 sine into the drive), `:484` (squash depth 0.25 at Crush 0), `:501` (glue ×1.5); `shape.h:42-44` | Rewrite `## Controls` as one "what each knob does" table (see **Manual** below) and move the history (Validation, Mapping changes, Evidence) under the presets. Before/after: doc diff. |
| 4 | S2 | T2 | Screen | **Crush is nearly invisible**, though it is the knob with the biggest even audio steps (2.2–4.0 dB per 1/16). Idle: 0.06 % max step (the lids close at most half of a ~10 px eye). Attack: 0.9 % per quarter (fry flecks are `unit/2 + fry` squares on hidden-or-not teeth). | `audit/audit.md:21`, `:142`, `:127`; `sweep/sweep-idle.png` row 4; `display.cpp:354`, `:443-451`, `:464` | Within the existing art: let the lids reach ~¾ shut at 24 dB and scale fleck count and size so each Crush quarter changes ≥ 2 % at attack. Proof: the audit's screen row for Crush before/after, plus the `sweep-attack` row 4. |
| 5 | S2 | T2 | Header/builder | Shape's first value is "jab" on the device and "punch" in the definition, the builder and the manual. One sound, two names. | `audit/audit.md:10`, `:106`; `display.cpp:68`; `definition.json` shape labels | Rename the definition label to `jab` (ids and order stay) and use "jab" in the manual. Proof: audit §2 shape rows all "yes". |
| 6 | S2 | T3 | Presets | Only 3 presets (the bar is 4–8). None uses Hold, Ratio ×0.5 or ≥ ×4, or Crush < 12 dB. Two of the three headers read "eh". | `definition.json` presets; `audit/audit.md:152-154` | Side branch: add 2–3 (e.g. a Hold snarl for Jaw/LFO play, a clean ×1 Crush-6 dB talker, a ×6 metallic one). Order them generic → extreme; RMS within ±3 dB (now −12.2…−12.7). |
| 7 | S2 | T3 | Taper | Bite is back-loaded. 1/16 steps rise from 0.7 dB to 4.3 dB; the first quarter totals 4.4 dB and the last 13.7 dB. The screen is the opposite: fang steps 5.7 → 3.2 %. | `audit/audit.md:124`, `:139` | Side branch: exponent 1.6 → ~1.2 (or a re-fit `kIndex`), with the audit steps before/after. Saved projects shift, so Will picks. |
| 8 | S3 | T3 | Defaults | The defaults are the rubric's own counter-example: Bite 0.564 (2.4 rad), Motion 0.4358 (220 ms), Throat 0.375 (−3 st). None is a home position. | `definition.json` | Side branch together with #6: e.g. Bite 0.5 (2.0), Motion 0.5 (.28s), Throat 0.5 (+0st), compared by ear. |
| 9 | S3 | T2 | Header | Throat at the centre reads "+0st"; stock and the builder say "0.0 st". | `audit/audit.md:103` | Drop the sign at 0 in `display.cpp:264`. Proof: `headers.py maul` list. |
| 10 | S3 | T2 | Builder | Bite's builder value is "2.4:1" (`ratio` format), but radians aren't a ratio. Crush's is "12.0:1" for dB. The SDK has no plain-number or decibels format. | `audit/audit.md:71-75`, `:86-90`; open-xy `sdk/browser/controls.mjs:79` | SDK follow-up: add `number` and `decibels` displays, then switch Bite and Crush. Proof: audit §2 builder column. |
| 11 | S3 | T2 | Builder | Ratio's definition labels "0.5"…"8" read as bare numbers in the builder; the header says "x2", and Rupture's Body labels are "x1"…"x8". | `audit/audit.md:91-100`; `rupture/definition.json` body | Make the labels `x0.5`…`x8`. Proof: audit §2. |
| 12 | S3 | T2 | Manual | Crush's fold is "1–7 quarter-turns", but at rest it peaks at 4.6. It reaches 7 only at the contour's peak. | `engine.cpp:383` | Say "1–4.6 at rest, up to 7 on the bite". |
| 13 | S3 | T2 | Docs | `docs/screens/README.md` "Maul/Rupture family" still describes the press, embers and a shared slab. Rupture now uses none of them, and Maul uses only the slab and strip. | `docs/screens/README.md:120-150`; `docs/machines/rupture.md` ("only `sine`/`clampi` are used") | Rewrite the section as what the two share now (the jolt/strip on Maul; orange = heat on Rupture only). |
| 14 | S3 | T3 | Builder | The description is DSP jargon (22 words): "phase-modulated growl folded hot … squashed in two bands". | `machine.json` | Something in Maul's voice: "A bass that talks: every note says 'yow' over a clean sub." |
| 15 | S3 | T3 | Screen | Redesign proposal only: Maul is the family's one non-black backdrop (navy `#0B0C26`) and its only lavender hero. It would sit beside Rupture's and Viper's black-and-white better. | `docs/screens/README.md:126`; `sweep/sweep-held.png` | If ever, as a study on a side branch, not this pass. |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper (audit, 1/16 steps) | Default | Notes |
|---|---|---|---|---|---|---|
| E1 | Bite | power, max 6, exp 1.6 (rad) | 0.0 · 0.7 · 2.0 · 3.8 · 6.0 (= mapping) | 0.7 → 4.3 dB, back-loaded | 0.564 = 2.4 | No unit on the header; builder "2.4:1" (#10). Half the index at rest; 1/f above C3. |
| E2 | Jaw | linear 0–1 (percent) | oh · ah · a-eh · eh · yeah | 0.1–0.3 dB (dead after the contour, #1) | 0.35 = ah | Header names the nearest vowel within 1/12; the screen spreads the U by the destination, even at rest. |
| E3 | Motion | exponential 40–2000 ms | 40ms · .11s · .28s · .75s · 2.0s | 0.2 → 4.8 dB (1 s window favours long times) | 0.4358 = 220 ms | `kMotionMs` matches 40·50^v (283 at 0.5). |
| E4 | Crush | linear 0–24 (ratio display) | 0db · 6db · 12db · 18db · 24db | 2.2–4.0 dB, even | 0.5 = 12 dB | Best taper on the machine; weakest on screen (#4). |
| E1 alt | Ratio | enum 8 | x0.5 … x8 | 3.0 3.2 6.6 8.4 5.4 4.7 5.2 dB | ×2 | Boundaries match the definition (audit §1). Labels lack the "x" (#11). |
| E2 alt | Throat | linear −12…+12 st | -12st · -6st · +0st · +6st · +12st | 1.4–3.1 dB, even | −3 st | "+0st" (#9). |
| E3 alt | Shape | enum 4 | jab · yowl · twice · hold | 3.0 1.3 12.8 dB | yowl | "jab" ≠ "punch" (#5). Hold is the only shape where Jaw sustains. |
| E4 alt | Sub | linear 0–1 (percent) | 0% · 25% · 50% · 75% · 100% | 0.3 → 0.9 dB; low ratio 0.02 → 0.62 | 50 % | Ducks the dirty branch 0.8 → 0.56; builder "50.0". |

Labels are one real word each, ≤ 6 characters. The order works: Bite (most played) first, Crush
(dirt) last, alternates under the knob they deepen.

## Presets
| Preset | Headers | RMS | Promise vs delivery |
|---|---|---|---|
| Jawbreaker (default) | 2.4 · ah · .22s · 12db | −12.3 dB | A rounded "yow": delivers; the vowel is heard only in the first 220 ms. |
| Acid Goblin | 1.7 · eh · .11s · 16db | −12.7 dB | Short nasal bark (Punch, ×3, +3 st): delivers. |
| Double Bite | 3.8 · eh · .36s · 18db | −12.2 dB | Two bites (Twice, ×1.5): delivers; the most extreme, so last is right. |

Levels: 0.5 dB spread (excellent). There are only 3 presets, and they cover Ratio 1.5–3, Crush
12–18 dB and Throat −6…+3 st only. No Hold, no clean setting, no high Ratio (#6). The names share
one voice and none is numbered. Evidence: `audit/audit.md:152-154`, `audit/presets.png`.

## Screen
- **1 One hero:** the lavender rig fills the top ~60 %; the slab and strip below are small. Passes.
- **2 Knob ↔ freedom:** Bite (fang length and eye slant, 3.2–5.7 %/quarter), Jaw (U spread, 2.6–7.9),
  Ratio (fang count, 9–12), Throat (size, 7.5–9.6) and Shape (the strip curve) all read clearly.
  Motion reads only in the strip (0.2–0.4 % at idle; the sheet shows the strip length changing).
  Sub is the slab (0.2–0.5 %, legible). **Crush fails** (#4). Jaw's last quarter is weak (2.6 %),
  because "yeah" runs the U off-screen. Jaw shows the destination while the voice rests on "oo",
  which is truthful only as "the next note's vowel" (#2). `audit/audit.md:139-146`.
- **3 Gestures:** each note drops the rig by the voice's own pitch snap (8 px for jab, 4 px for the rest), and a chord is one kick. See the motion table.
- **4 Motion craft:** blink and breath at idle; reduced motion is a still, open pose (manual). Measured below.
- **5 Truth:** the band, truss and eyes draw from `formants()`, `kIndex` and `kContour`, shared with the voice. Bite's screen taper is the opposite of its audio taper (#7).
- **6 Flat/bold:** truss 3.5–16 px, slab 1.5–12.5 px, strip 2 px. Colours: lavender, navy, amber, grey/light. That is at the four-colour limit.
- **7 Headers:** all ≤ 53.3 px wide (`headers.txt`: 327 strings); all equal the mapping except "jab" (#5).
- **8 Family:** shares the slab, strip and jolt with the family spec. Rupture now shares none of them visibly, and the README is stale (#13).
- **9 Budget:** display() 10.6k cycles worst, 0.2 % of a frame (`audit/audit.md:175`).

## Motion (bin/motion-audit)
`bin/motion-audit maul` on `c9a5d9a`; strip of the note gesture: `motion/maul/gesture.png`; all numbers: `motion/maul/motion.json` (under the evidence root).

The one machine that fails the frame budget at default: the screen is answered within the frame in code, but the device can only draw it every other pulse.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 13) | 0–1 |
| Knob → visible, note held (frames) | Bite 0, Jaw 0, Motion 0, Crush 0 | 0–1 |
| Gesture settle / overshoot | 916 ms / 12 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 19.5 / 1.21 / 0.0 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 5.5; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 11,184 / 7,085 | — |
| Stock raster + display, held median / worst | 8.57 M / 9.00 M (max@0.90s) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 30 / 30 fps | 60.06 |
| Mirror COMPLETE fps | 32.14 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S1 | T2 | **Raster stutter: Maul draws at 30 fps on the device.** The stock rasterizer needs 8.57 M cycles for a held-note frame (worst 9.00 M) against the 6.66 M frame, so the GUI skips every other panel pulse, and the real device (non-ideal memory) is slower still. Stroke blits are 3.6 M and stroke tessellation 2.8 M of it: the two mutable mouth outlines (nodes 0–1, ~1.25 M each) and the two large head ellipses (nodes 20–21, ~0.75 M each) are half. This is the clearest source of "slow chuggy". | raster row; `bin/check-stock-paths` per-path log `motion/maul/maul-probe.txt` | Polish without changing the art: fill instead of stroke where the outline is a solid shape, thinner strokes on the mouth outlines, no stroke under a same-colour fill, shrink or merge the two head ellipses into one filled shape. Target held < 4.0 M (60 fps with headroom). Evidence: `bin/motion-audit maul` raster row and `bin/check-maul-renderer-stress` before/after; rebaseline only Maul display cases. |
| M2 | S1 | T2 | Mirror: 32.1 COMPLETE frames a second, the lowest of all machines (target ≥ 55); the whole face changes tiles every frame. | `tools/perfdeep/baseline/xyscreen.json` mirror.maul | Falls out partly from the item above (fewer changing tiles when large shapes stop re-stroking); re-measure with `bin/perf-deep --check xyscreen` after it. |
| M3 | S3 | T3 | Release holds 13 frames (217 ms): after a note-off nothing changes until the family's clean-sub slab drops back to grey 0.2 s later (docs/screens/README.md, Maul/Rupture family). True to the amp release, but it reads as a late answer. | `motion.json` release_latency = 13 (Rupture identical) | Side branch (both family machines): fade the slab over the 0.2 s from the note-off frame instead of holding it. |
| M4 | S2 | T2 | Held and idle motion is sub-pixel and stepped: 19.5 moving frames/s while held with judder 1.21 (bursty), 5.5 at idle. Breathing this slow reads as hitching, not life. | held/idle rows; `maul/gesture.png` | Either make the held breath visible (≥ 1 px a frame, eased) or hold still; no motion between the two. After: held moving fps ≥ 55 with judder < 0.5, or 0. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder listing and thumbnail
- Name "Maul": one word, strong. Description: jargon (#14).
- `preview.svg` is a real idle frame: rig, 8 fangs, amber eyes, grey slab and strip
  (`thumbnail.png`, rendered with Quick Look). It reads instantly as a creature beside the
  black-and-white thumbnails. **Tool trap:** `magick` (MSVG) drops the stroked open paths, so the
  truss and strip vanish; render these previews with `qlmanage -t` or a browser.
- Builder values: Bite "2.4:1", Crush "12.0:1", Sub "50.0", Shape "punch" (#5, #10).

## Manual
**#2698 asked whether Will can learn every Maul knob from `docs/machines/maul.md`. Not yet.**
The controls table gives ranges, and the screen table is excellent on "what you see". But the
manual has no "what you hear" column, and the facts a player needs are scattered or missing. The
#2698 chat answer had most of them, from source; they belong in the manual. Add one table with a
row per knob (range · unit · what you hear · what you see), covering:

- **Bite:** 0–6 rad PM index; only half of it sounds between notes, and all of it at the bite's
  peak. It softens as 1/f above C3. Low settings are round, high ones rasp. Bite 0 is not clean:
  Crush still folds the sine.
- **Ratio:** modulator ×0.5…×8. Bite sets how much PM, Ratio which partials. ×1–2 is solid,
  ×3–4 nasal, ×6–8 metallic.
- **Jaw:** the vowel each note **opens to** (oh 350/900 Hz, ah 600/1600, eh 400/2400,
  yeah 750/3000 at Throat 0). Between gestures the mouth rests on a dark "oo" (250/600 Hz), so
  Jaw is silent after the contour unless Shape is Hold (#1, #2).
- **Throat:** ±12 st moves both formants (½× to 2×, clamped 180 Hz–6.5 kHz), not the pitch.
  Down is a bigger creature.
- **Motion:** the length of one syllable, 40 ms–2 s, log (.28s at the centre). It is not an amp
  envelope and it doesn't loop. The amp envelope must stay open to hear it.
- **Shape:** jab = an octave pitch snap plus a fast fall. Yowl rises then falls, Twice bites
  twice (the second softer) and Hold opens to a plateau at 25 % of Motion. Every shape except jab
  snaps ×1.3, about 4.5 st (12 ms). The sub never snaps.
- **Crush:** pre-drive 0–24 dB, fold 1–4.6 quarter-turns at rest (up to 7 on the bite), two-band
  squash (900 Hz, 4:1 above −12 dB, up to +18 dB lift) at depth 0.25–1, glue ×1.5–×3. At 0 it is
  the gentlest setting, not a bypass.
- **Sub:** a clean sine at the note's own pitch, 0–0.6 of full scale. Raising it also lowers
  the dirty branch (0.8 → 0.56). The dirty branch is high-passed at ~1.5× the note so the sub owns
  the fundamental, and a fixed sine feed into the drive remains at Sub 0.

Also: name Shape's first value "jab" consistently, put "Finish it on the track" and the
presets right after the table, and move Validation/Mapping changes/Evidence under them
(bar item 13).

## Status after lane #2743 (Maul half)

Lane branch `task/2743-lane-maul`; evidence under `/Volumes/2TB_WD/OPXY-SDK/private/work/2743/maul/`.

| # | Status | Before → after |
| --- | --- | --- |
| M1 | **Fixed** (fill-only band, eyes, lids, backdrop) | stock raster held 8.57 M → 5.21 M, worst 9.00 M → 6.10 M (30 → 60.1 fps both). The < 4.0 M aim is not reached: the two truss outlines are 2 × ~1.27 M (traced out and back; width barely matters, a different return route saves ~0.3 M each but would cross the face or hide under the header), the ring fills ~1.5 M, the backdrop 0.32 M. Next lever: a truss redesign (proposal only) |
| M2 | Re-measured, not fixed | `perf-deep --check xyscreen` mirror.maul: complete 32.14 → 20.02 fps, sent 36.9 → 25.3, mean 419k → 345k cycles. The rate counts frames that commit; the rig now holds still between gestures (M4), so fewer frames change and fewer commit. Not a regression in what is shown; still needs a device look |
| M3 | Deferred (T3, both family machines) | — |
| M4 | **Fixed** (hold still) | held moving fps / judder 19.5 / 1.21 → 0 / 0; idle 5.5 → 2.5 fps (blinks only); motion settle 916 → 283 ms; note/knob → visible unchanged (0 frames) |
| 1 | **Proposed** `task/2743-maul-jaw-rest` | rest = 0.25 + 0.75 × open; Jaw dead travel 40 % → 20 % (FIXED in that branch); A/B `ab/jaw-rest-*` |
| 2, 3, 12 | **Fixed** (manual commit) | `docs/machines/maul.md` Controls is one what-you-hear/what-you-see table; recipe step 4 = Hold, then LFO Jaw; fold "1–4.6 at rest, up to 7 on the bite" |
| 4 | **Partly fixed** | lids to ¾ shut at 24 dB, flecks 2–16 px, more of them. Sweep Crush row: attack 3.0 % [0.9 ×4] → 3.6 % [1.0 1.1 1.2 1.3], held 1.1 → 0.7 % (the rig now stills between gestures). The 2 %-per-quarter bar needs new art: the eyes are ~1 % of the body |
| 5 | **Fixed** | Shape label "punch" → "jab" (ids/values unchanged) |
| 6, 8 | Deferred (T3) | presets/home defaults not proposed this pass |
| 7 | Deferred (T3) | Bite taper not proposed this pass |
| 9 | **Fixed** | Throat centre "+0st" → "0st"; headers.py 327 strings, widest 53.3 px |
| 10 | Deferred (SDK) | needs `number`/`decibels` builder displays in open-xy |
| 11 | **Fixed** | Ratio labels "x0.5" … "x8" |
| 13 | Fixed d1364af | shared family section of docs/screens/README.md rewritten (lane owner) |
| 14, 15 | Deferred (T3) | description and redesign: proposal notes only |
