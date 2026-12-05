# Haas — the track FX

The Haas knob of 808lab, Reese and Hoover as a send effect (#2757): one channel of what you send it
up to **0.68 ms** late, so the sound leans left or right without an echo. Stereo send effect for
FX I / FX II (and FX III / FX IV with the builder option `auxfx`); requested FX identity **23**,
stock FX page **21**; the published layout is authoritative. Machine id `haasfx`, name **Haas**.

| Knob | What it does | Header | What you hear |
| --- | --- | --- | --- |
| 1 **Haas** | The offset, 30 sin(2π·Haas) samples: 0 and 100 % centred, 25 % the right leads by 0.68 ms (the left is late), 75 % the left leads. Ramped and interpolated per sample | `0%` … `100%` (stock FX page) | The send leans to the leading side; sweeping turns through the image without a jump |
| 2 **Dry** | The source's own level beside the return (`dryParameter`, as OTT and Compactor) | `0%` … `100%` | 0 with full send: only the Haas'd copy, the track moved as a whole (an insert). Raise it for a blend |

Default Haas 25 % (`R`), Dry 0. Presets: Right (25 %), Left (75 %), Subtle Right (12.5 %, 0.48 ms),
Subtle Left (87.5 %).

**Why 0.68 ms.** Under about 1 ms the two copies still fuse into one image that sits toward the
earlier side (summing localization; a head's own interaural delay tops out near 0.6–0.7 ms). From
1–2 ms it becomes the classic precedence/width effect and past ~30 ms an echo. Staying inside the
fused zone keeps it nearly imperceptible as an effect, a placement rather than a sound. Summed to
mono the late side combs from 735 Hz up; bass fundamentals are untouched.

## Use

1. Put Haas on FX I (or FX II).
2. On the track to move, send it fully to that FX; keep Haas's Dry at 0. The track now sits where
   Haas puts it. For a gentler shift, lower the send or raise Dry (both copies then sum, which
   combs).
3. Turn Haas: 25 % right, 75 % left, 0 % centred. An LFO on Haas (FX page) ramps it round smoothly.

## How it works

`fx.cpp` calls the SDK's `opxy::haas::process` (`opxy/haas.hpp`), the same stage the synths use:
a 32-sample ring per channel, the late channel read between samples. Centred, both channels pass
exactly. State 264 bytes (limit 476), no buffer.

## Verification

`bin/sdk test --machine machines/haasfx` (host): centred passes both channels exactly at 0 % and
100 %; 25 % leaves the right untouched and puts the left 30 samples behind (to 1/65536 of a sample
after the first block's glide in), 75 % the reverse; a whole-turn sweep never steps more than the
tone itself. `bin/perf-deep --check haasfx` and `bin/sound-audit --machine haasfx` for ISS cycles
and sound.
