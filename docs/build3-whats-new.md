# Build 3 — review card

**Build 3, including Reese audio and screen note tracking, is accepted by Will (2026-10-26).** Builder: https://<tailnet-host>:8461 (tailnet, desktop Chrome/Edge).

## Same install as before

Load your OS file in the builder, keep the backup, choose machines, download the Mac
install ZIP, extract it and copy its contents to the OP-XY root as before. Continue
the wizard to write the OS before restarting; copying alone is not the final step.
Save the layout. Keep all seven original xyboy machines and add **Wavefile** for storage tables.
The six Core choices are available too: 2op FM, Macro Osc, Karplus, Timestretch,
Ring Mod and Ping Pong. Existing engine/page numbers stay fixed.

## Five new screens: what to look at

| Screen | Try this |
|---|---|
| **Wavestack** | Scan Position through the flipbook, turn Warp and fan Unison. Press encoders for LFO/Rate/Depth/Start: the blue lid and lane should agree with the sound. Try **Sub Saw**, **Sub Pluck**, **Pump Pad**; beads under the cycle are the sub. `sub/sub2` are fixed, `pump/env` follow the filter LFO. Centre Depth means no pumping. |
| **Maul** | White floating fangs and yellow eyes, from your Feed Me reference. Bite grows fangs and tilts the eyes; Jaw changes the vowel; Crush cracks the tips and squints. Play chords and a fast arp: one chomp per note gesture. |
| **Rupture** | Strike the metal comb. Tear crowds the tines against spreading partials; Heat glows at the tips; Body changes spacing. Listen for the steadier low end after each strike. |
| **Hoover** | Morph reshapes turbine blades, Stack unfolds rings, Dive launches/drops the rotor, Ensemble sways them. Noise draws air, Squash clamps, Drive heats the core. *(Build 3 screen. Replaced by the spectral wall in Build 7 and by the Raked map in Build 8; see [hoover.md](machines/hoover.md).)* |
| **Reese** | Beat now follows pitch: twice as fast per octave up, half per octave down, around MIDI 36 (65.406391 Hz). Rings follow the highest held MIDI note; `BeatR`/`r` remains the knob’s reference Hz. Stack adds rings; Sub is the calm hub; Drift shifts axes. Dirt matches Hoover. |

## Load a Serum WAV on the device

1. Copy a Serum **WAV wavetable** into the OP-XY sample storage using Field Kit/MTP.
2. Select **Wavefile** on an instrument track, open **M1**: `NO TABLE` initially.
3. Hold **Shift + Sample**, choose the WAV, leave the browser. Its name and `LOADING`
   should become a real waveform within about a second. Play and sweep **Position**.
4. Encoder 1 is **Mode** (warp type); the other knobs and pressed alternates are
   Wavestack's. Check that encoder 3 clicks select its alternate, not sampler play mode.
5. Try a 16-bit and a 32-bit-float WAV. Check tuning (a sine at A4 = 440 Hz), transpose,
   saving/reloading and power-cycling. Try two tracks with different tables, then load
   another table while chords play. Keep the files in place: projects store their paths.

One file per track is the supported review setup. At most 64 frames are retained;
stereo is averaged. The stock loader drops frame-size metadata: most Serum files use
2048 samples/cycle, but **exactly 16,384 samples is interpreted as WaveEdit 64×256**;
re-export an eight-frame Serum table with another frame count. Unsupported files or
exhausted analysis memory show `NOT A TABLE / NO ROOM` and stay silent.
If it hangs or misbehaves, reinstall the official **OS 1.2.0 .tfw** using
[the recovery steps](review-guide.md#install-about-10-minutes), then report the last action.

## Sound and CPU checks

Mapping fixes intentionally change intermediate dirt settings (Warehouse/Filth),
Reese Stack between its anchors, Rupture's Tear tails, and the top of Wavestack Rate.
Old LFO knob positions can now add a sub; factory presets keep their prior sub state.
Reese saved sounds now beat faster above MIDI 36 and slower below it, including
glide/bend; reference rounding can differ slightly too. Maul audio is unchanged.
808lab and Patchboy are unchanged.

For the follow-up, play Reese at MIDI 24, 36 and 48 with Drift off and Beat around
75%: listen for roughly 1.8 / 3.6 / 7.2 Hz beating. Then try glide and an eight-note
chord. Rings follow the highest held note and retain it through release. The gate map
does not expose continuous glide, pitch bend or oscillator tuning to the display.
Reese all-max audio reaches 38,472 cycles/voice/block (about 6.6% of a core per
voice before stock processing); display peaks at 99,562 cycles/frame (1.49%).

Try eight-note chords and 1/32 arps, especially Hoover with dirt and Wavefile with
Unison/filter/sub. On Projects, the CPU meter appears at **70%** and blinks at **100%**.
Report the highest reading and any dropout, including while loading a table. The
emulator figures do not predict combined-track device load. One line per machine
with what you like, what feels wrong and CPU is enough.

Current release: `20261026-144628-ydy28lj5` (xyboy `79dbb4b`, SDK `fb5d635`).
Use the same installer again for Reese audio and screen note tracking; the earlier OS file is recognized.
