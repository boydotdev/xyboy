# Wavefile — storage and mapping audit (#2662)

Wavefile is the new storage twin, engine **47**, page **95**. Wavestack remains
**43/91** with the same parameter IDs, order, Table buckets and presets. The
conversion, voice, screen and preview evidence are described in
[Wavestack's storage section](../../machines/wavestack.md#storage-verification-2662).

## Mapping decisions

| Slot | Voice and screen use | Audit decision |
| --- | --- | --- |
| 0 Mode | `mode_of`: floor((word >> 16) × 10 / 32768); same enum order as the importer, bend..fold | Every boundary and header agrees; exhaustive 32,768-word test. A file replaces the Table selection only on this new machine |
| 1 Position | `position_of` over the prepared record's frame count; neighbouring frames crossfade | Header is the actual one-based frame, rounded, not a percent. The normalized definition remains 0..1 because frame count depends on the file |
| 2 Warp | `warp_setup(record.warp, word >> 16)` for both paths | Zero is plain for every mode; the header shows 0..100 |
| 3 Unison | Same gains, cents, copy phases and fan as Wavestack | Header is audible copies, x1..x4. The normalized 0..1 definition drives the continuous fades/spread, not a discrete copy selector |
| 4 LFO | Identical `choice_of`, `mode_of`, `sub_of`, filter and sub math from Wavestack | Nine label centres agree; every one of the original normalized words keeps its filter-mode group |
| 5 Rate | Identical exponential step, capped at 20 Hz; `.05hz`..`20hz` from the actual step | Header has real Hz. Builder's generic slider readout is still normalized percent; this inherited display difference changes no stored words |
| 6 Depth | Same bipolar amount, cutoff opening and sub-follow level | Centre bypasses; left opens and right closes. Header -100%..+100% |
| 7 Start | Same loop start phase / single-sweep progress | Header 0..100; restart and track changes use Wavestack's state logic |

The R3 tool ran against a private adapter feeding **the real prepared bank** to
Wavefile's original `render_sample` and sample-display callback. It supplies no
alternative DSP or drawing implementation. Its audio sweep uses a public
256-frame Sine To Sawtooth HQ table, retained as 64 frames. The mechanical report
and all sheets are attached to the task thread.

## Mechanical findings reconciled

- Position/Unison's numeric header flags are the intentional units above. Changing
  them to percent would discard useful information. Wavefile's Mode enum and all
  other device headers agree with their mapped values.
- With Warp zero, Mode is inaudible by design. The tool repeats it with Sync Lead
  and finds every boundary in the definition's order.
- At Depth centre, pump / once+ / env can be identical: bypass leaves the sub
  at its full level. This is the same behavior as Wavestack. Tests and the
  Wah Pad/Sub Pluck/Pump Pad contexts exercise the filter and sub at nonzero depth.
- Slow Rate values take longer than a one-second audio window to separate. The
  step is monotonic across all 65,536 Q15 input steps; the screen integrates the
  same step. Start selects phase, so energy and brightness need not increase.
- Depth close to centre has little audible effect with the filter nearly open;
  its end steepens as the cutoff crosses harmonics. Ink is not a monotonic proxy
  for bipolar cutoff or for different waveforms. No sound-changing fix is justified.
- Position's plateau around 75–88% is in the public table: its last frames barely
  differ. The machine scans/crossfades all 64 frames. No fabricated shape or
  brightness ramp was added to hide the source's content.
- M4 destinations follow the declared names: Mode, Position, Warp, Unison, LFO,
  Rate, Depth, Start. Mod-matrix synth1–4 are the first four. The firmware's own
  controller confirms normal turns on slots 0/2 and an alternate turn on slot 4;
  M1 encoder 3 no longer cycles sample play mode. M2 keeps the stock route.

## Compatibility and timing

Wavestack's `voice.h` and `screen.h` were extracted without changing their maths;
Wavefile carries byte-identical copies enforced by a test. The only wrapper
change in Wavestack is supplying `table_for(parameters[0])` to that shared code.
Its default, every preset, endpoints, quarters and 120 randomized control sets
(**177 cases**) render bit-identical to task/2654. Default/stress display streams
(**450 frames**) also match. Both checks were repeated with a real imported user bank
and passed again. The foundation audit's **33 compatibility cases**
pass both saved-project and new-default comparisons; no parameter was renamed,
added or moved on Wavestack.

| ISS check, 400 MHz ideal memory | Result |
| --- | --- |
| Preparation, 256 × 2048 source → 64 × 256 + mips | 58,856,126 cycles / 147.14 ms |
| Largest worker step, 96 calls | 779,784 cycles / 1.95 ms |
| Audio, defaults / heavy FM+Warp+Unison+pump maximum | 6,798 / 21,390 cycles per voice block |
| Ready display, default / stress maximum | 63,213 / 193,513 cycles per frame |
| Ready display host/native | All 450 frames identical and valid |
| Empty / loading / failed | All 120 frames per state identical and valid |
| Wavestack display maximum after refactor | 192,394 cycles; all 450 host/native frames identical |

These are callback costs; stock graphics, scheduling, interrupts and cache
misses are additional. Device review remains #2659. No mapping fixes or
saved-project sound changes were made in #2662.

## Integration recheck (#2659)

Re-ran the real converter, audit, sweeps and native frame comparison against
SDK 4987962 using Sine To Sawtooth HQ (SHA-256
`2e91c6a4864cb006047a405ecc12cf5ccf1455bed1f2d838792abf70a66e9a0e`).
All 120 animation frames match, no invalid frames/warnings. Preparation is
147.14 ms (worst step 1.95 ms); eight-voice FM/unison/pump audio peaks at
21,380 cycles/block, host and native identical. Full mechanical report and
sheets: private `work/2659/wavefile/audit/`.

This table produces additional low-Position/Rate/Depth sensitivity flags: its
frames approach the same saw at the end, and a low-frequency filter sweep in
a one-second audition need not cross its harmonics. No new routing discrepancy
was found. Mode is tested under Sync Lead because Warp zero bypasses it. The
LFO boundaries at centre Depth remain acoustically identical by design.
