#!/usr/bin/env python3
"""Hoover wall concepts (task 2711): device-size mockups and stock-rasterizer probe input.

    PY="$HOME/Library/Application Support/OPXY-SDK/venv/bin/python3"
    $PY tools/hoover/wallmock.py [--out DIR] [--probe] [--concept ridge|moire|columns]

A throwaway-quality prototype, kept because the chosen concept's spec
(docs/plans/2710-hoover-wall.md) is written against it: `ridge` is the reference the
implementation is compared with. It is NOT the display: floats, no Q formats.

The voice numbers are read from machines/hoover/shape.h and dirt.h at run time (no copies),
and the wall model follows display.cpp's (task 2706) per-line power: each layer's PWM-saw
harmonic (1/m times the second saw's notch), Stack's layer levels and loudness hold, Noise's
hiss above 900 Hz, Squash's make-up and bite, Drive's tilt. Pairwise beating and the ensemble
comb are left out (the chosen design drops them; see the spec).

Each concept turns a model state into retained-drawing elements: mutable paths (<= 4 x 64
points, +-64 px around their node, scale <= 2) and static nodes (authored artwork placed,
scaled and turned per frame), painted from a <= 16-entry palette, drawn the way
tools/screens/raster.py does. --probe writes every visible polygon of every still as JSON for
tools/screens/stock-paths.mjs (the stock 1.2.0 tessellator on the Blackfin ISS) and sums the
per-path cycles. Outputs go under $OPXY_PRIVATE/work/2711 (default), never into a checkout.
"""
import argparse
import json
import math
import os
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import raster  # noqa: E402

HOOVER = ROOT / 'machines/hoover'
FPS = 1e7 / ((168 + 16 + 32 * 5) * (480 + 2 + 2))
DT = 17 / 1024  # the device's elapsed per frame, seconds
SR = 44100.0


# ------------------------------------------------------------------ the voice's own tables
def tables():
    out = {}
    for f in ('shape.h', 'dirt.h'):
        text = (HOOVER / f).read_text()
        for name, body in re.findall(r'const (?:opxy::)?[ui]32 (k\w+)\[\d+\] = \{([^}]*)\}', text):
            out[name] = [int(v) for v in re.findall(r'-?\d+', body)]
    return out


T = tables()


def along(name, at):
    """shape.h along(): a 0..1 knob position along a 17-entry table, interpolated."""
    t = T[name]
    x = max(0.0, min(1.0, at)) * 16
    i = min(int(x), 15)
    return t[i] + (t[i + 1] - t[i]) * (x - i)


def layer_fade(stack, layer):
    if layer == 0:
        return 1.0
    start = (layer - 1) / 3
    return max(0.0, min(1.0, (stack - start) * 3))


WEIGHT = [w / 4096 for w in T['kLayerWeight']]
INTERVAL = [0, -12, 12, 7]
EVERY = [2, 1, 4, 3]       # each layer's spacing on the half-fundamental grid (display.cpp kEvery)


def swoop(dive):
    """shape.h swoop(): (amount 0..1, direction)."""
    at = dive - 0.5
    dead = 1311 / 65536
    mag = abs(at)
    if mag <= dead:
        return 0.0, 0
    return min(1.0, (mag - dead) / (0.5 - dead)), (1 if at > 0 else -1)


def drive_push(d):   # x1..x12 along the square of the knob
    q = int(d * 65535) >> 8
    return (256 + (q * q * 11 >> 8)) / 256


def drive_mix(d):
    return 1.0 if d >= 0.25 else d * 4


def squash_threshold(s):  # of the voice's level (0.5 of the stage), 1 .. 0.24
    return (16384 - s * 12451) / 16384


# ------------------------------------------------------------------ the voice's motion
class View:
    """What the screen tracks between frames: sweeps, swoop, loudness, Squash's bite."""

    def __init__(self, knobs):
        self.k = dict(knobs)
        self.pwm = 0.25
        self.chorus = 0.25
        self.dive = 0.0       # semitones remaining
        self.land = 0.0
        self.blocks = 0.0
        self.loud = 0.0       # 0..1, eased
        self.bite = 0.0       # px, dirtview spring
        self.speed = 0.0
        self.held = 0
        self.note = 48
        self.serial = 0
        self.t = 0.0

    def on(self, notes):
        self.held += len(notes)
        self.note = max([self.note if self.held > len(notes) else 0] + notes)
        self.serial += len(notes)
        a, d = swoop(self.k['dive'])
        depth = along('kDiveDepth', a) / 65536
        self.dive = d * depth
        self.land = abs(self.dive) / 20
        self.blocks = 0.0

    def off(self):
        self.held = 0

    def step(self, reduced=False):
        k = self.k
        self.t += DT
        if reduced:
            self.pwm = self.chorus = 0.25
            self.dive = 0.0
            self.loud = 1.0 if self.held else 0.0
            self.bite = self.bite_target()
            return
        self.pwm = (self.pwm + along('kPwmRate', k['morph']) * SR / 2 ** 32 * DT) % 1
        self.chorus = (self.chorus + along('kChorusRate', k['ensemble']) * SR / 2 ** 32 * DT) % 1
        if self.dive:
            a, _ = swoop(k['dive'])
            coef = along('kDiveCoefficient', a) / 16384
            self.blocks += DT
            mag = abs(self.dive)
            while self.blocks >= 64 / SR and mag:
                self.blocks -= 64 / SR
                mag = max(0.0, (mag + self.land) * coef - self.land)
            self.dive = math.copysign(mag, self.dive)
        target = 1.0 if self.held else 0.0
        self.loud += (target - self.loud) * (17 / 64 if self.held else 17 / 256)
        bite = self.bite_target()
        for _ in range(8):  # dirtview's spring, 2/1024 s steps
            self.speed += -((self.bite - bite) * 11368 / 4096) - self.speed * 271 / 4096
            self.bite += self.speed / 512

    def bite_target(self):
        s = self.k['squash']
        if not (self.held and s):
            return 0.0
        thr = 16384 - s * 12451
        slope = along('kSquashSlope', s) / 4096
        loud = 24576
        red = (thr + (loud - thr) * slope) / loud
        return (1 - red) * 24 / 16  # px

    def sweep(self, phase):  # -1..1 triangle
        f = phase if phase < 0.5 else 1 - phase
        return f * 4 - 1


