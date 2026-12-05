# Round-up (task 2687): merge-loss audit and Build 4

Task 2686 asked that every instrument and fix from the xyboy/open-xy task branches be in one
integration branch and in the live downloader, with proof that nothing was lost to a merge
conflict. Integration branch: xyboy `task/2687` and open-xy `task/2687`, both started from
their `task/2682` tips (xyboy `d33d57f`, open-xy `0e8b21d`).

## Re-running the audit

```sh
bin/merge-audit --repo ~/code/xyboy   --tip task/<id> --notes docs/roundup-notes.json
bin/merge-audit --repo ~/code/open-xy --tip task/<id> --notes docs/roundup-notes.json
```

Exit status 0 means no unexplained loss. For each local `task/*` and `publish/*` branch from
#2623 on, the tool takes the branch's own non-merge commits (reachable from the branch, not
from the commit its oldest reflog entry says it was created from, nor from `main`/`xyboy`/
`upstream/*`) and checks every hunk against the tip:

- **contained**: the hunk's added lines are in the tip file, contiguous or in order
  (whitespace-normalised; later commits may insert lines between them); deletion-only hunks
  count when the old block is gone. Files moved later (pre-upstream work → `research/`) are
  checked at their new path.
- **superseded by `<sha>`**: a later non-merge commit on the ancestry path deliberately
  removed or rewrote those lines (the oldest such commit is named).
- **merge-dropped / unexplained**: only a merge resolution, or nothing, accounts for the
  difference. These fail unless `docs/roundup-notes.json` explains them; a genuine loss is
  restored with one commit per restoration citing the source commit.

Branches equal to their start (no own commits) are listed as such. Blank lines and lone
punctuation are not checked. The research/canceled branches #2626 and #2639 are audited and
reported as `excluded`.

## Findings

