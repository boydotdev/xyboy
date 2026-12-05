"""Renders Wavestack's screen to SVG/PNG on the host, from the machine's own display code.

    python3 tools/wavestack/screen.py --out shot.png 0.66 0.5 0.4 0.8 [--user-bank user.cpp]
    python3 tools/wavestack/screen.py --thumbnail --out machines/wavestack/preview.svg 0.03125 0.5 0 0   (Init Saw, held)

Controls are Table, Position, Warp, Unison in 0..1. The frame comes from
display.cpp (compiled for the host by tools/wavestack/frame.cpp), applied to
panel.svg.fragment inside the SDK's screen template, then rasterized by
headless Chrome. Fonts fall back to the host's; the device draws its own.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

HERE = Path(__file__).resolve().parent
MACHINE = HERE.parents[1] / 'machines/wavestack'
SDK = Path(os.environ.get('OPEN_XY_SDK', str(Path.home() / 'code/open-xy')))
CHROME = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'
SVG = 'http://www.w3.org/2000/svg'
ET.register_namespace('', SVG)


def frame(controls, ticks, user_bank, scratch):
    binary = scratch / 'frame'
    subprocess.run(['clang++', '-std=c++11', '-O2', f'-I{SDK / "sdk/include"}', f'-I{MACHINE}',
                    f'-DUSER_BANK="{user_bank}"', str(HERE / 'frame.cpp'), '-o', str(binary)], check=True)
    out = subprocess.run([str(binary), *map(str, controls), str(ticks)], check=True, capture_output=True, text=True)
    return json.loads(out.stdout)


def q10(v):
    return '%.3f' % (v / 1024)


def thumbnail(data):
    """The builder's machine thumbnail: the panel posed by one frame on a black screen, no header."""
    definition = json.loads((MACHINE / 'definition.json').read_text())
    panel = apply(data, definition)
    for text in (e for e in panel.iter() if e.tag.rsplit('}', 1)[-1] == 'text'):
        # The builder page may not have the device face: fall back to a sans, never a serif.
        text.set('font-family', "UniversNextPro-Light, 'Univers Next Pro', sans-serif")
    return ('<svg xmlns="http://www.w3.org/2000/svg" stroke-opacity="1" width="480" height="220" viewBox="0 0 480 220">'
            '<rect width="480" height="220" fill="black" />' + ET.tostring(panel, encoding='unicode') + '</svg>\n')


def apply(data, definition):
    """panel.svg.fragment posed by one frame, as the renderers apply it."""
    panel = ET.fromstring((MACHINE / 'panel.svg.fragment').read_text())
    by_id = {e.get('id'): e for e in panel.iter() if e.get('id')}
    palette = [by_id[f'wavestack_palette_{i}'] for i in range(definition['resources']['display']['palette'])]
    for i, (x, y, scale, cos, sin, shade, paint) in enumerate(data['nodes']):
        e = by_id[f'wavestack_node_{i}']
        s = scale / 1024
        e.set('transform', 'matrix(%s %s %s %s %s %s)' % (q10(cos * s), q10(sin * s), q10(-sin * s), q10(cos * s), q10(x), q10(y)))
        if paint:
            donor = palette[shade]
            e.set('stroke', donor.get('stroke'))
            e.set('stroke-width', donor.get('stroke-width'))
            if paint == 2 and e.get('fill') != 'none':
                e.set('fill', donor.get('fill'))
    for p, points in enumerate(data['paths']):
        e = by_id[f'wavestack_node_{p}']
        e.set('d', 'M' + ' L'.join('%s %s' % (q10(x), q10(y)) for x, y in points) + ' Z')
    for t, (x, y, scale, chars) in enumerate(data['texts']):
        e = by_id[f'wavestack_text_{t}']
        e.set('transform', 'matrix(%s 0 0 %s %s %s)' % (q10(scale), q10(scale), q10(x), q10(y)))
        e.text = chars
    return panel


def compose(data):
    template = (SDK / 'sdk/platform/opxy-1.2.0/screen.svg').read_text()
    definition = json.loads((MACHINE / 'definition.json').read_text())
    panel = apply(data, definition)
    body = ET.tostring(panel, encoding='unicode')
    labels = [p['label'].lower() for p in definition['parameters'][:4]]
    titles = iter(labels)
    template = re.sub(r'>p[1-4]<', lambda m: '>' + next(titles) + '<', template)
    values = iter(data['header'])
    template = re.sub(r'(font-size="20px">)0<', lambda m: m.group(1) + next(values) + '<', template)
    return template.replace('</svg>', body + '\n</svg>')


def rasterize(svg, png, scratch, scale=2):
    page = scratch / 'screen.html'
    page.write_text('<html><body style="margin:0;background:#000">'
                    f'<div style="width:{480 * scale}px;height:{220 * scale}px">'
                    + svg.replace('width="480" height="220"', f'width="{480 * scale}" height="{220 * scale}"') +
                    '</div></body></html>')
    subprocess.run([CHROME, '--headless=new', '--disable-gpu', '--hide-scrollbars', f'--user-data-dir={scratch / "chrome"}',
                    f'--window-size={480 * scale},{220 * scale}', f'--screenshot={png}', page.as_uri()],
                   check=True, capture_output=True, timeout=120)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('controls', nargs=4, type=float)
    parser.add_argument('--ticks', type=int, default=30, help='display frames of 1/60 s to run first')
    parser.add_argument('--user-bank', default=str(MACHINE / 'user.cpp'))
    parser.add_argument('--out', type=Path, required=True, help='.svg or .png')
    parser.add_argument('--scale', type=int, default=2)
    parser.add_argument('--thumbnail', action='store_true', help="write the builder's preview.svg (panel only)")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        data = frame(args.controls, args.ticks, Path(args.user_bank).resolve(), scratch)
        if not data['valid']:
            raise SystemExit('display produced an invalid frame')
        svg = thumbnail(data) if args.thumbnail else compose(data)
        if args.out.suffix == '.svg':
            args.out.write_text(svg)
        else:
            rasterize(svg, args.out.resolve(), scratch, args.scale)
    print(args.out)


if __name__ == '__main__':
    main()
