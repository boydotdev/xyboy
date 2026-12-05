# Finish it on the track

These are starting points; the OP-XY supplies envelopes, filters, glide, modulation and sends.

## hoover

The engine is only the oscillator. Everything else is the OP-XY's:

- **Glide** ([Shift]+[M2] play mode): *legato* with *portamento* about 20–35
  (exponential) is the Mentasm/Dominator slide between notes. Dive is per
  note; legato notes glide without re-diving, as on the Juno.
- **Filter** ([M3]): *svf* or *ladder* low-pass, cutoff about 60%, resonance
  low-ish (15–25%), filter-envelope amount 20–40% with a short decay for the
  stab's bite; open it right up for the pad.
- **Amp envelope** ([M2]): stabs attack 0, decay ~30%, sustain ~70%, release
  ~20%; the pad attack ~40%, release ~60%.
- **Width** (track settings): 30–60% spreads the voices; the engine is mono.
- **Sends**: a little FX I *reverb* (15–25%) for the warehouse; FX II
  *distortion* or *chorus* only for extra grit or width, Ensemble already does
  the Juno chorus.
- **Velocity → synth3** (mod matrix) makes harder hits dive further.
- **LFO**: an Element LFO on *amp envelope* → Morph opens the notch as each
  note swells.

## maul

1. **Shift+M2 (play mode):** mono, or legato for slurred phrases. Portamento of
   30–80 ms, exponential, for dubstep slides. Every note restarts the contour, so
   retrigger to get the yow and use legato to hold one.
2. **M2:** zero attack, high sustain, a short release (50–150 ms). The contour is
   the movement; the amp envelope is just the gate.
3. **M3:** leave the filter open, or use a gentle `svf` low-pass at 6–10 kHz to
   tame fold fizz. Don't build a second wah with the filter envelope; Jaw already does that.
4. **M4:** for a wobble, set **Shape** to hold, then put the Value LFO (synced 1/8 or
   1/16) on **Jaw** (or on **Bite**). With jab, yowl or twice the mouth rests on "oo"
   after each gesture, so a Jaw LFO is silent there. Element → amp envelope on
   **Crush** gives more growl as the note swells.
5. **Track settings:** Width 0 keeps the sub mono. Detune 0.
6. **Sends:** Duck (M4) against the kick. Keep send distortion off; Crush already does it.
   A little FX II phaser or chorus adds width up top; reverb should be short or none.
7. Write the riff with notes and locks: **Shape** and **Motion** p-locked per step
   (jab on the hits, hold on the long notes) is the Virtual Riot move.

## reese

Beat (`BeatR`) is a **reference rate at MIDI 36 / 65.406 Hz**: the same setting
beats twice as fast an octave up and half as fast an octave down, including glide
and bend in the delivered pitch. Existing projects away from MIDI 36 deliberately
change sound. The `r` caption and current rings show the reference rate; this SDK
has no display pitch input. The engine is only the oscillator stack. Everything
else is the OP-XY's:

- **Register**: the sub sits an octave below what you play, so play Reese
  lines an octave above where you'd play a plain sub bass (F2–C3 puts the sub
  at F1–C2).
- **Filter** ([M3]): *ladder* (smoother, classic) or *svf* (tighter, 24 dB)
  low-pass. DnB: cutoff ~30%, resonance 15–25%, env amount +40–60%, key
  tracking ~30%. Techno: cutoff ~35%, resonance ~20%, env amount ~20%. Neuro:
  cutoff ~25%, resonance ~30%, env amount +70% with a short decay. Mid Grit:
  cutoff ~45% so the grit comes through.
- **Filter envelope** ([M2]): attack 0, decay 20–40%, sustain 0–30%. That's
  the "wow" on each note.
- **Amp envelope** ([M2]): attack 0, decay ~20%, sustain ~90%, release
  10–20%. For techno, a longer release (~35%).
- **Play mode** ([Shift]+[M2]): *legato* with *portamento* 15–30
  (exponential) for rolling DnB lines; *mono* (retrigger) for neuro stabs.
- **LFO** ([M4]): a *Value* LFO, sine, tempo-synced 1/4 or 1/8 → filter
  cutoff, depth 20–40%, for the neuro wobble. Or a slow (4–8 bar) triangle →
  Beat for a techno Reese that drifts between phasing and churning. An
  *Element* LFO on amp envelope → Grit makes each note's attack bite harder.
- **Width** (track settings): leave it at 0 for club mono low end, or 20–30% on
  Mid Grit if a separate sub track carries the bottom.
- **Sends**: FX I *chorus* 10–20% for a wider top, FX II *distortion* only on
  Mid Grit for extra filth, and a touch of *reverb* (≤10%) on techno.
  Keep sends low; reverb on the bass muddies the mix.
- **Mod matrix**: modwheel → synth1 (Beat) speeds the throb up live;
  velocity → synth4 (Grit) makes harder hits dirtier.

## rupture

1. **Shift+M2:** mono. Use portamento (40–120 ms) only for the long laser notes;
   the strike already does the pitch work.
