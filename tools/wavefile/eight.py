#!/usr/bin/env python3
"""Calibrate Wavefile's 16384-sample rule (convert.h serum_eight) on real tables.

A 16384-sample file is WaveEdit's 64 x 256 or a Serum table of 8 x 2048; the
device's loader keeps no clm chunk to say which. This runs the same integer
measure as the machine over:
  - every 8-frame window (first eight, and eight evenly spread) of each 2048-cycle
    table under DIR, which must read as Serum, and the real 16384-sample ones;
  - WaveEdit banks made from the same tables (each frame band-limited to 256
    samples): smooth 64-frame morphs, banks of unrelated frames, and those banks
    with a random DC offset of up to 5 % per frame, which must read as WaveEdit.
python3 tools/wavefile/eight.py "/Library/Audio/Presets/Xfer Records/Serum 2 Presets/Tables"
No table is written anywhere.
"""
import struct, sys
from pathlib import Path
import numpy as np

THRESHOLD = 0.15  # convert.h: low > total / 20 * 3


def load(path):
    """16-bit mono PCM as the OP-XY's loader leaves it (float rounded, channels averaged)."""
    data, at = path.read_bytes(), 12
    fmt = pcm = None
    while at + 8 <= len(data):
        kind, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        if kind == b'fmt ': fmt = struct.unpack('<HHIIHH', data[at + 8:at + 24])
        if kind == b'data': pcm = data[at + 8:at + 8 + size]
        at += 8 + size + (size & 1)
    tag, channels, _, _, _, bits = fmt
    if tag == 3 or (tag == 0xfffe and bits == 32):
        x = np.clip(np.round(np.frombuffer(pcm, '<f4') * 32767), -32768, 32767).astype(np.int64)
    elif bits == 16:
        x = np.frombuffer(pcm, '<i2').astype(np.int64)
    else:
        return None
    return x.reshape(-1, channels).sum(axis=1) >> (channels - 1)


def ratio(x):
    """convert.h serum_eight's low / total, exactly, for 16384 samples."""
    low = total = 0
    for block in x.reshape(8, 2048):
        sums = block.reshape(8, 256).sum(axis=1)
        whole = int(sums.sum())
        eighth, mean = int(whole / 8), int(whole / 2048)  # C++ truncates toward zero
        low += int(np.abs(sums - eighth).sum())
        total += int(np.abs(block - mean).sum())
    return low / max(total, 1), low > total // 20 * 3


def to256(frame):
    spectrum = np.fft.rfft(frame)
    kept = np.zeros(129, complex)
    kept[1:128] = spectrum[1:128]
    return np.fft.irfft(kept, 256) * 256 / len(frame)


def morph(table, count):
    out = []
    for p in np.linspace(0, len(table) - 1, count):
        i = int(p); j = min(i + 1, len(table) - 1); a = p - i
        out.append((1 - a) * table[i] + a * table[j])
    return out


def main():
    root = Path(sys.argv[1])
    tables, real = [], []
    for path in sorted(root.rglob('*.wav')):
        x = load(path)
        if x is None: continue
        if len(x) == 16384: real.append((path.name, *ratio(x)))
        if len(x) % 2048 == 0 and len(x) // 2048 <= 256: tables.append(x.reshape(-1, 2048))
    serum = []
    for t in tables:
        if len(t) >= 8:
            serum += [ratio(t[:8].ravel()), ratio(t[np.linspace(0, len(t) - 1, 8).round().astype(int)].ravel())]
    rng = np.random.default_rng(2671)
    bank = lambda frames: np.round(np.array(frames)).astype(np.int64).ravel()
    waveedit = [ratio(bank([to256(f) for f in morph(t, 64)])) for t in tables if len(t) >= 2]
    unrelated = [[to256(tables[rng.integers(len(tables))][0]) for _ in range(64)] for _ in range(300)]
    waveedit += [ratio(bank(frames)) for frames in unrelated]
    offset = [ratio(bank([f + rng.uniform(-.05, .05) * np.abs(f).max() for f in frames])) for frames in unrelated]
    for name, value, is_serum in real:
        print(f'real 16384-sample table {name}: {value:.3f} -> {"Serum 8 x 2048" if is_serum else "WaveEdit 64 x 256"}')
    print(f'{sum(s for _, s in serum)}/{len(serum)} eight-frame Serum windows read as Serum '
          f'(lowest {min(v for v, _ in serum):.3f})')
    print(f'{sum(s for _, s in waveedit)}/{len(waveedit)} WaveEdit banks read as Serum '
          f'(highest {max(v for v, _ in waveedit):.3f})')
    print(f'{sum(s for _, s in offset)}/{len(offset)} WaveEdit banks with DC offsets read as Serum '
          f'(highest {max(v for v, _ in offset):.3f})')
    if not all(s for _, _, s in real) or any(s for _, s in waveedit + offset):
        sys.exit('FAIL')


if __name__ == '__main__':
    main()
