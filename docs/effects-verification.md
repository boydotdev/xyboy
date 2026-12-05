# OTT and Compactor verification — task 2667

Implemented as actual stereo **send effects**, not instruments. Routing and
parameter recipes are in [OTT](machines/ott.md) and [Compactor](machines/compactor.md).
The SDK changes are isolated on `open-xy task/2667` (`edc600c`); machines and probes are on
`xyboy task/2667`. Baselines are published Build 3 (`f277b28` / `0f1a417`).
Reservations are FX 11/21, both using stock page 21; sibling #2666 reserved
engine 48/page 96. Existing layout identities and parameter orders are preserved.

## Signal checks

Both machine host tests pass, including Clang undefined-behavior sanitization.
Tests cover all 256 endpoint combinations, signed full scale, silence and stereo.
OTT additionally verifies exact neutral bypass, exact summed crossover
reconstruction, approximately −3 dB at each split's corner, antiphase symmetry,
quiet-signal lift of 3.5–4.1×, measured loud-signal reduction, and downward
compression of a −70 dB signal when Sensitivity is raised. A fixed-point
filter residue found by the silence check was fixed. Compactor checks limiting
to the minimum threshold, sign preservation, exact bypass, independent/null keys,
Range endpoints, channel independence, exact 64-sample lookahead latency,
delayed-peak limiting and invalidation of dirty delay memory on mode changes.

`tools/effects/verify.py` compiles identical machine code for the host and BF707.
Every native output sample matches the host bit for bit. Cases include all
individual controls at 0/50/100%, −60…−6 dB tones, crossover frequencies,
asymmetric stereo, silence and full-scale stress; Compactor also exercises each
mode at both extremes. Music presets are rendered by that same host code;
only the bounded control/stress prefix is run through the ISS.

| Processor | Total cases, including music | Native 64-frame blocks | Mean cycles | P99 | Maximum | Max/core budget |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| OTT | 43 | 2,432 | 30,604 | 37,847 | 37,847 | 6.52% |
| Compactor | 52 | 2,944 | 25,866 | 36,228 | 36,674 | 6.32% |

These are **Blackfin instruction-set simulation cycles**, using the 580,499-cycle
64-frame budget at 400 MHz/44.1 kHz. They measure the machine callback, excluding
the adapter/mixer. Memory is ideal; cache, DMA, interrupts and hardware overhead
are not measured. They are not device CPU measurements or catalog CPU fields.
The two-source/two-Compactor stock routing scene peaks at 143,089 cycles (24.65%)
for the whole measured stock render call, including its sources and mixer.

## Memory and native build

| Item | OTT | Compactor |
| --- | ---: | ---: |
| Machine initialized code/data in integrated module | 2,528 B | 2,164 B |
| Per-instance DSP State | 44 B | 28 B |
| Complete stock slot object used | 48 B | 40 B |
| Per-send scratch used | 0 | 1,024 B |

The independent-key service adds one shared 516-byte stereo block. It is not an
allocation in the audio callback. Stock already owns each 480-byte effect slot
and its scratch area. Shared SDK captions/registries are additional module cost.
The test collection with Reese plus both effects uses 33,792 initialized bytes
and 20,460 BSS bytes (54,252 total span), within the existing 2 MiB reservation.
No audio callback allocates, performs I/O, blocks or has an unbounded loop.

The final experimental package is `package-calibrated` under the private artifact
root below. Native build independently rebuilt source, matched the output,
authenticated stock/tools, reconstructed the image and passed all 58 exact-edit
guards. The final package includes detector Sensitivity, calibrated against the quiet
stock send input. It was used for the final native header and routing probes.
The effect-only personal browser kit also passes independent GNU/Python link,
symbol, BSS, LDR, asset and ZIP verification for all three nonempty selections
(OTT, Compactor, both), in both profiling modes. Corrupt/mixed inputs are rejected.
Linked sizes are 29,444 / 29,080 / 31,608 bytes. Its startup previously assumed
a synth; both processors now work in an effects-only collection.

SDK public checks pass: **97 browser tests and 210 Python tests**, with Python
run normally and under `-O`. Public mode intentionally skips 10 private fixtures.
The full required release-qualification command was attempted and rejected by
the SDK's platform guard: release verification requires `windows-x86_64`, while
this worker is `darwin-arm64`. That guard was not bypassed. Thus this is an
experimental source/native handoff, **not a release-qualified package**.

## Actual mixer and controller integration

