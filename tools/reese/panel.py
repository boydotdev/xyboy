#!/usr/bin/env python3
"""Writes machines/reese/panel.svg.fragment and preview.svg, Reese's artwork (tasks 2708, 2726).
Node and palette order match machines/reese/display.h / display.cpp.

    python3 tools/reese/panel.py
"""
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HIDDEN = 'transform="matrix(1 0 0 1 640 320)"'
P = 'reese'

# Palette, in display.cpp's order: (fill, stroke, stroke width).
PALETTE = [
    # Ribbons are drawn at scale 2, which doubles their stroke: 1 draws 2 px.
    ('#F0F0F0', '#F0F0F0', 1.25),  # kWhite: the beating pair, 2.5 px
    ('#8A8A8A', '#8A8A8A', 0.5),   # kGrey: the sub's dots
    ('#8A8A8A', '#8A8A8A', 2.5),   # kClamp: Squash
    ('#3C3C3C', '#3C3C3C', 1),     # kFade + 0..3: a source ribbon fading in with its level, 2 px
    ('#6A6A6A', '#6A6A6A', 1),
    ('#9A9A9A', '#9A9A9A', 1),
    ('#C8C8C8', '#C8C8C8', 1),
] + [
    # kSumInk + 0..5: the sum's edges at 2 px (clean) to 7 px (Drive's weight).
    ('#F0F0F0', '#F0F0F0', px / 2) for px in (2, 3, 4, 5, 6, 7)
]
# The ribbons' resting pose (the first frame replaces it): lane centre y and the
# out edge's saw (phase offset in cycles, height in px); the back edge runs a pixel
# below it. The partner saw (unused at rest) documents what the frame draws there.
RIBBONS = [
    (0, 'the beating pair: sharp out, flat back', 78, (0.06, 7.5), (-0.06, 7.5)),
    (1, 'the centre saw out, the octave-down saw back', 112, (0.0, 6), None),
    (2, 'the outer pair: sharp out, flat back', 44, (0.18, 4), (-0.18, 4)),
    (3, 'the sum after Grit and the dirt stage', 168, (0.0, 12), None),
]


def fmt(v):
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def saw(phase):
    """A saw rising from -1 to 1 over each cycle, its drop softened over 1/16 cycle."""
    p = phase % 1.0
    return 2 * p - 1 if p < 15 / 16 else 1 - 2 * (p - 15 / 16) * 16


def ribbon(index, comment, y, out_edge, back_edge):
    # 64 distinct points, x -63..63 path units (scale 2 on screen): 32 columns out
    # along one edge, 32 back along the other a pixel lower. The device's SVG parser
    # merges points that are too close and then never reshapes the outline
    # (task 2700, Viper), so every authored point is at least 1 px from every other.
    xs = [-63 + j * 126 / 31 for j in range(32)]
    taper = [min(1.0, min(j, 31 - j) / 5) for j in range(32)]

    def edge(spec, lift):
        if spec is None:
            return [lift for _ in xs]
        offset, height = spec
        # Two centre cycles across the window, half height in path units (half pixels).
        return [-saw(0.5 + offset + 2 * j / 31) * height / 2 * taper[j] + lift for j in range(32)]
    top = list(zip(xs, edge(out_edge, 0)))
    back = list(zip(xs, edge(out_edge, 2)))  # parallel at rest: crossing edges could meet
    pts = top + list(reversed(back))
    spacing = min(math.dist(a, b) for i, a in enumerate(pts) for b in pts[i + 1:])
    assert spacing >= 1, f'ribbon {index}: outline points {spacing} px apart: the device would merge them'
    d = 'M ' + ' L '.join(f'{fmt(x)} {fmt(v)}' for x, v in pts) + ' Z'
    fill, stroke, width = PALETTE[0 if index == 0 else 7 if index == 3 else 6]
    return (f'  <!-- Ribbon {index}: {comment}. -->\n'
            f'  <path id="{P}_node_{index}" transform="matrix(1 0 0 1 240 {y})" d="{d}" fill="none" '
            f'stroke="{stroke}" stroke-width="{fmt(width * 2)}"/>')


def main():
    out = [f'<g id="{P}_panel">']
    out.append('  <!-- Sub: grey dots of radius 1.5 on a sine across the whole width, behind the ribbons. -->')
    for i in range(4, 36):
        out.append(f'  <circle id="{P}_node_{i}" {HIDDEN} cx="0" cy="0" r="1.5" fill="#8A8A8A" stroke="#8A8A8A" stroke-width="0.5"/>')
    for spec in (RIBBONS[2], RIBBONS[1], RIBBONS[0], RIBBONS[3]):
        out.append(ribbon(*spec))
    out.append('  <!-- Squash: clamps, brackets 240 px wide with 8 px legs toward the sum. -->')
    for i in (36, 37):
        out.append(f'  <path id="{P}_node_{i}" {HIDDEN} d="M -120 8 L -120 0 L 120 0 L 120 8" fill="none" stroke="#8A8A8A" stroke-width="2.5"/>')
    out.append('  <!-- Palette: pair, grey, clamps, four fade steps, the sum\'s six weights. -->')
    for i, (fill, stroke, width) in enumerate(PALETTE):
        out.append(f'  <circle id="{P}_palette_{i}" transform="matrix(1 0 0 1 640 {120 + 4 * i})" cx="0" cy="0" r="1" '
                   f'fill="{fill}" stroke="{stroke}" stroke-width="{fmt(width)}"/>')
    out.append('</g>')
    fragment = '\n'.join(out) + '\n'
    (ROOT / 'machines/reese/panel.svg.fragment').write_text(fragment)
    (ROOT / 'machines/reese/preview.svg').write_text(
        '<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220">'
        '<rect width="480" height="220" fill="black"/>' + fragment + '</svg>\n')


if __name__ == '__main__':
    main()
