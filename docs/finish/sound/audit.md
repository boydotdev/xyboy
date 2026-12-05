# bin/sound-audit summary

Core synth reference: median preset loudness -20.6 LUFS (loudest 400 ms, one voice at C3); hottest 8-voice raw sum 12 dBFS

## Voices (one voice at C3 unless noted; LUFS-style, dB, dBFS)

| machine | defaults LUFS (loudest 400 ms) | presets loudest-400ms min..max | worst peak | crest | worst DC | click on / retrig / steal / off | zipper | aliasing C6/C7 | C1 vs C3 | tail | 8v sum peak | poly jump | findings |
| --- | ---: | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| hoover | -23.3 (-22.9) | -23.2..-21.6 | -6 | 10.5 | -53.3 | 0.8 / — / — / — | 1.2 | 0 | 0 | sustains | 11.1 | 0 | 9 |
| lab808 | -19.9 (-16) | -19.6..-12.9 | -8.4 | 8.9 | -66 | — / — / 2.2 / — | 4.7 | -41.9 | -6.8 | sustains | 7.6 | 0 | 13 |
| maul | -14 (-13.1) | -13.1..-12.7 | -6 | 7.3 | -71.1 | — / — / -0.6 / — | 1.1 | -18.9 | -3.6 | sustains | 8.9 | 0 | 8 |
| patchboy | -23.5 (-23.4) | -25.3..-21 | -7.2 | 10.5 | -75.4 | — / 5 / 5 / — | 0 | — | -2.8 | sustains | 4.3 | 0 | 21 |
| reese | -15.9 (-15.9) | -16.3..-13.7 | -6.2 | 5.6 | -42.9 | — / — / — / — | 3.9 | -16.8 | -4.1 | sustains | 9.5 | 0 | 19 |
| rupture | -18.1 (-17.1) | -18.5..-14.8 | -6 | 11.1 | -58 | — / — / — / — | 3.6 | -14 | -1.9 | sustains | 8.6 | 0 | 18 |
| spectral | -22.9 (-22.6) | -23.9..-21.7 | -8.1 | 11.1 | -61.7 | — / — / 0.9 / — | 0.4 | -55.6 | -3.1 | sustains | 0 | 0 | 9 |
| viper | -15.6 (-15.5) | -17.5..-13.8 | -6.1 | 6.1 | -65.2 | -26.2 / — / 2.2 / -37.5 | 0 | -21.8 | -4.6 | sustains | 9.4 | 0 | 9 |
| wavefile | -19.3 (-19.3) | -22..-14 | -8.1 | 4.4 | -40.3 | — / -19.2 / 6.3 / -35.8 | 4.9 | -22.5 | -1.4 | sustains | 9.1 | 0 | 41 |
| wavestack | -14.6 (-14.6) | -21.3..-13.1 | -6 | 5.2 | -40.4 | — / — / 4.5 / -42.8 | 2.3 | -20 | -4.4 | sustains | 8.7 | 0 | 38 |
| fm2op (core) | -21 (-20.6) | -22.3..-20.6 | -18.1 | 1.7 | -66.6 | -9.9 / 0.4 / 0.8 / — | 0 | -1.4 | -5.5 | sustains | -0.7 | 0 | 20 |
| karplus (core) | -9 (-7.1) | -17.8..-4.7 | -6 | 3.7 | -37.7 | 5.1 / -8 / -1.6 / — | 0.5 | -12.8 | 1.2 | sustains | 12 | 0 | 10 |
| macroosc (core) | -20.7 (-20.6) | -30.9..-20.6 | -12.9 | 5.5 | -37.2 | 5.6 / — / 7.1 / — | 3.6 | 0 | -3.8 | sustains | 4.2 | 0 | 15 |
| timestretch (core) | -23.3 (-20.9) | -20.9..-20.9 | -9.7 | 12.4 | -75.8 | -14.6 / -0.8 / -0.7 / — | 35.9 | — | 0 | sustains | 8.4 | 0 | 7 |

