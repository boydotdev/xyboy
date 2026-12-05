"""Writes machines/wavestack/panel.svg.fragment: Wavestack's screen artwork.

    python3 tools/wavestack/panel.py

The elements are display.cpp's nodes, in drawing order (back to front); their
authored places are only the pose before the first frame. Geometry mirrors the
constants at the top of display.cpp.
"""
from pathlib import Path

OUT = Path(__file__).resolve().parents[2] / 'machines/wavestack/panel.svg.fragment'
FONT = 'UniversNextPro-Light'
CX, CY, HALF = 248, 112, 124
STRIP_LEFT, STRIP_WIDTH, STRIP_Y, CURSOR_Y = 32, 416, 196, 210
LANE_LEFT, LANE_WIDTH, LANE_TOP, LANE_HEIGHT = 40, 400, 172, 34
LID_OPEN = 30
DOTS, FIRST_DOT, BEADS, FIRST_BEAD = 176, 4, 20, 180
LID, CURSOR, PLAYHEAD, START_TICK, RAIL_OPEN, RAIL_CLOSED = 200, 201, 202, 203, 204, 205
WHITE, GREY, BLUE = '#F2F1EC', '#8C8B86', '#3A7BFF'
# Palette (display.cpp): the cycle, its stems, the copies near/mid/far, the strip's
# dots, lit, the filter LFO's blue, quiet structure, the fixed sub. (colour, stroke width)
# 10-12 are the dots' fill-only lit, blue and grey; the strip's dot (5) and the sub's bead (9) are fill-only.
PALETTE = [(WHITE, 1.75), (GREY, 0.75), (GREY, 1), ('#62615D', 1), ('#42413E', 1), ('#5E5D59', 0),
           (WHITE, 0.5), (BLUE, 0.5), ('#4A4945', 0.5), ('#A9A8A2', 0), (WHITE, 0), (BLUE, 0), ('#4A4945', 0)]
# A dot or bead: filled out to where its old 0.5 px outline reached (+ 0.25), stroked by nothing.
DOT_R, BEAD_R = 1.55, 2.65


def f(x):
    text = ('%.4f' % x).rstrip('0').rstrip('.')
    return '0' if text in ('-0', '') else text


def path(node, x, y, points, colour, width, fill='none'):
    d = 'M' + ' L'.join(f'{f(px)} {f(py)}' for px, py in points) + ' Z'
    assert len(set((round(px * 1024), round(py * 1024)) for px, py in points)) == len(points), node
    return (f'  <path id="wavestack_node_{node}" transform="matrix(1 0 0 1 {f(x)} {f(y)})" d="{d}" '
            f'fill="{fill}" stroke="{colour}" stroke-width="{width}"/>')


def rect(node, x, y, w, h, colour):
    return path(node, x, y, [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)], colour, 0.5, colour)


def circle(node, x, y, r, colour, width=0.5):
    return (f'  <circle id="wavestack_node_{node}" transform="matrix(1 0 0 1 {f(x)} {f(y)})" cx="0" cy="0" '
            f'r="{r}" fill="{colour}" stroke="{colour}" stroke-width="{width}"/>')


def ribbon(scale_x, thickness):
    # Out along a flat cycle and back a little lower: 64 distinct points (path units, drawn at scale 2).
    out = [(-scale_x + 2 * scale_x * i / 31, 0) for i in range(32)]
    return out + [(x, thickness) for x, _ in reversed(out)]


def stems():
    points = []
    for s in range(BEADS):
        x = ((2 * s + 1) / (2 * BEADS) - 0.5) * HALF  # path units: half the pixels
        points += [(x - 0.25, 0), (x, -6), (x + 0.25, 0)]
    points += [((u - 0.5) * HALF, 0) for u in (1, 2 / 3, 1 / 3, 0)]
    return points


def main():
    out = ['<g id="wavestack_panel">',
           '  <!-- Unison copies, furthest first (paths 3 and 2), parked until Unison fans them out. -->']
    out.append(path(3, 640, 320, ribbon(56, 0.3), PALETTE[4][0], 1))
    out.append(path(2, 640, 320, ribbon(58, 0.3), PALETTE[2][0], 1))
    out.append('  <!-- The cycle: its stems up from the floor (path 1), the sub\'s beads on the floor, its outline (path 0). -->')
    out.append(path(1, CX, CY, stems(), PALETTE[1][0], PALETTE[1][1]))
    for b in range(BEADS):
        out.append(circle(FIRST_BEAD + b, 640, 320, BEAD_R, PALETTE[9][0], 0))
    out.append(path(0, CX, CY, ribbon(62, 0.3), WHITE, PALETTE[0][1]))
    out.append('  <!-- The filter LFO\'s lid. -->')
    out.append(rect(LID, 640, 320, 264, 4, BLUE))
    out.append('  <!-- The LFO lane\'s rails (open above, closed below), behind the dots. -->')
    out.append(rect(RAIL_OPEN, 640, 320, LANE_WIDTH, 0.8, PALETTE[8][0]))
    out.append(rect(RAIL_CLOSED, 640, 320, LANE_WIDTH, 0.8, PALETTE[8][0]))
    out.append('  <!-- The table strip / LFO lane: 176 dots. -->')
    for d in range(DOTS):
        x = STRIP_LEFT + 4 + (STRIP_WIDTH - 8) * d / (DOTS - 1)
        out.append(circle(FIRST_DOT + d, x, STRIP_Y, DOT_R, PALETTE[5][0], 0))
    out.append('  <!-- The lane\'s Start tick, the strip\'s cursor and the lane\'s playhead. -->')
    out.append(rect(START_TICK, 640, 320, 2, LANE_HEIGHT + 8, WHITE))
    out.append(rect(CURSOR, STRIP_LEFT + 13, CURSOR_Y, 18, 3, WHITE))
    out.append(circle(PLAYHEAD, 640, 320, 4, WHITE))
    out.append('  <!-- The corner: the table\'s name, its warp mode, the filter LFO and the sub in words. -->')
    for i, (y, size, colour, text) in enumerate(((38, 14, WHITE, 'Shapes'), (52, 9, GREY, 'WARP PWM'),
                                                 (66, 9, BLUE, 'LOOP 1.0HZ CLOSES'), (78, 9, GREY, 'SUB -1 OCT'))):
        out.append(f'  <text id="wavestack_text_{i}" transform="matrix(1 0 0 1 14 {y})" fill="{colour}" '
                   f'font-family="{FONT}" font-size="{size}px">{text}</text>')
    out.append('  <!-- Palette entries, parked off screen. -->')
    for i, (colour, width) in enumerate(PALETTE):
        out.append(f'  <circle id="wavestack_palette_{i}" transform="matrix(1 0 0 1 640 120)" cx="0" cy="0" r="1" '
                   f'fill="{colour}" stroke="{colour}" stroke-width="{width}"/>')
    out.append('</g>')
    OUT.write_text('\n'.join(out) + '\n', encoding='utf-8')
    print(OUT)


if __name__ == '__main__':
    main()
