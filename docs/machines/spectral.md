# Spectral

A sample-driven spectral instrument for tonal percussion, bells, metallic hits and bass one-shots.
**Engine 48 / page 96**, SDK 1.3 sample engine with its own screen. Four pooled mono voices across
all Spectral tracks. Existing machine identities and parameter vectors are unchanged.

## Load and play

1. Copy a WAV into the OP-XY's sample storage using Field Kit/MTP. Select **Spectral**, then M1.
2. **Shift + Sample** opens the stock browser. Choose the file and leave the browser. The filename
   and `ANALYSING SPECTRUM` become spectral tines when preparation completes.
3. Hold a note and turn **Position**. A static position sustains that part of the sample indefinitely.
   It does not play the file once or advance on its own. Set M4 Value → Position for the reference's
   repeated scans; try a descending ramp or triangle at 1/8, with Position near 5% and enough depth
   to cover the attack and quiet tail.
4. Turn Spread; press each encoder for its alternate compression control. On this SDK, **encoder
   clicks select alternates; Shift + encoder is fine adjustment of the selected control**. Shift +
   Sample remains the file picker. There is no private file picker or new Shift-bank firmware hook.
5. Use M2 for gate/release, M3 for final filtering, and Shift+M2 for mono/legato/glide. A linked
   Simple/808lab track can supply the separate low layer heard in the demonstration.

Ordinary PCM/float WAV decoding, file selection, caching and project path persistence are the
existing stock/SDK service used by Wavefile. This instrument accepts arbitrary lengths, not just
wavetable frame multiples. Stereo is averaged. Source rates 8–192 kHz are accepted; the loader
retains at most **882,000 frames** (20 s at 44.1 kHz). Keep source files in place when saving projects.
Browser previews also have Load WAV. No factory audio is embedded: the presets need a chosen sample.
The delivered rim/bell/scrap WAVs are original generated examples and may be reused.

The source's original pitch is preserved at MIDI 60 (C4) with Spread 1:1.
It does **not** detect a fundamental or automatically tune percussion to C. Pitch/bend/glide follow
all 64 incoming pitch samples; tune the track to the source if harmonic tuning matters. Sample-page
trim/reverse/loop settings are intentionally not oscillator controls: Position reads the complete
analyzed file. With multisample zones each note uses its assigned file; the display shows the first
zone, as the current SDK specifies. One file per track is the clearest setup.

## Permanent parameter order

| Slot / encoder | Parameter | Audible meaning | Display |
|---|---|---|---|
| 0 / 1 | Position | Frozen sample time, 0–100%; interpolate adjacent analysis slices | Playhead on the lower source-envelope rail; tine heights follow the sample |
| 1 / 2 | Spread | Log-frequency distance from C4 scaled **0.5:1–2.0:1**; **33⅓% = 1:1**. `f_out = C4 × (f_source/C4)^stretch × note/C4` | Tines move to the same transformed frequencies; header is the stretch ratio |
| 2 / 3 | Focus | Broad spectral emphasis swept from 80 Hz to 8.192 kHz at the C4 reference. 0% is fully open; first 12.5% introduces the emphasis. Away from its centre, attenuation reaches 12 dB | Collar marks the emphasis centre; tine heights use the same gain curve |
| 3 / 4 | Smear | Average the current time with two neighbours, up to ±12.5% of file length, weighted ½ + ¼ + ¼. Broadens transients and fills quiet gaps | Paired marks widen around Position; heights show the resulting spectrum |
| 4 / click 1 | OTT | Dry-to-compressed amount plus up to 9.5 dB makeup, with a bounded smooth safety curve | Orange three-band clamps appear in alternate view |
| 5 / click 2 | Up | Upward compression below approximately −42 dB, up to 24 dB lift; near-silence gate | Lower jaws rise |
| 6 / click 3 | Down | Downward compression above approximately −30 dB; ratio grows from 1:1 to 12:1 | Upper jaws close |
| 7 / click 4 | Time | Approximately 0.2–8 ms attack and 12–400 ms release | The release wedge lengthens with log(release) |

### What the headers read, and the defaults

