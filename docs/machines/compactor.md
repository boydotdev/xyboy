# Compactor — a peak clipper and limiter for a send

Compactor puts a ceiling on a send bus: no sample of what you send it gets past **Limit**.
At Release, Ahead and Hold zero it is a hard clipper; turn them up and it becomes a smooth
limiter. It is a stereo send effect (FX I or FX II), FX identity **21**, stock FX page **21**.
For kick-to-bass ducking use the [Mother/Ducker LFO types](../recipes.md#mother-ducker-lfo-page):
Compactor's older Duck and Key modes still work, but are no longer its job.

| Knob | Turn: what it does | Header (what you see) | What you hear |
| --- | --- | --- | --- |
| 1 (dark grey) | **Limit**: the ceiling, about −60 to 0 dB of the send | `0.1%` … `100%` (sample amplitude: 9.4 % ≈ −20.6 dB, 50 % ≈ −6 dB) | Lower = more of the peaks flattened |
| 2 (mid grey) | **Range**: Duck mode only | `25%` … `200%` | **Nothing in Clip** (the default mode) |
| 3 (light grey) | **Release**: how fast the gain comes back, 0–1 s | `0ms` … `1s` | 0 = hard clip (buzzy on loud material); longer = smoother, more pumping |
| 4 (white) | **Dry**: the source's own level beside the effect | `0%` … `100%` | Dry 0 % with full send replaces the tracks with the limited version |
| Shift + 1 | **Ahead**: lookahead, 0–1.45 ms | `0ms` … `1.5ms` | Catches a transient's start; delays the bus by that much |
| Shift + 2 | **Hold**: keeps the gain down before release, 0–100 ms | `0ms` … `100ms` | Less distortion on low notes |
| Shift + 3 | **Stereo**: 0 % = both sides limited together, 100 % = each on its own | `0%` … `100%` | Linked keeps the stereo image steady |
| Shift + 4 | **Mode**: Clip / Duck / Key / Bypass | `clip` `duck` `key` `bypass` | Clip is the instrument. **Key is silent on its own** (it feeds Duck on the other bus); **Bypass passes the send through unchanged, so with Dry up you hear the source twice (+6 dB at Dry 100 %)** |

Nothing on screen shows whether Limit is touching the signal: listen, or start at the top
and lower Limit until the loudest hits flatten. Limit is relative to the send level, so a
quiet send needs a low Limit before anything happens.

**FX III / FX IV** (builder option `auxfx`): until node #2750's fix, choosing Compactor there
starts every control at 50 %, which puts Mode on Key (silence), and the Shift row can't be
reached. Use it on FX I/II.

## Clip a track or group

Select **compactor** on Auxiliary FX I or FX II (Shift + that FX track button,
white encoder, click/M1 to confirm). In Mix → M1 send source tracks to that bus.
Full send with Dry 0% replaces their dry contribution. Use Clip, Stereo 0%,
Ahead/Hold/Release zero, then lower Limit until peaks compress. Increase Release
or Ahead for smoother handling. This is the normal bus workflow, also used by
[OTT](ott.md#use-it-on-tracks-or-a-shared-bus).

## Kick-to-bass ducking

Use the **Mother/Ducker LFO types** instead (track M4 page, Shift + M4: kick
→ mother, bass → ducker; [recipe](../recipes.md#mother-ducker-lfo-page)). They
duck any track from any other without occupying FX I and FX II. Compactor's
Key and Duck modes still work as before (Key on FX I with Dry 100%, Duck on
FX II with Dry 0%, kick sent only to FX I and program only to FX II).

## Starting sounds

All normalized settings are in `definition.json`; stock loads the default,
while the named additional presets are manual recipes: encoder positions in
percent, with the header you will see in brackets.

| Recipe | Limit | Range | Release | Dry | Ahead | Hold | Stereo | Mode |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Peak Clip | 75 (`18.8%`) | 42.86 | 0 (`0ms`) | 0 | 0 | 0 | 0 | Clip |
| Soft Catch | 60 (`6.3%`) | 42.86 | 35 (about 123 ms) | 0 | 50 (`0.7ms`) | 15 (`15ms`) | 0 | Clip |
| Kick Duck | 65 (`9.4%`) | 42.86 | 10 (`10ms`) | 0 | 0 | 0 | 0 | Duck |
| Smooth Duck | 60 | 50 | 50 | 0 | 50 | 15 | 0 | Duck |
| Key Send (silent alone) | 65 | 42.86 | 0 | 100 | 0 | 0 | 0 | Key |
| Bypass (not a sound) | 65 | 42.86 | 0 | 0 | 0 | 0 | 0 | Bypass |

42.86% Range position gives 100% sensitivity. Release position 10 gives 10 ms;
Ahead 50 gives 32 samples. Adjust Limit for the actual bus level.

Verification and artifacts: [effect verification](../effects-verification.md).

## Background

The name is Will's request. [Kilohearts' Compactor](https://kilohearts.com/products/compactor) is
a sample-level limiter/ducker with an external key for ring-mod sidechaining
([introduction](https://kilohearts.com/blog/introducing_kilohearts_compactor)); this machine
takes those two behaviours as its design. It is an original fixed-point processor, not a
binary-compatible clone, and requires SDK 1.4 (`open-xy task/2667`).

Details: Limit is exponential by octave with linear interpolation between anchors. Range below
100 % ignores quieter keys; above 100 % increases attenuation from quiet keys. Stereo links
detector amplitudes without mixing audio between channels. **Duck** applies inverse
key-amplitude gain, reaching silence at the threshold (earlier when Range exceeds 100 %); no key
means recovery to unity. Changing mode clears old delay contents. Lookahead delays the program
while responding to the current key; the minimum gain is held through that delay (it is not a
gradual attack ramp). Dry is not delay-compensated: use Dry 0 % with lookahead to avoid comb
filtering. There is no oversampling, true-peak detector or RMS mode; short release
intentionally allows ring-mod coloration.

## Proposal (tier 3, branch `task/2746-compactor-soft-knee`, not merged)

Will found Compactor "too confusing" (#2701). The main fix is on the main branch: the manual
and listing now say what it is (a ceiling for a send) and which controls matter. This branch
adds the one control change that makes the main row self-explanatory: **Range becomes
"softness" in Clip.** At 100 % and below (the default and every saved project) Clip is
unchanged. Above 100 % limiting starts gently below Limit (a second, lower ceiling at
Limit / Range, down to −6 dB at 200 %, averaged with the hard one), and still no sample passes
Limit. Duck is unchanged. Cost: up to 25,875 cycles per block (from 15,860) only while
softened. A/B (Range swept 0 → 100 % of its travel, default program):
`/Volumes/2TB_WD/OPXY-SDK/private/work/2746/fx/ab-knee-{A,B}/compactor/sweep-range.wav`
(B is 0.6 dB quieter in RMS, same peak). Further simplification for #2748 if Will wants it:
re-label Range "soft", default Release to 50 ms, and drop Key/Bypass from the manual's presets.
