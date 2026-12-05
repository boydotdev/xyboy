# Spectral: sound and CPU punch list (lane L2 #2742)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Rendered from the corpus `bell` source (four pooled voices, stereo out summed
for the measures). Defaults −22.6 LUFS (loudest 400 ms); presets −28.4 (Ghost Tail) to −21.9 (Dry
Source). Worst peak −8.1 dBFS. No DC (worst −64 dBFS), no zipper, voices independent, tails sustain
as designed. Voice peak 24,664 (lfo-sine-position, 4 voices); preparation 65.3 M cycles for a stereo
1.2 s sample (163 ms on the file worker; worst step 753k).

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | **Steps on retrigger and steal**: defaults/Init +3.6 / +3.1 dB re RMS; Dry Source +4.8 / +4.7; Metal Teeth retrigger +2.5 | 2 | `-transients.wav` | Restart resets every partial's phase. On a sounding voice, keep phases (or crossfade one block) |
| 2 | Aliasing at max, C6: −28.2 dB at 65 Hz | 2 (verify) | `max` range | Probably Up/Down shifting partials past Nyquist so that they wrap. Drop partials whose shifted frequency exceeds Nyquist |
| 3 | Smear and Up read dead at defaults (they are fine with the others at max) | fit | `sweeps` | Smear acts over time (the 93 ms test misses it); Up needs OTT. The screen should show the dependency (#2738) |
| 4 | Position at 1 is quiet (−37 LUFS): the end of a decaying source | note | `edge:position=1` | Expected for a bell. Nothing to do |
| 5 | Preset spread 6.5 LU: Frozen Bell −28.2, Ghost Tail −28.4 vs Dry Source −21.9 | 3 | `presets momentary` | Level-match the two quiet presets; side branch `task/2742-spectral-levels` |
| 6 | **CPU**: voice 24,664 → **≤ 20,000** (4 voices). `render_sample` 11,431 (66 %), `partial` 5,731 (33 %) | 1 | perf-deep `lfo-sine-position` | Adopt `task/2690-asm`'s partial loop through K #2739's SDK helper (measured 24,664 → 22,120), then the rest from the render loop's stack traffic (539 stack cycles/call) |
| 7 | **Preparation** 65.3 M → **≤ 50 M** cycles | 1 | perf-deep `prepare:stereo` | `task/2690-asm` butterfly kernel (−24 %) as a K helper; merge its divide-free display commits too (bit-exact) |

## Lane #2742 status (xyboy `task/2742`, open-xy `task/2742`)

| # | Status | What happened |
| ---: | --- | --- |
| 1 | **fixed** (1465dcc; test goldens re-pinned in the next commit) | A retrigger on a sounding voice keeps phases, levels, compressor and spectrum. `--compare`: retrigger 4.8 dB → none on defaults, max and all 7 presets. Steal 4.7 → 0.9 dB: the SDK adapter zeroes a stolen voice, so the old voice still ends at the steal; nothing the machine can keep. A/B `work/2742/ab/retrigger-{before,after}/` |
| 2 | **deferred: not aliasing** | The oscillators fade from 16.5 kHz and stop before Nyquist. With the compressor's saturation switched off the line is unchanged (−28.2 dB @ 65 Hz), so OTT isn't folding either. It sits in the all-max setting at Position 1 (the decayed tail, −31 LUFS) and disappears when Smear reaches further (proposal 3), so it reads as slow time-interpolation beating, not a fold. Verify by ear |
| 3 | **fixed in the manual** | The manual now says Smear acts over time and Up only lifts what OTT lets through. Proposal 3 (Smear reach) cuts Smear's dead travel 100 → 60 % |
| 4 | note | Expected; the manual says the top half of Position is the tail |
| 5 | **proposed** | `task/2742-spectral-presets` (8597f72): spread 6.5 → 2.2 LU |
| 6 | **partly done** (c095b08) | Voice 24,573 → **22,013** (target 20,000 not reached). The partial loop now runs on the SDK resonator kernel. Tried the SDK clamp/mul16/mul32 helpers in the lane setup and the compressor in its own function: each was 0.5–0.9 % slower (asm helpers are opaque to GCC's scheduler there). The rest is the compressor's per-sample loop (~4.4k): a scheduled SDK kernel for it is the next step |
| 7 | **fixed** (c095b08) | Preparation 65.3 M → **47.1 M** (target ≤ 50 M) on the SDK butterfly kernel; worst step 753k → 650k |