`tools/effects/routing.mjs` boots the stock OS and calls its actual engine
selection, note, source, send and return mixer code. It selects Compactor in
both real send slots (14/15), sends Reese only to FX I and Simple only to FX II,
uses Key/Dry 100% on I and Duck/Dry 0% on II, and disables I's audio send to II.
It observes I before II and attenuation from the independent key. Removing the
key send restores exact unity gain without retaining an old block.

The OTT scene selects FX I and exercises full-send replacement, active dynamics,
wet Gain zero, dry restoration and send zero. The quiet actual bus needs high
Sensitivity to bring peaks into the downward window; this was caught by the
probe and is now an explicit control rather than an assumption about send level.
At maximum Sens the measured low-band gain falls to 30,167/65,536 (0.46×),
confirming actual downward compression as well as upward lift on this route. Stock send words are **22/23**;
20/21 used by an older test scene are not the FX buses. The probe initializes
the stock return levels and allows 500 blocks for smoothing before each 100-block
measurement. With wet Gain zero and Dry zero, residual output is below 0.1% of
the neutral-route RMS. Restoring Dry or removing the send restores source audio.
This proves the source/dry/return path rather than merely invoking DSP in isolation.
The deliberately loud stock probe can clip its output; its RMS figures establish
routing behavior, not mastering headroom or hardware output calibration.

`tools/effects/controls.mjs` executes the stock FX header loop and real SDK
caption/turn callbacks. It verifies slots 0–3 and Shift slots 4–7, unchanged turn
step, all labels, mapped units and Compactor's mode caption. It supplies the
project selection/registry context and captures the text-widget sink; it skips
stock's redundant integer `sprintf`, which the SDK replaces with mapped text.
Measured header-loop costs are 3,623/4,183 cycles for OTT main/Shift and
3,882/3,239 for Compactor main/Shift. These are not whole GUI-frame costs.

The delivered PNG contains the **actual native caption strings**, arranged as a
review sheet. It is not a stock framebuffer or hardware screenshot. Stock FX
meters remain in use; the SDK has no custom effect-screen callback. Full LCD
rendering and hardware visual acceptance remain unverified.

## Reproduce and inspect

Set `OPEN_XY_SDK` to the SDK task worktree. Use a fresh external `$OUT` directory:

```sh
bin/sdk test --machine machines/ott
bin/sdk test --machine machines/compactor
python tools/effects/verify.py ott "$OUT/ott"
python tools/effects/verify.py compactor "$OUT/compactor"
node tools/effects/routing.mjs "$PACKAGE" "$OUT/routing"
node tools/effects/controls.mjs "$PACKAGE" "$OUT/headers"
python tools/effects/deliver.py "$OUT/ott" "$OUT/compactor" \
  "$OUT/headers/headers.json" "$OUT/delivery"
```

The Python verification tools use the local pinned Blackfin toolchain, NumPy,
and Pillow for the caption sheet. `bin/sdk build` takes the three machine folders,
stock OS and the existing published `--layout`; keep output outside checkouts.

Artifacts are under
`~/Library/Application Support/OPXY-SDK/private/work/2667/`:

- `ott-release/`, `compactor-release/`: WAV stems, inputs/keys, case parameters,
  Q31 host/native outputs and per-block cycle JSON.
- `package-calibrated/`: experimental native package and compile memory/source report.
- `routing-calibrated-final/`: stock routing results and short stock output capture.
- `headers-calibrated/headers.json`: native header text and cycle capture.
- `delivery-calibrated/`: two 12-second A/B/C WAV comparisons, levels JSON, caption sheet and
  listening README. Both WAVs and the PNG were attached to task 2667.
- `effects-kit/`, `effects-kit.log`: effect-only personal builder/link verification, not published.
- `sdk-public-final2.log`, `sdk-release-check.log`, `build-calibrated.log`: check/build evidence.

OTT audio order: dry → Gentle Lift → Dubstep. Compactor: dry → Peak Clip →
Kick Duck. Each section is 3.9996 seconds. No normalization is applied; the
Compactor comparison adds the independent kick key audibly in all sections.
The sums are checked against clipping. These are deterministic generated musical
examples, not device recordings or a claim of subjective listening approval.

## Remaining limits

No device install or publication occurred. Device CPU, save/reload behavior and
full-screen visual acceptance need hardware review; Windows release qualification
is still outstanding. Compactor omits Kilohearts' ISP/true-peak and RMS modes;
its independent ducking recipe occupies both sends. Named presets are metadata
and documented manual recipes, not a new stock preset browser. OTT's portable
`dynamics.h` is available for optional vendoring; #2666 kept its independent
per-voice implementation, so neither task depends on a new shared package.
