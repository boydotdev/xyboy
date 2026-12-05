# Review evidence — 26 October 2026

Seven machines pass SDK tests and 137 native test cases: defaults, each control at 0/0.5/1, and all controls at maximum. Each case runs all eight declared voices on the Blackfin ISS; the first voice is compared bit-for-bit with the host build. Native display callbacks execute in every case. Default audio spans 700 blocks (1.016 s).

The generated seven-machine OS also renders eight simultaneous notes and their releases through the OS mixer for every machine. The stock mixer is primed once (1,155,578 startup cycles) before attributing costs to a machine. These are ideal-memory simulated cycles at 400 MHz, **not device CPU measurements**. The per-block budget is about 580,499 cycles; interrupt/cache costs are additional.

| Machine | Cases | Maximum native cycles / voice block | Eight-note OS block maximum | OS steady mean |
| --- | ---: | ---: | ---: | ---: |
| hoover | 14 | 28,092 | 374,113 | 254,311 |
| lab808 | 14 | 36,911 | 338,286 | 311,109 |
| maul | 26 | 17,942 | 341,901 | 211,224 |
| patchboy | 26 | 51,042 | 321,733 | 108,437 |
| reese | 17 | 24,697 | 196,282 | 187,218 |
| rupture | 26 | 21,158 | 249,150 | 232,156 |
| wavestack | 14 | 18,451 | 274,768 | 138,474 |

Native callback maxima include first-note setup; Patchboy’s audition renderer is not its routing path. Its machine tests cover chord capture, voice leading, track routing and note release. The full-OS harness uses direct audio entry points; it does not emulate a complete user performance through the GUI, MIDI peripherals or the cross-chip player service.

All seven custom machines link in **385.5 KiB / 2040 KiB**, including shared SDK code. They are the default selection. The browser linker verified all 127 nonempty subsets against GNU ld (Build 2; from #2652 kit builds verify a bounded set instead, see CLAUDE.md). Generated stock reconstruction/build checks pass. SDK public checks pass (203 Python tests; 10 private-fixture skips). No device writes were performed.

The wavetable recovery regression test verifies that imported replacement objects participate in the recovery fingerprint, and that an unmatched variant is rejected. Local browser inspection confirms branding, descriptions, controls, artwork, CPU estimates, memory, Experimental badges and the 3D table panel.

## Remaining review limits

The perf pack remains the profiler and design from task 2638; no speculative optimization is enabled. Audio files were numerically checked and compared; listening and device timing remain part of Will’s review. The personal publisher cannot start with about 17 GiB free against its 23 GiB reserve. The old tailnet release remains active; the local preview is not a republished kit.

## Reproduce

Set OPEN_XY_SDK to the integrated SDK task worktree, then run `python3 tools/xyemu/review.py /private/tmp/xyboy-review`. Build a private package with `bin/sdk build`, then run `node tools/perf/review.mjs /absolute/private/package /private/tmp/xyboy-os-review`. See [emulator guide](emulator.md) and [track recipes](recipes.md).

## Core machines back in the builder (#2652, 2026-10-26)

Upstream's official set is unchanged: open-xy-core-machines v1.1.0 (32b257d, still its
latest tag and `main`) with fm2op, karplus, macroosc, pingpong, ringmod and timestretch,
the six `published` core entries in upstream staging's `catalog/machines.json`. Community
entries (drone, solar, papasrapa, hurdygurdy: drafts; pluck: retired) stay out.

- All 13 machines link in **967.2 KiB / 2040 KiB**; the default seven xyboy machines now
  take 406.0 KiB (the shared SDK tables grow with the collection). The default selection
  stays the seven xyboy machines; core is offered, labelled Core and listed first. CPU for
  core-plus-xyboy combinations is not measured, so nothing heavier is preselected.
- Numbers: xyboy 40–46 / 88–94 unchanged; fm2op 34/82, macroosc 26/83, karplus 36/84,
  timestretch 35/7, ringmod fx 1, pingpong fx 8 (their own requests). The publisher now
  refuses any release that changes a published machine's numbers.
- Verification: 106 selections (singles, pairs, leave-one-out, all, default) linked by GNU
  ld and rebuilt by the Python writer, ~1.5 min and ~0.8 GB of reference data; exhaustive
  verification would have been 8,191 selections (~61 GB).
- Recovery reads the selection from the uploaded module and relinks only that candidate
  (~55 ms in node for 13 machines). Earlier releases (Build 1 0bc8af5, Build 2 acdfabf,
  and the interim core release 0ff8c79) are carried as recovery-only kits, so their OS files
  are still recognized byte for byte.
