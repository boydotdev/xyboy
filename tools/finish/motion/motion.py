#!/usr/bin/env python3
"""bin/motion-audit: how quickly and how smoothly a machine's screen moves (task 2738).

    motion-audit [machine ...] [--out DIR] [--no-raster] [--raster-every N] [--json FILE] [--table FILE]

Machines: ids under machines/ (default: every one with a screen) or core ids (fm2op, karplus,
macroosc). For each machine it builds display streams in tools/screens' timeline language, runs
the machine's real display() on the Blackfin ISS (tools/finish/motion/frames.mjs, through
tools/perfdeep's build), applies the frames as stock does (tools/screens/raster.py, 1x, no
antialiasing so pixels compare exactly) and measures, on the drawing area below the header:

  note latency   frames from a note-on to the first visible difference against the same run
                 without the note (0 = the frame that receives the note already shows it)
  knob latency   the same for a +25 % step of each main knob while a note is held, against the
                 held run without the step (the header is reported separately: it is stock text)
  knob settle    frames until the stepped run matches a run that had the new value from the start
  gesture        settle time and overshoot of the note's response: a scalar trajectory (ink mass,
                 ink centroid x/y, whichever moves most) against the idle run; overshoot is the
                 largest swing past the held state opposite to the first excursion, over that excursion
  moving fps     frames per second that visibly change (>= VISIBLE px at 1x) while a note is held,
                 and at idle; a still pose reads 0, motion slower than a pixel per frame reads low
  judder         coefficient of variation of the per-frame changed-pixel count while held
  flicker        pixels oscillating A B A B over four frames (shimmer; motion that passes never
                 does this), % of the drawing area per frame
  motion settle  ms after the note until the per-frame change falls back to the held level (the
                 gesture's own motion has died out; robust for scrolling or live screens)
  reduced        changing frames at idle with reduced motion on (target 0)
  raster         stock 1.2.0 polygon preparation + fill/stroke + blit cycles (tools/screens/
                 stock-paths.mjs, function-level ISS probe) summed over each sampled frame's
                 visible paths, plus that frame's display() cycles; the device frame rate that
                 implies: 60.06 / ceil(total / 6.66 M) (the GUI skips a TE pulse while drawing)
  mirror         COMPLETE frames per second of the screen mirror, from perf-deep's xyscreen
                 baseline (tools/perfdeep/baseline/xyscreen.json)

Limits: ideal-memory ISS; circles are modeled as polygons (stock draws its own), and text, the
header, SVG parsing, cache lifetime and OS scheduling are not in the raster cost. Host rendering is not the device panel.
"""
import argparse, json, math, os, re, subprocess, sys, tempfile
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import build, common, raster, timeline  # noqa: E402

FPS = timeline.DEVICE_FPS
FRAME_BUDGET = 6_660_000
VISIBLE = 20            # pixels that must differ for a frame to count as a visible change
CORE_SCREENS = ['fm2op', 'karplus', 'macroosc']
NOTE = {'wavestack': 'C3', 'wavefile': 'C3', 'patchboy': 'C4'}
T_NOTE, T_OFF, T_LEN = 0.5, 1.5, 2.4      # note gesture timeline
T_HOLD, T_STEP = 0.2, 1.0                 # knob steps happen with a note held since T_HOLD


def machine_dir(mid):
    d = ROOT / 'machines' / mid
    return d if (d / 'definition.json').exists() else build.SUPPORT / 'core-machines/machines' / mid


def frame_index(t):
    return int(math.ceil(t * FPS - 1e-9))


def step_value(p):
    m = p['mapping']
    if m['kind'] == 'enum':
        n = len(m['labels'])
        k = min(n - 1, int(p['default'] * n))
        k2 = k + 1 if k + 1 < n else k - 1
        return (k2 + 0.5) / n
    v = p['default'] + 0.25
    return v if v <= 1 else p['default'] - 0.25


