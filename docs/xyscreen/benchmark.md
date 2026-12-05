# Mirror animation benchmark

Run from this worktree with OPEN_XY_SDK pointing at the SDK under test and the shared
LLVM/Blackfin tools on PATH. Keep all generated output outside the repositories:

```sh
export OPXY_PRIVATE="$HOME/Library/Application Support/OPXY-SDK/private"
export SCREENS_WORK="$OPXY_PRIVATE/work/2682/mirror/screens"
export TMPDIR="$OPXY_PRIVATE/work/2682/mirror/tmp"
mkdir -p "$TMPDIR"
"$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3" tools/xyscreen/benchmark_frames.py \
  --out "$OPXY_PRIVATE/work/2682/mirror/frames"
bin/cycles-mirror --frames "$OPXY_PRIVATE/work/2682/mirror/frames"
```

The baker calls the real `tools/screens` host display and rasterizer. Wavefile uses
its real sample-display callback, with Wavestack's factory Shapes bank repacked as
a prepared file. Each sequence is two seconds at 60.06 Hz, with repeated notes;
the two flipbooks also sweep Position. Each file contains 120 row-major 480×224
RGB565 LE frames (visible rows 2..221, hidden rows black). `manifest.json` records
the timelines and hashes. The rendering uses the screen tools' antialiasing and
font approximation, not stock's pixel rasterizer.

`bin/cycles-mirror` first runs the existing Maul knob/keyframe, static, solid and
noise vectors. Then it runs each sequence at the app's requested 60 fps with the
default 2 ms encode / 16 KiB SysEx budgets. Six startup presents are excluded.
JSON rows report mean cycles per GUI present, scan and remaining work, p95/max,
SysEx bytes per GUI present, framebuffer load bytes, and estimated DDR line bytes.
`complete_fps` counts FRAMEs with COMPLETE set. `browser_fps` applies the app's
presentation rule. Neither incoming FRAME rate nor a sweep of mixed-time tiles
is a coherent full-screen frame rate.

The DDR estimate counts 32-byte framebuffer line fills with a cold 16 KiB,
two-way LRU data cache per present. Module/state data participates in replacement;
its DDR reads are reported separately. Instruction fetches are excluded. The model
cannot predict device cycles, cache replacement or concurrent DMA. The raw load
count and this estimate are evidence for comparing implementations, not device
measurements. Stock calls are trapped; their own cycle cost is excluded.

Baseline, SDK `c665ca3` source (mirror 2), app `3621278`; 400 MHz ISS ideal memory:

| Sequence | Cycles/present | Scan | Remaining | SysEx B/present | FB load B | DDR estimate B | COMPLETE/s | Browser/s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Hoover | 950,011 | 277,882 | 672,129 | 12,517 | 291,500 | 263,375 | 60.06 | 60.06 |
| Maul | 916,960 | 277,752 | 639,208 | 12,854 | 278,762 | 252,789 | 11.59 | 11.59 |
| Reese | 1,086,108 | 277,742 | 808,366 | 14,626 | 298,574 | 264,547 | 0 | 2.63 |
| Rupture | 538,868 | 278,082 | 260,786 | 4,607 | 246,395 | 236,261 | 40.04 | 40.04 |
| Wavefile | 640,503 | 278,126 | 362,377 | 8,267 | 245,270 | 231,424 | 60.06 | 60.06 |
| Wavestack | 640,548 | 278,126 | 362,422 | 8,269 | 245,269 | 231,424 | 60.06 | 60.06 |

Stock-like vector baseline: idle 35 cycles, rate-limited 177, static 278,334;
Maul knob 457,736, initial keyframe 1,083,061 (three opportunities), black→red
1,001,883, red→Maul 1,083,359 (three), noise 701,146 (twenty).

The presentation gate change keeps a timed-out incomplete run open until COMPLETE.
On the same Reese stream this raises the measured browser upload rate from 2.63 to
50.05/s over the 1.9 s measurement window (including its initial 300 ms hold),
then 60.06/s continuously. The wire bytes and device cycles are unchanged. Short
page transitions still wait for COMPLETE or the same 300 ms limit.

Recurring incomplete bursts also keep the gate open across brief COMPLETEs. After
300 ms without an incomplete update, a completed transition re-arms the hold.
This raises Maul's browser uploads from 11.59 to 44.78/s over this clip, and
53.05/s in its last second. Reese reaches 60.06/s in the last second. These are
uploads of the latest committed tiles, not additional coherent device frames.

The immediate tile pipeline (mirror build 3) digests and encodes each tile before
moving on, stopping when the encode or byte budget is spent. The FRAME message
now fits inside the same 16 KiB budget. The same ISS sequences give:

| Sequence | Cycles/present | DDR estimate B | Browser/s |
| --- | ---: | ---: | ---: |
| Hoover | 941,738 | 215,530 | 60.06 |
| Maul | 808,357 | 144,308 | 44.78 |
| Reese | 973,247 | 153,415 | 50.05 |
| Rupture | 521,464 | 215,360 | 40.04 |
| Wavefile | 622,068 | 215,530 | 60.06 |
| Wavestack | 622,106 | 215,530 | 60.06 |

The baseline framebuffer DDR estimates under the same two-way model are 263,363,
252,831, 264,547, 236,247, 232,125 and 232,125 bytes respectively. Busy-ring work
falls from 284,411 cycles and 219 KiB framebuffer reads to 290 cycles and no
framebuffer reads. Static scanning costs 258,245 cycles versus 278,334 baseline.
The mirror service object has 4,872 bytes of text and 8,564 bytes of BSS.

The ISS decoder checks that COMPLETE leaves no tile with a different digest,
and checks the byte budget on each FRAME. Both baseline and final runs encounter
one Hoover tile with different pixels but the same 32-bit digest. This existing
change-detection collision is repaired by rotating refresh; COMPLETE is not a
cryptographic or pixel-exact guarantee. The measured upload rates also include
mixed-time tiles during sustained incomplete motion. USB throughput, cache/DMA
contention and smoothness on the physical device remain unmeasured.
