"""Writes a Serum-format test wavetable and its Wavestack user bank.

    OPEN_XY_SDK=... "$OPXY_PYTHON" tools/wavestack/test_table.py --wav out.wav --bank user_test.cpp

The table is what a Serum export looks like: 256 frames of 2048 samples, 32-bit
float mono at 44.1 kHz, frame size marked in a `clm ` chunk. Its frames morph
a saw through a sweeping vowel-like double resonance into a hard-synced,
then bit-reduced, buzz: the kind of motion people draw in Serum. The bank is
the importer's default conversion (64 frames of 256 samples, Sync warp),
exactly what the builder makes of the file.
"""
import argparse
import os
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, os.environ.get('OPEN_XY_SDK', str(Path.home() / 'code/open-xy')))
from tooling import wavetable as wt  # noqa: E402

N, FRAMES = 2048, 256


def frame(f):
    t = f / (FRAMES - 1)
    n = np.arange(N) / N
    h = np.arange(1, 512)
    # A saw whose spectrum gains two resonances that sweep apart (formant motion).
    f1, f2 = 3 + 20 * t, 8 + 60 * t ** 1.3
    amps = (1 / h) * (0.35 + 2.5 * np.exp(-0.5 * ((h - f1) / (1.5 + 3 * t)) ** 2)
                      + 1.6 * np.exp(-0.5 * ((h - f2) / (2 + 5 * t)) ** 2))
    wave = (amps[:, None] * np.sin(2 * np.pi * h[:, None] * n[None, :])).sum(axis=0)
    wave /= np.max(np.abs(wave))
    if t > 0.55:  # the last stretch: a hard-synced saw crossfades in, then gets bit-reduced
        k = (t - 0.55) / 0.45
        synced = 2 * ((n * (1 + 5 * k)) % 1) - 1
        wave = wave * (1 - k) + synced * k
        if k > 0.5:
            steps = 2 ** (8 - 5 * (k - 0.5) * 2)
            wave = np.round(wave * steps) / steps
    return wave / max(1e-9, np.max(np.abs(wave))) * 0.95


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--wav', type=Path, required=True)
    parser.add_argument('--bank', type=Path, required=True)
    args = parser.parse_args()
    frames = np.array([frame(f) for f in range(FRAMES)])
    data = wt.serum_wav(frames, N, 'wavetable (xyboy wavestack test)')
    args.wav.write_bytes(data)
    table = wt.table_from_wav(data, 'Serum Test', 'Serum', bits=8, warp='sync', max_frames=64)
    bank = wt.bank_bytes([table])
    args.bank.write_text(wt.bank_cpp(bank, 'wavestack', 'user_bank', 'A test user bank: ' + args.wav.name))
    print('%s: %d frames x %d, %.1f KiB; bank %.1f KiB (%d frames x %d samples + mips)' % (
        args.wav, FRAMES, N, len(data) / 1024, len(bank) / 1024, table['frames'], 1 << table['bits']))


if __name__ == '__main__':
    main()
