# Maul — a talking FM jaw

A bass that says "yow" on every note. A phase-modulated sine is driven and then
folded hot. Its dirty lows are cut so the clean sine sub owns the fundamental.
It then speaks through two moving vowel formants and is squashed in two bands.
One note-reset contour opens the bite (PM index), the jaw (both formants,
lagging behind) and the top band (brightness, on the contour's square) together,
then lets them all fall back to a dark "oo". Designed from #2639's Virtual Riot
research ([docs](../../docs/opxy-fit.md); design notes in xyboy task/2639
`docs/virtual-riot-bass.md`). It is an original instrument, not a preset copy.

Requested identity: engine 44, page 92. The published layout is authoritative.

## Controls

What each knob does. Ranges are the definition's; "what you hear" is at the
defaults unless it says otherwise.

| Knob | Range · unit | What you hear | What you see |
|---|---|---|---|
| E1 **Bite** | 0–6 rad PM index (v^1.6 curve); header "2.4" | How hard the growl bites: low settings are round, high ones rasp. Only half the index sounds between gestures; all of it at the bite's peak. It softens as 1/f above C3 so high notes don't fizz. Bite 0 is not clean: Crush still folds the sine. | Fang length (the band's depth) and the eyes' slant, furrowing on each bite |
| E1 alt **Ratio** | x0.5, x1, x1.5, x2, x3, x4, x6, x8 (modulator/carrier) | Which partials Bite brings: x1–x2 solid, x3–x4 nasal, x6–x8 metallic | Fang count, 5 … 12 |
| E2 **Jaw** | 0–100 %; header names the vowel: oh · ah · eh · yeah (blends "o-ah", "a-eh", "e-ye") | The vowel each note **opens to** (oh 350/900 Hz, ah 600/1600, eh 400/2400, yeah 750/3000 at Throat 0). Between gestures the mouth rests on a dark "oo" (250/600 Hz), so Jaw is heard only while the contour is open: with jab, yowl or twice that is the first Motion of each note. Use Shape **hold** (or retrigger) to hear Jaw sustained, and to wobble it with an LFO. | The U's spread (wide vowels run off the screen) and, on a note, how far the truss parts |
| E2 alt **Throat** | −12 … +12 st; header "-6st" · "0st" · "+6st" | Moves both formants (½× to 2×, clamped to 180 Hz–6.5 kHz), not the pitch. Down is a bigger creature. | The rig's size, ×1.08 … ×0.92 |
| E3 **Motion** | 40 ms – 2 s, log (.28s at the centre); header "40ms", ".22s", "1.5s" | The length of one syllable: how long the bite, jaw and brightness take to open and fall back. It is not an amp envelope and doesn't loop; the amp envelope must stay open to hear it. | The chew strip's length (40–256 px) and its playhead |
| E3 alt **Shape** | jab · yowl · twice · hold | jab: an octave pitch snap into the dirty branch and a fast fall. yowl rises then falls; twice bites twice (the second softer); hold opens to a plateau at 25 % of Motion and stays while the note sounds. Every shape but jab snaps ×1.3 (about 4.5 st, 12 ms). The sub never snaps. | The strip's curve (the real contour) |
| E4 **Crush** | 0–24 dB; header "12db" | Pre-drive 0–24 dB, then a sine fold of 1–4.6 quarter-turns at rest (up to 7 on the bite), a two-band squash (900 Hz; 4:1 above −12 dB, up to +18 dB lift) at depth 0.25–1, and a ×1.5–×3 glue. Crush 0 is the gentlest setting, not a bypass. | The eyes narrow (to ¾ shut at 24 dB); on each bite square flecks (2–16 px) fry the panels and the rig shakes up to 2 px |
| E4 alt **Sub** | 0–100 % (0.6 of full scale) | A clean sine at the note's own pitch (not an octave down). Raising it also lowers the dirty branch (0.8 → 0.56). The dirty branch is high-passed at about 1.5× the note so the sub owns the fundamental; a fixed 0.4 sine feed into the drive stays even at Sub 0. | The slab under the rig, 1.5–12.5 px thick; lit while a note sounds |

Default range C1–C3. The dirty branch runs through a DC blocker (one-pole,
about 7 Hz) before the sub joins, so asymmetric folds leave no offset.

## Factory presets

| Preset | Bite | Jaw | Motion | Crush | Ratio | Throat | Shape | Sub |
|---|---|---|---|---|---|---|---|---|
| Jawbreaker (default) | 2.4 rad | 35 % | 220 ms | 12 dB | x2 | −3 st | yowl | 50 % |
| Acid Goblin | 1.7 rad | 75 % | 110 ms | 16 dB | x3 | +3 st | jab | 40 % |
| Double Bite | 3.8 rad | 60 % | 360 ms | 18 dB | x1.5 | −6 st | twice | 58 % |

Factory amp: attack 0, decay 6554, sustain 29491, release 3277.

## Finish it on the track

See the [shared recipes](../recipes.md#maul).

## Screen (round 3: #2655's mouth, a face since #2664, Feed Me's grin since #2679, his rig since #2680)

Feed Me's stage rig, rebuilt against Will's photo of it (#2680): a ring of
lavender LED panels on a navy stage, seen from the floor, so it reads as a wide
U whose ends leave the screen at the top corners. One thick lit band, cut into
interlocking fangs by a dark zigzag truss, with two angry amber eye wedges
hanging in the U's cup just above it. No head, no lips, no outline. The voice
places its two formants with `formants(jaw, open, throat)` (`shape.h`); the rig
draws those arguments: **Jaw**'s vowel (F2 spreads the U, F1 parts the truss),
**open** (the note's contour) and **size** (Throat). Lavender is the hero, the
navy backdrop is structure (the truss, the lids), amber is the eyes;
the slab and strip keep the family's
light and grey.

| Knob | On screen |
|---|---|
| **Bite** | The fangs' length, which is the band's depth: 56 px at a pure sine to 90 px at 6 rad (at size 1), from the voice's PM index including the contour's share (idle shows half the index, as the voice rests). The U's ends are a little over half as thick. The eyes' slant is Bite's attitude from the same index: ±10° around the photo's slant, furrowing on each note's bite. Long fangs crowd the eyes smaller so they stay clear of the band and the header. |
| **Jaw** | The vowel. Its F2 spreads the U (220 px either side at "oh", so the ends stand inside the screen, to 268 at "yeah", running off it), idle too; on a note its F1 parts the truss (up to 8 px more), so the fangs pull apart: "ah" and "yeah" gape, "oh" and "eh" barely part. |
| **Motion** | The chew strip's length under the rig (40–256 px on Motion's log time) and the playhead's real-time travel along it. |
| **Crush** | The eyes narrow from the first dB, to three quarters shut at 24 dB. While sounding, square flecks (2–16 px) fry the panels; on each bite they re-seed at 30 Hz and the rig shakes by at most 2 px per axis, following the jaw's opening. Between gestures the fry holds one pattern and the rig is still. No embers or notches. |
| Ratio (alt) | Fang count: 5, 6, 7, 8, 9, 10, 11, 12 hanging fangs for ×0.5 … ×8, spread wider in the middle and closer at the ends, as panels of one size look on a ring. |
| Throat (alt) | The rig's size: ×1.08 at −12 st (a longer throat) to ×0.92 at +12 st. |
| Shape (alt) | The chew strip's curve: the real `kContour` (jab spike, yowl hump, twice double hump, hold plateau). |
| Sub (alt) | The slab under the rig: 1.5–12.5 px thick, linear in the level. |

**Fit.** The band's flat top sits on y = 22, just under the header, and its
bottom never rests below y = 162, so the jolt keeps it clear of the thickest
slab. The truss's top vertices stay a half stroke under the top line and the
lids stay under the header at every setting (the artwork is drawn over the
header on the device).

**Note gesture.** Every note restarts the contour as the voice does: the truss
snaps open from wherever it was and parts along the real contour (it follows
within about 16 ms, like the voice's lagging jaw), the fangs lengthen with the
index's contour share, the eyes flare open by a quarter of their squint and slant
harder. The impact is the voice's own pitch snap: the whole rig is kicked down
about 8 px for jab's octave and about 4 px for the others, on a spring with
one light overshoot (settled in about 150 ms); pixel fry follows the contour.
The slab lights (grey → light) while a note sounds and for 0.2 s
after the last release. It never moves: the clean sub has no snap. Chords are
one gesture; a 1/32 arp makes the truss chatter and the eyes stay wide. After
the sound ends the truss closes over about 150 ms. Between gestures the rig holds
still (no breath: a sub-pixel drift read as hitching on the device); the eyes blink (160 ms) every 3.2 s of silence, the first a
second after the page opens, never while a note sounds. Track changes never
fabricate a note. Reduced motion shows the still, fully open vowel with the
eyes at half their squint and no blink.

**Headers.** Bite "2.4" (radians), Jaw vowel words (≤ 5 characters), Motion
".22s"/"1.5s", Crush "12db", Ratio "x2", Throat "+3st" ("0st" at the centre), Shape "twice", Sub "50%".

**Code.** `display.cpp` (the band, truss, pixel fry, eyes), `family.h` (the
Maul/Rupture pieces: slab, embers, jolt, strip, header text; see
[the family section](../screens/README.md#maulrupture-family)), and
`tools/maul/panel.py`, which writes `panel.svg.fragment` (`--look stage` adds a
dark LED row every 4 px; `--look mono` is white on black). `tools/maul/thumbnail.py`
writes the builder's `preview.svg` from a real frame. The device fills only
artwork, at a uniform scale, and a mutable outline is stroked, never filled, and
reaches only 128 px. So:

- **The band** is a lit half-ellipse with a smaller half-ellipse in the backdrop
  colour over it, both flat-topped on the line under the header. Each is the
  union of two of twenty authored aspects (depth over width 0.08 … 0.8): the
  shallower one at the exact width and the deeper one at the exact depth. Both
  lie inside the true curve and touch it at the sides and the bottom. The band,
  eyes and lids are filled only, painted as authored (`keep`): a same-colour
  stroke under them doubled their stock raster cost (#2743).
- **The truss** is the two spare outlines (a left and a right half, each traced
  out and back with bevel joins), its thickness one of eight palette widths
  (3.5–16 px). Its bottom vertices sit on the band's bottom edge, its top ones
  straight above on the top edge, or on the flat top where the ends rise past
  the inner curve, so the end struts stand up steeply like the rig's side panels.
- **Drawing order is the artwork's document order**: backdrop, band, truss,
  dark/light flecks, eyes, lids, slab, strip. A lid is the eye's own shape in the
  backdrop colour, lowered onto it along its slant.

Frame: 4 paths × 64 points, 73 nodes, 16 palette entries, 64 bytes of state.

## History

**Validation (#2677).** The device froze with miter joins and again with round joins.
A saved round-join truss pose exhausts stock's 128-block raster limit; the same pose
completes with bevel joins. See [device findings](../xyscreen/device-test.md) and
`bin/check-maul-renderer`. After testing the bevel build, Will reports that Maul “seems to
stay unfrozen”; duration and exact controls exercised were not supplied.
The 90-frame note/Bite/Jaw sweep with maximum Crush matches host/native frames;
its display callback peaks at **42,744 modeled cycles**, excluding stock drawing.
Audio code is unchanged. These are not hardware timing measurements.

**Mapping changes (no audio change).** Motion's definition is now 40–2000 ms
(was 0.04–2, so the builder showed "2 ms"). The header reads "2.0s", not "1998ms".
Sub's definition is 0–1 percent: the header "50%" and the builder "50.0" now
name the same knob share (it showed "30" vs "50.0"). Shape's third label is
"twice" (was "double", 6 characters). Jaw's header names the vowel ("eh-ye"
replaces "eh-yea"; Build 6 shortens the blends to "o-ah", "a-eh", "e-ye" and Shape's "punch" to "jab", and shows Motion from 100 ms as ".10s"…".99s": on the device "196ms" ran into the next title). Audio and saved projects are bit-identical to Build 2 (audit
`--against task/2651`, 20/20 cases, rerun by #2664): definitions don't reach
the voice, and stored values are untouched. Left for an SDK follow-up: the
builder has no `decibels` format (Crush shows "12.0:1") and its percent omits
the sign.

**Fit and finish (#2743).** Stock raster 8.57 M → 5.21 M cycles a held frame
(30 → 60 fps on the ISS model) by filling instead of stroking the band, eyes and
lids; a DC blocker on the dirty branch (Acid Goblin −40.6 → −70.8 dBFS DC, voice
13,167 → 13,495 cycles); Shape's "punch" renamed "jab" and Ratio labels "x0.5" … "x8"
in the definition (ids and values unchanged, saved projects load); Throat's centre
reads "0st"; Crush shows (lids to ¾, larger flecks); the rig holds still between
gestures. Punch lists: [sound](../finish/sound/maul.md), [fit](../finish/fit/maul.md).

### Evidence (task #2640)

- `bin/sdk test --machine machines/maul`: PASS. Host CPU estimate about 13,500
  instructions per voice block (aim 15,000).
- **Blackfin cycles**, from #2636's instruction-set simulator running the native
  object (SDK flags, linked with the SDK divide helpers): **17.9k cycles per voice
  block**, flat across settings and notes. That is about 3.1 % of a 400 MHz core
  per voice and 24.6 % for all 8 voices. fm2op measures 6.4k on the same harness.
- Native vs host: render output and display frames are bit-identical.
- Memory: 84 bytes per voice × 8 voices (88 since #2743's DC blocker). Tables are a 2049-entry sine, a 257-entry
  tanh, formant coefficients and contours (about 6 KiB of rodata).
