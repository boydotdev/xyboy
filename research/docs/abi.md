# OP-XY machine ABI and the xyboy SDK

Task 2625 reverse-engineered how open-xy machines plug into OP-XY OS 1.2.0 and turned it
into source: headers in `sdk/include/opxy/`, per-machine manifests in `machines/<id>/`, and
a generator (`tools/xykit.mjs`) that writes the SDK objects that enumerate machines.
Evidence: Blackfin disassembly of the 41 shipped kit objects, the two preview WASMs (they
carry a name section with C++ signatures), and the stock firmware image (RE helper:
`tools/fw-image.mjs`, images go to `~/.cache/xyboy-fw`, never into the repo).

**Proof the reading is right:** `reference/fm2op/engine.cpp`, written from this ABI and
built through `opxy/synth.h`, renders **bit-identically** to upstream's shipped
`fm2op` preview (384,000 samples: 4 voices, retriggers, parameter sweeps, pitch glides;
`make reference`). The generated `startup.cpp` compiles to upstream's `startup.o` except
one basic-block order; the generated control table matches upstream's entry for entry.
Building with only upstream's four machines reproduces upstream `kit.json` byte for byte.

## Quick start: a new machine

```
machines/<id>/machine.json   # manifest (below)
machines/<id>/engine.cpp     # DSP, ends with OPXY_SYNTH(<id>, <namespace>, opxy::kOsVoices, peak)
make kit                     # -> build/kit.json, build/preview/<id>.wasm, footprint table
make test                    # quick sanity: links, OS patch/restore, preview renders
```

Nothing else. **There is no central machine list**: the generator discovers
`machines/*/machine.json`, so parallel machine tasks never edit a shared file. A machine
only defines symbols with its own prefix; the generated `startup.o`/`synth_control_table.o`
reference every machine, and machines missing from a selection resolve to `kit_absent`
through the kit's `absent` map (generated too).

`machines/testsaw/` is the minimal example (PolyBLEP saw, Level/Detune/Cutoff/Decay).
It has `"release": false`; `node tools/xykit.mjs --release` drops such machines.

Headers (`sdk/include/opxy/`): `abi.h` (records, vtables, constants, sizes asserted),
`q31.h` (`mul_q31`, `table_lerp`, clamps — same results on both targets), `synth.h`
(`OPXY_SYNTH`), `sdk.h` (functions the shared SDK objects export: registration,
`sdk_synth_title_slot`, value formatters). Tools: `tools/xykit.mjs` (generate/build),
`tools/elfdump.mjs` (data sections + relocations of an object), `tools/objdiff.mjs`
(compare two objects' linkable content), `tools/fw-image.mjs` (private RE images).

### Manifest (`machines/<id>/machine.json`)

| Field | Meaning |
|---|---|
| `id` | `[a-z][a-z0-9]*`, ≤ 15 chars. Also the symbol prefix, the stock engine name and the catalog `type`. Equals the directory name. |
| `name`, `description` | Shown by the builder site. |
| `kind` | `synth` or `effect`. (`sample` needs a generated `sample_callbacks.o`; only upstream timestretch for now.) |
| `identity` | `{ "engine": N, "page": P }` (synth) or `{ "effect": N, "page": 21 }`. Take yours from the allocation table below. |
| `controls[]` | 1–8 entries `{ name, knob: 0..3, format, default, label? }` in parameter order (parameter *i* = `params[i]`). |
| `controls[].format` | `percent` (q31 → `0.0`–`100.0`), `ratio:a,b,…` (anchors in tenths, shown `x.y:1`), `none` (stock display), `custom` (you export `<id>_format(unsigned long p, long q31, char* out)` returning 1 if it wrote). |
| `controls[].default` | Catalog default 0..32767 (OS scales to q31). |
| `controls[].label` | Device label, default `name` lowercased (≤ 15 chars). |
| `sources` | `.cpp` files in the directory; each becomes `<id>/<file>.o` and all of them form the preview WASM. |
| `budgetBytes` | Optional hard cap on the machine's linked footprint; `make kit` fails above it. |
| `screen` | Task D: `{ "stateBytes": N }` plus the `<id>_screen_*` symbols. Omit for no screen. |
| `previewMemoryBytes` | Preview WASM memory (default 1 MiB). |
| `release` | `false` keeps the machine out of `--release` kits. |

Upstream machines have thin overlays (`"upstream": true`, `screen`, `formats`); their
objects and metadata stay exactly as shipped in `kit/`.

## Toolchain rules (Blackfin)

Flags: task B's `toolchain/flags.mk` `BFIN_FLAGS`, plus sibling calls (upstream objects
tail-call with `JUMP.L`, `R_BFIN_PCREL24_JUMP_L` links fine), `-fno-merge-constants`
and `-Isdk/include` (see `tools/xykit.mjs`).

