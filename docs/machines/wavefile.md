# Wavefile

Load your own wavetable from the OP-XY itself, with **Shift + Sample**, and play
it in 3D. Wavefile is [Wavestack](wavestack.md)'s storage twin: the same voice
(warp, unison, filter LFO, sub) and the same 3D stack on screen, playing one
Serum, Vital, WaveEdit or Surge WAV per track from the device's sample storage.
Use Wavestack for its eight factory tables and tables imported in the builder;
use Wavefile for a table you choose on the device.

## Load a table

1. Copy the wavetable **WAV** into a folder in the device's sample storage, with
   Field Kit or MTP. Leave it there: projects remember its path, not a copy.
   Native `.vitaltable` and Surge `.wt` files need exporting as WAV first.
2. On an instrument track, choose **Wavefile** and open **M1**. The screen shows
   **NO TABLE / SHIFT+SAMPLE LOADS ONE**.
3. Hold **Shift + [Sample]**, browse to the WAV and select it. Leave the browser.
   **LOADING** names the file while it is prepared; then the file's name appears
   above its frames, standing in the stack.
4. Play a note and turn **Position** to scan the table, **Mode** to choose how
   **Warp** bends it.
5. Save the project as usual. Stock saves the file's path and the controls;
   reloading rebuilds the same table from the file, so keep it at the same path.

There is one table per track; Shift + Sample again chooses another.

## What each knob does

