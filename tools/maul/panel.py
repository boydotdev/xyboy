#!/usr/bin/env python3
"""Writes machines/maul/panel.svg.fragment, Maul's artwork (task 2680).

The node numbers and the aspect table match machines/maul/display.cpp. The
document order is the drawing order (later elements draw over earlier ones):

  backdrop (unbound) . ring outer halves 5..24 (lit) . ring inner halves
  25..44 (backdrop colour) . the truss, paths 0 and 1 . dark flecks 45..56 .
  light flecks 57..68 . eyes 69, 70 . lids 71, 72 . LED rows (unbound) . slab,
  path 2 . strip, path 3 . playhead 4 . palette

    python3 tools/maul/panel.py [--look flat|stage|mono] [--out FILE]   (flat is the shipped look)
"""
import argparse
import math
from pathlib import Path

# Looks: backdrop, panels, LED rows (None = no rows).
LOOKS = {
    'stage': ('#0B0C26', '#D9D5FF', True),   # Feed Me's rig: lavender LED panels on navy
    'flat': ('#0B0C26', '#D9D5FF', False),
    'mono': ('#000000', '#F0F0F0', False),
}
HEAT, EYE, WHITE, GREY = '#FF6A1F', '#FFB52E', '#F0F0F0', '#8A8A8A'
# The ring's half-ellipses: semi-axis 150 px wide, depth = aspect (Q12) x 150.
ASPECTS = [328, 370, 418, 471, 532, 601, 678, 765, 864, 975, 1101, 1243, 1403, 1584, 1788, 2018, 2278, 2572, 2903, 3277]
HALF = 150
# The truss's eight stroke widths (x node scale 2 on screen).
TRUSS = [1.75, 2.25, 2.75, 3.5, 4.25, 5.25, 6.5, 8]
POINTS = 64
PARK = 'matrix(1 0 0 1 640 320)'


def num(v):
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def path(i, pts, fill, stroke, width, park=PARK, join=False):
    d = 'M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in pts) + ' Z'
    extra = ' stroke-linejoin="round"' if join else ''
    return f'  <path id="maul_node_{i}" transform="{park}" d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{num(width)}"{extra}/>'


def outline(i, stroke, width, at, join=False):
    """A mutable outline: exactly POINTS distinct points, no fill."""
    pts = [(-40 + 80 * k / 31, 0) for k in range(32)] + [(40 - 80 * k / 31, 0.5) for k in range(32)]
    d = 'M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in pts) + ' Z'
    extra = ' stroke-linejoin="bevel"' if join else ''
    return f'  <path id="maul_node_{i}" transform="matrix(1 0 0 1 {at[0]} {at[1]})" d="{d}" fill="none" stroke="{stroke}" stroke-width="{num(width)}"{extra}/>'


def half_ellipse(aspect):
    """The lower half of an ellipse, its flat top on the origin (y grows down)."""
    depth = HALF * aspect / 4096
    return [(HALF * math.cos(math.radians(a)), depth * math.sin(math.radians(a))) for a in range(0, 181, 3)]


def build(look):
    back, lit, rows = LOOKS[look]
    out = ['<g id="maul_panel">',
           '  <!-- Backdrop: the stage dark under the header (static). -->',
           f'  <path d="M0 20 L480 20 L480 220 L0 220 Z" fill="{back}" stroke="none"/>',
           '  <!-- The ring: lit outer halves, then inner halves in the backdrop colour (two neighbouring aspects each).',
           '       Fill only, painted as authored: a same-colour stroke doubled the stock raster cost. -->']
    for k, a in enumerate(ASPECTS):
        out.append(path(5 + k, half_ellipse(a), lit, 'none', 0))
    for k, a in enumerate(ASPECTS):
        out.append(path(25 + k, half_ellipse(a), back, 'none', 0))
    out.append('  <!-- The truss: bevel joins avoid stock miter/round expansion at reversals. -->')
    out.append(outline(0, back, TRUSS[3], (120, 100), join=True))
    out.append(outline(1, back, TRUSS[3], (360, 100), join=True))
    out.append('  <!-- Crush: small dark/light pixel flecks, parked while silent. -->')
    for i in range(12):
        out.append(path(45 + i, [(-4, -4), (4, -4), (4, 4), (-4, 4)], back, 'none', 0))
    for i in range(12):
        out.append(path(57 + i, [(-4, -4), (4, -4), (4, 4), (-4, 4)], WHITE, 'none', 0))
    out.append('  <!-- Eyes (left points right, to the nose) and their lids: the eye\'s own shape in the backdrop colour. -->')
    left = [(-26, -13.6), (-26, 5.4), (26, 13.7)]
    right = [(-x, y) for x, y in left]
    out.append(path(69, left, EYE, 'none', 0))
    out.append(path(70, right, EYE, 'none', 0))
    out.append(path(71, left, back, 'none', 0))
    out.append(path(72, right, back, 'none', 0))
    if rows:
        out.append('  <!-- LED rows: a dark pixel row every 4 px over the rig (static). -->')
        d = ' '.join(f'M0 {y} L480 {y} L480 {y + 1} L0 {y + 1} Z' for y in range(23, 169, 4))
        out.append(f'  <path d="{d}" fill="{back}" stroke="{back}" stroke-width="0.25"/>')
    out.append('  <!-- The sub\'s slab, the chew strip and its playhead (family pieces). -->')
    out.append(outline(2, GREY, 1, (240, 178)))
    out.append(outline(3, GREY, 1, (240, 211)))
    out.append(f'  <circle id="maul_node_4" transform="{PARK}" cx="0" cy="0" r="3.5" fill="{WHITE}" stroke="{WHITE}" stroke-width="0.5"/>')
    pal = [(lit, 0.5), (back, 0.5), (HEAT, 0.5), (EYE, 0.5), (WHITE, 0.5), (WHITE, 1), (GREY, 1), (GREY, 0.5)]
    pal += [(back, w) for w in TRUSS]
    out.append('  <!-- Palette: panels, backdrop, heat, eyes, white, slab lit, grey line, grey dot, truss widths x8. -->')
    for i, (c, w) in enumerate(pal):
        # Selecting a donor replaces the whole stock stroke record, including
        # its join. Both miter and round expansion at near-reversals can
        # exhaust the stock rasterizer's 128-block limit. Use bounded bevels.
        join = ' stroke-linejoin="bevel"' if i >= 8 else ''
        out.append(f'  <circle id="maul_palette_{i}" transform="matrix(1 0 0 1 640 120)" cx="0" cy="0" r="1" fill="{c}" stroke="{c}" stroke-width="{num(w)}"{join}/>')
    out.append('</g>')
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--look', default='flat', choices=sorted(LOOKS))
    p.add_argument('--out', default=str(Path(__file__).resolve().parents[2] / 'machines/maul/panel.svg.fragment'))
    a = p.parse_args()
    Path(a.out).write_text(build(a.look))