* **`-fno-merge-constants` is required for any string literal.** GCC marks
  `.rodata.str1.4` `SHF_MERGE|SHF_STRINGS`; the browser linker rejects that
  (`Unsupported allocated section flags`). Upstream's unpublished GCC patch evidently
  clears the flags (their `.rodata.str1.4` is plain `A`).
* **Never write `(int64_t)a * b`.** GCC lowers it to `___muldi3`, which no kit object
  provides. Use `opxy::mul_q31` (`opxy/q31.h`): one `Rd = Rs * Rt (T)` instruction on
  Blackfin, `floor(a*b / 2^31)` saturated at `0x7fffffff` in WASM — bit-identical, and
  exactly what upstream's code and preview use. Integer `/` and `%` are fine
  (`sdk/divide.o` exports `___divsi3 ___udivsi3 ___modsi3 ___umodsi3`).
* ABI symbols carry exact names via `OPXY_ASM_NAME` (`extern "C"` alone gets a leading
  underscore). Machine-internal code can stay `static`/anonymous.
* No floats, no globals with constructors, no `new`, no libc beyond `_memset`/`_memcpy`
  (`sdk/memory.o`). The preview build gets `sdk/src/preview_runtime.cpp` for the same two.

## The module and its tables

All selected objects link into one module at `0x8D450D60` with a 524,288-byte
reservation, of which the last 4,096 bytes are OS tables relocated there by the profile
patches: the screen slot table (128 pages × 4 bytes at `0x8D4CFD60`) and the engine
table (63 × 48-byte entries at `0x8D4CFF60`). **Machine budget: 508 KiB**
(`reserved − table_bytes`) for text + rodata + data + bss together. BSS is zero because
the stock heap zero-fill covers the reservation.

## Startup and registration flow

Profile hooks redirect three OS points into the module:

* `extensions_synth_exit` → `sdk_startup_synth` (audio role): every effect's
  `<id>_fx_register()`, then, unless `stock_gui_role() != 0`, every engine's
  `<id>_register()`.
* `extensions_screen_exit` → `sdk_startup_screen` (GUI role): for each engine, register its
  screen first (`<id>_screen_register() == 1`) and then the engine; screenless engines
  register directly.
* `extensions_catalog_checked(catalog, name, engine)` (wraps `stock_catalog_insert`): an
  entry with `engine == 33` (none) is dropped; an entry whose name is one of ours is only
  inserted if `engine == <id>_engine_id && <id>_ready() == 1`; all other entries pass
  through. Machine catalog JSON is spliced into the stock catalog by the builder.
* `sdk_screen_next`/`sdk_screen_owned(page)` let page navigation step onto our pages
  only when that machine is ready.

Generated per machine (`build/gen/<id>/registration.cpp`): `<id>_name`,
`<id>_parameter_name`, a 24-byte `opxy::Record`, `<id>_register`
(`sdk_register_engine`), `<id>_name_matches` (`sdk_name_matches`), `<id>_ready`
(`sdk_engine_ready(&record, screen-or-null)`) and, with a screen, `<id>_screen_register`.

`opxy::Record` = `{factory, parameter_name, name, id, page, flags}` (flags 1 = sample).
`id`/`page` are the absolute kit definitions `<id>_engine_id`/`<id>_page_id` (emitted by
the generator from the manifest). The registry copies it into the OS's 48-byte engine entry
`{factory, parameter_name, flags, page, char name[32]}` via the stock add function
`0x8D505ECC`, then verifies by name lookup. `sdk_register_engine` returns 1 added,
2 already present (the second startup role), −1 invalid record (id ≥ 63, page 0 or ≥ 128,
empty name), −2 slot holds another record, −3 name table not ready, −4 name taken by
another id, −5 verification failed. Names are stock small strings (inline ≤ 15 chars).

## Synth voice ABI

`void* <id>_factory(uint32_t slot)` returns an object whose first word is a vtable.
**`slot` is the OS voice index 0..26**: the OS allocates exactly 27 voice objects at boot
(`0x8D51BB10`: 27 × `alloc(0x13C)`, ctor stores `i` in byte 0) and passes that byte to the
factory (`0x8D51A2C6` → `0x8D506842`). Upstream over-allocates (fm2op 256 slots, macroosc
128). Never return null for a slot the OS can pass — the OS stores the result and carries
on (`0x8D50686E`). `OPXY_SYNTH(…, opxy::kOsVoices, …)` gives every slot storage.

