#!/usr/bin/env python3
"""Writes machines/hoover/preview.svg, the builder's thumbnail, from a real display.cpp frame.

    OPEN_XY_SDK=... "$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3" tools/hoover/thumbnail.py

The pose: Mentasm, a note held from 0.3 s at 0.9 s: a bright current row in front
of the perspective field's dimmer history. Every visible element is written in document
order with its frame transform and paint; hidden ones are dropped.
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
    m = common.Machine(str(ROOT / 'machines/hoover'))
    records = timeline.Timeline(m.definition, 'length 0.9; preset Mentasm; 0.3 on C2').frames()
    host = m.host_frames(records)
    art = m.artwork()
    for fr, _ in host:
        art.apply(fr)
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220">'
           '<rect width="480" height="220" fill="black"/><g id="hoover_panel">']
    for el in art.elements:
        if el.id and el.id.startswith('hoover_palette_'):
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
    (ROOT / 'machines/hoover/preview.svg').write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
