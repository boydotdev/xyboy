# xyscreen protocol v1

Screen mirror and remote input between an OP-XY running an open-xy build with the
"Screen mirror (xyscreen)" option and a host (the web app, over Web MIDI with SysEx
permission). The firmware side is open-xy `sdk/platform/opxy-1.2.0/mirror*` and
`docs/mirror.md`; the stock addresses it relies on are in open-xy `docs/mirror-abi.md`.

Reference implementation: [`tools/xyscreen/xyscreen.py`](../../tools/xyscreen/xyscreen.py).
Test vectors: [`vectors.json`](vectors.json), written by `tools/xyscreen/vectors.py`.
Firmware and web app must both reproduce every vector bit for bit; open-xy's
`tests/test_mirror.py` runs the firmware encoder against a copy. Firmware cycles per
frame: `bin/cycles-mirror` (with `OPEN_XY_SDK` set to an SDK that has the mirror).

## Framing

Every message is one SysEx:

```
F0 7D 58 01 <type> <body…> F7
```

`7D` is the MIDI non-commercial manufacturer ID, `58` (`'X'`) the magic and `01` the
protocol version, so nothing collides with TE's own SysEx (`F0 00 20 76 …`) or stock's
universal handling. All body bytes are 7-bit; there is no 8-to-7 bit packing. Numbers
are big-endian 7-bit groups: `u7` one byte, `u14` two bytes (`hi, lo`), `u28` four.
A message is at most **1024 bytes** including `F0` and `F7`. A receiver ignores
messages with another version byte and unknown types.

## Screen model

- Frame: **480 × 224** pixels, the rows the GUI chip sends to its panel. On the glass
  only **480 × 220** are visible, rows **2..221** (`visible` in HELLO_REPLY). The offset is
  inferred, not seen on a device; hosts must crop by HELLO_REPLY, never by constants.
- Pixel: the framebuffer's 16-bit value, **RGB565**, red in bits 15..11, green 10..5,
  blue 4..0 (red-high is medium confidence; see mirror-abi.md). Sent exactly as stored.
