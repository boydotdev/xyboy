# Core machines and SDK services: fit notes
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5), open-xy `task/2733` `6ff4883`, core machines
at `~/Library/Application Support/OPXY-SDK/core-machines/machines/` (read-only), by #2738.
Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/core/`.

**Verdict.** The six upstream core machines set a modest, consistent bar: four one-word knobs,
unitless 0–100 captions, a single small illustration, and short evocative builder lines. Our
machines already beat them on header units and truth, but not always on calm. The three SDK
services work and are honest. All three read as engineering beside stock: Mother Ducker's
defaults sit below the level the ISS measures on a stock track, auxfx FX III/IV is
undiscoverable and starts SDK effects at 50 % (Compactor goes silent), and the mirror's
smoothness has never been measured on the device. First: fix auxfx's 50 % seeding, then get
one device STATS report from the mirror.

## Core machines (the reference bar; audit only, not changed)

**fm2op (2op FM, engine 34).** Four knobs: Ratio · Amount · Feedback · Decay. Ratio uses
interpolated anchors 0.5–16; the others are square or exponential laws, the right tapers for FM
depth. The captions are 0–100 integers without units (Ratio keeps its fraction), so the core bar
for rule 7 is lower than ours. Four presets in one voice (Glass, Hollow, Tine, Grit). Screen: two
orbiting rings, a quiet, small hero with lots of black. Feedback roughens the rings evenly
(0.1–0.5 % per quarter). Ratio barely registers: in the held sweep, a 0.5 % change in the first
quarter and none after it. Decay is invisible below 50 % when held and has no idle response.
Display is cheap: 24,173 cycles peak. Even the reference fails our rule 2 on half its knobs.
(`core/fm2op/sweep/sweep-held-preview.png`, `sweep.txt`; `docs/perf-deep.md:258`.)

**karplus (Karplus, engine 36).** Bright · Pick · Damp · Detune with plain-English descriptions.
The README is the best model of a manual ("thin and twangy at the bridge… round and hollow at
the middle"). Four presets in one voice (Nylon, Steel, Twelve, Felt), plus a repository device
preset with an amp release default (`presetDefaults`), the pattern our machines should follow.
Screen: a string between pegs. Waves leave the Pick point and fade by Damp; Bright sets their
height; Detune adds companion strings. Every knob owns a degree of freedom, all in one hero.
Cost is the outlier: display 876,324 cycles worst (13 % of a frame) and voice 445,150 peak
(`docs/perf-deep.md:266`, `:260`). Our host screen tool cannot build it (`kLength` ambiguous with the
tool's host; `core/karplus-host-build-error.txt`), so no sweep sheet.

**macroosc (Macro Osc, engine 26).** Model · Timbre · Color · FM Ratio, with FM Depth as the
fourth knob's alternate; this machine is the SDK's model for alternates. Model is an enum of 47
Braids four-letter codes (`csaw`, `mrph`, `zlpf`…). They fail our "no abbreviations" bar but are
the module's identity. Only two presets (Classic, Pluck), below the 4–8 bar. Screen: the model code
in four glowing 14-segment characters plus dials, a strong single idea, and very cheap (9,734 cycles
peak). Captions: whole numbers, with FM Ratio as `2.0`. The voice is 1.77× the 24k caution figure
(`docs/perf-deep.md:444`). The host tool lacks its vendor include path (`core/macroosc-host-build-error.txt`).

**timestretch (Timestretch, sample engine 35, stock drum page 7).** It has no screen of its own.
Eight lower-case controls across main and Shift: pitch, start, end, play | reverse, tempo, mode,
volume. The enums have a middle `pad` position that keeps each pad's saved choice, a clever
idea that has stock feel. File-name BPM parsing and per-pad settings make it the most "product"
of the six. It has no presets (by design: pad settings). Voice 2.74× the caution figure (`docs/perf-deep.md:452`).

**ringmod (Ring Mod, FX 1).** Freq · Shape · Low Cut · Dry. It is a four-control effect, so it
keeps stock's unitless 0–100 captions and Shift fine. Freq 75 means 362 Hz, which only the README
tells you. The description pictures the sound ("from slow pulses to metallic tones"). There are no
presets and no screen (stock FX page). OTT and Compactor already beat it on captions (real
units) but lose to it on simplicity (four knobs, no Shift row to hide the key control).

**pingpong (Ping Pong, FX 8).** Size · Fine · Feedback · Dry. Size shows stock delay's note
names (`1/8 dotted`), the best stock-like caption in the SDK. Fine (±50 ms) shows the
stock normalized `50` at 0 ms, an untruthful home on a four-control effect. Dry defaults to
100 %, a sensible home for a delay. The description is again a picture of the sound. No presets.

Bar these set for ours: a one-line picture of the sound in the builder, four knobs that
explain themselves, plain-English manual rows (karplus), and one calm illustration. Ours exceed it
on unit truth and alternates. Ours fall short on calm (more ink and motion), on preset voice for
the effects, and on a device starting preset (`presetDefaults`).

## Motion (bin/motion-audit)
_Filled from the motion table._

## SDK service: Mother Ducker LFO types

Mother (bus 1–8, gain −24…+24 dB) and Ducker (thr −60…0 dB, ratio 1–60:1, atk 0.1–100 ms,
rel 5–2000 ms; Shift: bus, depth 0–60 dB). The page draws the type name (30 px), `bus n`, a
24-segment key meter (2.5 dB/segment) with a threshold tick, a 24-segment GR meter
(1 dB/segment) and a hint line. Probe re-run on the 2724 kit OS: 29/29 pass
(`core/motherducker/probe.txt`).

| # | Sev | Tier | Area | Finding | Evidence | Fix |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | S1 | T2 | Default / range | At defaults (Mother gain 0 dB, thr −24 dB) a stock voice cannot trigger the Ducker. The probe's full-velocity track peaks at −61.8 dBFS: the key reads −37.8 dB only with +24 dB of Mother gain. That is below both the −60 dB threshold floor and the key meter's floor without the gain. A player who sets kick → mother, bass → ducker sees a dark meter and hears nothing. | `core/motherducker/probe.txt` ("key −37.84 dB" at +24 dB gain); xyboy `tools/motherducker-probe.mjs:44-45` ("stock voices are quiet (about −62 dBFS)") | Confirm the device level first: on the Mother page with a full-velocity kick, read the level readout. If it reads below −40 dB, shift the scale. Make Mother gain 0…+48 dB with a default around +24, or move threshold and meter to −84…−24 dB. Re-run the probe at the defaults: GR > 6 dB. |
| 2 | S2 | T2 | Screen | "Above threshold" key segments light #FFFFFF next to below-threshold #E6E6E6, a near-invisible difference on the panel. The one thing the page exists to show (crossing the threshold) does not read. | open-xy `sdk/platform/opxy-1.2.0/motherducker.svg.fragment` (`md_palette_1` #E6E6E6, `md_palette_3` #FFFFFF); probe `key` string `…2222224444440000` | Paint below-threshold segments warm grey (#7D7D7D) and keep white above. Before/after: probe page JSON and a framebuffer frame. |
| 3 | S2 | T3 | Naming | The picker sorts "duck, **ducker**, element, **mother**…": stock's `duck` LFO sits beside our `ducker`, and the two do similar jobs differently. Presets save the type by name, so a rename is a migration. | open-xy `docs/motherducker.md:17`, `:66` | Branch: a pair that cannot be confused with `duck` (e.g. `key` / `follow`), with old names still loaded. Decide in #2748. |
| 4 | S3 | T2 | Header | Units sit in the titles (`thr dB`, `atk ms`, `rel ms`, `gain dB`, `depth dB`) with bare values (`-24.0`, `22`), while xyboy machines put the unit in the value (rule 7). Ratio shows `6.0` without `:1`, the SDK's own anchors-ratio style (`tooling/adapters.py:431`). `thr`, `atk` and `rel` are abbreviations. | `core/motherducker/probe.txt` (ducker page titles and values); `motherducker_screen.cpp:130-147` | Titles `thresh`/`ratio`/`attack`/`release`, values `-24db`, `6:1`, `0.1ms`, `22ms`. Before/after: the probe's page check strings. |
| 5 | S3 | T3 | Screen | The page is a utility readout (big text, two bar meters, a hint line). Stock LFO pages 26–30 are illustrations, and the two meters use different dB scales with the same look. | `motherducker.svg.fragment`; `motherducker_screen.cpp:120-127` | Branch: one illustration (a needle or squeezed waveform) with the GR shown in the same scale as the key; drop the hint once the Shift row is labelled. |
| 6 | S3 | T2 | Detents | The bus has 8 real detents and stops at 8 (good). Thr, depth and gain have no centre or home detent. The 0 dB Mother gain home is at 50 % with nothing to feel. | probe "Mother bus (24) steps one bus per detent"; `motherducker.hpp:45-47` | Optional: a stock-style detent at Mother gain 0 dB. |

**Status after lane L6 (#2746, open-xy `task/2746`):** #2 fixed (`0a943ef`: below-threshold key
segments #7D7D7D, white above; a Mother's level white). #4 fixed in part (`7adca80`: titles
`thresh dB`/`ratio`/`attack ms`/`release ms`/`gain dB`/`depth dB`, ratio `6.0:1`, whole-dB values;
units stay in the titles because `-24db` 56.8 px, `0.1ms` 58.8 and `100ms` 64.4 overrun the 54 px
value slot; title widths need a device look). #1 deferred: needs Will's level reading on the Mother
page with a full-velocity kick before the scale moves. #3, #5 deferred to #2748 (taste, rename is a
migration). #6 deferred (optional). Per-block cost reviewed and left: about 56 cycles per track
idle is already the stock call plus a type check. Probe: all passed (`node tools/motherducker-probe.mjs`).

## SDK service: auxfx (FX III / FX IV)

Off by default (builder Options). Shift + aux 5 / aux 4 opens the FX picker; choosing an effect
switches the track's role; choosing the same effect again restores the stock role.

| # | Sev | Tier | Area | Finding | Evidence | Fix |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | S1 | T2 | Defaults | A newly chosen effect starts with all eight controls at 50 %, not the definition defaults FX I/II get (catalog `default_params`). For Compactor that is Mode = Key: a silent return. For OTT it is Sens 64× and Dry 50 %. | open-xy `auxfx_gui.cpp:66-69`; `fit/compactor.md` #1; `fit/ott.md` #2 | Seed words 48–55 from the effect's default parameters (the table stock's own picker uses). Before/after: `tools/fxroles/auxfx-gui.mjs` words 48–55. |
| 2 | S1 | T2 | Controls | The Shift alternates of 5–8-control SDK effects cannot be reached on FX III/IV: OTT's Up/Down/Low/Sens and Compactor's Ahead/Hold/Stereo/Mode. | open-xy `docs/auxfx.md:129-131`; `auxfx_gui.cpp:104-112` (M1 turns → words 48 + (encoder & 3)) | In `sdk_auxfx_turn`, add 4 while Shift is held for effects with more than four controls, and have `sdk_auxfx_values` show 52–55. Before/after: an `auxfx-gui.mjs` check of Shift turns. |
| 3 | S2 | T3 | Discoverability | Nothing on the device says FX III or FX IV exists. The gesture is a hidden Shift + aux press, and "back to stock" means choosing the effect you already have, the opposite of what that does on FX I/II (nothing). There is no confirmation when FX III takes over the audio-out sends. | open-xy `docs/auxfx.md` "Using it" and "Not done" | Branch: a picker row "audio (stock)" / "cv (stock)" (needs the picker's list code) and a one-time toast on first switch. Until then, the builder option's help text states the gesture and the restore rule. |
| 4 | S2 | T3 | Screen | FX III/IV have no meters. With the bus-level issues of OTT and Compactor, a player cannot tell whether anything reaches the bus. | open-xy `docs/auxfx.md` "Not done" | Proposal: reuse stock's send meters for slots 11/12. |
| 5 | S3 | T2 | Labels | The role exists only in docs. No SDK hook renames the aux track, so in FX role it most likely keeps its stock name (`audio`/`cv`) above an effect page; confirm on the device. | `auxfx_gui.cpp` (no name hook; only picker, type, page, values and turn hooks) | Show "fx iii"/"fx iv" where stock draws the aux track's name. Needs a GUI hook site, so confirm the cost first. |
| 6 | S3 | T2 | CPU | Dense scenes can exceed the audio budget, which is why the option is off by default. The builder does not say what it costs. | open-xy `docs/auxfx.md` "Memory and CPU" (+1.8 % dist … +3.5 % OTT) | Builder option help: "each extra effect costs what it costs on FX I; watch the CPU meter". |

## SDK service: screen mirror (xyscreen)

Builder option, off by default; `/screen/` (tailnet). Mirror 4 (#2695) stages whole frames across
presents. COMPLETE frames per second on the ISS, 60 fps requested, 2 s animated stream per screen:

| Screen | Lane #2695 (`docs/perf-deep.md:1317-1324`) | Current baseline (`docs/perf-deep.md:465-473`) | vs ≥ 55 fps target |
| --- | ---: | ---: | --- |
| Reese | 55.3 | 60.06 | pass |
| Maul | 31.1 | 32.14 | **fail** |
| 808lab | 59.0 | 59.53 | pass |
| Hoover | 60.1 | 56.9 | pass (barely; it dropped after the Raked map) |
| Rupture | 40.0 | 57.95 | pass |
| Viper | — | 60.06 | pass (Shard storm, #2733) |
| Wavefile / Wavestack | 60.1 | 60.06 | pass |
| Patchboy | — | 0.53 | n/a (the screen rarely changes, so there is nothing to send) |
| Spectral, fm2op, karplus, macroosc, Mother Ducker page, stock pages | — | — | **not measured** |

| # | Sev | Tier | Area | Finding | Evidence | Fix |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | S1 | T2 | Device truth | Mirror 4 has never been measured on the device. The only device data is mirror 1 (419/421 frames incomplete, strips). Will's complaint ("slow, chuggy, choppy") has no device before/after. The ISS models ideal memory, and the scan's real cost is DDR. | `docs/xyscreen/device-test.md` ("No usable mirror-2 fps, latency or device cost measurement has been received"); open-xy `docs/mirror.md` "Not verified" | Ask Will for one `/screen/diag.html` → copy report on Reese and Maul with notes moving. Record presents/s, COMPLETE/s and `ring_min` here as the baseline. |
| 2 | S2 | T2 | Smoothness | Maul mirrors at 32 COMPLETE fps (target ≥ 55), half the panel rate. Its frames need 21–31 KB against the 32 KiB stage. | table above; `docs/perf-deep.md:1290-1295` | Lane: measure Maul's per-present bytes. Protocol v2 (previous-frame ops, 8–26 % fewer bytes) is the noted lever; or cut Maul's changed-tile count (its antialiased truss) on the Maul lane. Pass: COMPLETE ≥ 55 in `bin/cycles-mirror`. |
| 3 | S2 | T2 | Coverage | Spectral, the three core synth screens, the Mother Ducker page and stock pages have no mirror stream. Karplus's display alone is 13 % of a frame, a likely heavy-change screen. | `docs/perf-deep.md:465-473` (rows present); `:266` | Add `mirror:spectral`, `mirror:karplus` and a stock-page stream to `tools/xyscreen/benchmark_frames.py`, and report COMPLETE fps for every selectable screen. |
| 4 | S3 | T2 | Fidelity | The benchmark frames come from the screen tools' antialiasing and font approximation, not stock's rasterizer, so tile-change counts (and so fps) may differ on the device. | `docs/xyscreen/benchmark.md` ("not stock's pixel rasterizer") | Bake at least one stream from the stock-rasterizer probe (`docs/screens/tools.md#stock-polygon-probe`) and compare COMPLETE fps. |
| 5 | S3 | T3 | Discoverability | Off by default, with no on-device hint that it exists, and `/screen/` lives on the tailnet only. The app's "whole frames" setting can hold a transition for up to 300 ms, which reads as lag on fast knob turns. | `xyscreen/README.md` "whole frames"; open-xy `docs/mirror.md` "Choosing it" | Builder option help with the URL. Measure the hold's effect on knob-turn latency in the sim before changing it. |
