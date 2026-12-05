"""Rasterize a machine's retained drawing frames the way the OP-XY applies them.

The artwork (panel.svg.fragment) is parsed once; each frame is applied to persistent element
state, as stock does (screen_drawing.hpp): an invalid frame is skipped; a path's points are
copied only when its key changes; `keep` paint leaves the previous paint; text changes only when
its characters do. The SDK-owned header (platform/opxy-1.2.0/screen.svg) is drawn on top:
titles are the shown parameter's lower-case label, values are the frame's header text or, when
empty, the stock value (0.0-100.0 of the word for continuous controls; enum numbers are drawn
as stock's 0-99 percentage). Fonts are a stand-in: Helvetica Neue Light for Univers Next Light.
"""
import math, re, struct
import xml.etree.ElementTree as ET
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H = 480, 220
SVGNS = '{http://www.w3.org/2000/svg}'
FONT = '/System/Library/Fonts/HelveticaNeue.ttc'
_fonts = {}


def font(px):
    px = max(1, int(round(px)))
    if px not in _fonts:
        try:
            _fonts[px] = ImageFont.truetype(FONT, px, index=7)
        except OSError:
            _fonts[px] = ImageFont.load_default()
    return _fonts[px]


def layout(display):
    """Byte layout of the Frame (SDK tooling/adapters.py drawing_layout)."""
    paths, points, nodes, texts = display['paths'], display['points'], display['nodes'], display['texts']
    path_bytes = 4 + 8 * points
    nodes_at = max(paths, 1) * path_bytes
    texts_at = nodes_at + 28 * nodes
    header_at = texts_at + 36 * max(texts, 1)
    return dict(path_bytes=path_bytes, nodes_at=nodes_at, texts_at=texts_at, header_at=header_at,
                frame_bytes=header_at + 32)


class Decoded:
    """One frame's fields."""
    def __init__(self, display, data, valid=True):
        L = layout(display)
        self.valid = valid
        self.paths = []
        for i in range(display['paths']):
            o = i * L['path_bytes']
            key = struct.unpack_from('<I', data, o)[0]
            pts = struct.unpack_from('<' + 'i' * (2 * display['points']), data, o + 4)
            self.paths.append((key, [(pts[j] / 1024, pts[j + 1] / 1024) for j in range(0, len(pts), 2)]))
        self.nodes = [struct.unpack_from('<5i2I', data, L['nodes_at'] + 28 * i) for i in range(display['nodes'])]
        self.texts = []
        for i in range(display['texts']):
            o = L['texts_at'] + 36 * i
            x, y, s = struct.unpack_from('<3i', data, o)
            self.texts.append((x, y, s, data[o + 12:o + 36].split(b'\0')[0].decode('latin1')))
        self.header = [data[L['header_at'] + 8 * i:L['header_at'] + 8 * i + 8].split(b'\0')[0].decode('latin1')
                       for i in range(4)]


def floor_q10(v):
    return v // 1024


def parse_transform(text):
    m = [1, 0, 0, 1, 0, 0]
    for name, args in re.findall(r'(\w+)\s*\(([^)]*)\)', text or ''):
        a = [float(x) for x in re.split(r'[\s,]+', args.strip()) if x]
        if name == 'matrix':
            t = a
        elif name == 'translate':
            t = [1, 0, 0, 1, a[0], a[1] if len(a) > 1 else 0]
        elif name == 'scale':
            t = [a[0], 0, 0, a[1] if len(a) > 1 else a[0], 0, 0]
        elif name == 'rotate':
            r = math.radians(a[0]); t = [math.cos(r), math.sin(r), -math.sin(r), math.cos(r), 0, 0]
        else:
            continue
        m = mul(m, t)
    return m


def mul(m, t):
    a, b, c, d, e, f = m
    A, B, C, D, E, F = t
    return [a * A + c * B, b * A + d * B, a * C + c * D, b * C + d * D, a * E + c * F + e, b * E + d * F + f]


def apply(m, x, y):
    return m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]


def parse_d(d):
    """M/L/Z outlines (the only commands machine artwork may use) as lists of subpaths."""
    subs, cur, closed = [], None, []
    toks = re.findall(r'[MLZmlz]|-?\d*\.?\d+(?:[eE][-+]?\d+)?', d)
    i, cmd = 0, None
    while i < len(toks):
        t = toks[i]
        if t in 'MLZmlz':
            cmd = t.upper(); i += 1
            if cmd == 'Z' and cur is not None:
                subs.append((cur, True)); cur = None
            continue
        x, y = float(toks[i]), float(toks[i + 1]); i += 2
        if cmd == 'M':
            if cur:
                subs.append((cur, False))
            cur = [(x, y)]; cmd = 'L'
        else:
            cur.append((x, y))
    if cur:
        subs.append((cur, False))
    return subs


