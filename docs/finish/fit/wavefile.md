# Wavefile (`wavefile`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/wavefile/`.

**Verdict.** Wavefile plays and draws exactly what Wavestack does, from a file loaded on the
device (shared `screen.h`/`voice.h`, byte-identical by test). Every finding in
[wavestack.md](wavestack.md) about the LFO alternates, Unison's screen, the following sub's blue
and header units applies here too. What is Wavefile's own falls short of the bar. The blue
first knob, Mode, does nothing you hear or see on a new track (Warp defaults to 0). Two of its
header values are cut (`asy`, `quan`). Its presets are named after Wavestack's factory tables,
which a loaded file doesn't have. It has no thumbnail and no manual of its own. Fix the dead first
knob first.

The host screen tools can't run a sample machine directly. The evidence comes from
`tools/wavefile/review.py`, which feeds a table prepared by the real machine (`tools/wavestack/test_table.py`:
256 × 2048 → 64 frames, SNR 77.6 dB) to Wavefile's own `render_sample` and `display`
(`review/audit/`, `review/ready/`). The no-table and failed states come from the same tool
(`state-none-sheet.png`, `state-failed-sheet.png`). Levels and audio steps depend on that table.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S1 | T3 | Default | On a new track (and the Init preset) Warp is 0, and 0 is the plain table in every mode (`warp.h:22-25`). Turning **Mode**, the blue first knob, changes only the header and the corner word: no sound, no picture. The audit had to borrow Sync Lead to hear Mode at all. | `review/audit/audit.md` ("audio `mode`: silent at the defaults; measured with preset Sync Lead"); `definition.json:41` | Side branch: Warp default 0.25 (and Init's warp 0.25). Mode then audibly and visibly changes the warp from the first turn. Saved projects keep their values. Alternative: leave Warp 0 and, while Mode is turned, ghost the warp at 50 % over the stack. |
| 2 | S2 | T2 | Header truth | Mode's header shows `asy` and `quan`. The definition labels, builder and manual say `asym` and `quant`. `fit()` cuts values over 54.0 px: "asym" is 54.2 px, "quant" 58.2. | `review/audit/audit.md` §2 mode rows 55 %/75 %; `table.h:31-32`; `screen.h:214-223` | Rename both the enum labels (`definition.json`) and `kModeLabels` to words that fit, e.g. `skew` (52.9 px) and `step` (44.2 px). Enum positions are unchanged. Update `wavestack.md:254`. Before/after: `headers.py wavefile` and the audit §2 mode rows match. |
| 3 | S2 | T2 | Builder thumbnail | No `machines/wavefile/preview.svg`. The builder only adds a thumbnail when the file exists (`browser_kit.py:155-157`), so Wavefile is listed with no picture. It is the only xyboy instrument without one. | `ls machines/*/preview.svg` | Add a `preview.svg` that is a real frame of the hero: the shared screen with a loaded table, e.g. from `review.py` with a factory table exported as WAV, or Wavestack's regenerated thumbnail (fit/wavestack.md #1) with the file name in the corner. Check it with a Chrome render. |
| 4 | S2 | T2 | Manual | There is no `docs/machines/wavefile.md`. The user's facts live in `wavestack.md` §"Wavefile: load a table on the device" (`:241-268`), which never lists Wavefile's 16 presets ("Bend Pad", "Formant Vox", … appear in no doc), and has no knob table with Mode's range or what each mode sounds and looks like. `docs/opxy-fit.md` lists Wavestack only. | `grep -rn "Bend Pad" docs` (no hits); `wavestack.md:241-301` | Write a short `docs/machines/wavefile.md`: load steps; an 8-row knob table (Mode = the 10 warps with a one-line "what you hear" each, linking the Warp modes table); presets; states (NO TABLE / LOADING / NOT A TABLE); limits. Link the shared screen and sound sections in `wavestack.md` rather than copying them. Keep conversion/verification history in `wavestack.md`. |
| 5 | S2 | T2 | Builder text / manual | `machine.json` says "Same flipbook". The manual (`wavestack.md:250`) says "It shows the same flipbook … initially flat". The screen is the 3D stack. | `machine.json:5`; `review/audit/sweep-held-preview.png` | E.g. "Load your own Serum/Vital/WaveEdit/Surge wavetable from the OP-XY with Shift + Sample, in 3D: warp, unison, filter LFO and sub." Fix the manual line. |
| 6 | S2 | T3 | Presets | All 16 Wavestack presets were carried over with table names that promise content a loaded file may not have. "Formant Vox", "FM Growl", "Glass", "Mirror Sweep" and "Folded" are Wavestack factory tables; here they are just a warp mode on *your* file. "Glass" is `asym` (header `asy`). That is 16 against the bar's 4–8, in history order. | `definition.json` presets; `review/audit/audit.md` §5 | Side branch: 6–8 presets named for what they do to any table: Init, Super, Sync, Formant, Fold, Wah, Pluck, Sub. Generic → extreme. |
| 7 | S3 | T3 | Preset levels | With the test table the spread is 10.5 dB (Sub Saw −16.5 … Swell −27.0; mean −23.0). Sub Saw (+6.5), Folded (+4.1), Pump Pad (+3.8) and Swell (−4.0) fall outside ±3 dB. The sub presets jump most because the sub's level is fixed while the table's varies with the file. | `review/audit/audit.md` §5 | Hand to `sound/wavefile.md`/`sound/wavestack.md` (#2737). The table-independent part is the sub: consider a sub level relative to the table's measured fundamental (T3). |
| 8 | S3 | T2 | Taper | Warp in `sync` (the default mode) ends in a cliff: 18.4 dB on the last 6 % (94–100 %), against 1.8–6.9 dB elsewhere. The ratio reaches its integer end (×8, `warp.h:39`) there. | `review/audit/audit.md` §3 warp | Check against Wavestack's sync table in the sound lane. If confirmed, cap the sync ratio just short of 8, or ease its last segment. Before/after: last audit step ≤ 2× the median. |
| 9 | S3 | T2 | Screen truth | With no table (voices silent) the flat line still lifts and springs on every note. The sheet shows it raised at t = 0.28 s held. Unison changes the header to `x3` over silence. | `state-none-sheet.png` frames 1–2; `display.cpp:40-58` | When `sample.status != sample_ready`, pass `held_notes = 0` / skip the strike so the empty state holds still. Before/after: the `--state none` sheet is identical across the note. |
| 10 | S3 | T3 | Empty state | NO TABLE draws one flat 64-sample line and a dotted strip: Position, Warp and Unison have no visible effect until a file loads. Legible, but the hero is absent where a first-time user lands. | `state-none-sheet.png`, `state-failed-sheet.png` | Side branch: a faint ghost stack (e.g. a sine → saw demo, drawn grey and never played) under "SHIFT+SAMPLE LOADS ONE", so the screen teaches the idea before a file is chosen. |
| 11 | S3 | — | Inherited | Same as Wavestack: following-sub beads blue at rest, Warp/Start headers without %, `lp+`/`pmp`/`1x+`, Unison weak on screen (here 0.1–0.7 %), Depth default centre, Rate default `.55hz`. | `fit/wavestack.md` #3, #6, #7, #8, #11, #13 | Land once in `screen.h`/defaults for both. The shared headers are test-enforced identical; mirror the definition defaults. |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Mode | enum, 10 warps (`table.h:24-28`, `floor(k·10/32768)`) | bend sync form pwm mirr **asy** flip **quan** fm fold | Equal buckets. With Sync Lead: 4.4–10.8 dB per change; silent at default Warp (#1) | 0.15 (`sync`, bucket centre) | Replaces Wavestack's Table (a file carries no warp). Abbreviations `form`, `mirr` are readable; the cut ones are not (#2) |
| 2 | Position | linear 0–1 over the file's frames (≤ 64) | `1` `17` `33` `48` `64` | Table content (the test table's last frames jump 15.7 dB) | 50 % → `33` | One-based frame, as Wavestack |
| 3 | Warp | linear 0–1 | `0` `25` `50` `75` `100` (= mapping) | Live throughout; sync cliff at the top (#8) | 0 | Default makes Mode dead (#1) |
| 4 | Unison | linear 0–1 | `x1`…`x4` | Even, 0.8–1.4 dB | 0 | Screen 0.1–0.7 % (#11) |
| 1 alt | LFO | enum, 9 | off sub sub2 lp+ loop pmp 1x+ env once | As Wavestack | off | |
| 2 alt | Rate | exponential 0.05–20 Hz | `.05hz` … `20hz` (= mapping) | As Wavestack | `.55hz` | |
| 3 alt | Depth | linear −1…+1 | `-100` … `+100` | As Wavestack | 0 (bypass) | |
| 4 alt | Start | linear 0–1 | `0` … `100` | As Wavestack | 0 | |

Voice and header read Mode with the same bucket math as the definition. The #2662 audit
(`docs/screens/audit/wavefile.md`) checked every one of the 32,768 words. The engine/page
(47/95) and parameter order are permanent.

## Presets
| Preset | Headers (test table) | RMS dB | Promise vs delivery |
|---|---|---|---|
| Init | sync · 33 · 0 · x1 | −22.2 | Plain table; Mode inert (#1) |
| Super | sync · 33 · 0 · x4 | −23.6 | Lands |
| Sync Lead | sync · 36 · 40 · x2 | −23.8 | Lands (sync) |
| Bend Pad | bend · 23 · 25 · x3 | −23.7 | Lands |
| Formant Vox | form · 20 · 35 · x2 | −25.5 | "Vox" only on a vocal table |
| Mirror Sweep | mirr · 33 · 10 · x3 | −23.5 | No sweep (static) |
| Crush | quan · 20 · 55 · x1 | −21.7 | Lands |
| FM Growl | fm · 39 · 45 · x2 | −25.7 | "Growl" depends on the table |
| Glass | asy · 33 · 25 · x2 | −23.3 | Table-name preset; `asym` warp |
| Folded | fold · 26 · 30 · x1 | −18.9 | Lands |
| Wah Pad | sync · 23 · 0 · x3 · loop | −23.3 | Lands (motion 5.01) |
| Pluck | sync · 33 · 20 · x1 · once | −25.8 | Lands (motion 11.15) |
| Swell | sync · 26 · 0 · x4 · once | −27.0 | Lands; quietest |
| Sub Saw | sync · 33 · 0 · x3 · sub | −16.5 | "Saw" only on a saw table; loudest |
| Sub Pluck | sync · 33 · 20 · x1 · env | −24.6 | Lands |
| Pump Pad | sync · 23 · 0 · x3 · pmp | −19.2 | Lands |

Coverage spans every warp mode except pwm/flip, and every filter and sub flavour. The names and the
count are the problem (#6). Sheet: `review/audit/presets.png`.

## Screen
Shared `screen.h`; the rules 1–9 review in [wavestack.md](wavestack.md#screen) holds
(`review/audit/sweep-held-preview.png`). Wavefile's own differences:
- The corner names the file (basename, up to 23 characters, `display.cpp:19-23`) and its warp. A
  64-frame file shows 12 slices and 16 strip frames; Mode sweeps look strong (3.0–4.6 % per step).
- States: NO TABLE / LOADING / NOT A TABLE / NO ROOM are honest and readable. They teach nothing
  about the machine (#10), and the empty line still reacts to notes (#9).
- Display cost: the review run matched the native frames to the host. The 2662 doc records a
  193,513-cycle stress worst (2.9 %).

## Motion (bin/motion-audit)
`bin/motion-audit wavefile` on `c9a5d9a`; strip of the note gesture: `motion/wavefile/gesture.png`; all numbers: `motion/wavefile/motion.json` (under the evidence root).

As Wavestack (shared `screen.h`).

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 0) | 0–1 |
| Knob → visible, note held (frames) | Mode 0, Position 0, Warp 0, Unison 0 | 0–1 |
| Gesture settle / overshoot | 233 ms / 18 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 0.0 / 0.0 / 0.0 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 0.0; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 89,461 / 35,029 | — |
| Stock raster + display, held median / worst | 9.28 M / 10.43 M (max@0.20s) (176 circles modeled; paths only 3.40 M / 4.55 M) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 30 / 30 fps | 60.06 |
| Mirror COMPLETE fps | 60.06 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S2 | T2 | Same strip as Wavestack: 176 dots, held median 9.28 M with circles modeled (30 fps), 3.40 M paths only. S1 if the device confirms. | raster row | Same fix as Wavestack (shared `screen.h`): park unused dots, fill only. |
| M2 | S3 | T3 | A held note is a still picture after its 233 ms attack. | held row | As Wavestack. |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder listing and thumbnail
The name "Wavefile" reads well beside "Wavestack" and says what it is. The description has the
stale "flipbook" (#5). There is no thumbnail (#3), so in the builder it is the one xyboy
instrument without a picture.

## Manual
Missing (#4). A player who opens the builder's Wavefile entry has no page. They find the load
steps halfway down `wavestack.md`, with no Mode table and no Wavefile presets, and four facts
from it are wrong on the device: "flipbook" (`:250`), `asym`/`quant` (`:254`, the device shows
`asy`/`quan`), and the Depth header with % (`:170`). Write the short page described in #4;
keep `wavestack.md` the home of the shared screen, sound, format and verification.

## Status after lane L1 (#2741)

| # | Status | Commit / note |
| --- | --- | --- |
| 1 | **proposed** | `task/2741-wavefile-warp-home` (Warp 0.25, Init's Warp 0.25), A/B `ab/proposals/wavefile-warp-home/` |
| 2 | **fixed** | `c5a9269` Mode labels `skew` and `step` (definition + header) |
| 3 | **fixed** | `cd410c5` new `preview.svg` (a real frame of the shared screen with a loaded table) |
| 4 | **fixed** | `57ba055` new `docs/machines/wavefile.md` |
| 5 | **fixed** | `472cd91` description; manual line fixed |
| 6, 7 | **deferred** | preset rename/trim and levels: Will's call |
| 8 | **deferred** | sync cliff at the top of Warp: a taper change |
| 9 | **fixed** | `918ec81` the empty state holds still through notes |
| 10 | **deferred** | ghost stack in the empty state: design change |
| 11 | as wavestack | #6/#7 fixed through the shared screen; #3/#13 proposed |
| corner | **fixed** | `c5a9269` the corner names them SKEW and STEP too |
