# Plugin review, task 2682

Will asked (#2682) for a deep code review of the new plugins: performance and sound, plus two
device bugs. Wavefile loads tables but its knobs do nothing; Spectral always ends in "Sample failed".
He then asked for the screen mirror to stay, but to be smoother on our animated screens, and for
Codex (gpt-6.1-sol) lanes to hill-climb performance on the important paths. Task 2677 was canceled;
its fixes were retained. This review covers all eleven local machines, with measured optimization
focused on the voice, spectral-analysis, display and mirror paths.

Sources: xyboy `task/2682`, SDK open-xy `task/2682`, both from task 2677's tip, so the Maul
bevel-join freeze fix is included.

## Device bugs, root causes and fixes

**Wavefile and Spectral knobs did nothing.** The cause is in stock code, which the SDK reached
through its own sample aliasing. Every owned sample engine answers "sampler" to stock's sample
predicate `0x8d5b5b38`, and three stock callers drop a sampler's engine parameters 0–7:

| Site | For a sampler |
| --- | --- |
| `8d5ab274`, parameter publisher `0x8d5ab258` | A turn writes only the live vector, never the track's saved parameter (record `+0x3864`). Stock restores the saved value over the live one, so the turn is lost |
| `8d580456`, engine/preset load | Saved parameters 0–7 reset to 0.5, so presets never applied |
| `8d58748a`, track validation | The same reset |

A synth (Wavestack) takes the other branch, which is why its knobs work. The fix, in SDK service
`sample_parameters`, adds three call hooks (`sdk_sample_parameter_kind`) that answer "no sampler"
for a machine with its own screen. It is a service of its own, and `linkKit` activates a service
only where the kit carries its objects, so OS files from earlier releases still rebuild exactly.
Proof: `tools/sample-parameter-probe.mjs` runs stock's own turn handler, setter and publisher on
the ISS. The firmware published before this task (release `20261026-211524-lscy21hs`, xyboy `2e20e20`) fails it (Wavefile and Spectral save nothing); the fixed
firmware passes it for both, exactly like Wavestack. The final probe covers all four primary
controls and all four clicked alternates and requires saved/live values to agree. It exercises
parameter publication, not a complete preset/project load through the device UI.

**Spectral: "Sample failed".** The SDK prepared every assigned sample for every analysis machine
in the build. Wavefile, after Spectral in the machine table, declined each non-wavetable WAV, and
its failure set the progress popup. Spectral's own preparation succeeded (ISS: a 1.2 s bell takes
147 M cycles and ends ready). The same design made Spectral analyse every Wavefile table first:
a 16-frame table took 404 ms on the GUI worker instead of 37 ms. The fix: the GUI snapshot already
reads each pending track's engine, so it keeps a machine mask per assigned key, and only those
machines prepare the sample. Covered by a new host test in `tests/fixtures/sample_cache.cpp` and by
`PROBE_ALSO` in `tools/sample-screen-probe.mjs`. **Open:** the audio chip has no track-to-sample
map, so it still prepares a sample for every analysis machine. That costs only time and heap
there, not a popup.

## Sound review

A fresh host scan of the integrated source rendered each synth (Hoover, 808lab, Maul, Reese,
Rupture, Wavestack) for defaults, every preset, all-0, all-1 and 12 random corner sets, at eight
notes from MIDI 24 through 108: 1,008 cases, 25,600 samples each.

- Output never exceeds the declared half-scale peak, and no case goes silent.
- Wavestack's aliasing at C4 is −53 to −57 dB per component, all above 18.7 kHz (the mip choice
  allows harmonics up to 1.25× Nyquist with a tapered top quarter). This is a narrow isolated
  spectral measurement, not proof of inaudibility across all tables, notes or playback systems.
  Earlier threshold/Hermite trials gained only 3–4 dB in that case and were not retained.
- Maul folds and phase-modulates. Below 15 kHz its aliasing is −40 dB at C5, but −21 dB at C6 and
  −14 dB at G#7 in the earlier isolated scan. High-register use deserves a listening pass;
  these sound-preserving optimizations do not add antialiasing.
- Wavestack's PWM Pad has a persistent mean around −0.023 (2.3% of full scale) across the
  tested notes. Some Hoover corner settings also show a nonzero short-render mean. A track
  high-pass can remove DC; filtering is not assumed enabled. Adding a blocker changes sound
  and was not included in this performance pass.
- Large adjacent-sample jumps and high-frequency energy occur in aggressive Hoover, Maul and
  Rupture settings. These flags alone do not distinguish designed distortion from audible clicks.
  Detuned stacks also defeat a simple harmonic-mask alias estimate. No subjective listening
  verdict is implied by the scan.

## Performance results

All cycle counts below come from Blackfin ISS with ideal memory, not a physical OP-XY.
Audio arithmetic and saved sounds were preserved in the compared cases.

| Voice case (peak cycles / 64-sample block) | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| 808lab max | 36,911 | 17,085 | 53.7% |
| Reese max | 38,510 | 28,255 | 26.6% |
| Hoover max | 37,797 | 28,100 | 25.7% |
| Maul max | 17,876 | 16,006 | 10.5% |
| Wavestack max | 22,671 | 20,767 | 8.4% |
| Rupture max | 21,063 | 19,688 | 6.5% |