# ------------------------------------------------------------------ the spectrum, per line
LINES = 32
NOTCH_FLOOR = 10 ** (-15 / 20)  # display: Morph's notch dips a harmonic by at most 15 dB


def lines(v, chord=1):
    """dB (display scale: 0 = a plain saw's fundamental at the level hold, +5 dB an octave)
    of each half-fundamental line k = 1..32, and Drive's lift; noise floor dB per line."""
    k = v.k
    m16 = k['morph']
    blend = m16
    swing = along('kPwmDepth', m16) / 65536
    w = 0.5 + v.sweep(v.pwm) * swing
    level = [layer_fade(k['stack'], l) * WEIGHT[l] for l in range(4)]
    extra = sum(level[1:])
    norm = 0.85 / ((1 + m16) * (1 + extra * 9 / 16))
    loud = (1028 + v.loud * 3068) / 4096
    makeup = along('kSquashMakeup', k['squash']) / 4096
    held_gain = 1 - min(max(v.bite * 256, 0), 6144) * 683 / 1024 / 4096
    offset = 20 * math.log10(loud) + 20 * math.log10(makeup * held_gain) + 10 * math.log10(chord)
    push = drive_push(k['drive'])
    tilt = math.log2(push) * 230 / 256 if k['drive'] else 0.0
    share = drive_mix(k['drive']) * (1024 + v.loud * 4096 * 3 / 4) / 4096 if k['drive'] else 0.0
    hiss_amp = (along('kNoiseLevel', k['noise']) / 32768) * 0.85 / 4 * (0.2 + 0.8 * v.loud)
    f0 = 440 * 2 ** ((v.note - 69) / 12) * 2 ** (v.dive / 12)
    out, lift, floor = [], [], []
    for line in range(1, LINES + 1):
        p = 0.0
        for l in range(4):
            e = EVERY[l]
            if not level[l] or line % e:
                continue
            m = line // e
            th = 2 * math.pi * m * w
            notch = max(NOTCH_FLOOR, math.hypot(1 - blend * math.cos(th), blend * math.sin(th)))
            a = level[l] * norm / m * notch
            p += a * a
        freq = line * f0 / 2
        h = 0.0
        if hiss_amp and freq > 450:
            share_n = 1.0 if freq >= 900 else (freq - 450) / 450
            h = hiss_amp * hiss_amp * share_n
        above = math.log2(line / 2)
        db_n = (10 * math.log10(h) - 20 * math.log10(0.85) + offset + 5 * above) if h else -99
        p += h
        if p <= 0:
            out.append(-99); lift.append(0); floor.append(db_n)
            continue
        db = 10 * math.log10(p) - 20 * math.log10(0.85) + offset + 5 * above
        li = tilt * above * share if line > 2 else 0.0
        out.append(db + li); lift.append(li); floor.append(db_n)
    return out, lift, floor


def smear(v):
    """Ensemble's smear, 0..1: log of the taps' pitch swing (4 depth rate / SR, the voice's
    tables), 0 when dry; breathing with the taps' separation at the chorus rate."""
    e = v.k['ensemble']
    if not along('kChorusWet', e):
        return 0.0, 0.0
    delta = 4 * (along('kChorusDepth', e) / 256) * (along('kChorusRate', e) * SR / 2 ** 32) / SR
    d1, dmax = 0.002, 4 * (T['kChorusDepth'][16] / 256) * (T['kChorusRate'][16] * SR / 2 ** 32) / SR
    s = math.log(1 + delta / d1) / math.log(1 + dmax / d1)
    apart = abs(v.sweep(v.chorus))  # 0..1, the taps' delay difference
    return s, s * (0.8 + 0.2 * apart)


# ------------------------------------------------------------------ geometry helpers
KNEE = 4
A_WARP = (464 - 16) / (math.log2(1 + 32 / KNEE) - math.log2(1 + 1 / KNEE))
B_WARP = 16 - A_WARP * math.log2(1 + 1 / KNEE)


def warp(u):
    """x (px, 16..464) of u half-fundamentals: display.cpp's mel-like axis."""
    return A_WARP * math.log2(1 + max(u, 0) / KNEE) + B_WARP


def height(db, full):
    return max(0.0, min(1.0, (db + 40) / 40)) * full


