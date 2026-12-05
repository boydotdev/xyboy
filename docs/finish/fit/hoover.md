# Hoover (`hoover`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/hoover/`.

**Verdict.** Hoover is close to the TE bar. The controls are four real words with the dirt stage
under them, the headers match the mapping exactly, and the Raked map Will picked reads as one
calm hero with a Drive zoom that works. The weak spot is **Dive**. Its only visible degree of
freedom is a pair of 8 px carets, and the "next start" caret disappears whenever the swoop starts
off-screen (for example the Rising preset at C3). Fix that first. After that, Noise is nearly
invisible below 50 %, and the manual still calls the published Drive zoom "unpublished".

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S2 | T2 | Screen truth | Dive's "next start" caret is **hidden** whenever the start is beyond x 18–462. At C3 −8st still shows and −13st does not, so Rising (−13st) shows no start caret and Dive 0 % (−24st) shows one caret. Dive's screen span is then 0.0 % idle and 1.1 % held, the weakest knob on the machine. | `audit/presets.png` (Rising: one caret); `audit/sweep-held.png` row 3; `audit/audit.md` §4 dive; `display.cpp:376-378` | Clamp the start caret to the edge (x 18 or 462) instead of hiding it, and show the clamp, for example by pointing the caret outward. Before/after: `presets.png` Rising and the Dive sweep row at 0/100 % should show both carets. Rebaseline only the Dive/preset display cases. |
| 2 | S2 | T2 | Screen taper | Noise barely shows below half. Held steps are 0.3 / 0.4 / 1.1 / 1.9 %, then the front-right cells jump to white at 75–100 %. The sound is linear in dB from the first detent (audio steps 0.3 → 0.8 dB, flatness monotonic). The grain is linear in the knob. | `audit/audit.md` §3–4 noise ("lopsided"); `audit/sweep-held.png` row 5; `display.cpp:244-245` | Drive the grain amplitude from `dirt::along(dirt::kNoiseLevel, k.noise)` (the hiss's own dB curve) instead of `k.noise >> 8`, and cap it so 100 % no longer saturates to white. Before/after: Noise sweep held steps within 2× of each other. |
| 3 | S2 | T2 | Manual | `docs/machines/hoover.md` heads its Drive section "Drive zoom (task 2724, **unpublished installer**)". The zoom (`a642a3e`) has been live since the 0.8.1 rollup ("This rollup is now live", device-log 0.8.1 section) and is on `task/2733`: the Drive row of the sweep zooms 1× → 1.2×. The review list also still says Drive "warmed one, two, then three front rows". | `hoover.md:86`, `hoover.md:120`; `device-log.md:194-212`; `audit/sweep-held.png` last row | Retitle the section "Drive zoom (task 2724, live since 0.8.1)" and cut the superseded "warms rows" bullet down to one clause that points to it. |
| 4 | S2 | T2 | Manual | The presets and "Finish it on the track" sit at line 179, after about 110 lines of review and validation history (bar 13: history below). The presets table orders Warehouse before Pad. The builder and device order is Mentasm, Dominator, Rising, Pad, Warehouse. | `hoover.md:21-191`; `definition.json` presets | Move Presets and Finish it directly under the screen's knob table, put history under a single "History" heading, and match the table order to `definition.json`. |
| 5 | S3 | T3 | Default | The new-track default (Morph 60, Stack 55, Dive +4st, Ensemble 50) is not Mentasm (62 / 72 / +7st / 55), the first preset and the machine's namesake. A new track plays a near-Mentasm that is not quite it. | `definition.json` defaults vs presets; `audit/sweep-held.png` headers "+4st" | Side branch: set defaults to Mentasm's values. Saved projects are unaffected. Only `init` changes. |
| 6 | S3 | T3 | Preset levels | The preset RMS spread is 5.8 dB (Warehouse −16.5, Pad −22.3; mean −19.0). Pad is 3.3 dB under the mean, just outside the ±3 dB bar, on a single MIDI-36 voice. | `audit/audit.md` §5 | Hand it to `docs/finish/sound/hoover.md` (#2737). If confirmed there, raise Pad's level, e.g. through Squash make-up, on a side branch. |
| 7 | S3 | T2 | Screen taper | Stack spends most of its picture in the first quarter (held steps 4.7 / 0.8 / 1.0 / 0.7 %) as the sub octave arrives. The audio is even (steps 0.8–1.8 dB). Documented "by design". | `audit/audit.md` §4 stack | Optional polish: give the octave and fifth layers' partials a little more contrast in `sample()`. Only do it if it stays a model of the voice. Otherwise leave as is and keep the doc note. |
| 8 | S3 | — | Builder | The builder shows "62.0" (no unit) where the device shows "62%", and "+7.6 st" where the device shows "+8st" (whole semitones). That is the SDK's percent-only format. | `audit/audit.md` §2 | SDK item, listed in `core.md`. No machine change. |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Morph | linear 0–1, percent | 0% 25% 50% 75% 100% (= mapping) | Audio back-loaded: 0.4 dB steps at the bottom, 2.3 at the top. Screen 1.1 → 3.1 %, also back-loaded | 60% | The brightness turn (saw → pulse) is by design (`hoover.md` Mapping) |
| 2 | Stack | linear 0–1, percent | 0% … 100% | Audio even (0.8–1.8 dB). Screen lopsided (row 7) | 55% | Noise alternate |
| 3 | Dive | anchors, 129 points, −24…+24 st, ±2 % dead centre | −24st −8st 0st +8st +24st; "+.3st" under 1 st | Audio V-shaped around the detent (2.2 → 0.2 → 2.8 dB), the right shape for a bipolar knob | +4st (0.68 → 4.36 st) | Centre is a true home. Screen only via carets (row 1) |
| 4 | Ensemble | linear 0–1, percent | 0% … 100% | Even (1.0–2.3 dB; screen 0.5–0.9 %) | 50% | Drive alternate |
| 2 alt | Noise | linear 0–1, percent | 0% … 100% | Audio fine (linear dB). Screen lopsided (row 2) | 0% | |
| 3 alt | Squash | linear 0–1, percent | 0% … 100% | Audio 0.1–1.1 dB steps, back-loaded but live from the start. Screen 0.9–1.7 % | 0% | |
| 4 alt | Drive | linear 0–1, percent | 0% … 100% | Audio front-loaded (1.3–1.7 dB in the first quarter, 0.2–0.6 after). Screen zoom even (4.2–6.8 %) | 0% | The audio shape belongs to the sound lane (`sound/hoover.md`) |

Every header matches the mapping at every audited position (`audit/audit.md` §2). The widest is
52.6 px of 54 (`headers.log`). Labels are one real word each and ≤ 8 characters. The order is
performance (Morph) → tone/space (Ensemble), with the dirt under encoders 2–4. `dirt.h` is
byte-identical to Reese's (`cmp`), so any dirt change must land in both.

## Presets
| Preset | Headers | RMS dB | Promise vs delivery |
|---|---|---|---|
| Mentasm | 62% · 72% · +7st · 55% | −19.3 | The riff patch. Dives from +7. Delivers |
| Dominator | 55% · 42% · +2st · 45% | −16.9 | Thinner lead, small dive. Delivers. Lowest centroid (95 Hz) |
| Rising | 70% · 85% · −13st · 60% | −19.9 | Scoop up. Delivers in sound. On screen the start caret is missing (punch 1) |
| Pad | 82% · 100% · 0st · 85% | −22.3 | Chord pad, no dive, widest ensemble. 3.3 dB under the mean (punch 6) |
| Warehouse | 62% · 80% · +7st · 60% (+Noise 35, Squash 60, Drive 50) | −16.5 | Dirty stab. Brightest (276 Hz) and visibly zoomed. Delivers |

The names are one voice: tracks and places from the hoover's history. Five presets cover the
dive both ways, the stack from 42 to 100 and the dirt stage once. No preset sits at Morph < 55
(plain saw) or Ensemble < 45, but that is fine for a hoover. Generic → extreme order holds
except that Pad, a calm patch, comes before Warehouse.

## Screen
- **1 One hero:** the 16 × 8 raked carpet fills about ⅔ of the body with black above and beside it. Pass.
- **2 Every knob a DoF:** Morph, Ensemble, Squash and Drive pass. Stack is lopsided. Noise is weak below 50 %. Dive is caret-only and loses its start caret off-screen (punch 1–2, 7).
- **3 Notes as gestures:** the front row lights immediately (60 ms attack ease) and history rows recede. The Dive swoop is the voice's block-by-block fall. No spring on note-on (a field, not an object). The motion table decides.
- **4 Motion craft:** `elapsed`-driven, 230 ms history snapshots with colour interpolation, 30 Hz column resample against flicker (`hoover.md` Review). Noise grain is a deterministic phase (`dirt.flow`), not per-frame random. Reduced motion is a still at centred PWM/chorus.
- **5 Truth:** the model is built from `shape.h`/`dirt.h` with the voice's layer weights. Headers are exact.
- **6 Flat and bold:** 7 greys + 2 caret greys, no accent. Monochrome at every Drive (Will's request, #2724). Zero-width strokes, so the seams are the black between cells.
- **8 Family:** shares dirt numbers with Reese but no longer draws the shared dirt vocabulary (documented in `docs/screens/README.md`). Acceptable, because Will picked it.

## Motion (bin/motion-audit)
`bin/motion-audit hoover` on `c9a5d9a`; strip of the note gesture: `motion/hoover/gesture.png`; all numbers: `motion/hoover/motion.json` (under the evidence root).

Answers notes and Dive/Ensemble on the same frame, moves every frame while held, cheap to draw (2.84 M) and mirrors at 56.9 fps. The Raked map's history keeps moving for ~1.6 s, so the gesture settle (383 ms) is the energy settling, with a 16 % swing.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 2) | 0–1 |
| Knob → visible, note held (frames) | Morph 2, Stack 2, Dive 0, Ensemble 0 | 0–1 |
| Gesture settle / overshoot | 383 ms / 16 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 60.1 / 0.66 / 0.0 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 49.5; 1 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 31,880 / 25,073 | — |
| Stock raster + display, held median / worst | 2.84 M / 3.23 M (max@0.00s) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 60.1 / 60.1 fps | 60.06 |
| Mirror COMPLETE fps | 56.9 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S3 | T2 | Morph and Stack reach the picture 2 frames (33 ms) after the knob moves, where Dive and Ensemble answer on the same frame. The front row is recomputed over frames, not at once on a knob change. | knob rows, `motion.json` | Recompute the front row in the frame a main control word changes (the energy model is cheap: display peak 31.9k). After: Morph/Stack latency 0. |
| M2 | S3 | T2 | Reduced motion: one changing frame at idle (target 0). | `motion.json` reduced.idle_changing_frames | Find the frame (likely the history fill after reset) and pose it still. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder and thumbnail
- Name "Hoover". Description: "The Alpha Juno hoover: a PWM-saw stacked in octaves, smeared by an ensemble, swooping into every note. Mentasm, Dominator, rave stabs." It is in the machine's voice and names the presets. A little long for one line, but good.
- Thumbnail `preview.svg` is a real Mentasm frame of the hero (`thumbnail.py`), rendered at `preview.png`. It reads clearly beside the others. It was rendered at Drive 0, so it is unaffected by the zoom. Pass.

## Manual
- The knob table has a range and a sound for every control. The screen table has what you see. Missing per knob: the header format (only Dive's is described) and the default.
- It does not say that the start caret hides off-screen (and should not need to after punch 1).
- Stale and misplaced content: punch 3–4. The Validation section's evidence paths point at `~/Library/.../2712`. Leave them as history, under the History heading.

## Status after lane L4 (#2744, xyboy `task/2744`)

| # | Status | Commit / evidence |
| --- | --- | --- |
| 1 | **fixed** | `bbac174`: the start caret clamps to x 18/462 instead of hiding. Before/after: `work/2744/hoover-before-rising`, `hoover-after-rising`, `dive-ab.png`. |
| 2 | **fixed (partly)** | `8e113a0`: grain follows a front-loaded 17-point curve (top unchanged at 255). Noise held steps [0.3 0.4 1.1 1.9] → [0.6 0.3 1.2 1.5] %, no longer flagged lopsided; the 25–50 % step is still small because the hiss in the energy model only shows near the top. |
| 3 | **fixed** | `8c1668c`: "Drive zoom (task 2724, live since 0.8.1)"; the superseded "warms rows" bullet points to it. |
| 4 | deferred | Reordering the manual (presets up, history under one heading) not done. |
| 5 | **proposed** | Side branch `task/2744-hoover-mentasm-default` (`077823f`). A/B: `work/2744/ab/hoover-default-A-current.wav` / `-B-mentasm.wav`. |
| 6 | deferred | Pad level: no side branch made. |
| 7 | left as is | Stack taper is by design (doc note kept). |
| 8 | — | SDK item. |
| M1 | deferred | Morph/Stack 2-frame latency unchanged. |
| M2 | deferred | Reduced-motion idle frame unchanged. |