As Wavestack, with one change: a WAV carries no warp mode, so knob 1 is **Mode**,
the warp, where Wavestack has Table. The alternates are the same: **press
encoder 1 → LFO, encoder 2 → Rate, encoder 3 → Depth, encoder 4 → Start**. What
each one draws is in [Wavestack's knob table](wavestack.md#what-each-knob-does)
and [screen notes](wavestack.md#the-screen).

| Knob | Range | Header | What you hear |
| --- | --- | --- | --- |
| 1 **Mode** | The ten warps below, in equal tenths of the travel | `bend` `sync` `form` `pwm` `mirr` `skew` `flip` `step` `fm` `fold` | How Warp bends the table. At Warp 0 every mode is the plain table |
| 2 **Position** | First frame of your file to its last (up to 64 frames) | The frame number, from `1` | The scan through your table, crossfading neighbours |
| 3 **Warp** | 0 (the plain table) to full | `0%` … `100%` | How much of Mode |
| 4 **Unison** | 1 → 4 detuned copies, 5 → 22 cents | `x1` … `x4` | Copies beating, mono sum (widen with the track's Width) |
| 1 alt **LFO** | off · sub · sub2 · loop+ · loop · pump · once+ · env · once | `off` `sub` `sub2` `lp+` `loop` `pmp` `1x+` `env` `once` | The filter LFO's mode and the sub ([the choices](wavestack.md#the-lfo-choices)) |
| 2 alt **Rate** | 0.05–20 Hz; in *once*, a sweep of 10 s to 25 ms | `.05hz` … `20hz` | How fast the filter moves |
| 3 alt **Depth** | −1 … +1, centre = filter bypassed | `-100` … `+100` | Right closes the filter from open, left opens it from closed |
| 4 alt **Start** | Where each note starts the LFO | `0%` … `100%` | Key-sync phase in *loop*, a skip into the sweep in *once* |

### Mode: the ten warps

| Mode | What Warp does | What you hear |
| --- | --- | --- |
| `bend` | Stretches the middle of the cycle, squeezes its ends (Serum Bend+) | The harmonics slide, like a softer pulse-width move |
| `sync` | Hard sync: the frame restarts up to 8 times per cycle | The sync tear, rising as you turn |
| `form` | Windowed sync, up to 4× | The formants shift up without the sync buzz: talking, vocal |
| `pwm` | Squeezes the whole frame into the start of the cycle (down to 5 %), silence after | Thinner and more nasal, like a narrowing pulse |
| `mirr` | Plays the frame forward, then backward, as the split moves to half way | Hollow and symmetrical; toward full Warp, octave-up |
| `skew` | Phase-distortion lean: the frame's first half rushes into a shrinking part of the cycle | Brighter and edgier, CZ-style (`asym` in Wavestack's warp list) |
| `flip` | Inverts the end of the cycle, from the end back to half way | A hollow, phasey brightness |
| `step` | Snaps the read position to 1024 … 8 steps per cycle | Stepped, digital, crushed (`quantize` in Wavestack's warp list) |
| `fm` | Phase modulation by a sine at the note's pitch, up to a quarter cycle | Metallic and growly |
| `fold` | Drives the frame into a wavefolder, up to 4× | Dense, folded harmonics |

Wavestack's [Warp modes](wavestack.md#warp-modes) table is the same list under its builder names.

## Presets

In the builder's order (`machines/wavefile/definition.json`). Position and Warp
are knob positions: the frame they land on depends on your file. Names that
mention a sound (Vox, Growl, Glass) describe what that warp does to a matching
table; on your own file they are a starting point.

| Preset | Mode | Position | Warp | Unison | LFO (Rate, Depth) |
| --- | --- | --- | --- | --- | --- |
| Init | `sync` | 50 % | 0% | `x1` | — |
| Super | `sync` | 50 % | 0% | `x4` | — |
| Sync Lead | `sync` | 55 % | 40% | `x2` | — |
| Bend Pad | `bend` | 35 % | 25% | `x3` | — |
| Formant Vox | `form` | 30 % | 35% | `x2` | — |
| Mirror Sweep | `mirr` | 50 % | 10% | `x3` | — |
| Crush | `step` | 30 % | 55% | `x1` | — |
| FM Growl | `fm` | 60 % | 45% | `x2` | — |
| Glass | `skew` | 50 % | 25% | `x2` | — |
| Folded | `fold` | 40 % | 30% | `x1` | — |
| Wah Pad | `sync` | 35 % | 0% | `x3` | loop (0.6 Hz, +70) |
| Pluck | `sync` | 50 % | 20% | `x1` | once (367 ms, +84) |
| Swell | `sync` | 40 % | 0% | `x4` | once (3.0 s, −80) |
| Sub Saw | `sync` | 50 % | 0% | `x3` | sub |
| Sub Pluck | `sync` | 50 % | 20% | `x1` | env (367 ms, +84) |
| Pump Pad | `sync` | 35 % | 0% | `x3` | pump (1.8 Hz, +40) |

To finish a sound on the track (M2 envelope, M3 filter, M4 → Position, Width,
sends), use [Wavestack's recipes](wavestack.md#finish-it-on-the-track); they
apply unchanged.

## States

| Screen (corner) | What it means | Sound |
| --- | --- | --- |
| **NO TABLE** / SHIFT+SAMPLE LOADS ONE | No file chosen on this track | Silent |
| *file name* / **LOADING** | The file is being prepared (a 256-frame Serum table: about 0.15 s on the Blackfin simulator) | Silent until ready |
| *file name* (or THIS FILE) / **NOT A TABLE / NO ROOM** | The file was declined (not whole frames of a length Wavefile reads), there was no memory left to prepare it, or it failed to load | Silent. Choose a supported WAV, or free sample assignments |

A missing file (moved or renamed) is resolved in the stock browser, as for any
sample.

## Limits

- **One table per track.** Key + Sample can create zones: each note plays its
  zone's table, while the screen shows the first assigned zone.
- **Frames:** up to 64 kept (longer tables are thinned evenly, keeping the first
  and last), each resampled to 256 samples with mip levels, as the builder's importer does.
- **Files:** PCM or float WAV as stock reads it, up to 882,000 sample frames;
  stereo is averaged; the sample rate doesn't change tuning. The cycle length
  comes from the file's length: the first of 2048, 1024, 512, 256, 128, 4096
  samples that divides it into 1–256 cycles (a 16,384-sample file is told apart
  as Serum 8 × 2048 or WaveEdit 64 × 256 by its content). Other lengths are
  declined: re-export with an unambiguous length.
- **Memory:** a full table takes 64,552 bytes. Wavefile's 1 MiB per chip holds
  sixteen of them, shared with the SDK's 2 MiB pool for every analysing
  machine, so other sample machines can lower that.
- **Voices:** eight, pooled across Wavefile's tracks. M2–M4 are the stock
  sample-engine pages.
- Both chips prepare their own copy; the screen can lag the sound briefly.

How the conversion matches the builder's importer, and how it was verified
(the Serum 2 factory library, the LOADING fix, ISS timings), is in Wavestack's
[Table route](wavestack.md#table-route) history.

| File | Owns |
| --- | --- |
| [definition.json](../../machines/wavefile/definition.json), [machine.json](../../machines/wavefile/machine.json) | Controls, presets, identity (engine 47, page 95) |
| [sample.cpp](../../machines/wavefile/sample.cpp), [convert.h](../../machines/wavefile/convert.h), [table.h](../../machines/wavefile/table.h), [tables.h](../../machines/wavefile/tables.h) | The sample engine hooks, the WAV → table preparation, Mode's labels |
| [display.cpp](../../machines/wavefile/display.cpp), [preview.svg](../../machines/wavefile/preview.svg) | The states above, over Wavestack's shared screen; the builder thumbnail (`tools/wavefile/thumbnail.py`) |
| `bank.h core.h frame.h voice.h screen.h warp.h unison.h lfo.h sub.h` | Shared with Wavestack, kept byte-identical by a test |