18 voice cases preserve all 921,600 eight-voice samples; native/host comparisons also pass.
The campaign uses 100 blocks with fixed controls, a C2 base and voices ascending by semitone.
It is not an exhaustive pitch/modulation/retrigger test. Wavefile shares the checked oscillator
headers, but has no separate complete voice-performance campaign here.

Spectral's 1.2-second bell analysis falls from 147,188,623 to 62,745,924 cycles (57.4% less).
Its mean voice block falls from 23,639 to 20,129 cycles (14.8% less). Sixty analysis cases and
15,360 changing-control/pitch/bank audio blocks match the original. Five native sample cases
also preserve all saved analysis/audio/frame outputs. A faster real FFT experiment changed
rounding and audible data, so it was rejected. [Spectral detail](review-spectral-2682.md).

| Display case (peak callback cycles) | Before | After |
| --- | ---: | ---: |
| Wavefile, ten warp modes | 257,023 | 116,812 |
| Wavestack, stress | 227,493 | 112,447 |
| Reese, stress | 369,171 | 252,003 |
| Hoover, stress | 75,880 | 46,313 |
| Maul, isolated display stress | 42,765 | 34,525 |
| Rupture, isolated display stress | 35,661 | 29,539 |

23,217 synth frames plus 176 Wavefile frames remain byte-identical. Settled slice/slab geometry
is retained; bounded divisions and repeated calculations are eliminated. The separate-TU
Maul/Rupture measurements matter: the old combined test harness resolves an unqualified sine
name differently from the production display adapter. Both contexts were checked separately.
[Display evidence and reproduction](screens/perf-2682.md).

Mirror work avoids scanning when the USB ring is busy: 284,411 → 290 cycles. Immediate tile
encoding reduces estimated framebuffer traffic for Reese from 264,547 to 153,415 bytes per
present. Browser presentation no longer restarts a 300 ms hold on each incomplete animation
burst: the same simulated Reese stream uploads 50.05 times/s instead of 2.63, and Maul 44.78
instead of 11.59. These are browser texture uploads, not coherent device frames or measured
USB/device FPS. The packet budget now includes FRAME itself. [Mirror benchmark](xyscreen/benchmark.md).

## Remaining findings, ordered by practical importance

1. **Hardware CPU headroom is still unqualified.** Hoover/Reese heavy voices remain around 28k
   cycles; Spectral's attack variant reaches 30,466 and Wavestack's LFO case 24,080, above the
   repository's 24k caution target. Full-system load includes stock filters, effects, memory
   stalls and interrupts. Prioritize a dense multi-track test with the Projects CPU meter.
2. **The audio chip still analyzes samples for every registered analysis machine.** GUI masking
   fixes the false popup and GUI latency, but no track-to-sample ownership mask crosses IPC yet.
   Extra work/storage on the audio-side file worker remains; it is not render-callback work.
3. **Mirror freshness is approximate under saturation.** Sustained incomplete uploads combine
   tiles from different instants. One pre-existing Hoover 32-bit digest collision appeared in
   both baseline and final; rotating refresh repairs it, but COMPLETE is not pixel-exact proof.
4. **DC/high-register aliasing need listening judgment.** PWM Pad's mean and Maul's high-note
   aliasing remain as described above. Output bounds alone do not establish that a patch sounds
   good. No sound-changing corrective filter was silently introduced.
5. **Patchboy capture is session state.** Captured chords live in per-track RAM until power-off,
   as documented in router.h; this pass does not add project serialization or requalify complete
   stock routing. OTT/Compactor bounded arithmetic, sidechain/gain paths and Patchboy chord-array
   bounds were reviewed, and their host tests pass. Deep native effect routing evidence remains
   the earlier task-2667 work, not a newly measured performance result.

## Integrated validation and handoff

- All eleven local machine SDK suites pass on the combined source.
- SDK public checks: 104 browser tests and 228 Python tests pass; ten private fixture tests are
  explicitly skipped. The Windows-only release verification is not available on this Mac.
- xyscreen: 67 vector checks and 19 browser tests pass.
- Full 17-machine firmware with mirror enabled builds with exact source reconstruction and
  original entry preserved. Allocation is 1,359,396 bytes within the shared reservation;
  published engine/page identities are supplied by the existing layout.
- The final stock-code probes pass all eight Wavefile/Spectral controls; GUI sample preparation
  ends ready in both directions with the unrelated machine left untouched. Wavefile's test
  table takes 36.90 ms; Spectral's bell takes about 157 ms at the modeled 400 MHz.
- Personal browser kit: independent GNU/Python parity passes for 175 selections (module, symbols,
  BSS, LDR, assets and ZIP); all selections recover in both profiling modes. Prior kits, including
  Build 1 and Build 2, are recognized; corrupt/mixed inputs are rejected.

Primary source commits: voice lane f23a39a, display lane 57c754c, Spectral lane d1494fe,
SDK bug-fix service 7691a0b, mirror SDK 47a1a70 and app 93b0d55; merged on each repository's
`task/2682`. No device installation or hardware acceptance is claimed. The live site has not
been switched during this recovered run.

Raw logs and comparisons remain outside Git under the private OPXY support directory,
`work/2682/{voice,display,spectral,mirror,integration}`. The final personal kit is under
`/Volumes/2TB_WD/todoboy/scratch/opxy-private-2682/kit` to preserve the Mini's disk reserve.
