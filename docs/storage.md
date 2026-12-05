# Wavetables from OP-XY storage (task #2661)

Will (#2651, msg 20939) chose route (b) from the round-2 question: keep the 3D Wavestack and let it
play a Serum `.wav` chosen **on the device**, which needs new SDK work. This file records the
feasibility spike on stock OS 1.2.0, the decision, the SDK service that was built (open-xy branch
`task/2661`), and what Will's Build 3 review (#2659) must check on the device. The Wavestack side
is implemented in #2662 as **Wavefile**, engine 47 / page 95. See
[loading instructions and results](machines/wavestack.md#table-route).

## The question

Today Wavestack's tables are compiled into the firmware: the factory bank plus a `wavestack/user.o`
bank the builder swaps in ([Wavestack](machines/wavestack.md#table-route)). Changing a table means
rebuilding the firmware. The SDK already has every piece of the storage path, but split across
two machine kinds:

- **Sample engines** (`kind: sample`) get the sample the user picks in the stock browser as a
  read-only `SampleView`, and the `sampleAnalysis` service builds per-sample data on the stock file
  worker (up to 2 MiB) that the voices read. But a sample engine shows the stock sample page.
- **Synths** draw their own screen but never see a sample.

## Routes considered

| Route | What it needs | Verdict |
| --- | --- | --- |
| (i) A synth borrows a sample | A file picker of our own (no stock browser on a synth track), our own path persistence in the project, a new desired-list entry so both chips load the file, and reference counting the sample from a synth voice that the stock allocator never ties to it. Every piece is a new firmware patch site in the sample cache, the project model and the inter-chip queue. | Rejected: most new reverse engineering, most new patch sites, and every lifetime is new. |
| **(ii) A sample engine draws its own screen** | The engine record names an own page (82..127) instead of 2/7; three existing sample hooks answer differently for such a machine; the screen, controls and catalog machinery synths use; a display input carrying the GUI chip's copy of the prepared table. | **Chosen.** Stock owns choosing, loading, caching and saving the file; the SDK's existing analysis service owns preparation and lifetimes. **No new firmware patch site.** |
| (iii) Reuse the stock Wavetable engine's loader | Stock has one ("loading wavetables took too long"), but it loads its nine fixed tables from `content/` at startup; there is no user selection to borrow. | Rejected. |
| Companion sample-page machine, route (a) | Works today, but has no 3D screen. | Will chose against it. |

## What the firmware does (OS 1.2.0)

Method: the #2633 split of `stock-1.2.0/os.ldr` into load segments, the Blackfin+ aware objdump
disassembly and Ghidra 12 headless decompilation (`hekar-lab/Ghidra-BlackFinPlus`), work files on the
2TB_WD drive (`opxy-private-2633/`) and in `private/work/2661`. The full-OS emulator stops at the
eMMC card (`docs/emulator-os.md`), so none of this could be exercised in emulation.

1. **The engine page is the engine record's page, nothing else.** The instrument controller's page
   selector `0x8c0b1cf8` reads the selected track's engine (`0x8d585eb4`) and, on the engine
   module (`[0x08023c74] == 0`, M1), returns `0x8d5271a8 → 0x8d504c40(engine)`, which is record word 3
   of the relocated engine table. That getter has exactly one caller. Stock registers sampler (2) and
   multisampler (30) with flag 1 and page 2, drum (3) with page 7: the page is not derived from the
   flag. So an SDK engine registered with flag 1 (it receives samples) and its own page shows its own
   screen on M1, exactly like a synth. M2–M4 pages are chosen by module and engine ID, not by the
   page, and stay what other SDK sample engines get.
2. **Encoder turns on M1** go through `0x8c0b1e44`. It reads the track's engine at `0x8c0b1e76` (an
   existing SDK hook, `sdk_sample_ui_engine`, that answers multisampler 30 for owned sample
   engines). With engine 2 or 30 a turn edits the pad region (`0x8d4dcab8`: pitch, start, end, loop
   markers); any other engine reaches stock's parameter setter `0x8d5ab8ec` through the call the SDK
   already hooks for synth alternates (`0x8c0b210a`, `sdk_synth_turn`). So the own-screen machine
   answers its **real** engine ID at `0x8c0b1e76` while M1 is shown, and its turns edit its
   parameters, alternates and fine turns included.
3. **Encoder clicks on M1** pass `0x8c0b326e`, which for engines 2/30 cycles the pad's play mode on
   the third encoder (`0x8c0b3290`, existing hook `sdk_sample_press_engine`). The own-screen machine
   answers its real ID there too, so a click only selects alternates (`sdk_synth_press`).
4. **Choosing the file stays stock.** Shift + [Sample] / Key + [Sample] open the browser for any
   track whose engine passes stock's sample predicate `0x8d5b5b38` (engines 0–3 and 30), which the
   SDK already aliases to 30 for owned sample engines. Stock loads the file with dr_wav (PCM 8–32
   bit, IEEE float, ADPCM, decoded to 16-bit; at most 882,000 frames), caches it, stores the path in
   the track's region record (`track + 0x396c`, 24 × 128 bytes, the track record from `0x8d585da0`)
   and saves it with the project.
5. **Both chips load the sample.** The GUI builds the desired-sample list (`0x8d4dab9c`), adds it to
   its own cache manager (`0x8d4d9e26`) and sends it to the audio chip (`0x8d4d957e`, added there at
   `0x8d4d8ede`). Each chip's file worker (`0x8d50bf1c`) loads its own copy, and the SDK's analysis
   runs on both: the audio chip's result feeds the voices; the GUI chip's drives the progress popup
   today, and with this work the screen too.

## Decision

**A sample engine may declare a display (SDK 1.3, `resources.display`) and gets a synth-style own
page.** Wavestack's storage twin (#2662) is such a machine: the user copies Serum/Vital/WaveEdit
`.wav` files into any sample folder (MTP or Field Kit), loads one with Shift + [Sample] as on a
sampler, and the twin's `sampleAnalysis` callbacks turn it into a mip-mapped table on the file
worker. Its voices read the table from `SampleBlock::analysis`, its screen from the new
`SampleInput`.

Why this one:

- **No new firmware edits.** The two changed answers are at hook sites the samples service already
  authenticates (`0x8c0b1e76`, `0x8c0b3290`); the screen, compositor, catalog and startup glue are
  the ones every synth uses. The packager's allowed-edit set is unchanged (101 exact edits with the
  samples and router services, as for any kit with Timestretch and Patchboy).
- **Stock owns everything stateful about the file**: browsing, auditioning, loading, the cache's
  reference counts, eviction and saving the choice in the project. The SDK's analysis service
  already owns preparation, budgets and release-before-free on both chips.
- **Nothing new runs on the audio thread.** Voices read the immutable prepared table exactly as
  Timestretch reads its analysis.

Costs and limits:

- The twin is a **new machine** with new numbers (Wavestack 43/91 stays a synth). Wavestack's
  presets and projects are untouched.
- It keeps the stock sample machinery's shape: one table **per track** (Shift + [Sample]); with
  several zones (Key + [Sample]) each note plays its zone's table and the screen shows the first.
- The screen shows the table once the **GUI chip** has prepared its own copy; until then (and if it
  never does) the display gets `pending`/`failed` and must draw something truthful anyway.
- The first build that carries the twin is also the first of Will's builds with the SDK's samples
  service active (Build 1 and 2 had no sample engine). Those hooks are upstream's, used by
  Timestretch, but have not run on this device yet.

## What the SDK provides (open-xy `task/2661`)

Branch `task/2661` on top of `task/2634` (2ee44bc). Contract in the SDK's `docs/api.md`
("Sample engines with their own screen"), firmware side in `docs/abi-1.2.0.md`.

| Piece | What |
| --- | --- |
| Definition | A sample machine with `resources.display` (needs `"sdk": "1.3"`): 4–8 parameters with synth-style alternates (`control`), `sampleAnalysis` required, `voiceCapacity` 1–256 (fewer than 256 are pooled like synth voices), no `padSettings`/`drumControls`; identity engine 34–62 and its own page 82–127, numbered by the layout like a synth's |
| Native | Registered with flag 1 and its own page; a synth's screen object, startup guard, compositor order, catalog readiness, alternate/fine controls, header captions and LFO destinations. `sdk_sample_ui_engine` (turns, recognised by its return address `0x8c0b1e7e`) and `sdk_sample_press_engine` answer the machine's real engine while M1 is shown; everything else keeps the multisampler answers |
| Screen data | `opxy/sample_display.hpp`: `display(DisplayState&, const Input&, const SampleInput&, Frame&)`. `SampleInput` = status (none/pending/ready/failed), serial, and the machine's prepared words with the source's frames/rate/channels (never PCM). Found on the GUI chip by the track's first region path (stock path key), no stock lock; the result is pinned while drawn and its storage retired, not freed, if released meanwhile |
| Allowance | Analysis budgets no longer have to add up to ≤ 2 MiB per collection (the kit always carries Timestretch's 2 MiB, which would have blocked any twin); every machine's results share one 2 MiB stock-heap allowance at runtime instead. Collections valid before behave identically |
| Previews | Preview ABI 2: one audition sample, decoded by `sdk/browser/wav.mjs` as the device's loader does (dr_wav's 16-bit conversions, ≤ 882,000 frames), prepared in bounded steps by the display's and the worklet's own instances. The workbench has a sample panel, the builder a Load WAV button |
| Fixture | `tests/fixtures/machines/probetable`: turns a 2048- or 256-frame-cycle sample into up to 64 frames of 256 samples, plays them with Position/Offset/Smooth, draws the frame it plays |
| Tests | 205 public SDK checks pass (new: pooled sample-voice adapter, own-screen dispatch answers, the screen view/pin/retire and the shared allowance in the cache fixture, numbering cases shared with the builder) |

## Implementation in #2662

Wavefile uses the contract below, with these final choices:

- Own machine `wavefile`, engine **47** / page **95**; all of Wavestack's DSP and
  flipbook code shared as identical local headers (a drift test enforces this).
- First knob **Mode** selects the file's warp mode; Position/Warp/Unison and
  LFO/Rate/Depth/Start retain the original math. Original Wavestack/Table is untouched.
- Integer FFT conversion follows the importer's unmarked-file length rules,
  including the 1024/512/128/4096 fallbacks; 16384 samples is WaveEdit's 64 × 256 or
  Serum's 8 × 2048, told apart by content since #2671. Prepared data
  is the same WSTK bank the factory/user-bank paths read.
- **1 MiB** analysis budget is a cache allowance, not the size of one result:
  up to sixteen 64,552-byte tables, subject to the shared 2 MiB pool. A one-table
  allowance would prevent two tracks with maximum tables. Both chips prepare their
  own copy. Preparation scratch is static and reused.
- SDK adds the bounded file basename to `SampleInput.name` in all states.
  Loading and unsupported states remain explicit; audio is silent until ready.
- Full-size source preparation: **147.14 ms**, worst step **1.95 ms**; maximum
  measured heavy audio callback **21,390 cycles/voice block**; ready display stress
  **193,513 cycles/frame**. Host/ISS banks, audio and screen frames agree.
- Firmware's actual GUI/controller code on the ISS verifies the M1 page, routing,
  filename and a valid screen. A pair of maximum generated Serum-shaped files
  stays ready in the same cache, with Timestretch analysis enabled too
  (244.54 / 235.45 ms total worker time). Full device storage/save/power-cycle verification
  is still the Build 3 integration task's job.

The precise [mapping audit](screens/audit/wavefile.md) reconciles the mechanical
flags. SDK `task/2662` includes `task/2661` **and** `task/2652`; no builder publish
was performed. A personal Wavestack+Wavefile kit verifies all three selections and
both profiling modes. The 14-machine firmware authenticates all 101 edits, using
1,168,792 / 2,088,960 bytes. The full release qualification command requires the
SDK's Windows release host; macOS public checks pass with private-fixture skips.

## Contract for the Wavestack twin (#2662)

Use the SDK branch above (`OPEN_XY_SDK` = a worktree of open-xy `task/2661`).

1. **A new machine folder**, `machines/<id>/`, `machine.json` `"sdk": "1.3"`, `"kind": "sample"`,
   identity `{"engine": 47, "page": 95}` (the lowest free numbers in the published layout; the
   layout decides). Files: `sample.cpp`, `display.h`, `display.cpp`, `panel.svg.fragment`, headers.
   A sample machine compiles one `sample.cpp` (no `sources`/`includes`): headers it shares with
   Wavestack (`warp.h`, `unison.h`, `lfo.h`, the bank record layout) must be copies inside its
   folder. Keep them identical with a machine test that compares the files, so the two never drift.
2. **definition.json**: four positions plus up to four alternates, as Wavestack; parameter order is
   the twin's own (it has no saved sounds yet) and then permanent. `resources`:
   `voiceCapacity` 8, `sampleAnalysis` the table budget in bytes (64 frames × 256 samples with mips
   is 63 KiB; 256 × 2048 is 1,020 KiB), `display` its frame budget. All analysis machines share 2 MiB
   at runtime, so keep the budget to what the largest table it accepts needs.
3. **Analysis** (`Preparation`, `analysis_words`, `prepare_begin`, `prepare_step`, `prepared`), on
   the file worker of each chip, integer-only and bounded per step (`prepare_step(frames, cursor)`
   is called with 4096 source frames per step, back to back, until done):
   - The loader keeps no WAV chunks (`clm `/`srge` are gone): find the cycle from the length.
     Frames divisible by 2048 → Serum/Vital cycles; otherwise by 256 → WaveEdit; otherwise decline
     (`analysis_words` 0: the screen gets `failed`, the voices silence). Stereo: use channel 0 or the
     mix; `rate` is the file's, ignore it for a single-cycle table.
   - Thin to the frame budget keeping first and last; normalize to the table's peak (a first pass);
     resample each cycle to 2^bits samples band-limited and build the mip levels as
     `tooling/wavetable.py` does, in integers. Put the result in Wavestack's record format so the
     voice and screen code read it unchanged; `info` can carry frames and bits.
   - Measure with `bin/cycles-sample` (below): the fixture's box filter prepares 256 × 2048 in
     12.6 ms. Aim for a few hundred ms at most for a 256-frame Serum table, and no step above a few ms.
4. **Voices**: `render_sample` reads `block.analysis`; null while pending or after a decline → write
   silence (or a quiet sine). `block.pitch` is the note's phase increment as for a synth; ignore
   `region`, `settings` and the transport. With 8 pooled voices `initialize` runs at each note start
   for a voice new to that note.
5. **Screen**: draw every `SampleInput` state truthfully (none: invite Shift + Sample; pending;
   failed: not a table; ready). Rebuild cached geometry when `serial` changes; never keep pointers.
   Read only `analysis.words`; the PCM is not available to the screen.
6. **Checks**: `bin/sdk test --machine machines/<id>` (builds its ABI-2 preview);
   `bin/cycles-sample machines/<id> --wav <table.wav>` for preparation, voice and display cycles
   with host/ISS bit-identity; `node tools/sample-screen-probe.mjs <build>/candidate/os.ldr
   <build>/analysis/module.map <id>` for the M1 routing and the GUI-side sample path in the built
   firmware's own code. `tools/wavestack/test_table.py --wav` writes a 256-frame Serum test table.
7. **Docs**: describe the twin in `docs/machines/wavestack.md` (route B is now taken) and its recipe.

## Verification (task #2661)

All on the Mini; no device operation.

- **Firmware build** (`bin/sdk build`, core collection + the seven xyboy machines + the fixture,
  published layout): stock and tool authentication, 101 exact edits, entry/loader preservation,
  independent rebuild, all pass; 990 KiB of 2040. The fixture got engine 48 / page 96 from the
  layout. The candidate boots to the FreeRTOS scheduler in `bin/xyemu boot` (as far as the
  emulator goes).
- **Personal kit** (`bin/sdk kit --personal`, seven xyboy + fixture): browser-kit reference
  verification of every selection against GNU ld passes; in headless Chrome the builder's preview
  of the fixture loads a WAV and draws it.
- **Firmware code on the ISS** (`tools/sample-screen-probe.mjs`): stock's page selector returns the
  record's own page (96); M1 turns reach stock's parameter setter on slots 0 and 2, a click then a
  turn on slot 4 (the alternate); an encoder-3 click no longer cycles a play mode; M2 keeps the
  stock sample branch. The GUI cache's worker prepares a 16 × 2048 table with the fixture's
  analysis in 3.2 ms; `sdk_sample_display` finds track 0's region by stock's path key and the
  binding draws it (4,615 cycles for that frame, lookup included).
- **Blackfin cycles** (`bin/cycles-sample`, fixture, 256 × 2048 Serum test table): preparation
  5.05 M cycles (12.6 ms) in 32 steps, worst step 0.40 ms; 2,480 cycles per voice block; display
  331–382 cycles per frame after the first (3,441). Analysis words and audio bit-identical with the
  host build.

## Device checks for Build 3 (#2659)

Nothing here can be exercised before the device: the emulator stops at the eMMC card. Check, in
this order, with a project you don't mind losing:

1. Boot: the build starts normally (it is the first with the samples service active).
2. Select the twin on an instrument track. **M1 shows its own screen**, not the waveform page;
   M2–M4 look as they do for a sampler.
3. Turn each M1 encoder: the header and the sound follow; click an encoder to reach its alternate;
   Shift + turn is fine. A click on the third encoder must **not** cycle a play mode. LFO to each
   parameter works.
4. Shift + [Sample] opens the browser on that track; scroll to a Serum table (try a 32-bit float
   export and a 16-bit file); leave the browser. Within about a second the screen shows the table
   (a progress popup may show while it prepares) and a held note plays it. A4 is 440 Hz, and the
   track's transpose moves it as it moves a synth (not twice, not at all).
5. Key + [Sample] behaves like a multisampler zone; the screen shows the first zone's table.
6. Save, reload the project, power-cycle: the table comes back. Two tracks with different tables
   play and draw their own.
7. Eight-note chords on two tracks: CPU meter, no dropouts. Load a second large table while
   chords play: no dropout while it prepares.
8. Delete the file over MTP while the project is loaded and reload it: the track is silent, the
   screen says so, nothing hangs.

**If anything misbehaves** (a boot hang, an assert, a frozen screen): reinstall the official
**OS 1.2.0 `.tfw`** as in the [review guide](review-guide.md) (builder → *Can't connect / OS file
missing → Help me recover it*: disable the dev menu, then te-boot → track 1 "upload firmware" →
copy the `.tfw`), then report what was on screen. Projects are files on the device and survive the
reinstall; a project that uses the twin opens that track as for any machine the installed firmware
lacks (its layout keeps the number reserved, so it never opens another machine).
