# xyscreen web app

The OP-XY's screen in the browser, m8.run-style: Web MIDI (SysEx) for the screen and remote
input, the OP-XY's own USB audio via getUserMedia. It speaks [protocol v1](../docs/xyscreen/protocol.md)
exactly. `js/proto.js` is a port of `tools/xyscreen/xyscreen.py` and passes every case in
`docs/xyscreen/vectors.json` bit for bit. Chrome/Edge only (Web MIDI); other browsers get a
notice, and the simulator and replays still work there.

Live: https://<tailnet-host>:8461/screen/ (tailnet only; device test: [device-test.md](../docs/xyscreen/device-test.md)). Local: `bin/xyscreen serve` →
http://127.0.0.1:8462/screen/. Publish just this app next to the live kit with
`bin/publish-kit --screen-only`; a full `bin/publish-kit` includes it too.

## Sources

- **op-xy**: the real device. Finds the `OP-XY` MIDI ports, sends HELLO, checks the protocol
  version, sends START, KEEPALIVE every second, KEYFRAME on any seq gap, short frame or torn
  message (deferred, at most 4/s), and reconnects on unplug/replug or a quiet link.
- **sim**: `js/sim.js`, a fake `MIDIAccess` whose device follows the firmware's rules: nothing
  before START, per-frame budget 16 KiB (device mirror 4: 32 KiB, staged across presents), pending tiles oldest first, a rotation heal tile,
  1 s heartbeat, a 3 s timeout, and dropping frames when the link is busy. It draws stock-like pages
  (seq, mixer, tempo, envelope, filter) and real machine frames: `sim/clips`, baked from
  `tools/screens` renders by `tools/bake_clips.py`. It answers keys and knobs, sends MIDI
  notes/CCs, plays its own audio, and can inject loss (`sim loss`) or unplug.
- **replay**: a `.xysession` file (`session` button) is every message the device sent, with
  timestamps, so a recording replays to the exact pixels and notes. Drop one on the page.

The *whole frames* setting holds a short incomplete transition for up to 300 ms.
If animation keeps producing incomplete commits, it then presents every commit
through recurring incomplete bursts, even if COMPLETE briefly returns between them.
A 300 ms gap without an incomplete update re-arms the transition hold.

## Diagnostics

`/screen/diag.html` (linked from the settings colophon and the "no mirror" notice) is the link
with nothing hidden, for first contact with a device: every MIDI port, a hand-driven HELLO /
START / STOP / KEYFRAME / KEY / KNOB, a universal identity request (stock answers it, so a
reply proves SysEx reaches the OP-XY even when the mirror doesn't), the HELLO_REPLY fields,
counters (frames, tiles/s, kB/s, seq gaps, short and incomplete frames, device drops,
arrival jitter, device clock rate, STOPPED reasons), the whole 480×224 framebuffer with the
reported visible rect, and a log of every message both ways in hex. **copy report** and
**download log** give the same as text. `?source=sim` runs it on the simulator.

## Controls

Faceplate (view: device): click/touch keys (multi-touch chords), drag or wheel the knobs, tap a
knob to press it. Its layout follows TE's layout guide but isn't measured. Keyboard: PLAY layer =
tracker keys `z…m` / `q…u` for 2 octaves, space play, ↵ record, ⌫ stop, `- =` octave, ⇧ shift;
Tab → CTRL layer = `1…8` tracks, `q…i`/`a…k` steps, `z x c v` M1–M4, function keys on
`b n m l , . / ; '`. Arrows pick and turn knobs (⌥ ×4), `` ` `` presses one. `p` PNG, `o` OBS.

Key codes: only 10–13 (knob presses) are pinned by RE; the other stock IDs are unmapped. Panel
08 lets you **probe** a code on the device and remap any control (saved locally).

## Extras

Colours: `rgb` is the spec; `bgr` (red/blue swapped) and `swap` (bytes swapped) reinterpret
the device's pixels in the display, PNG and GIF, in case the panel format differs on a device
(settings 02, or `?pixel=`). Sessions keep the raw pixels.

Looks: crisp (nearest, integer scale, pixel-exact), glow (two-level bloom), panel (LCD cells,
halo, glass). Scopes: wave / spectrum / XY. Capture: video + audio (WebM or MP4, optional faceplate
and background), exact PNG (1/2/4×), GIF clips (exact palette, cropped deltas, `js/gif.js`).
Scene: image/video/camera/screen backgrounds and the M8WebDisplay fork's audio-reactive effects
(`js/bg.js`, MIT). OBS: `?obs=1&bg=transparent|chroma|<hex>` hides the chrome, and the stream
panel builds the URL. URL params (`look, amount, scale, view, fps, notes, scope, source`) apply
for that load only; other settings persist in localStorage.

## Tests

`bin/xyscreen test [--shots DIR]` runs the vector test, then Chromium tests against the simulator.
Add `--base https://<tailnet-host>:8461/screen/` to test the published app.
They cover hello/version/rate, pixel-exact decode and GL output, no starvation under budget,
keyboard and faceplate input, loss → resync, unplug/replug, host-silence timeout, session
round-trip, PNG/GIF/WebM capture, audio input (processing off), scene + reactive effects, looks,
OBS params and persistence, plus WebKit’s Chrome-only notice. Playwright comes from `$XYSCREEN_PLAYWRIGHT` or a sibling `~/code` checkout.
