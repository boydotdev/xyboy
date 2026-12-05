# Spectral — implementation and mapping evidence (#2666)

Built on xyboy Build 3 `f277b28` and open-xy `0f1a417`. The SDK task branch is
unchanged: the existing SDK 1.3 sample service supplies loading, preparation,
cache ownership, project paths, alternate controls and pitch/envelopes.
Spectral is **engine 48 / page 96**. All 14 previously published identities and
all other machine source/parameter vectors remain unchanged. The sibling
#2667 owns FX11/21; this synth has no dependency on its implementation.

The [instrument guide](../../machines/spectral.md) explains the reference,
loading, musical controls, presets and deliberate synthesis limits.

## Final native measurements

BF707 ISS, 400 MHz, 44.1 kHz, 64 samples/block, **ideal memory**. Four pooled
voices across all Spectral tracks. These are callback measurements, not a
whole-OS or hardware CPU qualification.

| Measurement | Final result |
|---|---:|
| Default audio, mean / p99 / maximum per voice block | 37,174 / 39,023 / 39,145 cycles |
| Worst audio across 29 cases | **59,073 cycles** |
| Four times that maximum / 580,499-cycle block budget | **236,292 cycles / 40.7%** |
| Maximum prepared file, 882,000 frames | 147,251,608 cycles / **368.13 ms** |
| Worst preparation step across cases | 1,188,253 cycles / **2.971 ms** |
| Maximum ready-display callback | 26,922 cycles / **0.0673 ms** |
| Built SDK adapter, six requests into four voices | 52,384 maximum callback cycles |
| Audio callback static stack report | 256 bytes |

The file worker performs up to 192 FFT steps, including selection and
normalization. It runs independently on each chip as required by the cache;
there is no audio-callback FFT or file access. Disk read/decode time is extra.
Four voices leave meaningful measured headroom, but stock mixing, effects,
interrupts and cache misses still consume it. Increasing polyphony is not
justified by these measurements.

Native memory (compiler `sizeof` and final link report):

| Allocation | Bytes |
|---|---:|
| Voice DSP state | 236 (host ABI: 240) |
| One preparation scratch object | 24,692 (host ABI: 24,704) |
| Maximum immutable prepared bank | **12,320** (3,080 words) |
| Spectral initialized code/data | 32,076 |
| Spectral static state, including SDK-generated adapters/screens/preparer | 64,108 |
| Spectral machine contribution | **96,184** |
| Single-machine package including shared SDK | **170,312** |
| All 15 machines, existing core + xyboy + Spectral | **1,285,012 / 2,097,152** reserved bytes |

The 256 KiB per-engine analysis allowance can retain 21 maximum-sized banks,
subject to the SDK's shared 2 MiB analysis heap and 256-entry cache. This heap
is separate from the code/state reservation above. Source PCM still belongs
to stock: a maximum 16-bit file costs 1,764,000 mono or 3,528,000 stereo bytes,
plus stock bookkeeping. Sample banks are shared across voices, not copied per
note. Heap limits can produce a loading failure, shown by the screen.

## Executed checks

- `bin/sdk test --machine machines/spectral`: three host tests, preview ABI,
  fixed memory, control/pitch ownership, bounded output, lifecycle, release/panic
  and retained drawing smoke tests pass. The main DSP test also passes UBSan.
- Preparation with 4096- and 127-frame chunks produces identical words. Known
  sine peaks, mono/stereo averaging, changed/removed/pending samples, silence
  and DC (including padded file edges), invalid length/rate and all 256 eight-
  control endpoint combinations pass. Another 600 changing-control blocks
  vary incoming pitch samples and verify half-scale bounds.
- `tests/native.py`: **29 cases at four voices**, covering defaults, all-zero,
  all-max, high-note alias rejection, a 20-second file and every control at
  0/½/1. Analysis and audio match the host bit-for-bit. Each case runs a
  16-call primary/alternate and note/held/release display sequence; its final
  retained frame matches the host bit-for-bit. No unsupported native helpers.
- The full 15-machine firmware build preserves every live identity, stock
  entry point and checked patch boundary; its fresh-source rebuild matches.
  The single-machine personal browser kit passes GNU/Python link parity,
  assets/ZIP verification, both profiling modes and corrupt/mixed input
  rejection. No builder was published and no firmware was installed.
