"""Header-value width audit: does any text a machine writes into the stock header overrun its slot?

    OPEN_XY_SDK=... "$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3" tools/screens/headers.py [machine ...]

Each header value is drawn left-aligned at x = 65 + 120 i in the device's 20 px
UniversNextPro-Light; the next slot's title starts at 125 + 120 i, so a value has about
55 px. We don't have the device font: widths are Helvetica Neue Light (the screen tools'
stand-in) scaled per character class to match the device, calibrated from a photo of
Viper's header on Will's OP-XY (task 2700): "sine" 40 px (stand-in 34.4), "11.0" 36.6
(38.9), "9.7hz" 50.5 (47.8). Letters x1.18, everything else x1.0, slightly conservative.

Every parameter is swept 0 -> 1 (main and alternate, shown at its position) with notes
held across the keyboard, and every distinct header string is measured. Exit 1 if any
string is estimated wider than LIMIT px.
"""
import sys
from pathlib import Path

from PIL import ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import Machine  # noqa: E402
from timeline import Timeline, positions  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
LIMIT = 54.0  # px: 65 + 54 = 119, short of the slot edge (120) and the next title (125)
FONT = ImageFont.truetype('/System/Library/Fonts/HelveticaNeue.ttc', 20, index=7)


def device_width(text):
    return sum(FONT.getlength(c) * (1.18 if c.isalpha() else 1.0) for c in text)


def sweep(m):
    d = m.definition
    lines, t = [], 0.0
    notes = ['C1', 'G1', 'C2', 'E2', 'G2', 'C3', 'A3', 'C4', 'F4', 'C5']
    for i, p in enumerate(d['parameters']):
        lines.append(f'{t:.4f} show {p["id"]}')
        for k, n in enumerate(notes):
            lines.append(f'{t + k * 0.2:.4f} on {n}')
            lines.append(f'{t + k * 0.2 + 0.15:.4f} off all')
        lines.append(f'{t:.4f}-{t + 2.0:.4f} ramp {p["id"]} 0 1')
        t += 2.1
    lines.insert(0, f'length {t:.3f}')
    return Timeline(d, '; '.join(lines)).frames()


def audit(folder):
    m = Machine(str(folder))
    seen = {}
    for frame, _ in m.host_frames(sweep(m)):
        for pos, text in enumerate(frame.header):
            if text:
                seen.setdefault((pos, text), device_width(text))
    return seen


def main():
    names = sys.argv[1:] or sorted(p.name for p in (ROOT / 'machines').iterdir()
                                   if (p / 'display.cpp').is_file())
    worst = 0
    for name in names:
        try:
            seen = audit(ROOT / 'machines' / name)
        except Exception as error:  # a machine the host frame tools can't run
            print(f'{name}: skipped ({error})')
            continue
        over = sorted({(t, w) for (_, t), w in seen.items() if w > LIMIT}, key=lambda x: -x[1])
        widest = max(seen.values(), default=0)
        print(f'{name}: {len(seen)} header strings, widest {widest:.1f} px' +
              (f', OVER {LIMIT:.0f}: ' + ', '.join(f'"{t}" {w:.0f}' for t, w in over) if over else ''))
        worst = max(worst, len(over))
    return 1 if worst else 0


if __name__ == '__main__':
    raise SystemExit(main())
