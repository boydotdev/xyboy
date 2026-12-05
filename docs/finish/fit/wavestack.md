# Wavestack (`wavestack`): fit punch list
Audited on xyboy `task/2733` `c9a5d9a` (Build 8.5) by #2738. Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2738/wavestack/`.

**Verdict.** The sound side is close to the TE bar. The controls are four real words, headers
fit (widest 52.0 px) and tell the truth in real units (frame number, copies, Hz), and the 3D
stack is an honest hero drawn from the voice's own code. The listing is not there yet. The
builder thumbnail is still the Round 3 flipbook, `machine.json` and the manual still say
"flipbook", and the manual buries the knob reference under history. Fix the thumbnail and the
listing text first. Next, the out-of-the-box filter LFO: Depth defaults to centre, so all six
filter choices do nothing until you also turn Depth.

## Punch list
| # | Sev | Tier | Area | Finding | Evidence | Fix |
|---|---|---|---|---|---|---|
| 1 | S2 | T2 | Builder thumbnail | `preview.svg` is the Round 3 flipbook: one big cycle with stems and fanned copies. The device screen has been the Round 4 3D stack since #2670. The file was last touched in `eafdd6f` ("a flipbook screen"). Beside Hoover/Viper/Reese it shows a screen the machine no longer has. | `thumbs-row.png` (first tile), `thumb-wavestack.png`; `git log -- machines/wavestack/preview.svg` | Regenerate with `tools/wavestack/screen.py --thumbnail` from today's `screen.h` (a held Init Saw frame, or Wah Pad mid-sweep so the blue lid shows). Before/after: Chrome render of `preview.svg` next to the same frame from `screens.py frames`. |
| 2 | S2 | T2 | Builder text | `machine.json` says "Serum-format wavetables as a flipbook: …" and reads as a feature list. The screen is no longer a flipbook. | `machine.json:5`; `docs/opxy-fit.md:73` already says "shown in 3D" | One line in the machine's voice, e.g. "Your own Serum tables on the OP-XY, in 3D: scan, warp, unison, a filter LFO and a sub." |
| 3 | S2 | T3 | Default | Depth defaults to 50 % (centre = filter bypass, `lfo.h:78-80`). Choosing loop / once / pump / env on a new track changes nothing you hear. The hero barely changes either (lid grey "AT REST"). Audit: pump = once+ = env identical, 0.0 dB steps; LFO-alt screen steps 0.1–0.2 % across loop+…env. | `audit/audit.md` §1, §3 mode, §4 mode; `audit/sweep-held.png` row 5; `mode-pmp-held.png` | Side branch: Depth default 0.75 (+50 %, closing) so the first LFO choice is a wah you hear. Off stays bypassed, so no new track changes until the LFO is chosen. Leave preset values alone. |
| 4 | S2 | T2 | Manual | The intro (`wavestack.md:3-5`), the file table (`:486`) and the Wavefile steps (`:250`) still describe "a flipbook: the one cycle you hear, drawn big". The Depth row says header `-100%`…`+100%`, but the device drops the % (`screen.h:650`, `audit.md` §2: `-100`, `+50`). | `docs/machines/wavestack.md:4,170,250,486` | Rewrite the intro as the 3D stack. Fix the Depth header to `-100`…`+100`. Replace "flipbook" in all three places. |
| 5 | S2 | T2 | Manual | You can't learn the machine from the top of the page. Each knob is split over three tables (Knobs `:9-14`, Filter LFO `:23-28`, The screen `:162-171`). History sits in between: the #2635 request, "Why these choices", the Build 2 bucket table, round-3 mapping fixes, storage verification, "Stuck on LOADING". Presets are listed in three places (`:30`, `:93`, `:145`). There is no "finish it on the track" section (only a recipes link, `:107`). | `docs/machines/wavestack.md` structure | One "what each knob does" table, 8 rows: range, header unit, what you hear, what you see. Then one presets table in definition order, then "Finish it on the track" (from `recipes.md#wavestack`). Everything else goes under a single History heading. |
| 6 | S3 | T2 | Screen colour | A following sub (pump/env) paints its beads blue (`screen.h:487-488`) even when Depth is centre and nothing moves. The lid in the same state is grey (`:481`, `filtering ? kBlue : kGuide`). Blue is meant to mean "the filter LFO is sweeping". | `mode-pmp-held.png` (blue beads under "AT REST"); `screen.h:481,488` | Use `sub == sub_follow && filtering ? kBlue : kSub`. Before/after: the pmp/env cells of the LFO sweep row turn grey. Rebaseline only those display cases. |
| 7 | S3 | T2 | Header units | Warp and Start show `0`…`100` with no unit. Hoover and other machines show `62%`. `100%` measures 51.1 px and fits the 54 px slot, so the % was dropped needlessly. (Depth's `+100%`, 63 px, rightly has none.) | `screen.h:652,657`; `audit/audit.md` §2; width table `screen.h:213` | Append `%` to the Warp and Start headers. Confirm with `tools/screens/headers.py wavestack` (≤ 54 px). Rebaseline the header cases. |
| 8 | S3 | T3 | Screen | Unison is the weakest main knob on screen: held steps 0.4 / 1.2 / 1.3 / 1.1 %, against Position 1.9–2.3 % and Warp 2.0–4.1 %. x2 at 25 % is a second line 0.6 px under the first, which is hard to see at arm's length. | `audit/audit.md` §4; `unison-x2-x3-held.png` | Side branch: scale the return line's drift excursion or stroke with copies, e.g. the sum line 2 px lower per copy. Sheet: unison row steps ≥ 1.5 %. |
| 9 | S3 | T3 | Presets | There are 16 presets against the bar's 4–8. They are ordered in the history they were added (tables, then filter LFO, then sub), not generic → extreme. Names are in mixed voices ("Init Saw", "Harmonic Sweep", "Bit Crush", "Pluck"). **Sync Lead** sits on Shapes, whose warp is *pwm*, so it is not a sync sound (corner "WARP PWM"). **Harmonic Sweep** does not sweep: Position is static, LFO off, and the motion comes only from unison (2.22). | `definition.json` presets; `audit/audit.md` §5; `audit/presets.png` | Side branch: keep 8, one per table plus the best filter/sub ones, renamed in one voice, ordered Init → Folded/Growl. Fix Sync Lead → "PWM Lead". Give the "Sweep" preset an LFO loop. Preset names are not saved in projects. |
| 10 | S3 | T3 | Preset levels | The RMS spread is 9.3 dB (Folded −12.6 … Vox Lead −21.9; mean −15.6). Vox Lead (−6.3) and Harmonic Sweep (−4.2) fall outside ±3 dB. | `audit/audit.md` §5 | Hand to `sound/wavestack.md` (#2737). If confirmed, retune those presets' Warp/Position, or the factory table normalisation, on a side branch. |
| 11 | S3 | T3 | Header words | The LFO header uses `lp+`, `pmp`, `1x+` (`screen.h:270`), while the definition, builder and manual say loop+, pump, once+ (#2700 cut them to fit). Musicians wouldn't say "1x+" or "pmp" (bar 1). Factory table labels `Anlg`, `Grwl`, `Glas`, `Swp` are abbreviations too. `Anlg` names a table the corner calls "Shapes". | `audit/audit.md` §2 mode; `docs/machines/wavestack.md:133-140` | Side branch: pick words that fit and use them in both definition and header, e.g. `duck` (50.3 px) for pump, `lfo+` (35.6) for loop+. Name Shapes to match its label. Measure each with `headers.py`. |
| 12 | S3 | T3 | Taper | On the default table (Shapes, 12 frames) Position spends its second half on square → narrow pulse: audio steps 0.5–2.2 dB, against 2.3–8.7 dB in the first half. | `audit/audit.md` §3 position | Side branch: regenerate Shapes in `tools/wavestack/factory.py` with fewer pulse-narrowing frames. A table change also moves saved sounds on that table, so Will decides. |
| 13 | S3 | T3 | Default | Rate defaults to 0.4 = 0.55 Hz (header `.55hz`), which is not a home position. 0.5 = 1.0 Hz. | `definition.json:74`; `audit/audit.md` §2 rate | Side branch: default 0.5 (`1.0hz`). |
| 14 | S3 | — | Builder | The builder shows Table as `50.0` (no table name) and Rate as a percent. Its CPU line says "2,500 instructions/voice block (host timed)" (`browser_kit.py:145`), against ISS 10.5k–15.1k mean per voice block (`wavestack.md:97-99`). | `audit/audit.md` §2; SDK `tooling/browser_kit.py:145` | SDK items, for `core.md`. |

## Controls
| Pos | Control | Mapping (definition) | Header (sample values) | Taper | Default | Notes |
|---|---|---|---|---|---|---|
| 1 | Table | linear 0–1, 16 slots (`bank.h:83-88`), wraps past the last table | `Anlg` `Bits` `Anlg` `Swp` `Fold` at 0/25/50/75/100 % | Step 2.5–20.6 dB. With no user tables the second half repeats the first ("dead zone 50-56%" = the wrap) | 0.03125 (slot 0 centre, Shapes) | Header = table label (a deliberate semantic unit, Build 3 disposition). Builder shows a percent |
| 2 | Position | linear 0–1 over frames | `1` `4` `7` `9` `12` (one-based frame, rounded) | Table content: see #12 | 50 % → `7` | Header is a real unit; the screen moves the bright slice back through the stack |
| 3 | Warp | linear 0–1, mode per table | `0` `25` `50` `75` `100` (= mapping) | Steps 1.3–7.2 dB on Shapes/pwm, live end to end. RMS −13.6 → −27.2 dB at full, as pwm squeezes the cycle into 5 % | 0 (plain table) | 0 is always the plain table: a true home |
| 4 | Unison | linear 0–1: copies 2–4 fade over thirds, 5→22 cents | `x1` `x2` `x3` `x4` `x4` | Even: 1.0–1.9 dB a step | 0 (`x1`) | Screen weak (#8) |
| 1 alt | LFO | enum, 9 choices | off sub sub2 lp+ loop pmp 1x+ env once | Equal buckets; filter choices silent at default Depth (#3) | off | Mixes sub and filter under the label "LFO" (permanent; documented) |
| 2 alt | Rate | exponential 0.05–20 Hz | `.05hz` `.22hz` `1.0hz` `4.5hz` `20hz` (= mapping) | Monotonic. A 1 s window can't separate slow rates (0.3–0.7 dB steps in the first quarter) | 0.4 → `.55hz` (#13) | In *once* it sets sweep length; the header stays in Hz, the corner shows ms/s |
| 3 alt | Depth | linear −1…+1, ±2 % dead centre | `-100` `-50` `0` `+50` `+100` | V-shaped around centre (2.4 → 0.8 → 3.9 dB): right for a bipolar knob | 0 (bypass) (#3) | No % (does not fit) |
| 4 alt | Start | linear 0–1 phase | `0` `25` `50` `75` `100` | Loop phase wraps, so 0 and 100 look and sound alike (screen 0.0 % span), truthfully | 0 | |

Every continuous header equals its mapped value. The Table, Position, Unison and LFO-word
"disagreements" in `audit.md` §2 are deliberate units. The alternates are not under the knobs they
deepen (LFO under Table, Start under Unison). That order is permanent; the manual has to carry it.

## Presets
| Preset | Headers | RMS dB | Promise vs delivery |
|---|---|---|---|
| Init Saw | Anlg · 7 · 0 · x1 | −13.6 | Shapes at frame 6–7 (saw region): lands |
| Super Saw | Anlg · 7 · 0 · x4 | −13.7 | Lands (motion 4.23) |
| Sync Lead | Anlg · 7 · 40 · x2 | −18.2 | **Not sync**: Shapes warps by pwm |
| PWM Pad | Pwm · 9 · 25 · x3 | −14.3 | Static pulse width; the movement is unison only |
| Vox Lead | Vox · 7 · 35 · x2 | −21.9 | Lands; −6.3 dB under the mean |
| Harmonic Sweep | Swp · 13 · 10 · x3 | −19.8 | **No sweep** (static Position, LFO off) |
| Bit Crush | Bits · 5 · 55 · x1 | −14.6 | Lands |
| Growl Bass | Grwl · 15 · 45 · x2 | −15.7 | Lands |
| Glass Bells | Glas · 9 · 25 · x2 | −16.3 | Named "Bells", but the amp sustains while held (`machine.json` presetDefaults sustain 32767) |
| Folded | Fold · 7 · 30 · x1 | −12.6 | Lands; loudest |
| Wah Pad | Pwm · 9 · 0 · x3 · loop | −13.9 | Lands (motion 3.74) |
| Pluck | Anlg · 7 · 20 · x1 · once | −15.4 | Lands (filter pluck) |
| Swell | Pwm · 10 · 0 · x4 · once | −13.7 | Lands |
| Sub Saw | Anlg · 7 · 0 · x3 · sub | −13.7 | Lands |
| Sub Pluck | Anlg · 7 · 20 · x1 · env | −16.9 | Lands |
| Pump Pad | Pwm · 9 · 0 · x3 · pmp | −14.8 | Lands |

Coverage is good: every factory table, every filter mode and every sub flavour has a preset. Too
many presets, out of order and in mixed voices; see #9 and #10. Sheet: `audit/presets.png`.

## Screen
- **1 One hero:** the 3D stack plus the bright playing slice is one object at about ⅔ of the body.
  Two supporting elements share the rest: the strip/lane, and a 4-line corner caption (14 px name,
  9 px detail). That is one more than the rule allows, and newer screens (Hoover, Viper, Reese)
  carry 0 texts. A T3 option is to drop the corner to the table name only.
- **2 Every knob owns a DoF:** Table (6.1 %/step), Warp (2.0–4.1 %) and Position (1.6–2.3 %) are
  strong. Unison is weak (#8). Rate and Start show only on the lane (0.2–0.3 %) and on the lid, which
  stays still at centre Depth. Every LFO choice is legible only when Depth ≠ 0 (#3). Sweep sheets:
  `audit/sweep-{idle,attack,held}.png`.
- **3 Notes:** a strike lifts the slice 7 px (`screen.h:46`), about 3.5 % of the body: correct
  shape, small amplitude. Timing goes to the motion table.
- **4 Motion craft:** springs driven by `elapsed`, the LFO stepped at the voice's own 2,756.25 Hz,
  settled values snapped exactly (`screen.h:399-402`), and a truthful pose under reduced motion. No per-frame noise.
- **5 Truth:** cycle, warp, unison, filter and sub all come from the voice's headers. The one
  colour slip is #6.
- **6 Flat/bold:** 3.5 px white cycle, 2 px slices in three greys, one blue accent meaning the
  filter LFO. In the family palette.
- **9 Budget:** display worst 114,586 cycles (1.7 % of a frame); 4 × 64 paths, 206 nodes, 4 texts,
  10 palette entries (`audit.md`, Display cost).

## Motion (bin/motion-audit)
`bin/motion-audit wavestack` on `c9a5d9a`; strip of the note gesture: `motion/wavestack/gesture.png`; all numbers: `motion/wavestack/motion.json` (under the evidence root).

Instant on every knob and note, but its dot strip makes it one of the costliest screens to draw if stock circles cost what a polygon does.

| Measure | Value | Target |
| --- | --- | --- |
| Note → visible (frames) | 0 (chord 0, release 0) | 0–1 |
| Knob → visible, note held (frames) | Table 0, Position 0, Warp 0, Unison 0 | 0–1 |
| Gesture settle / overshoot | 283 ms / 25 % | 80–250 ms / 5–20 % |
| Held: moving fps / judder / flicker | 0.0 / 0.0 / 0.0 % | ≥ 55 / — / < 0.2 % |
| Idle moving fps; reduced-motion idle frames | 0.0; 0 | gentle or still; 0 |
| display() peak / held mean (ISS cycles) | 88,910 / 33,595 | — |
| Stock raster + display, held median / worst | 9.67 M / 11.99 M (max@0.30s) (176 circles modeled; paths only 3.78 M / 6.08 M) | < 4.0 M / < 6.66 M |
| Device frame rate implied, held / worst | 30 / 30 fps | 60.06 |
| Mirror COMPLETE fps | 60.06 | ≥ 55 |

| # | Sev | Tier | Finding | Evidence | Fix |
|---|---|---|---|---|---|
| M1 | S2 | T2 | The strip's 176 dots (2.4 px circles with a 0.5 px stroke) are most of the modeled draw: held median 9.67 M with them (30 fps), 3.78 M paths only. Unused dots are stacked on earlier ones (`screen.h:574-575`), so they are drawn twice at the same place. S1 if the device confirms the modeled circle cost. | raster row; `screen.h:33`, `:574` | Park unused dots off-screen instead of stacking them (pixel-identical), and drop the 0.5 px stroke (fill only). After: held < 4.0 M with circles modeled. Device check: knob-turn smoothness on Wavestack next to Hoover. |
| M2 | S3 | T2 | Table settles 38 frames (630 ms) after a knob step: the riffle is slower than the 80–250 ms bar for a knob. | knob settle row | Shorten the riffle to ≤ 250 ms (keep the ease). |
| M3 | S3 | T3 | A held note is a still picture (0 moving frames/s after the 283 ms attack). Rule 3 asks held notes to sustain a living state. | held row | Side branch: a gentle held-state motion (e.g. the lit slice breathing with the voice level). |

`M` items come from the motion audit and rank with the punch list above by severity.

## Builder listing and thumbnail
Name "Wavestack" is good. The description is stale and reads as a feature list (#2). The
thumbnail shows the old flipbook screen (#1, `thumbs-row.png`: Wavestack, Hoover, Reese, Viper,
Rupture). In Chrome its corner text falls back to a serif face; the regenerated SVG should name
UniversNextPro with a sans-serif fallback. Thumbnail rendered with headless Chrome. ImageMagick's
MSVG drops these paths.

## Manual
`docs/machines/wavestack.md` covers every fact a player needs, but scattered, and two facts are
stale (#4). To learn every knob from it you need:
- one 8-row knob table: range, header unit (Table = 5-letter label, Position = frame number,
  Warp/Start 0–100, Unison x1–x4, Rate Hz, Depth signed), what you hear, what you see;
- the alternates' pairing stated plainly (press encoder 1 → LFO, …);
- one presets table in builder order;
- "Finish it on the track" (M2 envelope, M3 filter, M4 → Position, Width);
- history (#2635/#2660/#2662/#2671 sections, Build 2 bucket table) moved below a History heading.
Wavefile's reference currently lives here too; see `docs/finish/fit/wavefile.md`.

## Status after lane L1 (#2741)

xyboy `task/2741` (screen work from `task/2741-screen`, docs from `task/2741-docs`). Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2741/{screen,docs}/`.

| # | Status | Commit / note |
| --- | --- | --- |
| 1 | **fixed** | `cd410c5` thumbnail regenerated from today's 3D screen (Init Saw held) |
| 2 | **fixed** | `472cd91` one-line description, no "flipbook" |
| 3 | **proposed** | `task/2741-wavestack-lfo-home` (Depth 0.75, Rate 1.0 Hz), A/B `ab/proposals/wavestack-lfo-home/` |
| 4, 5 | **fixed** | `57ba055` manual restructured: knob table, presets, Finish it on the track, History |
| 6 | **fixed** | `3cf244f` following-sub beads blue only while filtering |
| 7 | **fixed** | `59309f9` Warp and Start headers in % (widest 52.0 px, headers.py) |
| 8, 9, 10, 11, 12 | **deferred** | Taste/preset rewrites for Will (#2747/#2748): Unison on screen, preset set/order/names (Sync Lead → PWM Lead), levels, `lfo+`/`duck` words, Shapes taper |
| 13 | **proposed** | in `task/2741-wavestack-lfo-home` |
| 14 | SDK | builder table name / CPU line: `core.md` |
| M1 | **partly fixed** | `3126be6`, `65ea1df` fill-only dots and beads, unused dots parked: held raster 9.67M → 5.98M (60 fps held; worst frame 8.34M still 30 fps). Under 4M needs fewer strip dots, a design change |
| M2 | **fixed** | `0505de1` Table riffle settles in 13 frames (was 38) |
| M3 | **deferred** | held-state motion is a design change |
| gesture | open | 283 ms / 25 % overshoot unchanged on Wavestack (Wavefile 233 ms / 18 %) |
