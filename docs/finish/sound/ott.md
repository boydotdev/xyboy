# OTT: sound and CPU punch list (lane L6 #2746)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Send effect; measured with the perf-deep program at full send and the stock
mixer's Dry law applied. No clipping, no zipper (worst +0.1 dB), no click on any step, the tail reaches
silence immediately, no aliasing line from a −6 dBFS sine at C6/C7. Per block 19,152 (sweep-13).

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | Level across presets spans 22.6 LU: defaults −20 dB vs the input, Gentle Lift −1.5, Dubstep −5.5, Parallel +2.6, Bypass 0 | verify / 3 | `settings.*.level.gain` | Default Sens is 256×, which assumes quiet stock send levels (docs/machines/ott.md); on this hot full-send program it compresses hard. Not a defect by itself. Will's device check: at a normal send level, does the default preset land near Bypass loudness? If not, a tier-3 makeup/Sens default proposal |
| 2 | **CPU**: 19,152 → **≤ 18,500**: `block<false>` 10,742 (56 %), `band` 7,822 (41 %), `__udivsi3` 310 | 1 | perf-deep `sweep-13` | 64-frame passes (−3.8 %, bit-exact): needs K #2739's audio stack budget (stack doubles to about 1.9 KB). Remove the divide in the block path |

## Status after lane L6 (#2746, xyboy `task/2746`)

| # | Status | Notes |
| ---: | --- | --- |
| 1 | deferred (device) / proposed in part | Needs Will's send-level reading; Gain-taper proposal on `task/2746-ott-gain-taper` |
| 2 | fixed (tier 1) | 19,152 (audit) / 18,970 → 18,269 per block: Time's coefficients cached (`f878ae9`) and one 64-frame pass (`3838617`). Stack bound 1,048 → 1,840 bytes, under what Build 8.5 already ships (Reese 2,704, Wavefile 2,660, Wavestack 2,576, core Macro Osc 1,872; live release compile-report.json) |
