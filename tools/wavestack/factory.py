"""Wavestack's factory tables: designed here from scratch (no third-party content),
converted with the SDK's wavetable importer and written as machines/wavestack/factory.cpp.

    OPEN_XY_SDK=~/code/open-xy "$OPXY_PYTHON" tools/wavestack/factory.py

Each table is built at 2048 samples per frame, as an imported Serum table would
be, then goes through exactly the importer the builder uses (tooling/wavetable.py).
Pass --wav DIR to also write each table as a Serum-format WAV.
"""
import argparse
import os
from pathlib import Path
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, os.environ.get('OPEN_XY_SDK', str(Path.home() / 'code/open-xy')))
from tooling import wavetable as wt  # noqa: E402

N = 2048
PHASE = np.arange(N) / N


def additive(amplitudes, phases=None):
    """One frame from harmonic amplitudes (index 0 = harmonic 1)."""
    out = np.zeros(N)
    for h, a in enumerate(amplitudes, start=1):
        if a and h < N // 2:
            p = 0 if phases is None else phases[h - 1]
            out += a * np.sin(2 * np.pi * h * PHASE + p)
    return out


def morph(shapes, count):
    """count frames crossfading evenly through the key shapes."""
    shapes = [s / max(1e-9, np.max(np.abs(s))) for s in shapes]
    frames = []
    for f in range(count):
        x = f / (count - 1) * (len(shapes) - 1)
        i = min(int(x), len(shapes) - 2)
        t = x - i
        frames.append(shapes[i] * (1 - t) + shapes[i + 1] * t)
    return frames


H = np.arange(1, 400)


