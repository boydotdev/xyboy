# Viper: sound and CPU punch list (lane L5 #2745)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Defaults (Viper Sub) −15.5 LUFS; presets −17.5 (Clean Sub) … −13.8, max −12.7.
+5.1 LU over the core median. Peak −6.1. No zipper; voices independent. Voice peak 15,353 (lfo-all);
display 11,624. Viper was in no full-OS scene: #2737 added `ours-max-8voice-viper` (110.5 % of the
block). The Shard storm screen is a Will pick: polish only.

**Lane L5 (#2745) status.** Evidence root `/Volumes/2TB_WD/OPXY-SDK/private/work/2745/viper/`.

| # | Status | Commit / branch | Result |
| ---: | --- | --- | --- |
| 1 | **fixed** (retrigger); steal **deferred** | `4698a1f` | Retrigger click FIXED: `start()` keeps a sounding voice's phase. Steal stays: the machine cannot tell a steal's destroy + initialize from a note end + fresh note (the browser preview calls destroy + initialize for every fresh note), so a carried fade-out would put stale tails on fresh notes; it belongs in the SDK voice adapter. The audit's steal numbers moved (Clean Sub +0.8 → +2.2, Dark Rumble −22.4 new) only because the stolen note's phase now runs on through the block-64 retrigger (sin 0.80 → 0.95 at the cut) |
| 2 | **fixed** | `b045cca` | The DC was Drive's DC blocker rounding down (×1/(1 − pole)), not the noise gate (Clean Sub has no noise and read −41.5). Worst DC −35.7 → −65.2 dBFS, all 8 DC findings FIXED |
| 3 | **fixed** | `f15d487` | Wider band-limiting above C5 + Drive eased as (C5/f)². FIXED Chop LFO C6, Buzz Saw C7, max C7. Left: Buzz Saw C6 (−24.1 @ 12,559 Hz) and max C6 (−21.8 @ 11,515 Hz) are harmonics 12 and 11 of C6 that stand ~14 dB over the noise, just under the line test in the +50-cent stream (detector false positives). Tonal-only C6/C7: Buzz Saw −34.7/−30.3 → −51.1/−53.1 dB |
| 4 | ok | | −26.2 dB re RMS |
| 5 | fit | `075de62`–`70dc376` | Headers now carry units (`open`/`NNx`, `wave`/`NN%`/`lfo`, `.25hz`). Rate needs Mod and Filter does nothing to a sine, by design; Filter's dead top quarter is fit #5 (proposed, `task/2745-viper-filter-taper`) |
| 6 | **deferred** | | Tier 3 and not "deep sound"; the lane's three side branches went to tapers (fit #5, #6, #8) |
| 7 | **fixed** | `509c7b1`, `725db66` | Voice peak 15,282 → 12,733 (target ≤ 14,000; the branch-free ceiling −2,452, bit-exact); display peak 11,376 → 9,822 (the display's divide calls are gone; the new headers cost ~420 back) |

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **Clean Sub clicks on retrigger (+1.2 dB re RMS) and steal (+0.8)**. A sub sine restarting at a new phase is the most audible click there is, and Viper is a mono-bassline machine | 2 | `preset:Clean Sub-transients.wav` at 0.093 s / 0.186 s | Keep the oscillator phase on `start()` of a sounding voice (legato/mono lines retrigger constantly); after a steal, start at phase 0 with a one-block fade. Rebaseline `retrigger-*`/`steal-*` only |
| 2 | **DC on every preset**: Dark Rumble −35.7 dBFS, Square Fizz −38.8, Buzz Saw −38.9, defaults −40.3, Chop LFO −41.7 | 2 | `preset:Dark Rumble` | Likely the noise's gate is never negative, so the gated noise has a mean. Subtract the gate's mean, or DC-block the noise path only (the sub stays exact) |
| 3 | **Aliasing**: Chop LFO C6 −24.8 dB @ 5.2 kHz; Buzz Saw C7 −27.6 @ 14.8 kHz; max C6 −18.9 @ 11.5 kHz | 2 | `range` | The saw/square wave above C5 and Drive on the sub. Band-limit the wave (Wave = saw/square) and ease Drive above C5 |
| 4 | Clean Sub note-on step −26.1 dB re RMS | ok | | Under the bar |
| 5 | Rate dead (100 % at defaults, 50 % with the others at max); Filter 80 % flat at defaults; Mod 40 % | fit | `sweeps` | By design: Filter does nothing to a sine (docs/machines/viper.md), and Rate needs Mod. The headers/screen should make the dependency visible (#2738) |
| 6 | +5.1 LU over the core median | 3 | `presets momentary` | Optional trim |
| 7 | **CPU**: voice 15,353 → **≤ 14,000**. `viper::render` 3,119 (26 %), `drive_sub` 2,029 (17 %), `waves<2>` 1,671 (14 %) | 1 | perf-deep `lfo-all` | K's helpers in `drive_sub`; the display's `__udivsi3` (1,534/frame) to reciprocals |