def scenarios(m):
    d = m.definition
    note = NOTE.get(m.id, 'C2')
    s = {
        'idle': f'length {T_LEN}',
        'note': f'length {T_LEN}\n{T_NOTE} on {note}\n{T_OFF} off all',
        'held': f'length {T_LEN}\n{T_HOLD} on {note}',
        'sustain': f'length {T_LEN}\n{T_NOTE} on {note}',
        'reduced': f'length {T_LEN}\nreduced on\n{T_NOTE} on {note}\n{T_OFF} off all',
        'chord': f'length {T_LEN}\n{T_NOTE} on C2 G2 C3\n{T_OFF} off all',
        'max': 'length 1.2\n' + ''.join(f'set {p["id"]} 1\n' for p in m.params) +
               '0.05 on C2 E2 G2 B2 D3 F3 A3 C4\n1.0 off all',
    }
    for i, p in enumerate(m.params[:4]):
        v = step_value(p)
        s[f'knob-{i}'] = f'length {T_LEN}\n{T_HOLD} on {note}\n{T_STEP} set {p["id"]} {v:.6f}'
        s[f'kidle-{i}'] = f'length {T_LEN}\n{T_STEP} set {p["id"]} {v:.6f}'
        s[f'target-{i}'] = f'length {T_LEN}\nset {p["id"]} {v:.6f}\n{T_HOLD} on {note}'
    return {k: timeline.Timeline(d, t).frames() for k, t in s.items()}


def native_runs(m, recs, work):
    sd, fd = work / 'streams', work / 'frames'
    sd.mkdir(parents=True, exist_ok=True)
    for k, r in recs.items():
        (sd / f'{k}.stream').write_bytes(timeline.stream(r))
    subprocess.run(['node', str(HERE / 'frames.mjs'), str(m.folder), str(sd), str(fd)], check=True)
    out = {}
    for k in recs:
        frames = raster.read_frames(fd / f'{k}.frames', m.display)
        cycles = json.loads((fd / f'{k}.cycles.json').read_text())
        out[k] = (frames, cycles)
    return out


def render(m, records, frames, keep=()):
    """1x, un-antialiased RGB arrays of every display call, and the visible polygons (for the
    raster probe) at the call indices in `keep`."""
    art = m.artwork()
    imgs, polys, it, k = [], {}, iter(frames), 0
    for rec in records:
        if rec['op'] == 0:
            art = m.artwork(); continue
        fr, _ = next(it)
        art.apply(fr)
        imgs.append(np.asarray(art.render(scale=1, shown=rec['shown'], values=rec['words'], ss=1), dtype=np.int16))
        if k in keep:
            polys[k] = polygons(art)
        k += 1
    return np.stack(imgs), polys


def polygons(art):
    """Visible closed paths of the current artwork state, as stock-paths.py exports them (circles
    as modeled polygons), plus the count of visible circles among them."""
    out, circles = [], 0
    for el in art.elements:
        if el.id and el.id.startswith(f'{art.prefix}_palette_'):
            continue
        matrix = raster.mul(el.parent_m, el.m)
        subs = el.subs if el.tag == 'path' else None
        if el.tag == 'circle':
            # Stock draws circles itself; the probe only takes polygons. Model one as a closed
            # polygon with a segment every ~3 device px (at least 12) and count it.
            sc = math.sqrt(abs(matrix[0] * matrix[3] - matrix[1] * matrix[2]))
            if sc < 1e-9 or el.r <= 0:
                continue
            n = max(12, min(64, int(2 * math.pi * el.r * sc / 3)))
            subs = [([(el.cx + el.r * math.cos(2 * math.pi * i / n), el.cy + el.r * math.sin(2 * math.pi * i / n))
                      for i in range(n)], True)]
        if subs is None:
            continue
        for pts, closed in subs:
            if not closed or len(pts) < 2:
                continue
            fill = el.fill not in (None, 'none')
            width = el.width if el.stroke not in (None, 'none') else 0
            if not fill and width <= 0:
                continue
            world = [raster.apply(matrix, x, y) for x, y in pts]
            margin = width * math.hypot(matrix[0], matrix[1])
            if (max(p[0] for p in world) + margin < 0 or min(p[0] for p in world) - margin >= 480
                    or max(p[1] for p in world) + margin < 0 or min(p[1] for p in world) - margin >= 224):
                continue
            if abs(matrix[0] * matrix[3] - matrix[1] * matrix[2]) < 1e-9:
                continue
            circles += el.tag == 'circle'
            out.append(dict(points=[list(p) for p in pts], matrix=matrix,
                            join={'miter': 0, 'round': 1, 'bevel': 2}.get(el.join, 0), width=width, fill=fill,
                            circle=el.tag == 'circle'))
    return out, circles


