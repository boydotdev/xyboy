# Spectral (`spectral`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/spectral/`.

**Verdict.** The DSP and the picture are truthful: tines sit at the voice's own warped frequencies and
heights, the rail is the source envelope, and the alternates' clamps follow the settings. It falls short
of the TE bar on what you meet first. Two presets park Position in a percussion's silent tail (down to
−60 dBFS), notes barely register on the screen, there is no builder thumbnail, and two headers show `%`
for a frequency and a time. Fix first: the presets' levels (Frozen Bell, Ghost Tail).

Evidence was made with the machine's own real-DSP and real-frame tools (`machines/spectral/tests/`
`fixtures.py`, `render.py`, `audit.py`; the host screen tools can't build a sample machine). It covers
`mapping-audit.json` and `mapping-sweep.png` (8 controls × 0/25/50/75/100 %, rim source),
`preset-levels.txt` (every preset on rim/bell/scrap, C4, 1 s, no LFO; script `presets_level.py`), and
`*-sheet.png`/`presets.png` (preset timelines with notes, alternates and release).

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S1 | T3 | Presets | Frozen Bell (Position 50 %) and Ghost Tail (75 %) land in a percussion's decayed tail: −48.0 / −59.8 dBFS on the rim hit, against −23.8…−34.1 for the rest (36 dB span). The screen itself says "TRY A TONAL PERCUSSION". Levels miss ±3 dB on every source (bell 6.7 dB, scrap 15.5 dB) | `preset-levels.txt` | Sheet on a side branch: Position ≤ 0.3 for both (Up/Smear carry the "tail" idea), then re-level all seven within ±3 dB on rim/bell/scrap with `presets_level.py` |
| 2 | S2 | T2 | Builder | No `machines/spectral/preview.svg`. Every synth of ours has one; only the sample machines (Spectral, Wavefile) lack it, so the builder card has no real frame of the hero | `ls machines/*/preview.svg` | Write `preview.svg` from a real ready frame (as `tools/maul/thumbnail.py` does), e.g. the Dry Source frame `dry-source.png`. Before/after: the builder card |
| 3 | S2 | T2 | Screen: notes | A note only lights the 16 tip dots: radius ×0.59→0.84 (+amp), a first-order 215 ms decay, no spring. Tines, rail and collar don't move. Reduced motion shows the "lit" dots with no note held | `display.cpp:103-106,139,160-161`; `rim-cannon-sheet.png` 0 ms vs 250 ms | Spring the tine heights ×1.00→1.08 on note-on (anticipation → impact → settle) by `elapsed`; reduced motion = unlit still. Prove with `motion-audit` rows: settle 80–250 ms, overshoot 5–20 % |
| 4 | S2 | T2 | Header | Focus shows `%`, but it moves a frequency (80 Hz → 8.19 kHz at C4; the first 12.5 % fades the bell in) | `spectral_math.h:43-48`; sweep row Focus | Header `off` at 0, else the centre from `focus_log` as `80hz`…`999hz`, `1.2k`…`8.2k` (≤ 5 chars). Before/after header table at 0/25/50/75/100 % |
| 5 | S2 | T3 | Screen | Instruction text lives on the screen permanently: "M4 > POSITION TO SCAN" (primary) and "OTT: LIFT / SQUEEZE" (alternates) at y 210 | `display.cpp:225,230`; every sweep tile | Drop both (the manual and the builder carry the tip), or show the M4 hint only until the first knob turn. Keep the no-sample prompts |
| 6 | S2 | T3 | Taper | Smear is the weakest primary: endpoint difference 0.0068 RMS (Position 0.071, Spread 0.068), level +1 dB. On screen it is only two dark-grey (#575C60) 19 px ticks beside the playhead | `mapping-audit.json` smear; `display.cpp:195-197` | Sheet: widen the reach (±12.5 % → ±25 % of the file) and draw the smeared spectrum as faint ghost heights. Brighter ticks alone would be T2 |
| 7 | S2 | T3 | Taper | Position is linear in file time. On a decaying hit the top half is near silence: RMS 0.071 / 0.033 / 0.0094 / 0.0008 / 0 at 0/25/50/75/100 % | `mapping-audit.json` position | Sheet with a squared taper (more travel on the attack). This changes saved sounds, so side branch only |
| 8 | S3 | T2 | Header | Time shows `%`. It is 0.23–8 ms attack and 12–400 ms release, linear in samples | `ott.h:27-30` | Header shows release: `12ms`…`960ms` style per `family::duration` (`12ms`, `148ms` at default 35 %, `400ms`) |
| 9 | S3 | T2 | Screen | The Time wedge is a 1 px line (path 1 at unit scale, stroke 1). Its whole travel moves its end only 44 → 27 px, and the line isn't the release time | `display.cpp:216-224`; `panel.svg.fragment` node 1 | 2 px stroke; length proportional to log(release ms). Before/after sweep row Time |
| 10 | S3 | T3 | Screen: family | OTT clamps are orange (#FF8B37), but in the family orange = heat and squash/dynamics is grey (Maul/Rupture press). The three clamps sit at x 166/240/314 and cut through the tines, not over the bands (180 Hz / 2.5 kHz crossovers fall at x ≈ 161 / 398 at C4) | `display.cpp:207-213`; `docs/screens/README.md` "Maul/Rupture family"; sweep rows OTT–Time | Sheet: grey clamps, one per band span, drawn above/below the tine field |
| 11 | S3 | T3 | Taper | Spread 1:1 (home) sits at 33⅓ %, not at a centre detent (linear 0.5–2) | `definition.json` spread; `spectral_math.h:39` | Sheet: log mapping with 1:1 at 50 %. It changes saved sounds |
| 12 | S3 | T3 | Presets | Order and voice: "Init" is a technical name. Dry Source (the most generic) comes last, and Metal Teeth (the most extreme) third | `definition.json` presets | Order Init, Dry Source, Rim Cannon, Hollow Wub, Frozen Bell, Ghost Tail, Metal Teeth; rename Init in the presets' voice |
| 13 | S3 | T2 | Manual | `spectral.md:136-138` still says knob moves don't redraw on the device ("still open"). #2682 fixed the stock sampler hook in Build 4 | `docs/device-log.md:420-421` | Replace with the Build 4 fix; see Manual below |
| 14 | S3 | T1 | Code | Dead display state: `s.travel` is advanced every frame and never read, and `s.notes.update` is never used | `display.cpp:99,107` | Remove both (frames bit-identical; `perf-deep --check` unchanged) |

## Controls
Headers are computed in `display.cpp:9-38`. Percent is `round(ctl × 100 / 32767)`, exact to the mapping. Spread
is `0.5 + 1.5 × v` to one decimal. All widths fit (`docs/device-log.md:374`).

| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Position | linear 0–1, percent | `0%` `25%` `50%` `75%` `100%` | Linear in file time; rim RMS −23 / −29.7 / −40.5 / −61.6 dBFS / silence | 20 % (arbitrary, not 0 = attack) | Playhead (green) on the envelope rail, exact `120 + pos × 240` |
| 2 | Spread | linear 0.5–2, ratio | `0.5:1` `0.9:1` `1.2:1` `1.6:1` `2.0:1` | Linear in exponent; level flat (RMS 0.0453–0.0459) | 33⅓ % = `1.0:1`, the home | Unit style `:1` is unique in the family (others `x`); tines move to the voice's warped frequencies |
| 3 | Focus | linear 0–1, percent | `0%`…`100%` | Centre linear in octaves 80 Hz → 8.19 kHz; first 12.5 % fades in. RMS 0.0452 → 0.0138 (−10 dB): reads partly as a level cut | 0 = open, home | Collar (grey brackets) appears above 0; header should be Hz (#4) |
| 4 | Smear | linear 0–1, percent | `0%`…`100%` | ±0…12.5 % of the file; RMS +1 dB over travel | 0, home | Weakest knob (#6); grey ticks ±30 px = the true reach on the 240 px rail |
| alt 1 | OTT | linear 0–1, percent | `0%`…`100%` | RMS 0.0248 → 0.0733 (+9.4 dB, includes up to 9.5 dB makeup) | 65 % | Clamp travel is scaled by OTT; makeup not drawn |
| alt 2 | Up | linear 0–1, percent | `0%`…`100%` | At Position 50 %: RMS 0.0051 → 0.0135 (+8.5 dB) | 65 % | Lower clamps rise ≤ 24 px × OTT |
| alt 3 | Down | linear 0–1, percent | `0%`…`100%` | At Position 0: RMS 0.1034 → 0.0660 (−3.9 dB). Ratio 1/(1 − 0.917 v): 1.85:1 at 50 %, 3.2:1 at 75 %, 12:1 at 100 % (even in dB removed) | 80 % (≈ 3.7:1) | Upper clamps drop ≤ 30 px × OTT |
| alt 4 | Time | linear 0–1, percent | `0%`…`100%` | Attack 0.23–8 ms, release 12–400 ms linear in samples (log would be even) | 35 % (2.9 ms / 148 ms) | Header should be ms (#8); 1 px wedge (#9) |

## Presets
RMS dBFS on the three generated sources at C4, 1 s, static (no M4 LFO). `preset-levels.txt`.

| Preset | Headers (Pos · Spread · Focus · Smear / OTT · Up · Down · Time) | rim / bell / scrap | Promises vs delivers |
|---|---|---|---|
| Init | 20% · 1.0:1 · 0% · 0% / 65 · 65 · 80 · 35 | −26.9 / −22.2 / −24.5 | Neutral start; fine |
| Rim Cannon | 12% · 1.5:1 · 42% · 4% / 90 · 80 · 95 · 15 | −23.8 / −21.7 / −22.8 | Punchy, stretched rim; delivers (best with M4 → Position, which the preset can't set) |
| Frozen Bell | 50% · 0.9:1 · 0% · 35% / 30 · 30 · 50 · 60 | **−48.0** / −28.2 / −38.2 | A frozen sustain, but mid-file is the tail on a hit: near silent |
| Metal Teeth | 27% · 1.9:1 · 70% · 5% / 100 · 95 · 100 · 12 | −31.7 / −22.2 / −28.9 | Bright, wide, crushed; delivers |
| Ghost Tail | 75% · 1.1:1 · 30% · 70% / 80 · 100 · 45 · 80 | **−59.8** / −27.6 / −32.4 | A lifted tail; 24 dB Up can't lift −60 dB enough on rim |
| Hollow Wub | 35% · 0.7:1 · 30% · 18% / 85 · 75 · 90 · 30 | −34.1 / −22.7 / −26.9 | Squeezed, hollow; wants M4 → Position (as the manual says) |
| Dry Source | 10% · 1.0:1 · 0% · 0% / 0 · 0 · 0 · 35 | −25.5 / −21.5 / −23.7 | Bypass reference; delivers |

Coverage: Position 10–75 %, Spread 0.7–1.9:1, Focus and Smear used, OTT off to full. That spans the
machine. Seven presets is within 4–8. Level and order fail (#1, #12).

## Screen
- **1 One hero:** the tine rack spans x 54–426, y 51–151 (≈ ⅔ width, half height). The rail and hint
  text take the bottom 60 px. The hint text costs the black space (#5).
- **2 Every knob a visible DOF:** Position (playhead and heights), Spread (tine spacing), Focus
  (collar and heights) are clear at every quarter (`mapping-sweep.png`). Smear is faint (#6). OTT is
  visible only through the clamp spacing, and makeup isn't drawn. Up/Down move 15–20 px at default
  OTT. Time is weak (#9).
- **3 Notes are gestures:** no (#3). Release fades the dots at 176 ms. Chords and arps restart the glow
  only, so there is no flicker.
- **4 Motion craft:** `elapsed`-driven first-order glow, no per-frame noise; idle is still
  (tines visible, dots off). Reduced motion lights the dots, which is not the true no-note pose (#3).
- **5 Truth:** strong. Heights and positions call the voice's `pair`/`focus_gain`/`spread_q15`; the rail
  is the analysed amplitude contour; smear ticks equal the real ±12.5 % reach. The clamps are
  settings, not gain reduction (stated in the code and manual).
- **6 Flat and bold:** 4 colours (cream, grey #575C60, green #8FDD6C, orange #FF8B37). Tine width
  scales with height, so short tines are hairlines (< 1 px at height 4). The Time wedge is 1 px (#9).
- **8 Families:** orange means compression here, heat elsewhere (#10). Green as the "now" accent
  (playhead, lit tips) is consistent within the screen.
- **9 Budget:** 2 paths, 54 nodes, 4 texts, 4 palette; ready display ≤ 26.9k ISS cycles
  (`docs/screens/audit/spectral.md`).

## Motion (bin/motion-audit)
`bin/motion-audit spectral` on `c9a5d9a`; strip of the note gesture: `motion/spectral/gesture.png`; all numbers: `motion/spectral/motion.json` (under the evidence root).

Instant and cheap (2.14 M); static while held.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 0) | 0–1 |
| Knob → visible, note held (frames) | Position 0, Spread 0, Focus 0, Smear 0 | 0–1 |
| Gesture settle / overshoot | 17 ms / 0 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 0.0 / 0.0 / 0.0 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 0.0; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 11,317 / 10,532 | — |
| Stock raster + display, held median / worst | 2.14 M / 2.15 M (note@0.57s) (8 circles modeled; paths only 1.84 M / 1.84 M) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 60.1 / 60.1 fps | 60.06 |
| Mirror COMPLETE fps | not measured | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S3 | T2 | The note gesture is a 17 ms fade with no spring (0 % overshoot) and the held state is still: notes don't read as gestures. | gesture row; `spectral/gesture.png` | Give the tip dots the family spring (≈ 40 rad/s, damping 0.55, ~13 % overshoot) on note-on. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder listing and thumbnail
- Name "Spectral": good, one word.
- Description: "Freeze, scrub and spread the spectrum of a WAV. Shift + Sample loads percussion; M4 to
  Position makes it speak. Alternates add three-band compression." The first sentence is in voice;
  the rest is instructions (fine for a sample machine, but long next to the others).
- Thumbnail: none (#2). The best real frame to use is `dry-source.png` or `rim-cannon.png` in the work dir.

## Manual
`docs/machines/spectral.md` has a real knob table (range, sound, display), loading steps, and
"finish it on the track" (M2/M3, a linked low track). Missing to learn every knob:
- What each header reads (Spread `0.5:1`…`2.0:1`; everything else `%`) and each default.
- Time in ms at the knob's quarters (12 / 109 / 206 / 303 / 400 ms release); Down's ratio at
  50/75/100 % (1.85 / 3.2 / 12:1); Focus centre Hz at the quarters.
- That Position's top half is the sample's tail (silent on most hits) and the useful zone is the attack.
- One line per preset (what it is for, and which want M4 → Position).
- Remove the stale "knob moves didn't redraw … still open" paragraph (#13). Move "Verification and cost"
  history under a History heading.

## Lane #2742 status (xyboy `task/2742`)

| # | Status | Commit / branch | Notes |
|---|---|---|---|
| 1 | **proposed** | `task/2742-spectral-presets` 8597f72 | Frozen Bell Position 50 → 22 %, Ghost Tail 75 → 30 %; bell-corpus spread 6.5 → 2.2 LU |
| 2 | **fixed** | 2b13bef | `preview.svg` from a real Dry Source frame, `tools/spectral/thumbnail.py` |
| 3 | **fixed** | bc1885c | Spring gesture: settle/overshoot 17 ms / 0 % → 133 ms / 8 %; reduced motion lit only while held |
| 4 | **fixed** | bb3c47f | Focus header `off`, `80hz`…`99hz`, `.10k`…`.99k`, `1.0k`…`8.2k` (`999hz` overran 54 px, so the family short form) |
| 5 | deferred | — | Tier 3 (art). Left for #2748; the M4 hint is the only on-screen pointer to the LFO setup |
| 6 | **proposed** | `task/2742-spectral-smear-reach` 44004d0 | Reach ±12.5 → ±25 %, ticks follow; dead travel 100 → 60 % |
| 7 | **proposed** | `task/2742-spectral-position-taper` cefc80a | Squared taper; default and presets re-mapped so factory sounds are unchanged |
| 8 | **fixed** | 26aba1e | Time header shows release: `12ms`…`99ms`, `.10s`…`.40s` (`400ms` overran) |
| 9 | **fixed** | 9bd5692 | 2 px wedge, slope 8 → 56 px with log(release) |
| 10 | deferred | — | Tier 3 (family colour/art), for #2748 |
| 11 | deferred | — | Tier 3; Spread's centre detent changes saved sounds. Not among the three strongest proposals |
| 12 | **proposed** | `task/2742-spectral-presets` 8597f72 | Order Clean Freeze (was Init), Dry Source, Rim Cannon, Hollow Wub, Frozen Bell, Ghost Tail, Metal Teeth |
| 13 | **fixed** | fb02801 | Manual: headers/defaults/quarters per knob, one line per preset, the #2682 redraw fix, History |
| 14 | **fixed** | c833662 | Dead state removed (bit-exact; display resource kept at 32 bytes) |
| M1 | **fixed** | bc1885c | as #3 |
| Mirror | **measured** | fafa2c0 | `benchmark_frames.py spectral` (generated bell): complete 60.06 fps, 269k / 335k cycles a frame |

Description text in the builder listing is unchanged (tier 3 wording).
