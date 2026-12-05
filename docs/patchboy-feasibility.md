# Patchboy on the OP-XY: feasibility and design

Task #2633 (2026-10-26). The question was how to put Will's Patchboy idea on the OP-XY:
"a patchboy instrument that lets you program chords to keys and set other tracks as outs for
the midi." The OS already has Maestro (one captured chord, transposed by the key you play), Brain
(key and scale, musical transposition) and track Link (secondaries play the same notes). Patchboy
adds three things: **a different chord on each key**, **voice leading** between chords, and
**splitting** a chord's voices across tracks.

Result: **Patchboy is built as a router synth.** It sits on a track's engine page, takes that
track's notes the way a stock player does, and plays each key's chord on other tracks. Device
proof is plugin review #2635. Here: the spike, the options, the decision, what was built, the
evidence and what is left open.

## Spike: how stock players work (OS 1.2.0)

Method: stock `os.ldr` split into its load segments. Then a full Blackfin+ disassembly (objdump
for the classic forms, #2638's decoder for the 64-bit forms) and Ghidra 12 headless decompilation
with the `hekar-lab/Ghidra-BlackFinPlus` SLEIGH module. The work files are private, in
`OPXY-SDK/private/work/2633` and on the 2TB_WD drive. The full-OS emulator (#2637) stops before the
sequencer runs, so it couldn't be used for this.

- **Where players run.** Players are part of the sequencer's note engine on the **GUI chip** (the
  OP-XY has two BF707s; see `docs/emulator-os.md` on task/2637). The engine is the object at
  `0x860cf9c8`.
- **Note start** is `0x8d593a70(engine, track, pitch, length, position, velocity, step, source,
  time, unused, flags, origin)`. It does these steps in order:
  - Link fan-out: it recurses over the 8 instrument tracks, adding each linked track's octave
    offset. It skips this when flags contain `0x20` or `0x08`.
  - Updates the GUI note map that the keyboard LEDs and SDK screens read.
  - Offers the note to the track's player, if flags contain `0x02`.
  - Otherwise sends the track's instrument its note: message `0x98` on the inter-chip queue
    `0x84142e28`, via `0x8d4dc240`.
  - Sends MIDI note out on the track's channel: `0x8d59366c(track)` gives the channel, and
    `0x8d57929c` sends the note.
  - Records the note in a 50-entry active-note table at `engine+0x37d8`, 32 bytes per entry.
- **Note release** is `0x8d593758(engine, track, pitch, source, flags, origin)`. It finds that
  entry and undoes each step.
- **Player objects.** Hold, Arpeggio and Maestro are C++ objects, one per track, in a table at
  `0x84f055d0`. Each object lives in a 64 KiB slot at `0x84f05610 + track*0x10000`. The factory at
  `0x8d57de60` maps player types to classes: 2 = Arpeggio (vtable `0x8409c180`), 3 = Hold
  (`0x8409c5e8`), 4 = Maestro (`src/seq/chord_player.cpp`, vtable `0x8409c3d8`). The type names are
  the table at `0x840aa2a8` ("arpeggio", "hold", "maestro"). A track's player type and its 40-byte
  per-track player block are project data (`0x8d584930`, `0x8d5849cc`). Maestro keeps its captured
  chord (at most 8 notes) in that block.
- **The four seams stock uses to reach a player.** Their vtable offsets are in brackets.

  | Function | What it does | Called from |
  | --- | --- | --- |
  | `0x8d57e294(track)` [+0x10] | Asks whether the player takes the track's notes. The keyboard (`0x8d5925a0`, `0x8d5924d4`) and the sequencer step (`0x8d5a9e9c`) set flag `0x02` only if it does. | 6 sites |
  | `0x8d57ddd4(track, pitch, velocity, live)` [+0x14] | Hands the player one note. A nonzero return means the player consumed it: the track then stays silent, and the player plays its own notes. | `0x8d593ea6` |
  | `0x8d57dd64(track, pitch)` [+0x18] | Releases a consumed note. | `0x8d5938e0`, `0x8d590d38` |
  | `0x8d57e236(track, ticks)` [+0x24..] | The player's clock, called from the sequencer tick (`0x8d596378`). | `0x8d596878`, `0x8d5968fa` |

- **How Maestro plays.** It calls note start with length/position -1, source 0, the engine's time
  stamp (`0x8d5918a4`) and flags `0x60` (`0x64` while recording). Its releases use source 0 and
  flag `0x10`. Flags `0x60` mean: no Link fan-out, no second player, Brain transposition applies.
- **Brain** keeps its key/scale in a 13-word tonality record. It is read by `0x8d5897bc`, which
  copies from `0x860c8288`, `0x860c82bc` or `0x860c82f0`. Notes carrying flag `0x80` are
  transposed by `0x8d58a6e2`.

## Options

| | Design | Verdict |
|---|---|---|
| (a) | **A true Player-page player.** Register a type 5 in the factory and implement the 16-method vtable. | Factory and vtable are easy. The hard parts are the Player page's type list, its screen and knobs, and how a project stores the player type: all GUI reverse engineering that only the device can confirm. The 40-byte player block can't hold per-key chords either. Not feasible to do safely before #2635. |
| (b) | **A player on its own track, using Link for layering and per-track MIDI channels for outs.** | Link sends the *same* notes to every secondary, so a chord's voices can't be split across tracks. That throws away Patchboy's main point. Rejected. |
| (c) | **A self-contained chord synth engine.** | Synth engines output mono audio, so nothing gets routed and nothing reaches other tracks' MIDI. Last resort only. Rejected. |
| **(a′)** | **A router synth. It sits on a track's engine page and answers that track's four player seams.** | **Chosen.** |

Why (a′):

- It uses exactly the mechanism Maestro uses: the same seams and the same note-start arguments.
  Routed notes therefore get each target track's instrument, Brain transposition and MIDI channel
  for free.
- Everything the GUI needs already exists in the SDK for synths: a page with four knobs and four
  alternates, a screen, presets, project storage of all eight parameters, and LFO destinations.
- The firmware change is 11 call-site redirects, the same kind of reviewed hook the SDK already
  uses for LFOs and samples. On any track that isn't a router, each hook calls the stock function
  unchanged.

The cost:

- The router occupies an instrument track, whereas a real player would sit on the bass track.
- A stock player on the router's own track is bypassed.

Both are acceptable. "Set other tracks as outs" is the whole idea, and Will's own wording called
it an instrument.

## What was built

- **SDK, `~/code/open-xy` branch `task/2633`** (commit "Add the router service…"):
  - `resources.router` on synths (SDK 1.2) and the `opxy/router.hpp` API (`route_press` and
    `route_release`).
  - The platform `router.cpp`: four hooks plus the held-chord and strum table.
  - Generated `router_callbacks.cpp` and per-machine glue.
  - 11 profile hooks under the new `router` service. They are applied only when a build includes
    a router.
  - Service selection by machine tag (kind plus `router`) in Python and in the builder.
  - Docs: `docs/api.md#routers` and `docs/abi-1.2.0.md#routers`. Upstream's Python suite (192
    tests) and browser suite (89 tests) pass.
  - The branch also cherry-picks #2631's text-slot fix, which Patchboy's screen needs.
