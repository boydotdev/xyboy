# tools/perf — stock OP-XY audio-path profiler

Drives the stock OS 1.2.0 `os.ldr` on the #2637 full-OS emulator (`../xyemu`) and calls the OS's
own audio functions directly, so the stock synth/mixer/FX path can be profiled and rendered
without the device. Background and results: [`../../docs/perf-2638.md`](../../docs/perf-2638.md).

Point `OS` at Will's stock firmware (read-only, outside every checkout):

```sh
export OS="$HOME/Library/Application Support/OPXY-SDK/private/stock-1.2.0/os.ldr"
```

(`harness.mjs` defaults to that path if `OS` is unset.)

| Command | Output |
|---|---|
| `node prof.mjs '{}'` | per-function cycle profile + ROM calls (busy 8-track scene) |
| `node prof.mjs '{"voices":0}'` | idle scene (FX sends live, no notes) |
| `node cprof.mjs` | L1 I/D cache line fills per block, by region and function |
| `node romcyc.mjs` | boot-ROM (CCES runtime) cycle cost per block |
| `node baseline.mjs` | deterministic per-engine render fingerprints (equivalence oracle) |
| `node perfpack.mjs --package PKG --sdk SDK` | generates the SDK perf pack (`--perfpack on`) from a pack-off scene package ([`../../docs/perf-pack.md`](../../docs/perf-pack.md)) |
| `node perfpack-check.mjs --off PKG --on PKG` | the pack's emulator proof: 2 s boot per chip role, free-L2 watch, full-OS scenes bit-exact (real and virtual CYCLES), cycles, cache fills |

Cycle counts are the emulator's **ideal-memory** model (no cache-miss or interrupt time); they
rank work and prove bit-exact equivalence, not device cycles. Device numbers come from the
Projects-page CPU meter at the plugin review (#2635).

Files: `harness.mjs` (boot + direct OS-call harness, with breakpoint/fetch hooks), `stock.mjs`
(stock audio entry points and the benchmark's track setup), `scene.mjs` (idle/busy project
builders), `prof.mjs`, `cprof.mjs`, `cachesim.mjs` (L1 cache model as the OS configures it),
`romcyc.mjs`, `baseline.mjs`, `wav.mjs`, `reloc.mjs` (function extents and the branches a copy
must re-aim), `perfpack.mjs`, `perfpack-check.mjs`. `stock.mjs` `initAudio` calls whatever the
image's main init calls at `0x8c0bac10` (stock's audio init, or the perf pack's init hook).
