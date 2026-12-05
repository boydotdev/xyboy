#!/usr/bin/env python3
"""Writes machines/wavefile/preview.svg, the builder's thumbnail, from a real display.cpp frame.

    OPEN_XY_SDK=... "$OPXY_PYTHON" tools/wavefile/thumbnail.py --wav TABLE.wav --scratch PRIVATE_DIR

The table goes through Wavefile's own preparation and display (review.py's proxy: the file's
basename is the corner name). The pose: Init with Position at 0.65, a note held from 0.1 s
for 0.5 s, so the stack stands lifted with the bright slice partway back. The thumbnail in
the repo used tools/wavestack/test_table.py's table saved as "Talking Saw.wav".
"""
import argparse
from pathlib import Path
import sys

import review  # noqa: E402  (puts tools/screens on the path)
import raster  # noqa: E402
import timeline  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
FONT = "UniversNextPro-Light, 'Univers Next Pro', sans-serif"


def num(v):
    s = f'{v:.3f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--wav', required=True, type=Path)
    ap.add_argument('--scratch', required=True, type=Path)
    ap.add_argument('--out', type=Path, default=ROOT / 'machines/wavefile/preview.svg')
    args = ap.parse_args()
    m, _ = review.proxy(args.wav, args.scratch, 'ready')
    records = timeline.Timeline(m.definition, 'length 0.6; preset Init; 0 set position 0.65; 0.1 on C3').frames()
    art = m.artwork()
    for fr, _ in m.host_frames(records):
        art.apply(fr)
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220">'
           '<rect width="480" height="220" fill="black"/><g id="wavefile_panel">']
    for el in art.elements:
        if el.id and el.id.startswith('wavefile_palette_'):
            continue
        mm = raster.mul(el.parent_m, el.m)
        if mm[4] >= 600 and mm[5] >= 300:  # parked by hide()
            continue
        tf = f'matrix({" ".join(num(v) for v in mm)})'
        if el.tag == 'text':
            if el.text:
                out.append(f'  <text transform="{tf}" fill="{el.fill}" font-family="{FONT}" '
                           f'font-size="{num(el.size)}px">{el.text}</text>')
            continue
        paint = f'fill="{el.fill}" stroke="{el.stroke}" stroke-width="{num(el.width)}"'
        if el.tag == 'path':
            d = ' '.join('M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in pts) + (' Z' if closed else '')
                         for pts, closed in el.subs)
            out.append(f'  <path transform="{tf}" d="{d}" {paint} stroke-linejoin="{el.join}"/>')
        elif el.tag == 'circle':
            out.append(f'  <circle transform="{tf}" cx="{num(el.cx)}" cy="{num(el.cy)}" r="{num(el.r)}" {paint}/>')
    out.append('</g></svg>')
    args.out.write_text('\n'.join(out) + '\n')
    print(args.out)


if __name__ == '__main__':
    sys.exit(main())