- **Machine, `~/code/xyboy` `machines/patchboy`** (engine 46, page 94). Chords · Voicing · Lead ·
  Strum, with alternates Key · Scale · Out · Split; details in its README. Per-key chords are
  captured Maestro-style: hold Shift, press the key, play the chord, release the key.

## Evidence

- **Host checks** (`tests/patchboy.cpp`, run by `sdk.py test`):
  - Chord tables for every set, scale and key.
  - Chord names and numerals, and the voicing shapes.
  - Voice leading over I–IV–V–vi–ii–V–I: 84 semitones of voice movement as block chords, 24 at
    full Lead.
  - Routing and strum through the real `route_press`/`route_release`, Shift capture and clearing,
    and a valid screen frame.
  - CPU estimate for the audition voice: about 3,300 Blackfin instructions per block.
- **Firmware build.** `sdk build --machine machines/patchboy` on stock 1.2.0 produces a candidate
  `os.ldr`: router service active, all 11 hooks resolved into the module, 53 KiB of the 2040 KiB
  module memory.
- **Emulator** (`tools/router-probe.mjs`, using #2637's CPU model):
  - What it runs: the candidate firmware's own Blackfin code, called at function level. The OS is
    not booted. The harness answers only the project getters the note path reads (track record
    and engine, parameter vector, Shift, time stamp), and answers the router's registration probe
    with "ready", as boot registration would.
  - Note-on: stock note start for T1 = Patchboy with the keyboard's flags (`0x03`) goes through
    the patched call site into the router. The router then calls stock note start for T2 (bass D3)
    and T3 (Dm7 drop-2, 9 ms apart). Each of those runs the real stock path: an instrument note
    message for its own track, plus MIDI note out on that track's channel.
  - Release: releasing the key turns every voice off through stock note release, which finds the
    active-note entries the routed starts created and sends instrument and MIDI note-offs. A voice
    still waiting in the strum is cancelled.
  - Voice leading: with Lead up, G7 → Am7 moves 5 semitones in total.
  - Output: posted in the #2633 thread. Reproduce with
    `node tools/router-probe.mjs <build>/candidate/os.ldr <build>/analysis/module.map`.

## Open, for #2635 (device)

1. **Shift + key on the engine page.** Patchboy's capture needs Shift-held key presses to arrive
   as notes. The OS bypasses players on screens 4, 10 and 46 (`0x8d592760`), and other Shift
   shortcuts may take keys first. If Shift+key doesn't reach the router, add a capture mode on an
   alternate instead.
2. **Sequencer playback and recording.**
   - Playback: sequenced notes on the router track get flag `0x02` through the hooked
     `player_accepts`, so playback should route like live play. Untested on the device.
   - Recording: the router track records the keys you press (stock records a note before
     offering it to the player). Routed notes are never recorded.
3. **Captured chords last until power-off.** Making them survive would mean writing them to the
   project companion (`docs/projects.md`), plus a project-load hook.
4. **Brain.** Routed notes carry Brain transposition (flag `0x80`) on Brain-routed tracks. Patchboy's
   own Key/Scale controls set the scale degrees. Reading Brain's detected key needs the tonality
   record's layout confirmed.
5. **Tracks 9–16 as outs.** Note start accepts them. Whether aux and MIDI tracks sound or send
   MIDI as instrument tracks do is untested.
6. **Timing.** Strum delays run from the sequencer tick, which is assumed to keep running while
   transport is stopped (arpeggios do). If it doesn't, the delayed voices start at the next key.
