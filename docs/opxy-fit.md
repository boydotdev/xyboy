# xyboy — fitting new machines to the OP-XY

Written by Todoboy task 2622 (2026-10-26) from a full read of *The OP-XY Notebook* for OS 1.2.0
(`~/code/opxy/content/sections/`, sections cited as §n.n) and upstream open-xy's SDK docs
(https://github.com/etcetc000/open-xy, branch `staging`: `docs/api.md`, `docs/display.md`).
Every xyboy machine brief points here. Rule zero: **a machine adds a sound the OP-XY can't make;
it never re-implements something every track already has.**

## What every instrument track already has (never rebuild these inside an engine)

| Track feature | Where | What it covers |
|---|---|---|
| Amp ADSR + filter ADSR | [M2] §4.7 | Attack/decay/sustain/release of level and filter. Engines get no gate: the OS applies amp envelope and velocity after the engine. |
| Filter | [M3] §4.8–4.9 | `z lowpass` (~12 dB), `svf` (~24 dB LP), `ladder`, `z hipass`, `dynamic` (low cut + compression + drive + high cut); cutoff, resonance, env amount, key tracking. Plus a separate track high-pass in settings. |
| LFO (one per track) | [M4] §9.2–9.7 | Value (square/sine/ramp/saw, synced or free, to any engine parameter, envelope or filter), Element (mic / gyro / **amp envelope** / sum → any parameter), Random, Tremolo (vibrato + volume with fade in/out), Duck (sidechain), and the SDK's Mother/Ducker (audio-keyed bus compressor, every build; [recipe](recipes.md#mother-ducker-lfo-page)) — so no machine needs its own sidechain ducker. On custom synths the Value/Random/Element LFOs can target **every declared parameter including alternates** (upstream #116). |
| Play mode | [Shift]+[M2] §4.10 | Mono / poly / legato, **portamento** (lin/exp), pitch-bend range, preset volume. |
| Track settings | [Shift]+[Instrument] §4.12 | High pass, velocity sensitivity, transpose ±36, **detune ±100 cents**, **width** (per-note stereo spread), microtonal tuning. |
| Mod matrix | §4.12 | Modwheel, aftertouch, pitch bend, velocity → one target each among synth1–4 / adsr1–4 / filter1–4 / lfo1–4 (synthN = the engine's Nth knob). |
| Sends + master | §4.10, §8 | FX I / FX II sends (chorus, delay, distortion, lofi, phaser, reverb), tape, external; master EQ, saturator, compressor/limiter. |
| Step components | §7 | Per-step portamento, **bend shapes** (dives, springs, fades), tonality, random, ramps… |
| Players | §9.8–9.11 | Hold, Arpeggio, **Maestro** (captures one chord of ≤ 8 notes on a key and transposes it by the played key; roll/strum, pattern, latch). |
| Brain | §6.2 | Key/scale detection or manual, transposes routed tracks musically, keyboard plays a linked track. |
| Track link | §4.11 | One primary + up to 3 secondaries play together (layering). |
| MIDI | §11.6–11.7 | Per-track MIDI channel out for any of the 16 tracks; MIDI engine / aux MIDI track with CC/PC. |
| Usage | §2.5 | 24 voices total; **CPU meter** on the Projects page (appears ≥ 70 %, blinks red at 100 %). |

## Stock engines (don't clone them either)

Axis (FM strings: tone/ratio/shape/tremolo), Dissolve (noise-FM: swarm/am/fm/detune), ePiano
(tone/texture/punch/tine), Hardsync (freq/sub/noise/lowcut), Organ (type/bass/trem amt/trem speed),
Prism (shape/ratio/detune/stereo — already a detuned multi-saw), Simple (shape/**pw**/noise/stereo —
already PWM), **Wavetable** (table/position/warp/drift; nine fixed tables, *user wavetables cannot
be used*), Drumline (10 drum models per key, incl. **Kick: pitch/length/punch/tone** and FM drum),
samplers. Upstream open-xy adds 2op FM, Macro Osc (Braids), Karplus, Timestretch, Ring Mod and
Ping Pong effects.

## How stock engines feel (the spirit)

- **Exactly four knobs**, each a one-word macro that folds several internal parameters together
  (TE: "combines several synth parameters in one knob, which explains the abstract control names").
  Every position sounds usable; `scramble` must land on something musical.
- The screen is a playful illustration that animates with the knobs and the notes.
- Engines carry **intrinsic motion only when it is the instrument's identity** (Organ's tremolo,
  Axis' tremolo, Wavetable's drift). Generic modulation is the track LFO's job.
- The engine is the oscillator/character; filter, envelopes, FX and space are finished on the
  track. Each machine ships a short **"finish it on the track"** recipe (suggested M2/M3/M4, play
  mode, sends) and factory presets in `definition.json` (+ `presetDefaults` amp envelope).

## SDK facts that shape designs (upstream `docs/api.md`, `docs/display.md`)

- Synth = `engine.cpp` (`Voice`/`Shared`, `initialize/start/destroy/render`), 64 frames @ 44.1 kHz,
  **mono** Q31 out (peak ≤ half scale; stereo output exists only for sample engines), 8 normalized
  Q31 parameters, per-frame phase increments (OS does pitch, glide, bend, tuning). `start` = note-on,
  no gate/velocity.
- Controls: 4 positions + up to 4 alternates (press the encoder to cycle). Alternates are fine for
  depth (they're LFO targets), but the four main knobs must be the ones you perform with.
  Labels ≤ 8 chars (shown lower case).
- CPU: `sdk.py test` prints Blackfin instructions per voice block — **aim ≤ 15,000, likely to
  drop audio above 24,000** (2op FM ≈ 14k, Braids ≈ 9k). No FPU, no hardware divide, no 64-bit
  helpers: integer/Q31 only (`opxy/q31.hpp`), coefficients per block not per sample.
- Memory: one **2040 KiB** region for the whole collection (voice pool = voiceBytes × capacity).
- Display: ≤ 4 mutable paths × ≤ 64 points, ≤ 256 nodes (circles/paths), ≤ 4 text slots,
  ≤ 16 palette entries, header text per knob. Retained drawing on a 480 × 220 screen below a 20 px
  stock header.

## Per-machine fit decisions

| Machine | Its reason to exist | Knobs (main 4) | Deliberately NOT in the engine |
|---|---|---|---|
| **Reese** | The beating-saw bass. Prism detunes in cents, so its beating speeds up as you play higher; Reese locks the **beat rate** across the keyboard and adds the growl. | Beat · Stack · Sub · Grit | cutoff/resonance (M3 ladder/svf), envelopes, glide, stereo width (track Width), chorus |
| **Hoover** | Alpha Juno "What the" / Mentasm: PWM-saw + octave stack + ensemble + per-note dive. Simple has PWM, Prism detune, nothing has the hoover stack or dive. | Morph · Stack · Dive · Ensemble | glide (play-mode portamento), filter, envelopes, per-step bends (Bend component is per step; Dive is every note) |
| **808lab** | A *melodic* 808 built around two sounds (#2757): the Chase the Money ring-mod 808 (a sine ring-modulated 1:1 by a phase-locked pulse) and the deep clipped 808 (a clipper *after* the decay, so it holds then lets go). Drumline's Kick is a fixed-pitch drum per key; no send can clip after a voice's own decay or ring-mod in phase with it. | Length · Punch · Clip · Ring | glide (legato + portamento), filter, amp envelope (Length is the 808's own coupled body/pitch decay), send distortion |
| **Wavestack** ([`machines/wavestack`](machines/wavestack.md)) | Your own Serum tables on the OP-XY, shown in 3D. Stock Wavetable can't load user tables. | Table · Position · Warp · Unison | filter, envelopes, position LFO (use M4 Value/Element → Position) |
| **Wavefile** ([`machines/wavefile`](machines/wavefile.md)) | Wavestack's twin for a table loaded on the OP-XY with Shift + Sample (Serum/Vital/WaveEdit/Surge WAV), same voice and 3D screen. | Mode · Position · Warp · Unison | as Wavestack (filter, envelopes, position LFO); storing and browsing the file stay stock |
| **Maul** ([`machines/maul`](machines/maul.md)) | Virtual-Riot talking growl: PM sine folded hot, two moving vowel formants, two-band squash, clean sub. One note-reset contour moves index, formants and brightness on different curves, which one track LFO can't do. | Bite · Jaw · Motion · Crush (alts Ratio · Throat · Shape · Sub) | filter/wah (Jaw is formants, not M3), envelopes, LFO wobble (M4 → Jaw), glide, width, send distortion |
| **Rupture** ([`machines/rupture`](machines/rupture.md)) | Metallic comb cannon: warped saw + strike noise → saturated short comb whose teeth rise as the exciter falls, moving notch, two-band squash, clean sub. No stock engine or send has a key-tracked feedback comb. | Metal · Tear · Strike · Heat (alts Hollow · Body · Pattern · Sub) | filter, envelopes, LFO, glide, width, tempo-synced ratchets (Pattern is within-note, no clock), send FX |
| **Viper** ([details](machines/viper.md)) | Viperactive's sub method: the noise's volume is modulated by the bass oscillator at audio rate, so the buzz is pitch-locked and the sub stays clean. Simple/Hardsync's noise is a steady layer, and the track LFO cannot run at audio rate. Drive saturates the sub alone; Filter low-passes the oscillator, keyed to the note, while the noise itself stays unfiltered (M3 would filter the noise too). | Wave · Buzz · Mod · Drive (alts Tone · Floor · Rate · Filter) | track filter, envelopes, synced LFO (M4 → Buzz), glide, width, send distortion (it would distort sub and noise together, the old method) |
| **Patchboy** | A different programmed chord per key, voice-led, with chord voices fanned out to other tracks. Maestro is one chord transposed; Link layers whole tracks. Built as a **router synth** (#2633, [feasibility](patchboy-feasibility.md)): it answers its track's player seams. | Chords · Voicing · Lead · Strum (alternates Key · Scale · Out · Split) | a sound engine: it plays other tracks' instruments and MIDI channels; its own voice is a preview audition only |
| **Spectral** ([details](machines/spectral.md)) | Freeze, scrub and independently spread partials analyzed from a WAV selected in stock storage; a timbral spectral resynthesizer. Four pooled voices. | Position · Spread · Focus · Smear (alts OTT · Up · Down · Time) | general scan LFO (M4), gate/envelopes (M2), final filter (M3), glide, stereo width, separate low oscillator (linked track) |
| **Haas** ([details](machines/haasfx.md)) | Track FX twin of the Haas knob (808lab, Reese, Hoover; #2757): one channel of the send up to 0.68 ms late, inside the zone where the two still fuse, so the sound moves rather than echoes. Stock sends have delay but not a fractional, ramped sub-millisecond offset; the track has Width but no time offset. | Haas · Dry | width/chorus (track Width, FX chorus), echo (stock delay) |
