#!/usr/bin/env python3
"""Probe Shard storm's polygons through the stock rasterizer, including its thickest strokes.

OPEN_XY_SDK=... python3 tools/viper/renderer-stress.py --out PRIVATE/report.json
All 576 original parameter cases plus dark/bright eight-note chord corners. Every frame's
polygon preparation, fill, stroke and blit cycles must total less than 6.66M. This does not
include SVG parsing, cache lifetime or OS scheduling. Four-case batches bound the probe arena.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import itertools
import json
import os
import random
import re
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[2]
names = ['wave', 'buzz', 'mod', 'drive', 'tone', 'floor', 'rate', 'filter']
cases = [(w, 1, m, d, .5, f, .6, s) for w, d, s, m, f in
         itertools.product((0, .2, .3333, .5, .6667, .85, 1), (0, .35, .7, 1), (0, .6, 1), (0, 1), (0, 1))]
rng = random.Random(2700)
cases += [tuple(rng.random() for _ in names) for _ in range(240)]
cases += [(w, 1, 1, 1, t, 1, .6, 1) for w, t in itertools.product((0, 1), (0, 1))]


def probe(start):
    batch = cases[start:start + 4]
    lines = [f'length {len(batch) * 7 / 60}', 'fps 60']
    for i, case in enumerate(batch):
        at = max(0, i * 7 / 60 - 1e-9)
        lines += [f'{at:.12f} set {n} {v}' for n, v in zip(names, case)]
        gesture = 'on C2 E2 G2 B2 C3 E3 G3 B3' if start >= 576 else ('on C2' if i % 2 else 'off all')
        lines.append(f'{at:.12f} {gesture}')
    result = subprocess.run([str(root / 'bin/check-stock-paths'), 'machines/viper', '; '.join(lines)],
                            cwd=root, env=dict(os.environ, PATH_VISIBLE='1'), capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(f'Failed cases {start}..{start + len(batch) - 1}\n{result.stdout[-3000:]}\n{result.stderr}')
    totals = {}
    for frame, cycles in re.findall(r'^path (\d+):\S+ (?:prepare|fill|fill-blit|stroke|stroke-blit) (\d+)', result.stdout, re.M):
        totals[int(frame)] = totals.get(int(frame), 0) + int(cycles)
    assert len(totals) == 28, (start, len(totals))
    assert max(totals.values()) < 6660000, (start, max(totals.values()))
    return dict(first_case=start, cases=len(batch), frame_cycles=totals, peak=max(totals.values()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for result in pool.map(probe, range(0, len(cases), 4)):
            results.append(result)
            print(f'Passed {result["first_case"] + result["cases"]}/{len(cases)} cases; peak {result["peak"]:,}', flush=True)
    cycles = [c for r in results for c in r['frame_cycles'].values()]
    report = dict(cases=len(cases), frames=len(cycles), peak=max(cycles), mean=round(sum(cycles) / len(cycles)), batches=results)
    if args.out:
        args.out.write_text(json.dumps(report, indent=2) + '\n')
    print(f'PASS: {len(cases)} cases, {len(cycles)} frames; peak {max(cycles):,} / 6,660,000 cycles')


if __name__ == '__main__':
    main()