def color(v):
    if not v or v == 'none':
        return None
    v = v.strip()
    if v.startswith('#') and len(v) == 7:
        return tuple(int(v[i:i + 2], 16) for i in (1, 3, 5))
    if v.startswith('#') and len(v) == 4:
        return tuple(int(c * 2, 16) for c in v[1:])
    return {'black': (0, 0, 0), 'white': (255, 255, 255)}.get(v, (255, 0, 255))


class Element:
    def __init__(self, e, parent_m):
        self.tag = e.tag.replace(SVGNS, '')
        self.id = e.get('id')
        self.parent_m = parent_m
        self.base = parse_transform(e.get('transform'))
        self.m = list(self.base)
        self.fill = e.get('fill', 'black' if self.tag != 'text' else 'black')
        self.stroke = e.get('stroke')
        self.width = float(e.get('stroke-width', '1'))
        self.join = e.get('stroke-linejoin', 'miter')
        if self.tag == 'path':
            self.subs = parse_d(e.get('d', ''))
        elif self.tag == 'circle':
            self.cx, self.cy, self.r = (float(e.get(k, '0')) for k in ('cx', 'cy', 'r'))
        elif self.tag == 'text':
            self.text = (e.text or '').strip()
            self.size = float(re.sub('[^0-9.]', '', e.get('font-size', '10')) or 10)
        elif self.tag == 'rect':
            self.rect = [float(e.get(k, '0')) for k in ('x', 'y', 'width', 'height')]


