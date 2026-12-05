# Wavefile: sound and CPU punch list (lane L1 #2741)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Rendered with a 256-frame Serum table (`serum-256` from the perf corpus).
Defaults −19.9 LUFS; presets −22.0 (FM Growl) to −14.0 (Folded). Worst peak −8.5 dBFS. Voices
independent; tails fine except Sub Pluck, which settles on its sustained sub (by design). It shares
Wavestack's engine, so items 1–4 likely have one fix for both. Voice peak 19,810 (sweep-02); display
115,632; table preparation 42.3 M cycles (106 ms) for 256 frames.

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **DC**: FM Growl −31.3 dBFS, Glass −32.6, Bend Pad −42.4, Formant Vox −46.5, Sync Lead −58.4 (9 settings over −60) | 2 | `preset:FM Growl`, `preset:Glass` | The source table is DC-free, so the warp modes (FM, asym, bend) make it. A DC blocker after warp, or per-mode offset correction |
| 2 | **Steps on steal, retrigger and note-on**: Super steal +6.4 dB re RMS; Bend Pad retrigger +3.4, steal +2.1; note-on defaults +1.8, FM Growl +2.6 (12–13 presets each over −30) | 2 | `-transients.wav` | As Wavestack #3: keep phase on retrigger, fade in after a steal. Defaults start on a step: start at a zero crossing |
| 3 | **Aliasing at C6/C7**: Sync Lead −28.8/−24.6 dB, Mirror Sweep C6 −35.4, Bend Pad −40.2/−38.2, Crush C6 −41.5 @ 3.6 kHz; defaults C7 −42 | 2 | `range` | As Wavestack #4 (mip selection + easing the warp above C5) |
| 4 | **Zipper while turning Warp**: +3.2 dB | 2 | `sweep-warp` | Ramp the warp amount across the block |
| 5 | Mode does nothing at defaults (every option renders identically, because Warp is 0); Start dead at defaults; Rate/Depth as Wavestack | fit | `edges` | Screen/header should show that Mode needs Warp (#2738). Confirm Rate by ear |
| 6 | All controls at max is quiet (−34.9 LUFS) | 2 (low) | `max-C3.wav` | As Wavestack #5 |
| 7 | Preset spread 8.0 LU (FM Growl −22.0 … Folded −14.0) | 3 | `presets momentary` | Level-match; side branch `task/2741-wavefile-levels` |
| 8 | **CPU**: voice 19,810 → **≤ 15,000**. `wavestack::dispatch` 8,672 (55 %), `render_sample` 2,665, `filter_block<false>` 1,803 | 1 | perf-deep `sweep-02` | Same helpers as Wavestack |
| 9 | **Display** 115,632 → **≤ 100,000**: `wavefile::display` 46,023, `slice_points` 22,412, `__udivsi3` 5,478 | 1 | perf-deep `display:default-waveedit-64x256` | Shared with Wavestack #10 |

## Status after lane L1 (#2741)

xyboy `task/2741`. Evidence under `/Volumes/2TB_WD/OPXY-SDK/private/work/2741/ab/`. Shared engine: see `wavestack.md` status for the mechanism of each fix.

| # | Status | What landed / why not |
| ---: | --- | --- |
| 1 | **fixed** `cba7c92` | DC high-pass on the copies' sum: FM Growl −31.3, Glass −32.6, Bend Pad, Formant Vox, Sync Lead all fixed; worst DC −40.3 dBFS. A/B `ab/dc/` |
| 2 | **fixed** (on, retrigger), **deferred** (steal) `47a8700` | Retrigger keeps the cycle; a new voice fades in. Formant Vox +5.5, Bend Pad +4.2, FM Growl +3.1, Super steal +6.4 fixed. Swell steal +6.3 remains: the SDK cutting the old note (wavestack #3). A/B `ab/transients/` |
| 3 | **fixed** (sync), **deferred** (rest) `72b743b` | Sync eases off above C5: Pluck C7 −23.3 → −35.3 dB, Sync Lead C6 −28.8 → −32.4, Crush fixed. Mirror Sweep / Formant Vox unchanged (see wavestack #4) |
| 4 | **deferred** | +3.2 dB against a 3 dB bar. A per-sample Warp ramp needs the per-block warp constants (divisions) per sample; four 16-sample steps would cost about 3 more divisions a block. Not worth it for 0.2 dB over |
| 5 | fit | Screen/defaults: proposal `task/2741-wavefile-warp-home` (Warp 0.25) |
| 6 | **deferred** | Shares wavestack #5's filter-precision cause |
| 7 | **deferred** | As wavestack #8 |
| 8 | **partly** | Voice peak 19,686 → 17,096 with the fixes' costs (bit-exact steps 19,686 → 16,650, −15.4%) |
| 9 | screen lane | |

Proposals (tier 3, not merged): `task/2741-wavefile-warp-home` (Warp 0.25 and Init's Warp 0.25; A/B `ab/proposals/wavefile-warp-home/`).