def analog():
    """Sine → triangle → saw → square → narrow pulse, each band-limited."""
    sine = additive([1])
    triangle = additive([(1 / h ** 2) * (-1) ** ((h - 1) // 2) if h % 2 else 0 for h in H])
    saw = additive([1 / h for h in H])
    square = additive([1 / h if h % 2 else 0 for h in H])
    pulse = additive([2 / (np.pi * h) * np.sin(np.pi * h * 0.2) for h in H], [np.pi / 2 - np.pi * h * 0.2 for h in H])
    return morph([sine, triangle, saw, square, pulse], 12)


def pwm():
    """A pulse from 50 % to 3 % duty, the classic sweep."""
    frames = []
    for f in range(24):
        duty = 0.5 - 0.47 * f / 23
        amps = [2 / (np.pi * h) * np.sin(np.pi * h * duty) for h in H]
        frames.append(additive(amps, [np.pi / 2 - np.pi * h * duty for h in H]))
    return frames


# Vowel formants (Hz, bandwidth Hz, gain) for a ~110 Hz voice.
VOWELS = {
    'a': [(800, 80, 1.0), (1150, 90, 0.5), (2900, 120, 0.25), (3900, 130, 0.1)],
    'e': [(400, 60, 1.0), (1600, 80, 0.3), (2700, 120, 0.25), (3300, 150, 0.1)],
    'i': [(270, 60, 1.0), (2140, 90, 0.25), (2950, 100, 0.2), (3900, 120, 0.08)],
    'o': [(450, 70, 1.0), (800, 80, 0.6), (2830, 100, 0.06), (3800, 130, 0.03)],
    'u': [(325, 50, 1.0), (700, 60, 0.3), (2530, 170, 0.03), (3500, 180, 0.01)],
}


def vowel(name, f0=110.0):
    amps = []
    for h in H[:180]:
        f = h * f0
        amps.append(sum(g / (1 + ((f - c) / (bw / 2)) ** 2) for c, bw, g in VOWELS[name]) / np.sqrt(h) ** 0.3)
    return additive(amps)


def formant():
    """A sung a–e–i–o–u."""
    return morph([vowel(v) for v in 'aeiou'] + [vowel('a')], 20)


def harmonic():
    """A resonant peak sweeping up the harmonic series (to the 32nd) over a soft saw bed."""
    frames = []
    schroeder = [np.pi * h * (h - 1) / 64 for h in H]  # spread phases: a low crest factor
    for f in range(24):
        centre = 1.5 * (32 / 1.5) ** (f / 23)
        amps = [0.3 / h + np.exp(-0.5 * ((np.log2(h) - np.log2(centre)) / 0.2) ** 2) / np.sqrt(h) ** 0.5
                for h in H[:256]]
        frames.append(additive(amps, schroeder))
    return frames


def bits():
    """Integer-phase bit logic: XOR, AND and shift patterns of the sample index."""
    i = np.arange(N, dtype=np.int64)
    frames = []
    for f in range(16):
        k = f % 8
        if f < 8:
            v = ((i >> (3 + k // 2)) ^ (i >> 7)) & 15
        else:
            v = ((i * (k + 3)) & (i >> 5)) & 31
        v = v.astype(np.float64)
        v -= v.mean()
        frames.append(v)
    return frames


def growl():
    """A saw through moving formant resonances, folded harder each frame: yoi to snarl."""
    saw = additive([1 / h for h in H])
    saw /= np.max(np.abs(saw))
    frames = []
    for f in range(24):
        t = f / 23
        # Two resonances gliding from 'o' to 'i'-like positions, applied as harmonic emphasis.
        f1, f2 = 400 + 500 * t, 900 + 1500 * t
        amps = [(1 / h) * (0.3 + 1.6 / (1 + ((h * 55 - f1) / 120) ** 2) + 1.1 / (1 + ((h * 55 - f2) / 200) ** 2))
                for h in H]
        wave = additive(amps)
        wave /= np.max(np.abs(wave))
        drive = 1 + 5 * t ** 1.5
        frames.append(np.sin(np.pi / 2 * drive * wave) * 0.6 + np.tanh(3 * drive * saw) * 0.25 * t)
    return frames


def glass():
    """Square-number harmonics (1, 4, 9, 16, 25) trading weight over a steady fundamental: bells and glass."""
    frames = []
    for f in range(16):
        t = f / 15
        amps = np.zeros(32)
        for k, h in enumerate((1, 4, 9, 16, 25)):
            amps[h - 1] = np.exp(-0.5 * ((k - t * 4) / 1.0) ** 2) / (1 + 0.15 * k)
        amps[0] = max(amps[0], 0.35)
        amps[1] += 0.2 * (1 - t)
        frames.append(additive(amps))
    return frames


def fold():
    """A sine wavefolded from clean to dense, west-coast style."""
    frames = []
    for f in range(16):
        gain = 1 + 7 * (f / 15) ** 1.3
        x = np.sin(2 * np.pi * PHASE) * gain + 0.15 * (f / 15) * np.sin(4 * np.pi * PHASE)
        frames.append(np.sin(np.pi / 2 * x))
    return frames


# name, label, builder, bits, warp
TABLES = [
    # Labels are the Table knob's header value: about 55 px of the device's 20 px header
    # font (tools/screens/headers.py). Shape, PWM, Vocal, Sweep, Growl and Glass overran it.
    ('Shapes', 'Anlg', analog, 8, 'pwm'),
    ('PWM', 'Pwm', pwm, 8, 'bend'),
    ('Vocal', 'Vox', formant, 8, 'formant'),
    ('Sweep', 'Swp', harmonic, 8, 'mirror'),
    ('Bits', 'Bits', bits, 8, 'quantize'),
    ('Growl', 'Grwl', growl, 9, 'fm'),
    ('Glass', 'Glas', glass, 8, 'asym'),
    ('Fold', 'Fold', fold, 8, 'fold'),
]


def build():
    tables = []
    for name, label, make, b, warp in TABLES:
        # Every frame at the same peak, so Position moves the timbre, not the level.
        frames = np.array([f / max(1e-9, np.max(np.abs(f))) for f in make()])
        tables.append((wt.make_table(frames, name, label, b, warp, max_frames=64), frames))
    return tables


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--out', type=Path, default=REPO / 'machines/wavestack/factory.cpp')
    parser.add_argument('--wav', type=Path, help='also write each table as a Serum-format WAV here')
    args = parser.parse_args()
    tables = build()
    data = wt.bank_bytes([t for t, _ in tables])
    summary = '\n'.join('%-9s %-5s %2d frames x %4d samples, warp %-8s %6.1f KiB' % (
        t['name'], t['label'], t['frames'], 1 << t['bits'], t['warp'], wt.table_bytes(t) / 1024) for t, _ in tables)
    args.out.write_text(wt.bank_cpp(data, 'wavestack', 'factory_bank',
                                    'Wavestack factory tables, from tools/wavestack/factory.py:\n' + summary +
                                    '\nTotal %.1f KiB' % (len(data) / 1024)), encoding='utf-8')
    if args.wav:
        args.wav.mkdir(parents=True, exist_ok=True)
        for t, frames in tables:
            frames = frames / max(1e-9, np.max(np.abs(frames)))
            (args.wav / (t['name'].lower() + '.wav')).write_bytes(wt.serum_wav(frames, N, 'wavestack factory'))
    print(summary)
    print('Total %.1f KiB -> %s' % (len(data) / 1024, args.out))


if __name__ == '__main__':
    main()