class RasterProbe:
    """Stock-rasterizer cycles per polygon, cached by geometry (colour doesn't change the work)."""

    def __init__(self, cache_file):
        self.file = cache_file
        self.cache = json.loads(cache_file.read_text()) if cache_file.exists() else {}

    @staticmethod
    def key(p):
        return json.dumps([[[round(x, 3), round(y, 3)] for x, y in p['points']], [round(v, 5) for v in p['matrix']],
                           p['join'], round(p['width'], 4), p['fill']])

    def frame_cost(self, polys, circles=True):
        return sum(self.cache[self.key(p)] for p in polys if circles or not p['circle'])

    def run(self, all_polys):
        todo, seen = [], set()
        for p in all_polys:
            k = self.key(p)
            if k not in self.cache and k not in seen:
                seen.add(k); todo.append((k, p))
        for i in range(0, len(todo), 24):
            batch = todo[i:i + 24]
            items = [dict(id=f'q{j}', **{k: v for k, v in p.items() if k != 'circle'}) for j, (_, p) in enumerate(batch)]
            r = subprocess.run(['node', str(ROOT / 'tools/screens/stock-paths.mjs')], input=json.dumps(items), text=True,
                               capture_output=True, cwd=ROOT)
            if r.returncode:
                raise SystemExit(f'stock raster probe failed:\n{r.stdout[-2000:]}\n{r.stderr[-2000:]}')
            costs = {}
            for name, cyc in re.findall(r'^path (q\d+) (?:prepare|fill|fill-blit|stroke|stroke-blit) (\d+)', r.stdout, re.M):
                costs[name] = costs.get(name, 0) + int(cyc)
            for j, (k, _) in enumerate(batch):
                self.cache[k] = costs.get(f'q{j}', 0)
        self.file.write_text(json.dumps(self.cache))


# --------------------------------------------------------------------------- metrics
def body(a):
    return a[:, 20:, :, :]


def changed(a, b):
    """Pixels that differ between two (H, W, 3) frames."""
    return np.any(a != b, axis=-1)


def first_visible(x, ref, k0, stop=None):
    stop = len(x) if stop is None else min(stop, len(x))
    for k in range(k0, stop):
        if changed(x[k], ref[k]).sum() >= VISIBLE:
            return k - k0
    return None


def signals(a):
    """Ink mass (% of the drawing area, brightness-weighted), centroid x, centroid y (px)."""
    lum = a.mean(axis=-1) / 255.0                       # (N, H, W)
    mass = lum.sum(axis=(1, 2))
    H, W = lum.shape[1:]
    ys, xs = np.arange(H)[None, :, None], np.arange(W)[None, None, :]
    safe = np.maximum(mass, 1e-9)
    cx = (lum * xs).sum(axis=(1, 2)) / safe
    cy = (lum * ys).sum(axis=(1, 2)) / safe
    return {'mass': 100 * mass / (H * W), 'x': cx, 'y': cy}


def gesture(note, idle, k_on, k_off):
    """Settle (ms) and overshoot of the note response, from the signal that moves most."""
    sn, si = signals(note), signals(idle)
    plateau = slice(max(k_on, k_off - frame_index(0.3)), k_off)
    best = None
    for name, scale in (('mass', 0.5), ('x', 1.0), ('y', 1.0)):
        d = sn[name] - si[name]
        P = d[plateau].mean()
        win = d[k_on:k_on + frame_index(0.4)] - P
        if not len(win):
            continue
        i = int(np.argmax(np.abs(win)))
        A = win[i]
        size = abs(A) / scale
        if best is None or size > best[0]:
            best = (size, name, d, P, A, i)
    size, name, d, P, A, i = best
    if size < 0.05:
        return dict(signal=None, settle_ms=None, overshoot=None, live=False)
    rel = d[k_on:k_off] - P
    after = rel[i:]
    opposite = (-after if A > 0 else after)
    overshoot = max(0.0, float(opposite.max())) / abs(A) if len(after) else 0.0
    noise = float(np.std(d[plateau]))
    live = noise > 0.25 * abs(A)
    out = np.nonzero(np.abs(rel) > 0.1 * abs(A))[0]
    settle = None if live else (int(out[-1]) + 1 if len(out) else 0) * 1000 / FPS
    return dict(signal=name, excursion=round(float(A), 3), settle_ms=None if settle is None else round(settle),
                overshoot=round(overshoot, 3), live=bool(live))


