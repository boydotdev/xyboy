#!/usr/bin/env python3
"""Transfer artwork: graticule, four tracer age bands and a leading dot."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
HIDDEN='transform="matrix(1 0 0 1 640 320)"'

def artwork():
    out=['<g id="lab808_panel">']
    # Closed subpaths keep the stock polygon probe applicable to all paths.
    for d in ['M 120 121 L 360 121 Z','M 240 25 L 240 217 Z']:
        out.append(f'<path d="{d}" fill="none" stroke="#161616" stroke-width="1"/>')
    for r in [44,88]:
        out.append(f'<circle cx="240" cy="121" r="{r}" fill="none" stroke="#161616" stroke-width="1"/>')
    for i in range(-4,5):
        for d in [f'M {240+i*22} 118 L {240+i*22} 124 Z',f'M 237 {121+i*22} L 243 {121+i*22} Z']:
            out.append(f'<path d="{d}" fill="none" stroke="#262626" stroke-width="1"/>')
    # Author 64 well-spaced points: close points are merged by the device SVG parser.
    d='M '+' L '.join(f'{j-32} {j%2}' for j in range(64))+' Z'
    for i in [3,2,1,0]:
        out.append(f'<path id="lab808_node_{i}" {HIDDEN} d="{d}" fill="none" stroke="#F0F0F0" stroke-width="1" stroke-linejoin="bevel"/>')
    out.append(f'<circle id="lab808_node_4" {HIDDEN} cx="0" cy="0" r="2.6" fill="#F0F0F0" stroke="none"/>')
    for i,(c,w) in enumerate([('#F0F0F0',1),('#E77D51',1),('#A9A9A9',1),('#707070',1),('#4A4A4A',1)]):
        out.append(f'<circle id="lab808_palette_{i}" cx="640" cy="{100+4*i}" r="1" fill="{c}" stroke="{c}" stroke-width="{w}" stroke-linejoin="bevel"/>')
    return '\n'.join(out+['</g>',''])

if __name__=='__main__':
    (ROOT/'machines/lab808/panel.svg.fragment').write_text(artwork())