- The full-build stock-controller probe confirms M1 page 96, all four primary
  destinations, all four alternates and **Shift's 1/10 fine steps on both**.
  M2 retains the stock sample route. The real SDK cache changes pending → ready,
  delivers the filename, prepares two maximum-sized banks and retains both.
  Native adapter calls confirm oldest-note stealing, four live voices, silence
  after destroy, and reuse of a released slot.
- Shared tool regression: Wavefile's valid table analysis/audio/display match
  host; Timestretch's analysis/audio match with no own-display code path.

The controller probe runs actual firmware code with project/heap/sample
services supplied by the harness. It is not a complete OS boot, physical
browser interaction, disk driver test or project power-cycle test. The audio
examples use the real DSP and an explicit audition envelope; no device
recording is implied. Actual M2 release/glide, sample save/reload, file removal
and combined-track headroom remain device review items.

## Mapping audit

Each control was rendered at 0/25/50/75/100%, using the actual `render_sample`
and display callbacks. Headers, filenames, tines, rail and clamps are actual
retained frames rasterized by `tools/screens`, not illustrations. No invalid
frames or unsupported artwork warnings occurred. The 40-frame sheet was
visually inspected. Native checks separately cover the same endpoints.

| Control | Endpoint audio-difference RMS | Interpretation / context |
|---|---:|---|
| Position | 0.08028 | Percussion attack → silent tail; silent 100% is source content |
| Spread | 0.06967 | Similar energy, different partial spacing/pitch; not a loudness knob |
| Focus | 0.02961 | Broad attenuation/emphasis follows the moving collar |
| Smear | 0.01115 | Neighbouring time slices fill and soften the decay |
| OTT | 0.05505 | RMS grows 0.02480 → 0.07908 with wet amount/makeup |
| Up | 0.00342 | Quiet tail at Position 50%; RMS 0.00510 → 0.00759 |
| Down | 0.03082 | Attack at Position 0%; RMS 0.10327 → 0.07635 |
| Time | 0.01633 | Moving Position tests envelope recovery, not a steady sine |

Up and Down are independently tested against low/high-level steady signals
in the host test as well. The audit caught and corrected an initially too-high
downward threshold. Q31 envelope coefficients preserve resolution at the long
release end. The orange display describes settings, not unavailable live gain-
reduction telemetry. Smear's header describes normalized time neighbourhood,
not stereo width. Spread's real ratio header is 0.5:1–2.0:1, with unity at 33⅓%.

A known single-partial bank isolates alias rejection from FFT leakage. Dry
peaks are 0.36618 at 65/440/5000/12000 Hz, 0.26901 at 18 kHz and exactly zero
at 23 kHz. The oscillator fades above 16.54 kHz. The nonlinear compressor is
not oversampled and can add aliases; this limitation is explicit in the guide.

## Artifacts and reproduction

All generated files are outside Git under:

`~/Library/Application Support/OPXY-SDK/private/work/2666/`

- `native-results.json`, `*-native.log`: final 29-case costs and parity.
- `sample-probe.log`: full-build controller/cache/pool assertions.
- `mapping-audit.json`, `mapping-sweep.png`: all eight controls.
- `audio-metrics.json`, six named WAVs, three original source WAVs.
- `presets.png`, `*-sheet.png`, `rim-cannon.gif`, `hollow-wub.gif`,
  `spread-sweep.gif`: real screen sequences at the device tick rate.
- `kit-final/`: private verified single-machine browser kit.
- `full-build/`: verified 15-machine firmware package and layout.
- `spectral-audition.zip`: delivered examples, source samples, previews and reports.

From the task worktree (set `WORK` to that private directory and `PY` to the
OPXY-SDK venv's `python3`):

```sh
export OPEN_XY_SDK=/path/to/open-xy
export TMPDIR="$WORK"
bin/sdk test --machine machines/spectral
"$PY" machines/spectral/tests/fixtures.py "$WORK/samples"
"$PY" machines/spectral/tests/render.py "$WORK"
"$PY" machines/spectral/tests/audit.py "$WORK"
"$PY" machines/spectral/tests/native.py "$WORK"
PROBE_ALL_CONTROLS=1 PROBE_PAIR=1 PROBE_VOICES=1 PROBE_CAPACITY=4 \
PROBE_PREPARE_BUDGET=300000000 node tools/sample-screen-probe.mjs \
  "$WORK/full-build/candidate/os.ldr" "$WORK/full-build/analysis/module.map" spectral
```

The source fixtures are generated from equations with fixed seeds; no Serum
assets or samples from the demonstration are redistributed. The examples are
not loudness normalized, so Up/Down and preset-level differences remain audible.