The 11-word vtable, confirmed against all nine stock voice vtables (`0x8404A0C8…`):

| Word | Use | Synth implementation |
|---|---|---|
| 0, 1 | complete / deleting destructor (voice released) | `destroy`, return 0 |
| 2 | `int render(self, int32_t out[64], const int32_t params[8])` | the DSP; return 0 |
| 3 | base no-op; never overridden by synths | no-op |
| 4 | `start(self)`: note-on / retrigger | engine `start` |
| 5 | base no-op (stock one-shot voice: trigger with a byte arg) | no-op |
| 6 | base returns 0 (stock one-shot: state query) | 0 |
| 7 | base no-op (stock one-shot: release → state 2) | no-op |
| 8 | stereo flag: 0 mono, 1 stereo (sample engines) | 0 |
| 9 | base returns 0 | 0 |
| 10 | stock base-class entry `0x8D504B74`, copied verbatim | same |

Render contract (identical in the preview ABI):

* **Block** 64 frames, **sample rate** 44,100 Hz.
* **Output** mono `int32` per frame. Upstream engines peak at 2^28 (fm2op) to ≈2^28.9
  (macroosc); declare your peak to `OPXY_SYNTH` for preview normalization.
* **Parameters** 8 nonnegative q31 words (0..0x7FFFFFFF), from catalog `default_params`
  0..32767 scaled by the OS. Knob *k* edits whichever parameter is currently on it.
* **Pitch**: one `uint32` phase increment per frame (`f / 44100 · 2^32`), so glide and
  bend are per-frame. On device the OS writes the current voice's block at L1
  `0x11904B00`; the SDK passes it as `increments`.