class Scene:
    """A frame of retained drawing: paths (points local to node), nodes, palette."""

    def __init__(self, palette):
        self.palette = palette   # [(fill, stroke, width, join)]
        self.items = []          # dict(points, x, y, scale, cos, sin, shade, fill, mutable)
        self.header = ['', '', '', '']

    def add(self, points, x, y, scale=1.0, shade=0, fill=True, mutable=False, turn=0.0, name=''):
        self.items.append(dict(points=points, x=x, y=y, scale=scale, cos=math.cos(turn), sin=math.sin(turn),
                               shade=shade, fill=fill, mutable=mutable, name=name))

    def render(self, k=3):
        img = Image.new('RGB', (480 * k, 220 * k), (0, 0, 0))
        dr = ImageDraw.Draw(img)
        for it in self.items:
            fill, stroke, width, _ = self.palette[it['shade']]
            s, c, sn = it['scale'], it['cos'], it['sin']
            P = [((it['x'] + s * (c * x - sn * y)) * k, (it['y'] + s * (sn * x + c * y)) * k) for x, y in it['points']]
            if it['fill'] and fill:
                dr.polygon(P, fill=raster.color(fill))
            if stroke and width > 0:
                sw = width * s * k
                dr.line(P + [P[0]], fill=raster.color(stroke), width=max(1, int(round(sw))), joint='curve')
        return img

    def probe(self, tag):
        out = []
        for i, it in enumerate(self.items):
            fill, stroke, width, join = self.palette[it['shade']]
            s, c, sn = it['scale'], it['cos'], it['sin']
            m = [s * c, s * sn, -s * sn, s * c, it['x'], it['y']]
            world = [raster.apply(m, x, y) for x, y in it['points']]
            if max(p[0] for p in world) < 0 or min(p[0] for p in world) >= 480 or max(p[1] for p in world) < 0 \
                    or min(p[1] for p in world) >= 224:
                continue
            out.append({'id': f'{tag}:{i}:{it["name"]}', 'points': it['points'], 'matrix': m,
                        'join': {'miter': 0, 'round': 1, 'bevel': 2}[join],
                        'width': width if stroke else 0, 'fill': bool(it['fill'] and fill),
                        'mutable': it['mutable']})
        return out


def caret(x, y):
    return [(x - 4, y + 2), (x, y - 4), (x + 4, y + 2)]


# ------------------------------------------------------------------ concept A: ridge waterfall
class Ridge:
    """Four filled ridges in oblique depth (newest front-left, oldest back-right). Each is a
    mutable path: a spectral silhouette whose 32 teeth are the half-fundamental lines."""
    name = 'ridge'
    title = 'A  ridge waterfall'
    W = 256          # a ridge's width on screen: 128 path units at node scale 2
    H = 96           # 40 dB of tooth
    FLOOR = 206      # the front ridge's floor, screen y
    DX, DY = 64, -28  # one step back in time
    PERIOD = 0.125   # s between history snapshots
    PALETTE = [
        # depth 3 (leaving) .. 0 (now): fill, edge, edge width (x2 on a path node), join
        ('#1A1A1A', None, 0, 'bevel'),   # 0 leaving
        ('#262626', None, 0, 'bevel'),   # 1 depth 2..3
        ('#3A3A3A', None, 0, 'bevel'),   # 2 depth 1..2
        ('#555555', None, 0, 'bevel'),   # 3 depth 0..1
        ('#A6A6A6', None, 0, 'bevel'),    # 4 now
        ('#8E3C14', None, 0, 'bevel'),    # 5 now, heat 1
        ('#C4561C', None, 0, 'bevel'),    # 6 now, heat 2
        ('#FF6A1F', None, 0, 'bevel'),    # 7 now, heat 3
        ('#8A8A8A', '#8A8A8A', 1.0, 'miter'),    # 8 structure: lid, hollow caret (static)
        ('#F0F0F0', '#F0F0F0', 1.0, 'miter'),    # 9 the note caret (static)
        ('#000000', '#8A8A8A', 1.5, 'miter'),    # 10 hollow caret
    ]

    def __init__(self):
        self.history = []   # snapshots: (points, age)
        self.age = 0.0
        self.since_note = 0

    def contour(self, v, chord=1):
        db, lift, floor = lines(v, chord)
        s, s_now = smear(v)
        shift = 2 ** (v.dive / 12)
        hs = [height(d, self.H) for d in db]
        fl = [height(d, self.H) for d in floor]
        # Squash: the lid's height, and the teeth above it pressed by the slope.
        lid = None
        if v.k['squash']:
            thr_db = 20 * math.log10(squash_threshold(v.k['squash']))
            lid = height(thr_db, self.H) - v.bite * 4
            slope = along('kSquashSlope', v.k['squash']) / 4096
            hs = [lid + (h - lid) * slope if h > lid else h for h in hs]
        xs = [4 + (warp(k * shift) - 16) * 248 / 448 for k in range(1, LINES + 1)]
        pts = [(-64, 64)]
        for i in range(LINES):
            x = min(max(xs[i], 0), 256)
            pts.append((x / 2 - 64, -10 - hs[i] / 2))
            if i < LINES - 2:  # no valley between the top two lines: 64 points in all
                xv = min(max(4 + (warp((i + 1.5) * shift) - 16) * 248 / 448, 0), 256)
                valley = max(s_now * 0.85 * min(hs[i], hs[i + 1]), fl[i], fl[i + 1] if i + 1 < LINES else 0)
                pts.append((xv / 2 - 64, -10 - valley / 2))
        pts.append((64, 64))
        assert len(pts) == 64, len(pts)
        heat = max(lift)
        hl = 3 if heat >= 10 else 2 if heat >= 7 else 1 if heat >= 4 else 0
        if v.k['drive'] and not hl:
            hl = 0
        return pts, hl, lid

    def frame(self, v, note_started=False, chord=1, reduced=False):
        pts, hl, lid = self.contour(v, chord)
        if reduced:
            self.history = [(pts, 1.0), (pts, 2.0), (pts, 3.0)]
            self.age = 0.0
        else:
            self.age += DT
            if note_started or self.age >= self.PERIOD or not self.history:
                self.age = 0.0 if note_started or not self.history else self.age - self.PERIOD
                self.history = [(pts, 0)] + self.history[:2]
        sc = Scene(self.PALETTE)
        a = 0 if reduced else self.age / self.PERIOD
        # Back to front: oldest snapshot first.
        for j in range(len(self.history) - 1, -1, -1):
            p, _ = self.history[j]
            depth = j + a if not reduced else j + 1
            shade = 0 if depth >= 2.6 else 1 if depth >= 2 else 2 if depth >= 1 else 3
            sc.add(p, 144 + self.DX * depth, self.FLOOR + 20 + self.DY * depth, 2.0, shade, mutable=True,
                   name=f'ridge{j + 1}')
        while len(sc.items) < 3:
            sc.add(pts, 640, 320, 1.0, 0, mutable=True, name='hidden')
        sc.add(pts, 144, self.FLOOR + 20, 2.0, 4 + hl, mutable=True, name='now')
        if lid is not None:
            bar = [(-126, 8), (-126, -1), (126, -1), (126, 8), (124, 8), (124, 1), (-124, 1), (-124, 8)]
            sc.add(bar, 144, self.FLOOR - lid - 3, 1.0, 8, name='lid')
        shift = 2 ** (v.dive / 12)
        home = 16 + (4 + (warp(2 * shift) - 16) * 248 / 448)
        sc.add(caret(home, 214), 0, 0, 1.0, 9, name='note')
        a_, d_ = swoop(v.k['dive'])
        if d_:
            depth = d_ * along('kDiveDepth', a_) / 65536
            nx = 16 + (4 + (warp(2 * 2 ** (depth / 12)) - 16) * 248 / 448)
            sc.add(caret(nx, 214), 0, 0, 1.0, 10, fill=False, name='next')
        return sc


