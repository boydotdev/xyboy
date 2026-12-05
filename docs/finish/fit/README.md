# Fit and finish: the TE fit bar and the motion targets (#2738)

Task 2738 (parent plan [#2736](../../../../brain/docs/plans/xyboy-2736.md) in Brain), Will:
"Deep fit and finish review for all plugins. Teenage engineering quality. Deep perf spike.
Snappy animations, deep sound, quick cpu."

This is the **fit half** of the finish rubric. The sound half (levels, clicks, aliasing, CPU
targets) is `docs/finish/README.md` and `docs/finish/sound/`, written by #2737. Every lane
(#2741–#2746) works its machines' two punch lists, `sound/<id>.md` and `fit/<id>.md`, in tier
order. Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) with open-xy `task/2733` `6ff4883`.

| File | What |
| --- | --- |
| [README.md](README.md) | This rubric: tiers, severity, the TE fit bar, the motion targets, the motion table, the worst ten |
| `<id>.md` | One punch list per machine of ours (12) |
| [core.md](core.md) | Upstream core machines (brief) and the SDK services: Mother Ducker, auxfx FX III/IV, the mirror |
| `tools/finish/motion/`, `bin/motion-audit` | The motion measuring tool ([below](#the-tool-binmotion-audit)) |

## Tiers (from the plan) and severity

Every punch-list item carries one **tier** and one **severity**.

| Tier | Meaning | How a lane lands it |
| --- | --- | --- |
| **T1** perf | Bit-exact: every `bin/perf-deep --check` fingerprint unchanged | Merge |
| **T2** defect | Clicks, zipper, level jumps, dead knob travel, **headers that disagree with the mapping, flicker/smear, slow note or knob response, raster stutter**, wrong or missing manual facts | Merge as its own commit with before/after evidence (frames, sheets, `motion-audit` rows); rebaseline only the display cases the fix explains, and name them |
| **T3** character | Taste: taper changes, preset rewrites, renames, new art directions, redesigns | Side branch `task/<lane>-<machine>-<idea>` with a sheet; **never merged**; Will picks in #2748 |

Severity: **S1** Will would notice in the first minute on the device, **S2** noticeable in use,
**S3** polish. A punch list is ranked by severity, then tier.

Rules that bind every fix: machine IDs, engine/page numbers, parameter indices and parameter
order are permanent. Screens Will picked from studies are not redesigned (Viper Shard storm,
Rupture Seismograph, Hoover's Raked map and zoom, 808lab Transfer, Reese's static sum line);
only their motion and truth are polished. Maul keeps its old art in this pass; a redesign is a
T3 proposal only.

## The TE fit bar

A machine passes when someone who has used stock engines for a year picks it up and nothing
feels foreign. Concretely, as a TE product designer would check it:

**Controls**
1. Four one-word macros you perform with; alternates are depth. Labels ≤ 8 characters, a real
   word, lower-case on the device, no abbreviations a musician wouldn't say ("BeatR" fails).
2. Order: the most-played knob first (blue), the dirt/tone last (red), alternates under the knob
   they deepen.
3. Taper: equal knob travel gives equal perceived change. No dead quarter, no cliff, no stretch
   where nothing happens; enum steps evenly spaced.
4. Default: a new track sounds good and shows the idea. Defaults sit on a "home" position
   (centre detent feel, 0, or a named sweet spot), not 0.564.
5. Header = truth: ≤ 54 px, real units, the alternate's own value when shown, exactly the mapped
   value at every position, the same unit style across machines (`ms`/`s`, `st`, `hz`, `%`,
   `db`, `x`).

**Presets**
6. 4–8 presets, named in one voice (short, evocative, no numbering), each landing on its name,
   together spanning the machine's range, levels within ±3 dB of each other, ordered from the
   most generic (the default) to the most extreme.

**Screen** (against [docs/screens/README.md](../../screens/README.md))
7. One hero, ⅔ of the area, generous black.
8. Every knob owns a visible degree of freedom, same sense as the sound, perceptible at every
   quarter.
9. Notes are gestures: anticipation → impact → settle, chords one gesture, arps intentional.
10. Motion craft: eased, frame-rate independent, no per-frame noise, idle breathes, reduced motion
    is a truthful still.
11. Family consistency: 2–4 px strokes, ≤ 4 colours, accents mean one thing across machines.

**Builder and manual**
12. Builder listing: name, one-line description in the machine's voice, a thumbnail that is a
    real frame of the hero.
13. Manual (`docs/machines/<id>.md`): a "what each knob does" table that a player can learn every
    control from (range, unit, what you hear, what you see), the presets, and "finish it on the
    track". History belongs below it, not in place of it.

## Motion targets

Measured by `bin/motion-audit` on the ISS (native display frames, the real `display()`), with
the stock rasterizer's modeled cost added. Stock engines are the reference: they answer a note
and a knob on the very next drawn frame and run at the panel's full 60.06 Hz.

| Metric | Target | Why |
| --- | --- | --- |
| Note → first visible response | **0–1 frames** (≤ 17 ms) | Stock answers on the next frame; 2+ frames reads as lag |
| Knob step → first visible response (body, not header) | **0–1 frames** | The same |
| Note gesture settle (to within 10 % of the held state) | **80–250 ms** | Snappy, but long enough to read as a spring |
| Note gesture overshoot | **5–20 %** | A small spring overshoot reads as physical; 0 reads dead, > 30 % reads wobbly |
| Effective update rate while a note is held | **≥ 55 fps** (frames that change) | Anything that animates should move every frame; a 30 Hz cadence is visibly coarser |
| Flicker (pixels A→B→A with no input change) | **< 0.2 %** of the body per frame | Above it the eye reads shimmer |
| Idle | changes gently or holds still; reduced motion **0** changing frames at idle | `reduced_motion` is a still pose |
| Worst modeled frame cost (display + stock raster) | **< 6.66 M cycles** (one 60.06 Hz frame) | Over it, the GUI skips a TE pulse: 30 fps; over 13.3 M, 20 fps |
| Typical held-note frame cost | **< 4.0 M cycles** (60 % of the frame) | Headroom for the header, stock UI and the ISS's ideal memory |
| Mirror COMPLETE frames | **≥ 55 fps** | Whole frames at the panel rate; below it the mirror looks choppy |


## The tool: bin/motion-audit

`tools/finish/motion/` ([README](../../../tools/finish/motion/README.md)). It runs each machine's
real `display()` on the ISS (compiled as `bin/perf-deep` compiles it) over timelines that differ
by one input (a note, a knob step, reduced motion), applies the frames as stock does and compares
them pixel by pixel. It adds each sampled frame's stock-rasterizer cost (`tools/screens/stock-paths.mjs`)
and reads the mirror rate from perf-deep's baseline.

```sh
export OPEN_XY_SDK=~/.brain-worktrees/open-xy-task-2733 TMPDIR=$W/tmp SCREENS_WORK=$W/screens PERFDEEP_WORK=$W/perfdeep
bin/motion-audit --out $W/motion --json $W/motion/all.json --table $W/motion/table.md   # ours, ~2 min cold
bin/motion-audit maul --out $W/motion                                                  # one machine, ~10 s warm
bin/motion-audit fm2op karplus macroosc --out $W/motion                                # core references
```

## Motion table (Build 8.5, `c9a5d9a`)

Frames are device frames at 60.06 Hz (one is 16.6 ms). "Knobs" are the four main knobs in
order; `—` = no visible change within 0.5 s while a note is held. Raster = stock rasterizer
cycles for every visible path of a frame plus that frame's `display()`, on the ideal-memory ISS
(the device is slower). Circles are drawn by stock's own code; where a screen has many, the
row also gives the cost with paths only, since the circle model is the least certain number here.
fm2op, karplus and macroosc are upstream core screens, for reference.

| Machine | Note → visible | Knobs → visible (body) | Knob settle | Gesture settle / overshoot | Held moving fps / judder | Flicker held / idle | Idle | Reduced idle | Display peak | Raster held median / worst | Device fps held / worst | Mirror COMPLETE |
| --- | ---: | --- | --- | --- | --- | --- | --- | ---: | ---: | --- | --- | ---: |
| hoover | 0 | 2 2 0 0 | — — 79 — | 383 ms / 16 % | 60.1 fps / 0.66 | 0.0 % / 0.0 % | 49.5 fps | 1 | 31,880 | 2.84 M / 3.23 M | 60.1 / 60.1 | 56.9 |
| reese | 0 | 0 0 0 0 | — 0 0 0 | 849 ms / live | 60.1 fps / 0.25 | 0.054 % / 0.04 % | 60.1 fps | 0 | 45,805 | 2.88 M / 4.59 M (32 circles; paths only 1.57 / 3.09) | 60.1 / 60.1 | 60.06 |
| maul | 0 | 0 0 0 0 | 0 0 0 0 | 916 ms / 12 % | 19.5 fps / 1.21 | 0.0 % / 0.0 % | 5.5 fps | 0 | 11,184 | 8.57 M / 9.00 M | 30 / 30 | 32.14 |
| rupture | 0 | 3 — — — | — — — 0 | 0 ms / 40 % | 60.1 fps / 0.04 | 0.21 % / 0.0 % | 60.1 fps | 0 | 5,835 | 2.13 M / 3.38 M | 60.1 / 60.1 | 57.95 |
| viper | 0 | 0 0 0 0 | 0 0 0 0 | 799 ms / 16 % | 60.1 fps / 0.31 | 0.004 % / 0.002 % | 60.1 fps | 0 | 11,550 | 1.76 M / 4.05 M | 60.1 / 60.1 | 60.06 |
| lab808 | 0 | 0 0 0 0 | 0 0 0 0 | 50 ms / 8 % | 60.1 fps / 0.13 | 0.014 % / 0.0 % | still | 0 | 116,838 | 2.38 M / 8.34 M | 60.1 / 30 | 59.53 |
| wavestack | 0 | 0 0 0 0 | 38 0 0 — | 283 ms / 25 % | 0.0 fps / 0.0 | 0.0 % / 0.0 % | still | 0 | 88,910 | 9.67 M / 11.99 M (176 circles; paths only 3.78 / 6.08) | 30 / 30 | 60.06 |
| wavefile | 0 | 0 0 0 0 | 0 0 0 — | 233 ms / 18 % | 0.0 fps / 0.0 | 0.0 % / 0.0 % | still | 0 | 89,461 | 9.28 M / 10.43 M (176 circles; paths only 3.40 / 4.55) | 30 / 30 | 60.06 |
| spectral | 0 | 0 0 0 0 | 0 0 0 0 | 17 ms / 0 % | 0.0 fps / 0.0 | 0.0 % / 0.0 % | still | 0 | 11,317 | 2.14 M / 2.15 M (8 circles; paths only 1.84 / 1.84) | 60.1 / 60.1 | — |
| patchboy | router | 0 0 — — | 0 0 0 0 | 0 ms / none | 0.0 fps / 0.0 | 0.0 % / 0.0 % | still | 0 | 40,049 | 4.79 M / 6.16 M (96 circles; paths only 0.20 / 0.20) | 60.1 / 60.1 | 0.53 |
| fm2op | 0 | 11 0 0 — | — 0 0 73 | 999 ms / 0 % | 22.5 fps / 0.8 | 0.0 % / 0.0 % | 3.4 fps | 0 | 23,998 | 1.07 M / 3.70 M (8 circles; paths only 0.83 / 1.14) | 60.1 / 60.1 | — |
| karplus | 0 | — 0 5 0 | 69 — 41 0 | 533 ms / 26 % | 60.1 fps / 0.2 | 0.029 % / 0.0 % | still | 0 | 126,122 | 0.85 M / 0.95 M | 60.1 / 60.1 | — |
| macroosc | — | 0 0 0 0 | 0 0 0 0 | 0 ms / none | 0.0 fps / 0.0 | 0.0 % / 0.0 % | still | 0 | 9,540 | 21.58 M / 21.76 M (20 circles; paths only 19.53 / 19.71) | 15 / 15 | — |

## Where "slow chuggy" comes from

The code side is fast. Every machine's `display()` answers a note on the frame that receives it,
almost every knob shows on that same frame, and `display()` itself costs at most 117k cycles
(808lab), under 2 % of a frame. The chop is in three other places:

1. **The device's own drawing.** Stock re-rasterizes every element into one of its two
   framebuffers each frame, and a frame that isn't finished in 6.66 M cycles waits for the next
   panel pulse (docs/screens/tools.md). On the ISS, **Maul needs 8.6 M cycles a frame at its
   default: it draws at 30 fps**. Its big stroked shapes (two mouth outlines, two head ellipses)
   are half of that. Wavestack and Wavefile draw a strip of 176 dots; if stock draws a circle at
   the cost of the equivalent polygon, they need 9.3–9.7 M (30 fps), and 3.4–3.8 M without the
   dots. 808lab reaches 8.3 M at its all-max corner. Upstream's Karplus and fm2op draw in about
   1 M. The ISS has ideal memory, so the device needs more than these numbers: anything above
   about 4 M is at risk. This is the largest lever on "snappy".
2. **The mirror.** Maul mirrors 32 whole frames a second, half the panel rate; Hoover 56.9,
   Rupture 58, the rest 59.5–60 (mirror 4, #2695). The device has never confirmed mirror 4.
3. **Motion design.** Maul's held and idle breathing moves less than a pixel a frame, so it
   steps (19.5 visibly-changing frames a second while held, bursty). Rupture's history paper
   shows Tear, Strike and Heat only at the next strike, and scrolls 2.66 px a frame (3, 3, 2 px
   steps). Hoover's Morph and Stack take 2 frames. Wavestack's Table riffle takes 630 ms to
   settle.

Viper, Reese, Hoover, Rupture and 808lab at default already meet the motion targets for
response, smoothness and cost.

## The worst ten (all machines)

Ranked by what Will meets first on the device. Each links to its punch list.

| # | Machine | Sev / tier | Finding |
| --- | --- | --- | --- |
| 1 | [Maul](maul.md) M1–M2 | S1 / T2 | Draws at 30 fps (8.6 M of the 6.66 M-cycle frame) and mirrors at 32 fps: the clearest "slow chuggy". Polish the strokes, not the art |
| 2 | [Wavestack](wavestack.md) M1, [Wavefile](wavefile.md) M1 | S2 (S1 if the device confirms) / T2 | 176 strip dots, unused ones stacked and drawn twice: modeled 9.3–9.7 M a frame (30 fps). Park unused dots, fill only |
| 3 | [core.md](core.md) FX III/IV | S1 / T2 | A new FX III/IV effect starts with every control at 50 %. For Compactor that is Mode = Key, so the bus goes **silent**, and the Shift row (Mode) can't be reached there |
| 4 | [Maul](maul.md) #1 | S1 / T3 | Jaw, a main knob, does almost nothing after the default contour ends (1.0 dB across its travel at Yowl 220 ms) |
| 5 | [Wavefile](wavefile.md) #1–2 | S1 / T3, S2 / T2 | Mode, the blue knob, changes no sound and no picture on a new track (Warp defaults to 0); two Mode headers are cut to `asy` and `quan` |
| 6 | [808lab](lab808.md) #1 | S1 / T2 | Ring reads a bare `%` but is a fade, then five ratio bands with 12–21 dB jumps at each edge and nothing within a band |
| 7 | [Spectral](spectral.md) #1 | S1 / T3 | Frozen Bell and Ghost Tail park Position in a hit's silent tail: −48 and −60 dBFS against −24…−34 for the others |
| 8 | [Reese](reese.md) #1–2 | S1 / T3, S2 / T2 | Knob 1 reads `beatr` / `2.6r`; its header disagrees with the definition (table vs exponential) and truncates above 10 Hz |
| 9 | [Rupture](rupture.md) M1, #1 | S2 / T2 | Tear, Strike and Heat don't show until the next strike, and Heat's ink has only three looks (12, 18 and 24 dB identical) |
| 10 | manuals and builder: [Wavestack](wavestack.md), [Wavefile](wavefile.md), [808lab](lab808.md), [Maul](maul.md), [Spectral](spectral.md) | S2 / T2 | Wavefile and 808lab have no manual you can learn the knobs from; Maul's doesn't answer #2698; Wavestack's thumbnail, description and manual still show the Round 3 flipbook; Spectral and Wavefile have no thumbnail |

Also needing a device check before a lane acts: the ISS send bus peaks at −60 to −78 dBFS, so
OTT and Compactor do almost nothing at their defaults there, and the Mother Ducker can't be keyed
by a stock voice at its default gain ([ott.md](ott.md), [compactor.md](compactor.md),
[core.md](core.md)). These are emulator levels; the device has not confirmed them.

## Punch lists

| Machine | Items (S1 / S2 / S3) | Lane |
| --- | --- | --- |
| [wavestack](wavestack.md) | 0 / 6 / 11 | #2741 |
| [wavefile](wavefile.md) | 1 / 6 / 6 | #2741 |
| [spectral](spectral.md) | 1 / 6 / 8 | #2742 |
| [maul](maul.md) | 3 / 7 / 9 | #2743 |
| [rupture](rupture.md) | 0 / 6 / 10 | #2743 |
| [hoover](hoover.md) | 0 / 4 / 6 | #2744 |
| [reese](reese.md) | 1 / 4 / 6 | #2744 |
| [viper](viper.md) | 0 / 6 / 6 | #2745 |
| [lab808](lab808.md) | 1 / 6 / 6 | #2745 |
| [patchboy](patchboy.md) | 0 / 4 / 8 | #2746 |
| [ott](ott.md) | 1 / 4 / 5 | #2746 |
| [compactor](compactor.md) | 2 / 4 / 4 | #2746 |
| [core](core.md) | 4 / 6 / 7 | #2746 (Mother Ducker); auxfx and mirror: SDK work (#2739), integration (#2747) |

Evidence for every item is under `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/<id>/` (sweep sheets,
mapping audits, renders) and `.../2738/motion/<id>/` (motion numbers and the note-gesture strip).
Judge thumbnails in a browser: ImageMagick drops stroked paths from `preview.svg`.
