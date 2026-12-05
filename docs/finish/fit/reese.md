# Reese (`reese`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/reese/`.

**Verdict.** The sound and the static sum line Will picked are in good shape. Every knob moves
the picture, presets sit within 2.5 dB of each other, and the default is the DnB preset. The
first thing to fix is the knob a stock user reads first: it is labelled `beatr` with an `r`
unit, which fails bar 1 and differs from the `hz` the other machines use. The builder thumbnail
shows the four ribbons but none of the sub's dots (they are parked off-screen).

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S1 | T3 | Label/unit | Knob 1 reads **`beatr`** on the device, with the value `2.6r`. The fit bar names "BeatR" as a fail, and `r` is a unit no musician says. Other machines show rate as `hz` (Viper and Wavestack rate headers, e.g. `3.2hz`, `.05hz`). `2.6hz`, `0.1hz` and `12hz` all fit in 5 characters. | `definition.json:8`; `audit/audit.md` §2, §5 (destination `beatr`); `display.cpp:92-111` | Side branch: label `Beat`, header `2.6hz`. The manual (not the screen) says the number is the rate at C2 and doubles per octave. The ID `beat` and index 0 are unchanged. |
| 2 | S2 | T2 | Header truth | Beat's header comes from `kBeatCentiHz`, a 17-point linear table (`shape.h:16`, which is what the voice uses). The definition says `exponential 0.1–12`. Between the anchors they differ by up to 3.9 %, and the header differs from the definition's value by one tenth at 172 of 1,001 positions. Above 10 Hz the header **truncates**: 11.9 Hz reads `11r`. | `shape.h:16`; `display.cpp:97-100`; script result in this audit (table vs `0.1·120^p`) | Make the definition an `anchors` mapping from `kBeatCentiHz`/100 (as Stack and Hoover's Dive already are), so the builder, LFO and header agree with the voice. Round, don't truncate, above 10 (`(tenths+5)/10`). No audio change. Prove it with an `audit` header table at 33 positions. |
| 3 | S2 | T3 | Builder | The description ends "Beat: reference Hz at MIDI 36 (65.406 Hz), doubling per octave.", which is engineering text. Hoover's names its sounds instead. | `machine.json` description | Side branch: e.g. "Detuned saws beating over a clean sub, with growl: Saunderson's Reese to neuro." Put the reference-pitch fact in the manual. |
| 4 | S2 | T2 | Manual | The presets table says Filth is a "5 saw" stack. Filth's Stack is 0.85, which the header shows as **x4.4**. The table also lists Filth before Mid Grit, but the builder order is DnB, Techno, Neuro, Mid Grit, Filth. | `reese.md` Presets; `audit/audit.md` §5 | Write "4.4 saw (x4.4)" and match `definition.json` order. |
| 5 | S2 | T2 | Manual | The presets and "Finish it on the track" start at line 124, after about 95 lines of screen history (rounds 5 and 2726, two cost blocks). The doc's long second half (2658, 2669) is all history (bar 13). | `reese.md:28-137` | Keep the knob table, the screen table and Notes, then Presets and Finish it. Put rounds, costs and the keytracking derivation under one "History" heading. |
| 6 | S3 | T2 | Header/screen | The Stack header counts saws by level (x2 … x5) and leaves out the octave-down saw. At 100 % the screen draws 6 saws in 3 lanes. The doc admits it ("the octave saw is not counted"), but the header and the hero disagree. | `audit/sweep-held.png` row 2 (x5, six ribbons); `reese.md` "Stack 0 / 50 / 100 % draw 2 / 3 / 6 saws" | Either count the octave saw (x2 → x6, with a matching definition anchors change, so the label is no longer "how many saws you hear by level") or keep it and say on one line in the knob table why x5 shows six. The cheaper fix is the doc. |
| 7 | S3 | T2 | Sound taper (shared dirt) | With Reese's voice, Noise has a dead zone at 6–19 % and Squash at 0–12 % (steps 0.0–0.1 dB). Hoover's same `dirt.h` has none (0.1–0.3 dB). | `audit/audit.md` §3 | Hand it to `sound/reese.md` (#2737). Any change to `dirt.h` must keep Hoover's and Reese's copies identical. |
| 8 | S3 | T2 | Screen taper | Drive's weight is mostly spent by half (held steps 1.2 / 1.3 / 0.7 / 0.9 %). The doc says the hollow closes "by about a third". The last half adds only tremble. | `audit/sweep-held.png` last row; `audit/audit.md` §4 | Spread the 2 → 7 px ink steps over the whole travel (e.g. close the hollow at 60 %). Before/after: Drive held steps within 1.5× of each other. Rebaseline only the Drive display cases. |
| 9 | S3 | T2 | Builder | The thumbnail (`preview.svg`, from `tools/reese/panel.py`) draws the four ribbons at authored poses, but its 32 sub dots and 2 clamps sit at `matrix(1 0 0 1 640 320)`, off-screen, so the sub is missing from the picture. (Correction by the parent: an earlier draft called it solid black. That was ImageMagick dropping strokes; Chrome renders the ribbons, see `../wavestack/thumbs-row.png`.) | `machines/reese/preview.svg` (ribbon paths have points); `tools/reese/panel.py:93-95`; `wavestack/thumbs-row.png` | Generate `preview.svg` from a real frame of the hero, as `tools/hoover/thumbnail.py` does (DnB held 0.5 s, ribbons and sub dots in place). Check it in a browser, not `magick`. Fingerprints unchanged. |
| 10 | S3 | — | Builder | The builder shows "68.0" for Beat and "0.0" for Stack where the device shows `2.6r`/`x2`. That is the SDK's percent-only format. | `audit/audit.md` §2 | SDK item (`core.md`). |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Beat (`BeatR`) | exponential 0.1–12 (voice: 17-pt table) | 0.1r 0.3r 1.1r 3.6r 12r | Audio even-rising (1.5 → 3.4 dB steps). The screen shows it only as slip speed | 2.6r (= DnB) | Label/unit punch 1. Table vs exp punch 2 |
| 2 | Stack | anchors 2 → 3 → 5 saws | x2 x2.5 x3 x4 x5 | Even (0.4–0.7 dB; screen 4.1–6.1 %) | x2 (home) | Octave saw not counted, punch 6 |
| 3 | Sub | linear 0–1, percent | 0% … 100% | Even (0.4–0.8 dB; screen 1.1–1.3 %) | 50% | Clean, phase-locked |
| 4 | Grit | linear 0–1, percent | 0% … 100% | Even (0.2–0.3 dB; screen 0.9–1.5 %) | 35% | The dirt/tone knob is last, as it should be |
| 1 alt | Drift | linear 0–1, percent | 0% … 100% | Even (1.5–1.8 dB) | 15% | Alternate under the knob it deepens. Pass |
| 2 alt | Noise | linear 0–1, percent | 0% … 100% | Dead zone 6–19 % (punch 7). Screen 0.3–0.8 % | 0% | Static on the sum (#2726) |
| 3 alt | Squash | linear 0–1, percent | 0% … 100% | Dead zone 0–12 % (punch 7). Screen 1.5–2.6 %: the clamps appear from the first step | 0% | |
| 4 alt | Drive | linear 0–1, percent | 0% … 100% | Audio front-loaded (0.6–0.9 dB, then 0.1–0.4). Screen saturates (punch 8) | 0% | |

All headers equal the mapping at the five audited stops (`audit/audit.md` §2). The widest is
51.2 px (`headers.log`). Apart from `BeatR`, the labels are one real word each.

## Presets
| Preset | Headers | RMS dB | Promise vs delivery |
|---|---|---|---|
| DnB | 2.6r · x2 · 50% · 35% | −14.7 | Classic 2-saw Reese. It is also the default. Delivers |
| Techno | 0.4r · x2 · 30% · 12% | −15.5 | Slow phasing, more Drift. Delivers |
| Neuro | 4.6r · x5 · 60% · 62% | −14.6 | Full stack, most motion (5.04). Delivers |
| Mid Grit | 1.8r · x3 · 15% · 92% | −13.0 | Mid-bass, little sub, max grit. Delivers |
| Filth | 3.5r · x4.4 · 55% · 55% (+Noise 45, Squash 70, Drive 60) | −14.9 | The dirt stage. The manual says 5 saws (punch 4) |

The levels span 2.5 dB, within the bar. The names are mostly genres (DnB, Techno, Neuro) and then
two adjectives (Mid Grit, Filth). The voice is a little mixed but short and clear. Coverage: Beat
0.4–4.6r, all Stack regions and Sub from 15 to 60. Nothing uses the top of Beat (> 5r) or Drift
above 35. Order runs generic → extreme.

## Screen
- **1 One hero:** source ribbons above the sum line. The ribbons span 252 px of 480, so with the sub dots the hero is narrower than ⅔. This is the screen Will picked (static sum line, #2726): no redesign. Pass with a note.
- **2 Every knob a DoF:** Stack, Sub, Grit, Squash, Noise and Drive are visible at every quarter (`audit/sweep-held.png`). Beat and Drift live only in motion. That is by design: a still is one phase. Drive's weight saturates early (punch 8).
- **3 Notes:** two-frame landing with a 7 % overshoot on an 8 Hz spring, a slip snap at 12 Hz, and a Drive jolt (`reese.md` Notes). The motion table checks these numbers.
- **4 Motion craft:** `elapsed`-driven. Noise static is seeded on a 31 ms clock, the one sanctioned exception (`docs/screens/README.md` rule 4). The doc admits the slip strobes above about a 30 Hz effective beat (Beat near 12r above C3).
- **5 Truth:** the slip follows the voice's integer beat path and the sum is built from the voice's gains and clippers. The header is off from the definition between anchors (punch 2) and in the Stack count (punch 6).
- **6 Flat and bold:** whites and greys only, no orange since #2726. The palette holds 13 entries: 6 sum weights, 4 fade greys, grey, clamp grey and white. On screen at once that is white plus up to 4 greys, which is more than "a light and a grey" but reads as one family. Strokes are 2–7 px.
- **8 Family:** Squash clamps are grey brackets like Hoover's old jaws. Drive is no longer orange on either machine, so the dirt vocabulary is consistent: dirt changes the hero's line, never adds particles.

## Motion (bin/motion-audit)
`bin/motion-audit reese` on `c9a5d9a`; strip of the note gesture: `motion/reese/gesture.png`; all numbers: `motion/reese/motion.json` (under the evidence root).

Instant on every knob and note, 60 fps, mirror 60. The held state is "live" by design (Will's static/tremble on the sum line, reseeded on a 31 ms clock): flicker 0.054 % held is that static, not a defect.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 0) | 0–1 |
| Knob → visible, note held (frames) | BeatR 0, Stack 0, Sub 0, Grit 0 | 0–1 |
| Gesture settle / overshoot | 849 ms / live | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 60.1 / 0.25 / 0.054 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 60.1; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 45,805 / 20,839 | — |
| Stock raster + display, held median / worst | 2.88 M / 4.59 M (max@0.60s) (32 circles modeled; paths only 1.57 M / 3.09 M) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 60.1 / 60.1 fps | 60.06 |
| Mirror COMPLETE fps | 60.06 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S3 | T2 | The 32 sub dots are a third of the modeled draw: held median 2.88 M with them, 1.57 M paths only; worst 4.59 M at all-max with a chord (over the 4.0 M typical target). | raster row | Drop the 0.5 px stroke on the 1.5 px dots (fill only) and park dots the current Stack/Sub hides off-screen. After: worst < 4.0 M. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder and thumbnail
- Name "Reese". The description is technical (punch 3).
- The thumbnail shows the ribbons but not the sub's dots (punch 9). Judge thumbnails in a browser: ImageMagick drops stroked paths.

## Manual
- The knob table gives range, unit and sound for all 8 controls. The screen table gives what you see. Good.
- Missing per knob: the default.
- Beat's knob row has to explain `r` (punch 1 removes the need).
- Wrong or stale: Filth's saw count and the preset order (punch 4). Layout: punch 5.

## Status after lane L4 (#2744, xyboy `task/2744`)

| # | Status | Commit / evidence |
| --- | --- | --- |
| 1 | **proposed** | Side branch `task/2744-reese-beat-hz` (`47a504e`): label `Beat`, header `2.6hz` (widest 51.4 px). Sheets: `work/2744/ab/reese-beat-hz-A`, `-B`. |
| 2 | **fixed** | `22b1f9b` + `b92170e`: the header rounds above 10 Hz (11.9 → `12r`), and Beat's definition is a 129-point anchors mapping from `kBeatCentiHz`, so builder, LFO and header agree with the voice. No audio change. |
| 3 | deferred | Builder description rewrite (T3) not proposed. |
| 4 | **fixed** | `8c1668c`: Filth is "4.4 saw (`x4.4`)", table in builder order. |
| 5 | deferred | Manual reordering not done. |
| 6–9 | deferred | Stack count note, Drive taper, thumbnail not done. |
| 10 | — | SDK item. |
| M1 | deferred | Sub-dot stroke (raster worst 4.52 M) needs a panel/palette change; not done. |
