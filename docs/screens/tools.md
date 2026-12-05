# Screen review tools (round 3)

## Stock polygon probe

`OPEN_XY_SDK=/path/to/sdk ./bin/check-stock-paths machines/maul 'length 0.2; 0.05 on C2; 0.05-0.15 ramp bite 0 1'`
exports host callback geometry and runs the stock 1.2.0 polygon preparation, fill/stroke
tessellation and pixel drawing functions in the Blackfin ISS. Each run initializes stock
trigonometry and checks a 100-pixel filled square plus a stroked square with an empty centre.
Calls have an instruction limit; stock
assertions/log errors fail the probe. It reads the private stock image from the normal Mac
SDK support directory. Output is per-path modeled cycles, not hardware timing.

This is a function probe, **not a device screen test**. It constructs closed polygon command
vectors directly and copies the palette donor's join style. Its bounded allocation arena
does not free blocks (long timelines can exhaust the **probe's** memory). It
omits circles, text, SVG parsing, object/cache lifetime, allocation pressure and OS scheduling.
Open paths are rejected. `PATH_ONLY=9:maul_node_0` isolates one path and `PATH_JOIN=0` forces
miter joins for diagnosis; `PATH_MATCH` filters IDs by regex and `PATH_VISIBLE=1` skips
polygons whose bounds are outside the framebuffer. `PATH_CASE=/absolute/file.json` saves
the current input polygon (useful when a call fails).
`./bin/check-maul-renderer` reproduces a saved **round-join** truss failure, proves the same
pose completes with bevel joins, then runs a 12-frame note/knob sweep. The fixture is
machine-generated geometry, not stock code. `./bin/check-maul-renderer-stress` exercises
visible polygons at 144 parameter corners and 384 seeded samples, in bounded batches.
Run `node --test tools/xyemu/cpu.test.mjs` for the halfword flag
regression that prevents false scanline hangs. `./bin/stock-disasm START END` disassembles a
stock address range using a temporary file outside the checkout; it deletes the file afterward.
`--string TEXT` or `--address ADDRESS` locates data/immediate references.

`tools/screens/` is the shared kit every round-3 machine task uses to see its screen move, to prove
its parameter mapping and to measure what `display()` costs. It runs a machine's **own**
`display.cpp` and `engine.cpp`: a clang host build for frames and audio, and the SDK's native
Blackfin build on the ISS (`tools/xyemu/cpu.mjs`) for cycles and native frames. Nothing is copied
from a machine; the only per-machine knowledge is `definition.json` and the artwork. Built by task
2653; it replaces #2635's throwaway `frames.cpp`/`frames.sh`/`render.cpp` and `tools/xyemu/screen.py`.

```sh
export OPEN_XY_SDK=/path/to/open-xy-sdk-worktree      # the integrated SDK, task/2634 (2ee44bc)
PY="$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3"
S=tools/screens/screens.py

$PY $S frames machines/maul                        # default timeline: GIF, sheet, preview, PNGs
$PY $S frames machines/maul --native -e '0.4 on C2; 0.5-2.5 ramp bite 0 1; 1.0 show ratio; 3.0 off all'
$PY $S sweep  machines/maul [--preset 'Acid Goblin'] # sweep sheets + numbers
$PY $S audit  machines/maul [--against task/2651]  # mapping audit report (points 1-6) + display cost
$PY $S cycles machines/maul --timeline my.txt      # display() cycles per frame on the ISS
$PY $S all    --out DIR --reports docs/screens/audit   # every machine (about 2 minutes)
$PY $S render machines/maul frame.raw out.png      # one raw Frame (bin/xyemu play uses this)
$PY tools/screens/headers.py [machine ...]          # header values that overrun their slot on the device
```

Outputs go to `--out`, else `$OPXY_PRIVATE/work/screens/<id>/<command>/` (`SCREENS_WORK`
overrides the root). Builds are cached by content in `work/screens/.build/`. Nothing is written
into a checkout except `all --reports`. Delete your own outputs when done; the disk is tight.
Compiler output, including `-Wall` warnings from the host and native builds, is printed as is.

## The device's frame cadence: 60.06 Hz

Found in stock OS 1.2.0 (GUI role) by disassembly, not assumed:

- The display task (`0x8c0b63e8`) loops on a semaphore with no timeout, renders one frame
  (`0x8d51dd50`, which calls the compositor `0x8d52082c` that calls each screen's `frame`) into one
  of two framebuffers, flushes the cache and posts the buffer (`0x8c0cf36c`).
- The semaphore is given by `0x8c0b64f4`, registered (`0x8c0cf350`) as the callback of the panel's
  GPIO interrupt (`0x8c0c9f3c`), which also starts the RAM write (`0x2C`) of a posted buffer. So the
  GUI draws one frame per **tearing-effect (TE) pulse** of the panel, skipping a pulse only while
  the previous frame is still being drawn.
- The panel init (from `0x8c0c966e` to `0x8c0c9b6e`) is a Sitronix **ST7796S** sequence (`F0 C3`/`F0 96`
  unlock, `B4`, `B6 8A 07 3B` = 480 lines, `E0`/`E1` gamma, `35 00` TEON). It never writes
  `B1h` (frame rate) or `B5h` (porches), so the controller defaults apply: FRS = 0xA, DIVA = 0,
  RTNA = 0x10, VFP = VBP = 2, and the datasheet's formula gives
  10^7 / ((168 + 16 + 32 × (15 − 10)) × (480 + 2 + 2)) = **60.06 Hz**.
- The compositor measures each frame's real time (CYCLES → µs), converts it to Q10 seconds in
  soft float and truncates, so a steady frame arrives as `elapsed = 17` (16.65 ms × 1.024).

The timeline therefore runs at 60.06 frames a second with `elapsed = 17`; `elapsed 34` in a
timeline simulates a dropped frame. A display that costs more than one frame (≈ 6.66 M cycles at
400 MHz) halves its own rate. Stock 1.2.0 always passes `reduced_motion = 0` on the device
(`screen_drawing.hpp`), so reduced motion is reachable only in the browser.

## Timelines

One event per line or `;`-separated; `#` comments. A leading time (seconds) or interval says when.

| Line | Effect |
|---|---|
| `length 3.5`, `fps 60.06` | Duration; cadence (default: the device's) |
| `preset NAME`, `set bite 0.8` | Start values (default: definition defaults); id, label or index |
| `0.3 on C2 E2` | Note-ons: `note_serial` +1 per note, `held_notes` counts distinct pitches |
| `1.5 off C2`, `1.5 off all` | Releases: `held_notes` −1, `note_off_serial` +1 per held pitch |
| `0.5-2.5 ramp bite 0 1` | Linear ramp |
| `1.0 show ratio`, `1.8 show bite` | `input.shown`: an alternate at its own position, or back |
| `2.0 reduced on` | `input.reduced_motion` |
| `2.5 track 4` | `input.track` (a track change resets `NoteTracker` baselines) |
| `3.0 reset` | Re-enter the page: `display_reset` + path keys 0, as the SDK binding does |
| `3.0 elapsed 34` | Q10 elapsed per frame from here |

Every run starts with a reset. The default timeline holds C2 at 0.4–1.4 s and a C2-G2-C3 chord at
1.8–2.8 s over 3.5 s.

## What `frames` writes

`png/fNNNN.png` (480 × 220) and `png/fNNNN@2x.png` (960 × 440) for every device frame;
`motion.gif` in real time (GIF delays are whole centiseconds and browsers clamp below 2 cs, so
the GIF shows every other device frame at 30 fps with 3/3/4 cs delays that keep the clock exact);
`sheet.png` (16 frames evenly spaced, labelled with time, held notes and the events since the
previous tile); `preview.gif` ≤ 64 KiB for `todoboy.sh say-image` (falls back to a PNG). With
`--native` it also runs the timeline on the ISS, reports per-frame cycles (`cycles.json`) and
whether every native frame is byte-identical to the host frame (`native-vs-host.png` shows the
first difference).

The rasterizer (`raster.py`) applies frames the way stock does (`screen_drawing.hpp`): an invalid
frame is skipped; a path's points are copied only when its key changes (a warning names a path
whose points changed under the same key, which the device would not redraw); `keep` paint leaves
the last paint; text changes only with its characters. The SDK header (`screen.svg`) is drawn on
top: lower-case titles of the shown parameters, values from `frame.header` or, when empty, stock's
own text (0.0–100.0 of the word). Univers Next Light is approximated with Helvetica Neue Light;
strokes are antialiased, so edges are softer than the device's.

## Sweep sheets (`sweep`)

Every parameter, primary and alternate, shown at its own position, at 0/25/50/75/100 % (enums: each
label's centre, eight at most) with the others at the defaults or `--preset`. Three poses per step:
**idle** (0.25 s, no note), **attack** (100 ms after a note-on at 0.3 s) and **held** (500 ms).
Written: `sweep-{idle,attack,held}.png` (rows = parameters; each tile says the header text and
`Δ` = mean absolute pixel change of the drawing area against the previous step, % of full scale),
a ≤ 64 KiB `*-preview.png` and `sweep.json` (diffs, spans, ink/brightness/accent per tile).

Weak spots are flagged mechanically: no visible response (max step < 0.15 %), a step with no
visible change (< 0.05 %), a lopsided travel (one step > 4 × the second smallest), and ink
(lit-pixel share) reversing direction. A picture that legitimately reads only on a note shows as
dead at idle and alive at attack; read the poses together.

## Mapping audit (`audit`)

Implements the round-3 definition of "works as expected" (README, *Parameter mapping*) and writes
`audit.md` + `audit.json` + the sweep sheets + `presets.png`:

1. **Mapping the voice uses.** Enums: a 128-step scan of the control finds where the voice's audio
   actually changes and compares it with where the definition's labels change
   (`floor((word >> 16) × n / 32768)`); a boundary that looks silent is rechecked over 4 s (an LFO's
   loop vs once). Continuous controls: the report lists every source line that reads the parameter
   (`parameters[i]`, `slots[i]`) for the human read the tool cannot do.
2. **Headers.** The device header at endpoints, quarters and every enum label, with the parameter
   shown, against the definition's mapped value (units ms/s, Hz, st, dB, %, ×, :1 understood) and
   the builder's text for the same value (`sdk/browser/controls.mjs`). Flags: disagreement,
   a different value or unit in the builder, an empty header (stock text) and more than 5 characters.
3. **Audio.** One voice, `NOTES` (C2; Wavestack C3, Patchboy C4), 1 s from note start before the OS
   envelope, the control at 17 positions (enums: each label). Per step, the audible change is the
   mean |dB| over time × ⅓-octave bands (cells within 60 dB of the loudest). Features: RMS,
   centroid, brightness (centroid above 1.5 f0, so a sub doesn't hide the tone), flatness,
   low-band share (< 1.5 f0) and motion (spread of frame level and centroid over the second); the
   control's own feature comes from `audit.RELEVANT`, else the most responsive. Flags: inaudible
   (max step < 0.3 dB and 0 vs 100 % < 1 dB), dead zone (a step < 0.15 dB and < ¼ of the median),
   jump (> 4 × median + 1.5 dB), its feature moving against its net direction by > 15 % of its range,
   identical enum neighbours. A control that is silent at the defaults (an LFO at zero depth) is
   measured again under each preset, then with every other continuous control at 100 %; the report
   names the context. The screen sweep follows the same context.
4. **Screen.** The sweep sheet numbers above.
5. **Presets and destinations.** Each preset's headers, RMS, centroid and motion, with
   `presets.png` (attack pose) to judge whether it lands on its name. LFO destinations as the
   device lists them (SDK `lfo.cpp`): every declared parameter in order, named by its lower-case
   label, its icon on the encoder that owns it; mod-matrix synth1–4 are parameters 0–3.
6. **Compatibility.** `--against REF` (default `task/2651`, Build 2) builds the machine as it was at
   the git ref and renders defaults, every preset and each parameter at 0 and 1: as an **old
   project** (old values, appended slots 0, since the stock vector holds 8 words and the catalog pads
   undeclared ones with 0) and with appended slots at their new defaults. Both must be bit-identical;
   the report also lists renamed ids. Eight parameters is the most a synth can declare.

**Display cost**: per-frame Blackfin cycles of `display()` on the ISS (ideal memory, no cache
misses), worst case over the default timeline and a stress timeline (all four primaries ramped,
an eight-note chord, every alternate shown in turn, reduced motion, a track change), as a share of a
60.06 Hz frame on the 400 MHz GUI core, plus host/native frame equality.

## Using it in a machine task

Run `audit` on your start commit and on your branch (`--against task/2651` stays the
compatibility reference), compare the two `audit.md` files and post the before/after sweep
previews and a `frames` preview per state. The thresholds are heuristics: a flag is a question to
answer in your thread (fix it, or say why the behaviour is right), not a gate.

## Header widths (task 2700)

A header value is drawn left-aligned at x = 65 + 120 i in the device's 20 px UniversNextPro-Light,
and the next control's title starts 60 px later. The SDK says "about five characters", but five
wide letters do not fit: on the OP-XY "196ms" (Maul) and "sin>tr" (Viper) ran into the next
title. `tools/screens/headers.py` sweeps every parameter of every synth (main and alternate,
notes held) through its own display.cpp and estimates each header string's width on the device.
We don't have the font, so it scales Helvetica Neue Light per character class. The scale is
calibrated from a photo of Viper's header on Will's OP-XY: "sine" 40 px, "11.0" 36.6, "9.7hz" 50.5.
It fails above 54 px. Sample machines (Wavefile, Spectral) need a sample, so read their header code.
Wavestack and Wavefile also cut table labels to fit at runtime (`fit` in screen.h).

