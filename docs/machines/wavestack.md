# Wavestack

A wavetable synth for the OP-XY that plays **your own Serum tables** and shows
them in 3D. A wavetable is a stack of single-cycle drawings, and the screen is
that stack: the table's real frames standing as slices in depth, with the cycle
you hear drawn bright among them. Turn Position and the bright slice travels
back through the stack; turn Warp and every slice bends as the voice bends it.

The stock Wavetable engine has nine fixed tables and can't load your own.
Wavestack has eight factory tables plus up to eight of yours, imported in the
builder from Serum, Vital, WaveEdit or Surge WAV files. To load a table from the
OP-XY's own storage instead, use its twin, [Wavefile](wavefile.md).

## What each knob does

Four knobs, and four alternates behind them: **press encoder 1 → LFO,
encoder 2 → Rate, encoder 3 → Depth, encoder 4 → Start**. The alternates are
the filter LFO and the sub; they don't deepen the knob they sit under (LFO is behind Table, Start behind Unison). That order is
permanent, because saved projects store it.

| Knob | Range | Header | What you hear | What you see |
| --- | --- | --- | --- | --- |
| 1 **Table** | 16 slots across the travel: the 8 factory tables, then yours; past the last table it wraps round | The table's label, up to 5 letters: `Anlg` `Pwm` `Vox` `Swp` `Bits` `Grwl` `Glas` `Fold` | A different table, with its own warp mode | The new table riffles into the stack, front slice first, and the cycle lands with a small bounce. The corner names the table in full and its warp mode |
| 2 **Position** | First frame to last, crossfading neighbours smoothly | The frame number, from `1` | The scan through the table: Shapes goes sine → triangle → saw → square → narrow pulse | The bright slice travels back through the stack, morphing through the crossfade; the white bar along the strip lights the nearest frame |
| 3 **Warp** | 0 (the plain table) to full | `0%` … `100%` | One performable amount of the table's [warp mode](#warp-modes): sync, formant, pwm, fold … | The cycle and every slice bend as the voice warps them; the strip stays the raw table |
| 4 **Unison** | 1 → 2 → 3 → 4 detuned copies, each fading in over a third of the knob; spread 5 → 22 cents | `x1` … `x4` | Copies beating against each other, at uneven detunes so the beating never pulses. Mono sum: widen it with the track's Width | The bright slice's outline runs out along the cycle and back along what the copies add up to; on, the return line shimmers away from the first |
| 1 alt **LFO** | Nine choices: **off · sub · sub2 · loop+ · loop · pump · once+ · env · once** ([below](#the-lfo-choices)) | `off` `sub` `sub2` `lp+` `loop` `pmp` `1x+` `env` `once` | The filter LFO's mode (off, loop, once) and the sub. Off, or Depth at centre, bypasses the filter | A lid over the cycle: grey at centre Depth (waiting), blue while it sweeps. A sub is a row of beads under the cycle |
| 2 alt **Rate** | 0.05–20 Hz, exponential. In *once*, the length of the single sweep: 10 s down to 25 ms | Hz: `.05hz` … `1.0hz` … `20hz` | How fast the filter moves; in *once*, how long the pluck or swell takes | How fast the lid moves. On the lane (the strip, while an alternate is shown), how many cycles fit in its one second |
| 3 alt **Depth** | −1 … +1, a small dead zone at centre (= filter bypassed) | `-100` … `0` … `+100` (no %) | Right: the LFO closes the filter from open (in *once*, a pluck). Left: it starts closed and opens (in *once*, a swell). Full travel spans the whole cutoff range | How far the lid travels and which way: right, it starts open and lowers; left, it starts down and lifts |
| 4 alt **Start** | Where each note starts the LFO, 0 to a whole cycle | `0%` … `100%` | *Loop* restarts here on every note (key sync); *once* skips this far into its sweep, for a shorter, punchier envelope | The lid's height at the note, and the lane's starting value |

The filter is Wavestack's own low-pass, a two-pole state-variable filter
(Q ≈ 1.25, 40 Hz to 14.5 kHz); the track's M3 filter still comes after it. The
sub is a sine one octave below the note (sub2: two), phase-locked to the first
unison copy, mono, added *after* the filter so a closing sweep never thins it.

### The LFO choices

| LFO choice | Filter LFO | Sub |
| --- | --- | --- |
| off | off | — |
| sub | off | −1 octave, fixed level |
| sub2 | off | −2 octaves, fixed level |
| loop+ | loop | −1 octave, fixed level |
| loop | loop | — |
| pump | loop | follows the LFO |
| once+ | once | −1 octave, fixed level |
| env | once | follows the LFO |
| once | once | — |

**Follows the LFO** means the sub's level is how open the filter is, squared:
the same LFO value, curve, Rate, Depth sign and Start as the cutoff, step by
step. In *once* with Depth right the sub decays with the sweep (a sub pluck);
Depth left, it swells in. In *loop* it pumps or trembles with the wah. At Depth
centre the filter is bypassed and a following sub sits at its full level.

**Levels.** The sub peaks at 0.4 of the declared half scale, about the level of
a saw frame's fundamental, and the table path is lowered to 0.8 while a sub is
on; the sum goes through the voice's soft knee, so the output never passes half
scale (every table, Unison 4, Warp full). With a single copy the knee is busy
for at most ~10 % of samples (Shape, Growl, Fold), about what Unison 4 alone
already does. With no sub and the LFO off the voice is bit-identical to
Wavestack before either existed.

## Warp modes

Each table carries one; the factory tables show off most of them.

| Mode | What Warp does | Factory table |
| --- | --- | --- |
| `bend` | Stretches the middle of the cycle, squeezes its ends (Serum Bend+) | PWM |
| `sync` | Hard sync: the frame restarts up to 8 times per cycle | (imports default) |
| `formant` | Windowed sync, up to 4×: the frame's formants shift up without the buzz | Vocal |
| `pwm` | Squeezes the whole frame into the start of the cycle (down to 5 %), silence after | Shapes |
| `mirror` | Plays the frame forward, then backward, as the split moves to half way | Sweep |
| `asym` | Phase-distortion lean: the frame's first half rushes into a shrinking part of the cycle | Glass |
| `flip` | Inverts the end of the cycle, from the end back to half way | — |
| `quantize` | Snaps the read position to 1024 … 8 steps per cycle: stepped, digital | Bits |
| `fm` | Phase modulation by a sine at the note's pitch (Serum's FM from B with B a sine), up to a quarter cycle | Growl |
| `fold` | Drives the frame into a wavefolder, up to 4× | Fold |

## Factory tables

All designed here from scratch in [tools/wavestack/factory.py](../../tools/wavestack/factory.py)
(no Serum factory content) and converted by the same importer the builder uses.

| Table | Label | Frames | Moves through | Warp |
| --- | --- | --- | --- | --- |
| Shapes | Anlg | 12 | sine → triangle → saw → square → narrow pulse | pwm |
| PWM | Pwm | 24 | pulse width 50 % → 3 % | bend |
| Vocal | Vox | 20 | sung a → e → i → o → u → a | formant |
| Sweep | Swp | 24 | a resonant peak climbing the harmonics, over a soft saw | mirror |
| Bits | Bits | 16 | XOR / AND / shift patterns of the sample index | quantize |
| Growl | Grwl | 24 (512 samples) | a saw through gliding o → i formants, folded harder | fm |
| Glass | Glas | 16 | square-number harmonics (1, 4, 9, 16, 25) trading weight | asym |
| Fold | Fold | 16 | a sine wavefolded from clean to dense | fold |

Labels are the Table header value. Build 6 shortened six of them (and cuts any imported
label) to what fits a header slot on the device; `tools/screens/headers.py` measures them.

## Presets

In the builder's order (`definition.json`). Headers are what the device shows
for Table · Position · Warp · Unison; the filter LFO is off unless listed.

| Preset | Headers | LFO (Rate, Depth) | What it is |
| --- | --- | --- | --- |
| Init Saw | `Anlg` `7` `0%` `x1` | — | Shapes at its saw frames, plain: the home sound |
| Super Saw | `Anlg` `7` `0%` `x4` | — | Four detuned saws |
| Sync Lead | `Anlg` `7` `40%` `x2` | — | Shapes squeezed by its warp: a narrow, nasal lead. Shapes warps by *pwm*, so it isn't hard sync |
| PWM Pad | `Pwm` `9` `25%` `x3` | — | A bent pulse under three copies |
| Vox Lead | `Vox` `7` `35%` `x2` | — | A sung vowel with its formants shifted up |
| Harmonic Sweep | `Swp` `13` `10%` `x3` | — | A resonant peak over a soft saw, mirrored. Static: put M4 on Position to sweep it |
| Bit Crush | `Bits` `5` `55%` `x1` | — | Bit patterns, read in coarse steps |
| Growl Bass | `Grwl` `15` `45%` `x2` | — | Gliding formants through FM |
| Glass Bells | `Glas` `9` `25%` `x2` | — | Square-number harmonics, leaning. Sustains while held: shorten M2's decay and sustain for a bell |
| Folded | `Fold` `7` `30%` `x1` | — | A wavefolded sine, the loudest preset |
| Wah Pad | `Pwm` `9` `0%` `x3` | loop (0.6 Hz, +70) | A pad with the filter sweeping |
| Pluck | `Anlg` `7` `20%` `x1` | once (367 ms, +84) | The filter closes once per note |
| Swell | `Pwm` `10` `0%` `x4` | once (3.0 s, −80) | The filter opens once per note |
| Sub Saw | `Anlg` `7` `0%` `x3` | sub | Three saws over a sub an octave down |
| Sub Pluck | `Anlg` `7` `20%` `x1` | env (367 ms, +84) | Pluck, with the sub decaying with it |
| Pump Pad | `Pwm` `9` `0%` `x3` | pump (1.8 Hz, +40) | Filter and sub duck together, sidechain style |

## Finish it on the track

Envelopes, the final filter, modulation, stereo width and effects stay on the
track ([OP-XY fit](../opxy-fit.md)). Starting points (also in the
[shared recipes](../recipes.md#wavestack)):

- **M2 (amp envelope):** the presets hold while the key is down. Shorten decay and
  sustain for plucks and bells.
- **M3 (filter):** `svf` low-pass with some filter-envelope amount for plucks and
  basses. The filter LFO's sweep comes first, M3 after it.
- **M4 (LFO):** a slow triangle **Value** LFO → Position for a moving pad;
  **Element** with the amp-envelope source → Position for an evolving attack;
  **Random** → Position for a table that wanders.
- **Width:** up for unison pads (the voice is a mono sum); the sub stays in the centre.
- **Sends:** FX I reverb for pads; the distortion send for Growl and Fold.
- **Play mode:** legato with portamento for leads.
- **Sub:** *sub* under Init Saw or Growl Bass for a bass that holds its weight
  while M3 opens and closes; *sub2* under a lead played an octave or two up.
  *env* with Depth right is a sub pluck (Rate sets how long the low end rings,
  Start skips into it for a shorter thump); Depth left, a swell. *pump* with Rate
  near the tempo (about 2 Hz at 120 BPM) and Start 0 ducks the sub and the filter
  together; keep Unison up and Width wide for the pad on top.

## The screen

Wavestack and Wavefile share this screen (`screen.h`). Up to twelve of the
table's real frames stand as slices in depth (the first at the front, low and
left; the last at the back, high and right), and the cycle the voice plays is
drawn bright among them at Position's depth. The table also runs as a strip
underneath. Everything is drawn from the voice's own code: the bank the voice
reads (factory and user tables alike, so tables loaded later through the same
bank draw unchanged), Position's crossfade (`position_of`), the warp
(`warp.h`), unison (`unison.h`), and the filter LFO's stepping, shape, cutoff and
low-pass, and the sub's levels (`lfo.h`). What each knob does on screen is in
[the knob table](#what-each-knob-does).

**The hero.** The stack: three paths of up to four slices each (front, middle,
back; light, mid and dark grey), each path snaking out along one slice and back
along the next, so its turns draw the stack's side walls. Fewer frames than twelve
show as many even slices as fit (a two-frame table: both). Over them, the playing
cycle as a 3.5 px white outline. A note lifts it 7 px out of the stack (strike,
about 20 % overshoot, settled in 0.3 s); held notes keep it up, and it settles back,
critically damped, when the last note ends. A fast arp re-strikes it as small
pulses, never a flicker.

**The filter LFO.** The cycle you see has been through the voice's own two-pole
low-pass at the LFO's current cutoff (run round the cycle until it settles), at
a reference note of 244 Hz (about B3): as the filter closes the corners round off
and the cycle empties. The blue lid travels from the top (open) to resting on the
cycle (closed) in step with how far the filter is closed. Silent, the LFO waits at
Start, so the lid shows where the next note begins. While any LFO alternate is
shown, the strip's dots flow into the **lane**: one second from the note, left
to right. Blue is the cutoff the voice will play (down = closed), grey is the
LFO's own shape at full depth, the white dot is now, and the white tick is the
note. A fast loop is a dense zigzag, a pluck is a steep drop then flat, a swell a
climb. With the LFO off the lane previews a loop in grey, so Rate, Depth and Start
always show.

**The sub.** The floor the cycle rides on: twenty beads along the sub's sine (half
of its cycle under one note cycle for -1 octave, a quarter for -2), at its true
height against the table (0.4 against the table's 0.8). Grey when fixed; blue when
it follows the LFO, rising and falling with the lid. The playing cycle rides on it,
so what you see is the sum you hear. The slices behind are the table alone.

**The corner.** The table's name (crisp, up to 15 characters), its warp mode, then
the LFO in words (`LOOP 1.8HZ CLOSES`, `ONCE 367MS CLOSES`, `ONCE 3.0S OPENS`,
`… AT REST`) and the sub (`SUB -1 OCT`, `SUB -2 OCT`, `… FOLLOWS`).

**Colours.** White = the cycle and what plays; greys = structure and the stack's depth;
blue means the filter LFO and nothing else (lid, lane trace, a following sub, the
LFO line).

**Motion.** Every motion is driven by `elapsed` (the device's 60.06 Hz, elapsed
17) and settles: springs, a 0.25 s strip/lane flow, the LFO stepped exactly as
the voice steps it (2,756.25 steps a second). Reduced motion shows a still,
truthful pose: lifted only while held, the LFO at Start, the unison sum unmoving.

## Sound and CPU

Each block the voice crossfades the two frames at Position into one buffer (only
when table, level, frame or crossfade changed), then each copy reads it with
linear interpolation, through its warp. Output peaks at three quarters of the
declared half scale for one copy; a soft knee above that absorbs unison peaks.

Compiled Blackfin inner loops (bfin-elf-g++ -O2, instructions per sample per
copy, both branches counted): plain 22, sync 24, flip 26, pwm 27, mirror 28,
asym 28, fm 31, quantize 32, formant 39, fold 40, bend 42. Four copies at the
heaviest warp are about 10,800 per block plus about 1,000 of overhead; a
Position that moves every block adds the crossfade, 8 per sample of the read
level (2,000 for a 256-sample table, 4,000 for Growl's 512 at its lowest
notes). So about 12,000 worst case with Position still, 16,000 with a moving
Position on Growl's lowest notes. The SDK's host-timed estimate is lower: about
2,500 at its heaviest single setting, 4,500 with full Warp and full Unison
together (aim ≤ 15,000). Eight voices. These are compiled-loop estimates; the
Blackfin ISS measurements follow.

With the filter LFO and sub (Blackfin ISS, one voice, Shape at C2, Unison 4,
mean / p99 cycles per block): no sub, LFO off 10.5k / 13.2k; sub or sub2
11.6k / 14.2k; loop 14.5k / 17.1k; loop+ 15.1k / 17.6k; pump 15.1k / 17.7k.

| File | Owns |
| --- | --- |
| [definition.json](../../machines/wavestack/definition.json), [machine.json](../../machines/wavestack/machine.json), factory presets in definition.json | Controls, presets, resources, identity (engine 43, page 91) |
| [bank.h](../../machines/wavestack/bank.h), [factory.cpp](../../machines/wavestack/factory.cpp), [user.cpp](../../machines/wavestack/user.cpp) | The table banks: format, lookup, factory data (generated), the empty user bank |
| [core.h](../../machines/wavestack/core.h), [engine.cpp](../../machines/wavestack/engine.cpp), [warp.h](../../machines/wavestack/warp.h), [unison.h](../../machines/wavestack/unison.h) | Voice state and sound; warp and unison are shared with the screen |
| [lfo.h](../../machines/wavestack/lfo.h), [sub.h](../../machines/wavestack/sub.h) | The filter LFO, the nine LFO/sub choices and the sub's level (shared with the screen); the sub's sine table (generated by tools/wavestack/sub_table.py) |
| [display.h](../../machines/wavestack/display.h), [display.cpp](../../machines/wavestack/display.cpp), [panel.svg.fragment](../../machines/wavestack/panel.svg.fragment), [preview.svg](../../machines/wavestack/preview.svg) | The 3D screen (artwork generated by tools/wavestack/panel.py, the builder thumbnail by `screen.py --thumbnail`, Init Saw held) |
| [tests/](../../machines/wavestack/tests) | Sound checks (tuning, peak, aliasing, warps, unison) and screen checks |

Tools outside the machine folder, in [tools/wavestack](../../tools/wavestack):
`factory.py` (factory tables), `panel.py` (artwork), `test_table.py` (a
Serum-format test table and its user bank), `render.cpp` (WAV demos with a
stand-in amp envelope, glide and filter), `screen.py` + `frame.cpp` (screen PNGs
and the builder thumbnail from the display code). Motion review: the shared
[screen tools](../screens/tools.md).

### Build 9 finish pass (#2741)

Shared by Wavefile. What you hear:
- **Turning Table morphs** from the old table to the new one over 23 ms instead of jumping, so a Table sweep no longer buzzes.
- **No DC offset**: a gentle 7 Hz high-pass on the oscillators removes the offset that lopsided tables and the pwm/asym/flip/fm/bend warps used to add.
- **Retriggering a playing voice keeps its waveform running** (no click); a new or stolen voice fades in over its first 1.5 ms.
- **sync, pwm, fold and step warps ease off above C5** (half at C6, a quarter at C7), so high notes don't sprout inharmonic aliasing. Below C5 nothing changed.
- Known limit: with the filter LFO in once/env at full closing Depth and a fast Rate, the filter ends near 40 Hz and goes almost silent (a precision limit of the filter, deferred).

CPU (ISS, ideal memory): worst voice block 20,540 → 17,851 cycles, worst display frame 131,506 → 74,532.
Wavefile's table preparation (serum-256): 42.2M → 22.4M cycles. Details: `docs/finish/sound/wavestack.md`.

## Wavefile

[Wavefile](wavefile.md) is Wavestack's storage twin: the same voice and screen,
playing one table you load on the OP-XY with Shift + Sample. Its manual covers
loading, its knobs and presets. How its conversion was built and verified stays
below, under [Table route](#table-route).

## For builders: table format and importer

### Table format

Both banks use the importer's format, defined in the SDK fork
([`tooling/wavetable.py`](https://github.com/etcetc000/open-xy) on our `xyboy`
branch, mirrored by `builder/wavetable.mjs`):

- Each frame is resampled to 2^bits samples (bits 6..11; imports default to
  **256 samples**, 8 bits) by FFT: DC and Nyquist removed, every harmonic the
  source has below the new length's limit kept.
- **Mip levels:** level *l* is 2^(bits−l) samples with harmonics up to
  2^(bits−l−1)−1, the top quarter tapered (raised cosine), down to 8-sample
  frames. Each block the voice reads the longest level whose top harmonic stays
  below 1.25 × Nyquist at its sharpest copy's pitch times the warp's read speed.
- int16, normalized together to a 32000 peak (Serum-style: the table's relative
  frame levels stay as drawn).
- At most 256 frames; more source frames are thinned evenly, keeping the first
  and last. Imports default to at most **64 frames**.

**Memory per table** = frames × (2^bits + 2^(bits−1) + … + 8) × 2 bytes:

| Frame length | Bytes per frame with mips | 16 frames | 64 frames | 256 frames |
| --- | --- | --- | --- | --- |
| 256 (default) | 1,008 | 15.8 KiB | 63.0 KiB | 252 KiB |
| 512 | 2,032 | 31.8 KiB | 127 KiB | 508 KiB |
| 1024 | 4,080 | 63.8 KiB | 255 KiB | 1,020 KiB |

256 samples keeps 127 harmonics: full bandwidth from about 170 Hz up, 8 kHz of
top end at C2. 512 doubles both, for basses that need fizz down low. The
factory bank is 174 KiB; the whole machine (code, tables, eight 2 KiB voices,
screen) compiles to 220 KiB, plus your tables, of the collection's shared 2040 KiB.

### Importer interface (for #2632)

The machine reads two banks: `wavestack::factory_bank` (factory.cpp) and
`wavestack::user_bank` (user.cpp, an empty bank with room for eight records). Each is a `const u32[]` of
bank words in `.rodata`, nothing else, no relocations. The native build compiles
user.cpp into its own object, **`wavestack/user.o`**, defining one global symbol,
**`__ZN9wavestack9user_bankE`**. To give Wavestack your tables:

1. Read each `.wav` with `tableFromWav(bytes, name, {label, bits, warp, maxFrames, frame})`
   from `builder/wavetable.mjs` (or `make_table`/`table_from_wav` in Python). It
   finds the frame size from a `clm `/`srge` chunk, 64 × 256 WaveEdit files, or
   Serum's 2048 default; `frame` overrides. Show the user the frame count,
   memory (`tableBytes`) and the warp mode menu (`WARP_MODES`).
2. `bankBytes(tables)` → the bank (≤ 8 tables: the knob holds 16 slots, 8 are
   factory). `bankObject(bank, '__ZN9wavestack9user_bankE')` → a Blackfin ELF32
   relocatable that `readObject` (builder/core.mjs) accepts, with the bank as
   its `.rodata`.
3. Link it **in place of** the kit's `wavestack/user.o` object when Wavestack is
   selected; the memory meter then counts the tables. Nothing else in the
   machine changes.

**In the builder** (open-xy `xyboy`, #2632): with Wavestack selected, the
Wavetables panel takes the WAVs, shows plain errors (not a WAV, not whole
frames, too many frames, over the memory budget, more than 8 tables), and lets
you name, reorder and remove tables and pick each one's warp mode, frame count
(8 … 256) and length (256 … 2048 samples). The memory meter counts the tables
as "Wavestack tables". Its 3D view draws the selected table in Build 2's screen style; dragging it moves Position in the audition.

- **Preview.** `user.cpp` reserves a 264-byte directory (header + eight empty
  records). `previewModule` (builder/wavetable.mjs) finds that directory in the
  preview module's memory and returns a copy of the module with two more data
  segments. One holds the records, written over the directory, and the other
  holds the samples, above the old memory top. Memory grows to fit but stays
  fixed (initial = maximum), and record offsets are bank-relative, so the
  engine and screen code is unchanged. What the audition plays is what the
  device plays. If `user.cpp` holds generated tables instead of the empty
  directory, the preview can't add imports (the device build still can).
- **Restoring a build.** `layout.json` gains `wavetables` (format
  `opxy-wavetables/1`): each table's name, file, source SHA-256, warp, length
  and frame count. The panel keeps dropped WAVs in the browser (IndexedDB, by
  SHA-256), so reloading the page or loading `layout.json` rebuilds the same
  bank. If a WAV isn't stored, the table waits for you to drop that file again,
  and the build is held until you do. Firmware recognition tries the selection
  with and without the current tables.

Without the builder: `python -m tooling.wavetable a.wav b.wav --warp sync --warp fm --out machines/wavestack/user.cpp`
in the SDK writes the bank as C++. Commit that in a task worktree and publish
to build a personal kit with those tables (factory tables stay first).

## History

How Wavestack got here. The reference above is current; nothing below changes it.

### Filter LFO (#2635)

Will's round-2 request (#2635): a sweep you set on the engine page, without
using the track's M4 LFO. It drives Wavestack's own low-pass, a two-pole
state-variable filter (Q ≈ 1.25, 40 Hz to 14.5 kHz). The track's M3 filter is
still there after it.

Presets: **Wah Pad** (loop), **Pluck** (once, closing), **Swell** (once, opening).
Cost: about +3.9k Blackfin cycles per voice block while the filter is on
(Super Saw ×4 unison: 10.6k → 14.4k).

### Sub (#2660)

Will: "a subosc to the wavetable machine that optionally tracks amp to the lfo."

**Why these choices.** All eight parameter words were in use, and eight is the
firmware's limit, so the sub shares the LFO alternate. Nine equal buckets split
Build 2's three into exact thirds (`⌊9k/2¹⁶⌋ / 3 = ⌊3k/2¹⁶⌋` for every 16-bit
knob `k`), so **every saved value keeps its filter mode**. Within each third
one bucket keeps no sub, the one holding the default (0), every factory preset
(Wah Pad 0.5, Pluck and Swell 0.9) and full right. A project saved by turning
just past the old loop or once boundary (the first third of those buckets) now
gains a sub; that is the trade for fitting a sub at all. Fixed level instead of
a level control (no word to spare; the follow choices give a moving level),
−1 octave as the default because it stays above 27 Hz down to C2, sub2 for
leads, only where the LFO is off (the ninth bucket).

| Build 2 value (Q15) | Build 2 | Now |
| --- | --- | --- |
| 0 – 3640 | off | **off** |
| 3641 – 7281 | off | sub |
| 7282 – 10922 | off | sub2 |
| 10923 – 14563 | loop | loop+ |
| 14564 – 18204 | loop | **loop** |
| 18205 – 21845 | loop | pump |
| 21846 – 25486 | once | once+ |
| 25487 – 29127 | once | env |
| 29128 – 32767 | once | **once** |

(The voice decides on the 16-bit knob, `word >> 15`; at 18204, 21845, 25486 and
29127 the word's next bit picks between the two neighbours, as Build 2's own
boundaries did.)

Presets: **Sub Saw** (sub under a three-copy saw), **Sub Pluck** (env, closing),
**Pump Pad** (pump at 1.8 Hz under PWM). On screen the sub is the floor the
cycle rides on (see *The screen*).

**Cost** (Blackfin ISS, one voice, Shape at C2, Unison 4, mean / p99 cycles per
block): no sub, LFO off 10.5k / 13.2k (Build 2: same); sub or sub2 11.6k / 14.2k;
loop 14.5k / 17.1k (Build 2: same); loop+ 15.1k / 17.6k; pump 15.1k / 17.7k.
The sub is a 2048-entry sine read at the phase's top eleven bits (largest
truncation spur −62 dB below the sub) in its own pass, then one mix-and-knee pass. Memory: +6.3 KiB
(the machine compiles to 229.5 KiB, 4 KiB of it the sine table); each voice grows by 8 bytes.

### The screen, rounds 3 and 4

Round 4 (task 2670, Will: "a cool 3D wavetable view like Serum 2, it's ok if we have
to quantize a bit") made the hero the stack itself, in 3D as Serum draws it. Round 3
(#2654) drew the one cycle you hear big, over the strip, with the unison copies fanned
behind it.

**Budget and cost (round 4).** 4 paths × 64 points (the playing cycle out and back,
three paths of slices), 206 nodes (176 strip/lane dots, 20 beads, lid, cursor, playhead,
tick, two rails), 4 texts, 10 palette entries. `display()` on the Blackfin ISS
(round 4): default timeline about 125k cycles (1.9 % of a frame); native frames
byte-identical to the host build. Round 3 figures:
default timeline 61k cycles (Build 2: 98k), stress timeline 193k worst, 2.9 % of a
frame (Build 2: 132k, 2.0 %); native frames bit-identical to the host build.
Audio unchanged: +3 to +64 cycles a voice block (≤ 0.5 %) from sharing the
filter's coefficient code with the screen.

**Mapping fixes (round 3).** Rate's header now comes from the voice's own step
(it read `4.3hz` at 4.47 Hz, `19hz` at 20 Hz, `0.0hz` at 0.05 Hz); Depth showed `%`
(later dropped: `-100%` overran the header slot);
Start, Unison and the LFO alternates are visible at every setting. One audio bug:
`lfo::along` multiplied in signed 32 bits and overflowed on Rate's last segment,
so Rate above 99.15 % (full right included) ran at 8.4–9.2 Hz instead of 19.6–20 Hz.
Fixed; only projects with Rate above 99.15 % and the filter LFO on change (they now
run at the labelled rate). All presets and every saved value elsewhere are
bit-identical (`screens.py audit --against task/2651`).

### Table route

**Both routes are available.** Wavestack (engine 43 / page 91) keeps its factory
and builder-imported banks and its permanent Table mapping. **Wavefile** (engine 47 /
page 95) is its storage twin, using the SDK 1.3 sample engine with an own screen
([storage contract](../storage.md)). The original machine's projects and presets
keep exactly the same sound and picture.

#### Storage conversion and limits

Stock decodes WAV to 16-bit mono/stereo PCM and drops the `clm `/`srge` frame-size
chunks. Wavefile uses the importer's **unmarked-file length inference**: the first of
2048, 1024, 512, 256, 128, 4096 that divides the length into 1–256 cycles. Other
lengths decline. Exactly 16,384 samples is either WaveEdit's 64 × 256 or a Serum
table of 8 × 2048 (seven of the Serum 2 factory tables), so there Wavefile looks at
the content (#2671, `convert.h` `serum_eight`): every 256 samples of a WaveEdit
bank are one whole cycle, so the eight 256-sample sums inside any 2048 samples sit
at the frames' DC, while a 2048-sample cycle's fundamental swings them. Serum when
their spread exceeds 0.15 of the samples' own (Serum tables measure 0.27–0.97,
WaveEdit banks 0, or under 0.07 with 5 % DC offsets per frame);
[tools/wavefile/eight.py](../../tools/wavefile/eight.py) recalibrates it on any
library. A file whose intended cycle differs from the length inference otherwise
needs re-exporting with an unambiguous length. PCM/float WAV formats supported by stock
are accepted, up to its 882,000-sample-frame limit. Sample rate does not change
oscillator tuning. Stereo channels are averaged.

Preparation uses the same thinning (64 frames, preserving both ends), 256-sample
base cycle, six mip lengths (256..8), DC/Nyquist removal, raised-cosine harmonic
taper and **joint 32,000 peak** as the importer defaults. Integer FFT rounding
introduces small numerical differences from the floating-point builder converter;
no conversion runs in the audio callback. The resulting **WSTK bank** feeds the
same `voice.h` and `screen.h` as the compiled banks. The two folders' shared headers
are kept identical by a machine test.

A maximum table occupies **64,552 bytes**. Wavefile's **1 MiB per-chip allowance**
can hold sixteen maximum tables; every analysis machine also shares the SDK's
**2 MiB runtime pool**, so other analysis users and retained voices can reduce
that count. Preparation scratch is about 34 KiB in the module, reused per job.
Both chips prepare their own copy; the display can lag audio briefly.

#### Stuck on LOADING, fixed (#2671)

Will's Build 3 review: Wavefile sat on **LOADING** after Shift + Sample. Cause, in
the SDK: the shared sample-machine table asked each machine's screen-aware
`_ready()`. The audio chip has no screens, so there Wavefile was never an owned
sample engine (no table prepared, voices silent). On the GUI the same check also
needs the page's artwork to be loaded (screen object word 2) at the moment stock
gathers the track's sample; when it is not, the sample is never assigned, the GUI
never prepares its copy, and nothing re-gathers until the path changes, so the
screen waits forever. (Which of these Will hit on the device is not observable
here; the fix removes both.) The table now asks `_record_ready()`, as the LFO and router
tables already did (open-xy `task/2671`). `tools/sample-screen-probe.mjs
PROBE_ASSIGN=1` runs the whole chain in the firmware's own code (gather snapshot,
desired-list add, file worker, screen lookup) with real readiness answers:
Build 3's SDK with no screen in place prepares nothing; the fix prepares and
draws with or without it.

Checked against the Serum 2 factory library (`/Library/Audio/Presets/Xfer
Records/Serum 2 Presets/Tables`, 288 tables: 273 float and 14 16-bit 2048-cycle
tables, one 1024-cycle): every file converts at its `clm` cycle (verify.py, 287
above 70 dB against the importer, Saw Square 69.4 dB / worst sample 25 of 32768),
decodes, prepares, draws and plays through the ABI-2 preview (preview.mjs, all
288), and 14 of them (256-frame float, 16-bit, all seven eight-frame tables,
Waveterminal, one-frame Chord, Rich Pluck) prepare and draw in the built firmware's
cache on the ISS: 147 ms for 256 frames, 21 ms for eight, under 0.15 s each.
Four tables are quiet at A4 by design: Rich Pluck decays to silence in its middle
frames; Chord, C Morph and Pieceful keep all their energy above harmonic 31, which
the A4 mip level (octave-spaced, shared with Wavestack) drops. They sound lower down.

#### Storage verification (#2662)

No device install was performed. Device load/save/power-cycle, two tracks, transpose
and real CPU/dropout checks remain in [the integration checklist](../storage.md#device-checks-for-build-3-2659).
Host/ISS evidence and the mapping decisions are in [Wavefile's audit](../screens/audit/wavefile.md).

- All eight factory tables exported as Serum-format float WAVs, plus public Surge
  **Sine To Sawtooth HQ**, **Tri-Saw HQ** and **Harpsi**, decode, prepare, draw and
  play through the actual ABI-2 WASM preview. Headless Chrome also exercises the
  real Load WAV control (Tri-Saw HQ, held RMS 0.0112, no console errors).
- Against the SDK importer on the same decoded PCM: 74.7–86.8 dB signal/error,
  worst individual difference 48 / 32768. Normalization and mip/thinning rules
  match; silence, DC and Nyquist-only input stay silent.
- Blackfin ISS, 400 MHz ideal memory: a 256 × 2048 source prepares in **147.14 ms**,
  worst step **1.95 ms**. Default audio maximum **6,798 cycles/voice/block**;
  heavy FM/full Warp/Unison/pump maximum **21,390** (eight voices exercised).
- Ready-screen default/stress timeline maximum **193,513 cycles/frame** (2.91% of
  a 60.06 Hz GUI frame); all 450 frames match the host. Every empty/loading/failed
  frame also matches. These timings exclude stock SVG painting, interrupts and
  cache misses and are not device CPU readings.
- The 14-machine core + eight xyboy firmware authenticates all **101 exact edits**,
  occupying **1,168,792 bytes / 2,088,960** (1,141.4 / 2,040 KiB). The firmware's
  controller/sample worker on the ISS selects page 95, routes primary/alternate
  turns, preserves M2, passes the filename and draws a valid screen. Two maximum
  generated tables coexist in the cache, including with Timestretch analysis enabled
  (244.54 / 235.45 ms total worker cost for the first / second file).
- A personal two-machine kit verifies every selection against GNU ld and checks
  reconstruction in both profiling modes. SDK public checks: 205 Python tests
  in normal and optimized mode (10 private-fixture skips), 97 browser tests.
  Full release verification is guarded to Windows x86_64 by the SDK's tool pins;
  this macOS run does not qualify a release.
- Wavestack compared with `task/2654`: **177** audio cases plus **450** default/stress
  frames bit-identical, repeated with a real imported user bank; the standard
  mapping compatibility audit passes all **33**
  old-project/default cases. No mapping or saved-sound changes in this task.

Reproduce with `OPEN_XY_SDK` pointing to open-xy `task/2662`:

```sh
bin/sdk test --machine machines/wavestack --machine machines/wavefile
python tools/wavefile/verify.py --out PRIVATE/verify TABLE.wav ...
python tools/wavefile/review.py --wav TABLE.wav --out PRIVATE/review --native --audit
node tools/wavefile/preview.mjs PRIVATE/preview PRIVATE/proof TABLE.wav ...
bin/cycles-sample machines/wavefile --wav TABLE.wav --poly 8 --blocks 100
```

Public test WAVs: [Surge's Basic tables](https://github.com/surge-synthesizer/surge/tree/main/resources/data/wavetables/Basic)
and [Harpsi](https://github.com/surge-synthesizer/surge/blob/main/resources/data/wavetables/Sampled/Harpsi.wav).
The private evidence records their SHA-256 hashes; no third-party WAV is bundled.
