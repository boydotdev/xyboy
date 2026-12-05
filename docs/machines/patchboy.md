# Patchboy

A chord player. Put Patchboy on a track and every key you play on that track plays its own
chord. The chord's notes go out to other tracks, for example the root to a bass track and the
chord to a pad. Those tracks play it with their own instruments, and send it on their own MIDI
channels. Maestro plays one chord transposed by the key you press, and Link layers whole tracks;
Patchboy gives every key a different chord, leads each chord's voices smoothly from the one
before, and splits the voices across tracks.

It is a **router** (SDK router service, open-xy `task/2633`): it takes its track's notes the way
Hold, Arpeggio and Maestro do, and makes no sound of its own on the device. Design and evidence:
[docs/patchboy-feasibility.md](../../docs/patchboy-feasibility.md).

## Controls

| Knob | Turn | Header | Press (alternate) | Header |
| --- | --- | --- | --- | --- |
| 1 | **Chords**: triads, 7ths, 9ths, sus, power, neo (maj9/m9 colours), jazz (with 13ths) | `triad` `7th` `9th` `sus` `5th` `neo` `jazz` | **Key**: C to B | `C` `Db` … `B` |
| 2 | **Voicing**: close, drop2, open, spread | `close` `drp2` `open` `sprd` | **Scale**: major, minor, dorian, mixolydian, harmonic minor | `maj` `min` `dor` `mix` `hmin` |
| 3 | **Lead**: how strongly each chord follows the voices of the one before | `0%` … `100%` | **Out**: the first track it plays | `t1` … `t16` |
| 4 | **Strum**: the gap between voices, rolled upwards from the bass | `0ms` … `90ms` | **Split**: how the voices fan out from Out (below) | `all` `b+c` `bc+t` `satb` `layer` |

The headers are short to fit the device: `5th` = power, `drp2`/`sprd` = drop2/spread, `hmin` =
harmonic minor, and for Split `all` = chord, `b+c` = bass chord, `bc+t` = bass chord top,
`satb` = voices.

**Lead.** At 0 every chord plays in root position where you play it. Any amount above 0 starts
pulling each chord towards the inversion and octave that move its voices least from the chord
before; the pull grows steadily over the travel (the voicings change all the way up, no long
flat stretch), and at 100 % the chord follows the voices only, with nothing pulling it back to
the key. The default is 90 %. A single key has nothing to lead from, so you hear Lead only
across several keys in a row (in the browser audition too).

**Strum** eases in for fine control of short rolls: the first ~6 % of the knob is `0ms`, then
`6ms` at 25 %, `23ms` at 50 %, `50ms` at 75 % and `90ms` at 100 %.

**Out near the top.** There are 16 tracks. Voices that Split would send past t16 are dropped: the
routing text shows them as `-` and their dots turn grey.

Each key's chord is the scale degree it names in Key/Scale. A key outside the scale plays a
borrowed major chord, a dominant seventh with 7ths (bVII, bIII, bVI and so on).

| Split | Out | Out+1 | Out+2 | Out+3 |
| --- | --- | --- | --- | --- |
| chord | every voice | | | |
| bass chord | the root, an octave down | the chord | | |
| bass chord top | the root, an octave down | the chord without its top voice | the top voice | |
| voices | the lowest voice | the next | the next | the rest |
| layer | the chord (up to 4 voices) | the same chord | | |

**Your own chord on a key.** Hold Shift, press the key you want to program, play the notes of the
chord (up to six, anywhere on the keyboard), then release the key. The key plays those exact notes
from then on, in every octave. Program a key with no notes to give it back its scale chord.
Programmed chords last until power off.

## The screen

- **Key map.** One column per key of the octave. Each column shows that key's chord as dots by
  pitch, with the bass at the foot, each dot coloured by the track it goes to (orange = Out,
  cyan = Out+1, yellow = Out+2, green = Out+3). The key's own circle below shows its state: white
  (in the scale), dark (outside it), orange (programmed: the same orange as Out), bright (the
  last key played). Dots for voices past t16 are grey. When you play a key its column springs
  open dot by dot, each dot at its Strum time, so a roll is visible; it eases back when you let
  go (where the device reports the key as released), and stays bright until the next key.
- **Right panel.** The chord's name and its function in the key. A box of lines from the previous
  chord's voices to this one's: bright lines moved, grey lines held. The routing, then the set and
  voicing; while you program a key, a capture count instead.

## Set the tracks up

1. Put Patchboy on a spare instrument track, say track 1. Set **Out** to the first track it
   should play, say t2.
2. On t2 put a bass (808lab, Reese, or a stock sampler bass) and on t3 a pad or keys. With
   **Split** on "bass chord", every key now plays its root on t2 and its chord on t3.
3. For outboard gear, set those tracks' MIDI channels. The routed notes leave on each track's
   channel, so one key can play a bass synth on channel 2 and a poly on channel 3.
4. Envelopes, filters and effects belong to the target tracks (M2/M3/M4, sends). Patchboy only
   chooses notes.
5. Record on the Patchboy track. The pattern holds the keys you played, so changing Chords,
   Voicing, Lead or Split later re-voices the whole part.

On the device Patchboy's own voice never sounds. In the browser preview, a key plays the chord
Patchboy would route, on soft triangles, so you can audition the sets, voicings and leading.

## Presets

| Preset | Chords · Voicing · Lead · Strum | Key / Scale | Split |
| --- | --- | --- | --- |
| Bass and Pad (the default) | 7ths · drop2 · 90 % · 4 ms | C major | bass chord |
| Pop Triads | triads · close · 75 % · 1 ms | C major | bass chord |
| Neo Soul | neo · drop2 · 90 % · 11 ms | E♭ dorian | bass chord |
| Jazz Comp | jazz · drop2 · 100 % · 2 ms | F major | bass chord top |
| SATB | 7ths · open · 100 % · 0 ms | C major | voices |
| Power | power · close · 0 % · 0 ms | A minor | chord |
| Strummer | triads · spread · 60 % · 50 ms | G mixolydian | chord |
| Minor Drama | 7ths · drop2 · 90 % · 8 ms | A harmonic minor | bass chord top |

Five presets set their own Key/Scale (Neo Soul, Jazz Comp, Power, Strummer, Minor Drama), so
browsing them retunes the part; set Key/Scale back afterwards if your song is in another key.
Lead values were re-picked in #2746 when Lead's taper changed, so each preset makes exactly the
voicings it made before.

### Proposal (tier 3, branch `task/2746-patchboy-presets`, not merged)

Every preset in C, so browsing never retunes the part: Neo Soul, Jazz Comp, Power and Strummer move
to C major, Minor Drama to C harmonic minor. Coverage: Strummer becomes **Sus Strum** (sus chords,
spread, 50 ms) and Power becomes **Power Layer** (power chords doubled on Out and Out+1, for two
guitars); SATB is renamed **Choir**. A/B auditions (C3):
`/Volumes/2TB_WD/OPXY-SDK/private/work/2746/pb/ab-presets-{A,B}/patchboy/preset_*-C3.wav`.