| Control | Header | At 0 / 25 / 50 / 75 / 100 % | Default |
|---|---|---|---|
| Position | percent | `0%` … `100%` | 20 % |
| Spread | stretch ratio | `0.5:1` `0.9:1` `1.2:1` `1.6:1` `2.0:1` | 33⅓ % = `1.0:1` (home) |
| Focus | emphasis centre at the sample's C4 | `off` `.25k` `.81k` `2.6k` `8.2k` (80hz … 99hz, .10k … .99k, 1.0k … 8.2k) | `off` |
| Smear | percent | `0%` … `100%` (±0 … ±12.5 % of the file) | 0 % |
| OTT | percent | `0%` … `100%` | 65 % |
| Up | percent | `0%` … `100%` (0 … 24 dB lift) | 65 % |
| Down | percent | `0%` … `100%`; ratio 1:1, 1.85:1 at 50 %, 3.2:1 at 75 %, 12:1 at 100 % | 80 % (≈ 3.7:1) |
| Time | release time | `12ms` `.11s` `.21s` `.30s` `.40s` (attack 0.23 … 8 ms alongside) | 35 % = `.15s` |

Position is linear in file time. On a percussive hit the top half is the decayed tail and is
near silent; the useful zone is the attack and early body (roughly 0–40 %). Smear acts over time
and Up only lifts what OTT lets through, so both can sound idle on their own at the defaults.

Every slot is an M4 LFO destination. The mod-matrix synth1–4 destinations are the four primaries.
Smear is a **time-domain blur of the spectral envelopes**, not reverb or stereo width. Focus is
spectral weighting before resynthesis, separate from M3's track filter. The GUI illustrates the
prepared spectrum and compressor **settings**, not measured audio gain reduction: the SDK has no
cross-chip envelope telemetry. A note is a gesture: the rack springs up about 8 % and the tip
dots light (about 10 % overshoot, settled in ~130–200 ms); a new note while held kicks it again;
release springs it back, leaving the frozen spectrum visible. Reduced motion has no spring: the
tips are lit only while a note is held.

