# Wavestack: sound and CPU punch list (lane L1 #2741)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Defaults −14.6 LUFS (loudest 400 ms −14.6); presets −21.3 (Vox Lead) to −13.1
(Folded). Worst voice peak −6.0 dBFS (at the half-scale contract, never over). Voices are independent
(a voice in a chord is bit-identical to the same note alone). No tail or headroom problems. Voice peak
20,664 cycles (lfo-all); display 135,134 (chord8-ramps).

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **Zipper while turning Table**: +13.1 dB of energy on block edges (worst edge 7 dB over anything inside a block) | 2 | `sweep-table` | Tables step once per block. Crossfade the outgoing and incoming table across the block (the `crossfade` path already exists for Position) |
| 2 | **DC**: PWM Pad −33.0 dBFS, Glass Bells −34.9; Pluck −50.6, Sub Pluck −51.5, Swell −56 | 2 | `preset:PWM Pad`, `preset:Glass Bells` | Asymmetric tables (PWM, bell) carry their own offset. Remove each table's mean at import/factory build (no per-sample cost), or a one-pole DC blocker after the mix |
| 3 | **Steps on retrigger and steal**: defaults/Init Saw retrigger +0.5 dB re RMS; steal up to +6.6 (Swell), Sync Lead −4.9; 9 presets retrigger, 15 steal over −30 | 2 | `<preset>-transients.wav` at 0.093 s and 0.186 s | `start()` on a sounding voice resets phase. Keep phase on retrigger (or fade the first 32 samples). Steal: the SDK zeroes the voice, so a 1-block fade-in from the first sample. Rebaseline perf-deep `retrigger-*`/`steal-*` only |
| 4 | **Aliasing at C6/C7**: Harmonic Sweep −21.6/−20.0 dB, Sync Lead −35.2/−25.2, Vox Lead C6 −27.3 dB @ 1.2 kHz, Bit Crush C6 −32.1 @ 4.8 kHz, defaults C7 −42.9 | 2 | `range` in the baseline JSON | Pick a band-limited (mip) table by pitch at C6+; Sync/Bit Crush/Vox are warp modes adding partials above Nyquist: ease the warp above C5 as #2691 does for Maul |
| 5 | **All controls at max is nearly silent** (−62.9 LUFS; no single edge is) | 2 | `max-C3.wav` | Find the combination (Mode + Start at their ends are the likely pair). A scramble should never land on silence (opxy-fit) |
| 6 | **Note-on starts on a step**: PWM Pad −2.2 dB re RMS, Glass Bells −2.3, Wah Pad −3.5 | 2 (low) | `-transients.wav` at 0 | Only audible with amp attack 0. Start the table read at a zero crossing, or ignore if the presets set an attack |
| 7 | Rate reads dead (100 % with every other control at max) and Depth dead at defaults | fit | `sweep-rate`, `sweep-depth` | The measure is 93 ms per position, too short for a slow LFO: confirm by ear. Depth does nothing with the LFO mode off: the screen should say so (#2738) |
| 8 | Preset spread 8.2 LU (Vox Lead −21.3 … Folded −13.1); machine +5.6 LU over the core median | 3 | `presets momentary` | Level-match presets to ±3 LU; optional machine trim. Side branch `task/2741-wavestack-levels` |
| 9 | **CPU**: voice 20,664 → **≤ 15,000**. Hotspots `dispatch` 6,372 (50 %), `crossfade` 2,127, `render_table` 1,712 | 1 | perf-deep `lfo-all` | K #2739's 16×16 multiply/crossfade helpers (the parked `task/2689-sdk-primitives` measured 25,445 → 18,408 before later work) |
| 10 | **Display** 135,134 → **≤ 100,000**: `draw` 48,667, `slice_points` 20,072, `__udivsi3` 8,593 | 1 | perf-deep `display:chord8-ramps` | Divide-free slice points (reciprocal per frame), shared with Wavefile |

## Status after lane L1 (#2741)

xyboy `task/2741`. Evidence under `/Volumes/2TB_WD/OPXY-SDK/private/work/2741/ab/`.

| # | Status | What landed / why not |
| ---: | --- | --- |
| 1 | **fixed** `c547a23` | A table change morphs over 16 blocks (23 ms) from the frame that was playing. Zipper +13.1 → +2.3 dB. A/B `ab/wavestack-table-zipper/` |
| 2 | **fixed** `cba7c92` | ~7 Hz DC high-pass on the copies' sum (before gain, filter, knee). PWM Pad −33 → under −60, Glass Bells fixed; worst DC −33 → −40.4 dBFS (what is left is the high-pass settling after note-on). A/B `ab/dc/` |
| 3 | **fixed** (retrigger), **deferred** (steal) `47a8700` | A retrigger keeps the copies' phases; a new or stolen voice fades in over its first block. Every retrigger click fixed. A few steal steps remain (Swell +4.5 dB): that is the old note cut when the SDK zeroes the voice, which the machine cannot see. SDK item: a steal fade-out in the voice adapter. A/B `ab/transients/` |
| 4 | **fixed** (hard-edge warps) `72b743b`, **deferred** (rest) | sync/pwm/fold/step ease off above C5 (C5/pitch). Folded −23 → −31.8 dB, Sync Lead −25.2 → −35.3, Bit Crush −32.1 → −38.2. Formant and mirror got worse when eased, so they are unchanged. The Harmonic Sweep / Glass Bells "aliasing" sits a few Hz off true harmonics: the detuned unison copies, which the measure reads as non-harmonic (an audit limit). A/B `ab/aliasing/` |
| 5 | **deferred** | Diagnosed: the filter LFO in once/env at full closing Depth sweeps to 40 Hz, where the filter's Q14 coefficients round to about 1 LSB (`a3`) and its states stall into DC; a cutoff floor at the note (tried) still lands at −51 LUFS. The fix is a higher-precision filter (e.g. Q30 coefficients via `dsp::mul_high`), which changes every filtered sound and costs cycles: next lane, with Will's OK |
| 6 | **fixed** `47a8700` | Same change as #3: a new voice fades in over 1.45 ms. PWM Pad, Glass Bells, Wah Pad note-on steps fixed |
| 7 | fit (no change) | Measurement limit for slow LFOs; the screen lane covers what Depth/Mode show |
| 8 | **deferred** | Presets carry no level control; levelling them means changing their timbre (Warp/Position). Will's call |
| 9 | **partly** | Voice peak 20,540 → 17,851 with the four fixes' costs included (bit-exact steps: 20,540 → 16,679, −18.8%): `981ff9f` dsp helpers, `56d4f1e` + `65d0977` one-cycle `mul32`. A steady-pitch copy loop measured slower (16,898) and was dropped. Not at 15k: what is left is the copy loop itself (about 31 cycles a sample in fold/fm with 4 copies), register-starved |
| 10 | screen lane | See `docs/finish/fit/wavestack.md` M1 and the display numbers in the lane handoff |

Proposals (tier 3, side branches, not merged): `task/2741-wavestack-lfo-home` (Depth 0.75, Rate 1.0 Hz; A/B `ab/proposals/wavestack-lfo-home/`).
