# Fit and finish: the rubric (task 2736 graph)

Will (#2736): "Deep fit and finish review for all plugins. Teenage engineering quality. Deep perf
spike. Snappy animations, deep sound, quick cpu."

This page is the bar that lanes #2741–#2746 work against and integration (#2747) re-checks. The
sound and CPU audit (#2737) wrote it, along with the per-machine sound punch lists in
[`sound/`](sound/). The fit audit (#2738) owns [`fit/`](fit/): controls, presets, screens and
motion, with its own README.

## The bar: what "TE quality" means for a machine

A TE engine is small, sure and finished. Every position of every knob sounds usable, and nothing
is there by accident. In numbers:

- **Clean signal.** No DC. No clicks when a note starts, retriggers or is stolen, or when its release
  begins. No zipper noise when a knob turns. No audible aliasing up to the top of the keyboard.
  Tails either reach silence or ring on by design. One voice never peaks above the SDK's half scale.
- **Even levels.** Presets inside a machine sit within a few LU of each other. A machine sits near
  the others, so switching engines doesn't jump. A voice is the same level alone as in a chord.
- **Every knob earns its travel.** No stretch of a knob does nothing, unless the screen says why
  (for example, an LFO depth with the LFO off).
- **Quick.** A voice fits the SDK's ~15k-cycle aim where that is reachable, and a busy project of
  our machines fits the audio block with room to spare.
- **Snappy and truthful screens** (fit audit). The screen answers a note or a knob within a frame
  or two, never flickers or stutters on the device raster, and its headers match the mapping.

**Deep sound** means low-end weight and harmonic richness by choice: voicing, tapers and preset
levels. Those are taste. They belong to tier 3 below and Will decides them by ear.

## The three change tiers

| Tier | What | How it lands | Proof |
| --- | --- | --- | --- |
| **1. Bit-exact** | Perf work that changes no sample and no pixel | Merge | `bin/perf-deep --check <ids>` passes: every fingerprint is the same. Report the cycle deltas. |
| **2. Defect fix** | Clicks or pops, zipper, DC, clipping or overs, audible aliasing, hung or denormal tails, level jumps, dead knob travel, headers that disagree with the mapping, flicker or smear, slow note or knob response, raster stutter | Merge, **one commit per fix** | Before/after `bin/sound-audit --machine <id> --compare` (the item moves to FIXED), A/B WAVs (`--wav`) or frames. Rebaseline **only** the perf-deep cases that fix explains, name them in the commit, and run `bin/sound-audit --machine <id> --update`. |
| **3. Character** | "Deep sound" voicing, low-end weight, taper taste, preset rewrites and level-matching, new art directions, and any perf idea that changes sound | Side branch `task/<lane-id>-<machine>-<idea>`. **Never merge.** Will picks in #2748 | A/B WAVs or a sheet, plus a one-line description of what changes |

Permanent: machine IDs, engine and page numbers, parameter indices and meanings, so saved projects
still load. Do not redesign a screen Will picked from studies (Viper Shard storm, Rupture
Seismograph, Hoover's map and zoom, 808lab Transfer, Reese's static sum line). Polish only their
motion and truth.

## Tools

All tools run from a xyboy task worktree with `OPEN_XY_SDK` set to an open-xy worktree of
`task/2687` or later (the lanes use #2739's). Put work output on the external drive:
`--out /Volumes/2TB_WD/OPXY-SDK/private/work/<id>/...`, `PERFDEEP_WORK=/Volumes/2TB_WD/OPXY-SDK/private/work/<id>/perfdeep`,
`TMPDIR` likewise.

| Tool | What it proves | Lane command |
| --- | --- | --- |
| `bin/perf-deep` ([doc](../perf-deep.md)) | ISS cycles for every hot path; sha256 fingerprints of every case's audio and frames | `bin/perf-deep --check <ids>`; scenes: `bin/perf-deep --check scene` |
| `bin/sound-audit` (#2737, `tools/finish/sound/`) | Loudness, peak, DC, clicks, zipper, dead travel, aliasing, tails, headroom, preset spread, rendered on the same ISS build as perf-deep, so the audio is the device's integer output. Deterministic | `bin/sound-audit --machine <ids> --compare`; WAVs: add `--wav --out DIR` |
| `bin/motion-audit` (#2738) | Note and knob to first visible response, settle, flicker, raster cost, mirror rate | see [fit/README.md](fit/README.md) |
| `tools/<id>/renderer-stress.py`, `tools/screens/stock-paths.py`, `tools/screens/headers.py` | Stock raster limits (128 blocks/joins, 6.66M-cycle frame) and 54 px header fit | as in [screens/tools.md](../screens/tools.md) |

### bin/sound-audit: what it renders and measures

Per machine, on the native ISS build: **defaults, every preset and all-max** (one voice at C3 for
1 s, extended to 4 s while it decays), **every control at each end** with the others at default
(every option of an enum) plus all-zero, a **note range** C0, C1 … C7, G#7, **poly** (up to 8
voices of a spread chord), a **transient script** (note-on, retrigger at block 64, steal to G3 at
128, release modelled at 176) and a **256-block sweep** of every continuous control. Effects take
the perf-deep program material at full send, with the stock mixer's Dry law
(`wet + Dry × source`) applied, followed by silence for the tail.

| Measure | Definition | Bar |
| --- | --- | --- |
| Loudness | K-weighted (BS.1770 filters re-derived for 44.1 kHz), gated integrated LUFS; and the loudest 400 ms ("momentary"), used for presets because it is fair to one-shots | — |
| Peak | Sample peak of one voice vs the declared `outputPeakQ31` (half scale) | never over |
| Crest, DC | Peak − RMS; mean of the steady second | DC ≤ −60 dBFS |
| Click | At note-on, retrigger, steal, and release (modelled as the fastest musical amp release, 2 ms exponential): the step left in the second difference at the event, minus the sharpest the sound makes elsewhere, in dB re the sound's RMS. Continuous punchy attacks score nothing; a sub sine reset at its peak is about +3 dB | ≤ −30 dB re RMS |
| Zipper | Mean d2² on 64-frame block edges over block interiors during a sweep, minus the same at rest | ≤ +3 dB |
| Dead travel | Fresh notes at knob 0, 0.1 … 1: the longest run where neither level nor brightness moves 0.2 dB. Retried with the other controls at max, to separate "dead" from "needs another control" | ≤ 34 % (if more, the screen must say why) |
| Aliasing | The note at C6 and C7, and again 50 cents higher. A spectral line (≤ 16 kHz, 15 dB over its neighbourhood) that neither moves in proportion to pitch nor stays fixed has folded at Nyquist. Reported in dB re the strongest line. Harmonic **and** designed inharmonic partials (ring, comb, detune) track pitch, so they are not counted | ≤ −45 dB on defaults and presets |
| Tail | ends (digital zero) / quiet (< −90 dBFS) / decaying (still falling ≥ 3 dB/s) / settles (holds above −60, by design) / **limit-cycle** / **stuck-dc** | no limit-cycle or stuck-dc |
| Poly | Voice 0 in the chord vs the same note alone (level jump; bit-identical = independent voices). Raw sum peak of the chord | jump 0 dB; sum ≤ hottest core +3 dB |
| Preset spread | Loudest 400 ms across defaults and presets; machine median vs the core synths' median (−20.6 LUFS) | ≤ 6 LU inside a machine; ±4 LU vs core (tier 3) |

**Limits.** The OS amp envelope, filter, velocity and mixer are not in the render: the audit hears
the oscillator stream that the OS then shapes (a note-on step is hidden by any attack above zero;
note-off is a model). It does not measure stereo width. Controls whose effect is slow
(LFO rate, Drift, Smear) or not level/brightness (formant position, lookahead, stereo link) can read
as dead travel, so check those by ear. A preset whose pitch moves within the note (Hoover's
Rising/Dive) can read as aliasing. Patchboy's voice is an audition only, so its aliasing is not
measured. The effects' program is a hot full-send mix. OTT's default 256× sensitivity assumes quiet
sends, so its default gain reads low. These numbers are not device CPU or a listening test. Will
judges sound on the device.

## Targets

### CPU (ISS ideal-memory cycles; `bin/perf-deep all`, 2026-10-28, live Build 8.5 tree)

Voice = one voice, one 64-frame block (worst case in the corpus); 8-voice block = all voices of a
track; display = one frame of the machine's screen callback on the GUI chip (frame budget 6.66 M).
SDK aim: ≤ 15k per voice, drop risk above 24k; effects ≤ 30k per block.

| Machine | Lane | Voice peak now | **Target** | 8-voice block now | Display peak now | **Display target** | Top three audio hotspots (cycles/call, share) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| hoover | L4 #2744 | 25,635 | **≤ 16,000** | 200,578 | 32,613 | hold | `layer_block<true>` 8,943 (39%), `dirt::process` 5,933 (26%), `ensemble_block` 5,308 (23%) |
| reese | L4 #2744 | 23,827 | **≤ 16,000** | 188,591 | 45,843 | hold | `dirt::process` 6,425 (28%), `reese::render` 5,580 (24%), `layer_block<-3,0>` 2,013 (9%) |
| spectral (4 voices) | L2 #2742 | 24,664 | **≤ 20,000** | 96,016 | 13,118 | hold | `render_sample` 11,431 (66%), `partial` 5,731 (33%), `__udivsi3` 158 |
| wavestack | L1 #2741 | 20,664 | **≤ 15,000** | 151,704 | 135,134 | **≤ 100,000** | `dispatch` 6,372 (50%), `crossfade` 2,127 (17%), `render_table` 1,712 (13%) |
| wavefile | L1 #2741 | 19,810 | **≤ 15,000** | 150,776 | 115,632 | **≤ 100,000** | `dispatch` 8,672 (55%), `render_sample` 2,665 (17%), `filter_block<false>` 1,803 (11%) |
| viper | L5 #2745 | 15,353 | **≤ 14,000** | 115,107 | 11,624 | hold | `viper::render` 3,119 (26%), `drive_sub` 2,029 (17%), `waves<2>` 1,671 (14%) |
| rupture | L3 #2743 | 14,866 | **≤ 14,000** | 117,724 | 5,963 | hold | `finish` 3,779 (27%), `rupture::render` 3,386 (24%), `comb_pass` 2,943 (21%) |
| lab808 | L5 #2745 | 14,016 | **≤ 12,600** | 112,128 | 115,767 | **≤ 60,000** | `render` 13,791 (one function, 99.5%) |
| maul | L3 #2743 | 13,188 | **hold ≤ 13,200** (the alias fix may not add per-sample cost) | 105,229 | 11,269 | hold | `maul::render` 9,671 (74%), `finish` 3,327 (26%) |
| patchboy (audition) | L6 #2746 | 11,797 | hold ≤ 12,000; router press ≤ 6,020 | 90,913 | 40,049 | **≤ 25,000** | `add_note` 5,248 (93%), `render` 261, `voiced_chord` 109 |
| ott (per block) | L6 #2746 | 19,152 | **≤ 18,500** | — | — | — | `block<false>` 10,742 (56%), `band` 7,822 (41%), `__udivsi3` 310 |
| compactor (per block) | L6 #2746 | 16,232 | hold ≤ 16,500 | — | — | — | `channel<true>` 7,275 (50%), `run<true>` 6,440 (44%), `__udivsi3` 475 |

"Hold" means no regression beyond +2 % (noise from layout). Display targets are the GUI chip's
callback only: the raster cost of what is drawn is the fit audit's (#2738) measure. Sample
preparation: Spectral 65.3 M cycles for a 1.2 s stereo source (163 ms on the file worker) →
**≤ 50 M** (#2690's butterfly); Wavefile 42.3 M for a 256-frame Serum table → hold.

**Full-OS scenes** (`bin/perf-deep --check scene`; whole OS audio block, budget 580,499 cycles):

| Scene | Now (peak) | **Target** |
| --- | ---: | ---: |
| stock-busy (reference; only the perf pack #2740 moves it) | 364,795 (62.8 %) | reference |
| ours-dense | 536,506 (92.4 %) | **≤ 80 %** |
| mixed | 518,640 (89.3 %) | **≤ 80 %** |
| ours-max-8voice | 629,773 (108.5 %) | **≤ 90 %** |
| ours-max-8voice-viper (new in #2737: Viper was in no scene) | 641,230 (110.5 %) | **≤ 92 %** |

Firmware built from today's tree runs every scene 448 cycles slower than the #2688 baseline numbers
(the 8.x SDK services). Every fingerprint is unchanged. The worst scenes are dominated by the two
Hoover and two Reese tracks, so L4's targets carry most of the gap: at 16k, Hoover and Reese
together save up to about 280k cycles in `ours-max-8voice` (16 voices each).

### Parked proposals: who picks them up

| Proposal | What | Picked up by | Tier |
| --- | --- | --- | --- |
| `task/2689-sdk-primitives` (49d988e) | Blackfin builtins/dual-MAC (16×16 multiply, min/max, crossfade) in Wavestack/Wavefile: voice 25,445 → 18,408 then | **K #2739** moves them into public SDK helpers with host fallbacks; **L1 #2741** adopts them; **L5 #2745** uses the 16×16 multiply in 808lab (≈ 14,016 → 12,600) | 1 |
| `task/2690-asm` (3bb25e5 and parents) | Spectral's partial loop (render 24,664 → 22,120) and the preparation butterfly (−24 %) as asm | **K #2739** hosts the kernels as SDK helpers; **L2 #2742** adopts them. Its divide-free display commits are already bit-exact machine code: L2 merges them | 1 |
| `task/2691-maul-alias` (cb0218a) | Crush's drive and fold ease off above C5. Up to C5 is bit-identical; at C6 aliasing falls from −21 to −58 dB (Jawbreaker) | **L3 #2743** as a **tier-2 fix** (audible aliasing; this audit measures −21.8 dB @ 1.19 kHz at C6 on Maul's defaults). It rebaselines only the cases above C5 and puts A/B in #2747's pack. Rupture gets the same treatment (see its list) | 2 |
| OTT 64-frame passes | −3.8 %, bit-exact, but OTT's stack doubles to about 1.9 KB | **L6 #2746**, once **K #2739** states the device's audio stack budget. Without a budget figure, it stays at 32 | 1 |
| Hoover ensemble swept every 8 samples (#2692) | About −10 cycles a sample. It changes sound | **L4 #2744**, side branch `task/2744-hoover-ensemble8` with A/B | 3 |
| Reese display at half the columns (#2692) | −40 % display work, visibly coarser | Dropped: the display isn't a bottleneck, and the screen is a Will pick | — |
| Stock-OS perf pack (#2638 design) | Move the per-block DDR glue into free L2 | **X #2740** (opt-in builder switch) | 1 |

## How a lane proves its list

1. Start: `bin/perf-deep --check <ids>` and `bin/sound-audit --machine <ids> --compare`. Both must be
   clean against the committed baselines (perf `tools/perfdeep/baseline/`, sound
   `tools/finish/sound/baseline/`).
2. Tier 1: one commit per idea. `--check` passes, and the commit message carries the before → after peak.
3. Tier 2: one commit per defect. In the message: the punch-list item, `--compare` before → after
   (the finding reads FIXED and nothing reads NEW), the perf-deep cases rebaselined and why, and
   the A/B WAV paths on 2TB_WD. Then `bin/perf-deep <ids> --update` and
   `bin/sound-audit --machine <ids> --update` in the same commit.
4. Tier 3: a side branch with A/B WAVs or a sheet, listed in the lane's handoff for #2747/#2748.
5. Hand off the commits, the final `--check`/`--compare` output, and anything left open, with the reason.

Integration (#2747) reruns `bin/perf-deep --check all` and `bin/sound-audit all --compare` on the merge
and puts the before/after tables in the Build 9.0 entry.

## Worst ten sound findings across our machines (2026-10-28, Build 8.5)

Ranked by audibility and reach (how many presets, how central the note range), not only by the
tool's severity score. Full table: [sound/audit.md](sound/audit.md).

| # | Machine | Finding | Tier |
| ---: | --- | --- | --- |
| 1 | Maul | Aliasing at C6 on defaults and Jawbreaker: −21.8 dB @ 1.19 kHz; C7 −17.5 dB; every preset under −30. Fix ready (#2691) | 2 |
| 2 | Hoover | Aliasing on Pad: C6 −15.3 dB @ 4.1 kHz, C7 −11.8 dB @ 3.2 kHz; Warehouse −24.6 dB | 2 |
| 3 | Rupture | Aliasing on defaults (Scrap Cannon) at C6: −17.8 dB @ 5.2 kHz; Faceplate −23.7 dB | 2 |
| 4 | Reese | Aliasing on Neuro at C6: −16.8 dB @ 2.2 kHz; Mid Grit −22.4 dB | 2 |
| 5 | 808lab | Zipper while turning Ring (+21 dB at block edges) and Harmonics (+11.8 dB) | 2 |
| 6 | Wavestack | Zipper while turning Table: +13.1 dB, as tables step per block | 2 |
| 7 | Wavestack / Wavefile | DC: Wavestack PWM Pad −33 dBFS, Glass Bells −35; Wavefile FM Growl −31.3, Glass −32.6 (15 settings over −60 dBFS) | 2 |
| 8 | Viper | Clean Sub clicks when a note retriggers (+1.2 dB re RMS) or is stolen (+0.8), the sub sine restarting at a new phase; and DC on every preset (−36 to −41 dBFS) | 2 |
| 9 | Wavefile / Wavestack / Spectral / 808lab | Steps on retrigger and steal: Wavefile Super +6.4 dB, Wavestack Swell +6.6, Spectral defaults +3.6, 808lab Metallic Ring Bass +4.7 | 2 |
| 10 | Wavestack | All controls at max is all but silent (−62.9 LUFS; Wavefile −34.9), so a scramble can land on nothing | 2 |

Not defects, but Will's call (tier 3): ours run hot against the core synths. Maul +7.4 LU,
808lab +5.9, Wavestack +5.6, Viper +5.1 and Reese +4.7 are louder than the core median (−20.6).
Presets inside Wavestack (8.2 LU), Wavefile (8.0) and 808lab (7.9) spread wider than 6 LU.

## Will's picks (#2748, 2026-10-29): all 20 taken, none declined

Will heard the 19 A/B recordings from #2747's pack in #2748 and answered **"ship em!"**: every proposal
is in Build 9.1. No branch is declined. Each is its own cherry-picked commit (`-x` names its source) on
`task/2748`, on top of Build 9.0 (`9b50001`):

| # | Proposal | Side branch (source) | 9.1 commit |
| --- | --- | --- | --- |
| 1 | Wavestack: filter LFO home Depth 75 %, Rate 1 Hz | `task/2741-wavestack-lfo-home` (1b22242) | 67f7981 |
| 2 | Wavefile: Warp home 25 % so Mode is alive | `task/2741-wavefile-warp-home` (46d65bc) | 0405426 |
| 3 | Spectral: presets level-matched, Init → Clean Freeze | `task/2742-spectral-presets` (8597f72) | f1fda41 |
| 4 | Spectral: Position on a squared taper | `task/2742-spectral-position-taper` (cefc80a) | f52dbbd |
| 5 | Spectral: Smear reaches ±25 % | `task/2742-spectral-smear-reach` (44004d0) | 9a95789 |
| 6 | Maul: Crush eases off above C5 | `task/2743-maul-crush-c5` (8962cc7) | 98a03df |
| 7 | Maul: Jaw keeps a quarter of its vowel | `task/2743-maul-jaw-rest` (f670c9d) | 7b39c2a |
| 8 | Rupture: high-note easing above C5 | `task/2743-rupture-alias-c5` (b36095f) | c4910d5 |
| 9 | Rupture: home defaults + Rivet Knock, Bell Plate, Tin Drone | `task/2743-rupture-presets` (00867dd) | 928050d |
| 10 | Hoover: new track starts on Mentasm | `task/2744-hoover-mentasm-default` (077823f) | 79b7313 |
| 11 | Viper: Filter over its whole travel | `task/2745-viper-filter-taper` (0d29a18) | 270a728 |
| 12 | Viper: Buzz opens as Buzz^1.5 | `task/2745-viper-buzz-taper` (009ce6e) | cf15da5 |
| 13 | Viper: Tone high-pass from 200 Hz, default white | `task/2745-viper-tone-hp` (5d2b351) | 8defd34 |
| 14 | 808lab: Ring's bands in rising order | `task/2745-lab808-ringorder` (8f5277e) | 71ac213 |
| 15 | 808lab: Ring makes up 3 dB; new track = first preset | `task/2745-lab808-levels` (fb7bfe6) | 9b94021 |
| 16 | 808lab: Harmonic with no kink at 50 % | `task/2745-lab808-harmonic` (7a0064b) | 5a4e2b2 |
| 17 | Patchboy: presets in C, sus/layer, SATB → Choir | `task/2746-patchboy-presets` (26f7c18) | 43acf81 |
| 18 | Compactor: Range > 100 % is a soft knee in Clip | `task/2746-compactor-soft-knee` (8173ea7) | a4eb341 |
| 19 | OTT: Gain in even dB steps | `task/2746-ott-gain-taper` (68d796a) | e2ca09b |
| 20 | Reese: knob 1 reads `Beat` / `2.6hz` | `task/2744-reese-beat-hz` (47a504e) | fc38121 |

Merging them took three hand resolutions, none of which changes what a proposal does:
- **#3 + #4 (Spectral presets × Position taper).** #4's square-root re-map is applied to #3's new preset
  list and to the default (Clean Freeze 0.4472, Dry Source 0.3162, Rim Cannon 0.3464, …), so every
  preset sounds as #3 intended under #4's knob.
- **#4 + #5 (Spectral identity goldens)** and **#12 + #13 (Viper's Filter-100 golden, 8c422bd).** Each branch
  re-pinned only its own change; together they make a new digest, re-pinned once.
- **#12 + #13 (Viper `tables.h`).** Both tables kept; `tools/viper/tables.py` regenerates the file byte-identical.
- **Generated baselines.** The branches were cut from their lanes, not 9.0, so their perf/sound baseline
  edits were dropped and re-recorded once on the combined tree (fc40cb0). `bin/merge-audit` with
  `docs/finish/merge-notes-2748.json`: 0 unexplained in xyboy and open-xy.

Side effects on the sound audit (247 findings, as in 9.0, but a different set) that come with picks, so Will
can judge them on the device:
- 808lab **#15**: with *every* control at max, the louder Ring now reaches the output clip at C6 (aliasing
  −51.6 → −26.1 dB at 3.8 kHz). Presets and ordinary settings are not affected the same way.
- Rupture **#9**: the new home settings and presets show more high-note aliasing (defaults C6 −17.8 → −14 dB;
  Bell Plate/Tin Drone around −21 to −28 dB at C6/C7) and Tear/Strike sweeps read +3 dB zipper. #8 alone
  improves Laser Teeth (C7 −27 → −35 dB) and removes the release click on the defaults.
- Wavefile **#2**: Warp at 25 % adds high-note aliasing on the defaults (C6 −31 dB, C7 −42 → −25.5 dB).
- Compactor **#18**: the soft knee costs CPU in Clip above 100 % Range (FX peak 15.9k → 25.9k cycles a block,
  about 4 % of the block). Everywhere else it is unchanged.
- Maul **#6/#7**: aliasing at C6/C7 FIXED on the defaults and Jawbreaker; Jaw's dead travel FIXED.
- Spectral **#3–#5**: preset spread 6.5 LU FIXED, Smear's dead travel 100 → 60 %.
- Hoover **#10**: the Mentasm default moves its screen more (settles after a note in 683 ms, was 383).