class Artwork:
    """The machine's artwork as persistent, frame-applied element state."""

    def __init__(self, folder, definition):
        folder = Path(folder)
        self.definition = definition
        self.display = definition['resources']['display']
        self.prefix = folder.name
        frag = (folder / 'panel.svg.fragment').read_text()
        root = ET.fromstring('<svg xmlns="http://www.w3.org/2000/svg">' + frag + '</svg>')
        self.elements, self.ids = [], {}

        def walk(e, m):
            for c in e:
                tag = c.tag.replace(SVGNS, '')
                if tag == 'g':
                    walk(c, mul(m, parse_transform(c.get('transform'))))
                elif tag in ('path', 'circle', 'text', 'rect'):
                    el = Element(c, m)
                    self.elements.append(el)
                    if el.id:
                        self.ids[el.id] = el
        walk(root, [1, 0, 0, 1, 0, 0])
        p = self.prefix
        self.palette = [self.ids[f'{p}_palette_{i}'] for i in range(self.display['palette'])]
        self.nodes = [self.ids.get(f'{p}_node_{i}') for i in range(self.display['nodes'])]
        self.textslots = [self.ids.get(f'{p}_text_{i}') for i in range(self.display['texts'])]
        self.keys = [0] * self.display['paths']
        self.header = [''] * 4
        self.warnings = set()
        self.skipped = 0

    def apply(self, fr):
        if not fr.valid:
            self.skipped += 1
            return
        for i, (key, pts) in enumerate(fr.paths):
            el = self.nodes[i]
            if el is None or key == self.keys[i]:
                if el is not None and key == self.keys[i] and el.tag == 'path' and el.subs and el.subs[0][0] != pts:
                    self.warnings.add(f'path {i} points changed without a new key (the device would not redraw it)')
                continue
            el.subs = [(pts, True)]
            self.keys[i] = key
        for i, (x, y, s, c, t, shade, paint) in enumerate(fr.nodes):
            el = self.nodes[i]
            if el is None:
                continue
            if paint:
                pal = self.palette[shade]
                el.stroke, el.width = pal.stroke, pal.width
                el.join = pal.join
                if paint == 2 and el.fill not in (None, 'none'):
                    el.fill = pal.fill
            a, b = floor_q10(s * c), floor_q10(s * t)
            el.m = [a / 1024, b / 1024, -b / 1024, a / 1024, x / 1024, y / 1024]
        for i, (x, y, s, chars) in enumerate(fr.texts):
            el = self.textslots[i]
            if el is not None:
                el.m = [s / 1024, 0, 0, s / 1024, x / 1024, y / 1024]
                el.text = chars
        self.header = fr.header

    # ---------------------------------------------------------------- drawing
    def render(self, scale=2, shown=(0, 1, 2, 3), values=None, ss=3):
        """An RGB image of the screen at `scale` x device size (supersampled `ss` x)."""
        k = scale * ss
        img = Image.new('RGB', (W * k, H * k), (0, 0, 0))
        dr = ImageDraw.Draw(img)
        for el in self.elements:
            if el.id and (el.id.startswith(f'{self.prefix}_palette_')):
                continue
            m = mul(el.parent_m, el.m)
            if el.tag == 'path':
                for pts, closed in el.subs:
                    P = [apply(m, x, y) for x, y in pts]
                    P = [(x * k, y * k) for x, y in P]
                    f, s = color(el.fill), color(el.stroke)
                    if f and closed and len(P) >= 3:
                        dr.polygon(P, fill=f)
                    if s and el.width > 0 and len(P) >= 2:
                        sw = el.width * math.sqrt(abs(m[0] * m[3] - m[1] * m[2])) * k
                        seq = P + [P[0]] if closed else P
                        dr.line(seq, fill=s, width=max(1, int(round(sw))), joint='curve')
                        r = sw / 2
                        if r > 1.5:
                            for x, y in (seq[0], seq[-1]):
                                dr.ellipse([x - r, y - r, x + r, y + r], fill=s)
            elif el.tag == 'circle':
                cx, cy = apply(m, el.cx, el.cy)
                sc = math.sqrt(abs(m[0] * m[3] - m[1] * m[2]))
                r, sw = el.r * sc * k, el.width * sc * k
                cx, cy = cx * k, cy * k
                f, s = color(el.fill), color(el.stroke)
                if s and sw > 0:
                    ro, ri = r + sw / 2, r - sw / 2
                    if f:
                        dr.ellipse([cx - ro, cy - ro, cx + ro, cy + ro], fill=s)
                        if ri > 0:
                            dr.ellipse([cx - ri, cy - ri, cx + ri, cy + ri], fill=f)
                    else:  # an unfilled ring: paint only the annulus
                        x0, y0 = int(cx - ro) - 1, int(cy - ro) - 1
                        size = int(2 * ro) + 3
                        mask = Image.new('L', (size, size), 0)
                        md = ImageDraw.Draw(mask)
                        md.ellipse([cx - ro - x0, cy - ro - y0, cx + ro - x0, cy + ro - y0], fill=255)
                        if ri > 0:
                            md.ellipse([cx - ri - x0, cy - ri - y0, cx + ri - x0, cy + ri - y0], fill=0)
                        img.paste(s, (x0, y0), mask)
                elif f:
                    dr.ellipse([cx - r, cy - r, cx + r, cy + r], fill=f)
            elif el.tag == 'text' and el.text:
                x, y = apply(m, 0, 0)
                sc = math.sqrt(abs(m[0] * m[3] - m[1] * m[2]))
                dr.text((x * k, y * k), el.text, fill=color(el.fill) or (255, 255, 255),
                        font=font(el.size * sc * k), anchor='ls')
            elif el.tag == 'rect':
                x, y, w, h = el.rect
                (x0, y0), (x1, y1) = apply(m, x, y), apply(m, x + w, y + h)
                f = color(el.fill)
                if f:
                    dr.rectangle([x0 * k, y0 * k, x1 * k, y1 * k], fill=f)
        self._header(dr, k, shown, values)
        img = img.resize((W * scale, H * scale), Image.LANCZOS if ss > 1 else Image.NEAREST)
        return img

    def _header(self, dr, k, shown, values):
        greys = ['#000000', '#323232', '#4B4B4B', '#646464', '#7D7D7D', '#969696', '#AFAFAF', '#CDCDCD']
        for i, g in enumerate(greys):
            dr.rectangle([i * 60 * k, 0, (i + 1) * 60 * k - 1, 20 * k - 1], fill=color(g))
        params = self.definition['parameters']
        for i in range(4):
            fg = (0xCB, 0xCB, 0xCB) if i < 2 else (0, 0, 0)
            slot = shown[i]
            title = params[slot]['label'].lower() if slot < len(params) else f'p{i + 1}'
            dr.text(((5 + 120 * i) * k, 10 * k), title, fill=fg, font=font(10 * k), anchor='ls')
            text = self.header[i] or stock_value(params[slot] if slot < len(params) else None,
                                                 values[slot] if values else 0)
            dr.text(((65 + 120 * i) * k, 17.44 * k), text, fill=fg, font=font(20 * k), anchor='ls')


def stock_value(param, word):
    """Stock's value text when the frame leaves a header empty (generated synth_control_table)."""
    if word < 0:
        word = 0
    if param is not None and param['mapping']['kind'] == 'enum':
        return str(word * 100 // 0x80000000)
    tenths = (((word >> 10) * 1000 + (1 << 20)) >> 21)
    return f'{tenths // 10}.{tenths % 10}'


def read_frames(path, display):
    """Frames written by `host display` / native.mjs: (Decoded, raw bytes) per call."""
    data = Path(path).read_bytes()
    size = struct.unpack_from('<I', data, 0)[0]
    want = layout(display)['frame_bytes']
    if size != want:
        raise SystemExit(f'frame is {size} bytes but definition.json declares a {want}-byte frame')
    out, at = [], 4
    while at + size + 4 <= len(data):
        raw = data[at:at + size]
        valid = struct.unpack_from('<I', data, at + size)[0]
        out.append((Decoded(display, raw, bool(valid)), raw))
        at += size + 4
    return out
