# FX III / FX IV (#2705)

The SDK build option `auxfx` (open-xy `docs/auxfx.md`, ABI section "FX III and FX IV")
lets the audio auxiliary track (aux 5) become FX III and the CV track (aux 4) FX IV.
This repository holds only its checks; no machine folder changes.

```sh
export OPEN_XY_SDK=<open-xy task/2705 worktree>
bin/sdk build ... --auxfx on --out "$OPXY_PRIVATE/work/<id>/pkg-on"   # and once without, for pkg-off
node tools/fxroles/auxfx.mjs     pkg-off pkg-on OUT   # audio, real stock mixer (ISS)
node tools/fxroles/auxfx-gui.mjs pkg-on  pkg-off OUT  # GUI code, function by function
```

`auxfx.mjs`: stock roles bit-exact with the option off (A and B, four send cases); FX III fed
by word 20 and the jack silent; two distinct sources each reaching only their own bus; FX I/II
inputs and delay memory bit-identical with FX III delay + FX IV reverb active, which write only
their upper halves; dist → reverb → pingpong → stock while playing within the settled step
bounds, then the pre-master mix and jack bit-exact with a run that never switched; a missing
effect leaves the source in main; CV words untouched; cycles per scene.
Section 8 (#2750) sweeps each send over its whole travel (1 … 0) on reverb, dist and delay: the
effect's input over the instrument's post-fader block is word 20 for FX III and stock's taper of
CV word 32 + track (FX IV) and of word 22 (FX I, the reference); never near clipping; 0 at 0; the
jack silent; the pre-master dry source back to untouched at send 0. Build 8.5 measured 980–1030×
at FX III sends 1–0.5 (clipped flat, so a send did nothing) and 102× still at 0.05.
`auxfx-gui.mjs`: part 1 (stubbed storage, picker UI and messages): picker gate on aux 4/5/7/8 only
(none without the option), choice, effect change, exact restore of the stock type, type getter,
M1 page choice, shown words 48–55, turns, FX III's stock send page and FX IV's sends (CV words
32–39). Part 2 (#2750) is **unstubbed**, on the full-OS system model (`runOs`, boot-ROM HLE, real
project record), recording only UI leaf primitives (widget text/draw, number formatting, present)
and the inter-chip queue: stock's effect page (21) draw method for FX III and FX IV sets the same
titles, values and frame-buffer meter pixels as FX I with the same effect (7 effects), and nothing
in the stock role or without the option; the routing page (66, M2) shows FX III's word-20 levels
and FX IV's CV words 32–39; turns through stock's handler change the word and publish 0xa1 for
FX III M1/M2 and all eight FX IV sends, which step alike. Build 8.5 fails part 2: its effect page
returned before drawing (the black page Will saw).
`trace-writes.mjs`, `xref.mjs`, `peek.mjs` are the reverse-engineering helpers behind the ABI notes.

Evidence: `$OPXY_PRIVATE/work/2705/` (`auxfx-4/auxfx.json`, `gui-4/auxfx-gui.json`,
`fx3-switch-premaster.wav`, disassembly notes `*.dis`); #2750:
`/Volumes/2TB_WD/OPXY-SDK/private/work/2750/` (`audio-1/auxfx.json`, `gui-1/auxfx-gui.json`,
`evidence/fx3-{reverb,dist}-send-sweep-8.{5,6}.wav`: send 1, .5, .25, .1, 0 on a Reese).

## #2750 deep dive (Will: black pages on aux 4/5, sends do nothing)

- **Black page.** Stock's effect pages ask a helper for the selected track's effect; its jump table
  answers only for tracks 8 and 13–15 and returns −1 ("draw nothing") for 9–12, so the draw method
  returned before setting a widget or pixel. The 8.5 hooks (page choice, shown values, type getter)
  were all right, but the helper never consults the type getter for 9–12. Fixed by hooking the
  three effect helpers (pages 21, 6, 5) and page 21's title helper.
- **Send does nothing.** FX III read render output B, the jack's accumulator, which stock keeps
  2048× (66 dB) above the mix buses' scale, saturating above word 20 = 0.47. Its effect heard a
  clipped full-scale input over the top half of the send and +40 dB too much below it. FX III now
  accumulates the post-fader block × word 20 like FX IV. "The effect still hears it" was the
  defect; "the dry source is still in the mix" is stock's law (the effect's own dry level, as
  FX I/II): the dry comes back fully only as the send reaches 0.
- **FX IV M2** showed no levels (stock's routing page draws them from track 12 up) and its sends for
  instruments 1–4 stepped at half rate (stock halves words 32–35). Both fixed.
- Which knob: FX III's send is each instrument's audio-out send (Shift + M3, encoder 1, or FX III's
  M2 page); FX IV's is FX IV's M2 page. The instrument's tape send (word 21) feeds the tape track.
- Left as is: FX III/IV pages' level meters read stock's two meter slots and follow FX II's levels.

## Against the #2703 contract (for #2709)

- Restore is "choose the effect the track already has" instead of a "cv (stock)" /
  "audio (stock)" picker row (the picker lists the content `fx` folder; adding a row needs its
  list code). The stock type is kept in the FX type word's upper half, so restore is exact.
- No confirmation when FX III takes over existing word-20 sends; no FX III/IV meters; Shift
  alternates of SDK effects with more than four controls are not reachable on FX III/IV.
- CV output is not forced idle in FX IV role; it keeps its stock settings (words 0–31 untouched).
- Buffered SDK effect adapters (Compactor, Ping Pong) now take scratch for slots 11/12 too: a
  build with the option off differs from SDK `5696257` only in those two `fx_object.o` (+12
  bytes in `init`); audio is identical (`perf-deep --check all`).
- Release verification (`sdk.py check --native-package`) is refused on this darwin-arm64 host by
  the SDK's platform guard (release host windows-x86_64), not bypassed; the personal kit build's
  GNU/Python link verification and recovery covered the option.
- Device-only: CPU, the jack, project save/load, the centred defaults reaching the audio role,
  parameter locks on words 48–55 / 32–39.