# ------------------------------------------------------------------ concept B: moire curtain
class Moire:
    """Static dense gratings, one per sounding layer; their relative drift is the beating."""
    name = 'moire'
    title = 'B  moire curtain'
    PALETTE = [
        ('#E8E8E8', None, 0, 'miter'),   # 0 unison grating
        ('#8A8A8A', None, 0, 'miter'),   # 1 sub
        ('#6A6A6A', None, 0, 'miter'),   # 2 octave
        ('#5A5A5A', None, 0, 'miter'),   # 3 fifth
        ('#000000', None, 0, 'miter'),   # 4 Morph's second saw (cuts the unison)
        ('#FF6A1F', None, 0, 'miter'),   # 5 heat
        ('#8A8A8A', '#8A8A8A', 1.0, 'miter'),  # 6 lid
        ('#F0F0F0', '#F0F0F0', 1.0, 'miter'),  # 7 caret
    ]
    # period px per layer (unison 12 = one cycle; sub twice, octave half, fifth 2/3)
    PERIOD = [12, 24, 6, 8]
    HEIGHT = 150

    def __init__(self):
        self.phase = [0.0] * 4

    @staticmethod
    def grating(period, duty, n, height):
        pts = []
        for i in range(n):
            x0 = i * period - n * period / 2
            x1 = x0 + max(1.0, period * duty)
            pts += [(x0, height), (x0, 0), (x1, 0), (x1, height)]
        return pts

    def frame(self, v, note_started=False, chord=1, reduced=False):
        k = v.k
        sc = Scene(self.PALETTE)
        level = [layer_fade(k['stack'], l) * WEIGHT[l] for l in range(4)]
        loud = 0.25 + 0.75 * v.loud
        spread = k['stack'] * 18 / 100  # semitones at full
        f0 = 440 * 2 ** ((v.note - 69) / 12)
        _, s_now = smear(v)
        sway = (v.sweep(v.chorus)) * s_now * 3  # degrees
        for l in (1, 3, 2, 0):
            if not level[l]:
                continue
            # the layer's beat against the grid: its share of the spread, Hz
            cents = spread * 100 * [-2, 4, 8, -6][l] / 8
            beat = f0 * 2 ** (INTERVAL[l] / 12) * (2 ** (cents / 1200) - 1)
            if not reduced:
                self.phase[l] = (self.phase[l] + beat * DT) % 1
            P = self.PERIOD[l]
            n = int(448 / P)
            hgt = self.HEIGHT * level[l] / WEIGHT[0] * loud
            pts = self.grating(P, 0.5, n, 300)
            shade = l if l else (5 if k['drive'] > 0.3 else 0)
            sc.add(pts, 240 + self.phase[l] * P, 210 - hgt, 1.0, shade, turn=math.radians(sway if l == 0 else 0),
                   name=f'grating{l}')
            if l == 0 and k['morph']:
                swing = along('kPwmDepth', k['morph']) / 65536
                w = 0.5 + v.sweep(v.pwm) * swing
                cut = self.grating(P, k['morph'] * 0.45, n, 300)
                sc.add(cut, 240 + (self.phase[0] + w) * P, 210 - hgt, 1.0, 4, name='pwm-cut',
                       turn=math.radians(sway))
        if k['squash']:
            thr = 20 * math.log10(squash_threshold(k['squash']))
            y = 210 - self.HEIGHT * (40 + thr) / 40 + v.bite * 4
            bar = [(-226, 8), (-226, -1), (226, -1), (226, 8), (224, 8), (224, 1), (-224, 1), (-224, 8)]
            sc.add(bar, 240, y - 3, 1.0, 6, name='lid')
        return sc


