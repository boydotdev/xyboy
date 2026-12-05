# Reese: sound and CPU punch list (lane L4 #2744)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Defaults (DnB) −15.9 LUFS; presets −16.8 … −13.7. +4.7 LU over the core median.
Peak −6.2. No retrigger or steal steps at defaults or presets, voices independent, tails sustain.
Voice peak 23,827 (sweep-22), the second-heaviest voice; display 45,843 (extremes). The static sum
line is a Will pick: polish only.

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **CPU**: voice 23,827 → **≤ 16,000**. `dirt::process` 6,425 (28 %), `reese::render` 5,580 (24 %), `layer_block<-3,0>` 2,013 (9 %) | 1 | perf-deep `sweep-22` | Shared `dirt` fix with Hoover; `render` has 30 divide cycles/call and 855 branch cycles to remove |
| 2 | **Aliasing**: Neuro C6 −16.8 dB @ 2.2 kHz, C7 −27.2; Mid Grit −22.4 / −25.0 dB @ 8.6 kHz; defaults C6 −40.5, C7 −37.8 | 2 | `range` | Likely Grit/Drive pushing the stack past Nyquist. Ease Grit's drive above C5 (#2691's method) |
| 3 | **DC**: Filth −46.0 dBFS | 2 | `preset:Filth` | DC blocker after the drive (`dirt`, shared with Hoover) |
| 4 | Zipper while turning Beat: +3.9 dB | 2 | `sweep-beat` | Ramp the beat-rate increment across the block |
| 5 | At max, note-on and retrigger steps −12.7 / −10.8 dB re RMS | 2 (low) | `max-transients.wav` | A one-block fade-in on start |
| 6 | Drift reads dead (90–100 %) | verify | `sweep-drift` | Drift is slow; the 93 ms test can't see it. Check by ear |
| 7 | +4.7 LU over the core median | 3 | `presets momentary` | Optional trim, side branch |

## Status after lane L4 (#2744, xyboy `task/2744`)

| # | Status | What happened |
| ---: | --- | --- |
| 1 | **partly fixed** | Bit-exact: voice peak 23,514 → **23,128** (−1.6 %), eight voices 185,922 → 183,019. Each saw's −32768 offset is folded into the mix's start value and its gain product is the plain 1-cycle multiply; the shared dirt noise generator uses `opxy::dsp::mul32`. A two-pass Drive was slower (+1.7 %) and reverted. ≤ 16,000 not reached without SDK kernels. |
| 2 | deferred | Aliasing (Grit/Drive at high notes): sound-changing, not attempted. |
| 3 | deferred | Filth DC −46 dBFS: sound-changing (shared `dirt.h`), not attempted. |
| 4 | deferred | Beat zipper: ramping the beat ratio changes every block where Drift moves it (almost every case), so it needs its own A/B lane. |
| 5 | deferred | Note-on fade-in at max: sound-changing, not attempted. |
| 6 | verify | Unchanged. |
| 7 | deferred | Level trim: optional, not proposed. |
