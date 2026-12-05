# xyemu

`bin/xyemu` supports the upstream machine layout and the full stock OS emulator.
It compiles original machine callbacks with the SDK’s Blackfin flags and runs
those instructions on the BF707 ISS. It does not replace machine DSP with JavaScript.

```sh
export OPEN_XY_SDK=/path/to/open-xy-task-worktree
bin/xyemu play machines/reese --poly 8 --blocks 700 --out /private/tmp/reese
bin/xyemu compare machines/maul --poly 8 --blocks 32 --set 1,1,1,1,1,1,1,1
python3 tools/xyemu/review.py /private/tmp/xyboy-review
bin/xyemu boot '/absolute/private/stock-1.2.0/os.ldr' --ms 400
```

`play` and `compare` both compare the first voice’s Q31 output against a host
build of the same source. Other voices play ascending semitones. Parameters
are normalized 0–1 values; omitted parameters use the definition defaults.
Every invocation executes native display callbacks, including an idle frame
followed by a note-start transition. With `--out`, output contains audio.wav,
frame.raw and screen.png (drawn by `tools/screens/screens.py render`).
The WAV is one oscillator voice, before the OS envelope, filter and sends.
The display starts from `display_reset`, as at the device's screen init.
Native frames are bit-identical to a host build of the same display.cpp for
all seven machines, including displays that read 16-bit tables such as the
SDK's `opxy::draw::sine` (checked by `tools/screens`, task 2653; an earlier
note here said those read as zero, which no longer reproduces). For scripted
timelines, per-frame display cycles, GIFs and sweep sheets use
[the screen tools](screens/tools.md).
Screen rendering decodes the upstream retained-frame ABI, including rotations,
text, paths and palette. It uses no firmware artwork.

The shared state and voice arenas start zeroed as on the SDK. Compiler memory
helpers come from the SDK. The harness supports synth machines; it does not
claim sample/effect or router-service audition through this command.
Patchboy’s synth audition runs here; its actual router has separate machine tests.

The review runner checks every declared control at 0, 0.5 and 1, all-max,
and a sustained default at the machine’s declared voice capacity. It saves
results.json incrementally and returns nonzero on any mismatch or execution
failure. Optional trailing machine IDs rerun those cases in an existing report.

## Sample engines

`bin/cycles-sample machines/<id> --wav TABLE.wav` is the same check for a
sample engine (SDK 1.3, [storage](storage.md)): it loads the WAV as the device's
loader does, runs the machine's analysis in the file worker's 4096-frame steps,
its voices and, for one with its own screen, its display on the ISS, and
compares analysis words, the first voice and the final frame of a 16-call
primary/alternate note/release display sequence with a host build. `--out` writes
the frame as `screen.svg`/`screen.png`. `tools/sample-screen-probe.mjs` runs a
built firmware's own instrument-controller and sample-cache code for such a
machine: which page M1 shows, where encoder turns and clicks go, and what its
screen receives for a prepared sample. Optional `PROBE_ALL_CONTROLS=1` asserts
all four primary/alternate destinations and Shift fine steps; `PROBE_VOICES=1`
checks a pooled sample adapter (set `PROBE_CAPACITY` to its capacity, up to six).
`PROBE_PAIR=1` retains two maximum-sized analysis banks. FFT analyzers may need
a larger bounded `PROBE_PREPARE_BUDGET` than the default 100M instructions.
[Spectral evidence](screens/audit/spectral.md) records the concrete invocation.

## Whole OS audio

[The OS emulator](emulator-os.md) reaches the scheduler. The
[performance harness](../tools/perf/README.md) calls stock audio functions after
boot, bypassing unimplemented peripherals. To audition a generated private OS:

```sh
node tools/perf/review.mjs /absolute/private/package /private/tmp/os-review
```

This uses the package manifest’s collection, not every reserved ID in layout.json.
It primes the stock mixer, then plays eight notes and releases them for each
custom machine, writing stereo WAV and per-block cycle JSON. It does not validate
the GUI player routing or MIDI hardware path. Never write its outputs to a device
as part of an emulator test.

Cycles use an ideal-memory model. Cache misses, interrupts, inter-chip transport
and peripheral timing are not measured hardware performance. The 400 MHz core
has about 580,499 cycles for a 64-sample block at 44.1 kHz. See the concrete
[review results](review.md); the stock first mixer call also has a one-time cost.
