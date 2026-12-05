#!/usr/bin/env python3
"""Writes machines/spectral/preview.svg, the builder's thumbnail, from a real display.cpp frame.

    OPEN_XY_SDK=... "$OPXY_PYTHON" machines/spectral/tests/fixtures.py WORK/samples
    OPEN_XY_SDK=... "$OPXY_PYTHON" machines/spectral/tests/render.py WORK
    OPEN_XY_SDK=... "$OPXY_PYTHON" tools/spectral/thumbnail.py WORK

The pose is render.py's Dry Source frame (dry-source.png: the rim source, C4, a note held).
The host screen tools can't build a sample machine, so this decodes the frames render.py
wrote with the machine's real display(). Every visible element is written in document
order with its frame transform and paint; hidden ones and texts are dropped (as Maul's).
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import raster  # noqa: E402

FRAME = 15  # the frame render.py saves as dry-source.png


def num(v):
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def main():
    work = Path(sys.argv[1]).resolve()
    machine = ROOT / 'machines/spectral'
    definition = json.loads((machine / 'definition.json').read_text())
    d = definition['resources']['display']
    size = raster.layout(d)['frame_bytes']
    blob = (work / 'dry-source.frames').read_bytes()
    art = raster.Artwork(machine, definition)
    for n in range(FRAME + 1):
        art.apply(raster.Decoded(d, blob[n * size:(n + 1) * size]))
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220">'
           '<rect width="480" height="220" fill="black"/><g id="spectral_panel">']
    for el in art.elements:
        if el.id and el.id.startswith('spectral_palette_'):
            continue
        mm = raster.mul(el.parent_m, el.m)
        if mm[4] >= 600 and mm[5] >= 300:  # parked by hide()
            continue
        tf = f'matrix({" ".join(num(v) for v in mm)})'
        paint = f'fill="{el.fill}" stroke="{el.stroke}" stroke-width="{num(el.width)}"'
        if el.tag == 'path':
            d_ = ' '.join('M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in pts) + (' Z' if closed else '')
                          for pts, closed in el.subs)
            out.append(f'  <path transform="{tf}" d="{d_}" {paint} stroke-linejoin="{el.join}"/>')
        elif el.tag == 'circle':
            out.append(f'  <circle transform="{tf}" cx="{num(el.cx)}" cy="{num(el.cy)}" r="{num(el.r)}" {paint}/>')
    out.append('</g></svg>')
    (machine / 'preview.svg').write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
