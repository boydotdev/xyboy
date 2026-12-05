<div align="center">

# xyboy

**New synth engines, send FX, a chord player and a browser screen mirror for the Teenage Engineering OP-XY.**

Experimental machines for OP-XY OS 1.2.0, built on the open-source [open-xy](https://github.com/etcetc000/open-xy) SDK.

[![License: MIT](https://img.shields.io/badge/license-MIT-ff5b14?style=flat-square)](LICENSE)
[![Platform: OP-XY OS 1.2.0](https://img.shields.io/badge/platform-OP--XY%20OS%201.2.0-1d1d1f?style=flat-square)](docs/opxy-fit.md)
[![SDK: open-xy](https://img.shields.io/badge/SDK-open--xy-1d1d1f?style=flat-square)](https://github.com/etcetc000/open-xy)
[![DSP: C++ on Blackfin](https://img.shields.io/badge/DSP-C%2B%2B%20%C2%B7%20Blackfin-1d1d1f?style=flat-square)](machines/)
[![xyscreen: Web MIDI](https://img.shields.io/badge/xyscreen-Web%20MIDI%20%C2%B7%20Chrome%2FEdge-1d1d1f?style=flat-square)](xyscreen/README.md)
[![Status: experimental](https://img.shields.io/badge/status-experimental-e8a33d?style=flat-square)](#status)

<br>

<img src="docs/screenshots/xyscreen-wavestack-glow.png" alt="xyscreen mirroring the Wavestack machine: a 3D stack of wavetable frames with the playing cycle drawn bright, in the glow look" width="900">

<sub>The <a href="xyscreen/README.md">xyscreen</a> mirror running Wavestack, captured from its built-in OP-XY simulator.</sub>

</div>

---

## What it is

xyboy is a collection of **machines**: synth engines, sample engines and send effects that run on the
OP-XY's Blackfin DSP next to the stock ones. Each one has its own screen, four performance knobs and
alternates. The repo also holds the tooling used to build, test, emulate and profile them, and
**xyscreen**, a web app that shows the OP-XY's display in the browser.

Rule zero for every machine ([docs/opxy-fit.md](docs/opxy-fit.md)): **a machine adds a sound the OP-XY
can't make; it never re-implements something every track already has.**

## Machines

### Synth engines

| | Machine | What it does | Main controls |
| --- | --- | --- | --- |
| 40 | [**Reese**](docs/machines/reese.md) | Beat-locked, pitch-tracked detuned saws over a clean sub, with growling grit. Beat is a reference Hz at MIDI 36 (65.406 Hz), doubling per octave. | Beat · Stack · Sub · Grit (Drift alternate) |
| 41 | [**Hoover**](docs/machines/hoover.md) | The Alpha Juno hoover: a PWM saw stacked in octaves, smeared by an ensemble, swooping into every note. Mentasm, Dominator, rave stabs. | Morph · Stack · Dive · Ensemble |
| 42 | [**808lab**](docs/machines/lab808.md) | A playable 808 built around two sounds: the ring-mod 808 and the deep clipped 808, with punch, clip and ring between them. ([recipe](docs/recipes.md#808lab)) | Length · Punch · Clip · Ring |
| 43 | [**Wavestack**](docs/machines/wavestack.md) | Factory and imported Serum-format wavetables with an animated 3D view: scan, warp, unison, a filter LFO and a sub. | Table · Position · Warp · Unison |
| 44 | [**Maul**](docs/machines/maul.md) | A talking FM jaw: a phase-modulated growl folded hot, speaking through two moving vowel formants, squashed in two bands over a clean sub. | Bite · Jaw · Motion · Crush |
| 45 | [**Rupture**](docs/machines/rupture.md) | A metallic comb bass: phase-warped saw strikes ring through a short saturated comb with a moving notch, squashed in two bands over a clean sub. | Metal · Tear · Strike · Heat |
| 49 | [**Viper**](docs/machines/viper.md) | Wave-gated white noise over a clean sub: the bass wave plays its own noise, so the buzz is locked to the note. | Wave · Buzz · Mod · Drive (plus Tone, Floor, Rate, Filter alternates) |

### Sample engines

| | Machine | What it does | Main controls |
| --- | --- | --- | --- |
| 47 | [**Wavefile**](docs/machines/wavefile.md) | Wavestack's storage twin: load your own Serum, Vital, WaveEdit or Surge wavetable from the OP-XY with **Shift + Sample** and play it in 3D. See [docs/storage.md](docs/storage.md). | Mode · Position · Warp · Unison |
| 48 | [**Spectral**](docs/machines/spectral.md) | Freeze, scrub and spread the spectrum of a WAV, for tonal percussion, bells, metallic hits and bass one-shots. Alternates add three-band compression. | Position · Spread · Focus · Smear |

### Chord player

| | Machine | What it does | Main controls |
| --- | --- | --- | --- |
| 46 | [**Patchboy**](docs/machines/patchboy.md) | Per-key chords routed to other tracks: each key plays its own voice-led chord, and its notes go out to other tracks (root to a bass track, the rest to a pad), MIDI out included. | Chords · Voicing · Lead · Strum |

### Send and track FX

| | Machine | What it does | Main controls |
| --- | --- | --- | --- |
| FX 23 | [**Haas**](docs/machines/haasfx.md) | Track FX: one channel of the send delayed up to 0.68 ms, for width without an audible echo. | Haas · Dry |
| FX 11 | [**OTT**](docs/machines/ott.md) | Stereo-linked three-band upward and downward compression on the send buses. | Depth · Time · Gain · Dry |
| FX 21 | [**Compactor**](docs/machines/compactor.md) | A peak clipper and limiter for a send: a hard ceiling on every sample, softened by release and lookahead. | Limit · Range · Release · Dry |

<sub>The number column is the engine or FX identity each machine requests in <code>machine.json</code>. It is a preference: each firmware layout hands out the final numbers.</sub>

See [docs/recipes.md](docs/recipes.md) for sound-design recipes ("finish it on the track") for each machine.

## Screenshots

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/machine-preview-gallery.png" alt="Grid of ten machine screens: Wavestack, Wavefile, Reese, Hoover, 808lab, Maul, Rupture, Viper, Spectral and Patchboy"></td>
    <td width="50%"><img src="docs/screenshots/machine-screens-live.png" alt="Reese, Hoover, Maul and Patchboy screens as streamed through xyscreen, with their knob readouts"></td>
  </tr>
  <tr>
    <td><sub><b>Every machine's screen.</b> The 480×220 <code>preview.svg</code> panel art from each synth and sample machine.</sub></td>
    <td><sub><b>Live in the mirror.</b> Reese, Hoover, Maul and Patchboy frames streamed through xyscreen, with the knob header.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/screenshots/xyscreen-device-view-hoover.png" alt="xyscreen device view: an OP-XY faceplate with clickable keys, knobs, steps and the Hoover screen"></td>
    <td><img src="docs/screenshots/xyscreen-patchboy-panel-look.png" alt="xyscreen showing the Patchboy chord grid in the panel look"></td>
  </tr>
  <tr>
    <td><sub><b>Device view.</b> A playable faceplate: click keys and steps, drag knobs, play chords with multi-touch.</sub></td>
    <td><sub><b>Panel look.</b> Patchboy's chord grid with LCD cells, halo and glass.</sub></td>
  </tr>
</table>

## xyscreen: the OP-XY screen in your browser

[`xyscreen/`](xyscreen/README.md) mirrors the OP-XY's display over Web MIDI (SysEx), sends keys and
knobs back to the device, and takes the OP-XY's own USB audio through `getUserMedia`. It speaks
[protocol v1](docs/xyscreen/protocol.md) exactly, and `js/proto.js` matches every case in
[`docs/xyscreen/vectors.json`](docs/xyscreen/vectors.json) bit for bit. It is Chrome/Edge only (Web MIDI);
the simulator and replays work in other browsers too.

- **Three sources.** `op-xy` (the real device, with keepalive, keyframe resync and reconnect), `sim`
  (a simulated OP-XY that streams real machine frames from [`xyscreen/sim/clips`](xyscreen/sim/clips)),
  and `replay` (a recorded `.xysession` replays to the exact pixels and notes).
- **Looks.** crisp (pixel-exact integer scale), glow (two-level bloom) and panel (LCD cells, halo, glass),
  plus wave, spectrum and XY scopes.
- **Capture.** Video plus audio (WebM or MP4), exact PNG at 1/2/4×, and GIF clips. An OBS mode
  (`?obs=1&bg=transparent|chroma|<hex>`) hides the app chrome.
- **Diagnostics.** [`diag.html`](xyscreen/diag.html) shows every MIDI port, a hand-driven handshake,
  link counters, the full 480×224 framebuffer and a hex log of every message.

The firmware side lives in open-xy (`docs/mirror.md`). First device test:
[docs/xyscreen/device-test.md](docs/xyscreen/device-test.md).

## Stack

- C++ DSP machines targeting Blackfin (OP-XY) via the [open-xy](https://github.com/etcetc000/open-xy) SDK
- Python tooling (`bin/sdk`, `bin/xyemu`, `bin/publish-kit`, `tools/`) for host tests, Blackfin emulation, cycle profiling, and kit packaging
- Vanilla web UI (`xyscreen/`) for live OP-XY display mirroring

## Local development and testing

Point `OPEN_XY_SDK` to your local [open-xy](https://github.com/etcetc000/open-xy) SDK checkout:

```sh
export OPEN_XY_SDK=/path/to/open-xy

# Scaffold a new machine
bin/sdk new --id mymachine --name 'My Machine' --out machines/mymachine

# Run host + SDK tests for a machine
bin/sdk test --machine machines/mymachine

# Audition and compare host vs. Blackfin emulator output
bin/xyemu play machines/mymachine --poly 8 --blocks 700 --out /tmp/mymachine-audition

# Sweep all controls across every machine
python3 tools/xyemu/review.py /tmp/xyboy-review

# Run the local xyscreen mirror web app
bin/xyscreen serve
```

`bin/xyscreen serve` serves the app at `http://127.0.0.1:8462/screen/` (Web MIDI needs a secure
context; `127.0.0.1` counts). Add `?source=sim` to try it without a device.
`bin/xyscreen test` runs the protocol vector test and then Chromium tests against the simulator.

Keep C++, `definition.json`, `machine.json`, artwork, and tests inside `machines/<id>`; keep documentation in `docs/machines/`. Audio callbacks must remain bounded and allocation-free. See [docs/opxy-fit.md](docs/opxy-fit.md), [SUBMITTING.md](SUBMITTING.md), and [research/README.md](research/README.md).

### Repository layout

```
machines/<id>/     C++ engine or FX, definition.json, machine.json, screen code, preview.svg, tests
docs/machines/     one page per machine
docs/              fit rules, recipes, emulator, performance and review notes
xyscreen/          the screen-mirror web app (vanilla JS), its simulator and tests
bin/, tools/       SDK wrapper, xyemu, cycle profilers, audits, kit publishing
research/          historical reverse-engineering evidence (not shipped)
```

## Getting machines onto an OP-XY

Machines ship inside firmware built by the [open-xy](https://github.com/etcetc000/open-xy) builder.
[SUBMITTING.md](SUBMITTING.md) covers reserving a machine ID in the open-xy catalog, the requirements
(public headers only, allocation-free audio callbacks, passing tests, a redistributable licence, a CPU
estimate under the aim) and how tagged releases are submitted and updated.

## Status

All machines are experimental; host tests and simulated cycles do not establish on-device stability or
CPU headroom.

## Documentation

| Topic | Read |
| --- | --- |
| Fitting new machines to the OP-XY (rules, what tracks already have) | [docs/opxy-fit.md](docs/opxy-fit.md) |
| Sound-design recipes per machine | [docs/recipes.md](docs/recipes.md) |
| Per-machine reference | [docs/machines/](docs/machines/) |
| Submitting a machine to the open-xy catalog | [SUBMITTING.md](SUBMITTING.md) |
| xyemu: Blackfin emulator and full-OS boot | [docs/emulator.md](docs/emulator.md), [docs/emulator-os.md](docs/emulator-os.md) |
| Wavetables from OP-XY storage | [docs/storage.md](docs/storage.md) |
| FX III / FX IV on the aux tracks | [docs/auxfx.md](docs/auxfx.md) |
| Performance harnesses and baselines | [docs/perf-deep.md](docs/perf-deep.md), [docs/perf-pack.md](docs/perf-pack.md), [docs/perf-2638.md](docs/perf-2638.md) |
| xyscreen app, protocol and device test | [xyscreen/README.md](xyscreen/README.md), [docs/xyscreen/protocol.md](docs/xyscreen/protocol.md), [docs/xyscreen/device-test.md](docs/xyscreen/device-test.md) |
| Screen design rounds | [docs/screens/README.md](docs/screens/README.md) |
| Historical reverse engineering | [research/README.md](research/README.md) |

## License and attribution

[MIT](LICENSE). Third-party and upstream machine attributions (including [open-xy](https://github.com/etcetc000/open-xy) core machines) are preserved in [NOTICE](NOTICE).

Credits, in brief (the full texts are in [NOTICE](NOTICE)):

- **[open-xy](https://github.com/etcetc000/open-xy)**: the SDK, builder and toolchain these machines are
  built on (OP-XY SDK modules, MIT, Open-XY contributors). The core machines come from
  [open-xy-core-machines](https://github.com/etcetc000/open-xy-core-machines), pinned in
  [core-source.json](core-source.json).
- **Macro Osc**: code by Emilie Gillet (MIT), with the STMicroelectronics firmware notice and
  stm32loader by Ivan A-R (GPL-3.0-or-later) as reproduced in NOTICE.
- **Timestretch**: GNU AGPL-3.0, full text in NOTICE.
- **Ferret device setup**: Bag of Waffles (MIT).
- **xyscreen fonts**: [Archivo](https://github.com/Omnibus-Type/Archivo) and
  [Martian Mono](https://github.com/evilmartians/mono), SIL Open Font License 1.1
  ([xyscreen/fonts](xyscreen/fonts)). The audio-reactive scene effects in `xyscreen/js/bg.js` are ported
  from an M8WebDisplay fork (MIT, James Deery + fork).

xyboy is an independent project. OP-XY and Teenage Engineering are trademarks of their owner; this
project is not affiliated with or endorsed by Teenage Engineering.

<div align="center"><sub>Made by <a href="https://boy.dev">boy.dev</a></sub></div>
