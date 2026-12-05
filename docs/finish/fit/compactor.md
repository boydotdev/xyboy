# Compactor (`compactor`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/compactor/`.

**Verdict.** The processor is exact and cheap, and its captions match the C++ at every position
checked. Fit-wise it is not yet an instrument. On FX III/IV it is silent and cannot be fixed from
the panel. On the stock send level the ISS measures (−60…−78 dBFS), every control does 0.0 dB. Its
second main knob (Range) does nothing in its default mode, and its sidechain half has been
superseded by the Mother/Ducker LFOs. Fix the FX III/IV silence first (SDK, small). Then
confirm the device bus level and re-centre Limit on it.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | S1 | T2 | SDK auxfx | Choosing Compactor on FX III/IV sets all eight words to 0x40000000. Mode = word>>29 = 2 = **Key**, which returns silence, and the Shift row (Mode) cannot be reached on FX III/IV. The new bus is silent, with no way out but another effect. | open-xy `sdk/platform/opxy-1.2.0/auxfx_gui.cpp:66-69`; `machines/compactor/fx.cpp:160-163`; open-xy `docs/auxfx.md:129-131`; `headers/captions.txt` (mode at 50 % = key) | SDK: seed words 48–55 from the catalog `default_params` in `sdk_auxfx_commit` (Mode → Clip), and expose slots 4–7 under Shift on FX III/IV. Before/after: `tools/fxroles/auxfx-gui.mjs` words 48–55, and an `auxfx.mjs` scene with Compactor on FX III returning non-zero audio. |
| 2 | S1 | T3 | Taper / range | Limit spans −60.2…0 dB, but the ISS stock send bus peaks at −60…−78 dBFS. At a −70 dBFS program, Limit/Range/Release/Ahead/Hold all do 0.0 dB in Clip and ≤ 0.8 dB in Duck, and every preset does 0.0 dB. At a normalized −6 dBFS program the default clips peaks by 14.6 dB (RMS −7.8 dB), so neither level has a home. | `taper/taper.txt`; `taper/presets.txt`; `../ott/routing/bus-level.txt` (FX II program −78.2 dBFS) | Confirm the device send level first (as OTT #1). Then, on `task/<lane>-compactor-range`, re-anchor Limit to the measured bus (e.g. −90…−30 dB, or a fixed calibrated input gain like OTT's Sens) with a default that just touches a full-velocity source's peaks. Sheet: `taper.txt` at the device level, in which Limit moves ≥ 3 dB per 1/8. |
| 3 | S2 | T3 | Controls | Range, a main-row knob, does nothing in the default mode: 0.0 dB over its whole travel in Clip ("Range affects Duck, not Clip"). In Duck it does 0.6 dB when the key exceeds the threshold. Mode, the fundamental choice, sits on Shift + white. | `taper/taper.txt` range rows; `docs/machines/compactor.md:23` | Order is permanent, so give Range a Clip meaning on a branch (e.g. knee or softness: hard clip at 25 %, soft saturation curve toward 200 %), with a sheet showing the Clip waveform per Range quarter. |
| 4 | S2 | T3 | Presets | The levels are not matched: at −6 dBFS, Soft Catch is −12.0 dB and Smooth Duck −12.7 dB against Peak Clip's −2.1 dB (a 10.6 dB spread). Key Send is silent by design (one half of a two-send recipe). Bypass is not a sound. At the bus level every preset is 0.0 dB. None can be loaded on the device ("stock loads the default"). | `taper/presets.txt`; `docs/machines/compactor.md:60-62` | Branch: 4–5 Clip/limit recipes gain-matched to ±3 dB, ordered gentle → hard. Drop Key Send and Bypass, and leave ducking to the Mother/Ducker recipe. |
| 5 | S2 | T2 | Identity | The listing says "ring-mod sidechain ducking", but `docs/recipes.md` says "Compactor is now a peak clipper/limiter on a send. For sidechain ducking use the Mother/Ducker LFOs", and the manual points ducking there too. Two of six presets and two of four modes serve the superseded role. | `machines/compactor/machine.json`; `docs/recipes.md:218-220`; `docs/machines/compactor.md:50-57` | T2 now: a description and manual lead that say what it is today (peak clip and limit on a send). T3: decide whether Duck/Key stay; their parameter values must keep working for saved projects. |
| 6 | S2 | T3 | Screen | Nothing shows whether Limit is touching the signal: no GR or clip indicator on the stock FX page. Given #2 this is exactly what a player cannot diagnose. | open-xy `docs/api.md:513` | The same SDK proposal as OTT #5 (effect telemetry → GR bar on the FX page). |
| 7 | S3 | T2 | Header | Limit's unit is `%` of amplitude, while every other level control on the platform uses dB (Ducker thr −60…0 dB) and so does the manual. The bottom quarter reads `0.1% 0.2% 0.2% 0.4%`. Captions run past the 54 px yardstick and 5 characters: Release `273.5ms` ≈81 px, Hold `95.1ms` ≈70 px, Range `153.5%` ≈68 px, Mode `bypass` ≈73 px. | `headers/captions.txt`; `headers/widths.txt`; `compactor-header-captions.png` | SDK `control_effect`: no decimal at ≥ 100 (`274ms`), `s` from 1000 ms. T3: a `db` caption kind for Limit (`-21db`). Before/after: `captions.txt` and `widths.txt`; the send-page slot width needs a device check. |
| 8 | S3 | T3 | Default | No home positions. Range's home (100 %) sits at 42.86 %, and its centre reads 112.5 %. Release defaults to 22.6 ms (15 %), Limit to 9.4 % (−20.6 dB). | `headers/captions.txt` defaults | Branch: Range exponential 0.25–4 (100 % at the centre), Release default 0 or a named 50 ms, and Limit's default from #2. |
| 9 | S3 | T3 | Builder | The description is jargon plus a brand ("inspired by Kilohearts Compactor"), and the thumbnail is the generic effect glyph shared with OTT, Ring Mod and Ping Pong. | `machine.json`; `builder/effect-glyph.png` | Branch: e.g. "Catches every peak at the sample: a hard ceiling for a whole send.", plus an `icon` path (a waveform flattened under a line). |
| 10 | S3 | T2 | Manual | It opens with history ("It preserves Will's requested name."). It has no "what you see" column, no FX III/IV note (#1), and the recipes are in positions only. Mode's Key position silencing the return is stated, but not as a warning. | `docs/machines/compactor.md:1-30` | Lead with the knob table (range, unit, hear, see), warn that Key and Bypass are not sounds on their own, and add the FX III/IV note. |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Limit | anchors 2^-10…1 (−60.2…0 dB), `percent` | 0.1%, 0.6%, 3.1%, 18.8%, 100% (= C++ to 0.1 %) | Clip at −6 dBFS: −44.9 → 0.0 dB, about 3.5 dB per 1/16, dead above 87.5 %. At −70 dBFS: dead | 65 % = 9.4 % | In Duck it is the threshold where silence is reached |
| 2 | Range | linear 25–200 %, `percent` | 25%, 68.8%, 112.5%, 156.3%, 200% | Clip: 0.0 dB. Duck at −6 dBFS: 0.6 dB | 42.86 % = 100 % | Main-row knob dead in the default mode (#3) |
| 3 | Release | power 1 s·x², `duration` | 0ms, 62.5ms, 250ms, 562.5ms, 1s (= C++ τ) | Clip: −5.8 → −11.5 dB, flat above 81 %. Duck: −2.1 → −22.4 dB, flat above 87.5 % | 15 % = 22.6 ms | The control that matters most in Duck |
| 4 | Dry | linear 0–1 (`dryParameter`) | 0%…100% | Stock mixer | 0 % | Same place as the core effects' Dry |
| S+1 | Ahead | linear 0–1.45 ms (0–64 samples), `duration` | 0ms, 0.4ms, 0.7ms, 1.1ms, 1.5ms | Shapes transients; ≤ 0.3 dB RMS (expected) | 0 | 16 captions; the manual gives samples, the header ms |
| S+2 | Hold | linear 0–100 ms (+ lookahead), `duration` | 0ms, 25ms, 50ms, 75ms, 100ms | Clip −7.8 → −9.8 dB. Duck not monotonic (−4.0…−5.6…−4.0 dB as Hold crosses the 2 Hz key period) | 0 | The caption omits the added lookahead (documented) |
| S+3 | Stereo | linear 0–1, `percent` | 0%…100% | Linked → independent (mono test signal: no change) | 0 % | Fine |
| S+4 | Mode | enum Clip/Duck/Key/Bypass | clip, duck, key, bypass (a quarter of travel each, = C++) | Even quarters | Clip | Two of four positions are not sounds (Key = silence, Bypass) |

Header = truth: all 8 match the C++ at 17 positions (`headers/captions.txt`), including Mode's
quarter boundaries (C++ `p>>29`, caption `(p>>16)*4>>15`).

## Presets
| Preset | Captions | RMS / peak vs dry, −6 dBFS | at −70 dBFS | Promise vs delivery |
| --- | --- | --- | --- | --- |
| Peak Clip | 18.8 %, release 0, clip | −2.1 / −8.5 dB | 0.0 | Delivers at normalized levels |
| Soft Catch | 6.3 %, ≈123 ms, ahead 0.7ms, hold 15ms, clip | −12.0 / −18.1 dB | 0.0 | "Soft" but the heaviest limiting of the set |
| Kick Duck | 9.4 %, 10ms, duck | −3.4 / 0.0 dB | 0.0 | Needs a key on FX I, which is now Mother/Ducker's job |
| Smooth Duck | 6.3 %, 112.5 %, 250ms, duck | −12.7 / −16.7 dB | 0.0 | The same |
| Key Send | dry 100 %, key | silent | silent | Half of a two-send recipe, not a sound |
| Bypass | bypass | 0.0 | 0.0 | Not a sound |

Coverage: two real Clip presets. The ±3 dB level bar fails (10.6 dB spread). The order mixes
modes. Source: `taper/presets.txt`. On the device only the default loads.

## Screen
Compactor has no screen. The user sees the stock FX page (page 21) with stock meters and the
header captions. Shift swaps in Ahead/Hold/Stereo/Mode (`compactor-header-captions.png`, a caption
stand-in, not a framebuffer).
- Rules 1–4: not applicable. Nothing visible answers a knob except its caption, and nothing shows
  limiting or ducking (#6).
- Rule 5 (truth): the captions are exact.
- Rule 7: Release, Hold, Range and Mode run long (#7). `%` for a level is the one unit on the
  platform that is not dB (#7).
- Family: the Ducker page meters key level, threshold and GR. Compactor's Duck mode does the
  same job with no view.

## Motion (bin/motion-audit)
No screen of its own: an effect shows the stock FX page and header captions, so there is nothing for `bin/motion-audit` to measure. Its header captions are the stock caption code (see Controls).

## Builder listing and thumbnail
Listed as **Compactor**, "Effect", controls "Limit · Range · Release · Dry · Ahead · Hold ·
Stereo · Mode", description "Per-sample peak limiting and ring-mod sidechain ducking, inspired by
Kilohearts Compactor." It has no preview and no thumbnail; the generic step glyph is the same as
OTT's (`builder/effect-glyph.png`). Beside the core effects' one-line pictures of the sound, it
reads as a spec and names another product (#9).

## Manual
`docs/machines/compactor.md` covers the encoder table with ranges, each mode's behaviour,
lookahead caveats, the bus workflow and recipes. Missing to learn every knob:
- what you see (captions only, and Limit's `%` ↔ dB: 9.4 % = −20.6 dB);
- what you hear at the real bus level, and how to tell whether Limit is acting (#2, #6);
- that Range does nothing in Clip, stated in the knob table rather than in prose (#3);
- FX III/IV: silent on selection until fixed (#1);
- history ("Will's requested name", Kilohearts research) moved below the player material.

## Status after lane L6 (#2746, xyboy `task/2746`)

| # | Status | Notes |
| --- | --- | --- |
| 1 | not mine | FX III/IV seeding: node #2750 (manual warns) |
| 2 | deferred | Needs the device send level |
| 3 | proposed | `task/2746-compactor-soft-knee`: Range = softness in Clip (≤ 100 % unchanged) |
| 4 | deferred | Preset rewrite waits on #2 |
| 5 | fixed | `d441194`: new builder line, manual leads with what it is |
| 6 | deferred | SDK effect-telemetry GR view (#2748) |
| 7 | not mine / deferred | SDK `control_effect`; a dB caption kind is SDK work |
| 8, 9 | deferred | Taste for #2748 |
| 10 | fixed | `d441194`: knob table, Key/Bypass warnings, FX III/IV note, captions, history below |