- Orientation: the frame is the glass as you look at it, x = 0 on the left. The OP-XY's
  framebuffer runs the other way (its column 0 is the glass's right edge, seen on a device in
  #2677), so the firmware reads it mirrored; hosts never flip.
- Tiles: 16 × 16 pixels, 30 across × 14 down = 420. Tile `t` covers
  `x = (t % 30) * 16`, `y = floor(t / 30) * 16`. Inside a tile, pixels run
  **column-major** (x outer, y inner), the framebuffer's own order.

## Tile coding

Each tile is coded alone: index cache `cache[64]` all `0x0000`, previous pixel `prev = 0x0000`.
Ops, one byte each, plus two bytes for a raw colour:

| Byte | Op | Effect |
| --- | --- | --- |
| `00`–`3F` | INDEX i | pixel = `cache[i]` |
| `40`–`7B` | RUN n | `n = byte - 0x3F` (1..60) copies of `prev` |
| `7C`–`7F` | RAW | pixel = `(byte & 3) << 14 \| b1 << 7 \| b2` (two more bytes) |

After INDEX or RAW, `prev = pixel` and `cache[hash(pixel)] = pixel`, where
`hash(c) = (c * 0x9E3779B1 mod 2^32) >> 26` (JS: `Math.imul(c, 0x9E3779B1) >>> 26`).
A tile ends after exactly 256 pixels; a run may not cross the end.

The encoder is canonical (vectors depend on it): for each pixel, if it equals `prev`,
extend the run and emit RUN 60 whenever the run reaches 60; otherwise emit any pending
run, then INDEX `hash(c)` if `cache[hash(c)] == c`, else RAW; finish with any pending run.
A solid tile is 5 bytes, typical UI tiles 10–120, the worst case (256 new colours) 768.

## Device → host

| Type | Name | Body |
| --- | --- | --- |
| `41` | HELLO_REPLY | `protocol u7`, `caps u14`, `width u14`, `height u14`, `visible x,y,w,h u14×4`, `tile u7` (16), `format u7` (1 = RGB565), `max_fps u7`, `max_message u14` (1024), `streaming u7` (0/1), `build_len u7`, `build` ASCII |
| `42` | TILES | `seq u7`, `count u7` (1..127), then `count` × (`tile u14`, tile ops) |
| `43` | FRAME | `seq u7`, `tiles u14`, `time_ms u28`, `flags u7`, `dropped u14` |
| `44` | STOPPED | `reason u7`: 0 host STOP, 1 keepalive timeout, 2 USB disconnected or the link changed mode |
| `45` | STATS | the device's cost, once a second while streaming (see [Device cost](#device-cost)) |

`caps`: bit 0 frames, bit 1 keys, bit 2 knobs. `build` is the firmware's open-xy
version and option string, e.g. `open-xy 1.4.0 mirror 1`.

A frame is any number of TILES messages with the same `seq`, then one FRAME with that
`seq`. FRAME is the commit: paint tiles as they arrive into a back buffer, show it at
FRAME. `tiles` counts the tiles sent for this frame across all its TILES messages.
`seq` increases by one per FRAME, modulo 128, and restarts at 0 on START. `time_ms`
is the device's millisecond clock (400 MHz cycle counter / 400 000), modulo 2^28.
`flags` bit 0 COMPLETE: no changed tile is still waiting; when clear, the device ran
out of budget and the rest follows in later frames. `dropped` counts frame
opportunities skipped since the previous FRAME because USB was busy (saturates).

Every TILES message is self-contained (seq and tile indices inside), so a lost message
damages only its tiles. A host that sees a gap in `seq`, or fewer tiles than FRAME's
`tiles`, sends KEYFRAME.

The device sends only tiles that changed since it last *queued* them. A tile it could
not queue stays pending and goes in a later frame, so a busy link loses latency, not
pixels. It also re-sends one unchanged tile with every frame it sends, in rotation (a
full sweep every 420 frames), which heals anything lost. With nothing changed it still
sends a frame once per second (a heartbeat: just its rotation tile, or `tiles = 0` when
USB was too busy for it).

## Host → device

| Type | Name | Body | Device action |
| --- | --- | --- | --- |
| `01` | HELLO | none | HELLO_REPLY (also while not streaming) |
| `02` | START | `max_fps u7` (0 = 30; capped at 60), optional `budget u7` | stream; the first frames carry every tile. `budget` is the encode time per sent frame in 0.25 ms steps (0 or absent = 2 ms, capped at 8 ms); a START while streaming restarts with the new values |
| `03` | STOP | none | stop, STOPPED(0) |
| `04` | KEEPALIVE | none | refresh the timeout |
| `05` | KEYFRAME | none | mark every tile changed |
| `06` | KEY | `code u7`, `down u7` (1 press, 0 release) | inject a stock key event |
| `07` | KNOB | `encoder u7` (0..3), `delta u7` (7-bit two's complement, -64..63) | inject an encoder turn |

Nothing streams until START. **Any** xyscreen message from the host refreshes the
timeout; after **3 s** without one the device stops and sends STOPPED(1). Hosts send
KEEPALIVE every second. The device also stops (STOPPED(2), best effort) when USB is
unconfigured or the OP-XY is in USB-host mode. KEY and KNOB work whether or not the
screen is streaming.

## Keys and encoders

KEY codes are stock 1.2.0 key IDs, 0..71; the device ignores larger codes. Mapped so
far (mirror-abi.md):

| Code | Key |
| --- | --- |
| 10, 11, 12, 13 | encoder 1..4 press |
| 0..9, 14..71 | stock keys, physical names not yet mapped (keyboard, track, transport, function keys) |

Encoders 0..3 are the four knobs left to right. A KNOB delta is detents; stock applies
its own acceleration.

## Rate control and budget

- The device considers a frame only when the GUI has just presented one (60.06 Hz) and
  at least `1 / max_fps` has passed since the last frame it sent.
- It queues SysEx on the stock USB-MIDI transmit ring (8192 four-byte packets) only
  while at least 2048 packets stay free for stock MIDI, and never waits: if a message
  doesn't fit, it and the rest of that frame wait for a later frame.
- Change detection probes every tile; a matching probe always gets a full digest.
  Mismatching/invalid tiles defer their full digest until encoding, while the tile is hot.
  The device spends at
  most the START `budget` (default 2 ms) on encoding/queueing, excluding detection,
  plus one tile, and leaves the rest pending.
- At most 32 KiB of SysEx per frame (mirror 4; 16 KiB before). The device stages a
  frame's messages and queues them over as many GUI presents as the ring needs, FRAME
  last, and scans nothing new until it is committed: a keyframe (about 26 KB for a busy
  screen) is one COMPLETE frame over two presents; a knob turn is 1–6 KB. Hosts lose
  nothing by this: a frame was always any number of TILES messages, then FRAME.

Expected throughput: USB high-speed bulk drains the ring far faster than the GUI fills
it, so the limit is the per-frame budget and the host. A typical 15–90 changed tiles
per frame at 30 fps is 30–400 KB/s.

## Device cost

STATS reports what the mirror costs the GUI chip over the last window (about a second).
Cycles are the 400 MHz core clock (400 000 = 1 ms). Fields, in order:

| Field | Width | Meaning |
| --- | --- | --- |
| `window_ms` | u14 | length of the window |
| `presents` | u14 | GUI frames presented while streaming (the GUI's real frame rate) |
| `scans` | u14 | frames considered (rate-limited to `max_fps`) |
| `frames` | u14 | FRAME messages queued |
| `tiles` | u14 | tiles sent |
| `bytes` | u28 | SysEx bytes queued (TILES + FRAME) |
| `scan_avg`, `scan_max` | u28 each | change-detection cycles, including full digests deferred until encoding |
| `work_avg`, `work_max` | u28 each | cycles per considered frame, scan + encode + queue |
| `ring_min` | u14 | fewest free packets seen on the USB transmit ring |
| `budget` | u28 | the encode budget in force, cycles |

Counts saturate at their width. Hosts that don't know STATS ignore it like any unknown type.

## Vectors

`vectors.json`: `tiles` (pixels and their exact tile ops), `frames_cases` (a frame, its
previous frame, the tile list the device sends, and the exact SysEx messages for given
`seq`, `time_ms`, `dropped` and COMPLETE), `host_commands` and `device_messages`. Frames
are base64 RGB565 LE, row-major; `{"xorshift32": seed}` frames are generated as the
file's `about` says. Check with `python3 tools/xyscreen/vectors.py FRAMES.565 --check`.
