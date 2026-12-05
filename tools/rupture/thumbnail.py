#!/usr/bin/env python3
"""Writes machines/rupture/preview.svg, the builder's thumbnail, from a real display.cpp frame.

    OPEN_XY_SDK=... "$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3" tools/rupture/thumbnail.py

The pose: the defaults, two strikes on C2 (0.25 s and 1.05 s, the first released), seen
at 1.85 s: two bursts and their ringing tails on the paper, the nib still writing the
second. Every visible element is written in document order with its frame transform and
paint; hidden ones are dropped.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import common  # noqa: E402
import raster  # noqa: E402
import timeline  # noqa: E402


def num(v):
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def main():
    m = common.Machine(str(ROOT / 'machines/rupture'))
    records = timeline.Timeline(m.definition, 'length 1.85; 0.25 on C2; 0.8 off C2; 1.05 on C2').frames()
    host = m.host_frames(records)
    art = m.artwork()
    for fr, _ in host:
        art.apply(fr)
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220">'
           '<rect width="480" height="220" fill="black"/><g id="rupture_panel">']
    for el in art.elements:
        if el.id and el.id.startswith('rupture_palette_'):
            continue
        mm = raster.mul(el.parent_m, el.m)
        if mm[4] >= 600 and mm[5] >= 300:  # parked by hide()
            continue
        tf = f'matrix({" ".join(num(v) for v in mm)})'
        paint = f'fill="{el.fill}" stroke="{el.stroke}" stroke-width="{num(el.width)}"'
        if el.tag == 'path':
            d = ' '.join('M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in pts) + (' Z' if closed else '')
                         for pts, closed in el.subs)
            out.append(f'  <path transform="{tf}" d="{d}" {paint} stroke-linejoin="{el.join}"/>')
        elif el.tag == 'circle':
            out.append(f'  <circle transform="{tf}" cx="{num(el.cx)}" cy="{num(el.cy)}" r="{num(el.r)}" {paint}/>')
    out.append('</g></svg>')
    (ROOT / 'machines/rupture/preview.svg').write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
