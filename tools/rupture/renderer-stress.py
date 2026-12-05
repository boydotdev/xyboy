#!/usr/bin/env python3
"""Run Rupture's seismograph through the stock rasterizer (bin/check-stock-paths) at
parameter corners and seeded samples, with the paper full of history.

    OPEN_XY_SDK=... python3 tools/rupture/renderer-stress.py

The OP-XY's stock renderer stops drawing (the screen freezes on one frame) when a stroked
outline exhausts its 128-block raster limit; Maul did (task 2677). Rupture's trace strokes
three 64-point ribbons that zigzag hardest under a long Strike at full Tear and the
finest grain (Body x8), doubled by Hollow plus and thickest at full Heat (task 2716).
Corners: every Pattern x Tear (0, default, 1) x Body (x1, x8) x Hollow x Heat x Metal
x Strike (default, 1.2 s), plus 48 seeded samples. Each
case plays 2.5 s of retriggered notes so the paper fills, and the probe draws every 50th
frame (three a case: the paper a third, two thirds and fully written).
"""
import itertools
import os
import random
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
names = ['metal', 'tear', 'strike', 'heat', 'hollow', 'body', 'pattern', 'sub']
enum = {'hollow': 2, 'body': 6, 'pattern': 4}
cases = [(m, t, s, h, ho, b, p, .5) for p, t, b, ho, h, m, s in
         itertools.product(range(4), (0, .55, 1), (0, 5), (0, 1), (0, 1), (0, 1), (.4753, 1))]
rng = random.Random(2716)
cases += [(rng.random(), rng.random(), rng.random(), rng.random(), rng.randrange(2), rng.randrange(6),
           rng.randrange(4), rng.random()) for _ in range(48)]


def value(name, v):
    return (v + .5) / enum[name] if name in enum else v


length, batch_size = 2.5, 6
for start in range(0, len(cases), batch_size):
    batch = cases[start:start + batch_size]
    lines = [f'length {len(batch) * length}', 'fps 60']
    for i, case in enumerate(batch):
        at = i * length
        lines += [f'{at:.6f} off all'] + [f'{at:.6f} set {n} {value(n, v):.6f}' for n, v in zip(names, case)]
        for k in range(7):
            on = at + 0.02 + k * 0.35
            lines += [f'{on:.6f} on C2', f'{on + 0.3:.6f} off C2']
    env = dict(os.environ, PATH_VISIBLE='1', PATH_EVERY='50')
    with tempfile.TemporaryFile(mode='w+') as log:
        result = subprocess.run([str(root / 'bin/check-stock-paths'), 'machines/rupture', '; '.join(lines)],
                                cwd=root, env=env, stdout=log, stderr=subprocess.STDOUT)
        log.seek(0)
        output = log.read()
    if result.returncode:
        print(f'Failed parameter cases {start}..{start + len(batch) - 1}\n{output[-3000:]}')
        raise SystemExit(result.returncode)
    print(f'Passed {start + len(batch)}/{len(cases)} parameter cases', flush=True)
