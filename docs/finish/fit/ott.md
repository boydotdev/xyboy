# OTT (`ott`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/ott/`.

**Verdict.** The DSP is clean and every header caption matches the C++ value it shows. As an
instrument it does not reach the TE bar yet. Whether OTT does anything depends on one Shift-row
control (Sens) calibrated against a bus level the player cannot see. At the default, normalized
material loses 19 dB, while material at the level the ISS measures on a real stock send hardly
changes and Down does nothing. Fix the level calibration first: confirm the send-bus level on the
device, then centre the detector window on it.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | S1 | T3 | Taper / default | No setting is a "home". At default Sens 256×, a −12 dBFS-peak bass is 19.0 dB quieter than dry and Up does 0.0 dB over its whole travel. At −70 dBFS (the ISS stock send bus peaks at −60…−78 dBFS) the default is +1.3 dB and Down does 0.0 dB over its whole travel. | `taper/taper.txt` (all four cases); `routing/bus-level.txt`; `docs/machines/ott.md:25-29` | Confirm the device send level first: route a full-velocity Reese at full send and read the level from STATS or a probe build. Then, on `task/<lane>-ott-calibrate`, move the threshold window (or Sens's range and default) so that the default puts Down on the measured bus peaks and Up on the tails. Sheet: `taper.txt` re-run at the device level, in which Depth, Up and Down each move ≥ 3 dB over their travel. |
| 2 | S2 | T2 | SDK auxfx | On FX III/IV every control starts at 50 % instead of the definition defaults (Sens 64×, Dry 50 %), and the Shift row (Up/Down/Low/Sens) cannot be reached there. At the bus level, Down then does 0.0 dB across its travel and no control can fix it. | `taper/centred.txt`; open-xy `sdk/platform/opxy-1.2.0/auxfx_gui.cpp:66-69`; open-xy `docs/auxfx.md:129-131` | SDK: in `sdk_auxfx_commit`, seed words 48–55 from the machine's catalog `default_params` (the values FX I/II get), and expose slots 4–7 under Shift as FX I/II do. Before/after: `tools/fxroles/auxfx-gui.mjs` shows words 48–55 = defaults and Shift turns editing 52–55. |
| 3 | S2 | T3 | Taper | Gain is linear 0–2×. The first 1/16 of travel spans −∞ to −18 dB, and the last 1/16 adds only +0.5 dB. Half the travel (0–50 %) covers −∞…0 dB and the other half only +6 dB. The caption has 21 distinct values. | `taper/taper.txt` gain rows; `headers/widths.txt` (21 distinct) | Branch `task/<lane>-ott-gain`: anchors mapping such as `[0, 0.125, 0.25, 0.5, 1, 1.41, 2]` (off, −18, −12, −6, 0, +3, +6 dB), unity kept at a named position, and 0 still silent (the manual's "Gain 0× and Dry 100 %" recipe). |
| 4 | S2 | T3 | Presets | The presets cannot be loaded on the device ("stock loads the default only"). The manual offers them as knob recipes, but all five use Sens 1× while the default is 256×. At the bus level they become static boosts (+0.6…+7.5 dB, a 6.9 dB spread, no dynamics). At −12 dBFS they span −1.0…−7.5 dB. "Bypass" is not a sound. | `taper/presets.txt`; `machines/ott/definition.json` presets; `docs/machines/ott.md:62-76` | Branch: rewrite the recipes at the calibrated Sens, gain-match them to ±3 dB, drop Bypass, and order them generic → extreme (Gentle Lift, Drum Detail, Parallel, Dubstep). T2 now: the manual says "set Sens back to your bus's value after dialling a recipe". |
| 5 | S2 | T3 | Screen | A compressor with no gain-reduction view: the stock FX page shows only stock meters. "Turn Sens up until Down catches peaks" is done blind. The SDK already draws a GR meter and threshold tick for the Ducker. | open-xy `docs/api.md:513`; `docs/machines/ott.md:29`; open-xy `docs/motherducker.md` (GR meter) | Proposal (SDK): an effect telemetry word, like the Ducker's slot `0xffff`, that the FX page draws as three band-GR bars. Sheet: a mock-up beside the Ducker page. |
| 6 | S3 | T2 | Header | Captions run past the 54 px yardstick and the 5-character rule: Sens `2940.4x` (≈72 px), Time `15.5ms` (≈70 px). Ratio captions above 100 keep a decimal (`511.9x`, `1447.9x`). The default reads `256.4x` while the DSP uses 255.3×. | `headers/widths.txt`; `headers/captions.txt` (sens rows); `ott-header-captions.png` | SDK `control_effect` (open-xy `synth_controls.cpp:179`): no decimal at ≥ 100, so `256x`, `2940x`. Before/after: `headers/captions.txt` and `widths.txt`. The send page's caption slot width is unmeasured (effects-verification "full LCD rendering unverified"); confirm it on the device. |
| 7 | S3 | T3 | Controls | `Sens` is an abbreviation, and `×` hides what it does: it moves both thresholds down by 0–72 dB. Its home (256×) sits at 66.7 % with no detent. | `headers/captions.txt` (sens: 48.1 dB at default) | Branch: label `input`. If the SDK gains a `db` caption kind (see core.md, Mother Ducker #4), show `+48db`. |
| 8 | S3 | T3 | Default | The defaults are not homes: Depth 65 %, Up 80 %, Down 85 %. | `definition.json` | Branch: Depth 50 %, Up 75 %, Down 75 % after #1's calibration, chosen on the sheet. |
| 9 | S3 | T3 | Builder | The description is a spec sheet ("Stereo-linked three-band upward and downward compression on the send buses."), and the thumbnail is the generic effect glyph shared with Compactor, Ring Mod and Ping Pong. | `machines/ott/machine.json`; `builder/effect-glyph.png`; open-xy `builder/app.mjs:454-458` | Branch: a description in the machine's voice, e.g. "Three bands squeezed from both sides: quiet detail rises, peaks flatten.", plus a `machine.json` `icon` path (three stacked bars pressed toward a centre line). |
| 10 | S3 | T2 | Manual | It opens with SDK history ("Requires the SDK 1.4 additions on open-xy task/2667"). It has no "what you see" column (the answer: the caption, nothing moves), no FX III/IV note (#2) and no caption strings. The recipe table is in knob positions only. | `docs/machines/ott.md:1-30` | Rewrite the top as the knob table (range, unit, what you hear, what you see), add the FX III/IV note, move the history under it, and add the captions next to the positions in the recipe table. |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Depth | linear 0–1, `percent` | 0%, 25%, 50%, 75%, 100% (= C++) | Even: −1.8 dB per 1/16 at −12 dBFS. At −70 dBFS the whole travel is +2.6 dB | 65 % | The best-behaved control; still not a home |
| 2 | Time | exp 0.204–20.4 ms, `duration` | 0.2ms, 0.6ms, 2ms, 6.5ms, 20.4ms (= C++ attack) | 0.7 dB over the travel at −12 dBFS, 4.3 dB at −70 | 50 % = 2 ms | Release (10 ms–1 s, 50× attack) is never shown |
| 3 | Gain | linear 0–2, `ratio` | 0x, 0.5x, 1x, 1.5x, 2x (= C++) | Cliff at the bottom: −∞ → −18 dB → −12 dB, then +0.5 dB per step at the top | 50 % = 1× | The default is a home; only 21 captions |
| 4 | Dry | linear 0–1, `percent` (`dryParameter`) | 0%…100% | Stock mixer (not measured here) | 0 % | Same role and place as Ring Mod/Ping Pong Dry |
| S+1 | Up | linear 0–1, `percent` | 0%…100% | 0.0 dB over the travel at −12 dBFS with Sens 256×; 1.8 dB at −70 | 80 % | Dead whenever Sens puts the signal above the up window |
| S+2 | Down | linear 0–1, `percent` | 0%…100% | −22 dB over the travel at −12 dBFS; 0.0 dB at −70 | 85 % | Dead at the ISS bus level with the default Sens |
| S+3 | Low | exp 0.5–2, `ratio` | 0.5x, 0.7x, 1x, 1.4x, 2x (= C++) | Even, ±3 dB | 50 % = 1× | Home at the centre; 16 captions |
| S+4 | Sens | exp 1–4096, `ratio` | 1x, 8x, 64x, 511.9x, 4096x (= C++ within 0.4 %) | Not monotonic in level by design (the window slides across the signal): +6.2 → −2.4 dB at −70 | 66.7 % = 256× | Decides whether the machine works; on the Shift row |

Header = truth: all 8 captions match the C++ mapping at 17 positions (`headers/captions.txt`;
captions re-implemented from open-xy `tooling/adapters.py:360` and `synth_controls.cpp:179-198`).
Order follows the core effects (main knob first, Dry last). Parameter order is permanent, so
Sens cannot move to the main row.

## Presets
| Preset | Settings (captions) | RMS vs dry, −12 dBFS in | RMS vs dry, −70 dBFS in | Promise vs delivery |
| --- | --- | ---: | ---: | --- |
| Gentle Lift | 25 %, 4.1ms, 0.9x, dry 0, up 50, down 60, 1x, sens 1x | −1.0 | +0.6 | "Lift" is nearly nothing at either level |
| Dubstep | 85 %, 0.8ms, 0.7x, up 100, down 100, low 1.1x, 1x | −3.4 | +7.5 | At the bus level, a static +7.5 dB boost, not OTT pumping |
| Drum Detail | 55 %, 2.6ms, 0.8x, up 80, down 70, 1x | −2.1 | +3.4 | Mild |
| Parallel | 65 %, 1.3ms, 0.4x, dry 100, up 90, down 85, 1x | −7.5 (wet only) | −0.1 | The intent is right (Dry 100 %, low Gain) |
| Bypass | depth 0 | 0.0 | 0.0 | Not a sound |

Coverage: all five sit at Sens 1×, so none spans the machine's real range at the default
calibration. Levels: 2.4 dB spread at −12 dBFS (passes ±3 dB), 6.9 dB at the bus level (fails).
Order: Gentle Lift is first (good); Dubstep, the most extreme, is second. On the device only the
definition default exists (`docs/machines/ott.md:62-64`); the builder does not list presets.
Source: `taper/presets.txt`.

## Screen
OTT has no screen. The user sees the stock FX page (page 21, shared by every SDK effect), with
stock meters and the header captions (`ott-header-captions.png` is a stand-in of the captions,
not a framebuffer). Shift swaps the header to Up/Down/Low/Sens.
- Rules 1–4 (hero, knob freedom, gestures, motion): not applicable. Nothing on screen answers a
  knob except its caption, and nothing shows the dynamics (#5).
- Rule 5 (truth): the captions are exact (above).
- Rule 7 (headers ≤ 5 characters, real units): fails for Time and Sens at many positions (#6).
  `×` as the unit for a detector offset is honest but not musical (#7).
- Family: the Mother Ducker page shows key level, threshold and GR. The two send dynamics
  (OTT, Compactor) show nothing, so the platform's three compressors read inconsistently.

## Motion (bin/motion-audit)
No screen of its own: an effect shows the stock FX page and header captions, so there is nothing for `bin/motion-audit` to measure. Its header captions are the stock caption code (see Controls).

## Builder listing and thumbnail
Listed as **OTT**, tag "Effect", controls "Depth · Time · Gain · Dry · Up · Down · Low · Sens", and
the description above. There is no thumbnail and no preview ("No browser preview for this
machine yet."; open-xy `builder/app.mjs:268-270`). The glyph is the kind's generic step icon
(`builder/effect-glyph.png`), identical for all four effects in a build. Beside Ring Mod ("from slow
pulses to metallic tones") and Ping Pong ("repeats bounce left and right, each quieter and darker"),
OTT's line reads as a datasheet (#9).

## Manual
`docs/machines/ott.md` has the encoder table (Normal/Shift, ranges, units), routing steps, the
Sens calibration rule and the recipes. To learn every knob from it, it still needs:
- what you see for each knob (the caption string and that nothing else moves), and that Time
  shows attack only;
- what you hear at the bus level, not only at the nominal −36/−18 dBFS thresholds;
- FX III/IV behaviour (controls start at 50 %, no Shift row) (#2);
- the recipes' captions, not only knob positions, and the Sens caveat (#4);
- SDK history moved below the player material (#10).

## Status after lane L6 (#2746, xyboy `task/2746`)

| # | Status | Notes |
| --- | --- | --- |
| 1 | deferred | Needs the device send level (Will); no calibration guessed from the ISS |
| 2 | not mine | FX III/IV seeding and Shift row: node #2750 (manual now warns) |
| 3 | proposed | `task/2746-ott-gain-taper` (off/−18/−12/−6/0/+3/+6 dB anchors, unity detent at 2/3) |
| 4 | fixed (T2 manual) / deferred (rewrite) | Manual: set Sens back after a recipe; recipe captions given. Recipe rewrite waits on #1 |
| 5 | deferred | SDK effect-telemetry GR view: SDK proposal for #2748 |
| 6 | not mine | SDK `control_effect` caption decimals |
| 7, 8, 9 | deferred | Taste (label, homes, description/icon) for #2748; depends on #1 |
| 10 | fixed | `d5ec652`: knob table first, FX III/IV note, captions, history below |
