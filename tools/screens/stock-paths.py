"""Export retained polygon paths for the stock-rasterizer probe (not SVG parsing)."""
import json
import os
import sys
import math
from common import Machine
from timeline import Timeline
from raster import mul, apply

m = Machine(sys.argv[1])
records = Timeline(m.definition, sys.argv[2] if len(sys.argv) > 2 else 'length 0.02').frames()
frames = m.host_frames(records)
art = m.artwork()
out = []
# PATH_EVERY=N probes only every Nth frame (the last of each N), so a long run-up
# (a scrolling history filling up) costs the probe's arena nothing until it counts.
every = int(os.environ.get('PATH_EVERY', '1'))
for index, (frame, _) in enumerate(frames):
    art.apply(frame)
    if index % every != every - 1:
        continue
    for el in art.elements:
        if el.tag != 'path':
            continue
        for pts, closed in el.subs:
            if not closed:
                raise SystemExit(f'{el.id}: probe supports closed polygon paths only')
            matrix = mul(el.parent_m, el.m)
            if os.environ.get('PATH_VISIBLE'):
                world = [apply(matrix, x, y) for x, y in pts]
                margin = el.width * math.hypot(matrix[0], matrix[1])
                if (max(p[0] for p in world) + margin < 0 or min(p[0] for p in world) - margin >= 480
                        or max(p[1] for p in world) + margin < 0 or min(p[1] for p in world) - margin >= 224):
                    continue
            out.append({'id': f'{index}:{el.id}', 'points': pts, 'matrix': matrix,
                        'join': {'miter': 0, 'round': 1, 'bevel': 2}[el.join],
                        'width': el.width if el.stroke not in (None, 'none') else 0,
                        'fill': el.fill not in (None, 'none')})
print(json.dumps(out))
