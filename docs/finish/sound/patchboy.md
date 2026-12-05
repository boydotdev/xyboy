# Patchboy: sound and CPU punch list (lane L6 #2746)

Numbers: `bin/sound-audit` and `bin/perf-deep all` on the live Build 8.5 tree (xyboy `c9a5d9a`), 2026-10-28;
every value is in [audit.md](audit.md) and `tools/finish/sound/baseline/<id>.json`. Rubric, measures and
bars: [../README.md](../README.md). Evidence WAVs for any item: `bin/sound-audit --machine <id> --wav --out
/Volumes/2TB_WD/OPXY-SDK/private/work/<lane>/<id>-before` (files `<setting>-C3.wav`, `-poly.wav`,
`-transients.wav` = note-on, retrigger at 0.093 s, steal at 0.186 s; `sweep-<control>.wav`). Ranked worst
first. Fit, controls, presets-as-content and screens are in [../fit/](../fit/) (#2738).

**Where it stands.** Patchboy is a router: the product is the chords it sends to other tracks. Its own
voice is a preview audition, so these sound items are low priority. Audition defaults −23.4 LUFS;
presets −27.0 (Power) … −22.5 (Jazz Comp). Peak −7.2. No DC, no zipper, voices independent. Aliasing
is not measured (the audition re-voices its chord against the pitch). Voice 11,797 (corner-1); router
press 6,020 peak (capture-then-play); display 40,049 (extremes).

| # | Item | Tier | Evidence | Direction |
| ---: | --- | --- | --- | --- |
| 1 | Audition steps on retrigger and steal: Pop Triads +5.0 / +5.0, Minor Drama +5.2 / +5.1, defaults +2.6 / +3.8 dB re RMS | 2 (low) | `-transients.wav` | Fade the audition chord in over one block on start |
| 2 | Lead does nothing to the audition (100 % flat) | fit | `sweep-lead` | Lead is a routing control. Either the audition reflects it, or the screen says it is a routing control (#2738) |
| 3 | **Display** 40,049 → **≤ 25,000**: `voiced_chord` 18,754, `display` 8,413, `plain_chord_notes` 3,909 | 1 | perf-deep `display:extremes` | Cache the voiced chord between frames; recompute only when a control or key changes |
| 4 | CPU: voice 11,797, `add_note` 5,248 (93 %): hold ≤ 12,000; router press hold ≤ 6,020 | 1 | perf-deep | No action needed |

## Status after lane L6 (#2746, xyboy `task/2746`)

| # | Status | Notes |
| ---: | --- | --- |
| 1 | deferred | The audition never sounds on the device (the router plays other tracks). A one-block fade-out of the old chord on retrigger/steal needs a second note set per voice and up to ~+5k cycles in that block, breaking the ≤ 12,000 hold, for a preview-only voice |
| 2 | fixed (fit) | Lead's travel fixed (fit #1); the manual says a single key has nothing to lead from, so Lead is heard across several keys, in the audition too |
| 3 | fixed (tier 1) | Display mean 31,000 → 7,430 (lead() skips the search with nothing to lead from; the key map is kept between frames). Peak 40,011 → 30,340 on the frames where a setting changes (the one-frame recompute): above the 25,000 aim, 0.46 % of a frame |
| 4 | held | Voice 11,797 → 11,818; router press 6,020 → 6,038 |
