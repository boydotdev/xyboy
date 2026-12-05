# xyemu boot — the whole OP-XY OS on an emulated BF707 (task #2637 spike)

`bin/xyemu boot` loads a firmware `os.ldr` (stock 1.2.0, or a `sdk.py build` candidate) into an
emulated BF707 and runs the real OS. **Status: milestone (a) reached.** The FreeRTOS scheduler runs:
1 kHz tick, user-mode tasks, context switches.

Boot then stops at two hardware dependencies that a time-boxed spike cannot cover. The audio role
waits for an SD/eMMC card, and the GUI role waits for a DMA completion interrupt. So engine
registration (b), audio (c), screen (d) and input (e) are **not** reached. Where it stalls and what
each next step would take is set out below. It is a tool for agents, not a gate.

```sh
OS="$HOME/Library/Application Support/OPXY-SDK/private/builds/core-2641/candidate/os.ldr"
bin/xyemu boot "$OS" --script tools/xyemu/scripts/scheduler.txt   # expect scheduler: PASS, ~3 s
bin/xyemu boot "$OS" --role gui --ms 400 --json                   # the other chip's view
```

## Options and script commands

`--role audio|gui` (default `audio`), `--ms N` (device milliseconds, default 400, without a script),
`--script FILE`, `--json`.

Script lines:

* `run 400ms` / `run 1s` runs device time at 400 MHz; `run 50M` runs 50 million instructions.
* `report` prints cycles, device ms, host ms, interrupts per IVG, core timer ticks, task entry PCs,
  exceptions and fault.
* `expect scheduler` passes when the 1 kHz tick runs and at least two tasks have been entered; it
  sets exit code 1 on failure.
* `stall` profiles 2M instructions and prints the hottest PCs and the most-polled unmodelled MMR.
* `mmr [N]` prints the unmodelled-MMR log with BF70x register names.
* `rom` prints the boot-ROM calls with each identity's confidence.
* `cec` prints the EVT table, IMASK, IPEND and ILAT.

Stock 1.2.0 and the core-collection build both reach the scheduler.

## What the image told us

* **Two Blackfins, one image.** The firmware contains `main_thread_bfm.cpp` (master) and
  `main_thread_bfs.cpp` (slave). Upstream's "GUI role" and "audio role" are two BF707s running
  the same `os.ldr`. The role is a strap pin read at boot (`stock_gui_role`, 0x8D5C200C, reads byte
  0x86C0F960, set from PORTA bit 2). The GUI role configures SPI2 as **master** and the audio role
  configures it as **slave**: the "master/slave SPI bridge" links the two chips, not an STM32.
  PORTA bits 0 and 8 index a board-revision table at 0x840AC00C (0xFF, 4, 5, 6). The emulator
  straps revision 6.
* **No init blocks.** The LDR loads straight into L1 (0x118…–0x11B…), L2 (0x0800…) and DDR
  (0x84…–0x8FED…) and enters at 0x11A00000. The on-flash bootloader has already set up clocks
  and DDR.
* **Core clock is 400 MHz, from the image itself.** The OS converts CYCLES to microseconds by
  dividing by 400 (0x11A00174). #2636 could only assume this.
* **FreeRTOS v10.0.0** (`heap_4.c`). Tasks run in **user mode** (USP plus RTI out of IVG15) and yield
  with `RAISE 14`. The tick is the core timer (IVG6) every 400,000 cycles.
* **The BF707 boot ROM is a hard dependency.** The OS makes about 6,000 calls into about 60 entry
  points of the 512 KiB on-chip L2 mask ROM (0x04000000). That ROM holds the CCES runtime: memcpy,
  memset and str*, the switch-dispatch helper, 32/64-bit divide and modulo, IEEE single-precision
  soft float and libm. No shipped file contains it and no address table is published. The OP-Z
  notes (github.com/ioma8/opz-firmware-notes) hit the same wall on the same chip family and
  stopped there.

## How it works (`tools/xyemu/`)

