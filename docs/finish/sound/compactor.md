# Compactor: sound and CPU punch list (lane L6 #2746)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Send effect; measured as OTT. No zipper, no click on the mode switch, the tail is
quiet at once. Per block 16,232 (sweep-07).

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | Peak Clip aliasing at C7 −44.4 dB @ 4.3 kHz, C6 −44.1 (a −6 dBFS sine) | 2 (low) | `preset:Peak Clip` range | The clipper folds harmonics. At the bar's edge (−45): a softer knee near the ceiling, or leave it |
| 2 | Bypass mode with Dry up doubles the level (+6 dB at all-max: wet = source, plus Dry × source) | fit / 2 | `max` gain +6.0 | Either Bypass returns silence on the wet path when Dry is up, or the screen warns. Check the intended routing in docs/machines/compactor.md |
| 3 | Preset spread 16.9 LU (Soft Catch −16.9 … Key Send 0) on a hot full-send program | verify | `settings.*.level.gain` | Mostly by design (limiting a hot bus). Will's ear decides |
| 4 | Range reads dead; Ahead and Stereo 70 % | fit | `sweeps` | Range works only in Duck (doc); Ahead is a time shift and Stereo a link, which level/brightness can't see. The screen should show that Range needs Duck (#2738) |
| 5 | CPU: 16,232 per block, hold ≤ 16,500. `channel<true>` 7,275 (50 %), `run<true>` 6,440 (44 %), `__udivsi3` 475 | 1 | perf-deep | Optional: remove the divide |

**Mother Ducker** (SDK service, also L6): it runs in the OS mixer, not a machine, so it is outside
`bin/sound-audit`. Its checks stay `node tools/motherducker-probe.mjs` (bit-exact vs stock with it off,
ducking/release/bus). L6 should listen for the same failure classes there: a click when the duck engages
and zipper on its release.

## Status after lane L6 (#2746, xyboy `task/2746`)

| # | Status | Notes |
| ---: | --- | --- |
| 1 | deferred | −44.4 dB sits at the −45 bar; a knee near the ceiling changes the clipper's sound (tier 3). The soft-knee proposal covers the softer option |
| 2 | fixed (documented) | Bypass + Dry = source twice is how a send bypass works, and changing a Mode value's behaviour would change saved projects; the manual now warns (`d441194`) |
| 3 | verify | Will's ear |
| 4 | fixed (manual) / proposed | Manual states Range does nothing in Clip; `task/2746-compactor-soft-knee` gives it a Clip meaning |
| 5 | fixed (tier 1) | 16,005 → 15,860 per block (release coefficient cached, `dd71a9c`) |
| Mother Ducker | partly fixed | open-xy `task/2746`: header words (`7adca80`), meter contrast (`0a943ef`); probe all passed. Click/zipper on engage/release not separately measured (the probe checks a monotonic release to exact unity) |