def motion_settle(a, k_on, k_off):
    """ms after the note-on until the per-frame changed-pixel count stays within the held level."""
    ch = np.array([changed(a[k], a[k - 1]).sum() for k in range(k_on, k_off)])
    plateau = ch[-frame_index(0.3):]
    level = np.percentile(plateau, 90) * 1.15 + VISIBLE
    over = np.nonzero(ch > level)[0]
    return round((int(over[-1]) + 1 if len(over) else 0) * 1000 / FPS)


def smoothness(a, k0, k1):
    """Update rate (fps), judder (CV of changed px), flicker (% of area per frame) over [k0, k1)."""
    seg = a[k0:k1]
    if len(seg) < 3:
        return dict(update_fps=None, judder=None, flicker=None, changed_px=None)
    ch = np.array([changed(seg[k], seg[k - 1]).sum() for k in range(1, len(seg))])
    moving = ch >= VISIBLE
    rate = moving.mean() * FPS
    judder = float(ch[moving].std() / ch[moving].mean()) if moving.sum() > 2 else 0.0
    area = seg.shape[1] * seg.shape[2]
    # flicker: a pixel oscillating with period 2 (A B A B), which motion that passes never does
    flick = [np.logical_and.reduce((changed(seg[k], seg[k - 1]), ~changed(seg[k + 1], seg[k - 1]),
                                    ~changed(seg[k + 2], seg[k]))).sum() for k in range(1, len(seg) - 2)]
    # longest run of identical frames inside a moving stretch (a stall reads as a hitch)
    run, worst = 0, 0
    for mv in moving:
        run = 0 if mv else run + 1
        worst = max(worst, run)
    return dict(update_fps=round(float(rate), 1), judder=round(judder, 2),
                flicker=round(100 * float(np.mean(flick)) / area, 3), changed_px=int(np.median(ch)),
                longest_hold=worst if moving.any() else None)