# ------------------------------------------------------------------ concept C: columns
class Columns:
    """32 solid columns side by side (static nodes, one per line), slid up to their energy:
    a full-width serrated wall, no history."""
    name = 'columns'
    title = 'C  column wall'
    H = 150
    FLOOR = 206
    PALETTE = [('#2E2E2E', None, 0, 'miter'), ('#444444', None, 0, 'miter'), ('#5E5E5E', None, 0, 'miter'),
               ('#7A7A7A', None, 0, 'miter'), ('#9A9A9A', None, 0, 'miter'), ('#BEBEBE', None, 0, 'miter'),
               ('#E4E4E4', None, 0, 'miter'), ('#7A3412', None, 0, 'miter'), ('#C4561C', None, 0, 'miter'),
               ('#FF6A1F', None, 0, 'miter'), ('#8A8A8A', '#8A8A8A', 1.0, 'miter'),
               ('#F0F0F0', '#F0F0F0', 1.0, 'miter'), ('#000000', '#8A8A8A', 1.5, 'miter')]

    def __init__(self):
        xs = [warp(k) for k in range(1, LINES + 1)]
        self.width = []
        for i in range(LINES):
            lo = xs[i] - xs[i - 1] if i else xs[1] - xs[0]
            hi = xs[i + 1] - xs[i] if i + 1 < LINES else lo
            self.width.append(min(lo, hi))

    def frame(self, v, note_started=False, chord=1, reduced=False):
        db, lift, floor = lines(v, chord)
        s, s_now = smear(v)
        shift = 2 ** (v.dive / 12)
        sc = Scene(self.PALETTE)
        lid = None
        if v.k['squash']:
            thr = 20 * math.log10(squash_threshold(v.k['squash']))
            lid = height(thr, self.H) - v.bite * 4
            slope = along('kSquashSlope', v.k['squash']) / 4096
        for i in range(LINES):
            w = self.width[i]
            h = height(db[i], self.H)
            if lid is not None and h > lid:
                h = lid + (h - lid) * slope
            if h < 1:
                continue
            g = int(min(6, h / self.H * 7))
            li = lift[i]
            shade = 9 if li >= 10 else 8 if li >= 7 else 7 if li >= 4 else g
            col = [(-w / 2, 0), (0, -w / 2), (w / 2, 0), (w / 2, 200), (-w / 2, 200)]
            sc.add(col, warp((i + 1) * shift), self.FLOOR - h + w / 2 * (1 + s_now), 1 + s_now, shade,
                   name=f'col{i + 1}')
        if lid is not None:
            bar = [(-226, 8), (-226, -1), (226, -1), (226, 8), (224, 8), (224, 1), (-224, 1), (-224, 8)]
            sc.add(bar, 240, self.FLOOR - lid - 3, 1.0, 10, name='lid')
        sc.add(caret(warp(2 * shift), 214), 0, 0, 1.0, 11, name='note')
        return sc


