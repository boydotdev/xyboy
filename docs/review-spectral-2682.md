# Spectral performance review (#2682)

The accepted changes preserve the original fixed-point analysis words, audio and display frames. They transpose and prune FFT work, stream bounded source windows, cache unchanged targets and compressor coefficients, and process oscillator pairs without changing sample arithmetic.

Blackfin ISS, four voices, 100 blocks, default controls; ideal memory at 400 MHz:

| Source | Preparation before → after (cycles) | Mean voice block before → after |
| --- | --- | --- |
| Short hit | 33,750,285 → 14,769,955 | 25,916 → 22,354 |
| 1.2 s bell | 147,188,623 → 62,745,924 | 23,639 → 20,129 |
| Loader-cap 20 s | 147,250,222 → 63,102,330 | 17,745 → 14,396 |
| Stereo | 150,644,327 → 65,691,304 | 24,766 → 21,230 |
| 48 kHz | 147,214,325 → 63,911,677 | 23,639 → 20,129 |

A fresh recovery run reproduced the bell result: 156.86 ms preparation, worst loader step 740,788 cycles (1.85 ms); voice p99 21,322 and maximum 21,523 cycles. Preparation is 57.4% cheaper and mean voice work 14.8% cheaper for this source. These are simulator results; caches, interrupts, chip transport and device timing remain unmeasured.

## Validation

- `bin/sdk test --machine machines/spectral`: all four host tests pass, including original integer PCM goldens, sound bounds, band limiting and lifecycle/display checks.
- Regenerated comparison against pre-optimization source: 60 analysis cases and 15,360 changing-control/pitch/bank audio blocks match.
- Five native WAV cases: all 25 saved analysis/audio/display output files match the baseline byte for byte. Fresh bell output also matches every baseline file.
- Integer goldens cover one-frame sources, stereo, 8–192 kHz, the 882,000-frame loader cap, and chunks of 1, 127, 2048 and 4096 frames. Sound tests cover DC removal at padded boundaries, exact silence with maximum OTT, 256 control corners, source removal/swaps and known partial recovery.

## Findings and limits

A packed real FFT proposal saves another 17–19% of preparation work, but changes fixed-point rounding and analyzed frequencies. It changed 5,719 of 6,400 hit samples and 4,601 of 6,400 48 kHz samples. It was rejected and removed from tracked source; its scratch and error measurements remain in the private task work directory.

Performance depends on controls and content. Saved native variants include an attack case with a 28,930-cycle mean and 30,466 maximum per voice, above the repository's 24,000-cycle caution target. The four-voice pool bounds this engine, but full system CPU under concurrent tracks still needs device measurement. Do not claim every control setting is below 24,000 cycles.

This lane intentionally preserves the existing sound. It does not correct the pre-existing block-middle pitch approximation or redesign partial selection. Spectral is a 16-lane timbral resynthesizer, so silence for DC sources and cancellation when stereo channels oppose each other follow the current mono analysis design.