def audit_machine(mid, out, probe, raster_every):
    m = common.Machine(machine_dir(mid))
    work = out / mid
    work.mkdir(parents=True, exist_ok=True)
    recs = scenarios(m)
    runs = native_runs(m, recs, work)
    calls = {k: [r for r in v if r['op'] == 1] for k, v in recs.items()}
    k_on, k_off, k_step = frame_index(T_NOTE), frame_index(T_OFF), frame_index(T_STEP)
    keep = {'note': set(range(k_on - 6, frame_index(2.0), raster_every)),
            'chord': set(range(k_on, frame_index(1.2), raster_every)),
            'max': set(range(0, frame_index(1.2), max(1, raster_every * 2)))}
    imgs, polys = {}, {}
    for k, r in recs.items():
        imgs[k], polys[k] = render(m, r, runs[k][0], keep.get(k, ()) if probe else ())
    B = {k: body(v) for k, v in imgs.items()}
    res = dict(machine=mid, frames=len(calls['note']),
               router=bool(m.definition.get('resources', {}).get('router')))
    res['note_latency'] = first_visible(B['note'], B['idle'], k_on, k_on + frame_index(0.5))
    res['chord_latency'] = first_visible(B['chord'], B['idle'], k_on, k_on + frame_index(0.5))
    res['gesture'] = gesture(B['note'], B['idle'], k_on, k_off)
    res['chord_gesture'] = gesture(B['chord'], B['idle'], k_on, k_off)
    res['motion_settle_ms'] = motion_settle(B['note'], k_on, k_off)
    res['release_latency'] = first_visible(B['note'], B['sustain'], k_off, k_off + frame_index(0.5))
    res['held'] = smoothness(B['note'], k_on + frame_index(0.3), k_off)
    res['idle'] = smoothness(B['idle'], 1, len(B['idle']))
    red = smoothness(B['reduced'], 1, k_on)
    res['reduced'] = dict(idle_changing_frames=int(sum(changed(B['reduced'][k], B['reduced'][k - 1]).sum() >= VISIBLE
                                                     for k in range(1, k_on))),
                          held_update_fps=smoothness(B['reduced'], k_on + frame_index(0.3), k_off)['update_fps'],
                          note_latency=first_visible(B['reduced'], B['reduced'][[k_on - 1] * len(B['reduced'])], k_on,
                                                     k_on + frame_index(0.5)),
                          idle=red)
    knobs = []
    for i, p in enumerate(m.params[:4]):
        kb, held, tgt = B[f'knob-{i}'], B['held'], B[f'target-{i}']
        lat = first_visible(kb, held, k_step, k_step + frame_index(0.5))
        hdr = None
        fk, fh = runs[f'knob-{i}'][0], runs['held'][0]
        for k in range(k_step, min(len(fk), k_step + 30)):
            if fk[k][0].header != fh[k][0].header:
                hdr = k - k_step; break
        settle = None
        for k in range(k_step, len(kb)):
            if all(changed(kb[j], tgt[j]).sum() < VISIBLE for j in range(k, min(len(kb), k + 6))):
                settle = k - k_step; break
        idle_lat = first_visible(B[f'kidle-{i}'], B['idle'], k_step, k_step + frame_index(0.5))
        knobs.append(dict(id=p['id'], label=p['label'], latency=lat, idle_latency=idle_lat, header_latency=hdr,
                          settle_frames=settle))
    res['knobs'] = knobs
    gesture_sheet(m, B, k_on, work / 'gesture.png')
    dcyc = {k: v[1] for k, v in runs.items()}
    res['display_cycles'] = dict(peak=max(max(v) for v in dcyc.values()),
                                 held_mean=round(float(np.mean(dcyc['note'][k_on:k_off]))))
    res['invalid_frames'] = sum(1 for v in runs.values() for fr, _ in v[0] if not fr.valid)
    if probe:
        polys = {k: v for k, v in polys.items() if v}
        allp = [p for k in polys for (ps, _) in polys[k].values() for p in ps]
        probe.run(allp)
        per = {}
        for k in polys:
            per[k] = {n: (probe.frame_cost(ps) + dcyc[k][n], c, len(ps), probe.frame_cost(ps, False) + dcyc[k][n])
                      for n, (ps, c) in polys[k].items()}
        note_costs = [v[0] for n, v in per['note'].items() if k_on <= n < k_off]
        note_paths = [v[3] for n, v in per['note'].items() if k_on <= n < k_off]
        worst_k, worst_n = max(((k, n) for k in per for n in per[k]), key=lambda kn: per[kn[0]][kn[1]][0])
        worst = per[worst_k][worst_n]
        res['raster'] = dict(held_median=int(np.median(note_costs)), held_peak=int(max(note_costs)),
                             held_median_paths_only=int(np.median(note_paths)),
                             worst_paths_only=int(max(v[3] for k in per for v in per[k].values())),
                             worst=int(worst[0]), worst_case=f'{worst_k}@{worst_n / FPS:.2f}s', paths=worst[2],
                             circles_modeled=max(c for k in per for (_, c, _, _) in per[k].values()),
                             fps_held=round(FPS / math.ceil(max(note_costs) / FRAME_BUDGET), 1),
                             fps_worst=round(FPS / math.ceil(worst[0] / FRAME_BUDGET), 1))
    return res


