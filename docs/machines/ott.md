# OTT — three-band send dynamics

Three-band "over the top" compression for a send: quiet detail in each band is lifted, loud
material is pressed down, so everything you send it comes back dense and bright. It is a stereo
send effect (FX I or FX II), FX identity **11**, stock FX page **21**, and processes other tracks.

| Knob | Turn: what it does | Header (what you see) | What you hear |
| --- | --- | --- | --- |
| 1 (dark grey) | **Depth**: how much of the dynamics act | `0%` … `100%` | 0 = untouched; up = denser |
| 2 (mid grey) | **Time**: attack 0.2–20 ms (release is about 50× that) | `0.2ms` … `20.4ms` (attack only) | Short = grainy, pumping; long = smoother |
| 3 (light grey) | **Gain**: wet output, unity at the centre | `0x` … `2x` | Most of the change is below the centre (0 → 1× is silence → unity, 1× → 2× only +6 dB) |
| 4 (white) | **Dry**: the source's own level beside the effect | `0%` … `100%` | Raise for parallel compression |
| Shift + 1 | **Up**: upward strength, up to 12 dB lift | `0%` … `100%` | Quiet tails and room rise |
| Shift + 2 | **Down**: downward strength, up to 4:1 | `0%` … `100%` | Peaks press down |
| Shift + 3 | **Low**: low-band level | `0.5x` … `2x` | Thinner ↔ heavier bottom |
| Shift + 4 | **Sens**: moves the whole detector window down 0–72 dB | `1x` … `4096x` (long values such as `2940.4x` can run past the header) | Decides whether OTT reacts at all: see below |

Nothing else on screen moves: OTT has no gain-reduction view, only these headers. **Sens is the
control that matters first.** OTT's thresholds sit at −36 dB (lift) and −18 dB (press) of the
send at Sens 1×; Sens slides both down (256× ≈ −48 dB). Stock send levels can be very quiet, so the
default is 256×. Set it by ear: turn Sens up until Down audibly catches the peaks, then set Up for
how much of the decay should rise. If the default sounds squashed and quieter than the source,
your send is hotter than expected: turn Sens down.

**FX III / FX IV** (builder option `auxfx`): until node #2750's fix, choosing OTT there starts
every control at 50 % (Sens 64×, Dry 50 %), and the Shift row (Up, Down, Low, Sens) can't be
reached. Use it on FX I/II for now.

### How it works

The low, middle and high bands have independent upward/downward gain control, with a shared
left/right detector per band, so the stereo image stays linked. Two complementary TPT splits at
about 150 Hz and 2.5 kHz reconstruct the input exactly before dynamics; they are gentle
first-order bands, not a clone of Xfer's filters. Shift **turns the second row**, rather than
fine-adjusting these eight-control effects; on release the first row returns. Core Ring Mod/Ping
Pong keep their four-knob Shift fine behaviour. The fixed-point log approximation has less than
0.52 dB error. Maximum lift is finite even at silence; no noise is generated. Gain updates every
eight samples. The envelope continues while Depth is zero. Depth zero, Low 1× and Gain 1× are a
bit-exact processor bypass. Zero Gain silences the wet return. Extreme boosts saturate at full
scale rather than wrapping; this is intentional coloration, not a true-peak limiter. Automation
can create gain steps; it is not oversampled. Requires the SDK 1.4 additions (`open-xy
task/2667`); all published identities and parameter slots are unchanged.

## Use it on tracks or a shared bus

1. In **Auxiliary**, select **FX I (track 7)** or **FX II (track 8)**. Hold Shift
   and that FX track button, choose **ott** with the white encoder, confirm with
   its click or M1.
2. Open **Mix → M1**, select a sounding instrument track. Dark gray raises its
   FX I send; mid gray raises FX II. Repeat for every source to compress together.
3. For replacement processing, set the chosen source send to full and OTT Dry
   to **0%**. Start Gain at 1× and Depth at 25%. Adjust Shift + white Sens to
   the bus level (raise it until Down affects the peaks). Leave the other send at zero
   while checking this route.
4. For parallel processing, use a lower send and/or raise Dry, then lower Gain
   to match loudness. Dry restores the original source; it does not turn down
   the wet return. Full send plus Dry 100% deliberately adds both paths.
5. To compare, use the neutral settings above, or set the source send to zero.
   To hear only the source while keeping the route, use Gain 0× and Dry 100%.

These operations follow TE's [FX selection](https://teenage.engineering/guides/op-xy/fx)
and [Mix sends](https://teenage.engineering/guides/op-xy/mix). The stock firmware
integration probe verifies full-send dry removal, silent wet gain, restored dry,
and zero-send source audio. It exercises actual stock source/mixer/effect code,
not an instrument with an internal compressor.

## Starting sounds

The complete normalized presets are in `definition.json`; the stock FX selector
loads the default only. Additional presets below are **manual recipes**, not a
new preset browser. Knob positions in the table are normalized percentages;
the screen shows mapped units, e.g. Gain position 50 gives 1×.

| Recipe | Depth | Time | Gain | Dry | Up | Down | Low | Sens |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Gentle Lift | 25 (`25%`) | 65 (`4.1ms`) | 45 (`0.9x`) | 0 | 50 | 60 | 50 (`1x`) | 0 (`1x`) |
| Dubstep | 85 (`85%`) | 30 (`0.8ms`) | 35 (`0.7x`) | 0 | 100 | 100 | 55 (`1.1x`) | 0 (`1x`) |
| Drum Detail | 55 (`55%`) | 55 (`2.6ms`) | 40 (`0.8x`) | 0 | 80 | 70 | 50 (`1x`) | 0 (`1x`) |
| Parallel | 65 (`65%`) | 40 (`1.3ms`) | 22 (`0.4x`) | 100 | 90 | 85 | 50 (`1x`) | 0 (`1x`) |
| Bypass (not a sound) | 0 | 50 | 50 (`1x`) | 0 | 0 | 0 | 50 | 0 |

Preset recipes use Sens 1× for normalized reference audio. **After dialling a recipe, set Sens
back to your bus's value** (as above): at a quiet stock send level, Sens 1× makes these recipes
static boosts with no dynamics. Sens changes detector level, not output gain.

Finish the sound with the source track's M2/M3/M4 controls. A quiet decay into
OTT is a useful way to hear the upward lift; gain-match before judging loudness.

Verification and artifacts: [effect verification](../effects-verification.md).

## Proposal (tier 3, branch `task/2746-ott-gain-taper`, not merged)

**Gain in decibel steps.** Today Gain is linear 0–2×: the bottom sixteenth of the knob spans
silence to −18 dB and the top half adds only +6 dB. The proposal places seven anchors evenly:
off, −18, −12, −6, 0, +3, +6 dB (0, 0.125, 0.25, 0.5, 1, 1.41, 2×), linear between, with unity
(an exact bypass detent) at two thirds of the travel; the default and the recipes move so they
keep their level. Saved projects at the old centre would play 2.5 dB quieter (0.75×).
A/B (Gain swept over its travel): `/Volumes/2TB_WD/OPXY-SDK/private/work/2746/fx/ab-gain-{A,B}/ott/sweep-gain.wav`.
Not proposed here (needs Will's device level first): moving Sens's default so the default
preset lands near the source's loudness on a real send (#2738 fit #1).