| File | Role |
|---|---|
| `cpu.mjs` | #2636's ISS, extended. A linear sweep of every OS code segment (583,105 instruction slots) now decodes with no gaps: the Blackfin+ 64-bit forms (absolute load/store, absolute or relative JUMP/CALL, 32-bit immediates), 32×32 multiply and 72-bit `A1:0` MAC, LSETUP immediate/Z/LEZ, exclusive load/store, `Dreg = !CC`, add-with-carry. It also models ASTAT flags (AZ, AN, AC0, V, VS, AQ, with CC2stat), DIVS/DIVQ, the 16-bit and vector DSP shifts and ALU forms, system registers, RTI/RTX/RTN/RTE, RAISE/EXCPT/IDLE/CLI/STI, and `runOs()` (events, interrupts, IDLE, an optional trace ring). Machine-mode `run()` is unchanged: #2636's `compare` is still bit-identical for testsaw, fm2op and macroosc. |
| `system.mjs` | The CEC, ported from sim/bfin `dv-bfin_cec.c`: priorities, nesting, IRPTEN, the user/supervisor SP swap. Also the core MMRs at 0x1FC00000, the core timer, and the event queue. |
| `bus.mjs` | The memory map: L1 at 0x11800000 (4 MiB window), L2 at 0x08000000 (256 KiB, the OP-XY's size: #2754; accesses above fault, except the emulator-only harness scratch at 0x0807f000), DDR at 0x80000000 (256 MiB), MMR devices. Every unclaimed MMR access is logged and backed by a register file. |
| `rom.mjs` | Boot-ROM emulation: 38 entries (17 `sure`, 21 `likely`), each identified from its call sites, with the evidence beside it. An unknown entry faults, naming its caller and R0–R3. |
| `peripherals.mjs` | CGU0 (PLL locked), DMC0 (idle, init done, self-refresh acknowledged), SEC0 (sources, CSID claim, END), GPIO A–C with straps, and MSI0 answering "no card". |
| `ldr.mjs` | The BF70x LDR reader, same format as upstream `tooling/formats.py`. |
| `bf70x-mmr.json` | 3,025 BF70x register names and addresses, from github.com/hekar-lab/Ghidra-BlackFinPlus. |
| `cli.mjs`, `scripts/` | The `boot` command and the milestone script. |

Blackfin+ encodings come from the Ghidra Blackfin+ spec above, because the ADI Blackfin+ manual
was not downloadable here. That spec swaps round/truncate for the 32-bit extract; the bit-exact
`(T)` result from #2636 settles that **TNS = 1 means truncate**.

### Behaviour that is inferred, not documented

* **User-mode `RAISE` is allowed.** Classic Blackfin makes RAISE supervisor-only. The shipped
  scheduler raises IVG14 from user-mode tasks and works on the device, so the model does not check
  it.
* **ROM semantics.** `likely` entries fit every inspected call site but have a plausible sibling,
  such as signed versus unsigned, or `<` versus `<=`. Division by zero returns 0. Soft float uses
  correctly rounded IEEE single precision, so denormal and NaN behaviour may differ from ADI's
  code. A wrong identity shows up as divergence later, not at the call. The first such bug found
  (a missing AZ flag on 32-bit shifts) was a CPU bug, caught by FreeRTOS's own heap assert.
* **Cycle model.** sim/bfin's table, one cycle per memory access, no caches. ROM calls cost a
  rough estimate per routine. Device time in reports is modelled cycles divided by 400 MHz.

## Where it stalls and what it would take

**Audio role** (the default, `bfs`) has the scheduler running. Its storage task spins in
`while (card_detect() != 0)` (0x8C04A524 → 0x8C04972C, reading `MSI0_CDETECT`). The synth
initializer, and with it every SDK hook (0x8D5063B2), has not run. To go on:

1. **eMMC card model** behind the DesignWare MMC host (MSI0, driver `adi_rsi_synopsys_3891-0.c`).
   It needs CMD/response sequencing for eMMC init (CMD0/1/2/3/7/8/9/13/16/17/18/24/25/6), the
   internal DMA (IDMAC) descriptor chain, the boot and general-purpose partitions the strings name,
   and interrupts through SEC. Roughly a few hundred lines.
2. **A filesystem image.** The OS mounts FAT32 at `/fat32` (presets, samples, projects) and also
   yaffs. Its expected content (factory presets and samples, stock SVG screen assets the GUI
   parses) exists only on Will's device. A blank or synthesized FAT32 image may get the audio role
   through the synth initializer (b). Stock screens almost certainly need the real assets. Getting
   an image means a device-side dump, which per the ground rules waits until after #2635.
3. **More ROM entries.** About 20 called entries are still unidentified, in the 0x0401… libm range
   and 0x4022/0x4023 helpers, and boot meets them as it goes.

**GUI role** (`--role gui`, `bfm`) stalls before its scheduler starts. Code at 0x8C0C3634 waits for a
flag that a DMA-completion ISR sets after an SPI0 transfer on DMA11, started from 0x11A0183C. To
go on:

1. **DMA v2 engine.** Register/descriptor modes, completion status, and the channel-to-SEC-source
   map, which can be recovered from the OS's SEC0_SCTLn programming and handler installation.
2. **SPI0/SPI2 peripherals,** and for any real GUI behaviour **the second BF707**: two machines in
   lockstep with the SPI2 bridge between them, "teserial" messaging on top. Engines register on the
   audio chip; screens, the catalog and input live on the GUI chip. So (b) end to end, plus
   (d) and (e), need both chips.
3. UART0 is enabled on the GUI role. Capturing it as the console log is a cheap first win once
   that role runs.

**(c) audio and (d) screen** come after that: SPORT/I2S plus the codec on the audio chip, and the
480×220 display on the GUI chip. Neither is reached.

Estimate: storage alone is a day or more of focused work and still depends on content that only
the device holds. The two-chip bridge is a larger step on top. That is disproportionate for this
spike, so it stops at (a). The per-machine emulator (#2636: real Blackfin code, WAVs, cycles,
frames) remains the practical e2e check until then.