class Massif:
    """One full-width filled silhouette (two mutable half-paths, seam hidden by overlap) whose
    top edge is the spectrum, one point per half-fundamental line; behind it a dark peak-hold
    echo (two more half-paths). Fill only, no strokes. Dirt: air streaks fall into the top
    above ~900 Hz (Noise), a clamp lid presses the top (Squash), orange body (Drive)."""
    name = 'massif'
    title = 'D  massif (pick)'  # the chosen design: docs/plans/2710-hoover-wall.md
    FLOOR = 208      # -40 dB
    FULL = 150       # 40 dB of wall
    BOTTOM = 211
    LEFT, RIGHT, SEAM = 16, 464, 240
    POINTS = 64
    PALETTE = [
        ('#363636', None, 0, 'miter'),   # 0 echo
        ('#A6A6A6', None, 0, 'miter'),   # 1 wall
        ('#8E3C14', None, 0, 'miter'),   # 2 wall, heat 1
        ('#C4561C', None, 0, 'miter'),   # 3 wall, heat 2
        ('#FF6A1F', None, 0, 'miter'),   # 4 wall, heat 3
        ('#8A8A8A', None, 0, 'miter'),   # 5 structure: lid, dive chevron, dim air
        ('#F0F0F0', None, 0, 'miter'),   # 6 note caret, chord dots, bright air
    ]
    DECAY = 60.0     # px a second: the echo's fall

    def __init__(self):
        self.hold = [0.0] * LINES
        self.flow = 0.0

    VALLEY_DB = 9.0  # a dry voice's notch between neighbouring lines
    MIN_GAP = 6.0    # px: closer lines get no valley point

    def heights(self, v, chord):
        db, lift, floor = lines(v, chord)
        h = [height(d, self.FULL) for d in db]
        fl = [height(d, self.FULL) for d in floor]
        s, s_now = smear(v)
        if s_now:
            h = [(1 - 0.6 * s_now) * h[i] + 0.3 * s_now * ((h[i - 1] if i else h[i]) + (h[i + 1] if i + 1 < LINES else h[i]))
                 for i in range(LINES)]
        lid = None
        if v.k['squash']:
            thr_db = 20 * math.log10(squash_threshold(v.k['squash']))
            lid = height(thr_db, self.FULL) - v.bite * 4
            slope = along('kSquashSlope', v.k['squash']) / 4096
            h = [lid + (x - lid) * slope if x > lid else x for x in h]
        heat = max(lift)
        hl = 3 if heat >= 10 else 2 if heat >= 7 else 1 if heat >= 4 else 0
        self.notch = self.VALLEY_DB * (1 - s_now) * self.FULL / 40
        self.fl = fl
        return h, hl, lid

    def halves(self, xs, hs, valleys=True):
        """Two closed outlines (local points, node x) from line positions and heights."""
        X = [warp(x) for x in xs]
        line = [(warp(0.5 * xs[0]), 0.0)]
        present = [i for i in range(LINES) if hs[i] > 0]  # a line with no partial gets no point
        for n, i in enumerate(present):
            line.append((X[i], hs[i]))
            j = present[n + 1] if n + 1 < len(present) else None
            if valleys and j is not None and X[j] - X[i] >= self.MIN_GAP:
                vy = max(min(hs[i], hs[j]) - self.notch, self.fl[i], self.fl[j], 0.0)
                line.append(((X[i] + X[j]) / 2, vy))
        line.append((warp(34 * xs[0]), 0.0))

        def at(x):
            if x <= line[0][0] or x >= line[-1][0]:
                return 0.0
            for (xa, ha), (xb, hb) in zip(line, line[1:]):
                if xa <= x <= xb:
                    return ha + (hb - ha) * (x - xa) / (xb - xa) if xb > xa else ha
            return 0.0
        out = []
        for a, b, node_x in ((self.LEFT, self.SEAM + 2, 128), (self.SEAM - 2, self.RIGHT, 352)):
            top = [(a, at(a))] + [(x, h) for x, h in line if a < x < b] + [(b, at(b))]
            pts = [(a, self.BOTTOM)] + [(x, self.FLOOR - h) for x, h in top] + [(b, self.BOTTOM)]
            spare = self.POINTS - len(pts)
            assert spare >= 0, len(pts)
            self.used = max(getattr(self, 'used', 0), len(pts))
            pts += [(b - (b - a) * (i + 1) / (spare + 1), self.BOTTOM) for i in range(spare)]
            out.append(([((x - node_x) / 2, (y - 146) / 2) for x, y in pts], node_x))
        return out

    def frame(self, v, note_started=False, chord=1, reduced=False):
        h, hl, lid = self.heights(v, chord)
        if reduced:
            self.hold = list(h)
        else:
            self.hold = [max(x, y - self.DECAY * DT) for x, y in zip(h, self.hold)]
        shift = 2 ** (v.dive / 12)
        xs = [k * shift for k in range(1, LINES + 1)]
        sc = Scene(self.PALETTE)
        for pts, nx in self.halves(xs, self.hold, valleys=False):
            sc.add(pts, nx, 146, 2.0, 0, mutable=True, name='echo')
        for pts, nx in self.halves(xs, h):
            sc.add(pts, nx, 146, 2.0, 1 + hl, mutable=True, name='wall')
        # Noise: air drawn in, above the hiss band (450 Hz ramp, 900 Hz up), dirtview's numbers.
        noise = v.k['noise']
        if not reduced:
            self.flow = (self.flow + (2995931 + v.loud * 4096 * 1317) * 17 / 2 ** 32) % 1
        if noise:
            f0 = 440 * 2 ** ((v.note - 69) / 12) * shift
            x0 = max(self.LEFT, warp(450 / (f0 / 2)))
            shown = 4 + int(noise * 16)
            for k in range(shown):
                p = (self.flow + k * 0.7071) % 1
                env = 4 * p * (1 - p)
                size = (1 + noise * 0.5 + v.loud * 0.125) * env
                if size < 0.25 or x0 >= self.RIGHT - 4:
                    continue
                x = x0 + (self.RIGHT - 4 - x0) * ((k * 0.618034) % 1)
                # the wall's top under the lane
                xsx = [warp(q) for q in xs]
                j = min(range(LINES), key=lambda i: abs(xsx[i] - x))
                top = self.FLOOR - h[j]
                y = top - 56 + 52 * p
                bright = (k * 5) % 8 < 1 + int(noise * 4)
                sc.add([(-1, -6), (1, -6), (1, 6), (-1, 6)], x, y, size, 6 if bright else 5, name='air')
        if lid is not None:
            bar = [(-226, 8), (-226, -1), (226, -1), (226, 8), (224, 8), (224, 1), (-224, 1), (-224, 8)]
            sc.add(bar, 240, self.FLOOR - lid - 3, 1.0, 5, name='lid')
        home = warp(2 * shift)
        sc.add(caret(home, 216), 0, 0, 1.0, 6, name='note')
        a_, d_ = swoop(v.k['dive'])
        if d_:
            depth = d_ * along('kDiveDepth', a_) / 65536
            nx = warp(2 * 2 ** (depth / 12))
            chev = [(nx - 4, 218), (nx, 212), (nx + 4, 218), (nx + 2.5, 218), (nx, 214.5), (nx - 2.5, 218)]
            sc.add(chev, 0, 0, 1.0, 5, name='next')
        for i in range(min(7, max(0, v.held - 1))):
            sc.add([(-1.5, -1.5), (1.5, -1.5), (1.5, 1.5), (-1.5, 1.5)], home + 9 + 6 * i, 216, 1.0, 6, name='chord')
        return sc