## Effects (program input; gain = output LUFS - input LUFS)

| machine | input LUFS | defaults gain | worst peak | tail (defaults) | to -90 dBFS | aliasing | zipper/step | findings |
| --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| compactor | -17.7 | -12.1 | 4 | quiet | 0 s | -44.4 | 0.2 | 5 |
| ott | -17.7 | -20 | 0.8 | quiet | 0 s | — | 0.1 | 1 |
| pingpong (core) | -17.7 | 1.5 | 0.4 | decaying | — s | — | 0.3 | 3 |
| ringmod (core) | -17.7 | -0.1 | -2.1 | quiet | 0 s | 0 | 0 | 2 |
| haasfx | -17.7 | 0.1 | 4 | quiet | 0 s | — | 0 | 0 |

## Findings, worst first (248)

| # | machine | setting | metric | value | why |
| ---: | --- | --- | --- | --- | --- |
| 1 | timestretch (core) | sweep start | zipper | +35.9 dB at block edges | per-block parameter steps audible as a buzz |
| 2 | macroosc (core) | defaults | DC | -37.2 dBFS | offset steals headroom and thumps on gate |
| 3 | macroosc (core) | preset:Classic | DC | -37.2 dBFS | offset steals headroom and thumps on gate |
| 4 | karplus (core) | preset:Twelve | DC | -37.7 dBFS | offset steals headroom and thumps on gate |
| 5 | wavefile | max | DC | -40.3 dBFS | offset steals headroom and thumps on gate |
| 6 | wavestack | max | DC | -40.4 dBFS | offset steals headroom and thumps on gate |
| 7 | macroosc (core) | max | click at steal | 7.1 dB re RMS | a step sharper than anything the sound does by itself |
| 8 | wavefile | preset:Swell | click at steal | 6.3 dB re RMS | a step sharper than anything the sound does by itself |
| 9 | hoover | preset:Rising | aliasing at C7 | 0 dB @ 2051 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 10 | macroosc (core) | max | aliasing at C7 | 0 dB @ 420 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 11 | ringmod (core) | max | aliasing at C6 | 0 dB @ 5141 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 12 | ringmod (core) | max | aliasing at C7 | 0 dB @ 2003 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 13 | macroosc (core) | defaults | click at on | 5.6 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 14 | macroosc (core) | preset:Classic | click at on | 5.6 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 15 | karplus (core) | preset:Felt | click at on | 5.1 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 16 | patchboy | preset:Pop Triads | click at retrigger | 5 dB re RMS | a step sharper than anything the sound does by itself |
| 17 | patchboy | preset:Pop Triads | click at steal | 5 dB re RMS | a step sharper than anything the sound does by itself |
| 18 | fm2op (core) | max | aliasing at C7 | -1.4 dB @ 8522 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 19 | wavestack | preset:Swell | click at steal | 4.5 dB re RMS | a step sharper than anything the sound does by itself |
| 20 | patchboy | preset:Minor Drama | click at retrigger | 4.3 dB re RMS | a step sharper than anything the sound does by itself |
| 21 | reese | preset:Filth | DC | -42.9 dBFS | offset steals headroom and thumps on gate |
| 22 | patchboy | defaults | click at steal | 3.8 dB re RMS | a step sharper than anything the sound does by itself |
| 23 | patchboy | preset:Bass and Pad | click at steal | 3.8 dB re RMS | a step sharper than anything the sound does by itself |
| 24 | patchboy | preset:Minor Drama | click at steal | 3.8 dB re RMS | a step sharper than anything the sound does by itself |
| 25 | wavefile | max | click at steal | 3.8 dB re RMS | a step sharper than anything the sound does by itself |
| 26 | fm2op (core) | max | aliasing at C6 | -2.9 dB @ 14045 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 27 | ott | presets | preset loudness spread | 22.6 LU | loudest preset:Parallel, quietest defaults |
| 28 | macroosc (core) | defaults | click at steal | 3 dB re RMS | a step sharper than anything the sound does by itself |
| 29 | macroosc (core) | preset:Classic | click at steal | 3 dB re RMS | a step sharper than anything the sound does by itself |
| 30 | patchboy | defaults | click at retrigger | 2.6 dB re RMS | a step sharper than anything the sound does by itself |
| 31 | patchboy | preset:Bass and Pad | click at retrigger | 2.6 dB re RMS | a step sharper than anything the sound does by itself |
| 32 | lab808 | defaults | click at steal | 2.2 dB re RMS | a step sharper than anything the sound does by itself |
| 33 | lab808 | preset:CTM Ring 808 | click at steal | 2.2 dB re RMS | a step sharper than anything the sound does by itself |
| 34 | viper | preset:Clean Sub | click at steal | 2.2 dB re RMS | a step sharper than anything the sound does by itself |
| 35 | patchboy | preset:Neo Soul | click at retrigger | 1.8 dB re RMS | a step sharper than anything the sound does by itself |
| 36 | patchboy | preset:Neo Soul | click at steal | 1.2 dB re RMS | a step sharper than anything the sound does by itself |
| 37 | spectral | preset:Dry Source | click at steal | 0.9 dB re RMS | a step sharper than anything the sound does by itself |
| 38 | fm2op (core) | defaults | click at steal | 0.8 dB re RMS | a step sharper than anything the sound does by itself |
| 39 | fm2op (core) | preset:Glass | click at steal | 0.8 dB re RMS | a step sharper than anything the sound does by itself |
| 40 | hoover | preset:Warehouse | click at on | 0.8 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 41 | fm2op (core) | defaults | click at retrigger | 0.4 dB re RMS | a step sharper than anything the sound does by itself |
| 42 | fm2op (core) | preset:Glass | click at retrigger | 0.4 dB re RMS | a step sharper than anything the sound does by itself |
| 43 | karplus (core) | preset:Steel | DC | -44.8 dBFS | offset steals headroom and thumps on gate |
| 44 | spectral | preset:Frozen Bell | click at steal | -0.2 dB re RMS | a step sharper than anything the sound does by itself |
| 45 | lab808 | preset:Clipped Ring | click at steal | -0.3 dB re RMS | a step sharper than anything the sound does by itself |
| 46 | macroosc (core) | max | click at on | -0.3 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 47 | spectral | defaults | click at steal | -0.3 dB re RMS | a step sharper than anything the sound does by itself |
| 48 | spectral | preset:Clean Freeze | click at steal | -0.3 dB re RMS | a step sharper than anything the sound does by itself |
| 49 | wavestack | max | click at steal | -0.5 dB re RMS | a step sharper than anything the sound does by itself |
| 50 | maul | max | click at steal | -0.6 dB re RMS | a step sharper than anything the sound does by itself |
| 51 | spectral | preset:Ghost Tail | click at steal | -0.7 dB re RMS | a step sharper than anything the sound does by itself |
| 52 | timestretch (core) | defaults | click at steal | -0.7 dB re RMS | a step sharper than anything the sound does by itself |
| 53 | patchboy | preset:Jazz Comp | click at retrigger | -0.8 dB re RMS | a step sharper than anything the sound does by itself |
| 54 | timestretch (core) | defaults | click at retrigger | -0.8 dB re RMS | a step sharper than anything the sound does by itself |
| 55 | wavefile | preset:Sub Saw | click at steal | -1 dB re RMS | a step sharper than anything the sound does by itself |
| 56 | lab808 | preset:Deep Clip 808 | click at steal | -1.1 dB re RMS | a step sharper than anything the sound does by itself |
| 57 | wavefile | preset:Pump Pad | click at steal | -1.2 dB re RMS | a step sharper than anything the sound does by itself |
| 58 | patchboy | preset:Jazz Comp | click at steal | -1.5 dB re RMS | a step sharper than anything the sound does by itself |
| 59 | karplus (core) | preset:Felt | click at steal | -1.6 dB re RMS | a step sharper than anything the sound does by itself |
| 60 | patchboy | preset:Power Layer | click at retrigger | -2.8 dB re RMS | a step sharper than anything the sound does by itself |
| 61 | patchboy | preset:Power Layer | click at steal | -3 dB re RMS | a step sharper than anything the sound does by itself |
| 62 | hoover | preset:Pad | aliasing at C7 | -11.8 dB @ 3155 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 63 | wavestack | preset:Pump Pad | click at steal | -4 dB re RMS | a step sharper than anything the sound does by itself |
| 64 | lab808 | preset:808 Kick | click at steal | -4.1 dB re RMS | a step sharper than anything the sound does by itself |
| 65 | karplus (core) | preset:Steel | aliasing at C6 | -12.8 dB @ 5233 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 66 | lab808 | preset:Clean 808 | click at steal | -4.4 dB re RMS | a step sharper than anything the sound does by itself |
| 67 | rupture | defaults | aliasing at C6 | -14 dB @ 2083 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 68 | rupture | preset:Scrap Cannon | aliasing at C6 | -14 dB @ 2083 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 69 | wavefile | preset:Glass | click at steal | -5.2 dB re RMS | a step sharper than anything the sound does by itself |
| 70 | macroosc (core) | preset:Pluck | DC | -47.7 dBFS | offset steals headroom and thumps on gate |
| 71 | fm2op (core) | preset:Grit | click at retrigger | -6 dB re RMS | a step sharper than anything the sound does by itself |
| 72 | hoover | preset:Pad | aliasing at C6 | -15.3 dB @ 4091 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 73 | fm2op (core) | preset:Tine | aliasing at C7 | -15.4 dB @ 4334 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 74 | reese | preset:Neuro | aliasing at C6 | -16.8 dB @ 2229 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 75 | fm2op (core) | preset:Hollow | click at retrigger | -7.5 dB re RMS | a step sharper than anything the sound does by itself |
| 76 | fm2op (core) | preset:Hollow | click at steal | -7.6 dB re RMS | a step sharper than anything the sound does by itself |
| 77 | karplus (core) | preset:Felt | click at retrigger | -8 dB re RMS | a step sharper than anything the sound does by itself |
| 78 | compactor | presets | preset loudness spread | 16.9 LU | loudest preset:Key Send, quietest preset:Soft Catch |
| 79 | patchboy | preset:Choir | click at steal | -8.4 dB re RMS | a step sharper than anything the sound does by itself |
| 80 | wavestack | preset:Folded | click at steal | -8.4 dB re RMS | a step sharper than anything the sound does by itself |
| 81 | patchboy | max | click at retrigger | -8.7 dB re RMS | a step sharper than anything the sound does by itself |
| 82 | patchboy | max | click at steal | -8.7 dB re RMS | a step sharper than anything the sound does by itself |
| 83 | patchboy | preset:Choir | click at retrigger | -8.7 dB re RMS | a step sharper than anything the sound does by itself |
| 84 | maul | max | aliasing at C6 | -18.9 dB @ 11660 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 85 | fm2op (core) | preset:Tine | click at retrigger | -9.4 dB re RMS | a step sharper than anything the sound does by itself |
| 86 | fm2op (core) | preset:Tine | click at on | -9.9 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 87 | fm2op (core) | preset:Grit | aliasing at C7 | -19.9 dB @ 13754 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 88 | wavestack | preset:Harmonic Sweep | aliasing at C7 | -20 dB @ 14616 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 89 | rupture | defaults | aliasing at C7 | -20.3 dB @ 8393 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 90 | rupture | preset:Scrap Cannon | aliasing at C7 | -20.3 dB @ 8393 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 91 | rupture | preset:Bell Plate | aliasing at C7 | -20.8 dB @ 12823 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 92 | wavefile | preset:Pluck | DC | -50.4 dBFS | offset steals headroom and thumps on gate |
| 93 | wavestack | preset:PWM Pad | click at steal | -10.8 dB re RMS | a step sharper than anything the sound does by itself |
| 94 | spectral | preset:Hollow Wub | click at steal | -10.9 dB re RMS | a step sharper than anything the sound does by itself |
| 95 | spectral | preset:Rim Cannon | click at steal | -11.2 dB re RMS | a step sharper than anything the sound does by itself |
| 96 | wavestack | preset:Harmonic Sweep | aliasing at C6 | -21.6 dB @ 14616 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 97 | timestretch (core) | sweep end | zipper | +10.3 dB at block edges | per-block parameter steps audible as a buzz |
| 98 | viper | max | aliasing at C6 | -21.8 dB @ 11515 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 99 | wavestack | preset:Pluck | DC | -50.8 dBFS | offset steals headroom and thumps on gate |
| 100 | reese | preset:Filth | aliasing at C7 | -22.4 dB @ 10368 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 101 | reese | preset:Mid Grit | aliasing at C6 | -22.4 dB @ 4204 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 102 | hoover | preset:Warehouse | aliasing at C7 | -22.5 dB @ 6228 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 103 | wavefile | preset:Mirror Sweep | aliasing at C7 | -22.5 dB @ 14616 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 104 | reese | preset:Filth | aliasing at C6 | -22.6 dB @ 9857 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 105 | macroosc (core) | sweep fm_ratio | dead travel | 100% at defaults, 60% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 106 | patchboy | sweep lead | dead travel | 100% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 107 | pingpong (core) | sweep feedback | dead travel | 100% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 108 | pingpong (core) | sweep fine | dead travel | 100% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 109 | viper | sweep filter | dead travel | 100% at defaults, 60% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 110 | viper | sweep rate | dead travel | 100% at defaults, 50% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 111 | wavefile | sweep depth | dead travel | 100% at defaults, 60% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 112 | wavefile | sweep rate | dead travel | 100% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 113 | wavestack | sweep depth | dead travel | 100% at defaults, 50% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 114 | wavestack | sweep rate | dead travel | 100% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 115 | reese | max | aliasing at C7 | -23.1 dB @ 2977 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 116 | rupture | preset:Faceplate | aliasing at C6 | -23.3 dB @ 14653 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 117 | reese | max | aliasing at C6 | -23.5 dB @ 7327 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 118 | wavefile | preset:Sub Pluck | DC | -51.4 dBFS | offset steals headroom and thumps on gate |
| 119 | wavestack | preset:Sub Pluck | DC | -51.6 dBFS | offset steals headroom and thumps on gate |
| 120 | viper | preset:Buzz Saw | aliasing at C6 | -24.1 dB @ 12559 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 121 | maul | max | aliasing at C7 | -24.2 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 122 | rupture | preset:Bell Plate | aliasing at C6 | -24.6 dB @ 12834 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 123 | wavefile | preset:Sync Lead | aliasing at C7 | -24.8 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 124 | wavestack | preset:Glass Bells | aliasing at C6 | -24.8 dB @ 13577 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 125 | wavefile | preset:Pluck | click at steal | -13.9 dB re RMS | a step sharper than anything the sound does by itself |
| 126 | wavestack | preset:Glass Bells | aliasing at C7 | -24.9 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 127 | fm2op (core) | preset:Grit | click at steal | -14 dB re RMS | a step sharper than anything the sound does by itself |
| 128 | reese | preset:Mid Grit | aliasing at C7 | -25 dB @ 8565 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 129 | rupture | preset:Tin Drone | aliasing at C6 | -25 dB @ 15606 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 130 | wavefile | defaults | aliasing at C7 | -25.5 dB @ 10610 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 131 | wavefile | preset:Init | aliasing at C7 | -25.5 dB @ 10610 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 132 | timestretch (core) | defaults | click at on | -14.6 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 133 | reese | sweep drift | dead travel | 90% at defaults, 60% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 134 | reese | preset:Neuro | aliasing at C7 | -27.2 dB @ 5534 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 135 | karplus (core) | presets | preset loudness spread | 13.1 LU | loudest preset:Steel, quietest preset:Felt |
| 136 | wavestack | preset:Vox Lead | aliasing at C6 | -27.3 dB @ 1195 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 137 | hoover | preset:Warehouse | aliasing at C6 | -27.5 dB @ 4786 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 138 | karplus (core) | preset:Nylon | click at on | -16.1 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 139 | hoover | max | DC | -53.3 dBFS | offset steals headroom and thumps on gate |
| 140 | rupture | preset:Tin Drone | aliasing at C7 | -28.3 dB @ 11536 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 141 | pingpong (core) | sweep size | dead travel | 80% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 142 | wavestack | preset:Vox Lead | aliasing at C7 | -30.1 dB @ 2239 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 143 | fm2op (core) | preset:Tine | click at steal | -18.1 dB re RMS | a step sharper than anything the sound does by itself |
| 144 | rupture | preset:Laser Teeth | aliasing at C6 | -30.4 dB @ 15843 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 145 | karplus (core) | defaults | DC | -54.4 dBFS | offset steals headroom and thumps on gate |
| 146 | wavestack | preset:Bit Crush | aliasing at C7 | -31.1 dB @ 145 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 147 | wavefile | defaults | aliasing at C6 | -31.2 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 148 | wavefile | preset:Init | aliasing at C6 | -31.2 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 149 | wavefile | preset:Pump Pad | click at retrigger | -19.2 dB re RMS | a step sharper than anything the sound does by itself |
| 150 | patchboy | preset:Sus Strum | click at retrigger | -19.4 dB re RMS | a step sharper than anything the sound does by itself |
| 151 | wavestack | preset:Folded | aliasing at C7 | -31.8 dB @ 4334 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 152 | wavestack | preset:Sub Pluck | click at steal | -19.5 dB re RMS | a step sharper than anything the sound does by itself |
| 153 | wavestack | preset:Wah Pad | click at steal | -19.5 dB re RMS | a step sharper than anything the sound does by itself |
| 154 | patchboy | preset:Sus Strum | click at steal | -19.6 dB re RMS | a step sharper than anything the sound does by itself |
| 155 | fm2op (core) | defaults | click at on | -19.8 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 156 | fm2op (core) | preset:Glass | click at on | -19.8 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 157 | wavefile | preset:Sync Lead | aliasing at C6 | -32.4 dB @ 13754 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 158 | compactor | sweep ahead | dead travel | 70% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 159 | compactor | sweep stereo | dead travel | 70% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 160 | wavefile | preset:Pluck | aliasing at C6 | -33.2 dB @ 1943 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 161 | wavefile | preset:Sub Pluck | aliasing at C6 | -33.2 dB @ 1943 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 162 | fm2op (core) | preset:Hollow | click at on | -20.6 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 163 | wavefile | preset:Formant Vox | aliasing at C7 | -34 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 164 | macroosc (core) | presets | preset loudness spread | 10.3 LU | loudest defaults, quietest preset:Pluck |
| 165 | wavefile | sweep warp | zipper | +4.9 dB at block edges | per-block parameter steps audible as a buzz |
| 166 | wavefile | preset:Pluck | aliasing at C7 | -35.3 dB @ 1943 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 167 | wavefile | preset:Sub Pluck | aliasing at C7 | -35.3 dB @ 1943 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 168 | wavestack | preset:Sync Lead | aliasing at C7 | -35.3 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 169 | wavefile | preset:Mirror Sweep | aliasing at C6 | -35.4 dB @ 13561 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 170 | reese | max | DC | -56.2 dBFS | offset steals headroom and thumps on gate |
| 171 | rupture | preset:Laser Teeth | aliasing at C7 | -35.5 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 172 | viper | preset:Dark Rumble | click at steal | -22.4 dB re RMS | a step sharper than anything the sound does by itself |
| 173 | lab808 | sweep length | zipper | +4.7 dB at block edges | per-block parameter steps audible as a buzz |
| 174 | wavestack | preset:Swell | DC | -56.3 dBFS | offset steals headroom and thumps on gate |
| 175 | maul | presets | level vs core | +7.7 LU | median preset loudness (loudest 400 ms) vs the core synths' median |
| 176 | reese | preset:Techno | aliasing at C7 | -36.3 dB @ 14718 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 177 | karplus (core) | preset:Steel | aliasing at C7 | -36.7 dB @ 6374 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 178 | spectral | sweep up | dead travel at defaults | 100% of the knob (0% with the others at max) | does nothing until another control is up: the screen/header should say so |
| 179 | wavefile | sweep start | dead travel at defaults | 100% of the knob (0% with the others at max) | does nothing until another control is up: the screen/header should say so |
| 180 | wavestack | sweep start | dead travel at defaults | 100% of the knob (0% with the others at max) | does nothing until another control is up: the screen/header should say so |
| 181 | maul | preset:Double Bite | aliasing at C7 | -37.1 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 182 | rupture | preset:Rivet Knock | aliasing at C6 | -37.3 dB @ 5211 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 183 | wavefile | preset:Bend Pad | click at steal | -24.1 dB re RMS | a step sharper than anything the sound does by itself |
| 184 | reese | sweep beat | zipper | +3.9 dB at block edges | per-block parameter steps audible as a buzz |
| 185 | wavefile | preset:Swell | DC | -57.1 dBFS | offset steals headroom and thumps on gate |
| 186 | reese | defaults | aliasing at C7 | -37.8 dB @ 13291 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 187 | reese | preset:DnB | aliasing at C7 | -37.8 dB @ 13291 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 188 | rupture | preset:Rivet Knock | aliasing at C7 | -37.9 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 189 | wavefile | preset:Bend Pad | aliasing at C7 | -38.2 dB @ 10610 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 190 | wavestack | preset:Bit Crush | aliasing at C6 | -38.2 dB @ 145 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 191 | rupture | max | aliasing at C6 | -38.3 dB @ 43 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 192 | lab808 | sweep clip | zipper | +3.6 dB at block edges | per-block parameter steps audible as a buzz |
| 193 | macroosc (core) | sweep fm_depth | zipper | +3.6 dB at block edges | per-block parameter steps audible as a buzz |
| 194 | rupture | sweep tear | zipper | +3.6 dB at block edges | per-block parameter steps audible as a buzz |
| 195 | wavefile | preset:Wah Pad | click at steal | -25.2 dB re RMS | a step sharper than anything the sound does by itself |
| 196 | lab808 | sweep ring | zipper | +3.3 dB at block edges | per-block parameter steps audible as a buzz |
| 197 | wavestack | preset:PWM Pad | aliasing at C7 | -39.4 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 198 | rupture | sweep strike | zipper | +3.2 dB at block edges | per-block parameter steps audible as a buzz |
| 199 | wavestack | presets | preset loudness spread | 8.2 LU | loudest preset:Folded, quietest preset:Vox Lead |
| 200 | rupture | sweep metal | dead travel | 50% at defaults, 40% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 201 | timestretch (core) | sweep end | dead travel | 50% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 202 | timestretch (core) | sweep start | dead travel | 50% at defaults, 60% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 203 | hoover | preset:Dominator | aliasing at C7 | -39.7 dB @ 10427 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 204 | rupture | max | DC | -58 dBFS | offset steals headroom and thumps on gate |
| 205 | wavefile | presets | preset loudness spread | 8 LU | loudest preset:Folded, quietest preset:FM Growl |
| 206 | maul | preset:Double Bite | aliasing at C6 | -40.1 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 207 | wavefile | preset:Crush | aliasing at C7 | -40.1 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 208 | wavestack | preset:Sync Lead | aliasing at C6 | -40.1 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 209 | wavefile | preset:Bend Pad | aliasing at C6 | -40.2 dB @ 13469 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 210 | viper | preset:Clean Sub | click at on | -26.2 dB re RMS | the voice starts with a step (the OS attack hides it only if attack > 0) |
| 211 | wavefile | preset:FM Growl | aliasing at C7 | -40.4 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 212 | reese | defaults | aliasing at C6 | -40.5 dB @ 15315 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 213 | reese | preset:DnB | aliasing at C6 | -40.5 dB @ 15315 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 214 | wavefile | preset:Formant Vox | aliasing at C6 | -40.7 dB @ 15843 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 215 | wavefile | preset:Folded | aliasing at C7 | -41 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 216 | wavestack | presets | level vs core | +5.6 LU | median preset loudness (loudest 400 ms) vs the core synths' median |
| 217 | wavestack | preset:Wah Pad | aliasing at C7 | -41.5 dB @ 1873 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 218 | fm2op (core) | preset:Grit | aliasing at C6 | -41.7 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 219 | wavefile | preset:Wah Pad | aliasing at C7 | -41.7 dB @ 2239 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 220 | spectral | sweep smear | dead travel at defaults | 60% of the knob (10% with the others at max) | does nothing until another control is up: the screen/header should say so |
| 221 | lab808 | preset:Clipped Ring | aliasing at C7 | -41.9 dB @ 12629 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 222 | wavestack | preset:Pump Pad | aliasing at C7 | -42.1 dB @ 1873 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 223 | fm2op (core) | preset:Tine | aliasing at C6 | -42.2 dB @ 11660 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 224 | wavestack | preset:Super Saw | aliasing at C7 | -42.2 dB @ 2019 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 225 | viper | presets | level vs core | +5.1 LU | median preset loudness (loudest 400 ms) vs the core synths' median |
| 226 | lab808 | preset:808 Kick | aliasing at C7 | -42.4 dB @ 2116 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 227 | hoover | preset:Warehouse | DC | -59 dBFS | offset steals headroom and thumps on gate |
| 228 | wavestack | defaults | aliasing at C7 | -42.8 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 229 | wavestack | preset:Init Saw | aliasing at C7 | -42.8 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 230 | compactor | sweep range | dead travel | 40% at defaults, 100% with the others at max | stretch of the knob that changes neither level nor brightness of a fresh note |
| 231 | lab808 | presets | level vs core | +4.8 LU | median preset loudness (loudest 400 ms) vs the core synths' median |
| 232 | reese | presets | level vs core | +4.8 LU | median preset loudness (loudest 400 ms) vs the core synths' median |
| 233 | wavefile | preset:Super | aliasing at C7 | -43.1 dB @ 14427 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 234 | lab808 | presets | preset loudness spread | 6.7 LU | loudest preset:Deep Clip 808, quietest preset:808 Kick |
| 235 | wavestack | preset:Folded | aliasing at C6 | -43.4 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 236 | wavefile | preset:Glass | aliasing at C7 | -43.5 dB @ 12705 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 237 | maul | preset:Acid Goblin | aliasing at C7 | -43.7 dB @ 14799 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 238 | wavefile | preset:FM Growl | click at steal | -29 dB re RMS | a step sharper than anything the sound does by itself |
| 239 | macroosc (core) | defaults | aliasing at C6 | -44 dB @ 15859 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 240 | macroosc (core) | preset:Classic | aliasing at C6 | -44 dB @ 15859 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 241 | maul | preset:Acid Goblin | aliasing at C6 | -44 dB @ 899 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 242 | wavestack | preset:Pluck | aliasing at C7 | -44.1 dB @ 1943 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 243 | wavestack | preset:Sub Pluck | aliasing at C7 | -44.1 dB @ 1943 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 244 | viper | sweep mod | dead travel at defaults | 40% of the knob (20% with the others at max) | does nothing until another control is up: the screen/header should say so |
| 245 | compactor | preset:Peak Clip | aliasing at C7 | -44.4 dB @ 4334 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 246 | reese | preset:Techno | aliasing at C6 | -44.4 dB @ 15768 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 247 | wavestack | preset:Growl Bass | aliasing at C7 | -44.4 dB @ 10610 Hz | a partial that does not follow the pitch (folded at Nyquist) |
| 248 | wavestack | preset:Super Saw | aliasing at C6 | -44.4 dB @ 15843 Hz | a partial that does not follow the pitch (folded at Nyquist) |
