#!/usr/bin/env python3
"""Bake mirror benchmark input from the real tools/screens display callbacks.

OPEN_XY_SDK=/path/to/sdk SCREENS_WORK=/private/work PYTHON benchmark_frames.py --out DIR
Writes N x 480x224 RGB565 LE in glass order, for bin/cycles-mirror --frames DIR.
The 220 visible rows sit at y=2; the four hidden rows are black, as in vectors.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import subprocess
import tempfile

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import common
import timeline
import build
import raster

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--out', type=Path, required=True)
parser.add_argument('--seconds', type=float, default=2)
parser.add_argument('machines', nargs='*', default=['wavestack', 'wavefile', 'maul', 'rupture', 'hoover', 'reese'])
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)
manifest = {}
for name in args.machines:
    machine = common.Machine(ROOT / 'machines' / name)
    # Held-note motion plus a slow position sweep on the two flipbooks. Real callback,
    # artwork, retained path keys and stock-style headers, through tools/screens.
    events = (f'length {args.seconds}; 0.1 on C2; 0.5 off all; 0.6 on E2; '
              '1.0 off all; 1.1 on C2; 1.5 off all; 1.6 on G2;')
    if name in ('wavestack', 'wavefile', 'spectral'):
        events += f' 0-{args.seconds} ramp position 0 1;'
    records = timeline.Timeline(machine.definition, events).frames()
    if name in ('wavefile', 'spectral'):
        # tools/screens' synth harness has no SampleInput. Supply its same record
        # stream to the actual sample callback with a prepared source: Wavefile's
        # factory Shapes bank, Spectral's analysis of a generated bell (#2742).
        with tempfile.TemporaryDirectory(dir=args.out) as temp:
            temp = Path(temp)
            binary = temp / name
            subprocess.run(['clang++', '-std=c++17', '-O2', '-Wall', '-I' + str(build.sdk_root() / 'sdk/include'),
                            '-I' + str(machine.folder), str(Path(__file__).with_name(f'benchmark_{name}.cpp')),
                            '-o', str(binary)], check=True)
            (temp / 'stream').write_bytes(timeline.stream(records))
            subprocess.run([str(binary), str(temp / 'stream'), str(temp / 'frames')], check=True)
            frames = raster.read_frames(temp / 'frames', machine.display)
    else:
        frames = machine.host_frames(records)
    images, art = common.render_all(machine, records, frames)
    path = args.out / f'{name}.565'
    with path.open('wb') as out:
        for image in images:
            rgb = np.asarray(image.resize((480, 220), Image.Resampling.LANCZOS), dtype=np.uint16)
            pixels = np.zeros((224, 480), dtype='<u2')
            pixels[2:222] = ((rgb[:, :, 0] >> 3) << 11) | ((rgb[:, :, 1] >> 2) << 5) | (rgb[:, :, 2] >> 3)
            out.write(pixels.tobytes())
    manifest[name] = dict(frames=len(images), timeline=events, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                          warnings=sorted(art.warnings))
    print(name, len(images), manifest[name]['sha256'], flush=True)
(args.out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