2. **M2:** zero attack. Use a short release for chopped riddim, or a long one with
   Pattern = ring for a sustained metal drone.
3. **M3:** open, or a `ladder` low-pass around 4–8 kHz with low resonance to round
   the noise burst. Try `z hipass` around 40 Hz if the comb's low teeth muddy the sub.
4. **M4:** put a synced Value LFO on **Metal** (wet/feedback wobble) or **Tear**.
   Step-lock **Pattern** for fills: roll (the ratchet) on the last 16th of a bar.
5. **Track settings:** Width 0, so the sub stays mono.
6. **Sends:** Duck against the kick. A short FX II delay (1/16, low feedback) on a
   few strikes. Keep send distortion off; Heat does it per voice.

## viper

1. **Shift+M2 (play mode):** mono or legato for basslines. Portamento of 20–60 ms slides the
   buzz with the note, since the noise is locked to the wave. Each note restarts the wave and LFO.
2. **M2:** zero attack, full sustain, a short release (30–100 ms). Viper has no envelope of its
   own; the amp envelope is the gate.
3. **M3:** leave it open, or use `svf` low-pass at 4–8 kHz to keep the buzz from fizzing. The
   `dynamic` filter's low cut stays off: the sub is the point. Viper's own **Filter** (Drive's
   alternate) is a low-pass on the tonal wave alone that follows the note; the noise never goes
   through it. Open at 100; turned down it rounds a saw or square (and what Drive adds) toward a
   clean sine sub at the same level, while the fizz stays exactly as it was.
4. **M4:** for tempo-synced chops, put the Value LFO (1/8, 1/16) on **Buzz** with Mod at `wave`.
   The buzz then pulses in time and stays pitch-locked. Element → amp envelope on **Drive** makes
   held notes growl as they swell.
5. **Track settings:** Width 0 keeps the sub mono. Detune 0.
6. **Sends:** Duck (M4) against the kick. Keep send distortion off: Drive is the sub's own and
   leaves the noise clean on purpose. Short or no reverb.
7. Writing: p-lock **Wave** per step (sine on the long notes, saw or square on the stabs) and
   **Buzz** for accents.

## Wavestack

M3 `svf` low-pass with some filter-envelope amount
for plucks and basses; M4 Value LFO (triangle, slow) → Position for a moving pad,
or Element/amp-envelope → Position for an evolving attack; Width up for unison
pads; FX I reverb for pads, distortion send for Growl and Fold. Play mode legato
with portamento for leads.