CONCEPTS = {'ridge': Ridge, 'moire': Moire, 'columns': Columns, 'massif': Massif}

# ------------------------------------------------------------------ scenes to show
DEFAULTS = {'morph': 0.6, 'stack': 0.55, 'dive': 0.68, 'ensemble': 0.5, 'noise': 0, 'squash': 0, 'drive': 0}
PRESETS = json.loads((HOOVER / 'definition.json').read_text())['presets']


def header(k, alt=False):
    p = lambda x: f'{int(x * 100 + 0.5)}%'
    a, d = swoop(k['dive'])
    depth = along('kDiveDepth', a) / 65536
    dv = '0st' if not d else (('+' if d > 0 else '-') + (f'.{round(depth * 10)}' if depth < 0.95 else f'{round(depth)}') + 'st')
    if alt:
        return [p(k['morph']), p(k['noise']), p(k['squash']), p(k['drive'])], ['morph', 'noise', 'squash', 'drive']
    return [p(k['morph']), p(k['stack']), dv, p(k['ensemble'])], ['morph', 'stack', 'dive', 'ensemble']


def run(concept, knobs, events, until, ramps=(), picks=None, reduced=False):
    """Simulate frames to `until` s; events: [(t, 'on', [notes]) | (t, 'off')]; ramps:
    [(t0, t1, knob, a, b)]. Returns {pick time: (Scene, knobs)} for times in picks (else the last)."""
    v = View(knobs)
    c = CONCEPTS[concept]()
    ev = sorted(events, key=lambda e: e[0])
    picks = sorted(picks or [until])
    out, t, i, chord = {}, 0.0, 0, 1
    while picks:
        for t0, t1, name, a, b in ramps:
            if t0 - DT / 2 <= t <= t1 + DT:
                v.k[name] = a + (b - a) * min(1.0, (t - t0) / (t1 - t0))
        started = False
        while i < len(ev) and ev[i][0] <= t + 1e-9:
            if ev[i][1] == 'on':
                v.on(ev[i][2]); chord = max(1, v.held); started = True
            else:
                v.off()
            i += 1
        v.step(reduced)
        sc = c.frame(v, started, chord if v.held else max(1, chord), reduced)
        while picks and t >= picks[0] - DT / 2:
            out[picks.pop(0)] = (sc, dict(v.k))
        t += DT
    return out


def tile(sc, knobs, label, alt=False, k=3):
    img = sc.render(k)
    dr = ImageDraw.Draw(img)
    values, titles = header(knobs, alt)

    class H:  # raster.Artwork._header's inputs
        definition = {'parameters': [{'label': t, 'mapping': {'kind': 'linear'}} for t in titles]}
        header = values
    raster.Artwork._header(H, dr, k, (0, 1, 2, 3), None)
    img = img.resize((480, 220), Image.LANCZOS)
    out = Image.new('RGB', (480, 236), (24, 24, 24))
    out.paste(img, (0, 0))
    ImageDraw.Draw(out).text((6, 232), label, fill=(220, 220, 220), font=raster.font(12), anchor='ls')
    return out


STILLS = [
    ('idle (defaults, no note)', DEFAULTS, [], 1.2, False),
    ('held Mentasm (C2, 0.6 s)', PRESETS['Mentasm'], [(0.4, 'on', [36])], 1.0, False),
    ('Pad chord (C3 E3 G3, 1 s)', PRESETS['Pad'], [(0.2, 'on', [48, 52, 55])], 1.2, False),
    ('Warehouse (C2, Noise/Squash/Drive)', PRESETS['Warehouse'], [(0.4, 'on', [36])], 0.75, True),
]