def gesture_sheet(m, B, k_on, path):
    """The note gesture as a strip: the frame before the note, then 0, 1, 2, 4, 8, 16 and 30 frames
    after it (drawing area, 1x, as measured)."""
    from PIL import Image, ImageDraw
    picks = [(-1, 'before')] + [(d, f'+{d}f {d * 1000 / FPS:.0f}ms') for d in (0, 1, 2, 4, 8, 16, 30)]
    tiles = []
    for d, lab in picks:
        im = Image.fromarray(B['note'][k_on + d].astype('uint8')).resize((240, 100), Image.LANCZOS)
        tiles.append((im, lab))
    sheet = Image.new('RGB', (4 * 244 + 4, 2 * 118 + 4), (40, 40, 40))
    dr = ImageDraw.Draw(sheet)
    for i, (im, lab) in enumerate(tiles):
        x, y = 4 + (i % 4) * 244, 4 + (i // 4) * 118
        sheet.paste(im, (x, y)); dr.text((x + 4, y + 102), f'{m.id} {lab}', fill=(210, 210, 210))
    sheet.save(path, optimize=True)


def mirror_rates():
    d = json.loads((ROOT / 'tools/perfdeep/baseline/xyscreen.json').read_text())
    return {k.split('.', 1)[1]: v['complete_fps'] for k, v in d['paths'].items() if 'complete_fps' in v}


def fmt(v, unit=''):
    return '—' if v is None else f'{v}{unit}'


def table(results, mirror):
    rows = ['| Machine | Note → visible | Knobs → visible (body) | Knob settle | Gesture settle / overshoot | Held moving fps / judder | Flicker held / idle | Idle | Reduced idle | Display peak | Raster held median / worst | Device fps held / worst | Mirror COMPLETE |',
            '| --- | ---: | --- | --- | --- | --- | --- | --- | ---: | ---: | --- | --- | ---: |']
    for r in results:
        g = r['gesture']
        ov = f"{round(100 * g['overshoot'])} %" if g['signal'] and not g.get('live') else ('live' if g.get('live') else 'none')
        gs = f"{r['motion_settle_ms']} ms / {ov}"
        kl = ' '.join(fmt(k['latency']) + ('' if k['latency'] is not None or k['idle_latency'] is None else f"(i{k['idle_latency']})")
                      for k in r['knobs'])
        ks = ' '.join(fmt(k['settle_frames']) for k in r['knobs'])
        h, i = r['held'], r['idle']
        ra = r.get('raster')
        rs = (f"{ra['held_median'] / 1e6:.2f} M / {ra['worst'] / 1e6:.2f} M" +
              (f" ({ra['circles_modeled']} circles; paths only {ra['held_median_paths_only'] / 1e6:.2f} / {ra['worst_paths_only'] / 1e6:.2f})"
               if ra['circles_modeled'] >= 8 else '')) if ra else '—'
        fs = f"{ra['fps_held']:g} / {ra['fps_worst']:g}" if ra else '—'
        idle = 'still' if not i['update_fps'] else f"{i['update_fps']:g} fps"
        nl = 'router' if r['router'] and r['note_latency'] is None else fmt(r['note_latency'])
        rows.append(f"| {r['machine']} | {nl} | {kl} | {ks} | {gs} | {fmt(h['update_fps'])} fps / {fmt(h['judder'])} | "
                    f"{fmt(h['flicker'], ' %')} / {fmt(i['flicker'], ' %')} | {idle} | {r['reduced']['idle_changing_frames']} | "
                    f"{r['display_cycles']['peak']:,} | {rs} | {fs} | {fmt(mirror.get(r['machine']))} |")
    return '\n'.join(rows) + '\n'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('machines', nargs='*')
    ap.add_argument('--out', type=Path)
    ap.add_argument('--no-raster', action='store_true')
    ap.add_argument('--raster-every', type=int, default=3)
    ap.add_argument('--json', type=Path)
    ap.add_argument('--table', type=Path)
    args = ap.parse_args()
    ids = args.machines or sorted(f.name for f in (ROOT / 'machines').iterdir()
                                  if (f / 'display.cpp').exists())
    out = args.out or build.PRIVATE / 'work/motion'
    out.mkdir(parents=True, exist_ok=True)
    probe = None if args.no_raster else RasterProbe(out / 'raster-cache.json')
    results = []
    for mid in ids:
        r = audit_machine(mid, out, probe, args.raster_every)
        (out / mid / 'motion.json').write_text(json.dumps(r, indent=1) + '\n')
        results.append(r)
        print(json.dumps(r), flush=True)
    t = table(results, mirror_rates())
    print(t)
    if args.json:
        args.json.write_text(json.dumps(results, indent=1) + '\n')
    if args.table:
        args.table.write_text(t)


if __name__ == '__main__':
    main()
