# Rupture: sound and CPU punch list (lane L3 #2743)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Defaults (Scrap Cannon) −16.6 LUFS; presets −18.1 … −16.0, all-max −12.5. Peak
−6.0 dBFS. No retrigger, steal or note-on steps; no zipper; voices independent; tails sustain. Voice
peak 14,866 (high-max); display 5,963. The Seismograph screen is a Will pick: polish only.

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **Aliasing at C6** on defaults/Scrap Cannon: −17.8 dB @ 5.2 kHz; Faceplate −23.7 dB @ 14.7 kHz; Laser Teeth C6 −26.9, C7 −27.2 dB @ 14.8 kHz | 2 | `range` | Likely the saturated comb and the warped saw folding above C5. Apply #2691's idea: scale the saturation drive and saw warp down with pitch above C5, so every note up to C5 stays bit-identical |
| 2 | **DC**: max −37.1 dBFS, Faceplate −40.7, Laser Teeth −42.0, defaults −44.8 | 2 | `preset:Faceplate` | Squash/saturation asymmetry. A DC blocker before the clean sub |
| 3 | Release step: −3.7 dB re RMS at defaults (2 ms modelled release) | verify | `defaults-transients.wav` around 0.255 s | Likely the Pattern gate stepping near the release point, not the release itself. Listen; if it's the pattern gate, its edges want a few-sample ramp (tier 2) |
| 4 | Metal reads 80 % dead at defaults (40 % with the others at max) | 2 / verify | `sweep-metal` | Most of Metal's travel moves the comb's teeth, which level and brightness barely see. Confirm by ear; if it is flat, it's a taper fix |
| 5 | **CPU**: voice 14,866 → **≤ 14,000**. `finish` 3,779 (27 %), `render` 3,386 (24 %), `comb_pass` 2,943 (21 %) | 1 | perf-deep `high-max` | K's 16×16 multiply in `comb_pass`/`finish` |

## Status after lane #2743 (Rupture half)

Lane branch xyboy `task/2743-lane-rupture`; numbers vs Build 8.5 (b95f598).

| # | Status | Result |
| ---: | --- | --- |
| 1 | **Proposed** (T3, side branch `task/2743-rupture-alias-c5`) | Above C5 the drive's boost falls as 1/f and the warp as 1/f²; C5 and below bit-identical. Aliasing: defaults C6 −17.8 → −18.7 dB, Laser Teeth C6 −26.8 → −30.4, C7 −27.1 → −35.5; Faceplate unchanged (−23.3). Verdict on the defaults' C6 line: it is mostly Tear's pitch sweep inside the 46–232 ms analysis window (Tear 0: −62.8 dB), not folding, so drive/warp scaling cannot remove it. A/B: `work/2743/rupture/ab/alias-c5-*`. Voice peak 13,953 on that branch. |
| 2 | **Fixed** (ac26f96, 4ab6847) | One-pole DC blocker on the dirty branch, the shared Maul/Rupture design (pole 1 − 2⁻¹⁰, Q29 state, reset per note). DC max −37.1 → −58.0 dBFS; defaults −44.8 → −76.6, Faceplate −40.7 → −80.0, Laser Teeth −42.0 → −81.1. The `max` setting's −58 is slow gesture drift below the pole in the first 100 ms (fitted DC −56.9 after removing the fundamental), not a static offset; no new clicks. |
| 3 | **Verified, not a defect** | Not the Pattern gate (Slam has one strike; the steal's strike is still sounding). The raw output has a 0.47 step at exactly the modelled release sample: the G3 saw's own wrap edge, which recurs every 3.5 blocks; the metric's reference window happened to hold only smaller edges. No ramp needed. |
| 4 | **Verified, not dead** | Harmonic spectra (40 partials, C3, strike and tail windows) move 1.1–1.9 dB on average and 5–9 dB on single partials per 20 % of Metal, evenly across the travel: Metal reshapes the comb's teeth, which level and brightness don't see. No taper change. |
| 5 | **Fixed** (T1, 7 commits, bit-exact) | Voice peak 14,782 → 13,370 bit-exact (mul32, reciprocal divides, packed band tops + dual MAC, leading_zeros, saturating-shift clamps), 13,884 with the DC blocker. `bin/xyemu compare`: mean 12,883, max 13,533, native = host. |
