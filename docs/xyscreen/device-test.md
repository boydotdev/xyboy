# xyscreen on a real OP-XY

The first device test of the screen mirror (#2677). Firmware: open-xy `docs/mirror.md`;
app: [`xyscreen/README.md`](../../xyscreen/README.md); wire: [protocol.md](protocol.md).

## Published build

| What | Where |
| --- | --- |
| Builder with the **Screen mirror (xyscreen)** option | https://<tailnet-host>:8461 (Build 4 machines + mirror; `source.json` in the live release names the commits) |
| Web app | https://<tailnet-host>:8461/screen/ |
| Diagnostics | https://<tailnet-host>:8461/screen/diag.html |

Kit verification at publish: 175 selections recovered and independently verified, all earlier
releases (Build 1 onward) recognised. The same 11 machines build to a different OS with the
option ticked (`c58e5917…`) than without (`2f798538…`).

## Steps

1. Builder → Mac → choose your current `os.ldr` (it is recognised, so your machines stay) →
   machines → **Options: Screen mirror (xyscreen)** → build → install as usual. Recovery if it
   misbehaves: the official OS 1.2.0 `.tfw` ([review guide](../review-guide.md) step 4).
2. Keep the OP-XY on USB-C. Open `/screen/` in Chrome, press **op-xy**, allow MIDI (SysEx) and
   the microphone. Settings 03 picks the OP-XY's audio input.
3. Not **live** within a few seconds: open diagnostics, press **connect op-xy**, **identity?**,
   **start**; screenshot it and paste **copy report**.

## Findings

**Test 1** (`open-xy mirror 1`, SDK `f56ec5c`). On Chrome 156, macOS, the device shows up as
MIDI port `OP-XY` and SysEx permission works. HELLO answered with visible `0,2,480,220`, caps 7.
421 frames arrived with 0 seq gaps and 0 device drops, at 1.000 device ms per wall ms, with
11 ms of arrival jitter. Two bugs:

- **Mirrored left to right.** The framebuffer's column 0 is the glass's right edge.
- **One tile per frame.** 419 of 421 frames were INCOMPLETE: the DDR scan alone spent the
  2 ms budget, so a full screen took about 14 s and arrived in strips ("like a puzzle").

Fixed in `open-xy mirror 2` (SDK `task/2677`). The firmware reads in glass order, the encode
budget starts after the scan and START can set it (the app's *device work* setting), and
STATS reports the real costs. The app holds half-sent screens back (*whole frames*).

**Freeze report, 2026-10-26:** Will reports that adding Maul on a new project freezes the
device display on a Maul frame, with the mirror enabled or disabled. Track changes and knobs
still change the audio; Reese and Hoover work before adding Maul. The attached browser
diagnostics show no HELLO and zero received frames. Will then confirmed the wide Feed Me rig,
all 17 machines, **mirror disabled**; no browser reply is expected in that build. His ZIP
contains eight imported wavetables; OS SHA-256 `fbabfe9591b5b7ca6a85504b472a61bf031ee65958cc7cac1f112b6cf4cdd980`,
Maul SVG `90b7db065df794ac861c949b76c6b0a9b90f71a1d7841702a60383a68fabf763`.
No usable mirror-2 fps, latency or device cost measurement has been received yet.

**First candidate (superseded):** the truss was authored with round joins, but its width palette donors used
the default miter join. Stock paint selection replaces the entire stroke record. In the
[stock polygon probe](../screens/tools.md#stock-polygon-probe), a truss pose independently
exhausts the rasterizer's 128-block limit with miter joins; it completes with round joins.
The eight width donors now preserve round joins. `bin/check-maul-renderer` reproduces the
original failure, then passes 732 path instances across 12 frames with note and parameter
changes. Device confirmation remains required.

Published candidate: xyboy `ecb5741`, SDK `c665ca3`, retaining the Feed Me rig and builder
caching/remembered choices. SDK checks passed (104 browser, 227 Python; 10 private-only
skipped), as did independent kit verification for 175 selections. Install the **whole ZIP**:
the fix is in `content/display/maul.svg`, not only `os.ldr`. The previous ZIP had mirror off;
the next mirror test must explicitly enable the builder option.
The published `/screen/` passed 19/19 simulator browser tests (including diagnostics,
remote input, audio and recording); protocol vectors passed 67/67. These are app checks,
not measurements of the real device.

Earlier probe passes did not establish stroke correctness: the probe needed both a halfword
ASTAT fix and stock trigonometry initialization. It now checks filled and stroked controls
before machine paths. It still omits SVG parsing, circles, cache lifetime and OS scheduling.
Host/native callback frames matched in a 12-frame note/Bite sweep (42,011 modeled cycles
maximum, excluding drawing); those figures are not device timing.

**Second freeze, 2026-10-26:** Will tested the round-join candidate: it initially worked,
then froze on the wide Maul rig (photo in #2677). Round joins are insufficient. A broader
parameter sweep reproduced another 128-block failure, independently reproduced from a
single saved polygon (`tools/screens/fixtures/maul-round-failure.json`). That exact geometry
completes with bevel joins. The truss and all its width donors now use bevel joins; the SDK
is unchanged. Will also requested removing Crush's red dots/black notches: these are now
small square flecks and up to 2 px of note-driven shake.

The new regression checks the old failure and the bevelled equivalent, then passes 876 path
instances across 12 frames. All visible polygons pass 528 parameter cases (144 corners,
384 seeded samples). SDK checks pass: 104 browser and 227 Python tests, 10 private-only
skipped; Maul's machine test passes. The 90-frame native animation matches the host byte-for-byte
(42,744 modeled callback cycles maximum, excluding rendering).

Published bevel candidate: xyboy `2e20e20`, SDK `c665ca3`. Both kit verification passes
cover 175 selections and earlier-release recovery. The live Maul SVG has bevel joins on
the two truss paths and all eight width donors. Stock's parser selects join value 2 for
`bevel` (`0x8d5f26ee`–`0x8d5f2718`), matching the probe. Install the entire ZIP.
Published-URL verification passes 67 protocol vectors and all 19 simulator browser tests.

**Device follow-up, 2026-10-26:** after the bevel candidate, Will reports “seems to stay
unfrozen” (#2677 message 21401). This is the first positive device stability report;
duration and exact controls exercised were not supplied. Mirror usability, real mirror-2
fps/latency/cost, USB audio and recording remain unconfirmed.
