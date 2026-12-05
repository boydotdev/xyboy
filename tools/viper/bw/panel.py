#!/usr/bin/env python3
"""Writes machines/viper/panel.svg.fragment for the black-and-white Shard storm screen (task 2731 spec,
docs/plans/2729-viper-bw-screen.md). Replaces tools/viper/panel.py's Build 7 artwork; node order matches
the spec's display.cpp.

    python3 tools/viper/bw/panel.py            # writes the fragment
    python3 tools/viper/bw/panel.py --check    # only asserts the layout

Every element is a fixed closed outline that display.cpp only moves, scales, turns and repaints
(no mutable paths). The shapes are Build 7's (tools/viper/panel.py): facets and the head are kites
pointing right, towards the head. The palette is four greys x four stroke weights: Drive picks the
weight bank, so everything thickens with it; the grey within a bank is the depth or the noise.
"""
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HIDDEN = 'transform="matrix(1 0 0 1 640 320)"'
STATIONS = 12

GREYS = ['#5C5C5C', '#8C8C8C', '#C2C2C2', '#F4F4F4']   # shade 0..3: g3, g2, g1, white (neutral: no hue, #2733)
WEIGHTS = [1.0, 2.0, 3.2, 4.6]                          # bank 0..3 (Drive >> 14), px at node scale 1
PALETTE = [(g, g, w) for w in WEIGHTS for g in GREYS]  # index = 4 * bank + shade
assert len(PALETTE) == 16

FACET = [(17, 0), (0, -13), (-10, 0), (0, 13)]   # a station's facet at scale 1 (27 px long)
SPARK = [(8, 0), (0, -5), (-5, 0), (0, 5)]       # a shard / crown shard
HEAD = [(34, 0), (2, -21), (-12, 0), (2, 21)]    # the arrow head (46 px long)

# Node indices (the spec's table).
SHARD0, CROWN0, FACET0, FLARE, HEADN, CORE, COUNT = 0, 72, 78, 90, 91, 92, 93


def outline(pts):
    spacing = min(math.dist(a, b) for i, a in enumerate(pts) for b in pts[i + 1:])
    assert spacing >= 1, f'outline points {spacing} px apart: the device would merge them'
    return 'M ' + ' L '.join(f'{fmt(x)} {fmt(y)}' for x, y in pts) + ' Z'


def fmt(v):
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def node(prefix, index, pts, fill, stroke, width):
    return (f'<path id="{prefix}_node_{index}" {HIDDEN} d="{outline(pts)}" fill="{fill}" '
            f'stroke="{stroke}" stroke-width="{width}" stroke-linejoin="miter"/>')


def build():
    p = 'viper'
    out = [f'<g id="{p}_panel">']
    i = 0
    # 0-71: shards, drawn behind everything. Index = 24 * ring + 12 * side + station
    # (ring 0 nearest the ribbon, side 0 above, 1 below).
    for _ in range(72):
        out.append(node(p, i, SPARK, GREYS[2], GREYS[2], WEIGHTS[0])); i += 1
    # 72-77: the head's crown, 72 + 2 * ring + side.
    for _ in range(6):
        out.append(node(p, i, SPARK, GREYS[3], GREYS[3], WEIGHTS[0])); i += 1
    # 78-89: the twelve facets, tail (78) to neck (89).
    # Every third (k % 3 == 2) is solid: the device only fills artwork authored with a fill.
    for k in range(STATIONS):
        out.append(node(p, i, FACET, GREYS[2] if k % 3 == 2 else 'none', GREYS[2], WEIGHTS[0])); i += 1
    # 90 the attack flare (outline), 91 the head (outline), 92 its core (filled).
    out.append(node(p, i, HEAD, 'none', GREYS[3], WEIGHTS[0])); i += 1
    out.append(node(p, i, HEAD, 'none', GREYS[3], WEIGHTS[0])); i += 1
    out.append(node(p, i, HEAD, GREYS[3], GREYS[3], WEIGHTS[0])); i += 1
    assert i == COUNT
    for k, (fill, stroke, width) in enumerate(PALETTE):
        out.append(f'<circle id="{p}_palette_{k}" cx="640" cy="{k * 4}" r="1" fill="{fill}" stroke="{stroke}" stroke-width="{width}"/>')
    out.append('</g>')
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    text = build()
    target = ROOT / 'machines/viper/panel.svg.fragment'
    if '--check' in sys.argv:
        assert target.read_text() == text, 'panel.svg.fragment is stale; regenerate it'
    else:
        target.write_text(text)
    print(f'{COUNT} nodes, 0 paths, {len(PALETTE)} palette entries')
