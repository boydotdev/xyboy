"""Bake tools/screens frame renders into simulator clips: one vertical PNG strip per machine
(480 x 220*N, lossless) plus clips.json. The browser simulator converts them to RGB565 and
streams them through the real protocol encoder.

usage: bake_clips.py OUT_DIR MACHINE=FRAMES_DIR[:START|auto:COUNT:STRIDE] ...
FRAMES_DIR holds tools/screens `frames` PNGs (f0000.png ...); @2x files are ignored."""
import json, sys
import numpy as np
from pathlib import Path
from PIL import Image

out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
index = []
for arg in sys.argv[2:]:
    name, spec = arg.split('=', 1)
    parts = spec.split(':')
    src = Path(parts[0]); start, count, stride = (parts[1:] + ['0', '120', '1'][len(parts) - 1:])[:3]
    count, stride = int(count), int(stride)
    every = sorted(f for f in src.glob('f*.png') if '@2x' not in f.name)
    if start == 'auto':   # the busiest window: most changed pixels, so the clip shows the machine moving
        imgs = [np.asarray(Image.open(f).convert('RGB')) for f in every]
        moved = np.array([0] + [int((imgs[i] != imgs[i - 1]).any(axis=2).sum()) for i in range(1, len(imgs))])
        span = count * stride
        start = int(np.argmax([moved[i:i + span].sum() for i in range(max(1, len(imgs) - span))]))
    files = every[int(start)::stride][:count]
    strip = Image.new('RGB', (480, 220 * len(files)))
    for i, f in enumerate(files):
        im = Image.open(f).convert('RGB')
        assert im.size == (480, 220), (f, im.size)
        strip.paste(im, (0, 220 * i))
    # Quantise to RGB565 (what the device holds), then store as an exact palette PNG when the
    # clip has <= 256 RGB565 colours; otherwise (antialiased gradients) adaptively.
    a = np.asarray(strip).astype(np.uint16)
    q = np.stack([(a[..., 0] >> 3) << 3 | a[..., 0] >> 5, (a[..., 1] >> 2) << 2 | a[..., 1] >> 6,
                  (a[..., 2] >> 3) << 3 | a[..., 2] >> 5], -1).astype(np.uint8)
    colours, inverse = np.unique(q.reshape(-1, 3), axis=0, return_inverse=True)
    exact = len(colours) <= 256
    if exact:
        img = Image.fromarray(inverse.reshape(q.shape[:2]).astype(np.uint8), 'P')
        img.putpalette(colours.flatten().tolist())
    else:
        img = Image.fromarray(q).quantize(256, method=Image.Quantize.MAXCOVERAGE, dither=Image.Dither.NONE)
    path = out / f'{name}.png'
    img.save(path, optimize=True)
    fps = 60.06 / stride
    index.append({'id': name, 'file': path.name, 'frames': len(files), 'fps': round(fps, 2), 'exact565': exact, 'source_start': int(start)})
    print(name, len(files), len(colours), exact, path.stat().st_size)
(out / 'clips.json').write_text(json.dumps(index, indent=1) + '\n')