Sub (the LFO alternate, #2660): **sub** under Init Saw or Growl Bass for a bass
that holds its weight while M3 opens and closes; **sub2** under a lead played an
octave or two up. **env** with Depth right is a sub pluck (Sub Pluck: Rate sets
how long the low end rings, Start skips into it for a shorter thump); with Depth
left it's a swell. **pump** with Rate near the tempo (about 2 Hz at 120 BPM) and
Start 0 ducks the sub and the filter together, sidechain style; keep Unison up
and Width wide for the pad on top, the sub stays mono in the centre.

Wavefile (storage twin): copy a Serum/Vital/WaveEdit/Surge WAV to sample storage,
select **Wavefile**, then **Shift + Sample** → the file. Wait for its name and
frames. Set **Mode** to the desired warp and use the same M2/M3/M4 recipes above.
Save the project and keep the file at the same path. Wavestack remains the choice
for the factory bank and tables imported in the builder; its Table control is unchanged.

## 808lab

# 808lab — finish it on the track

An 808 built around two sounds (#2757): the **Chase the Money ring-mod 808**
(preset CTM Ring 808) and the **deep clipped 808** (Deep Clip 808). Play C1–C3;
it follows every OS pitch increment, so bends, tuning and portamento stay
native. Requested identity: engine 42, page 90. [Controls and the
measurements behind them](machines/lab808.md).

- **Length:** body decay, τ 60 ms–2.2 s; also times the pitch drop (8–45 ms).
- **Punch:** the pitch drop, 0–24 st. 0 for the CTM 808 (no drop), 12 for the
  classic thump, 18–24 for a kick.
- **Clip:** 0–24 dB into a soft clipper after the decay: the note holds flat at
  the ceiling, then lets go into a clean sine. The hit's level stays the same;
  the hold grows.
- **Ring:** the CTM ring mod, a phase-locked pulse ring-modulating the sine:
  41 % is the CTM 808, higher is metal, the top is broken.
- **Haas** (press encoder 4): one channel up to 0.68 ms late, so the 808
  leans right (25 %) or left (75 %); 0 % is centred. Also on Reese and
  Hoover (encoder 3's alternate) and as the Haas track FX.

Around the two sounds: CTM with more Clip (Clipped Ring) is the ringed 808
pushed through a clipper; Deep Clip with Punch 0 is a clipped sub with no
thump; Ring above 60 % with Clip 50 % is the broken, buzzing end.

Factory presets: CTM Ring 808 (the new-track default), Deep Clip 808, Clipped
Ring, Clean 808, 808 Kick. Factory amp defaults are attack 0, decay 0, sustain
32767, release 30000. The SDK creates factory presets in poly mode, so set the
track after loading one:

1. **M2:** zero attack, full sustain, long release, so the internal decay and
   Clip's hold are heard; shorten the release deliberately for cut notes.
2. **Shift+M2:** mono for separated hits, **legato** for overlapping trap
   notes, portamento about 80–160 ms (exponential). A new note-on restarts
   the drop and the body; in legato, overlapping notes glide instead.
3. **M3:** open z lowpass for CTM/Clean; for Deep Clip a gentle lowpass
   around 2–5 kHz keeps it deep and takes the clip fizz. No resonance.
4. **Track:** high pass at its lowest, Width 0, detune 0. Velocity is a track
   preference.
5. **M4/sends:** optional Duck for a kick beside the bass; keep send
   distortion off (Clip is the distortion). No reverb by default.

## Evidence and render reproduction

`bin/sdk test --machine machines/lab808` runs the host tests (CTM profile,
deep-clip hold, clean sine, tuning with Punch, knob corners, peak bounds, the
drawing against the engine). Compile `machines/lab808/tests/sound.cpp` with the
SDK include directory and run it with an output-directory argument for mono
44.1 kHz float32 auditions of every preset and two sliding basslines (they
retrigger once a second; they show pitch-stream tracking, not the device's
legato). ISS cycles: `bin/perf-deep --check lab808`; sound: `bin/sound-audit
--machine lab808`.

The screen is [Transfer](machines/lab808.md#screen-transfer): a moving XY
tracer over a faint grid. X is the sine under the decay; Y is the voice through
Ring and Clip against the clipper's ceiling, so Clip draws a flattened S that
leans back as the note decays. The newest stroke turns orange with Ring. A
900 ms tail fades through three greys; silence leaves only the grid.

## Patchboy

Put Patchboy on a spare track; set Out to the bass or pad track and Split to distribute the chord. Use separate M2 envelopes on the destination tracks: short bass release, longer pad attack/release. Keep filters and sends on those tracks. Record keys on Patchboy; use Lead for smooth inversions and Strum for rolls. Set destination MIDI channels for external instruments. See [Patchboy](machines/patchboy.md) for capture and routing details.

## Spectral

Load a short tonal percussion WAV with **Shift + Sample**. Start with Rim Cannon: M2 attack near
zero, sustain up, release 60–150 ms; Shift+M2 mono; M4 Value → Position, descending ramp/triangle at
1/8, travelling from the quiet tail toward the attack. Try Spread around 33% for the original
spacing, 65–100% for metallic upper structure. Click the encoders for OTT/Up/Down/Time. Shift turns
fine-adjust the selected control. Use M3 lowpass to finish the top; link an 808lab/Simple track for
the separate low layer. Frozen Bell works with a stationary Position and a longer M2 release.
Keep the source file in place for project recall. [Controls, loading and limits](machines/spectral.md).

## Haas (track FX)

Put **Haas** on FX I or FX II. Send the track you want to move fully to it and keep Haas's
**Dry** at 0: the track now leans to the side Haas leads (25 % right, 75 % left, 0 % centred), up
to 0.68 ms, with no echo. Lower the send or raise Dry for a blend. The same knob is on 808lab
(Ring's alternate), Reese and Hoover (encoder 3's alternate). [Details](machines/haasfx.md).

## OTT and Compactor sends

These are actual auxiliary FX choices, not instrument engines. For group OTT,
choose OTT on FX I, raise each source's Mix/M1 FX I send, and use Dry 0% for
replacement or Dry 100% for parallel processing. Start Depth 25%, Gain 1×.
[Full routing and presets](machines/ott.md).

Compactor is now a peak clipper/limiter on a send. For sidechain ducking use the
Mother/Ducker LFOs below instead: they need no send slots.
[Compactor's controls](machines/compactor.md).

## Mother Ducker (LFO page)

Two LFO types on every instrument track, after the MPC's Mother Ducker
(SDK: open-xy `docs/motherducker.md`). On the track's **M4** LFO page press
**Shift + M4** and pick **mother** or **ducker**.

- **mother** = the input. M1 **bus** 1–8 (clicks), M2 **gain** −24…+24 dB.
  The page meters its level.
- **ducker** = a compressor on its own track, keyed by the loudest mother on
  its bus. M1 **thr** −60…0 dB, M2 **ratio** 1:1…60:1, M3 **atk** 0.1…100 ms,
  M4 **rel** 5…2000 ms; hold **Shift**: M1 **bus**, M2 **depth** (most it
  ever turns down, 0…60 dB). The page shows the key level with the threshold
  tick and the gain reduction.

Kick into bass: kick track → **mother** bus 1; bass (and pads) → **ducker**
bus 1. Lower thr until the bass dips on every kick, ratio 4–8:1, atk 0.1–1 ms
for a hard pump or 5–10 ms to keep the bass's attack, rel 80–200 ms (near an
eighth note at 120 BPM breathes with the groove). Depth 6–12 dB keeps it
subtle. A silent trigger: give a kick track volume 0 — a mother is measured
before its track volume, so it still ducks. Use bus 2 for a second, separate
pair (for example hats ducking a pad).
