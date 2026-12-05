#!/usr/bin/env python3
"""Writes machines/rupture/panel.svg.fragment, Rupture's seismograph artwork (task 2716).

The node numbers match machines/rupture/display.h. Document order is drawing order:

  paper grid: horizontal rules 6..12, scrolling time lines 13..20 . the trace,
  paths 0..2 (oldest to newest) . the pen arm, path 3 . pivot 4 . nib 5 . palette

    python3 tools/rupture/panel.py

Mutable paths are authored as flat ribbons whose 64 points are all at least
1.9 units apart: the stock SVG parser merges points that sit too close
(task 2700), and a merged outline never reshapes on the device.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MID = 121          # the paper's centre line (display.cpp kMidY)
PEN_X, PIVOT_X = 380, 468
INK, HEAT, GREY = '#F0F0F0', '#FF6A1F', '#8A8A8A'
RULE, CENTRE, TIME = '#1C1C1C', '#3A3A3A', '#222222'
PARK = 'matrix(1 0 0 1 640 320)'


def num(v):
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def ribbon(x0, x1, height=1.0):
    """32 points out along y=0 and 32 back at y=height: a closed, flat, stroke-only ribbon."""
    xs = [x0 + (x1 - x0) * i / 31 for i in range(32)]
    pts = [(x, 0) for x in xs] + [(x, height) for x in reversed(xs)]
    return 'M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in pts) + ' Z'


def rect(x0, y0, x1, y1):
    return f'M{num(x0)} {num(y0)} L{num(x1)} {num(y0)} L{num(x1)} {num(y1)} L{num(x0)} {num(y1)} Z'


def main():
    out = ['<g id="rupture_panel">',
           '  <!-- Paper: horizontal rules (centre line brighter), then the time lines that scroll with it. -->']
    for i, dy in enumerate((0, -26, 26, -52, 52, -78, 78)):
        colour = CENTRE if dy == 0 else RULE
        out.append(f'  <path id="rupture_node_{6 + i}" transform="matrix(1 0 0 1 240 {MID + dy})" '
                   f'd="{rect(-240, -0.5, 240, 0.5)}" fill="{colour}" stroke="{colour}" stroke-width="0"/>')
    for i in range(8):
        out.append(f'  <path id="rupture_node_{13 + i}" transform="{PARK}" d="{rect(-0.5, -78, 0.5, 78)}" '
                   f'fill="{TIME}" stroke="{TIME}" stroke-width="0"/>')
    out.append('  <!-- The trace: three ribbons of 31 samples, oldest first, drawn at scale 2 by the frame. -->')
    for i, cx in enumerate((80, 200, 320)):
        out.append(f'  <path id="rupture_node_{i}" transform="matrix(1 0 0 1 {cx} {MID})" d="{ribbon(-30, 30, 1)}" '
                   f'fill="none" stroke="{INK}" stroke-width="0.75" stroke-linejoin="bevel"/>')
    out.append('  <!-- The pen arm, from its pivot to the nib, scaled 2 by the frame. -->')
    out.append(f'  <path id="rupture_node_3" transform="matrix(1 0 0 1 {PIVOT_X} {MID})" '
               f'd="{ribbon(-(PIVOT_X - PEN_X) / 2, 0, 0.75)}" fill="none" stroke="{GREY}" stroke-width="1" stroke-linejoin="bevel"/>')
    out.append(f'  <circle id="rupture_node_4" transform="matrix(1 0 0 1 {PIVOT_X} {MID})" cx="0" cy="0" r="6" '
               f'fill="{GREY}" stroke="{GREY}" stroke-width="0.5"/>')
    out.append(f'  <circle id="rupture_node_5" transform="matrix(1 0 0 1 {PEN_X} {MID})" cx="0" cy="0" r="3.5" '
               f'fill="{INK}" stroke="{INK}" stroke-width="0.5"/>')
    out.append('  <!-- Palette, parked off screen: ink, hot ink, warm ink, arm, nib, hot nib, ember ink, spare. -->')
    palette = [(INK, 0.75), (HEAT, 1.25), (HEAT, 0.75), (GREY, 1), (INK, 0.5), (HEAT, 0.5), (HEAT, 1.0), (GREY, 0.5)]
    for i, (colour, width) in enumerate(palette):
        out.append(f'  <circle id="rupture_palette_{i}" transform="matrix(1 0 0 1 640 120)" cx="0" cy="0" r="1" '
                   f'fill="{colour}" stroke="{colour}" stroke-width="{num(width)}" stroke-linejoin="bevel"/>')
    out.append('</g>')
    (ROOT / 'machines/rupture/panel.svg.fragment').write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
