# Rupture — a metallic transformation cannon

Serrated, hollow "ka-yong" impacts that settle into a ringing metal bass. A
phase-warped saw runs through an asymmetric saturator into a short comb. The comb
has saturated, damped feedback. Each strike also fires a burst of high-passed
noise. After the comb come a moving notch, a key-tracked cut of the dirty lows (about
2× the note) and a two-band squash, all over a clean sine sub. On each strike the
exciter's pitch falls from up to +24 st to the note while the comb's teeth rise
from an octave below. Those two opposing sweeps are the transformation. Designed
from #2639's Virtual Riot research (comb/phase sweeps, riddim combs). The
algorithm is original and stores no samples.

Requested identity: engine 45, page 93. The published layout is authoritative.

## Controls

| Encoder | Main | What you hear | Press for alternate | What you hear |
|---|---|---|---|---|
| 1 | **Metal**: comb wet 25–90 % and feedback 0.35–0.88 on separate curves; also brightens the ring (damping 0.6–0.925). The header's % is the knob, not the wet. | How long and bright the metal rings after each hit. Never fully dry: 0 % is still a short, dark ring. | **Hollow** `neg` / `pos`: the comb's feedback sign. A two-way switch that crossfades (the sign glides through zero over a few blocks), not a continuous control. | `neg`: dark and hollow (half-integer teeth; with Body 1 or 3, inharmonic). `pos`: bright, bell-like. |
| 2 | **Tear**: the strike's depth. The exciter falls from up to +24 st to the note while the comb's teeth rise from up to an octave below. | How far each strike screams down into the note. At 0 the note still strikes (noise burst plus the comb), with no sweep: a plain knock. | **Body** `x1`…`x8`: comb spacing 1, 2, 3, 4, 6, 8 × the note. | How high the ring sits over the note: x1 a low clang, x8 a thin whistle. |
| 3 | **Strike**: the gesture's length, 20 ms – 1.2 s. The notch rides from 3.2 kHz down to 400 Hz over each strike. | How long each hit lasts. | **Pattern** `slam` / `twice` / `roll` / `ring`. | One hit; two (a quieter second at 55 %); four decaying hits (a ratchet: 1, .75, .55, .35); or a short onset into steady excitation (a drone). |
| 4 | **Heat**: asymmetric pre-drive 0–24 dB, squash depth and post glue. | Grit and density. | **Sub**: clean sine, 0–100 % of its full level (0.6 of the voice). | Clean weight under the metal. It also thins the dirty layer (0.8 → 0.56 of the mix), so turning it up trades grit for body. |

- **Pattern.** All of these happen inside the note, with no tempo sync (the voice API has no
  clock). Under the strikes the exciter never stops: its floor is 0.45 of a strike (Ring 0.7).
- **Comb.** The delay is 24–480 samples, interpolated, in a 512-sample ring per voice.
  The ring is cleared on every note start, so a reused voice never rings with
  another note's tail. Feedback stays ≤ 0.88 and is soft-clipped, so the comb can't
  self-oscillate. Below about C1 with Body 1, the delay clamps and spacing stops tracking;
  above about C5 with Body ≥ 4 it clamps at 24 samples (a fixed 1.8 kHz series).
