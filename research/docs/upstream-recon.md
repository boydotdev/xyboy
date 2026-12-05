# Open-XY upstream reconnaissance

Task 2622's findings, checked against the live snapshot captured on 2026-10-25
(America/Los_Angeles; 2026-10-26 UTC). Source: https://open-xy.com/.
This is a reconstruction of published browser code, not recovered C/C++ source.

## Snapshot and asset inventory

`upstream/2026-10-25/` preserves these response bodies byte for byte:

- `index.html`
- `assets/index-DlRQg3f2.js` (Vite loader)
- `assets/app-COFr44EU.js` (application)
- `assets/index-DL_Zq5SN.css`
- `kit.json` (630,438 bytes)

`SHA256SUMS` pins every response body. The original loader fetches `./kit.json`
and imports `./assets/app-COFr44EU.js`. Static inspection finds no other fetched
runtime assets: CSS has no font/image URLs; icons/device diagrams are inline SVG;
machine artwork and two preview WASMs are kit strings; the AudioWorklet source
is an embedded string made into a blob URL. External links are user navigation
(Ferret, Chrome, official TE update/help), not assets to mirror. `/LICENSE` returns
404; the full published MIT/GPL notices are in `kit.json.notices`, preserved
verbatim as root `NOTICE` and `kit/NOTICE`. Do not infer a blanket MIT license for
all bundled components: the notices identify each covered component.

Exact CSP, preserved in HTML and added as an HTTP header by our server:

```
default-src 'none'; script-src 'self' blob: 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src data: blob:; connect-src 'self'; base-uri 'none'; form-action 'none'
```

## User flow

1. Copy `os.ldr` off the OP-XY using the dev menu and MTP. It must be OS 1.2.0
   (2,365,184 bytes, SHA-256
   `e9dbdaa16e39446b267bee4c9e7256c491d167a1594a3a97343af35d74bc98f2`),
   or a recognized open-xy build whose exact stock input can be recovered.
2. Select machines within the 508 KiB machine budget.
3. Link selected objects, apply reviewed patches, assemble content/presets/artwork
   and ZIP. The patcher checks that undoing every edit restores stock; recognition
   also rebuilds candidate selections and requires a byte match.
4. Mac can transfer via WebUSB MTP; Windows uses ZIP/File Explorer. Web MIDI sysex
   controls the dev-menu setup flow. [Ferret](https://github.com/bagofwaffles/ferret)
   (MIT) is linked for MIDI help. Will performs device installs; agents never do.

## Kit and ABI

`format: opxy-browser-kit/1` contains:

- `profile`: BF707, module base `0x8D450D60` (2370112864), reservation 524288
  bytes, tables 4096 bytes, heap-fill range and 57 patches. Patches shrink heap
  `0x1400000` → `0x1380000`, redirect hooks/branches (including
  `extensions_synth_exit`, `extensions_screen_exit`,
  `extensions_catalog_checked`) and relocate engine records.
- `profileSource`: base64 exact JSON. Upstream pins SHA-256
  `fb2e68b15a1a8a177dd5308d5d89d584c837903ba89d043bd011d263f0321d2c`
  and checks the decoded JSON equals `profile`. The fork keeps the check with a
  separately reviewed/configurable constant in `src/config.js`.
- Identities: 63 engine slots, stock engines `[2,3,4,6,7,18,19,20,22,29,30,31,32]`,
  engine-none 33; 128 pages, page-none 81, sample pages `[2,7]`; effects
  `[1,2,3,4,6,7,8,11]`, effect page 21.
- Compiler provenance: `bfin-elf-gcc 8.0.0 (deanm1278/blackfin-plus-gnu e4408a1)
  + toolchain/gcc patches`.
- `definitions`: absolute symbols, including fm2op engine 34/page 82,
  macroosc engine 26/page 83, ringmod effect 1/page 21, timestretch engine 35/page 7,
  `stock_catalog_insert`, `stock_gui_role`.
- Four `machines`: fm2op (2op FM), macroosc (Macro Osc/Braids), ringmod effect,
  timestretch sampler. Controls, positions, catalog JSON fragments, eight default
  parameter slots (0..32767), absent-symbol bindings to `kit_absent`, and optional
  artwork/preview metadata. Only fm2op/macroosc have preview WASM and artwork here.
- 41 `objects`: base64 ELF32 Blackfin relocatables, machine-owned or shared SDK.
  SDK includes startup, registration, hooks, controls/control table, sample cache,
  pads and drum page. Each object is SHA-256 checked.
- `stockCatalog`, `screenTemplate` (480×220 SVG, four-control header), `notices`
  (Open-XY contributors MIT, Braids MIT, stm32loader GPL, Timestretch GPL).

The linker accepts ELF32 little-endian, machine 106, relocatable objects only.
No COMMON, extended symbol sections or REL; RELA types 6, 7, 10, 13, 18 only
(LUIMM16, HUIMM16, PCREL24, PCREL24_JUMP_L, BYTE4_DATA). Allocated sections are
text, rodata (including data.rel.ro), data/sdata and bss/sbss, with alignment,
bounds, duplicate-symbol and overlap checks. LDR uses ADI boot-stream 16-byte
headers, 0xAD signature, XOR checksum, FILL 0x100, FINAL 0x8000.

## Constraints for later machines

`startup.o` and `synth_control_table.o` enumerate the four machines by symbol name
(e.g. `fm2op_register`, `macroosc_screen_register`, value-format functions).
Adding JSON alone is insufficient: regenerate those SDK objects. No C/C++ source
or headers were published in the site, and objects have symbols but no debug info.
The preview WASMs have no imports and expose `opxy_initialize/start/render/destroy`,
`opxy_state_bytes`, `opxy_block_frames`, `opxy_sample_rate`, `opxy_voice_capacity`,
`opxy_display_*`/`opxy_segment_*`. They are the same DSP compiled for wasm32 and
are easier decompilation targets than Blackfin. Do not mistake preview behavior
for proof of target-device behavior.

`src/core.js` is extracted from the bundle through the ZIP writer. Scope-aware
renaming preserves local bindings; `docs/symbol-map.json` records the mapping.
`src/app.js` retains the UI/device/preview logic. Local short variable names remain
where their meaning has not yet been established. `src/index.js` replaces the Vite
preload wrapper with a small native module loader; no bundler is needed.
`tools/readable-source.mjs` records the initial reconstruction procedure; it is
not part of normal builds and will overwrite later source edits if rerun.

## Validation

Node executes the original, unmodified core byte range in a separate VM, with no
DOM or device API. All 15 nonempty selections compare linked modules, patched
firmware, content files and ZIP bytes against the actual fork core. Both versions
recover the exact stock bytes and selected machine IDs. Private firmware stays in
memory and is never written by tests. Missing fixture means an explicit skip.
Kit unpack/pack is byte-identical for the pinned compact JSON, including key and
array order. Packing edited binaries recalculates object/preview hashes; profile
review and its pin remain an intentional separate operation.

Browser smoke also exercised local firmware selection, machine selection, preview
audio and build-to-ZIP readiness without device access. Its observed HTTP requests
were only HTML, CSS, kit JSON and the four fork JS modules; no missing assets or
page errors were observed. The preview worklet is created from the embedded blob.

Correction to the task-2622 summary: the published module base is decimal
2370112864 = `0x8D450D60`; the earlier hexadecimal spelling `0x8D44C060`
was inconsistent. The kit itself was never changed. Use the pinned profile as
the authority for addresses.
