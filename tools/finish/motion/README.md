# bin/motion-audit (task 2738)

How quickly and how smoothly each machine's screen moves, and what each frame costs the GUI
chip. Built for Will's "snappy animations" and his finding that custom screens look "slow
chuggy" next to stock. Targets and the table for every machine: [docs/finish/fit/README.md](../../../docs/finish/fit/README.md).

```sh
export OPEN_XY_SDK=~/.brain-worktrees/open-xy-task-<id>     # task/2687 or later (perf-deep's rule)
export TMPDIR=/Volumes/2TB_WD/OPXY-SDK/private/work/<id>/tmp
export SCREENS_WORK=/Volumes/2TB_WD/OPXY-SDK/private/work/<id>/screens
export PERFDEEP_WORK=/Volumes/2TB_WD/OPXY-SDK/private/work/<id>/perfdeep
bin/motion-audit maul rupture --out /Volumes/2TB_WD/OPXY-SDK/private/work/<id>/motion
bin/motion-audit --out DIR --json DIR/all.json --table DIR/table.md     # every screen of ours
bin/motion-audit fm2op karplus macroosc --out DIR                        # core references
bin/motion-audit maul --no-raster                                         # seconds, no stock probe
```

About 10 s per machine with the stock raster probe on a warm cache (`DIR/raster-cache.json`
holds every probed polygon's cycles, keyed by geometry; the first full run takes ~2 minutes).
Writes `DIR/<id>/motion.json` (every number), `DIR/<id>/gesture.png` (the note gesture as a
strip: before, +0, +1, +2, +4, +8, +16, +30 frames) and the streams/frames it ran. Nothing is
written into the checkout.

## How it measures

Per machine it builds display streams in tools/screens' timeline language (idle; one note
0.5–1.5 s; the same with reduced motion; a C2-G2-C3 chord; a note held from 0.2 s; for each main
knob a +25 % step at 1.0 s with a note held, the same step with no note, and a run that had the
new value from the start; and all controls at 1 with an eight-note chord). `frames.mjs` runs the
machine's real `display()` on the BF707 ISS, compiled exactly as `bin/perf-deep` compiles it
(sample machines draw with their main generated source prepared). `tools/screens/raster.py`
applies the frames as stock does, rendered at 1x **without antialiasing**, so frames compare
pixel for pixel. Comparing two runs that differ only by one input isolates that input's effect
from any idle animation.

| Number | Definition |
| --- | --- |
| Note → visible | Frames from the frame that receives the note-on to the first frame that differs from the no-note run by ≥ 20 px in the drawing area (0 = answered on the same frame) |
| Knobs → visible | The same for each main knob's step with a note held; `—` = no visible change within 0.5 s; `—(i0)` = it shows only without a note |
| Knob settle | Frames until the stepped run matches (for 6 frames) the run that had the value from the start; `—` = never in 1.4 s (the picture keeps history or phase) |
| Gesture settle | ms after the note-on until the per-frame change returns to its held level |
| Overshoot | Of the scalar that moves most (ink mass, ink centroid x or y, against idle): the largest swing past the held state opposite to the first excursion, over that excursion. `live` = the held state itself keeps moving |
| Held moving fps | Frames per second that change by ≥ 20 px while the note is held (after 0.3 s); judder = coefficient of variation of the changed-pixel count over those frames |
| Flicker | Pixels oscillating A B A B over four frames, % of the drawing area per frame (motion that passes never does this; shimmer does) |
| Idle / reduced idle | Moving fps with nothing played; changing frames at idle with reduced motion on (target 0) |
| Display peak | Worst `display()` cycles over these streams (perf-deep's corpus is wider) |
| Raster | Stock 1.2.0 polygon preparation + fill/stroke + blits for every visible path of a sampled frame (`tools/screens/stock-paths.mjs`), plus that frame's `display()`; held median, and the worst over note, chord and all-max frames |
| Device fps | 60.06 / ceil(frame cycles / 6.66 M): the GUI draws one frame per panel TE pulse and skips pulses while a frame is still drawing (docs/screens/tools.md) |
| Mirror COMPLETE | From `tools/perfdeep/baseline/xyscreen.json` (perf-deep's mirror run), not re-run here |

## Limits

- The ISS has ideal memory: device frames cost more (DDR, cache misses), so read the raster
  numbers as a floor. Stock draws circles with its own code; the probe takes polygons, so a
  circle is modeled as a closed polygon with a segment every ~3 px (counted in
  `circles_modeled`). Text, the header, SVG parsing, cache lifetime and the stock UI's own
  drawing are not in the raster cost.
- The raster model assumes stock re-rasterizes every element each frame into one of its two
  framebuffers (docs/screens/tools.md: one full frame per TE pulse), as every renderer-stress
  tool in this repository does.
- 1x un-antialiased pixels: motion slower than a pixel a frame shows as steps here (the panel
  antialiases), which is why a slowly breathing screen reads a low moving fps.
- Patchboy's screen draws its router's state, which these streams don't drive: its note
  response reads `router`.
- The thresholds are heuristics; a number is a question for the lane, not a gate. Use the
  gesture strip and `tools/screens/screens.py frames` to look.
