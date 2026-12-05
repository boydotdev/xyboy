# Maul: sound and CPU punch list (lane L3 #2743)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** The loudest of our machines: defaults −13.6 LUFS (loudest 400 ms), presets −13.6
… −12.7, all-max −9.2. Peak −6.0 dBFS (on the contract). No clicks at retrigger or note-on, no zipper,
voices independent. Voice peak 13,188 (sweep-20), already under the SDK aim. Display 11,269. The screen
is still the old art (#2722 was canceled); that is the fit lane's question.

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **Aliasing at high notes on every preset**: defaults/Jawbreaker C6 −21.8 dB @ 1.19 kHz, C7 −17.5 dB @ 12.7 kHz; Acid Goblin −26.9 / −20.3; Double Bite −28.8 / −18.8; max −30.4 / −18.2 | 2 | `range`; `task/2691-maul-alias` A/B WAVs in #2691's thread | Land `task/2691-maul-alias` (cb0218a): Crush's drive and fold ease off above C5; up to C5 bit-identical; C6 Jawbreaker −21 → −58 dB. Rebaseline only perf-deep cases with notes above C5 (`high-*`, `wide-*`, `steal-*`, sweeps that draw them); name them. Re-run `--compare`: both range items must read FIXED |
| 2 | **DC**: Acid Goblin −40.6 dBFS, Double Bite −54.1 | 2 | `preset:Acid Goblin` | Asymmetric fold/squash. A DC blocker in `finish` (before the clean sub, so the sub stays exact) |
| 3 | Step on steal at max: +0.1 dB re RMS | 2 (low) | `max-transients.wav` | A one-block fade-in after a steal |
| 4 | Jaw reads 40 % dead at defaults, 70 % with the others at max | verify | `sweep-jaw` | Jaw moves formants, which this measure (level + brightness) barely sees. Confirm by ear; if it is really flat, it's a taper fix (tier 2 "dead travel") |
| 5 | +7.4 LU over the core median: Maul is the hottest machine | 3 | `presets momentary` | Optional trim, side branch `task/2743-maul-level` |
| 6 | **CPU**: voice 13,188 → **hold ≤ 13,200** (#1 must not add per-sample cost). `maul::render` 9,671 (74 %), `finish` 3,327 (26 %) | 1 | perf-deep | K's helpers in the render loop are optional headroom |

## Status after lane #2743 (Maul half)

Lane branch `task/2743-lane-maul`; numbers from `bin/sound-audit --machine maul --compare` against
the b95f598 baseline and `bin/perf-deep --check maul`.

| # | Status | Where | Before → after |
| ---: | --- | --- | --- |
| 1 | **Proposed** (tier 3; changes sound above C5) | side branch `task/2743-maul-crush-c5` (cb0218a ported) | Jawbreaker C6 −21.8 → −53.2 dB, C7 −17.5 → −48.6; Acid Goblin −26.9/−20.3 → −39.8/−44.1; Double Bite −28.8/−18.8 → −39.0/−37.2; all-max C6 −30.3 → −18.9 (PM-bound). Up to C5 bit-identical; voice peak +1.9 % (per-block udiv on high notes). A/B: `work/2743/maul/ab/crush-c5-*` |
| 2 | **Fixed** (commit "DC blocker on the dirty branch") | `engine.cpp` `finish` | DC −40.6 → −70.8 dBFS worst (Acid Goblin −79.8, Double Bite −70.8); FIXED ×2, no NEW; transients unchanged |
| 3 | Deferred | — | +0.1 dB steal step at all-max is far under the −30 dB bar and moved to −0.6 with the jaw-rest proposal; no cheap clean fix worth a sound change |
| 4 | **Verified, proposed** | side branch `task/2743-maul-jaw-rest` | Ear-proxy (third-octave spectra, Jawbreaker C2, Jaw 0 vs 1): attack 6.5 dB rms apart, held (0.4–0.9 s) only 2.9 dB, so Jaw is live in the gesture and weak after it (the rest "oo"). Proposal: dead travel 40 %/70 % → 20 %/none (FIXED), held 2.9 → 5.3 dB |
| 5 | Deferred (tier 3) | — | Level trim not proposed this pass; Maul stays the hottest machine (−13.6 LUFS momentary) |
| 6 | Held within 2.5 % | — | voice.render 13,167 → 13,495 (+2.5 %, the DC blocker's 4 ops/sample; a bit-exact tanh-index rewrite measured slower and was dropped). Display 11,200 → 11,121 |
