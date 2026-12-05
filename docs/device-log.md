# Device log — xyboy on Will's OP-XY

Per-machine results from the plugin review (#2635), newest first. Device: OP-XY, OS 1.2.0 +
open-xy. Each entry gives the build (xyboy / SDK commit), what Will heard and saw, the CPU meter
reading, and what changed in response.

## Build 9.4 / 0.9.4 — 2026-10-30 (task 2757) — pending Will's device check

Release **`20261030-205739-q2qax9a7`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`ada4956`** (`task/2757` = Build 9.3 + Haas), SDK **`74a41be`** (open-xy `task/2757` = Build
9.3's `333ea4d` + stereo synths + `opxy/haas.hpp` + VERSION **0.9.4**), pinned core `32b257d`. Boot label
**DEVBOY 0.9.4-1.2.0**. 19 machines (new: the **Haas** effect); every published engine/page number and
parameter index unchanged.

Will (task 2757): a **Haas** knob on an unused secondary control, "a very tight delay with a difference
in offset between left and right ... nearly imperceptible ... sweeping the knob should move gracefully
through left right combinations"; then "add it to reese and hoover" (in place of Squash), "add it as a
track fx", "add all this to the latest installer".

- **The effect.** Under ~1 ms the two channels fuse into one image that leans to the earlier side
  (summing localization; a head's interaural delay tops out near 0.6–0.7 ms); 1–30 ms is the classic
  precedence/width effect, past that an echo. Haas stays in the fused zone: one channel up to 30
  samples (**0.68 ms**) late, offset = 30 sin(2π·knob): 0 and 100 % centred, 25 % the right leads,
  75 % the left; a sweep or LFO ramp turns through the image without a jump. Fractional, ramped per
  sample; centred is the input exactly. Header `mid` / `R.68ms` / `L.34ms`.
- **Where.** 808lab: Ring's alternate (encoder 4, slot 4). Reese: encoder 3's alternate (slot 6) and
  Hoover: encoder 3's alternate (slot 5), both in place of **Squash** (their compressor is off; Squash
  defaulted to 0 = Haas centred; Warehouse and Filth, the only presets with Squash, now have none).
  **Haas** effect (`machines/haasfx`, FX 23, page 21): Haas + Dry for FX I/II (and FX III/IV); full send
  with Dry 0 moves the whole track.
- **SDK.** Synths may declare `stereoOutput` (64 interleaved L/R frames; the voice's method +32 = 1,
  the stereo flag stock's sampler raises, so stock mixes it through its stereo voice path). One shared
  stage, `opxy/haas.hpp` (`haas::stereo` for voices, `haas::process` for sends). Preview and builder
  audition now play stereo kernels in stereo. xyboy rigs (perf-deep, sound audit, xyemu) read a synth's
  stereo flag.
- **Checks.** Host: every machine's tests incl. Haas (centred L = R exactly; 25 % left exactly 30
  samples behind, 75 % the right; sweeps never step). Full-OS emulator, track 1's voice sum (stock
  `0x11905500`, right after the per-track voice mix): 808lab, Reese and Hoover each L = R centred and a
  ±30-sample offset at 25/75 %. ISS: Haas held = a copy or fixed read; voice peaks (LFO on Haas, the
  ramp path) 808lab 10.6k, Reese 24.2k, Hoover 25.4k (+1.1k/+1.2k over 9.3); Haas FX 4.7k a block; every
  other machine and core bit-exact. Sound audit: removing Squash makes Reese max/Filth brighter at C6/C7
  (aliasing −31.7 → −23.1 dB) and Hoover Warehouse's note-on a step sharper (−6.4 → +0.8 dB re RMS).
  `sdk.py check` 244 OK. Hoover renderer stress 578 poses pass. Publish: live `source.json` names `ada4956` /
  `74a41be` / core `32b257d`; served `kit.json` is 0.9.4 with 19 machines (Haas got FX 23) and recovers Build 9.3
  (`cb7a9d0`) and every earlier release (34 kits). Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2757/`.
- **Not checked:** anything on the device.

### Device check for Will

1. Build the OS (808lab, Reese, Hoover, and Haas under FX), install, boot to **DEVBOY 0.9.4-1.2.0**.
2. 808lab: press encoder 4 → **Haas**. Turn slowly: the 808 leans right by 25 %, back to the middle at
   50 %, left at 75 %. It should feel like placement, not an echo. Same on Reese/Hoover (encoder 3).
3. Put **Haas** on FX I, send a track fully, Dry 0: that track moves with the Haas knob.
4. Headphones show it most; check the move is graceful and mono playback stays solid in the bass.

## Build 9.3 / 0.9.3 — 2026-10-30 (task 2757) — pending Will's device check

Release **`20261030-094541-z95wqz0o`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`cb7a9d0`** (`task/2757` = Build 9.2's `ee47bbc` + 808lab rebuilt), SDK **`333ea4d`**
(open-xy `task/2757` = Build 9.2's `dee5248` + docs + VERSION **0.9.3** + the builder accepting up to 64
recovery kits), pinned core `32b257d`. Boot label **DEVBOY 0.9.3-1.2.0**. 18 machines, every
engine/page number and parameter index unchanged; only 808lab's sound, screen math and presets changed.

Will (task 2757): make two sounds primary on 808lab, the **Chase the Money ring-mod 808** (find a
tutorial) and a **deep clipped 808**, and the sounds around them, without extra fluff.

- **Research.** The YouTube CTM how-tos: DEZ "CTM 808 How to make one from scratch" (FM8; slowed down
  it "makes this cyclic clicky sound") and epxser "How to make ctm 808" (it is Tone2 Nemesis'
  *Broken808* preset; Nemesis has a RingMod mode, confirmed by matching harmonic profiles). Measured
  on the CTM 808 sample: steady pitch, no octave drop, τ ≈ 0.5 s, a static bed of every harmonic
  (h2 −27, h3 −24 … h40 −50 dB re the fundamental). Clipping can't make it (odd only); a sine
  ring-modulated 1:1 by a phase-locked narrow pulse (duty 1/6) at m ≈ 1/3 matches within ~3 dB over
  h2–h21. Deep clipped 808 = a soft clipper after the decay (FL Soft Clipper chain).
- **808lab is now Length · Punch · Clip · Ring** ([machine doc](machines/lab808.md)). Punch (was
  Harmonic) = pitch drop 0–24 st; Clip (was Drive) = 0–24 dB into a soft clipper after the body
  envelope, trimmed to keep a sine's RMS, so a clipped note holds flat and lets go into a clean tail;
  Ring = the pulse ring mod (band-limited tables), level within ~2 LU across the knob. Harmonic's fold
  and Ring's five ratio bands are gone. Presets: **CTM Ring 808** (new-track default), **Deep Clip 808**,
  Clipped Ring, Clean 808, 808 Kick. Old projects load; their knobs 2–4 now mean Punch/Clip/Ring.
- **Checks (on `task/2757`).** Host tests: CTM profile h2–h12 within 6 dB of the sample and static
  through the decay; deep-clip hold within 1.5 dB for 0.5 s with h3 > −20 dB at the hit and < −40 dB in
  the tail; drawing vs engine within a pixel. ISS: voice peak **~8,800** cycles (was 13,614), display
  ~41.8k (was 59.4k); motion 60.1 fps held and worst. Sound audit: aliasing at C6 fixed, preset spread
  6.7 LU (was 8), +4.8 LU vs core (was +5.9); its three "zipper" readings are the ring clicks' alignment
  in a 0.37 s window (±6–11 dB with a 5-cent detune), not parameter steps. Renderer stress 128/128.
  Publish: the first attempt failed in the kit check (33 recovery kits > the builder's 32), fixed in
  the SDK (`333ea4d`); live `source.json` names `cb7a9d0` / `333ea4d` / core `32b257d`, the served
  `kit.json` is 0.9.3 with 18 machines and recovers Build 9.2 (`8b08919`) and every earlier release (33 kits). Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2757/`.
- **Not checked:** anything on the device.

### Device check for Will

1. Build the OS in the builder with 808lab (Options as usual), install, boot to **DEVBOY 0.9.3-1.2.0**.
2. New 808lab track = **CTM Ring 808**: play C1–C3; it should sound like the CTM 808 (A/B file in task
   2757). Turn **Ring**: grit → metal → broken; level should hold.
3. Load **Deep Clip 808**: the hit is squared and held, the tail goes clean; turn **Clip** for longer
   hold, **Punch** for more or less thump. Set Shift+M2 to mono/legato with portamento for slides.
4. Say what's off: the CTM likeness, the clip's depth, or a knob's range.

## Build 9.2 / 0.9.2 — 2026-10-29 (task 2754) — pending Will's device check

Release **`20261029-183605-vzzsyu1y`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`8b08919`** (`task/2754` = Build 9.1's `ffde2e2` + the emulator's 256 KiB L2), SDK **`dee5248`**
(open-xy `task/2754` = Build 9.1's `7f78f4d` + the perf pack window fix + VERSION **0.9.2**), pinned core
`32b257d`. Boot label **DEVBOY 0.9.2-1.2.0**. 18 machines, every engine/page number and parameter index
unchanged. Machines, sound and screens are Build 9.1's; only the perf pack option changed.

Will (task 2754): with **Performance: xyboy perf pack** ticked, the OS "doesn't boot successfully".

- **Cause.** The pack copied the hot stock code to `0x08040000`. The OP-XY's L2 SRAM is 256 KiB
  (`0x08000000`–`0x0803ffff`), not a BF707's 1 MiB: the OS's own address check (`0x8c0433c8`) admits only
  that range, and its last loader block ends at `0x0803fff8`. So the first copy, in the init hook before
  the audio engine starts, wrote past the end of L2 and the audio chip stopped. The emulator modelled
  1 MiB and could not see it. Detail: [perf-pack.md](perf-pack.md#builds-90-and-91-did-not-boot-with-the-pack-2754).
- **Fix.** The pack now uses the 60 KiB hole `0x08030000`–`0x0803efff` that nothing in OS 1.2.0
  addresses (copies and trampolines `0x08030000`–`0x080389c8`); the runtime refuses a table outside it;
  the emulator models 256 KiB and faults above it.
- **Checks (on `task/2754`).**
  - Repro: on the 256 KiB emulator, Build 9.1's pack-on OS (the CLI build and the browser builder's own
    `openKit`/`linkKit`/`patchFirmware` path on the 9.1 kit, byte-identical) faults on `write 0x08040000`
    in the init hook. The same path on the live 9.2 kit (all 18 machines, pack on) relocates in 124,722
    cycles, switches 85/85 stubs, and boots both chip roles 2 s as stock.
  - The stock CPLB tables map L2 as one 256 KiB page (page size 4^(PSIZE+5), PSIZE 4), so `0x08040000`
    was unmapped for the core on any BF70x; the new window is inside that page.
  - `perfpack-check` on Build 9.1's source: both chip roles boot as stock (2 s each), all five full-OS
    scenes bit-identical pack off vs on (real and virtual `CYCLES`), nothing in the hole beyond the pack.
  - Relocation suppressed (stub pass-through, the GUI chip's case): all five scenes bit-identical to
    pack-off with a virtual clock.
  - `bin/perf-deep --check scene` on the pack-on package: every case bit-exact. FX III/IV (`auxfx.mjs`,
    8/8 with the pack in both packages) and the Mother Ducker probe pass. `sdk.py check`: 244 tests OK.
  - Pack-off firmware byte-identical to Build 9.1's. Publish: live `source.json` names `8b08919` /
    `dee5248` / core `32b257d`; served `kit.json` is 0.9.2 with the four perfpack objects; it recovers
    Build 9.1 (`5c11be1`), 9.0 (`64b28c1`) and every earlier release (32 kits).
  - Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2754/logs/`.
- **Not checked:** anything on the device. Whether the audio chip uses the hole through some address
  computed at run time (no constant in the image points there) only a device boot can tell.

### Device check for Will

1. In the builder, build an OS with your usual machines and **Options → Performance: xyboy perf pack**
   ticked. Install it. It should boot to **DEVBOY 0.9.2-1.2.0** as usual.
2. If it boots, play a busy project for a minute (chords on several tracks, sends on) and listen for
   anything odd; then the CPU-meter A/B in [perf-pack.md](perf-pack.md#device-ab-will) against the same
   build without the option.
3. If it still doesn't boot, reinstall the plain build (nothing is saved to projects) and say what the
   screen showed and how far it got: logo, boot label, or the project screen. That tells the next step.

## Build 9.1 / 0.9.1 — 2026-10-29 (task 2748) — pending Will's device check

Release **`20261029-092721-dqe962uz`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`5c11be1`** (`task/2748` = Build 9.0's `9b50001` + Will's 20 picks), SDK **`7f78f4d`**
(open-xy `task/2748` = Build 9.0's `bbf2ff8` + VERSION **0.9.1**), pinned core `32b257d`. Boot label
**DEVBOY 0.9.1-1.2.0**. 18 machines, every engine/page number and parameter index unchanged. It recovers
Build 9.0 (`64b28c1`), 8.6 (`c2c446b`) and every earlier release (31 kits).

Will (task 2748), on the 19 A/B recordings of #2747's tier-3 proposals: **"ship em!"**. All 20 are in;
none declined. List, source branches, merge resolutions and audit side effects: docs/finish/README.md
("Will's picks"). No task branch was delivered after 9.0 in either repository.

- **What changes (all 20 picks).** Wavestack's filter LFO is audible on a fresh track; Wavefile's Warp
  starts at 25 %; Spectral presets level-matched (Init → Clean Freeze, new Dry Source), Position on a
  squared taper, Smear reaches ±25 %; Maul's Crush eases off above C5, Jaw keeps a quarter of its vowel;
  Rupture eases off above C5, rounder home settings and three new presets (Rivet Knock, Bell Plate, Tin
  Drone); Hoover starts on Mentasm; Viper's Filter works over its whole travel, Buzz opens evenly, Tone's
  high side starts at 200 Hz and defaults to white; 808lab's Ring bands rise in order, Ring makes up its
  3 dB and a new track starts on Lab Default (the first preset), Harmonic has no jump at 50 %; Patchboy
  presets all in C with Sus Strum / Power Layer, SATB → Choir; Compactor's Range above 100 % is a soft
  knee in Clip; OTT's Gain moves in even dB steps; Reese's first knob reads `Beat` / `2.6hz`.
- **Saved projects.** They load, but sound changes where a pick changed a mapping: Spectral Position
  (anything other than 0/100 % moves), Smear, Viper Filter/Buzz/Tone, 808lab Ring order and Harmonic,
  OTT Gain, Compactor Range above 100 % in Clip, Maul above C5 and Jaw, Rupture above C5. Presets renamed
  in Spectral (Init) and Patchboy (SATB, Power, Strummer) are new names in the list.
- **CPU, simulator.** Full-OS scenes: eight of ours at max 105.2 → 105.6 % peak (with two Vipers 107.0 →
  107.4 %), ours-dense 91.7 → 92.1 %, mixed 87.5 → 88.1 %, stock-busy unchanged. Worst voice: 808lab +8 %,
  Viper +4.5 %, Maul +2 %, Rupture +0.5 %, Spectral −3.7 %. Compactor's Clip soft knee 15.9k → 25.9k
  cycles a block at its worst sweep (about 4 % of the block); everything else in Compactor unchanged.
- **Sound audit.** 247 findings (247 in 9.0, a different set). Fixed by picks: Maul's C6/C7 aliasing on the
  defaults and Jawbreaker and Jaw's dead travel; Spectral's preset spread (6.5 LU) and most of Smear's
  dead travel; Patchboy's old Power/SATB/Strummer clicks. New with picks: 808lab at every-control-max
  clips the louder Ring at C6 (−26 dB aliasing); Rupture's new home settings and Bell Plate/Tin Drone
  alias more at C6/C7 and Tear/Strike sweeps read +3 dB zipper; Wavefile's Warp-25 % default aliases
  more at C6/C7.
- **Screens.** Worst-case frame rates and raster cost as in 9.0, 0 invalid frames. Hoover's Mentasm
  default moves more: it settles after a note in 683 ms (383 in 9.0), held update 58.6 fps (60.1), and
  its Morph knob now shows on the same frame. Widest header Viper 53.7 of 54 px; Reese `2.6hz` 51.4 px.
- **Checks (all on `task/2748`):**
  - `sdk.py test` passes for all 12 machines (Spectral identity and Viper Filter-100 goldens re-pinned
    once for the combined picks, `9a95789`, `8c422bd`); `sdk.py check` passes (105/105, same as 9.0).
  - `bin/cycles` / `bin/cycles-sample`: native vs host bit-identical for all 10 instruments.
  - `bin/perf-deep --check all` before `--update`: the six stock machines bit-exact; every moved case
    is a picked machine's or a scene/mirror that contains one. Rebaselined in `fc40cb0`.
  - Renderer stress (Hoover 578 poses, 808lab 128, Rupture 432, Viper 580, Maul 528), stock paths for
    Hoover, Maul, Rupture, Viper, 808lab and Wavestack, header widths for every synth: all pass.
  - Motion audit for all 10 screens of ours (`bin/motion-audit`).
  - `bin/merge-audit --min-task 2737` with `docs/finish/merge-notes-2748.json`: 0 unexplained in xyboy and
    open-xy.
  - Publish: live `source.json` names `5c11be1` / `7f78f4d` / core `32b257d`; the served `kit.json` is
    the release's byte for byte (version 0.9.1); 31 earlier kits recognised; machine numbers unchanged.
  - Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2748/logs/`.
- **Not checked:** anything on the device. No sound claim here is a listening test beyond Will's A/B pick.

### Device checks for Will

**1. Listen to the picks on the device** (fresh tracks, then a saved 9.0 project):
- **Wavestack**: pick a filter LFO: it should move straight away.
- **Wavefile**: turn Mode on a fresh track: the sound changes.
- **Spectral**: step through the presets: about equally loud; Clean Freeze first. Sweep Position: the
  first half covers the attack. Smear blurs further.
- **Maul**: play above C5 with Crush up: cleaner. Hold a note and turn Jaw: it still changes the vowel.
- **Rupture**: try Rivet Knock, Bell Plate and Tin Drone; play Laser Teeth high.
- **Hoover**: a new track starts on Mentasm.
- **Viper**: sweep Filter, Buzz and Tone end to end: no dead spots, no jump at the start of Buzz.
- **808lab**: sweep Ring: the bands rise in pitch. Metallic Ring Bass is as loud as the rest. Sweep
  Harmonic through the middle: no jump. **Turn everything up and play high**: listen for harshness (the
  audit flags clipping there).
- **Patchboy**: Choir, Sus Strum and Power Layer in the list; everything in C.
- **Compactor**: Clip mode, Range above 100 %: it should round off rather than hard-clip.
- **OTT**: Gain steps feel even across the knob.
- **Reese**: the first knob reads `Beat` and `2.6hz`.

**2. CPU meter.** Same eight-track project as 9.0's check (Hoover, Reese, Maul, Rupture, 808lab,
Wavestack, Hoover, Reese, all up, OTT on FX I, Compactor on FX II). It should read within about half a
percent of 9.0. Put Compactor in Clip with Range over 100 % and check the meter again.

**3. Screens.** Same as 9.0's list; Hoover now opens on Mentasm and moves a little more after a note.

## Build 9.0 / 0.9.0 — 2026-10-29 (tasks 2737–2747) — pending Will's device check

Release **`20261029-064938-hamux_mk`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`64b28c1`** (`task/2747`), SDK **`bbf2ff8`** (open-xy `task/2747`, VERSION **0.9.0**),
pinned core `32b257d`. Boot label **DEVBOY 0.9.0-1.2.0**. 18 machines, every engine/page number
unchanged. It recovers Build 8.6 (`c2c446b`), 8.5 (`c9a5d9a`) and every earlier release (30 kits).

Will (task 2736): "Deep fit and finish review for all plugins. Teenage engineering quality. Deep
perf spike . Snappy animations , deep sound, quick cpu".

What is in it: the merge of the sound audit (#2737), fit audit (#2738), SDK DSP helpers (#2739),
the perf pack (#2740, off by default), the six machine lanes (#2741–#2746) and 8.6's FX III/IV fix
(#2750). Only speed-ups that change no sample or pixel (tier 1) and defect fixes (tier 2). The
20 sound and taste proposals (tier 3) are **not** in this build; they are in the A/B pack on #2747
and Will picks in #2748.

- **CPU, simulator (ideal memory, not the device meter).** Worst voice block: Viper −17%,
  Wavestack/Wavefile −14%, Spectral −11%, 808lab −10%, Rupture −7%, Hoover −6%, OTT −5%, Reese −3%;
  Maul +2% (DC fix). Full-OS scene, eight of our heaviest at max: 108.5% → 105.2% of the audio
  block (with two Vipers 110.5% → 107.0%); ours-dense 92.4% → 91.7% peak, 91.1% → 87.7% mean;
  stock-busy unchanged. The perf pack adds −0.1 to −0.9% on the simulator, which cannot see its
  real gain (memory fetches); estimate 4–5% on stock-heavy projects. Detail: docs/perf-deep.md.
- **Screens.** Maul 30 → 60 fps (draw 8.6M → 5.2M cycles a frame against a 6.66M budget), settles
  after a note in 283 ms instead of 916. Wavestack/Wavefile 30 → 60 fps while a note is held. 808lab's
  all-max chord 30 → 60 fps. Rupture's knobs all show on the same frame (Tear, Strike and Heat used
  to wait for the next hit). Spectral springs on notes. Patchboy's played column opens dot by dot at
  the Strum timing.
- **Sound-audit findings** 338 → 247 (DC 33 → 12, clicks 128 → 62, zipper 5 → 2).
- **Labels.** Spectral Focus/Time in Hz/seconds; Viper Filter `open`/`32x`, Tone `lo300`/`white`/`hi3k`;
  808lab Ring names its ratio, Length its time; Maul Ratio `x0.5`…`x8`, Throat `0st`; Rupture Hollow
  `neg`/`pos`; Wavefile Mode `skew`/`step`; Reese Beat rounds above 10 Hz; Mother Ducker full-word
  titles and `6.0:1`. Widest header 53.7 of 54 px.
- **New this node.** Lab808's `render` and Spectral's `fft` get internal linkage (`d304ffa`):
  the compiler had stopped inlining them, and the kit's linker rejects the out-of-line copies
  (COMDAT groups). Output is identical. The FX III/IV send probe finds the mixer's L2 copy with the
  pack on (`47ca8c4`, probe only).
- **Checks (all on the merged tree):**
  - `bin/sdk test` passes for all 12 machines; `sdk.py check` passes (243 tests).
  - `bin/cycles` / `bin/cycles-sample`: native vs host bit-identical for all 10 instruments.
  - `bin/perf-deep all --update`: 631 fingerprints moved against 8.5, and every one equals its lane's
    named re-recording; no other machine moved.
  - Renderer stress (Hoover, 808lab, Rupture, Viper, Maul), stock paths for Hoover, Maul, Rupture,
    Viper, 808lab and Wavestack, and header widths for every synth: all pass. Reese's and
    Patchboy's open dash lines can't go through the path probe (as in 8.5); the motion audit
    rasterizes them with the dashes skipped.
  - Perf pack, emulator: all five scenes bit-identical pack off vs on; both chips boot as stock;
    nothing touches the free on-chip memory outside the pack. FX III/IV (8 checks), the FX III/IV
    pages and the Mother Ducker pass with the pack off and on.
  - Full firmware builds (options off, perf pack, FX III/IV, both) keep every engine/page number.
  - `bin/merge-audit` over every #2737–#2750 branch: 0 unexplained in xyboy and open-xy
    (`docs/finish/merge-notes-2747.json`; the 20 proposal branches are the expected exclusions).
  - Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2747/` (`logs/`, `motion/`, `sa-final/`, `ab-pack/`).
- **Not checked:** anything on the device. The CPU numbers are the simulator's; no sound claim here is
  a listening test.

### Device checks for Will

**1. CPU meter, pack off vs on.** In the builder, build two OS files from the same machines: one plain,
one with **Options → Performance: xyboy perf pack** ticked. On each:
1. Eight tracks: Hoover, Reese, Maul, Rupture, 808lab, Wavestack, Hoover, Reese, every control
   turned up. Hold four-note chords on all eight (a sequence of chords works). Put **OTT** on FX I
   and **Compactor** on FX II, every track's sends up.
2. Note the CPU meter's low and high over 30 s. Listen for dropouts.
3. Then swap two tracks for Vipers, and once more for a half-stock project (four stock synths plus
   Hoover, Reese, Maul, Wavestack) with the same chords and sends.
4. Compare with 8.5/8.6 if you still have a reading: the simulator says about 3% of the block less on
   the all-ours project with the pack off. If the pack-on OS misbehaves or won't boot, go back to the
   plain one; nothing is saved to projects.

**2. Screens to watch for snappiness.**
- **Maul**: should be as smooth as the others now (60 fps). Play notes and turn Bite/Jaw; the face
  should settle quickly and hold still between gestures.
- **Wavestack / Wavefile**: hold a chord and turn Table: the dot strip should move smoothly, and a
  table change should settle in about 0.2 s.
- **808lab**: every control up with a chord: no stutter.
- **Rupture**: turn Tear, Strike and Heat between notes: the paper should answer at once. Heat's
  orange should follow the knob.
- **Spectral**: notes spring the tines; Focus and Time headers show Hz / seconds.
- **Patchboy**: press a key with Strum up: the column opens dot by dot.
- **Viper**, **Hoover**, **Reese**: unchanged pictures; check they still run smoothly.

**3. Defect fixes to listen for.**
- **Wavestack**: turning Table no longer buzzes; no thump at note on/retrigger; high notes on the
  sync/pwm/fold/step warps are cleaner.
- **Wavefile**: same clicks and DC fixes; Mode reads `skew` / `step`.
- **Spectral**: a retriggered note carries on instead of clicking.
- **Maul**: less DC thump at the start and end of notes (Acid Goblin was the worst).
- **Rupture**: less DC thump, especially with every control up.
- **Viper**: Clean Sub no longer clicks on retrigger; no DC on presets; Chop LFO and Buzz Saw top
  notes alias less.
- **808lab**: turning Ring or Harmonic no longer zippers; no click on retrigger.
- **OTT**: should sound the same (one pass per block instead of two).
- **Patchboy**: Lead now changes the voicing across its whole travel (saved projects with Lead
  between 1 and 99% voice-lead slightly differently).
- **Still known:** a stolen voice can still click on several machines (the SDK cuts it; a fix
  belongs in the SDK voice adapter). Wavestack with every control at max is still nearly silent
  (a filter rebuild, waiting on your OK).

## Build 8.6 / 0.8.6 — 2026-10-29 (task 2750) — pending Will's device check

Release **`20261028-221113-iof12a2q`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`c2c446b`** (`task/2750` = Build 8.5's `c9a5d9a` + the #2750 FX III/IV probes, merged with
the delivered #2737 `0fa26ee` sound audit and #2738 `a04a9ff` fit audit, both docs/tools only), SDK
**`4fcf121`** (open-xy `task/2750` = Build 8.5's `6ff4883` + the FX III/IV fixes and VERSION **0.8.6**),
pinned core `32b257d`. Boot label **DEVBOY 0.8.6-1.2.0**. Every machine is the same as 8.5 (no machine
folder changed; an option-off OS differs from 8.5's only in the version label byte). It recovers Build
8.5 (`c9a5d9a`), including OS files built with FX III and FX IV on, and every earlier release.

Will (task 2736): "Also do a deep dive on the extra fx lanes, they dont really work … tracks 4 and 5,
I can shift select an fx, but then they are black screens and I can hear them. turning down tape send
for instance doesnt seem to send less of the sound, I can always just hear it".

- **Black pages fixed.** Stock's effect page asks a helper which effect the track holds; the helper
  only knew tracks 8 and 13–15 and said "none" for aux 4/5, so the page stopped before drawing
  anything. FX III and FX IV now draw the same page as FX I/II: title, four values and meters.
- **Sends now turn the effect down.** FX III listened to the audio-out jack's bus, which the OP-XY
  keeps about 66 dB hotter than the effect buses. The effect heard a clipped, full-level signal over
  the top half of the send and still far too much below it. FX III now hears each instrument's
  audio × its send at the same level FX I/II hear, from full at 100 to silent at 0.
- **FX IV's M2 page shows its sends**, one bar per instrument (before, it showed nothing), and all
  eight now turn at the same speed (instruments 1–4 needed twice the turns).
- Which knob is the send: **FX III** = each instrument's audio-out send (on the instrument, Shift + M3,
  encoder 1; or FX III's M2 page). **FX IV** = FX IV's M2 page (Shift for instruments 5–8). An
  instrument's **tape** send feeds the tape track, not FX III/IV.
- The dry sound in the mix behaves as on FX I/II: it depends on the effect's own mix setting, and is
  fully back when the send is at 0.
- Known limit: the FX III/IV pages' level meters follow FX II's levels (stock keeps only two meter
  slots).
- **Switching it on:** the option is off by default. In the builder, open **Options** and tick
  **FX III and FX IV**, then build. Shift + aux 5 / aux 4 then opens the effect picker.
- Checks:
  - `node tools/fxroles/auxfx.mjs` (real stock mixer, ISS): all pass. New send sweep: effect input over
    the instrument's audio = the send for FX III (1, .75, .5, .25, .1, .05, 0), stock's taper for FX IV
    and FX I, never near clipping, jack silent. Build 8.5 measured 980–1030× at FX III sends 1–0.5 and
    102× at 0.05. Stock roles bit-exact with the option on; switching back is bit-exact.
  - `node tools/fxroles/auxfx-gui.mjs`: part 2 runs **unstubbed** on the full-OS model: the effect page
    for FX III/IV draws the same titles, values and meter pixels as FX I for 7 effects (8.5 drew
    nothing); M2 levels; turns published to the audio role. Build 8.5 fails it.
  - `bin/perf-deep --check all`: every fingerprint bit-exact (FX III/IV code is not in default builds).
  - SDK tests (pipeline, recovery, documentation, browser kit) pass; 8.5's profile predates 8.6's.
  - Evidence: `/Volumes/2TB_WD/OPXY-SDK/private/work/2750/` (`audio-3/`, `gui-3/`,
    `evidence/fx3-{reverb,dist}-send-sweep-8.{5,6}.wav`).
- **Device checks for Will** (build with Options → FX III and FX IV ticked):
  1. Shift + aux 5, pick **reverb**: aux 5's M1 shows the reverb page with its title, four values and
     meters. Repeat with **delay**, **dist** and an SDK effect (**OTT** or **Compactor**). Do the same
     on aux 4 (FX IV).
  2. FX III: play an instrument and turn its audio-out send (instrument Shift + M3, encoder 1, or
     aux 5's M2) from 100 to 0: the effect should fade from full to silent.
  3. FX IV: on aux 4's M2, each instrument has a bar; turning it from 100 to 0 fades that
     instrument's effect to silent. All eight bars should take the same number of turns.
  4. With an effect whose own mix is fully wet, the dry sound comes back as the send goes down; with
     the send at 0 the dry level is the same as with no effect.
  5. Shift + aux 5 / aux 4 and choose the same effect again: the track goes back to audio / CV, and
     the jack and CV work as before.
  6. Save the project, load another, load it back: FX III/IV keep their effect, controls and sends.

## Build 8.5 / 0.8.5 — 2026-10-28 (tasks 2731–2733) — pending Will's device check

Release **`20261028-204325-pvascuql`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`c9a5d9a`** (`task/2733` = #2732's `7ac1147` plus the #2733 review, on Build 8.4
`task/2730` `b57d838`), SDK **`6ff4883`** (open-xy `task/2733` = Build 8.4's `5e646fb` plus VERSION
**0.8.5**), pinned core `32b257d`. Boot label **DEVBOY 0.8.5-1.2.0**. No other xyboy or open-xy task
branch was delivered after Build 8.4, so nothing else was merged. Only Viper's screen changed: its
audio, controls, presets and machine numbers (engine 49 / page 97) are the same as 8.4, and every
other machine is bit-identical. It recovers Build 8.4 (`f6e31e2`) and every earlier release.

- **Viper's screen is Shard storm, in black and white.** Will (task 2729): "I like snakey, I like
  diamonds … I want it to be black and white … explore … how we could represent this noise osc
  really nicely". He picked **Shard storm** from #2731's studies ("Ship it! Have drive make things
  thicker"); #2732 built it and #2733 reviewed it at device size.
  - Twelve single diamonds taper from the tail to an arrow head; every third one is solid. The
    wave's swell travels along them toward the head.
  - The noise is three rings of mirrored shards above and below each diamond. They open where the
    noise gate opens (Buzz, Mod, Floor), so a sine lets shards out only on its upper half and a
    square chops them in blocks. Tone turns coarse grey shards into fine white ones.
  - **Drive** thickens every line and shard in four steps and fattens the diamonds.
  - **Filter** acts on the body only: closing it on a saw or square rounds the swell and dims the
    diamonds by up to four greys, while the shards stay as bright as before. A plain sine does not
    change, because the filter does nothing to it either. Most of the change is in the bottom half
    of the knob, as with the sound.
  - A note lights the ribbon from the head back and pops the head forward on a quick spring.
  - Four neutral greys and black; no green, orange or tint. The old nested facets, rotating cores
    and tail tip are gone.
- #2733 review fixes on top of #2732: Filter made visible (the dimming; before it changed about
  0.3 % of the screen), the solid diamonds actually drawn (the artwork had no fill, so the device
  would have drawn them hollow), and the greys made neutral (they had a warm tint).
- Checks:
  - `bin/sdk test` passes for all 13 xyboy machines. Viper's audio digests are unchanged, and new
    display checks cover Filter dimming a saw or square but not a sine or the head.
  - `bin/xyemu compare machines/viper --poly 8 --blocks 100`: native and host bit-identical; voice
    cost unchanged (mean 9,970, max 10,651 cycles per voice block).
  - `bin/perf-deep --check all`: every fingerprint bit-exact. Rebaselined on purpose: Viper's
    display cases (peak/mean 11,624 / 10,141 cycles, was 25,284 / 19,939 in 8.4) and the
    `mirror:viper` screen-mirror stream (394,620 / 350,588, was 490,911 / 443,263). All voice
    fingerprints and every other machine and stream are unchanged.
  - Renderer stress (`tools/viper/renderer-stress.py`): 580/580 cases, 4,060 frames, peak 5.81 M
    of the 6.66 M-cycle frame. Headers fit (widest 52.9 px of 54).
- **Device checks for Will:**
  1. Open a Viper track at its default (Viper Sub) and play a note and a chord. The ribbon should
     light from the head back, the head should pop and settle, and nothing should flicker or smear.
  2. Turn **Buzz** and *Floor* up and down: shards should fan out from the diamonds and pull back.
     Turn *Tone* (Shift + Wave) end to end: chunky grey shards at 0, fine white ones at 100.
  3. Turn **Drive** from 0 to 100: every line and shard thickens in four steps.
  4. On **Buzz Saw** or **Square Fizz**, hold a note and turn *Filter* (Shift + Drive) from 100 to 0:
     the diamonds dim and calm down while the shards stay bright, matching the saw rounding off
     under unchanged fizz. On **Viper Sub** (a sine) the diamonds should barely change.
  5. Check the solid diamonds (every third one) show as solid on the panel, and that the screen is
     pure black and white with no tint.
  6. Optional: with the screen mirror at /screen/, the Viper screen should mirror at full rate.

## Build 8.4 / 0.8.4 — 2026-10-28 (task 2730) — pending Will's device check

Release **`20261028-140804-1yj4blwi`** (live at https://<tailnet-host>:8461/, hosted on the attached 2TB_WD
drive), xyboy **`f6e31e2`** (`task/2730`, on the published Build 8.3 `task/2726` `c11ff30`), SDK
**`5e646fb`** (open-xy `task/2730` = `2f8877a` plus VERSION **0.8.4**), pinned core `32b257d`. Boot
label **DEVBOY 0.8.4-1.2.0**. No other xyboy or open-xy task branch was delivered after Build 8.3, so
nothing else was merged. Only Viper changed: its audio, screen, presets and default. Machine
numbers are unchanged (engine 49 / page 97). It recovers Build 8.3 (`adba1fe`) and every earlier release (27 variants). The browser and the independent GNU/Python checks passed all 197 selections. The loopback and tailnet servers serve the same `kit.json`. Publish log:
`/Volumes/2TB_WD/OPXY-SDK/private/work/2730/publish.log`.

- **Viper Filter is a low-pass on the tonal wave only. 0 is fully closed, 100 is fully open, and
  the default is 100.** Will (task 2729): "at 0, hard lpf at the lowest setting; at 100, full open
  LPF at the highest setting; the lpf should ONLY effect the tonal wave and NOT the noise osc. noise
  OSC stays unfiltered, this is a way to tame squares and saws; default to 100".
  - **Placement:** the wave, then Drive, then Filter, then the noise joins. The noise layer (white
    source, Tone, Floor, Buzz and the gate) is the same samples at every Filter value. The
    modulator still reads the unfiltered wave, so a square chops the noise as hard at 0 as at 100.
    Filter sits after Drive, so 0 also tames what Drive adds. (Build 7.2 had it before Drive.
    Build 8.2 had it after the mix, where it also darkened the noise.) If you would rather have
    it before Drive, say so.
  - **Range:** at 100 it is out of circuit. Viper's audio and screen are then bit-identical to
    Build 8.3 with its Filter at 0. Coming down, the cutoff falls an octave every tenth of the knob,
    from 1024× the note to the note's fundamental at 0 (24 dB/oct, key-tracked). At 0 a saw's 2nd
    harmonic drops from −6 to −22 dB and a square's 3rd from −9.5 to −38 dB. A fully driven saw's 2nd
    and 3rd drop to −31 and −39 dB. The fundamental stays within 1 % on every key from 27.5 to
    440 Hz.
  - **Presets:** Viper Sub, Chop LFO and Clean Sub are at 100 and sound exactly as in 8.3.
    - **Buzz Saw** is at 50: the saw keeps its edge, and only Drive's grit above 32× the note is
      shaved.
    - **Square Fizz** is at 30: the square body rounds to a hollow sub, so the untouched fizz
      stands out.
    - **Dark Rumble** is at 10: the driven triangle becomes close to a pure, dark sine rumble.
  - **Saved projects:** the parameter keeps its slot, and its meaning is reversed. A project saved
    with the old Filter at 0 (open) loads with Filter at 0, which is now fully closed. Turn it up to
    100 to get the old sound. The SDK has no parameter migration, so none was invented.
  - **Screen:** the swell rounds toward a sine as Filter closes. The noise satellites no longer
    react to Filter: Build 8.2's draw-in and darkening are gone. At 100 every frame matches Build
    8.3's at its Filter 0.
- Checks:
  - `bin/sdk test --machine machines/viper` passes. `tests/sound.cpp` covers the new direction,
    noise invariance (2.59 M samples identical across six noisy settings × three notes × four Filter
    values), taming, no step (leaving 100 is −47 dB at 27.5 Hz and below −76 dB from 55 Hz), a sine
    passing unchanged, the level on every key, and 100 = 8.3's 0 via `tests/compat.h` digests (3^7
    grid × 5 notes, plus 300 random settings with glide and retrigger, plus 3^7 screen
    combinations).
  - `bin/xyemu compare` gives bit-identical native and host output (poly 8).
  - ISS cost: 14.6k cycles at worst (Filter at 0, every other control at maximum, first block),
    the same as 8.3's 14.6k. The default is 10.0k, and 11.2k with Filter in circuit.
  - perf-deep: a deliberate Viper-only rebaseline, after which 99/99 cases are bit-exact. 53
    fingerprints changed: every case with Filter below 100 or at the old 0, plus the re-voiced
    presets. Every mirror stream is unchanged.
  - The renderer stress test passes all 576 cases.
  - A host-rendered MP3 is in the task 2730 thread: Buzz Saw, Square Fizz and a driven square,
    each sweeping 100 → 0 → 100.
- **Device checks for Will:**
  1. On **Buzz Saw** and then **Square Fizz**, hold Shift and turn Drive (that is Filter) from 100
     down to 0. The saw or square body should round to a clean sub with no jump, and the fizz should
     stay exactly as it was. Turn it back up to 100: no click.
  2. A new Viper track should start with Filter at 100, and Viper Sub should sound as it did in 8.3.
  3. Load a project saved before 8.4 with a Viper on it. Its Filter now reads the other way, so turn
     it up to 100 if the old sound is wanted.
  4. CPU meter with eight Viper voices at Filter 0, every other control at maximum.

## Build 8.3 / 0.8.3 — 2026-10-28 (task 2726) — pending Will's device check

Release **`20261028-092313-_q1u4gbu`** (live at https://<tailnet-host>:8461/, hosted on the attached
2TB_WD drive), xyboy **`adba1fe`** (`task/2726` = Reese's screen change merged with the published
Build 8.2 `task/2725`), SDK **`2f8877a`** (open-xy `task/2726` = 2725's `c3cabf7` plus VERSION
**0.8.3**), pinned core `32b257d`. Boot label **DEVBOY 0.8.3-1.2.0**. Will (msg 21845): "make sure
you get your work and task 2725s deployed when you go live". Build 8.2's Viper Filter change is
included unchanged. Compared with the 0.8.2 kit, only Reese's display, screen and registration data
and the startup label differ. Reese's audio object, presets and machine numbers (engine 40 / page 88)
are unchanged. It recovers 0.8.2 (`219868f`) and every earlier release (26 variants), and the browser and independent GNU/Python checks passed all 197 selections. The loopback and tailnet servers both serve the same `kit.json`. Publish log: `/Volumes/2TB_WD/OPXY-SDK/private/work/2726/publish.log`.

- **Reese Drive and Noise draw on the sum line.** Will: "drive should make lines thicker and
  shakier, not add orange dots", "noise should make the lines more staticy or something, not just
  to random snow", "tighten up the interactions here until they are on the level of a teenage
  engineering motion designer".
  - **Drive** makes the sum line heavier, from 2 px to 7 px, closing its hollow into a solid bar.
    It also makes the line tremble like a pinned string, harder on a note, with a jolt on each note.
  - **Noise** puts two-edged static on the line, up to 7 px, with a fresh pattern about 32 times a
    second. It breathes with the note and the beat.
  - The source ribbons, the sub's dots and the Squash clamps stay steady.
  - Notes land in two frames with one quick overshoot.
  - Grit's fake serration is gone, and there is no orange on the screen.
  - See [reese.md](machines/reese.md#the-screen).
- Checks:
  - `bin/sdk test` passes for reese and viper.
  - All 87 Reese audio cases are bit-exact.
  - perf-deep has 99/99 for reese and viper after the deliberate Reese display rebaseline
    (12 display cases plus `mirror:reese`); every other mirror stream is unchanged.
  - The 541-frame native ISS tour is byte-identical to the host. Its display peak is 50.3k cycles,
    and perf-deep's peak is 45.8k (was 40.9k).
  - In the stock polygon probe, the sum costs at most 841k modelled cycles (547k before), and the
    worst frame is 1.97M (1.68M before), against a 6.66M budget.
  - Media are in the task 2726 thread: a before/after sheet and a 60 fps clip.

## Build 8.2 / 0.8.2 — 2026-10-28 (task 2725) — pending Will's device check

Release **`20261028-091126-_aigvo_e`** (live at https://<tailnet-host>:8461/, hosted on the
attached 2TB_WD drive), xyboy **`219868f`** (`task/2725`, on the published 0.8.1 rollup `task/2724`),
SDK **`c3cabf7`** (open-xy `task/2725` = `58087ca` plus VERSION **0.8.2**), pinned core `32b257d`.
Boot label **DEVBOY 0.8.2-1.2.0**. Compared with the 0.8.1 kit, only Viper's `voice.o`, `display.o`,
presets and preview and the startup label changed. Machine numbers are unchanged (engine 49 / page
97). It recovers the 0.8.1 rollup (`b4b9f13`) and every earlier release (25 variants); 197
selections were verified. Publish log: `/Volumes/2TB_WD/OPXY-SDK/private/work/2725/publish.log`.

- **Viper Filter low-passes the whole tone.** Will: "It seems like it is high passing the tone -- I
  need it to low pass the tone". Build 7.2's Filter low-passed only the oscillator; the white noise was
  never filtered. On a host render of Buzz Saw at 55 Hz, Filter 0 → 100 cut 100 Hz–1 kHz by up to
  20 dB but moved everything above 1 kHz by only about 2 dB. On Square Fizz the brightness centroid
  rose (1,383 → 1,519 Hz). On the default sine patch it did nothing. The Blackfin build is bit-identical
  to the host, so the device did the same. Filter now runs **after the mix**, on the sub with Drive and
  the noise together. It is still 24 dB/oct, follows the note and holds the sub's fundamental level.
  The range is now 1024× → 1× the note, an octave per tenth of the knob, with the exact one-pole
  coefficient. The bottom of the knob is open, so leaving 0 makes no step. Buzz Saw at 55 Hz:
  centroid 1,016 Hz (0) → 204 (25) → 82 (50) → 49 (100), with the sub within 0.5 dB throughout.
- Presets: Buzz Saw 25 → 20, Square Fizz 35 → 20 and Dark Rumble 60 → 50. Filter now also takes
  off the fizz, and the old values dulled it.
- Screen: as Filter closes, the noise satellites draw in and darken, as the noise does. At Filter 0,
  every frame is bit-identical to 0.8.1.
- Checks: host sound tests (new: Floor's noise falls steadily to nothing, no step as Filter leaves 0, a
  driven buzzing saw loses its fizz while the sub stays), `bin/sdk test` with preview, renderer stress
  576/576, `bin/perf-deep --check viper` rebaselined (every Filter-0 case unchanged), ISS = host
  bit-identical. Worst voice block 14,603 cycles (aim 15k); 12.6k with Filter on.
- **To check on the device:** on Buzz Saw or Square Fizz, Shift + Drive (Filter) 0 → 100 should
  darken the whole sound smoothly: the fizz first, then the buzz, leaving only the sub at 100. There
  should be no jump as it leaves 0.

## Published installer rollup / 0.8.1 — 2026-10-28 (task 2724)

Will: "Let's keep both of these as is. Don't ship a new version. Make sure everything else
gets rolled up into the installer" (Maul and Viper). The redesign tasks 2719–2722 are canceled;
existing concepts and review files remain available. Will subsequently requested Hoover’s Drive
update and explicitly authorized publication (message 21821: "publish plz"). **This rollup is
now live**, still version **0.8.1**, with no device installation.

Release **`20261028-083127-fp78emol`**, xyboy **`b4b9f13`**, SDK **`58087ca`**, pinned core
**`32b257d`**. The service and `private/current` point to
`/Volumes/2TB_WD/OPXY-SDK/private/releases/20261028-083127-fp78emol`. The attached drive must
remain mounted. `bin/publish-kit --release-root` retains the 23 GiB start / 20 GiB final
reserve on the chosen volume, the shared publish lock, layout checks and service rollback.
The previous internal release is preserved.

- Integrated source: xyboy `task/2724`, merge `2376970` = `task/2716` (`6e76669`) plus
  `task/2717` (`a6c89ad`, approved 808lab Transfer tracer); unchanged SDK `58087ca` (VERSION
  **0.8.1**), pinned core `32b257d`. Includes Build 8.1's Rupture seismograph, Build 8's Hoover
  Raked map and named presets, and all earlier delivered improvements. The same task then
  updates Hoover Drive (`a642a3e`) to zoom the grey grid up to 20% and thicken its dark seams, per Will
  message 21809; its orange shading is removed. Audio, controls and presets are unchanged.
- Maul and Viper retain their current code, controls, DSP and artwork. The assembled kit's
  changes are limited to 808lab and Hoover display data. Both audio objects remain identical.
  Every machine number/layout is unchanged.
- Standalone installer and build evidence are outside Git at
  `/Volumes/2TB_WD/OPXY-SDK/private/work/2724/hoover-update/`: `kit/opxy-builder.html`,
  `build.log`, `rollup-verification.json`, Drive sweep media and renderer/performance results.
  The initial pre-Hoover installer and merge-audit reports remain in the parent directory. Outputs and temporary files use the
  attached disk because the internal disk is below the publication reserve. Publication was
  subsequently authorized and rebuilt through the publisher on the attached drive.
  `../publish.log` and `../publication-verification.json` record the deployment checks.
  Previous releases/recovery files remain untouched.
- The previously attached installer, current live kit and all **22** earlier recovery variants
  are retained (24 recovery variants in total). The 808lab and Hoover machine checks passed.
  The kit export verifies native/browser linking, firmware reconstruction, assets, ZIP contents,
  named presets and recovery in ordinary and optimized Python modes before naming the HTML.
- Both normal and optimized release checks passed all **197** selections, with all 24 recovery
  variants recognized. The served kit’s current machine data matches the reviewed attachment
  exactly; recovery payloads match after resolving shared object bytes. Only Hoover and 808lab
  display/screen/registration objects differ from the previous live kit. Loopback and tailnet
  HTML, kit, screen app and referenced entry assets were verified byte-for-byte.
- Physical-device review of Transfer and Hoover Drive zoom is pending. Use this published
  source as the baseline for the next change rather than an older registered branch.

## Build 8.1 / 0.8.1 — 2026-10-28 (task 2716) — pending Will's device check

Release **`20261027-224549-mif0fidv`**, xyboy `task/2716` (Build 8's `task/2713` merged in), SDK
**`58087ca`** (open-xy `task/2716` = Build 8's `afafbae` + VERSION 0.8.1). Boot label
**DEVBOY 0.8.1-1.2.0**. Machine numbers unchanged (Rupture engine 45 / page 93). Includes all of
Build 8 below. Recovers Build 8 and every earlier release.

- **Rupture screen: the seismograph.** Will: "come up with 15 new animations for this and we'll
  pick a winner. the current one I do not like at all". He picked "love Seismograph" from 15 live
  studies. A pen on an arm writes the voice onto paper scrolling left at 160 px/s, about 2.3 s of
  history. Each strike of the gesture is a burst: Tear sets its height, Strike its length, and
  Pattern its rhythm (Ring bursts once, then keeps ringing). After each burst comes the comb's
  ringing tail: Metal sets its depth and how long it lasts. Heat turns the newest trace and the nib
  orange after a strike, and thicker when hotter. Hollow plus draws a double line, Body sets the
  burst grain and ring rate, and Sub swells the baseline. Display only: Rupture's audio is
  bit-exact, `display()` costs 5.3k mean / 6.0k peak ISS cycles (was 7.2–8.5k), native frames match
  the host, and the stock rasterizer draws all 432 stress poses. See [rupture.md](machines/rupture.md).
- **To check on the device:** pick **Rupture** and play notes. The paper should scroll steadily and
  each note should leave a spike burst with a ringing tail. Turn Tear (bursts taller), Metal (longer
  tail) and Heat (orange ink after a strike). Shift + Metal is Hollow: pos gives a double line. The
  heaviest corner (Strike 1.2 s, Tear 100, Body x8, Hollow pos, Heat 24 dB) may draw at about
  40 fps; tell me if the screen looks choppy anywhere else.

## Build 8 / 0.8.0 — 2026-10-28 (tasks 2710–2713) — pending Will's device check

Release **`20261027-223817-3smmswpn`**, xyboy **`062d5d9`** (`task/2713`, on Build 7.2's `task/2715`
and Build 7's `task/2709`), SDK **`afafbae`** (open-xy `task/2713`, VERSION 0.8.0, with `task/2710`'s
preset fix and `task/2712`'s zero-width palette strokes). Boot label **DEVBOY 0.8.0-1.2.0**. Machine
numbers unchanged (Hoover engine 41 / page 89). 197 selections verified in both profiling modes; 21
recovery kits. The live kit recovers the Build 7.2, 7.1, 7 and Build 3-era OS files and stock exactly
(`work/2713/recover-check.mjs`). No device installation was performed.

- **Hoover screen: the Raked map** (Will, #2710: "Let's fix the art. It's not great. Find a really
  efficient way to represent the same type of wall of sound idea"; study 09 picked in #2712). A
  16 × 8 carpet of filled cells in perspective replaces Build 7's 224 moving stripes: the front
  edge is now, older sound recedes for about 1.6 s. Brightness is the voice's modeled energy
  (`shape.h` harmonics and layer levels), not a measured spectrum. Morph and Stack change the
  pattern; Dive slides it with each note's swoop (solid caret = now, hollow = next start);
  Ensemble blurs neighbours; Noise brightens the high-end cells; Squash flattens the peaks into
  an even field; Drive turns one to three front rows orange. Display 28.5k peak / 20.8k mean ISS
  cycles (Build 7 60.0k / 35.6k). Hoover's audio is bit-exact with Build 7. See
  [hoover.md](machines/hoover.md).
- **Named presets are published** (Will, #2710: "I dont think presets are publishing"). The builder
  now writes each instrument's named presets as `content/presets/<machine>/<slug>.json` beside
  `default.json` (106 presets across the instruments), and the kit check verifies each file.
- **Viper** is as in Build 7.2 (oscillator Filter, Build 7 art). No other machine changed; every
  other machine's audio and display are bit-exact (`bin/perf-deep --check all`).
- **To check on the device:**
  1. Pick **Hoover**, open its preset list: **Mentasm, Dominator, Rising, Pad, Warehouse** should
     appear beside the default. Load each and check the knobs: Mentasm 62/72/+7st/55, Dominator
     55/42/+2st/45, Rising 70/85/−13st/60, Pad 82/100/0st/85, Warehouse 62/80/+7st/60 with Noise 35,
     Squash 60, Drive 50. Spot-check another instrument's named presets (Reese **Filth**, Wavestack
     **Wah Pad**).
  2. Hoover's screen draws as a solid grey field receding upward and moves smoothly at full rate
     while you play: no tearing, missing cells or stutter, including chords with Ensemble and
     Noise/Squash/Drive up.
  3. Each control reads: Morph/Stack change the column pattern, a Dive note slides it, Shift + Stack
     (Noise) brightens the right side, Shift + Dive (Squash) evens the field, Shift + Ensemble
     (Drive) warms the front rows orange.
  4. Hoover sounds exactly as in Build 7 (same presets, same projects).
  5. CPU meter with Hoover Pad chords on screen, compared with Build 7.

## Build 7.2 / 0.7.2 — 2026-10-27 (task 2715) — pending Will's device check

Release **`20261027-220525-c5gde160`**, xyboy **`7d3719f`** (`task/2715`), SDK **`2abe0be`** (open-xy
`task/2715`, VERSION 0.7.2). Boot label **DEVBOY 0.7.2-1.2.0**. Only Viper changed; engine 49 / page 97;
recovers Build 7.1 (`5f9d440`) and every earlier release.

- Will on Build 7.1: "back to the old art. I want the filter to be global on the osc just the noise
  is independent from the filter. and if the drive was previously global it still should be."
- **Screen:** Build 7's green diamond art again (display, artwork and thumbnail as Build 7; Filter
  rounds the drawn wave toward a sine). The calm black-and-white version is retired; new art ideas
  are task #2718.
- **Filter** now runs on the oscillator itself, before Drive and the noise's modulator: the sub and
  the wave that plays the noise's level are both filtered, the white noise is not (a square's hard
  gate becomes a rounded swell). **Drive** is as in Build 7: it saturates the sub alone (it never
  touched the noise). ISS voice peak 15,424 cycles (Build 7 15,687).
- **To check on the device:** Shift + Drive shows Filter 0–100; on a saw/square both the sub and the
  buzz's chop round off as it rises, while the hiss keeps its colour; the screen looks as in Build 7.

## Build 7.1 / 0.7.1 — 2026-10-27 (task 2715) — pending Will's device check

Release **`20261027-213546-17c1zk_v`**, xyboy **`5f9d440`** (`task/2715`, on Build 7's `task/2709`), SDK
**`59d59f9`** (open-xy `task/2715` = Build 7's `6899971` plus VERSION 0.7.1). Boot label
**DEVBOY 0.7.1-1.2.0**. Only Viper changed; machine numbers unchanged (engine 49 / page 97); recovers
Build 7 (`08161d9`) and every earlier release.

- **Viper Filter** (Will: "instead of squash, make a knob that filters the sub osc 0-100"): Drive's
  alternate is now **Filter**, a 24 dB/oct low-pass on the sub alone (after Drive; noise untouched),
  cutoff following the note from 128x its pitch (0 = off) to the fundamental (100), level held.
  Squash is gone. Presets: Buzz Saw 25, Square Fizz 35, Dark Rumble 60, others 0. ISS voice peak
  14,720 cycles (Build 7 15,687).
- **Viper screen** (Will: "calmer / classier ... black and white ... polish of the original opxy
  synths"): greys only, slender nested diamonds, noise as concentric halos instead of the 30 Hz
  sparkle, slow drift, one ring per note. 67 nodes; display 17,399 cycles worst (was 24,997); mirror
  598k cycles/present (was 491k). Stock-rasterizer stress 576/576; native ISS frames = host frames.
- **To check on the device:** the halos and facets draw and move smoothly in greys; Shift + Drive
  shows Filter 0–100 and a saw/square sub rounds off as it rises (a sine shouldn't change); the CPU
  meter with a few Viper voices and Filter up. Projects saved with Viper's Squash load that value
  as Filter (same slot).

## Build 7 / 0.7.0 — 2026-10-27 (tasks 2703–2709) — pending Will's device check

Release **`20261027-193914-bcn6vr7b`**, xyboy **`08161d9`** (`task/2709`), SDK **`6899971`** (open-xy
`task/2709` = `task/2705` on Build 6's `5696257`, plus VERSION 0.7.0). Boot label
**DEVBOY 0.7.0-1.2.0**. Machine numbers unchanged (publisher layout check); 18 recovery kits
(Build 6 `854691f` added). No device installation was performed.

- **Hoover** (#2706, #2709): the rotor is replaced by a scrolling spectral wall computed from the
  voice's partials and controls (not measured audio). #2709 made energy strokes bolder (1.75–5 px).
- **Viper** (#2707, imported uncommitted by #2709): nested diamond facets, thin tail → crowned head,
  mirrored satellites. Stock-rasterizer stress 576/576.
- **Reese** (#2708): source-wave ribbons (outer pair, beating pair, centre/octave, sum) over sub dots.
- **FX III / FX IV** (#2705): builder option **auxfx**, off by default. Shift + aux 5 / aux 4 opens the
  FX picker; choosing an effect makes the audio track FX III (fed by the existing audio-out send)
  or the CV track FX IV (own sends on its M2 page); re-choosing the same effect restores the stock
  role. ISS: stock roles bit-exact with the option on; buses isolated; switching settles; +1.8–7.7 %
  of the audio block for one or both extra effects. [auxfx.md](auxfx.md) lists deviations.
- Evidence (#2709): all audio/voice/FX/full-OS scene fingerprints bit-exact; display goldens changed
  only for the three screens (`0f086bd`, `9e6f9c4`); native ISS frames = host frames; mirror Hoover
  760k cycles/present (11.4 % of a frame), Reese 518k, Viper 491k. `$OPXY_PRIVATE/work/2709/`.
- **To check on the device:** the three screens move smoothly (Hoover redraws every node each
  frame); FX III/IV build with **auxfx** on: CPU meter with a heavy scene, the audio-out jack silent
  while aux 5 is FX III, saving/reloading a project with FX III/IV and loading it on a build
  without the option, a new effect's starting values, p-locks/automation on FX III/IV controls.

## Build 6 / 0.6.0 — 2026-10-27 (task 2700) — pending Will's device check

Release **`20261027-170624-yrcoip8_`**, xyboy **`854691f`** (`task/2700`), SDK **`5696257`** (open-xy
`task/2700`, on `task/2701`). Version **0.6.0**: the boot screen reads **DEVBOY 0.6.0-1.2.0**
(Will: "devboy" instead of "open", with versioning). The fork's versions now count up per
release (0.6.0 = Build 6); earlier releases keep OPEN so their packages still verify. The
builder now carries up to 32 recovery kits (17 now: every release back to Build 1).

- Will on Build 5.1: Viper's snake "worked!"; "the wave names over run their spot and block
  other ui elements". A header value has ~55 px of the 20 px header font. New
  `tools/screens/headers.py` measures every machine's header strings, calibrated from the photo.
  Fixed: Viper (nearest shape name only), Maul/Rupture (100–994 ms as `.10s`–`.99s`; jab,
  o-ah/a-eh/e-ye, neg/pos), Patchboy (5th, all, bc+t, drp2), Wavestack/Wavefile (lp+/pmp/1x+,
  Depth without %, factory labels Anlg/Pwm/Vox/Swp/Grwl/Glas, imported labels cut to fit).
  Hoover, Reese, 808lab and Spectral already fit. **To check:** no value runs into the next title.

## Build 5.1 — 2026-10-27 (task 2700) — pending Will's device check

Release **`20261027-164625-zdv8fafy`**, xyboy **`b1762d7`** (`task/2700`, on `task/2701`), SDK
**`0f4d3df`** (open-xy `task/2701`, the same content as Build 5's `91298d7`). Only Viper's artwork changed.

- **Viper**: Will on Build 5: "the center line stays straight. everything else seems to work"
  (photo). Head, sparks and rattle moved, but the snake's outline never reshaped. Its authored
  return edge sat 1/8 px from the top edge, so the stock SVG parser merged the points. Now
  1 px apart; Maul and Rupture use 0.5 px and reshape. Reinstall the whole ZIP
  (`content/display/viper.svg` carries the fix).

## Build 5 — 2026-10-27 (tasks 2696 + 2700 + 2701) — pending Will's device check

Release **`20261027-162534-65e3sru1`**, xyboy **`32ccc18`** (`task/2701`, on `task/2700` on `task/2696`),
SDK **`91298d7`** (open-xy `task/2701`, on `task/2696`), core `32b257d`, at
https://<tailnet-host>:8461. 18 machines (12 xyboy + 6 core); every published
engine/page number unchanged. Build 4 (`2f48484`), the #2677 release (`2e20e20`) and every OS file
they recognized (back to Build 1) still recover. Task 2700's own publish was cut off when its
worker exited, so this is the first release with Build 5's perf work and Viper.

- **Mother Ducker LFO types** (#2701, every build): on an instrument track's M4 page, Shift + M4 →
  **mother** (bus 1–8, gain) or **ducker** (thr, ratio, atk, rel; Shift: bus, depth). A ducker
  compresses its track by the loudest mother on its bus; page meters key level, threshold and gain
  reduction. [Recipe](recipes.md#mother-ducker-lfo-page); SDK `docs/motherducker.md`. ISS
  (`tools/motherducker-probe.mjs` on this release's OS): bit-exact vs stock without them, ducking
  and release to exact unity, bus isolation, page/Shift row/detents/preset names; full-OS scenes
  bit-exact, +~450 cycles/block idle, +~3k for one mother + one ducking ducker (0.5 % of the block).
  **To check on the device:** the page draws (text, meters, threshold tick), Shift + M1/M2 edit
  bus/depth, the meters move with the kick, presets/projects keep the types.
- **Viper** (#2700): wave-gated white noise over a clean sub ([recipe](recipes.md#viper)).
- **Deep perf** (#2689–#2696): voice peaks −18…−80 % (Patchboy −80 %), display peaks up to −85 %,
  OTT −50 %, Compactor −73 %, all bit-exact; [before → after](perf-deep.md).

## Build 4 — 2026-10-27 (task 2687 round-up) — pending Will's device check

Release **`20261027-092034-14d6k8f4`**, xyboy **`2f48484`** (`task/2687`), SDK **`0e8b21d`** (open-xy `task/2687`),
core `32b257d`, at https://<tailnet-host>:8461. All 17 machines (11 xyboy + 6 core)
with engine/page numbers unchanged from the previous release. The previous live release
(`20261026-211524-lscy21hs`, xyboy `2e20e20`, the #2677 Maul bevel build) and every OS file
it recognized (back to Build 1) still recover to stock. [Merge-loss audit](roundup.md): nothing
from any task branch was lost; nothing needed restoring.

New since that release — task 2682's fixes, which were never published before:

- **Wavefile and Spectral knobs work** and save: SDK `sample_parameters` service hooks stock's
  sampler predicate at its three callers (turns were written only to the live vector, and
  presets/track validation reset parameters 0–7 to 0.5).
- **Spectral no longer ends in "Sample failed"**: only the machine a track's sample is assigned
  to prepares it (Wavefile was declining Spectral's WAVs, and Spectral analysed Wavefile tables).
- **Less CPU, same sound** (Blackfin ISS, ideal memory; audio bit-exact, frames pixel-exact):
  voice peaks 808lab −54 %, Reese −27 %, Hoover −26 %, Maul −11 %, Wavestack −8 %, Rupture −7 %;
  Spectral bell analysis −57 % and voice mean −15 %; display peaks Wavefile −55 %, Wavestack
  −51 %, Reese −32 %, Hoover −39 %, Maul −19 %, Rupture −17 %.
- **Smoother screen mirror** (`/screen/`): pipelined tile encoding, no rescans while the USB ring
  is busy, and no 300 ms hold restart on incomplete animation bursts.

Details: [review-2682.md](review-2682.md), [review-spectral-2682.md](review-spectral-2682.md).

## Build 3 live-note display follow-up — 2026-10-26 — accepted by Will

Will requested live note-tracked rings before closing (#2659 message 21234).
SDK drawing ABI 3 appends `highest_note` to the public input. Native reads the
existing per-track gate map; browser NoteActivity uses the same highest-held-note
rule. ABI 1/2 previews retain their original storage. No firmware hooks, audio
callbacks, shared-memory publication, engine/page identities or parameter indices
change. Reese uses that note in its existing beat calculation, retaining it through
release and resetting to MIDI 36 on a track change. The reference-Hz header stays.

The screen now follows played notes; continuous glide, bend and oscillator tuning
remain absent from this GUI gate snapshot. Chords choose the highest gate. This
is explicitly a note illustration, not telemetry from an individual audio voice.
Reese audio is byte-identical to #2669 (22 compatibility cases); no further saved
sound change. Native/host match all 810 display frames; max 99,562 cycles/frame.
SDK public checks pass normal/-O (206 Python, 10 private-fixture skips; 98 browser
tests). First check hit the existing macOS /var versus /private/var temp-path test
assumption; rerun using the task's private TMPDIR passed.

**Device review accepted:** Will replied “awesome work thx” to the focused install
and live-ring review request (#2659 message 21244, answering 21243). This closes
the requested review after his initial “worked! great job” (21215). No CPU readings
or individual glide/storage test results were reported. The documented gate-map
limits remain; no further code or firmware change was requested.

Published release **`20261026-144628-ydy28lj5`**, xyboy **`79dbb4b`**, SDK
**`fb5d635`**, at https://<tailnet-host>:8461. All eight machine SDK tests
pass. Native/personal publication verifies 121 selections in normal and optimized
Python, both profiling modes. Shipped Reese WASM ABI 3 follows MIDI 24/36/48 and
chord releases. Chrome's OS download equals the Node build; initial Build 3,
audio-keytracking Build 3 and Build 2 recover exactly to stock. All 14 identities
remain fixed. Total allocation 1,161.1 KiB; default eight 648.1 KiB. Disk 30 GiB free.


## Build 3 — 2026-10-26 — initial device review passed; Reese revision pending

Initial published source: xyboy `67284ac`, SDK `0f1a417`, both on `task/2659`.
Release `20261026-133820-pc188oj1`, https://<tailnet-host>:8461.
Machine merge `c70b46b`, SDK storage/core base `4987962`. Ordered merges: #2662 (Wavestack + sub + Wavefile), #2664
(Maul + Rupture), #2658 (Reese + Hoover), #2652 (publisher), #2651 (plan).
No merge conflicts. All existing machine identities remain requested exactly as in
the live layout; Wavefile adds engine 47 / page 95. The publisher checks every
existing number before switching the service. Will replied “worked! great job” to the
install/review request (#2659 message 21215). No per-machine CPU readings or
detailed storage-test results were supplied; those individual checks remain unconfirmed.

[Build 3 review card](build3-whats-new.md) gives the install and storage steps.

| Machine | New screen and mapping | Integrated display max, cycles/frame |
|---|---|---:|
| Wavestack | Flipbook of real cycles, fanned unison, blue filter lid/lane, sub beads; corrected Rate units and high-end LFO overflow | 192,394 standard stress; **223,068 Pump Pad alternates** |
| Maul | Floating white fangs and yellow eye slits, note chomps, Crush cracks/squint; Motion milliseconds, vowel/Shape labels, Sub percent | 41,988 |
| Rupture | Struck harmonic comb, opposing Tear sweeps, Heat tips, Body spacing; Strike milliseconds, Sub percent, short Pattern labels | 34,647 |
| Hoover | Stacked turbine, Dive altimeter, Ensemble sway, shared dirt clamps/heat; Dive semitone mapping and smooth dirt controls | 76,043 |
| Reese | Beating slip rings, stationary sub hub, Drift axis motion, shared dirt; continuous Stack mapping and Drift overflow fix | 89,889 |
| Wavefile (new) | Same flipbook reading a storage-prepared table, file name and explicit loading/error states; Mode replaces Table | 193,513 prior full stress; integrated ready animation 92,010 |

These are ideal-memory Blackfin ISS results on the GUI core, not device CPU readings.
The largest integrated display observation (Pump Pad) is 3.35% of a 60.06 Hz GUI
frame. All 2,250 standard default/stress frames across the five screens, plus 210
Pump Pad frames and 120 Wavefile frames, match the host build with no invalid frames.
All eight machine SDK tests pass. The full-polyphony review passes all 167 cases
(seven synths, eight voices each, defaults and all control endpoints/midpoints);
every native audio comparison is bit-identical to the host. Maximum cycles per
voice block: Hoover 37,788; 808lab 36,911; Maul 17,942; Patchboy audition 51,042;
Reese 35,720; Rupture 21,121; Wavestack 22,671. These omit the stock mixer,
track filters/FX and hardware overhead. Fresh audits and idle/attack/held sweep sheets
are under `docs/screens/audit/` and private `work/2659/`.

**Saved sounds:** Maul is bit-identical. Wavestack keeps filter modes and factory
presets, but the new nine-choice LFO control gives a sub to previously unused
positions within the old off/loop/once buckets; see its exact boundary table.
Rate above 99.15% with the filter engaged now reaches the intended ~20 Hz.
Hoover/Reese intermediate Noise, Squash and Drive values change; Squash at full
changes too (Warehouse/Filth affected). Reese Stack changes away from 0/50/100%,
and wide Drift no longer overflows above ~10.8 Hz. Rupture Tear > 0 eases the saw
back into phase with its clean sub after a strike; its three presets have a more
consistent low end. Tear 0 and Ring retain their old behavior. Parameter ids,
order and stored values remain unchanged. See the machine docs for exact details.

**Audit dispositions:** no new integration defect identified. Vowel/table/frame/count
headers are intentional semantic units. Wavestack's missing audible enum boundaries
at centre Depth are filter bypass, not misrouting; following subs are then at full
level. Brightness and pixel area need not be monotonic for rotating, morphing or
struck objects. Wavefile responses also depend on the loaded table. Remaining work:
builder Hz/dB/count formatting (Crush/Heat still display a ratio there, percent lacks
its sign), Reese low-level Noise/Squash sensitivity, and unchanged 808lab header/Ring
findings from the foundation. Shared dirt is kept identical between Hoover/Reese;
retuning both is beyond a small integration regression fix.

**Storage:** integrated eight-voice Wavefile FM/unison/pump case: mean 18,792,
p99 20,114, max 21,380 cycles per voice block. A 256 × 2048 WAV prepares in
147.14 ms, worst worker step 1.95 ms; bank and audio match host exactly. Device
save/reload, transpose, simultaneous tables and CPU have no individually reported results.
Personal kits are supported on this Mac; Windows release qualification is not claimed.

**Publication:** all 14 machines fit in 1,160.7 / 2,040 KiB; the eight xyboy
machines are selected by default (647.7 KiB), core remains optional. The live
layout preserves every existing identity; Wavefile is 47/95. Both normal and
optimized Python verification pass all 121 selections against GNU output,
including both profiling modes, assets and reconstruction. Build 3 and older
Build 2 OS files recover with the exact stock bytes. Chrome on the live tailnet
site recognizes all 14 selected machines and downloads a ZIP whose `os.ldr` is
byte-identical to the Node build, with no page errors. The manual ZIP route was
checked; no USB device connection or installation was performed.

The first publish exposed a carry-forward bug when a previous kit already
contained recovery records: those inherit the parent profile rather than storing
one. SDK `0f1a417` fixes inheritance without relaxing profile compatibility; a
regression test covers two generations and rejects a conflicting explicit profile.
SDK public checks: 206 tests in normal and optimized modes (10 private-fixture
skips), 97 browser tests. Firmware code did not change in this fix.

**Disk:** Will authorized finding old worktrees to remove. Clean checkout copies
for completed Brain tasks 2618–2658 were removed (queued/canceled tasks skipped),
with branches and commits retained. Old local Time Machine snapshots retained
those blocks; thinning seven oldest local snapshots restored 29.9 GiB before
publishing. After publication 28.5 GiB remained. Active worktrees, stock firmware
and previous release/recovery inputs were preserved.

### Reese keytracking revision (#2669)

After that successful review, merged `acc6604` from #2669 and the updated #2651
plan (merge head `05721d5`). Audio beating now follows every render-pitch sample,
including glide and bend. The reference is **MIDI 36, 65.406391 Hz**: an octave
above beats twice as fast; an octave below, half as fast. Old projects deliberately
change away from that reference. At the reference, integer rounding can differ by
one half-spread phase unit, so binary audio identity is not claimed even there.
No parameter indices, preset values or engine/page numbers change.

**Screen limitation:** `BeatR` and the `r` value suffix mean reference Hz. Rings
still preview MIDI 36; they do not speed up with the played note. The public SDK
has no display pitch input. Matching live animation requires an SDK extension and
remains open, explicitly part of the focused review rather than claimed complete.

Integration rerun: SDK tests pass; all 26 eight-voice cases pass and match host
samples. Default audio mean/max: 15,332 / 15,546 cycles per voice block; all-max
mean/p99/max: 37,060 / 38,427 / 38,472. All 450 default/stress display frames match
host with no invalid frames; max **98,956 cycles/frame (1.49%)**. The earlier Reese
costs above describe the initial release. Idle/attack/held sheets were regenerated
and inspected. The 15 audit findings are expected reference/saved-sound differences,
builder formatting gaps and existing low-end dirt sensitivity/nonmonotonic imagery.
Private evidence: `work/2659/keytracking/` and `work/2659/poly-keytracking/`.

Revised release **`20261026-143546-59781ppn`** is live at the same builder URL,
source xyboy **`e943066`**, SDK **`0f1a417`**. Both normal and optimized publication
passes verify all 121 selections. All 14 machine identities are retained; total
allocation is 1,160.8 KiB, default eight 647.8 KiB. Live Chrome download matches
Node byte-for-byte with no page errors. Both the initial Build 3 OS and Build 2 OS
recover exactly to stock. Disk reserve remains above 30 GiB. Revised Reese review
and explicit acceptance of reference-only display animation are pending.

## Build 2 — 2026-10-26 (xyboy acdfabf, SDK 2ee44bc) — pending Will's listen

Changes made in response to Build 1's review. New parameters are appended, so saved sounds keep
their values; every new control at its default is bit-identical to Build 1.

| Machine | Change | Cost (Blackfin ISS, per voice block) |
|---|---|---|
| reese | Alternates Noise / Squash / Drive (encoders 2–4); Filth preset; screen: hiss specks, squash rails, drive-heated sum | +2.2k / +2.4k / +4k |
| hoover | Same dirt stage after the ensemble; Warehouse preset; same screen overlay | Mentasm 28.2k → 37k with all three maxed |
| wavestack | Filter LFO alternates LFO (off/loop/once) / Rate / Depth (bipolar) / Start; per-voice 2-pole SVF low-pass; Wah Pad, Pluck, Swell presets; card rounds off as the filter closes | +3.9k while on |
| lab808 | New screen: pumping woofer with shockwaves, drive sparks, ring bolts; the shot with playhead; decaying partials | display only |
| maul | Teeth on both jaws (Bite length, Crush heat, bared on each note) | display only |
| rupture | Strike flash and shrapnel on every strike, pattern strikes included | display only |
| patchboy | Unchanged | — |

Open: wavetables loaded from device storage (see the round-2 question in the #2635 thread).

## Build 1 — 2026-10-26 (xyboy 0bc8af5, SDK 2ee44bc)

Will installed and tested it: "this is awesome, I tested, it went great". No CPU readings or
dropouts reported. Tailnet builder kit: the seven xyboy machines only (no core machines; see `bin/publish-kit --no-core`).
Install guide: [review-guide.md](review-guide.md).

| Machine | Engine/page | Sound | Controls/labels/screen | Recipe | CPU (meter) | Result |
|---|---|---|---|---|---|---|
| reese | 40/88 | great start | | | | wants more noise; shift layer comp/saturator → Build 2 |
| hoover | 41/89 | great start | | | | same as Reese → Build 2 |
| lab808 | 42/90 | | animation too thin | | | screen rebuilt → Build 2 |
| wavestack | 43/91 | | | | | wants filter LFO on the shift layer + tables from storage → Build 2 (LFO) |
| maul | 44/92 | ok | |  | | tested: "went great"; animation pass in Build 2 |
| rupture | 45/93 | ok | |  | | tested: "went great"; animation pass in Build 2 |
| patchboy | 46/94 | ok | | — | | tested: "went great"; unchanged in Build 2 |

CPU baseline project (Hoover Pad, Reese DnB, Wavestack Super Saw, Maul Jawbreaker, 4-note chords):
pending. Perf pack: design only (docs/perf-2638.md); built against this baseline, then A/B'd.