def motions():
    held = [(0.1, 'on', [36])]
    m = dict(DEFAULTS)
    return [
        ('Morph 0 -> 100 % (C2 held)', m, held, [(0.3, 1.8, 'morph', 0.0, 1.0)], [0.3, 0.6, 0.9, 1.2, 1.5, 1.8]),
        ('Ensemble 0 -> 100 % (C2 held)', m, held, [(0.3, 1.8, 'ensemble', 0.0, 1.0)], [0.3, 0.6, 0.9, 1.2, 1.5, 1.8]),
        ('attack (Dive +7st) and release', PRESETS['Mentasm'], [(0.5, 'on', [36]), (1.2, 'off')], [],
         [0.48, 0.52, 0.58, 0.7, 1.0, 1.3, 1.6]),
    ]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=os.path.expanduser('~/Library/Application Support/OPXY-SDK/private/work/2711/mock'))
    ap.add_argument('--concept', action='append')
    ap.add_argument('--probe', action='store_true')
    ap.add_argument('--gif', action='store_true', help='the default timeline of --concept as a GIF')
    ap.add_argument('--stress', action='store_true', help='probe the worst poses of --concept (default massif)')
    a = ap.parse_args()
    if a.gif:
        return gif(a.concept[0] if a.concept else 'massif', Path(a.out))
    if a.stress:
        return stress(a.concept[0] if a.concept else 'massif', Path(a.out))
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    concepts = a.concept or list(CONCEPTS)
    rows, probes = [], {}
    for name in concepts:
        tiles = []
        probes[name] = []
        for label, knobs, events, until, alt in STILLS:
            sc, k = run(name, knobs, events, until)[until]
            tiles.append(tile(sc, k, label, alt))
            probes[name] += sc.probe(label.split(' (')[0])
        row = Image.new('RGB', (4 * 484 + 4, 236 + 30), (40, 40, 40))
        ImageDraw.Draw(row).text((6, 22), CONCEPTS[name].title, fill=(255, 176, 46), font=raster.font(18), anchor='ls')
        for i, t in enumerate(tiles):
            row.paste(t, (4 + i * 484, 28))
        rows.append(row)
        row.save(out / f'{name}-stills.png')
        # motion strips
        mrows = []
        for label, knobs, events, ramps, picks in motions():
            got = run(name, knobs, events, picks[-1], ramps, picks)
            ims = [tile(got[p][0], got[p][1], f'{p:.2f} s') for p in picks]
            strip = Image.new('RGB', (len(ims) * 484 + 4, 236 + 30), (40, 40, 40))
            ImageDraw.Draw(strip).text((6, 22), f'{CONCEPTS[name].title}: {label}', fill=(255, 176, 46),
                                       font=raster.font(16), anchor='ls')
            for i, t in enumerate(ims):
                strip.paste(t, (4 + i * 484, 28))
            mrows.append(strip)
        W = max(r.width for r in mrows)
        sheet = Image.new('RGB', (W, sum(r.height for r in mrows)), (40, 40, 40))
        y = 0
        for r in mrows:
            sheet.paste(r, (0, y)); y += r.height
        sheet.save(out / f'{name}-motion.png')
    if len(rows) < 1:
        return
    sheet = Image.new('RGB', (rows[0].width, sum(r.height for r in rows)), (40, 40, 40))
    y = 0
    for r in rows:
        sheet.paste(r, (0, y)); y += r.height
    sheet.save(out / 'compare-stills.png')
    (out / 'probe.json').write_text(json.dumps(probes))
    print('wrote', out)
    if a.probe:
        for name, items in probes.items():
            for i in range(0, len(items), 24):
                batch = items[i:i + 24]
                r = subprocess.run(['node', str(ROOT / 'tools/screens/stock-paths.mjs')], input=json.dumps(batch),
                                   capture_output=True, text=True, cwd=ROOT)
                (out / f'probe-{name}-{i // 24}.log').write_text(r.stdout + r.stderr)
                print(name, i, 'rc', r.returncode, (r.stdout + r.stderr).strip().splitlines()[-1][:200])


STRESS = [
    # (label, knobs, events, picks): corners that deepen or multiply the teeth
    ('square', dict(DEFAULTS, morph=1.0, stack=0.0, ensemble=0.0), [(0.05, 'on', [36])], [0.3, 0.42, 0.55, 0.7]),
    ('square-stack', dict(DEFAULTS, morph=1.0, stack=1.0, ensemble=0.0), [(0.05, 'on', [36])], [0.3, 0.42, 0.55, 0.7]),
    ('saw-dry', dict(DEFAULTS, morph=0.0, stack=0.5, ensemble=0.0), [(0.05, 'on', [24])], [0.4]),
    ('scoop-24', dict(DEFAULTS, morph=0.8, stack=1.0, dive=0.0, ensemble=0.0), [(0.05, 'on', [36])], [0.06, 0.1, 0.2]),
    ('dive-24', dict(DEFAULTS, morph=0.8, stack=1.0, dive=1.0, ensemble=0.0), [(0.05, 'on', [36])], [0.06, 0.1, 0.2]),
    ('all-dirt', dict(DEFAULTS, morph=1.0, stack=1.0, ensemble=0.0, noise=1.0, squash=1.0, drive=1.0),
     [(0.05, 'on', [36, 40, 43, 48, 52, 55, 60, 64])], [0.1, 0.3, 0.5]),
    ('high-note', dict(DEFAULTS, morph=1.0, stack=1.0, ensemble=0.0, noise=1.0), [(0.05, 'on', [96])], [0.3]),
    ('release', dict(DEFAULTS, morph=1.0, stack=1.0, ensemble=0.0), [(0.05, 'on', [36]), (0.3, 'off')], [0.32, 0.6]),
]


def gif(name, out):
    """tools/screens' default timeline (C2 0.4-1.4 s, C2-G2-C3 1.8-2.8 s, 3.5 s) as motion.gif +
    a <= 64 KiB preview.gif."""
    import common
    out.mkdir(parents=True, exist_ok=True)
    picks = [i * DT for i in range(int(3.5 / DT))]
    got = run(name, DEFAULTS, [(0.4, 'on', [36]), (1.4, 'off'), (1.8, 'on', [36, 43, 48]), (2.8, 'off')], 3.5, (), picks)
    ims = [tile(got[p][0], got[p][1], f'{p:.2f} s').crop((0, 0, 480, 220)) for p in picks]
    (out / f'{name}-motion.gif').write_bytes(common.gif_bytes(ims, picks, 30))
    data, kind = common.preview(ims, picks)
    (out / f'{name}-preview.{kind}').write_bytes(data)
    print('wrote', out)


def stress(name, out):
    out.mkdir(parents=True, exist_ok=True)
    items, used = [], 0
    for label, knobs, events, picks in STRESS:
        got = run(name, knobs, events, picks[-1], (), list(picks))
        for p, (sc, _) in got.items():
            items += sc.probe(f'{label}@{p}')
    (out / f'stress-{name}.json').write_text(json.dumps({name: items}))
    print('wrote', out / f'stress-{name}.json', len(items), 'polygons')


if __name__ == '__main__':
    main()
