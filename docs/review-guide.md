# xyboy device review — one page

Builder: **https://<tailnet-host>:8461** (desktop Chrome or Edge, on the tailnet).
It already holds all seven xyboy machines (xyboy `0bc8af5`, SDK `2ee44bc`). Running the
builder changes nothing on the OP-XY until you copy the ZIP.

## Install (about 10 minutes)

1. **01 OS.** Choose *Mac*, then *Help me get the OS file* and follow the te-boot steps. Then
   **click "Save a backup of the original OS"** and keep that `os.ldr` somewhere safe.
2. **02 Machines.** All seven are selected (385 KiB of 2040). Optional: in **Wavetables**, drop
   up to eight Serum/Vital `.wav` tables you like. They become Wavestack tables 9+.
3. **Install firmware → Mac.** Download the ZIP, extract it, and drag everything onto the OP-XY's
   **root** folder, replacing files. Then click **Save layout** and keep `layout.json`.
4. **Recovery** if anything goes wrong: reinstall the official **OS 1.2.0 `.tfw`**
   (builder → *Can't connect / OS file missing → Help me recover it*: disable the dev menu, then
   te-boot → track 1 "upload firmware" → copy the `.tfw`). Your backup `os.ldr` is the original.

## What's on it

| Machine | Engine / page | What it is | Presets to try |
|---|---|---|---|
| **Reese** | 40 / 88 | Detuned-saw DnB bass, beat locked in Hz, clean sub, Grit; Haas on encoder 3's alternate (#2757) | DnB, Techno, Neuro |
| **Hoover** | 41 / 89 | Alpha Juno PWM-saw hoover with dive and ensemble; Haas on encoder 3's alternate (#2757) | Mentasm, Dominator, Pad |
| **808lab** | 42 / 90 | CTM ring-mod 808 + deep clipped 808: Length, Punch, Clip, Ring; Haas on Ring's alternate (#2757) | CTM Ring 808, Deep Clip 808, Clipped Ring, Clean 808, 808 Kick |
| **Wavestack** | 43 / 91 | Serum-format wavetables in 3D: Table, Position, Warp, Unison ×4 | Super Saw, Sync Lead, PWM Pad |
| **Maul** | 44 / 92 | Virtual Riot talking FM growl with formants (Bite, Jaw, Motion, Crush) | Jawbreaker, Acid Goblin, Double Bite |
| **Rupture** | 45 / 93 | Metallic comb "transformation" bass (Metal, Tear, Strike, Heat) | Scrap Cannon, Faceplate, Laser Teeth |
| **Patchboy** | 46 / 94 | Silent chord router: each key plays a voice-led chord on other tracks | — |

Track recipes (filter, envelopes, play mode, sends) for every machine are listed in
`docs/recipes.md`. Each one starts with the M2/M3/Shift+M2 settings to use.

## What to check, per machine

- **Sound:** does it sound right? Any clicks, pops or zipper noise when you turn knobs?
- **Controls, labels, screen:** do the knob names make sense? Is the display readable and alive?
- **Recipe:** apply its "finish it on the track" settings. Does it get you to a finished sound?
- **CPU:** hold a big chord (8 notes) and run a fast Arpeggio player (1/32). The Projects-page
  CPU meter appears at ≥ 70 % and **blinks at 100 %**. Note the highest number and any audio
  dropouts.
- **Patchboy:** put Patchboy on t1 with Out = t2 and Split = *bass chord*. Put 808lab or Reese on
  t2 and Wavestack (PWM Pad) on t3, then play. Also set t3 to a MIDI channel and check that the
  notes leave over MIDI.
- **Wavestack:** load your own Serum table and sweep Position. Does it sound like it does in Serum?

## CPU baseline (feeds the perf pack)

One project, tracks 1–4: Hoover (Pad), Reese (DnB), Wavestack (Super Saw), Maul (Jawbreaker).
Record a held 4-note chord on each, play the pattern, and note the CPU meter reading. The perf pack (#2638) gets built against this number, and we'll A/B it on the
same project.

## Reply format

One line per machine is enough, for example: `maul: love it, Jaw label confusing, clicks at max
Crush, CPU 85 % at 8 notes`. Voice notes and photos of the screen are welcome too.