- **DC.** The dirty branch passes a one-pole DC blocker (≈ 6.9 Hz, reset per note) before
  the clean sub joins, so its lean no longer offsets the output (#2743).

## Screen: the seismograph (task #2716)

Will picked 06 Seismograph from fifteen studies (the study HTML is the task's artifact
`rupture-fifteen-studies.html`), replacing round 3's comb of tines. A pen on an arm writes
the voice onto paper that scrolls left 3 whole pixels a frame (about 180 px/s; #2743, it was
160 px/s in fractional 3/3/2 px steps), so the screen holds the last 2 s: every strike is a burst on the paper, followed by the comb's ringing tail. White ink
on black paper with dark rules and time lines; grey is structure (arm, pivot, rules);
orange is heat and nothing else. Strikes come from the voice's own `gesture()`
(`shape.h`), the tail's depth from `comb_wet` and its decay from the comb's feedback
(`comb_gain` → the same `coefficients` decay time the old screen used).

| Knob | On screen |
|---|---|
| **Metal** | The ringing tail after each strike: as deep as the comb's wet share (6–22 px at a full strike) and as long as its feedback rings (three decay times: about 0.2 s at 0, 1 s at 100 %). Live: the pen arm thickens 1.5 → 4.5 px. |
| **Tear** | The burst's height: 20–76 px at a full strike. Live: the pivot cocks up to 16 px, tilting the arm (how far a strike throws the pen). |
| **Strike** | How long each burst lasts on the paper (the gesture's real time, 20 ms … 1.2 s). Live: the pivot grows 4 → 8 px (a heavier swing). |
| **Heat** | The ink. After a strike the newest third of the trace runs orange, 1.5 / 2 / 2.5 px as it gets hotter; hot enough and the middle third follows. It cools in about 0.15 s at 0 dB and 0.6 s at 24 dB. While a note sounds the ink keeps half of Heat's warmth (the drive never stops). Live: the nib grows 3.5 → 6.5 px and glows orange while the ink is warm. No Heat, no orange. |
| Hollow (alt) | `neg`: one line. `pos`: a split nib, a double line 5 px apart. |
| Body (alt) | The burst's grain (×1 coarse: a new spike every 3 samples; ×4 and up: every sample) and the tail's ring rate (5 → 10 Hz). |
| Pattern (alt) | The bursts' rhythm, from `gesture`: slam one burst, twice two, roll four; ring bursts once and then keeps the tail ringing at half a strike's depth while held (its steady excitation). The ink holds the pattern's strongest strike, so Roll's quieter hits stay orange. |
| Sub (alt) | The baseline lifts and swells slowly (1.25 Hz) while a note sounds, 0–10 px: swell × (1 + sin) / 2, so every sounding frame shows it. |

The paper keeps its history; the pen's mechanics (arm, pivot, nib) show the four main knobs on
the frame you turn them, with or without a note.

**Note gesture.** A note restarts the gesture as the voice does; each strike of the
pattern is a burst. A burst's spikes alternate up and down (a pen scrawls; it never
drifts to one side) at 0.7–1 of the reach, from a fixed integer hash: deterministic, never
per-frame noise. The burst's height follows the strike's energy as loudness, e(2 − e). A held
note keeps the pen alive with a 1 px hum. After the sound ends the burst relaxes over about
150 ms. Chords are one gesture. Track changes start on clean paper and never fabricate a
strike. Reduced motion stops the paper and rests the pen on the centre line; each note then
writes its whole strike in place, ending at the nib (#2743).

**Headers.** Metal "65%", Tear "55%", Strike ".14s"/"1.2s" (under 100 ms "65ms"),
Heat "14db", Hollow "neg"/"pos" (the definition's labels too, since #2743), Body "x4", Pattern "slam"/"twice"/"roll"/"ring", Sub "53%".

**Code.** `display.cpp` (the paper, pen and history), `shape.h` (shared with the voice),
`family.h` (copied from Maul; only `sine`/`clampi` are used now). Artwork:
`tools/rupture/panel.py` writes `panel.svg.fragment`; `tools/rupture/thumbnail.py` writes
`preview.svg` from a real frame. Frame: 4 paths × 64 points (three trace ribbons of 31
samples each, drawn at scale 2, and the arm), 21 nodes, 8 palette entries (ink, hot, warm, arm, nib, hot nib, ember, spare), 260 bytes of
state (90 committed samples, Q4 px). Mutable ribbons are authored with every point ≥1.9
units apart (the stock parser merges closer points, task 2700) and bevel joins.

**Cost** (#2743, on the Blackfin ISS). Voice: 13,884 cycles peak per block (perf-deep
`sweep-18`; 14,866 in Build 8.5) including the DC blocker; aim 15k. `display()`: 5.3–5.4k mean,
6.0k peak, and 7.8k on the one frame where a reduced-motion note writes its strike. Stock
rasterizer: every pose draws (`tools/rupture/renderer-stress.py`, 432 cases). Modeled drawing cost
(`bin/motion-audit`): 2.2M held median, 3.5M worst over ordinary play (60 fps). The heaviest
corners are far over one 60 Hz frame (6.66M): retriggered notes at full Tear, Body ×8, Hollow
`pos` and full Heat cost ~9.6M (Ring), ~12M (Roll) and ~20M with Slam at Strike 1.2 s (a
solid 4 px zigzag of 76 px spikes across the paper), so the GUI drops to 20–30 fps there. The
cost is the stroked zigzag's length; no geometry trick keeps the look (bevel/round joins,
width and duplicate points change it < 10 %). The opt-in screen mirror costs 535k mean /
717k peak cycles a frame, about 58 complete frames a second.

## Factory presets

| Preset | Metal | Tear | Strike | Heat | Hollow | Body | Pattern | Sub |
|---|---|---|---|---|---|---|---|---|
| Scrap Cannon (default) | 65 % | 55 % | 141 ms | 14 dB | neg | 4 | slam | 53 % |
| Faceplate | 85 % | 35 % | 281 ms | 18 dB | pos | 3 | twice | 58 % |
| Laser Teeth | 50 % | 95 % | 65 ms | 12 dB | neg | 8 | roll | 42 % |

Factory amp: attack 0, decay 6554, sustain 29491, release 3277.

## Finish it on the track

See the [shared recipes](../recipes.md#rupture).

## History

**Mapping changes.** Strike's definition is now 20–1200 ms (it was 0.02–1.2, so the
builder showed "1 ms"). Its header reads "1.2s", not "1198ms". Sub's definition is
0–1 percent, as on Maul: the header and builder both show the knob's share ("53%"),
where they showed "32" and "53.3" before. Pattern's labels are "twice" and "roll"
(they were "double" and "ratchet", over 5 characters). Body's labels are "x1" … "x8",
the same as the header. Metal and Tear headers gained their "%". Heat keeps "14db".
The builder still shows "14.0:1", which waits for an SDK `decibels` format, and the
builder's percent omits the sign.

**Audio fix (Tear).** The audit showed Tear's sustain flipping between hollow
and full from step to step. The cause was not the comb. The strike's pitch lift left
the saw at an arbitrary phase against the clean sub, so the two fundamentals added
or cancelled by luck. With Sub at 0 the sustain was identical at every Tear. At the
default preset, neighbouring notes' sustain differed by 1.4 dB on average (a 4.4 dB
range from E1 to D♯3), and Tear and Strike moved it at random. Now, once the
gesture is over, the voice eases the saw back to its unlifted phase against the sub
through the exciter's multiplier: at most 1/16 of the note's frequency (about a
semitone, for half a cycle off), settling in about 8 cycles. Neighbouring notes now
differ by 0.09 dB (as at Tear 0, 0.10 dB). Tear's sustain is steady, and its 0 → 1 change
is a smooth ~1 dB per step. **Compatibility:** projects whose notes have
Tear > 0 (all three factory presets) sound slightly different after each strike. The
low end is now the consistent Tear-0 balance, not a per-note lottery. Notes with Tear at 0 and
the Ring pattern's held lift are bit-identical. Parameter order, ids and stored
values are unchanged. The voice grew 4 bytes (1,112).

## Evidence (task #2640)

- `bin/sdk test --machine machines/rupture`: PASS. Host CPU estimate about 14,400
  instructions per voice block (aim 15,000).
- **Blackfin cycles** (#2636's simulator on the native object): **20.5–20.8k cycles
  per voice block**, flat across settings. That is about 3.5 % of a 400 MHz core per
  voice and 28.3 % for all 8 voices. fm2op measures 6.4k on the same harness.
  #2639 planned 11.5–19.2k. Following its advice, I made the exciter one
  phase-warped saw instead of a two-saw pulse, and soft-clipped the feedback with
  a cubic instead of a table.
- Native vs host: render output and display frames are bit-identical.
- Memory: 1,108 bytes per voice (the 1 KiB comb ring) × 8 voices = 8.7 KiB.