* **No gate or velocity input.** `start` is the note-on; the OS applies its own amp
  envelope and velocity to the output. Engines that want their own envelope (fm2op's
  modulation decay, testsaw's decay) run it from `start`.
* `id` passed to engine functions is `slot + 1`.

The SDK splits an engine into `initialize/start/destroy/render(Voice&, Shared&, id, …)`
— the same split upstream used (see the preview name section) — and `OPXY_SYNTH` emits
the Blackfin factory + vtable or the preview exports (`opxy_preview_abi` = 1,
`opxy_state_bytes/alignment/parameter_count/block_frames/sample_rate/output_peak_q31/
voice_capacity/voice_state/initialize/start/destroy/render`, `__heap_base`; 8 audition
voices; no imports). The browser preview UI additionally needs artwork and graphics
metadata (`opxy_display_*`), which is task D; until then new machines are not given a
`preview` entry in kit.json and their WASM is exercised headlessly by `make test`.

## Controls, alternate layers and value formats

`sdk_synth_controls` (generated) has one 28-byte entry per synth/effect:
`{id, ready, uint8 next[8], uint32 formatted, format, uint8 effect}`, then an
identity terminator. `sdk/synth_controls.o` (shipped, unchanged) uses it:

* **`positions` = the knob each control lives on.** Several controls on one knob form an
  alternate layer: pressing that knob cycles through them (`next[p]`). Macro Osc's
  `[0,1,2,3,3]` puts FM Ratio and FM Depth on knob 4, so `next = [0,1,2,4,3,…]`.
  The generator builds `next` from the manifest's `knob` fields. The OS remembers the
  visible layer per track (`sdk_synth_shown`); `<id>_parameter_name` labels the knob via
  `sdk_synth_title_slot(engine, knob)`.
* **`formatted`** bit *p*: parameter *p* is drawn by `format` and its encoder steps are
  divided by 10 (finer turning). Set for every control whose format isn't `none`.
* Shipped formatters: `opxy::platform::control_tenths(out, tenths, suffix)` and
  `control_ratio(q31, anchors, count)` (piecewise-linear over anchors in tenths).
  `percent` = `percent_tenths(q31)` (rounded `q31·1000/2^31`).

## Effect ABI (from Ring Mod)

`<id>_fx_factory(void* storage)` constructs in place into OS storage (null → null) and
returns it; Ring Mod's object is 32 bytes (vtable + 28). Vtable (8 words): dtor, deleting
dtor, no-op, returns 0, **`process(self, int32* a, int32* b, const int32* params)`**
(64 frames in place; `params` is the 4th, stack-passed argument), reset, returns 0,
**`dry_level(self, params)`** (q31 dry mix; Ring Mod returns `params[3]`). Effect ids must
be one of the profile's replaceable stock effect ids `[1,2,3,4,6,7,8,11]` on page 21.
The OS-side storage size limit is not yet known; stay ≤ 32 bytes or verify first.

## Screens (task D)

`opxy::Screen` = `{state, state_bytes, vtable, asset, ctor}`. `sdk_register_screen`
requires `state` to be all zero, calls `ctor(state, page)` and checks
`state[0] == vtable`, `state[1] == asset`, `state[3] == page`, `state[4] != 0`.
fm2op's state is 0x110 bytes, macroosc's 0x404. A synth without a screen registers,
links and passes `ready` (testsaw does) — but its page has no GUI object, and what the
OS shows for such a page is **unverified on device**. Every shipping synth gets a screen.

## Identity allocation

Stock OS 1.2.0 registers exactly the 13 profile engines (`0x8D5061C4…`: 3, 4, 2, 18, 32,
19, 20, 22, 31, 6, 7, 29, 30); engine 33 is "none"; pages 0–80 are stock, 81 is none.
Synth engines need 1–62 minus those; synth pages 82–127; sample engines > 33 on pages
2/7. Upstream uses engines 26, 34, 35 and pages 82, 83. Reserved here (use these):

| Machine | Task | Engine | Page |
|---|---|---|---|
| fm2op (upstream) | — | 34 | 82 |
| macroosc (upstream) | — | 26 | 83 |
| timestretch (upstream, sample) | — | 35 | 7 |
| ringmod (upstream effect) | — | effect 1 | 21 |
| reese | #2628 | 36 | 84 |
| hoover | #2629 | 37 | 85 |
| lab808 | #2630 | 38 | 86 |
| wavetable | #2631/#2632 | 39 | 87 |
| patchboy | #2633 | 40 | 88 |
| testsaw (SDK proof, not released) | #2625 | 62 | 127 |

lab808: if it becomes a sample-kind drum engine it keeps engine 38 (> 33) and moves to a
stock sample page; that also needs the sample-callback generator.

## Memory budget

Footprint of each machine as linked (KiB; `make kit` prints this, `build/kit-report.json`):

| Owner | text | rodata | data | bss | total |
|---|---|---|---|---|---|
| fm2op | 4.1 | 6.9 | 0 | 12.9 | **23.9** |
| macroosc | 35.2 | 62.5 (resources 75 KB object) | 0.7 | 208.9 | **307.4** |
| ringmod | 1.2 | 0.7 | 0 | 0 | **1.9** |
| timestretch | 17.9 | 1.4 | 0 | 67.1 | **86.4** |
| SDK (always) | 3.5 | 0.3 | 0 | 0.1 | **3.9** |
| SDK samples service (with timestretch) | 8.8 | 0.2 | 0 | 39.3 | **48.2** |
| testsaw | 0.6 | 0.1 | 0 | 0.4 | 1.1 |

Upstream's footprints are mostly voice BSS sized for 256/128 slots; macroosc alone is
60% of the budget. New machines size voices for 27 slots, so:

| Target (`budgetBytes`) | reese | hoover | lab808 | wavetable (incl. tables) | patchboy |
|---|---|---|---|---|---|
| KiB | 48 | 64 | 48 | 256 | 48 |

All five + SDK = 468 KiB, leaving 40 KiB (fm2op + ringmod still fit: 494 KiB).
Macro Osc and Timestretch remain choices the user trades against these in the picker.
Set `budgetBytes` in each manifest; the build fails when a machine exceeds it.

## Verification entry points

* `make kit` — build `build/kit.json` (all machines) and previews.
* `make test` — sanity: every combination that fits links; the patched stock OS
  (`OPXY_STOCK_LDR`, default Will's task-2622 attachment, read only) restores to stock
  and is recognized; upstream-only build equals upstream `kit.json`; every preview
  renders a finite, non-silent, bounded note.
* `make reference` — fm2op reconstruction bit-identity.
* `npm test` — the upstream golden suite (task A).
* `bin/xyemu compare|play|boot|check <id>` — run the machine's real Blackfin object on the
  emulated BF707: bit-exactness against the preview, WAV, cycle counts, screen frames
  ([emulator.md](emulator.md)).

## Known unknowns

* Vtable words 3, 5, 6, 7, 9 for synth voices: base behavior known, when the OS calls
  them for synths is not. Release (word 7) may be a usable note-off hook; verify on device
  before relying on it.
* Effect storage size; screenless-page behavior; sample-kind generation.
* With new machines in the kit, firmware built by upstream open-xy no longer matches any
  selection, so `recoverStockFirmware` throws although the stock bytes restore. Task K:
  return `{stock, selected: null}` in that case.
* Device CPU headroom per voice is unmeasured on hardware; 27 voices × render cost must fit
  the OS's audio budget (#2635 acceptance). `xyemu play --stats` gives an uncalibrated
  estimate (sim/bfin cycle model, 400 MHz assumed — see [emulator.md](emulator.md)).