Presets (a preset can't set the M4 LFO; those marked M4 want Value → Position):
- **Init**: the neutral start, Position 20 %, Spread 1:1, OTT at its default.
- **Rim Cannon**: a punchy, stretched rim (Spread 1.5:1, heavy OTT). M4.
- **Frozen Bell**: a frozen sustain from mid-file. Wants a tonal source; on a dry hit mid-file is the tail and is quiet.
- **Metal Teeth**: bright, wide (Spread 1.9:1) and crushed by full OTT.
- **Ghost Tail**: the lifted late tail (Position 75 %, Up 100 %). Wants a long, ringing source.
- **Hollow Wub**: squeezed and hollow (Spread 0.7:1). M4.
- **Dry Source**: the bypass reference, OTT off. The rendered examples explicitly supply that modulation and
a short audition amp envelope. Their audio is the real machine DSP, not a recording of a device.

## Reference and design choice

[Oddprophet's demonstration](https://www.youtube.com/watch?v=3KtaTBKGIh4&t=1s) was studied through
its captions and browser playback. The decisive sections are 2:18–2:38 (Manual rather than
one-shot), 5:08–6:52 (tonal percussion and an inverted Position LFO), 8:12–9:32 (pitch/transient
variations), and 14:13–14:58 (spectral emphasis). The processing chain includes OTT at 4:58.
The separate low oscillator belongs on a linked OP-XY track rather than consuming another macro.

The primary [Xfer Serum 2 manual](https://xferrecords.com/manual/serum-2/docs), pp.104–119,
describes spectral analysis/resynthesis, manual position, spectral filtering and the phase/transient
tradeoffs. These informed the frozen-time and spectral-weighting controls. This is an original
resource-limited implementation, not Serum's proprietary resynthesizer, Spread warp, or OTT code.
Spread's explicit power-law mapping is our response to Will's requested spectral spacing control.

### Analysis and resynthesis

- On the file worker, each chip performs two passes of **2048-point integer FFTs** with a Hann
  window and valid-window mean removal. Up to 96 time slices span the complete loaded file;
  short files get roughly 256-source-frame spacing. A window is centred at both file boundaries
  with zero padding. Even a DC file remains silent at these boundaries.
- The first pass finds 16 persistent spectral lanes from the strongest local peaks across the
  sample, separated by four FFT bins. The second measures each lane in each slice, with local
  ±1-bin peak following and sub-bin interpolation. One common gain preserves decay/quiet regions;
  gain is capped so tiny input is not normalized into a loud tone.
- Immutable output is a small bank of frequency/amplitude pairs. Voices interpolate it, apply
  Spread/Focus/Smear, then run 16 phase-continuous sine oscillators and a mono three-band compressor.
  No FFT, allocation, locks, I/O or preparation occurs in `render_sample`.
- A real-time IFFT design was rejected after measuring the FFT worker cost: even spreading a
  similar transform over four blocks consumes a substantial part of one core per voice before
  overlap/add, parameter changes and compression. Sparse additive resynthesis retains independently
  movable partial frequencies with predictable bounded work and small per-voice state.
- Amplitude edits ramp over 64 samples (1.45 ms). Spread frequency changes approach the target by
  ¼ per block: about 12 ms to settle 90%, with phase continuity. The pitch coefficient's frequency
  quantization error is below 0.022 Hz. The analysis window is 46.4 ms at 44.1 kHz; that is spectral
  resolution/smearing, not added note-on latency after preparation.

This deliberately favours **tonal percussion**, as the reference does. Sixteen lanes cannot retain
all noise, dense chords, close bass harmonics or sharp transients. Long files are thinned to 96
positions, so short events between them can be missed. There is no phase-lock or transient bypass.
The 2048-point FFT is 21.53 Hz/bin at 44.1 kHz; selected lanes are separated by about 86 Hz there.
This is a timbral resynthesizer, not a transparent time stretcher.

### Aliasing and dynamics

Each partial is attenuated from 16.54 kHz to Nyquist and suppressed before phase multiplication can
wrap. The highest incoming pitch in the block sets that bound. Since #2677 each partial is a
two-multiply sine recurrence per block, seeded from the 1024-entry table at its tracked phase with a
Taylor-series half-angle, so it renders the same as the old per-sample table oscillator (spectral
correlation 1.000 on every preset with OTT off) at about half the cycles. The frequency is set
once per block from the block's middle pitch. The dry single-partial test measures full level at 12 kHz,
0.2690 peak at 18 kHz (0.3662 below the taper), and exact silence at 23 kHz. All pitch/control
extremes are bounded to half-scale output. Extreme Spread can remove upper lanes entirely.

The compressor uses complementary low/mid/high splits near 180 Hz and 2.5 kHz, per-band envelope
followers and independent upward/downward laws. Since #2677 the envelopes follow each 8 samples'
mean level, and gain targets are made every 32 samples and approached in a straight line. The old
8-sample gain steps were a 5.5 kHz zipper, part of the high band on presets with heavy upward
compression, which is now 7–16 dB lower there. Overall level moves by at most 2.5 dB (Metal
Teeth); the other presets move by under 1 dB. It processes before the OS amp envelope, so it
cannot raise an externally released note back into audibility. Its wet safety curve is smooth and
bounded; dry OTT=0 remains dry. It is **not oversampled**: compression/saturation can create extra
harmonics and aliasing at extreme high notes. M3 lowpass is useful for those sounds. No alias-free
claim is made for nonlinear OTT. The primary source oscillators are explicitly band-limited.

Task #2667 and this task reserved disjoint identities (Spectral 48/96; effects FX11/21) and agreed
on `Controls{depth,up,down,time}`, block-rate `coefficients`, state/reset and bounded processing.
The sibling's tested stereo core costs about 38k cycles on its own and duplicates the mono split;
its thread explicitly permits the cheaper independent implementation. `ott.h` is a small reusable
mono component using that control shape; there is no build/runtime dependency on the sibling.

## History

**#2742 fit and finish (Build 9.0 candidate).** The partial oscillators and the preparation FFT
run on SDK block kernels (`opxy/dsp_kernels.hpp`, from #2690's parked asm), sample for sample the
same: worst voice block 24.6k → 22.0k ISS cycles, stereo preparation 65.3M → 47.1M. A retrigger
on a sounding voice keeps its phases and levels (it used to click). The Focus and Time headers show
Hz and the release time, notes are a spring gesture, the Time wedge follows the release, and the
builder has a thumbnail (`tools/spectral/thumbnail.py`).

**Knob redraws (#2682, Build 4).** Knob moves didn't redraw the screen on Will's device: the stock
sampler's parameter predicate only served stock's own sampler. The SDK's `sample_parameters` hooks
fixed it (docs/device-log.md), and only the machine a track's sample is assigned to prepares it, so
there is no "Sample failed" popup.

**#2677 CPU rework.** Will heard strange noises on a device. A voice cost 37–59k cycles per block
on the ISS, against a fit rule of ≤15k that drops audio above about 24k. It now costs 22–25k for
typical settings and 33.5k at worst (Position 0, all 16 lanes sounding), on the same 29 cases.
`tests/native.py` is bit-identical between native and host builds in every case.

See [mapping/evidence report](../screens/audit/spectral.md) for final measured numbers and commands.
The measurements are BF707 **instruction-set simulation with ideal memory**, not device CPU readings.
Storage selection, controls, cache preparation, sample names and pooled voice lifecycle run through
the built firmware's SDK/stock-controller code. Hardware file I/O, project save/reload/power-cycle,
interrupt/cache load and combined-track headroom remain device checks. No device operation or
builder publication was performed by this task.
