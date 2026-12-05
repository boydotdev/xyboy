# Hoover: sound and CPU punch list (lane L4 #2744)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Defaults −22.2 LUFS (loudest 400 ms); presets −23.2 … −20.4. Within the core's
range (−20.6). Peak −6.0. No DC to speak of (−57 dBFS worst), no retrigger or steal steps (the
oscillators run free), no zipper, voices independent. **The heaviest voice we have**: 25,635 cycles
(lfo-all-max-high), 200,578 for eight voices, and two Hoover tracks are the largest single cost in
the over-budget scenes. Display 32,613. The map and zoom screen is a Will pick: polish only.

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **CPU**: voice 25,635 → **≤ 16,000**. `layer_block<true>` 8,943 (39 %), `dirt::process` 5,933 (26 %), `ensemble_block` 5,308 (23 %) | 1 | perf-deep `lfo-all-max-high` | K #2739's helpers for the saw pair and the Drive loop (`dirt` is shared with Reese: one fix, two machines); hand loops were estimated at 19–20k, so the rest must come from the ensemble (#2) or restructuring `layer_block`'s branches (1,406 branch cycles/call) |
| 2 | Ensemble updated every 8 samples instead of every sample: about −10 cycles a sample | 3 | (#2692 idea) | Side branch `task/2744-hoover-ensemble8` with A/B; Will picks |
| 3 | **Aliasing**: Pad C6 −15.3 dB @ 4.1 kHz, C7 −11.8 dB @ 3.2 kHz; Warehouse C6 −24.6, C7 −22.7; Dominator C7 −39.7 | 2 | `range` | Likely the PWM-saw stack's resets, multiplied by the ensemble. Band-limit the saw pair at high notes (polyBLEP-style correction on the reset) or ease Morph's PWM above C5 |
| 4 | Rising C7 reads 0 dB (a line at 2.05 kHz that doesn't track pitch) | verify | `preset:Rising` | Rising's per-note pitch motion confuses the 50-cent comparison. Listen to `preset_Rising` at C7 before acting |
| 5 | Warehouse note-on step −6.4 dB re RMS | 2 (low) | `preset:Warehouse-transients.wav` | Audible only with amp attack 0. Start the saws at a zero crossing |

## Status after lane L4 (#2744, xyboy `task/2744`)

| # | Status | What happened |
| ---: | --- | --- |
| 1 | **partly fixed** | Bit-exact: voice peak 25,388 → **24,141** (−4.9 %), eight voices 198,567 → 188,591. The saw pair's constant −32768 offsets are folded out of the per-sample loop (added once into the mix), the gain product is the 1-cycle `opxy::dsp::mul32`, and the dirt noise generator's multiply too (shared with Reese). Not reached: ≤ 16,000. Two restructures were measured and reverted because they were slower on the ISS (a one-compare wrap test with a block-wide bound, +4.5 %; a two-pass Drive, +2 %): GCC's register allocation, not instruction count, now sets the cost of `layer_block` and `dirt::process`. The next step is SDK-side kernels (a saw-pair and a Drive loop in `opxy/dsp.hpp`), outside this lane. |
| 2 | deferred | Ensemble every 8 samples: not built (sound-changing, ~−640 cycles). Left for a later lane with an A/B. |
| 3 | deferred | Aliasing at C6/C7: needs a sound change with A/B; not attempted in this lane. |
| 4 | verify | Unchanged; listen to `preset_Rising` at C7. |
| 5 | deferred | Warehouse note-on step: low priority, sound-changing. |
