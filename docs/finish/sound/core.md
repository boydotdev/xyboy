# Core machines: sound and CPU notes (reference, audit only)

Upstream open-xy-core-machines v1.1.0 (`32b257d`): fm2op, karplus, macroosc, timestretch (sample),
ringmod and pingpong (effects). We don't change them. They are the reference the rubric compares
our machines with, and their numbers show where the bar sits relative to "what ships". Same tools and
sources as the machine lists: [audit.md](audit.md), `tools/finish/sound/baseline/`, [../README.md](../README.md).

**Core reference values.** Median preset loudness of the core synths: **−20.6 LUFS** (loudest 400 ms,
one voice at C3). Hottest 8-voice raw chord sum: **+12.0 dBFS** (Karplus). Our machines are judged
against these.

| Machine | Level (defaults; presets) | Peak | Clean? | Aliasing (C6/C7) | CPU (ISS) | Notes |
| --- | --- | ---: | --- | --- | --- | --- |
| fm2op | −20.6; −22.3 … −20.6 | −18.1 | Retrigger +0.4, steal +0.8 dB re RMS (phase reset); note-on Tine −9.9 | At max −2.9 / −1.4 dB (FM sidebands folding); Tine C7 −15.4 dB @ 4.3 kHz, Grit C7 −19.9 | voice 6,457; display 24,173 | Quiet (peaks 12 dB under the contract) and the cheapest voice; it aliases badly at high index |
| karplus | −7.1; −17.8 … −4.7 | −6.0 | DC −37.7 (Twelve); Felt note-on +5.1, steal −1.6 | Steel C6 −12.8 dB @ 5.2 kHz | voice **445,150** peak (sweep-03; mean 20,199); display **876,324** on retrigger | The loudest core synth (and the 12 dBFS chord reference). Its transient voice and display peaks are far over any budget we hold ourselves to |
| macroosc (Braids) | −20.6; −30.9 … −20.6 | −12.9 | DC −37.2 at defaults; note-on +5.6, steal at max +7.1 | Max C7 0 dB @ 420 Hz (decimation-style models), defaults C6 −44 | voice 42,369 (sweep-20; `RenderSquare` 27k); display 9,734 | Zipper +3.6 dB on FM depth; the Blow model is quiet (−35.8) |
| timestretch (sample) | −20.9 | −9.7 | Retrigger −0.8, steal −0.7, note-on −14.6 dB re RMS | not measured (sample playback) | voice 65,741 (sweep-18); preparation of a 20 s sample 64.1 M | Start sweep +35.9 dB "zipper" is the playhead jumping, by design. Silent at Start = 1, End = 0, Volume 0 (by design) |
| ringmod (fx) | gain −0.1 dB | −2.1 | quiet tail | n/a: its carrier doesn't track the input, so the 50-cent test calls every sideband "aliasing" | 42,987 per block (silence-max) | Over the SDK's 30k effect aim |
| pingpong (fx) | gain +1.5 dB (Dry restored) | 0.4 | tail decays; at max feedback it holds −21.7 dBFS indefinitely (by design) | — | 32,093 per block (zeros) | Over the 30k effect aim |

**What this says about the bar.** The core collection has the same failure classes we do: DC
(Karplus, Braids), phase-reset steps on retrigger/steal (all three synths), heavy aliasing at high
index (fm2op, Braids). The TE bar in [../README.md](../README.md) is therefore stricter than core.
That's deliberate: "Teenage engineering quality" is the target, not parity with upstream. Where
the core is better: fm2op and Braids are 6–14 dB quieter than ours. That level is the reason
several of our machines read "louder than core" (tier 3, Will's call).
