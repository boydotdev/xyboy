# xyboy

Experimental synth engines, audio FX, chord player, and screen-mirror tooling for Teenage Engineering OP-XY OS 1.2.0, built with [open-xy](https://github.com/etcetc000/open-xy).

## Machines

| Machine | Sound and performance controls |
| --- | --- |
| [Reese](docs/machines/reese.md) | Beat-locked saw bass: Beat, Stack, Sub, Grit; Drift alternate. |
| [Hoover](docs/machines/hoover.md) | PWM saws, octave stack, note dive, and ensemble: Morph, Stack, Dive, Ensemble. |
| [808lab](docs/recipes.md#808lab) | Ring-mod and deep clipped 808 bass synthesis: Length, Punch, Clip, Ring. |
| [Haas](docs/machines/haasfx.md) | Track FX: stereo delay up to 0.68 ms for width without audible echo. |
| [Wavestack](docs/machines/wavestack.md) | Factory and imported Serum-format wavetables with animated 3D view: Table, Position, Warp, Unison. |
| [Maul](docs/machines/maul.md) | Talking formant growl: Bite, Jaw, Motion, Crush. |
| [Rupture](docs/machines/rupture.md) | Metallic comb bass: Metal, Tear, Strike, Heat. |
| [Viper](docs/machines/viper.md) | Wave-gated white noise over a clean sub: Wave, Buzz, Mod, Drive (plus Tone, Floor, Rate, Filter alternates). |
| [Patchboy](docs/machines/patchboy.md) | Per-key chords routed to other tracks: Chords, Voicing, Lead, Strum. |

See [docs/recipes.md](docs/recipes.md) for sound-design recipes and [xyscreen/](xyscreen/README.md) for the WebUSB screen mirror web app. All machines are experimental; host tests and simulated cycles do not establish on-device stability or CPU headroom.

## Stack

- C++ DSP machines targeting Blackfin (OP-XY) via the [open-xy](https://github.com/etcetc000/open-xy) SDK
- Python tooling (`bin/sdk`, `bin/xyemu`, `bin/publish-kit`, `tools/`) for host tests, Blackfin emulation, cycle profiling, and kit packaging
- Vanilla web UI (`xyscreen/`) for live OP-XY display mirroring

## Local Development & Testing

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

Keep C++, `definition.json`, `machine.json`, artwork, and tests inside `machines/<id>`; keep documentation in `docs/machines/`. Audio callbacks must remain bounded and allocation-free. See [docs/opxy-fit.md](docs/opxy-fit.md), [SUBMITTING.md](SUBMITTING.md), and [research/README.md](research/README.md).

## License & Attribution

[MIT](LICENSE). Third-party and upstream machine attributions (including [open-xy](https://github.com/etcetc000/open-xy) core machines) are preserved in [NOTICE](NOTICE).