No hunk was genuinely lost; **nothing needed restoring**. The merges called out in #2686 —
open-xy `task/2670` ← `task/2667`, every `publish/*` merge, the
`task/2682-{voice,display,spectral,mirror}` merges and 2677's bevel-join carry (`2e20e20`,
plus `b33b3dc`) — are all contained: every hunk of those branches is in the tip or was
rewritten later by a commit on the same line of work (for example the 2682-display perf
series superseding its own earlier steps: `e742db7` over `f37c97e`/`ed3c326`, `0ec3223`
over `268144b`; 2682-mirror's `93b0d55` over `f3ea417`).

Merge resolutions that did drop or rewrite branch content, each checked by hand:

| Source | Merge | What happened | Status |
|---|---|---|---|
| xyboy `6c3e05b` (#2636 ISS) `tools/xyemu/cpu.mjs` | `bb899ae` | kept #2637's ISS, which extends #2636's (ASTAT flags, Blackfin+ 64-bit forms, 72-bit MAC, system ops); 32×32 multiply and LSETUP present | superseded by `d51b18c` |
| xyboy `6c3e05b` `tools/xyemu/cli.mjs`, `bin/xyemu`, CLAUDE.md | `bb899ae` | #2636's play/compare CLI drove the retired research kit; `bin/xyemu play\|compare` now runs `bin/cycles` on the upstream kit, `boot` the OS emulator | superseded by `3d9b2b9` |
| open-xy `b03ebc3` (#2633, 14-machine recovery cap) `builder/core.mjs` | `7ff000a` | recovery loop rewritten around cached variants; #2652's `candidateSelections` removed the cap | superseded by #2652 |
| open-xy `ee10fd2` (#2632, wavetable replacement objects) `builder/core.mjs` | `7ff000a` | signature rewritten in the resolution; `linkKit(…, replacements, features)` and recovery's per-variant `{replacements}` are at the tip | contained (rewritten) |
| xyboy `1e859b5` (#2626 screen ABI) | — | research on the retired SDK, deliberately not merged; preserved on `task/2626` (research/README.md) | excluded |
| xyboy `ca2d5d8` (#2639 Virtual Riot research) | — | research notes, deliberately not merged; preserved on `task/2639`, cited by docs/machines/maul.md | excluded |

The 34 "unexplained" hunks in the xyboy tally are exactly those two excluded research
commits (32 + 2); with notes, unexplained = 0 in both repositories.

## Branch reports (generated)

### xyboy — tip `task/2687` = `d33d57f8b`

| branch | started from | own commits | hunks | status |
|---|---|---|---|---|
| task/2623 | `1a81c1fd6` (HEAD) | 2 | 82 | contained; superseded by 226ba1057; superseded by d618861a8 (incl. 9 file(s) moved, e.g. `NOTICE`) |
| task/2624 | `226ba1057` (226ba10) | 1 | 25 | contained; superseded by d618861a8 (incl. 11 file(s) moved, e.g. `research/toolchain/Dockerfile`) |
| task/2625 | `97945a0bc` (task/2624) | 1 | 23 | contained; superseded by 6c3e05ba7; superseded by d618861a8 (incl. 5 file(s) moved, e.g. `research/reference/fm2op/engine.cpp`) |
| task/2626 | `35b5dbb9b` (task/2625) | 1 | 32 | excluded |
| task/2628 | `fec54246c` (task/2629) | 2 | 11 | contained; superseded by 3d9b2b930; superseded by acc6604bf; superseded by fd04a4c91 |
| task/2629 | `1db796a64` (task/2641) | 3 | 13 | contained; superseded by 3d9b2b930; superseded by bc0f00a3f; superseded by e65b55280 |
| task/2630 | `1a81c1fd6` (main) | 10 | 261 | contained; superseded by 226ba1057; superseded by 3c1561dde; superseded by 3d9b2b930; superseded by 432213f2f; superseded by 61f1ec906; superseded by 684b315f6; superseded by 6c3e05ba7; superseded by d618861a8; superseded by ec6b4708e (incl. 24 file(s) moved, e.g. `NOTICE`) |
| publish/2631 | `fdfc93ae5` (fdfc93a) | 0 | 0 | no own commits |
| task/2631 | `1db796a64` (task/2641) | 3 | 25 | contained; superseded by 002b05646; superseded by 3d9b2b930; superseded by 9b629a8c6; superseded by af82ddb1c; superseded by eafdd6f25; superseded by f7552b4f9 |
| publish/2632 | `f7552b4f9` (task/2632) | 8 | 42 | contained; superseded by 3d9b2b930; superseded by 432213f2f; superseded by 61f1ec906; superseded by acc6604bf; superseded by bc0f00a3f; superseded by e65b55280; superseded by fd04a4c91 |
| task/2632 | `de4f55500` (task/2631) | 2 | 5 | contained; superseded by 3d9b2b930 |
| task/2633 | `fd803612e` (task/2628) | 2 | 17 | contained; superseded by 3d9b2b930 |
| task/2634 | `46c97fc0f` (publish/2640) | 6 | 91 | contained; superseded by 04e5d32fb; superseded by 0ff8c799c; superseded by 1856ad5e2; superseded by 3d9b2b9; superseded by 3d9b2b930; superseded by 469f38c13; superseded by 93b0d553f; superseded by acc6604bf; superseded by bc0f00a3f; superseded by ca26464b2; superseded by d51b18c; superseded by eafdd6f25; superseded by fd04a4c91 (incl. 1 file(s) moved, e.g. `research/docs/abi.md`) |
| task/2635 | `3d9b2b930` (task/2634) | 11 | 91 | contained; superseded by 002b05646; superseded by 04e5d32fb; superseded by 0ff8c799c; superseded by 469f38c13; superseded by 848e24577; superseded by 9b629a8c6; superseded by acc6604bf; superseded by bc0f00a3f; superseded by ca26464b2; superseded by ce1813c13; superseded by fd04a4c91 |
| task/2636 | `35b5dbb9b` (task/2625) | 1 | 13 | contained; superseded by 3d9b2b9; superseded by 3d9b2b930; superseded by d51b18c (incl. 1 file(s) moved, e.g. `research/docs/abi.md`) |
| task/2637 | `1db796a64` (task/2641) | 1 | 13 | contained; superseded by 1856ad5e2; superseded by 3d9b2b930 |
| task/2638 | `d51b18cdd` (task/2637) | 1 | 17 | contained; superseded by 93b0d553f |
| task/2639 | `35b5dbb9b` (35b5dbb) | 1 | 2 | excluded |
| publish/2640 | `6b32493ae` (publish/2632) | 2 | 23 | contained; superseded by 04e5d32fb; superseded by 3d9b2b930; superseded by 469f38c13; superseded by e3ee49351 |
| task/2640 | `1db796a64` (1db796a) | 2 | 23 | contained; superseded by 04e5d32fb; superseded by 3d9b2b930; superseded by 469f38c13; superseded by e3ee49351 |
| task/2641 | `1a81c1fd6` (main) | 8 | 244 | contained; superseded by 226ba1057; superseded by 3c1561dde; superseded by 3d9b2b930; superseded by 684b315f6; superseded by 6c3e05ba7; superseded by d618861a8; superseded by ec6b4708e (incl. 24 file(s) moved, e.g. `NOTICE`) |
| task/2651 | `ce1813c13` (task/2635) | 5 | 6 | contained; superseded by 011694c27; superseded by ca26464b2 |
| task/2652 | `ce1813c13` (task/2635) | 3 | 9 | contained; superseded by f882f2f46 |
| task/2653 | `d30229b0a` (task/2651) | 1 | 26 | contained; superseded by 67284ac18; superseded by 79dbb4b7f; superseded by eafdd6f25 |
| task/2654 | `848e24577` (task/2660) | 2 | 48 | contained; superseded by 102579706; superseded by 32257677b; superseded by 9b629a8c6; superseded by eafdd6f25 |
| task/2655 | `ca26464b2` (task/2653) | 1 | 15 | contained; superseded by 45ddaf725; superseded by 58c1d5546; superseded by 6cee42577; superseded by b0877f178 |
| task/2656 | `ca26464b2` (task/2653) | 1 | 21 | contained; superseded by 6bad2c033 |
| task/2657 | `469f38c13` (task/2655) | 1 | 30 | contained; superseded by 45ddaf725; superseded by f4351349b |
| task/2658 | `bc0f00a3f` (task/2656) | 1 | 22 | contained; superseded by 32257677b; superseded by 79dbb4b7f; superseded by acc6604bf |
| task/2659 | `ca26464b2` (task/2653) | 26 | 367 | contained; superseded by 002b05646; superseded by 0cc9a5561; superseded by 102579706; superseded by 3208c0bc9; superseded by 32257677b; superseded by 393d3b42e; superseded by 45ddaf725; superseded by 52b97e97e; superseded by 58c1d5546; superseded by 6bad2c033; superseded by 6cee42577; superseded by 71314a56a; superseded by 79dbb4b7f; superseded by 82494b6e2; superseded by 9b629a8c6; superseded by acc6604bf; superseded by b0877f178; superseded by c300cae70; superseded by c66473026; superseded by cd4c3d44c; superseded by e94306682; superseded by eafdd6f25; superseded by f277b28bf; superseded by f4351349b; superseded by f882f2f46 |
| task/2660 | `ca26464b2` (task/2653) | 1 | 22 | contained; superseded by 002b05646; superseded by 9b629a8c6; superseded by eafdd6f25 |
| task/2661 | `bbcdd3980` (task/2651) | 2 | 6 | contained; superseded by 52b97e97e; superseded by 9b629a8c6 |
| task/2662 | `eafdd6f25` (task/2654) | 4 | 49 | contained; superseded by 102579706; superseded by 3208c0bc9; superseded by 52b97e97e; superseded by 71314a56a; superseded by 9b629a8c6; superseded by c300cae70 |
| task/2664 | `04e5d32fb` (task/2657) | 2 | 34 | contained; superseded by 6cee42577; superseded by b0877f178; superseded by c66473026 |
| task/2666 | `f277b28bf` (task/2659) | 1 | 34 | contained; superseded by 1ea73ce13; superseded by 2a75f999e; superseded by 7008a0606; superseded by 8ac18df17 |
| task/2667 | `f277b28bf` (task/2659) | 1 | 20 | contained |
| task/2669 | `fd04a4c91` (fd04a4c) | 1 | 26 | contained; superseded by 32257677b; superseded by 393d3b42e; superseded by 79dbb4b7f |
| task/2670 | `0cc9a5561` (task/2659) | 4 | 85 | contained; superseded by 1ea73ce13; superseded by 268144bd5; superseded by 2a75f999e; superseded by 3743d7912; superseded by 7008a0606; superseded by 8ac18df17; superseded by cfe5a4bed |
| task/2671 | `32257677b` (task/2670) | 2 | 17 | contained; superseded by 873dd5f7b |
| task/2674 | `3208c0bc9` (task/2671) | 0 | 0 | no own commits |
| task/2675 | `3208c0bc9` (task/2671) | 3 | 8 | contained; superseded by 026ea35c5; superseded by 93b0d553f; superseded by a534f2872; superseded by ec6b4708e |
| task/2676 | `3208c0bc9` (task/2671) | 10 | 74 | contained; superseded by 026ea35c5; superseded by 24131a910; superseded by 2c1c98252; superseded by 33bbfc653; superseded by 684b315f6; superseded by 93b0d553f; superseded by 9410fdc76; superseded by a534f2872; superseded by a5c855049; superseded by cec17f4ef; superseded by d8e14191d; superseded by ec6b4708e |
| task/2677 | `33bbfc653` (task/2676) | 15 | 166 | contained; superseded by 2e20e201f; superseded by 342605f8c; superseded by 3621278d0; superseded by 3d4e0aba9; superseded by 847c867bf; superseded by 93b0d553f; superseded by a534f2872; superseded by aea506442; superseded by b33b3dcab; superseded by c66473026; superseded by c8a3e0bc6; superseded by d6a39703e; superseded by ecb574108 |
| task/2677-diag | `33bbfc653` (task/2677) | 1 | 20 | contained; superseded by a534f2872 |
| task/2679 | `3208c0bc9` (task/2671) | 1 | 18 | contained; superseded by 2e20e201f; superseded by c66473026 |
| publish/2680 | `8ac18df17` (task/2677) | 3 | 32 | contained; superseded by 2e20e201f; superseded by 342605f8c; superseded by c66473026 |
| task/2680 | `6cee42577` (task/2679) | 2 | 14 | contained; superseded by 2e20e201f; superseded by 342605f8c |
| task/2682 | `3621278d0` (task/2677) | 71 | 202 | contained; superseded by 0ec322312; superseded by 1ea73ce13; superseded by 39bdb7758; superseded by 5028aefb3; superseded by 5efd15fba; superseded by 86d69c79c; superseded by 8b6d36749; superseded by 93b0d553f; superseded by 9f6bb46bc; superseded by c5f404636; superseded by c7f82849b; superseded by d33d57f8b; superseded by e742db7c8; superseded by ed5d0eb31; superseded by f23a39a9b |
| task/2682-display | `3621278d0` (task/2682) | 20 | 63 | contained; superseded by 0ec322312; superseded by c5f404636; superseded by e742db7c8 |
| task/2682-mirror | `3621278d0` (task/2682) | 6 | 40 | contained; superseded by 93b0d553f; superseded by c7f82849b |
| task/2682-spectral | `873dd5f7b` (task/2682) | 14 | 34 | contained; superseded by 1ea73ce13; superseded by 5efd15fba; superseded by 86d69c79c; superseded by 8b6d36749 |
| task/2682-voice | `3621278d0` (task/2682) | 26 | 55 | contained; superseded by 39bdb7758; superseded by 5028aefb3; superseded by 9f6bb46bc; superseded by f23a39a9b |

Distinct commits audited: 173; hunks: contained 916, merge-dropped 4, moved 28, superseded 514, unexplained 34. Unexplained after notes: **0**.

<details><summary>Non-contained hunks</summary>

- task/2623 `d79ac4fcf` .gitignore #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` CLAUDE.md #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` bin/install-service.sh #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` bin/server.ts #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` bun.lock #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` docs/upstream-recon.md #0: superseded by `226ba10 Correct module base hexadecimal transcription in recon`
- task/2623 `d79ac4fcf` kit/artwork/fm2op.svg #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/artwork/macroosc.svg #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/kit.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/machines/fm2op.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/machines/macroosc.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/machines/ringmod.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/machines/timestretch.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/fm2op/display.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/fm2op/registration.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/fm2op/screen.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/fm2op/voice.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/analog_oscillator.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/digital_oscillator.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/display.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/macro_oscillator.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/registration.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/resources.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/screen.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/macroosc/voice.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/ringmod/fx_object.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/ringmod/registration.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/divide.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/drum_controls_stock.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/drum_display_stock.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/drum_page.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/hook.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/memory.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/pad_assignment.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/pad_assignment_stock.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/registration.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/registration_stock.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_cache.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_cache_hooks.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_cache_stock.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_callbacks.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_hooks.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_machines.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_progress.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/sample_progress_stock.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/screen_hooks.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/screen_order.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/startup.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/startup_exit.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/startup_label.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/synth_control_table.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/sdk/synth_controls.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/timestretch/registration.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/objects/timestretch/sample_voice.o #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/preview/fm2op.wasm #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/preview/macroosc.wasm #binary: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/profile-source.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/screen-template.svg #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` kit/stock-catalog.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` package.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` src/app.js #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` src/config.js #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` src/core.js #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` src/index.js #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tests/browser-smoke.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tests/golden.test.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tools/build.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tools/kit-pack #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tools/kit-unpack #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tools/kit.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2623 `d79ac4fcf` tools/readable-source.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` CLAUDE.md #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` Makefile #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-ar #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-as #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-g++ #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-gcc #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-ld #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-nm #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-objdump #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-readelf #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/bfin-elf-size #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/wasm-clang #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2624 `97945a0bc` bin/wasm-clang++ #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` CLAUDE.md #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` Makefile #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` docs/abi.md #0: superseded by `6c3e05b Add xyemu: Blackfin+ machine emulator with WAV, cycle counts, screen frames and pr`
- task/2625 `35b5dbb9b` machines/fm2op/machine.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` machines/macroosc/machine.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` machines/ringmod/machine.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` machines/timestretch/machine.json #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` sdk/include/opxy/abi.h #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` sdk/include/opxy/q31.h #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` sdk/include/opxy/sdk.h #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` sdk/include/opxy/synth.h #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` sdk/src/preview_runtime.cpp #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` tests/kit.test.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` tests/reference.test.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` tools/elfdump.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` tools/fw-image.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` tools/objdiff.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2625 `35b5dbb9b` tools/xykit.mjs #0: superseded by `d618861 Rebase xyboy machine workspace and personal builder on upstream SDK`
- task/2626 `1e859b5a4` CLAUDE.md #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` bin/server.ts #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` bin/server.ts #1: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #1: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #2: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #3: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #4: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #5: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #6: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/abi.md #7: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` docs/new-machine.md #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` machines/testsaw/artwork.svg #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` machines/testsaw/display.cpp #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` machines/testsaw/display.h #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` machines/testsaw/machine.json #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` reference/fm2op/display.h #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` reference/fm2op/screen.cpp #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` reference/macroosc/screen.cpp #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` sdk/include/opxy/draw.h #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` sdk/include/opxy/screen.h #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tests/kit.test.mjs #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tests/preview-screenshot.mjs #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tests/reference.test.mjs #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/build.mjs #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/preview-frames.mjs #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/xykit.mjs #0: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/xykit.mjs #1: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/xykit.mjs #2: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/xykit.mjs #3: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/xykit.mjs #4: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2626 `1e859b5a4` tools/xykit.mjs #5: unexplained — excluded: task/2626 screen-ABI research on the retired pre-upstream SDK, deliberately not merged; preserved at 1e859b5 on task/2626 (research/README.md: upstream display APIs supersede it)
- task/2628 `f827c3679` machines/reese/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2628 `f827c3679` machines/reese/definition.json #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2628 `f827c3679` machines/reese/display.cpp #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2628 `f827c3679` machines/reese/display.h #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2628 `f827c3679` machines/reese/engine.cpp #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2628 `f827c3679` machines/reese/machine.json #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2628 `f827c3679` machines/reese/panel.svg.fragment #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2628 `f827c3679` machines/reese/shape.h #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2628 `f827c3679` machines/reese/tests/reese.cpp #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2628 `fd803612e` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2629 `f3e137534` machines/hoover/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2629 `f3e137534` machines/hoover/definition.json #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2629 `f3e137534` machines/hoover/display.cpp #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2629 `f3e137534` machines/hoover/display.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2629 `f3e137534` machines/hoover/engine.cpp #0: superseded by `e65b552 hoover: favor ordinary saw ramps, max 37797 -> 32826 cycles`
- task/2629 `f3e137534` machines/hoover/panel.svg.fragment #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2629 `f3e137534` machines/hoover/shape.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2629 `fec54246c` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2630 `d618861a8` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2630 `d618861a8` README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2630 `d618861a8` bin/publish-kit #0: superseded by `ec6b470 xyscreen: serve at /screen/ (serve-site + publish-kit --screen-only), README, devi`
- task/2630 `d618861a8` bin/serve-site.py #0: superseded by `684b315 Publish builder asset caching from task 2680`
- task/2630 `d618861a8` docs/opxy-fit.md #0: superseded by `3c1561d Add Wavestack: Serum-format wavetables with a 3D stack screen`
- task/2630 `0859ebcf5` bin/publish-kit #0: superseded by `ec6b470 xyscreen: serve at /screen/ (serve-site + publish-kit --screen-only), README, devi`
- task/2630 `0859ebcf5` bin/serve-site.py #0: superseded by `ec6b470 xyscreen: serve at /screen/ (serve-site + publish-kit --screen-only), README, devi`
- task/2630 `34e4ac952` docs/recipes/lab808.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2630 `34e4ac952` machines/lab808/core.h #0: superseded by `432213f Reject ring DC and preserve exact tracked carrier increments`
- task/2630 `34e4ac952` machines/lab808/definition.json #0: superseded by `432213f Reject ring DC and preserve exact tracked carrier increments`
- task/2630 `34e4ac952` machines/lab808/display.cpp #0: superseded by `61f1ec9 Rebuild 808lab's screen: a woofer that takes every hit, and the hit itself`
- task/2630 `34e4ac952` machines/lab808/display.h #0: superseded by `61f1ec9 Rebuild 808lab's screen: a woofer that takes every hit, and the hit itself`
- task/2630 `34e4ac952` machines/lab808/engine.cpp #0: superseded by `432213f Reject ring DC and preserve exact tracked carrier increments`
- task/2630 `34e4ac952` machines/lab808/panel.svg.fragment #0: superseded by `61f1ec9 Rebuild 808lab's screen: a woofer that takes every hit, and the hit itself`
- task/2630 `432213f2f` docs/recipes/lab808.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2630 `432213f2f` docs/recipes/lab808.md #1: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2631 `3c1561dde` docs/opxy-fit.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2631 `3c1561dde` machines/wavestack/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2631 `3c1561dde` machines/wavestack/definition.json #0: superseded by `af82ddb Add Wavestack's filter LFO: Mode, Rate, Depth and Start alternates`
- task/2631 `3c1561dde` machines/wavestack/display.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2631 `3c1561dde` machines/wavestack/display.h #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2631 `3c1561dde` machines/wavestack/engine.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2631 `3c1561dde` machines/wavestack/machine.json #0: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2631 `3c1561dde` machines/wavestack/panel.svg.fragment #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2631 `3c1561dde` machines/wavestack/presets/default.json #0: superseded by `af82ddb Add Wavestack's filter LFO: Mode, Rate, Depth and Start alternates`
- task/2631 `3c1561dde` machines/wavestack/tests/display.cpp #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2631 `3c1561dde` machines/wavestack/user.cpp #0: superseded by `f7552b4 Wavestack: reserve the user bank directory for the builder's preview`
- task/2631 `3c1561dde` tools/wavestack/panel.py #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2631 `3c1561dde` tools/wavestack/screen.py #0: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2631 `15b4fa9f8` machines/wavestack/display.cpp #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2631 `de4f55500` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- publish/2632 `bfdd35c0c` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2632 `f7552b4f9` machines/wavestack/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2632 `f7552b4f9` machines/wavestack/README.md #1: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2633 `59f56618e` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2633 `59f56618e` machines/patchboy/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2633 `0be11a129` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2634 `6c3e05ba7` CLAUDE.md #0: merge-dropped in merge `bb899aec4` — superseded by 3d9b2b9: CLAUDE.md rewrite documents bin/xyemu play/compare and docs/emulator.md
- task/2634 `6c3e05ba7` bin/xyemu #0: merge-dropped in merge `bb899aec4` — superseded by 3d9b2b9: bin/xyemu play|compare -> bin/cycles, boot -> tools/xyemu/cli.mjs
- task/2634 `6c3e05ba7` docs/emulator.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2634 `6c3e05ba7` tools/xyemu/cli.mjs #0: merge-dropped in merge `bb899aec4` — superseded by 3d9b2b9: the 2636 play/compare CLI drove the retired research kit (build/kit.json); merge bb899ae kept 2637's boot CLI and 3d9b2b9 routes bin/xyemu play|compare to bin/cycles on the upstream kit (research/README.md: adapt, do not restore)
- task/2634 `6c3e05ba7` tools/xyemu/cpu.mjs #0: merge-dropped in merge `bb899aec4` — superseded by d51b18c: task 2637 'Extends #2636's ISS' (ASTAT flags, Blackfin+ 64-bit forms, 72-bit MAC, system ops); merge bb899ae kept the extended ISS. The missing lines are the flag-less forms of the same instructions; Blackfin+ 32x32 multiply and LSETUP are present
- task/2634 `d51b18cdd` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2634 `d51b18cdd` bin/xyemu #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2634 `d51b18cdd` tools/xyemu/cpu.mjs #0: superseded by `1856ad5 Profile the stock OP-XY audio path and design the perf pack`
- task/2634 `1856ad5e2` tools/perf/cachesim.mjs #0: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2634 `3d9b2b930` CLAUDE.md #1: superseded by `0ff8c79 Publish the core machines again: layout guard, bounded verification docs`
- task/2634 `3d9b2b930` bin/cycles #5: superseded by `ca26464 Add round-3 screen review tools and the Build 2 mapping baseline`
- task/2634 `3d9b2b930` docs/emulator.md #0: superseded by `ca26464 Add round-3 screen review tools and the Build 2 mapping baseline`
- task/2634 `3d9b2b930` docs/machines/hoover.md #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2634 `3d9b2b930` docs/machines/reese.md #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2634 `3d9b2b930` docs/machines/wavestack.md #1: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2634 `3d9b2b930` docs/recipes.md #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2634 `3d9b2b930` docs/review.md #0: superseded by `0ff8c79 Publish the core machines again: layout guard, bounded verification docs`
- task/2634 `3d9b2b930` machines/hoover/preview.svg #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2634 `3d9b2b930` machines/maul/preview.svg #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2634 `3d9b2b930` machines/reese/preview.svg #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2634 `3d9b2b930` machines/rupture/preview.svg #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2634 `3d9b2b930` machines/wavestack/preview.svg #0: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2634 `3d9b2b930` tools/xyemu/screen.py #0: superseded by `ca26464 Add round-3 screen review tools and the Build 2 mapping baseline`
- task/2635 `0bc8af513` bin/publish-kit #0: superseded by `0ff8c79 Publish the core machines again: layout guard, bounded verification docs`
- task/2635 `b17dff354` docs/device-log.md #0: superseded by `ce1813c Log Build 1's review and Build 2's changes`
- task/2635 `dad9dc657` docs/machines/hoover.md #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `dad9dc657` docs/machines/hoover.md #2: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `dad9dc657` docs/machines/reese.md #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `dad9dc657` machines/hoover/dirt.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `dad9dc657` machines/hoover/display.cpp #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `dad9dc657` machines/reese/dirt.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `dad9dc657` machines/reese/display.cpp #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `dad9dc657` machines/reese/engine.cpp #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2635 `af82ddb1c` docs/machines/wavestack.md #0: superseded by `848e245 Wavestack: a sub-oscillator that can follow the filter LFO`
- task/2635 `af82ddb1c` machines/wavestack/definition.json #1: superseded by `848e245 Wavestack: a sub-oscillator that can follow the filter LFO`
- task/2635 `af82ddb1c` machines/wavestack/display.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2635 `af82ddb1c` machines/wavestack/display.cpp #1: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `af82ddb1c` machines/wavestack/engine.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2635 `af82ddb1c` machines/wavestack/engine.cpp #1: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2635 `af82ddb1c` machines/wavestack/lfo.h #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `61f1ec906` docs/emulator.md #0: superseded by `ca26464 Add round-3 screen review tools and the Build 2 mapping baseline`
- task/2635 `da12d0e43` machines/hoover/definition.json #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/dirtview.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/display.cpp #2: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/display.cpp #3: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/display.cpp #4: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/display.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/display.h #1: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/hoover/panel.svg.fragment #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/reese/definition.json #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `da12d0e43` machines/reese/dirtview.h #0: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/reese/display.cpp #2: superseded by `bc0f00a Hoover R3: the turbine screen, the shared dirt look, mapping fixes`
- task/2635 `da12d0e43` machines/reese/display.cpp #3: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `da12d0e43` machines/reese/display.cpp #4: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `da12d0e43` machines/reese/display.h #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `da12d0e43` machines/reese/panel.svg.fragment #0: superseded by `fd04a4c Reese R3: the slip-ring screen, Hoover's dirt, mapping fixes`
- task/2635 `feafc4e24` machines/wavestack/definition.json #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `feafc4e24` machines/wavestack/display.cpp #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `feafc4e24` machines/wavestack/display.cpp #1: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `feafc4e24` machines/wavestack/display.cpp #2: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `feafc4e24` machines/wavestack/display.cpp #3: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `feafc4e24` machines/wavestack/display.cpp #4: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `feafc4e24` machines/wavestack/display.h #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2635 `6db4feacc` machines/maul/definition.json #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2635 `6db4feacc` machines/maul/display.cpp #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2635 `6db4feacc` machines/maul/display.cpp #1: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2635 `6db4feacc` machines/maul/display.cpp #2: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2635 `6db4feacc` machines/maul/display.h #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2635 `6db4feacc` machines/maul/panel.svg.fragment #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- task/2635 `f8b5cff0a` machines/rupture/definition.json #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #1: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #2: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #3: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #4: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #5: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.cpp #6: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/display.h #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2635 `f8b5cff0a` machines/rupture/panel.svg.fragment #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- task/2639 `ca2d5d8e4` docs/virtual-riot-bass.md #0: unexplained — excluded: task/2639 Virtual Riot research notes, deliberately not merged; preserved on task/2639 and cited from docs/machines/maul.md; Maul and Rupture (#2640) implement the spec
- task/2639 `ca2d5d8e4` docs/virtual-riot-coverage.tsv #0: unexplained — excluded: task/2639 Virtual Riot research notes, deliberately not merged; preserved on task/2639 and cited from docs/machines/maul.md; Maul and Rupture (#2640) implement the spec
- publish/2640 `f6dbbaa4c` docs/opxy-fit.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- publish/2640 `f6dbbaa4c` machines/maul/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- publish/2640 `f6dbbaa4c` machines/maul/definition.json #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- publish/2640 `f6dbbaa4c` machines/maul/display.cpp #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- publish/2640 `f6dbbaa4c` machines/maul/display.h #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- publish/2640 `f6dbbaa4c` machines/maul/engine.cpp #0: superseded by `e3ee493 maul: narrow table interpolation, max 16630 -> 16053 cycles`
- publish/2640 `f6dbbaa4c` machines/maul/panel.svg.fragment #0: superseded by `469f38c Maul: a talking mouth screen and the Maul/Rupture family pieces`
- publish/2640 `f6dbbaa4c` machines/rupture/README.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- publish/2640 `f6dbbaa4c` machines/rupture/definition.json #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/display.cpp #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/display.h #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/engine.cpp #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/machine.json #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/panel.svg.fragment #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/shape.h #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `f6dbbaa4c` machines/rupture/tests/rupture.cpp #0: superseded by `04e5d32 Rupture: a struck metal comb screen, mapping fixes and a steady sustain`
- publish/2640 `ed9733349` CLAUDE.md #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- publish/2640 `ed9733349` bin/cycles #0: superseded by `3d9b2b9 Polish xyboy collection and verify native and full-OS audio paths`
- task/2651 `e736c2d14` docs/screens/README.md #0: superseded by `ca26464 Add round-3 screen review tools and the Build 2 mapping baseline`
- task/2651 `d30229b0a` docs/screens/README.md #0: superseded by `011694c Plan Reese beat keytracking before Build 3 integration`
- task/2652 `0ff8c799c` CLAUDE.md #0: superseded by `f882f2f Publisher: keep earlier releases' OS files recoverable`
- task/2653 `ca26464b2` docs/screens/audit/hoover.md #0: superseded by `67284ac Integrate Build 3 review evidence and device review card`
- task/2653 `ca26464b2` docs/screens/audit/maul.md #0: superseded by `67284ac Integrate Build 3 review evidence and device review card`
- task/2653 `ca26464b2` docs/screens/audit/reese.md #0: superseded by `67284ac Integrate Build 3 review evidence and device review card`
- task/2653 `ca26464b2` docs/screens/audit/rupture.md #0: superseded by `67284ac Integrate Build 3 review evidence and device review card`
- task/2653 `ca26464b2` docs/screens/audit/wavestack.md #0: superseded by `67284ac Integrate Build 3 review evidence and device review card`
- task/2653 `ca26464b2` tools/screens/audit.py #0: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2653 `ca26464b2` tools/screens/host.cpp #0: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2653 `ca26464b2` tools/screens/native.mjs #0: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2653 `ca26464b2` tools/screens/timeline.py #0: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2654 `002b05646` machines/wavestack/display.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `002b05646` machines/wavestack/display.cpp #1: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `002b05646` machines/wavestack/display.h #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `002b05646` machines/wavestack/engine.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `002b05646` machines/wavestack/engine.cpp #1: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `002b05646` machines/wavestack/panel.svg.fragment #0: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2654 `002b05646` machines/wavestack/tests/display.cpp #0: superseded by `1025797 Draw Wavestack and Wavefile tables in 3D, Serum-style`
- task/2654 `002b05646` machines/wavestack/tests/display.cpp #2: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2654 `002b05646` tools/wavestack/panel.py #0: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2654 `eafdd6f25` docs/machines/wavestack.md #3: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2654 `eafdd6f25` docs/machines/wavestack.md #4: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #1: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #2: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #3: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #4: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #5: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #6: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #7: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.cpp #8: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2654 `eafdd6f25` machines/wavestack/display.h #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2655 `469f38c13` docs/machines/maul.md #1: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2655 `469f38c13` docs/screens/README.md #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2655 `469f38c13` machines/maul/definition.json #3: superseded by `58c1d55 Maul: WIP creature face rig (head, eyes, pupils, lids, brows) for the character op`
- task/2655 `469f38c13` machines/maul/display.cpp #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2655 `469f38c13` machines/maul/display.cpp #2: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2655 `469f38c13` machines/maul/display.h #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2655 `469f38c13` machines/maul/family.h #0: superseded by `45ddaf7 Retain unchanged sub slabs: Maul stress mean 41670→28689 cycles`
- task/2655 `469f38c13` machines/maul/panel.svg.fragment #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2655 `469f38c13` machines/maul/preview.svg #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2656 `bc0f00a3f` machines/hoover/display.cpp #0: superseded by `6bad2c0 Reuse Hoover blade profiles: sweep max 89952→55923 cycles`
- task/2657 `04e5d32fb` machines/maul/family.h #0: superseded by `45ddaf7 Retain unchanged sub slabs: Maul stress mean 41670→28689 cycles`
- task/2657 `04e5d32fb` machines/rupture/display.cpp #2: superseded by `f435134 Carry exact tail quotients: Rupture stress 33522→27927 cycles`
- task/2657 `04e5d32fb` machines/rupture/family.h #0: superseded by `45ddaf7 Retain unchanged sub slabs: Maul stress mean 41670→28689 cycles`
- task/2658 `fd04a4c91` docs/machines/reese.md #0: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2658 `fd04a4c91` docs/machines/reese.md #1: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2658 `fd04a4c91` docs/machines/reese.md #2: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2658 `fd04a4c91` machines/reese/definition.json #1: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2658 `fd04a4c91` machines/reese/display.cpp #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2658 `fd04a4c91` machines/reese/display.cpp #1: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2658 `fd04a4c91` machines/reese/display.h #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2658 `fd04a4c91` machines/reese/engine.cpp #1: superseded by `acc6604 Reese: keytrack saw beating from render pitch at MIDI 36 reference`
- task/2658 `fd04a4c91` machines/reese/panel.svg.fragment #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2658 `fd04a4c91` machines/reese/preview.svg #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2659 `848e24577` docs/machines/wavestack.md #1: superseded by `eafdd6f Wavestack: a flipbook screen and its mapping fixes`
- task/2659 `848e24577` machines/wavestack/display.cpp #0: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2659 `848e24577` machines/wavestack/display.cpp #1: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2659 `848e24577` machines/wavestack/engine.cpp #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `848e24577` machines/wavestack/engine.cpp #1: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `848e24577` machines/wavestack/engine.cpp #2: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `848e24577` machines/wavestack/engine.cpp #3: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `848e24577` machines/wavestack/engine.cpp #4: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `848e24577` machines/wavestack/lfo.h #5: superseded by `002b056 Wavestack screen (WIP): the flipbook — one cycle with stems, table strip, LFO lid `
- task/2659 `b3394c01e` docs/storage.md #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `af1605947` bin/cycles-sample #0: superseded by `9b629a8 Add Wavefile storage twin with Wavestack DSP and flipbook screen`
- task/2659 `af1605947` docs/emulator.md #0: superseded by `52b97e9 Add sample-driven Spectral instrument with spread and multiband dynamics`
- task/2659 `af1605947` tools/sample-screen-probe.mjs #0: superseded by `52b97e9 Add sample-driven Spectral instrument with spread and multiband dynamics`
- task/2659 `58c1d5546` machines/maul/definition.json #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.cpp #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.cpp #1: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.cpp #2: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.cpp #3: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.cpp #4: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.cpp #5: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.h #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/display.h #1: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/panel.svg.fragment #0: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `58c1d5546` machines/maul/panel.svg.fragment #1: superseded by `b0877f1 Maul: a grin with eyes, after Feed Me's stage face`
- task/2659 `b0877f178` docs/machines/maul.md #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` docs/screens/README.md #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/definition.json #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #1: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #2: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #4: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #5: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #6: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.cpp #7: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/display.h #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/panel.svg.fragment #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/panel.svg.fragment #1: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `b0877f178` machines/maul/panel.svg.fragment #2: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2659 `b0877f178` machines/maul/preview.svg #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `9b629a8c6` docs/machines/wavestack.md #0: superseded by `3208c0b Document the LOADING fix and the Serum 2 library checks; probe the full assignment`
- task/2659 `9b629a8c6` docs/storage.md #1: superseded by `3208c0b Document the LOADING fix and the Serum 2 library checks; probe the full assignment`
- task/2659 `9b629a8c6` machines/wavefile/convert.h #0: superseded by `c300cae Wavefile: tell 8-frame Serum tables from WaveEdit banks by their content`
- task/2659 `9b629a8c6` machines/wavefile/frame.h #0: superseded by `1025797 Draw Wavestack and Wavefile tables in 3D, Serum-style`
- task/2659 `9b629a8c6` machines/wavefile/screen.h #0: superseded by `1025797 Draw Wavestack and Wavefile tables in 3D, Serum-style`
- task/2659 `9b629a8c6` machines/wavefile/tests/wavefile.cpp #0: superseded by `c300cae Wavefile: tell 8-frame Serum tables from WaveEdit banks by their content`
- task/2659 `9b629a8c6` machines/wavefile/voice.h #0: superseded by `71314a5 wavestack: narrow oscillator gain products, max 22671 -> 21688 cycles`
- task/2659 `9b629a8c6` machines/wavestack/frame.h #0: superseded by `1025797 Draw Wavestack and Wavefile tables in 3D, Serum-style`
- task/2659 `9b629a8c6` machines/wavestack/screen.h #0: superseded by `1025797 Draw Wavestack and Wavefile tables in 3D, Serum-style`
- task/2659 `9b629a8c6` machines/wavestack/voice.h #0: superseded by `71314a5 wavestack: narrow oscillator gain products, max 22671 -> 21688 cycles`
- task/2659 `9b629a8c6` tools/sample-screen-probe.mjs #1: superseded by `3208c0b Document the LOADING fix and the Serum 2 library checks; probe the full assignment`
- task/2659 `9b629a8c6` tools/sample-screen-probe.mjs #2: superseded by `52b97e9 Add sample-driven Spectral instrument with spread and multiband dynamics`
- task/2659 `9b629a8c6` tools/sample-screen-probe.mjs #3: superseded by `52b97e9 Add sample-driven Spectral instrument with spread and multiband dynamics`
- task/2659 `9b629a8c6` tools/wavefile/preview.mjs #0: superseded by `c300cae Wavefile: tell 8-frame Serum tables from WaveEdit banks by their content`
- task/2659 `9b629a8c6` tools/wavefile/verify.py #0: superseded by `c300cae Wavefile: tell 8-frame Serum tables from WaveEdit banks by their content`
- task/2659 `67284ac18` docs/build3-whats-new.md #0: superseded by `f277b28 Record Build 3 publication and recovery verification`
- task/2659 `67284ac18` docs/device-log.md #0: superseded by `f277b28 Record Build 3 publication and recovery verification`
- task/2659 `67284ac18` docs/screens/audit/maul.md #0: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `67284ac18` docs/screens/audit/maul.md #1: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `67284ac18` docs/screens/audit/maul.md #4: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `67284ac18` docs/screens/audit/maul.md #5: superseded by `6cee425 Maul: Feed Me's stage grin, dialled in against Will's photo`
- task/2659 `67284ac18` docs/screens/audit/reese.md #0: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `67284ac18` docs/screens/audit/reese.md #1: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `67284ac18` docs/screens/audit/reese.md #3: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `67284ac18` docs/screens/audit/reese.md #4: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `67284ac18` docs/screens/audit/reese.md #5: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `f277b28bf` docs/build3-whats-new.md #0: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `f277b28bf` docs/device-log.md #0: superseded by `e943066 Document reviewed Build 3 and verify Reese keytracking integration`
- task/2659 `acc6604bf` docs/machines/reese.md #1: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `acc6604bf` docs/machines/reese.md #2: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2659 `acc6604bf` machines/reese/display.cpp #0: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `acc6604bf` machines/reese/display.cpp #1: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `acc6604bf` machines/reese/display.cpp #4: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `acc6604bf` machines/reese/display.cpp #5: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `acc6604bf` machines/reese/engine.cpp #2: superseded by `393d3b4 reese: specialize layer pitch arithmetic, max 35793 -> 35085 cycles`
- task/2659 `acc6604bf` machines/reese/tests/reese.cpp #4: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `e94306682` docs/build3-whats-new.md #0: superseded by `82494b6 Record published keytracking revision and recovery verification`
- task/2659 `e94306682` docs/build3-whats-new.md #1: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `e94306682` docs/build3-whats-new.md #2: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `e94306682` docs/screens/audit/reese.md #0: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `e94306682` docs/screens/audit/reese.md #1: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `e94306682` docs/screens/audit/reese.md #2: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `e94306682` docs/screens/audit/reese.md #6: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `82494b6e2` docs/build3-whats-new.md #0: superseded by `79dbb4b Track Reese ring speed from live held notes through display ABI 3`
- task/2659 `82494b6e2` docs/build3-whats-new.md #1: superseded by `cd4c3d4 Record live note-tracking release and shipped-preview verification`
- task/2659 `79dbb4b7f` docs/build3-whats-new.md #0: superseded by `0cc9a55 Record Will acceptance of completed Build 3 review`
- task/2659 `79dbb4b7f` docs/device-log.md #0: superseded by `cd4c3d4 Record live note-tracking release and shipped-preview verification`
- task/2659 `79dbb4b7f` docs/machines/reese.md #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2659 `79dbb4b7f` machines/reese/definition.json #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2659 `79dbb4b7f` machines/reese/display.cpp #0: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2659 `79dbb4b7f` machines/reese/tests/reese.cpp #1: superseded by `3225767 Give Reese its own look: a string of pearls in a glass sheath`
- task/2659 `cd4c3d44c` docs/device-log.md #0: superseded by `0cc9a55 Record Will acceptance of completed Build 3 review`
- task/2666 `52b97e97e` docs/machines/spectral.md #0: superseded by `8ac18df Spectral: about 45% less CPU per voice (recurrence partials, block-rate OTT envelo`
- task/2666 `52b97e97e` machines/spectral/analysis.h #0: superseded by `2a75f99 spectral: scatter FFT window, bell preparation 92262209→78340413 cycles`
- task/2666 `52b97e97e` machines/spectral/ott.h #0: superseded by `8ac18df Spectral: about 45% less CPU per voice (recurrence partials, block-rate OTT envelo`
- task/2666 `52b97e97e` machines/spectral/sample.cpp #0: superseded by `1ea73ce spectral: cache spectral targets, bell voice 23421→21744 cycles`
- task/2666 `52b97e97e` machines/spectral/spectral_math.h #0: superseded by `7008a06 spectral: hoist controls, bell voice 23639→23421 cycles`
- task/2666 `52b97e97e` machines/spectral/tests/generate_tables.py #0: superseded by `8ac18df Spectral: about 45% less CPU per voice (recurrence partials, block-rate OTT envelo`
- task/2670 `102579706` machines/wavefile/screen.h #2: superseded by `3743d79 Keep slice groups in ROM: Wavestack stress 125254→125154 cycles`
- task/2670 `102579706` machines/wavestack/screen.h #2: superseded by `3743d79 Keep slice groups in ROM: Wavestack stress 125254→125154 cycles`
- task/2670 `32257677b` machines/reese/display.cpp #3: superseded by `cfe5a4b Precompute Reese columns: stress 314959→287275 cycles`
- task/2670 `32257677b` machines/reese/display.cpp #5: superseded by `268144b Transpose Reese screen samples: stress 369171→343137 cycles`
- task/2671 `3208c0bc9` tools/sample-screen-probe.mjs #0: superseded by `873dd5f sample-screen-probe: PROBE_ALSO registers the build's other analysis machines and `
- task/2675 `7fd047e98` docs/xyscreen/protocol.md #0: superseded by `026ea35 Point to the xyscreen protocol, vectors and firmware cycles tool`
- task/2675 `7fd047e98` docs/xyscreen/vectors.json #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2675 `7fd047e98` tools/xyscreen/vectors.py #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2675 `7fd047e98` tools/xyscreen/xyscreen.py #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2675 `70a35e9d8` bin/cycles-mirror #0: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2675 `026ea35c5` CLAUDE.md #0: superseded by `ec6b470 xyscreen: serve at /screen/ (serve-site + publish-kit --screen-only), README, devi`
- task/2676 `b168f9c52` xyscreen/fonts/archivo.woff2 #binary: superseded by `d8e1419 xyscreen: no tile starves under the frame budget (oldest pending first); variable `
- task/2676 `b168f9c52` xyscreen/fonts/martian-mono.woff2 #binary: superseded by `d8e1419 xyscreen: no tile starves under the frame budget (oldest pending first); variable `
- task/2676 `b168f9c52` xyscreen/js/controls.js #0: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/js/proto.js #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2676 `b168f9c52` xyscreen/js/sim.js #0: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/sim/clips/clips.json #0: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/sim/clips/hoover.png #binary: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/sim/clips/maul.png #binary: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/sim/clips/patchboy.png #binary: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/sim/clips/reese.png #binary: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/sim/clips/wavestack.png #binary: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `b168f9c52` xyscreen/tests/vectors.test.mjs #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2676 `b168f9c52` xyscreen/tools/bake_clips.py #0: superseded by `cec17f4 xyscreen web app: link, WebGL display, simulator, faceplate, audio, scopes, captur`
- task/2676 `cec17f4ef` bin/xyscreen #0: superseded by `2c1c982 Record Maul candidate release and verify published xyscreen`
- task/2676 `cec17f4ef` xyscreen/index.html #0: superseded by `24131a9 xyscreen: diagnostics page (ports, raw SysEx log, hello dump, counters, full frame`
- task/2676 `cec17f4ef` xyscreen/js/app.js #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2676 `cec17f4ef` xyscreen/js/capture.js #0: superseded by `24131a9 xyscreen: diagnostics page (ports, raw SysEx log, hello dump, counters, full frame`
- task/2676 `cec17f4ef` xyscreen/js/display.js #0: superseded by `24131a9 xyscreen: diagnostics page (ports, raw SysEx log, hello dump, counters, full frame`
- task/2676 `cec17f4ef` xyscreen/js/link.js #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2676 `cec17f4ef` xyscreen/js/settings.js #0: superseded by `24131a9 xyscreen: diagnostics page (ports, raw SysEx log, hello dump, counters, full frame`
- task/2676 `cec17f4ef` xyscreen/js/sim.js #2: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2676 `cec17f4ef` xyscreen/js/sim.js #3: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2676 `ec6b4708e` bin/publish-kit #2: superseded by `a5c8550 publish-kit --screen-only: only the 20 GiB reserve applies (it clones the live rel`
- task/2676 `ec6b4708e` bin/publish-kit #4: superseded by `24131a9 xyscreen: diagnostics page (ports, raw SysEx log, hello dump, counters, full frame`
- task/2676 `ec6b4708e` bin/serve-site.py #0: superseded by `684b315 Publish builder asset caching from task 2680`
- task/2676 `ec6b4708e` xyscreen/README.md #0: superseded by `9410fdc xyscreen device-test page: published build, steps, findings to come`
- task/2676 `ec6336926` bin/serve-site.py #0: superseded by `684b315 Publish builder asset caching from task 2680`
- task/2676 `64523e5db` xyscreen/README.md #0: superseded by `33bbfc6 xyscreen README: rewrap`
- task/2677 `6cee42577` docs/machines/maul.md #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` docs/screens/README.md #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/definition.json #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/display.cpp #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/display.cpp #2: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `6cee42577` machines/maul/display.cpp #3: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/display.cpp #4: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/display.h #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/panel.svg.fragment #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/panel.svg.fragment #1: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `6cee42577` machines/maul/preview.svg #0: superseded by `c664730 Maul: Feed Me's rig, a U of LED panels cut by a zigzag truss`
- task/2677 `24131a910` xyscreen/diag.html #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2677 `24131a910` xyscreen/js/diag.js #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2677 `24131a910` xyscreen/js/settings.js #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2677 `24131a910` xyscreen/tests/browser.test.mjs #0: superseded by `a534f28 xyscreen: STATS (device cost) and START encode budget in protocol, reference, vect`
- task/2677 `9410fdc76` docs/xyscreen/device-test.md #0: superseded by `d6a3970 device-test: findings of the first device run`
- task/2677 `a534f2872` docs/xyscreen/protocol.md #3: superseded by `847c867 Describe hot digest accounting: Reese DDR estimate 265k→217k B`
- task/2677 `a534f2872` docs/xyscreen/protocol.md #4: superseded by `847c867 Describe hot digest accounting: Reese DDR estimate 265k→217k B`
- task/2677 `a534f2872` docs/xyscreen/vectors.json #1: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2677 `a534f2872` tools/xyscreen/vectors.py #2: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2677 `a534f2872` xyscreen/js/app.js #0: superseded by `3d4e0ab Present sustained incomplete motion: Reese 2.63→50.05 browser fps`
- task/2677 `a534f2872` xyscreen/tests/browser.test.mjs #0: superseded by `3d4e0ab Present sustained incomplete motion: Reese 2.63→50.05 browser fps`
- task/2677 `a534f2872` xyscreen/tests/vectors.test.mjs #1: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2677 `8ac18df17` machines/spectral/ott.h #2: superseded by `aea5064 spectral: preserve-state dry OTT path, bell voice 21528→20436 cycles`
- task/2677 `8ac18df17` machines/spectral/sample.cpp #1: superseded by `c8a3e0b spectral: use oscillator pairs, bell voice 20436→20129 cycles`
- task/2677 `c66473026` docs/machines/maul.md #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` machines/maul/display.cpp #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` machines/maul/display.cpp #1: superseded by `342605f Use exact bounded drawing sine: Maul sweep 48471→37868 cycles`
- task/2677 `c66473026` machines/maul/display.cpp #2: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` machines/maul/display.h #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` machines/maul/panel.svg.fragment #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` machines/maul/preview.svg #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` tools/maul/panel.py #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `c66473026` tools/maul/thumbnail.py #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `a44093f29` bin/stock-disasm #0: superseded by `ecb5741 Preserve round joins when selecting Maul truss widths`
- task/2677 `a44093f29` docs/screens/tools.md #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `a44093f29` docs/xyscreen/device-test.md #0: superseded by `ecb5741 Preserve round joins when selecting Maul truss widths`
- task/2677 `a44093f29` tools/screens/stock-paths.mjs #0: superseded by `ecb5741 Preserve round joins when selecting Maul truss widths`
- task/2677 `a44093f29` tools/screens/stock-paths.py #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `ecb574108` bin/check-maul-renderer #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `ecb574108` docs/screens/tools.md #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `ecb574108` docs/xyscreen/device-test.md #0: superseded by `b33b3dc Record published bevel candidate validation`
- task/2677 `ecb574108` machines/maul/panel.svg.fragment #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `ecb574108` tools/maul/panel.py #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `ecb574108` tools/screens/stock-paths.mjs #0: superseded by `2e20e20 Use bevel joins for Maul and replace Crush notches with pixel fry`
- task/2677 `2e20e201f` docs/machines/maul.md #4: superseded by `3621278 Record positive Maul device stability report`
- task/2677 `2e20e201f` docs/xyscreen/device-test.md #0: superseded by `3621278 Record positive Maul device stability report`
- task/2682 `914de8cc6` machines/lab808/engine.cpp #0: superseded by `f23a39a lab808: branchless reciprocal signs, max 18918 -> 17085 cycles`
- task/2682 `4a90eefb3` machines/lab808/engine.cpp #0: superseded by `f23a39a lab808: branchless reciprocal signs, max 18918 -> 17085 cycles`
- task/2682 `f37c97ee3` machines/wavefile/screen.h #0: superseded by `e742db7 Inline screen readers: Wavestack stress 124554→112447 cycles`
- task/2682 `f37c97ee3` machines/wavestack/screen.h #0: superseded by `e742db7 Inline screen readers: Wavestack stress 124554→112447 cycles`
- task/2682 `8f0b90178` machines/hoover/engine.cpp #0: superseded by `39bdb77 hoover: promote ensemble coefficients, max 30015 -> 29688 cycles`
- task/2682 `b7281013c` tools/sample-parameter-probe.mjs #0: superseded by `ed5d0eb Exercise saved primary and alternate sample controls in the stock-code probe`
- task/2682 `268144bd5` machines/reese/display.cpp #0: superseded by `0ec3223 Expand eight screen samples: Reese stress 262019→252484 cycles`
- task/2682 `f3ea41722` bin/cycles-mirror #1: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2682 `f3ea41722` docs/xyscreen/benchmark.md #0: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2682 `f3ea41722` tools/xyscreen/cycles.mjs #0: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2682 `393d3b42e` machines/reese/engine.cpp #0: superseded by `5028aef reese: use exact scaled layer products, max 34639 -> 33901 cycles`
- task/2682 `1370aadab` machines/hoover/engine.cpp #2: superseded by `9f6bb46 hoover: use exact scaled layer products, max 29688 -> 29436 cycles`
- task/2682 `3d4e0aba9` tools/xyscreen/cycles.mjs #1: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2682 `3d4e0aba9` tools/xyscreen/cycles.mjs #2: superseded by `93b0d55 Verify pipelined mirror budgets and animation correctness`
- task/2682 `3d4e0aba9` xyscreen/README.md #0: superseded by `c7f8284 Keep motion flowing across COMPLETE bursts: Maul 11.59→44.78 fps`
- task/2682 `3d4e0aba9` xyscreen/js/presentation.js #0: superseded by `c7f8284 Keep motion flowing across COMPLETE bursts: Maul 11.59→44.78 fps`
- task/2682 `3d4e0aba9` xyscreen/tests/browser.test.mjs #1: superseded by `c7f8284 Keep motion flowing across COMPLETE bursts: Maul 11.59→44.78 fps`
- task/2682 `cfe5a4bed` machines/reese/display.cpp #1: superseded by `c5f4046 Reuse exact pearl reciprocal: Reese stress 287275→262019 cycles`
- task/2682 `efd7c581f` machines/spectral/analysis.h #0: superseded by `5efd15f spectral: prune pass-1 FFT, bell preparation 127082780→113141621 cycles`
- task/2682 `e5b1f18ae` machines/spectral/analysis.h #0: superseded by `5efd15f spectral: prune pass-1 FFT, bell preparation 127082780→113141621 cycles`
- task/2682 `5efd15fba` machines/spectral/analysis.h #1: superseded by `8b6d367 spectral: fuse final magnitude stage, bell preparation 112042980→106200228 cycles`
- task/2682 `49f14f586` docs/review-2682.md #0: superseded by `d33d57f Complete plugin review with measured gains, regression evidence and remaining limi`
- task/2682 `2a75f999e` machines/spectral/analysis.h #2: superseded by `86d69c7 spectral: stream input windows, bell preparation 78340413→62745924 cycles`
- task/2682 `7008a0606` machines/spectral/sample.cpp #0: superseded by `1ea73ce spectral: cache spectral targets, bell voice 23421→21744 cycles`
- task/2682 `7008a0606` machines/spectral/sample.cpp #1: superseded by `1ea73ce spectral: cache spectral targets, bell voice 23421→21744 cycles`

</details>

### open-xy — tip `task/2687` = `0e8b21d5c`

| branch | started from | own commits | hunks | status |
|---|---|---|---|---|
| task/2630 | `1340b4583` (xyboy) | 1 | 1 | contained |
| task/2631 | `aa36a27ba` (task/2641) | 2 | 5 | contained |
| task/2632 | `1340b4583` (merge-base xyboy) | 6 | 38 | contained; superseded by 03e112d2e; superseded by a0a4fd3aa; superseded by abbe79e96; superseded by addef780f; superseded by cbcff0ca3; superseded by e60b988ef; rewritten in merge 7ff000a, present at tip |
| task/2633 | `1340b4583` (xyboy) | 4 | 41 | contained; superseded by #2652 (open-xy 2ee44bc..68701c2, candidateSelections); superseded by 23c1e6c50; superseded by 58156176b; superseded by 96396bba7; superseded by addef780f; superseded by cbcff0ca3 |
| task/2634 | `1340b4583` (xyboy) | 11 | 91 | contained; superseded by #2652 (open-xy 2ee44bc..68701c2, candidateSelections); superseded by 03e112d2e; superseded by 23c1e6c50; superseded by 58156176b; superseded by 96396bba7; superseded by a0a4fd3aa; superseded by abbe79e96; superseded by addef780f; superseded by cbcff0ca3; superseded by e60b988ef; rewritten in merge 7ff000a, present at tip |
| task/2638 | `1340b4583` (xyboy) | 0 | 0 | no own commits |
| task/2641 | `1340b4583` (xyboy) | 1 | 1 | contained |
| task/2652 | `2ee44bcda` (task/2634) | 3 | 26 | contained; superseded by 03e112d2e; superseded by a0a4fd3aa; superseded by c36699626; superseded by cbcff0ca3; superseded by e02bc69dd |
| task/2659 | `498796272` (task/2662) | 2 | 17 | contained; superseded by c36699626 |
| task/2661 | `2ee44bcda` (task/2634) | 3 | 125 | contained; superseded by 1881fe211; superseded by 498796272; superseded by 50c49c463; superseded by adc4f7bb8; superseded by c665ca324; superseded by d760e868d; superseded by edc600c65 |
| task/2662 | `adc4f7bb8` (task/2661) | 4 | 39 | contained; superseded by 03e112d2e; superseded by a0a4fd3aa; superseded by c36699626; superseded by cbcff0ca3; superseded by e02bc69dd |
| task/2666 | `0f1a4171d` (task/2659) | 0 | 0 | no own commits |
| task/2667 | `0f1a4171d` (task/2659) | 1 | 35 | contained |
| task/2670 | `fb5d63550` (task/2659) | 1 | 35 | contained |
| task/2671 | `50dbd9fb7` (task/2670) | 1 | 4 | contained |
| task/2674 | `d760e868d` (task/2671) | 0 | 0 | no own commits |
| task/2675 | `d760e868d` (task/2671) | 7 | 77 | contained; superseded by 1881fe211; superseded by 453dd2b3c; superseded by 47a1a70fa; superseded by 7691a0bb3; superseded by a0a4fd3aa; superseded by c37fa5b67; superseded by cbcff0ca3; superseded by f30e99999 |
| task/2677 | `f56ec5cd4` (task/2675) | 3 | 48 | contained; superseded by 453dd2b3c; superseded by 47a1a70fa; superseded by c37fa5b67; superseded by c665ca324 |
| task/2680 | `f30e99999` (task/2677) | 2 | 19 | contained; superseded by c665ca324 |
| task/2682 | `c665ca324` (task/2677) | 7 | 56 | contained; superseded by 453dd2b3c; superseded by 47a1a70fa; superseded by 7691a0bb3 |
| task/2682-mirror | `c665ca324` (task/2682) | 4 | 26 | contained; superseded by 453dd2b3c; superseded by 47a1a70fa |

Distinct commits audited: 42; hunks: contained 400, merge-dropped 2, superseded 96. Unexplained after notes: **0**.

<details><summary>Non-contained hunks</summary>

- task/2632 `ee10fd2b3` CLAUDE.md #0: superseded by `addef78 Recover firmware from the module's own text and verify kits with a bounded selecti`
- task/2632 `ee10fd2b3` builder/app.mjs #2: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2632 `ee10fd2b3` builder/app.mjs #4: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2632 `ee10fd2b3` builder/app.mjs #8: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2632 `ee10fd2b3` builder/app.mjs #9: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2632 `ee10fd2b3` builder/app.mjs #11: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2632 `ee10fd2b3` builder/app.mjs #12: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2632 `ee10fd2b3` builder/app.mjs #13: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2632 `ee10fd2b3` builder/core.mjs #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2632 `ee10fd2b3` builder/core.mjs #2: merge-dropped in merge `7ff000a36` — rewritten in merge 7ff000a, present at tip: linkKit(kit, selection, layout, replacements, features) and recovery still try each replacement variant and return {replacements}; #2675 added the features argument
- task/2632 `ee10fd2b3` builder/core.mjs #3: superseded by `03e112d Recognize OS files from earlier releases through recovery-only kits`
- task/2632 `ee10fd2b3` builder/wavepanel.mjs #0: superseded by `e60b988 Inline the wavetable panel into the standalone kit builder`
- task/2632 `e60b988ef` tooling/browser_kit.py #0: superseded by `abbe79e Let a sample engine draw its own screen and show its track's prepared sample`
- task/2633 `9db4c9f69` builder/core.mjs #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `9db4c9f69` builder/core.mjs #1: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `9db4c9f69` docs/abi-1.2.0.md #0: superseded by `5815617 Document the screen mirror: feature, cost, what was verified, stock addresses`
- task/2633 `9db4c9f69` tests/test_pipeline.py #0: superseded by `23c1e6c Pipeline test: build options add their service whatever the machines`
- task/2633 `9db4c9f69` tooling/native.py #1: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `9db4c9f69` tooling/native.py #2: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `9db4c9f69` tooling/native.py #5: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `9db4c9f69` tooling/native.py #6: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `9db4c9f69` tools/check_browser_firmware.py #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2633 `b03ebc3f9` builder/core.mjs #0: merge-dropped in merge `7ff000a36` — superseded by #2652 (open-xy 2ee44bc..68701c2, candidateSelections): the 14-machine recovery cap was replaced by module-text candidate selection with no machine-count limit; merge 7ff000a rewrote the recovery loop around cached variants
- task/2633 `b03ebc3f9` builder/core.mjs #1: superseded by `96396bb Link each selection once per kit when recovering firmware`
- task/2633 `b03ebc3f9` tests/test_browser_kit.mjs #0: superseded by `addef78 Recover firmware from the module's own text and verify kits with a bounded selecti`
- task/2633 `96396bba7` builder/core.mjs #0: superseded by `addef78 Recover firmware from the module's own text and verify kits with a bounded selecti`
- task/2633 `96396bba7` builder/core.mjs #1: superseded by `addef78 Recover firmware from the module's own text and verify kits with a bounded selecti`
- task/2634 `2ee44bcda` builder/core.mjs #1: superseded by `addef78 Recover firmware from the module's own text and verify kits with a bounded selecti`
- task/2634 `2ee44bcda` builder/core.mjs #2: superseded by `addef78 Recover firmware from the module's own text and verify kits with a bounded selecti`
- task/2652 `addef780f` CLAUDE.md #0: superseded by `03e112d Recognize OS files from earlier releases through recovery-only kits`
- task/2652 `addef780f` builder/core.mjs #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2652 `addef780f` builder/core.mjs #1: superseded by `03e112d Recognize OS files from earlier releases through recovery-only kits`
- task/2652 `addef780f` tests/test_browser_kit.mjs #0: superseded by `03e112d Recognize OS files from earlier releases through recovery-only kits`
- task/2652 `addef780f` tools/check_browser_firmware.mjs #0: superseded by `03e112d Recognize OS files from earlier releases through recovery-only kits`
- task/2652 `addef780f` tools/check_browser_firmware.py #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2652 `addef780f` tools/check_browser_kit.mjs #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2652 `03e112d2e` builder/app.mjs #0: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2652 `03e112d2e` builder/core.mjs #1: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2652 `03e112d2e` tests/test_browser_kit.mjs #0: superseded by `e02bc69 Builder test: build options link, patch and recover only when chosen`
- task/2652 `03e112d2e` tooling/browser_kit.py #0: superseded by `c366996 Recovery kits may predate optional services added since (the mirror build option)`
- task/2652 `03e112d2e` tools/check_browser_firmware.mjs #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2659 `0f1a4171d` tests/test_recovery_export.py #0: superseded by `c366996 Recovery kits may predate optional services added since (the mirror build option)`
- task/2661 `abbe79e96` builder/app.mjs #1: superseded by `4987962 Pass assigned sample filenames to own-screen machines and previews`
- task/2661 `abbe79e96` harness/app.mjs #3: superseded by `4987962 Pass assigned sample filenames to own-screen machines and previews`
- task/2661 `abbe79e96` sdk/browser/display.mjs #0: superseded by `4987962 Pass assigned sample filenames to own-screen machines and previews`
- task/2661 `abbe79e96` sdk/platform/opxy-1.2.0/sample_cache.cpp #3: superseded by `adc4f7b Share the analysis allowance at runtime instead of capping a collection's budgets`
- task/2661 `abbe79e96` sdk/platform/opxy-1.2.0/sample_cache.cpp #6: superseded by `50c49c4 Sample analysis on the GUI: only the machines whose tracks hold the sample prepare`
- task/2661 `abbe79e96` sdk/platform/opxy-1.2.0/sample_cache_stock.cpp #0: superseded by `4987962 Pass assigned sample filenames to own-screen machines and previews`
- task/2661 `abbe79e96` tests/fixtures/sample_screen.cpp #0: superseded by `d760e86 Own-screen sample machines are owned by their record on both roles`
- task/2661 `abbe79e96` tests/test_machines.py #1: superseded by `edc600c Add opt-in send sidechains and expanded FX controls`
- task/2661 `abbe79e96` tooling/adapters.py #4: superseded by `d760e86 Own-screen sample machines are owned by their record on both roles`
- task/2661 `abbe79e96` tooling/browser_kit.py #1: superseded by `c665ca3 Preserve recovered choices and bundle builder memory in offline exports`
- task/2661 `abbe79e96` tooling/machines.py #1: superseded by `edc600c Add opt-in send sidechains and expanded FX controls`
- task/2661 `abbe79e96` tooling/preview.py #0: superseded by `4987962 Pass assigned sample filenames to own-screen machines and previews`
- task/2661 `49099b114` docs/abi-1.2.0.md #1: superseded by `1881fe2 Own-screen sample engines keep engine parameters 0-7 as a synth does`
- task/2661 `49099b114` docs/api.md #2: superseded by `edc600c Add opt-in send sidechains and expanded FX controls`
- task/2675 `00f394e59` sdk/platform/opxy-1.2.0/mirror.cpp #0: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `00f394e59` sdk/platform/opxy-1.2.0/mirror_codec.hpp #0: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `00f394e59` tests/fixtures/mirror/vectors.json #0: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `00f394e59` tests/fixtures/mirror_service.cpp #0: superseded by `cbcff0c Mirror build option: profile hooks, SDK/builder plumbing, bounded per-frame work`
- task/2675 `00f394e59` tests/test_mirror.py #0: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `cbcff0ca3` builder/app.mjs #1: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2675 `cbcff0ca3` builder/app.mjs #5: superseded by `a0a4fd3 Builder: remember the last OS file and the choices made on it; revalidate the coll`
- task/2675 `cbcff0ca3` builder/core.mjs #0: superseded by `1881fe2 Own-screen sample engines keep engine parameters 0-7 as a synth does`
- task/2675 `cbcff0ca3` builder/core.mjs #2: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2675 `cbcff0ca3` sdk/platform/opxy-1.2.0/mirror.cpp #0: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `cbcff0ca3` sdk/platform/opxy-1.2.0/mirror.cpp #4: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2675 `cbcff0ca3` sdk/platform/opxy-1.2.0/mirror.cpp #5: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2675 `cbcff0ca3` sdk/platform/opxy-1.2.0/mirror.cpp #6: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2675 `cbcff0ca3` sdk/platform/opxy-1.2.0/mirror_codec.hpp #0: superseded by `c37fa5b Unroll mirror digest: static scan 278k→225k cycles`
- task/2675 `cbcff0ca3` sdk/platform/opxy-1.2.0/mirror_codec.hpp #2: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `c36699626` docs/mirror-abi.md #0: superseded by `f30e999 Mirror: glass order, encode budget after the scan (START-adjustable), STATS once a`
- task/2675 `58156176b` docs/mirror.md #0: superseded by `453dd2b Defer hot tile digests: Reese DDR estimate 265k→217k B/present`
- task/2677 `f30e99999` docs/mirror.md #0: superseded by `453dd2b Defer hot tile digests: Reese DDR estimate 265k→217k B/present`
- task/2677 `f30e99999` docs/mirror.md #1: superseded by `c37fa5b Unroll mirror digest: static scan 278k→225k cycles`
- task/2677 `f30e99999` sdk/platform/opxy-1.2.0/mirror.cpp #0: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2677 `f30e99999` sdk/platform/opxy-1.2.0/mirror.cpp #6: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2677 `f30e99999` sdk/platform/opxy-1.2.0/mirror.cpp #7: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2677 `f30e99999` sdk/platform/opxy-1.2.0/mirror.cpp #8: superseded by `453dd2b Defer hot tile digests: Reese DDR estimate 265k→217k B/present`
- task/2677 `f30e99999` sdk/platform/opxy-1.2.0/mirror.cpp #9: superseded by `453dd2b Defer hot tile digests: Reese DDR estimate 265k→217k B/present`
- task/2677 `f30e99999` sdk/platform/opxy-1.2.0/mirror.cpp #10: superseded by `453dd2b Defer hot tile digests: Reese DDR estimate 265k→217k B/present`
- task/2677 `f30e99999` tests/fixtures/mirror/vectors.json #1: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2677 `a0a4fd3aa` builder/app.mjs #3: superseded by `c665ca3 Preserve recovered choices and bundle builder memory in offline exports`
- task/2677 `a0a4fd3aa` builder/app.mjs #8: superseded by `c665ca3 Preserve recovered choices and bundle builder memory in offline exports`
- task/2682 `1881fe211` builder/core.mjs #0: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2682 `1881fe211` docs/abi-1.2.0.md #0: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2682 `1881fe211` docs/abi-1.2.0.md #1: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2682 `1881fe211` profiles/opxy-1.2.0.json #0: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2682 `1881fe211` sdk/platform/opxy-1.2.0/drum_controls_stock.cpp #0: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2682 `1881fe211` sdk/platform/opxy-1.2.0/drum_controls_stock.cpp #1: superseded by `7691a0b Own-screen sample parameters: their own service, so earlier OS files still recover`
- task/2682 `c37fa5b67` docs/mirror.md #0: superseded by `453dd2b Defer hot tile digests: Reese DDR estimate 265k→217k B/present`
- task/2682 `453dd2b3c` sdk/platform/opxy-1.2.0/mirror.cpp #0: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2682 `453dd2b3c` sdk/platform/opxy-1.2.0/mirror.cpp #1: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2682 `453dd2b3c` sdk/platform/opxy-1.2.0/mirror.cpp #2: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2682 `453dd2b3c` sdk/platform/opxy-1.2.0/mirror.cpp #3: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2682 `453dd2b3c` sdk/platform/opxy-1.2.0/mirror.cpp #4: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2682 `453dd2b3c` sdk/platform/opxy-1.2.0/mirror_codec.hpp #0: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`
- task/2682 `453dd2b3c` tests/test_mirror.py #0: superseded by `47a1a70 Pipeline mirror tiles within the frame budget`

</details>

## Inventory and Build 4 (2026-10-27)

Release `20261027-092034-14d6k8f4` (xyboy `2f48484`, SDK `0e8b21d`, core `32b257d`) is live at
https://<tailnet-host>:8461; see the [device log](device-log.md#build-4--2026-10-27-task-2687-round-up--pending-wills-device-check).

| Check | Result |
|---|---|
| `bin/sdk test` for all 17 machines (11 xyboy + 6 core, SDK `task/2687`) | all pass |
| `bin/sdk compile` (native Blackfin) for all 17 | all build |
| `collection.json` / `source.json` / kit / `layout.json` | 17 machines each |
| engine/page numbers vs previous live `layout.json` (`20261026-211524-lscy21hs`) | identical (publisher check and direct compare) |
| GNU ld parity at publish | 175 selections, incl. all 17 (1,345,940 B) and all 17 + mirror (1,359,396 B) |
| Live `/kit.json` (fetched over the tailnet) | 17 machines offered; all-17 and all-17+mirror OS link, patch, and recover to stock with the selection round-tripping |
| Earlier OS files | an all-17 OS from the previous live kit (SDK `c665ca3`) recovers through the live kit; its recovery chain covers xyboy `2e20e20` back to Build 1 (14 entries) |
| xyscreen `/screen/` | 200, byte-identical to the release's `site/screen/index.html` |

Disk: the four oldest non-live releases (2026-10-26 18:56–20:18) were deleted; their recovery
data is embedded in the live kit's chain. With Will's OK (answer to message 21453), Time Machine
*local* snapshots were thinned (`tmutil thinlocalsnapshots / 6442450944 4`) to release their
blocks. The previous release `20261026-211524-lscy21hs` and `20261026-204613-nbv0esbj` remain.
The live `collection.json` points at `~/.brain-worktrees/xyboy-task-2687/machines`; keep that worktree.
