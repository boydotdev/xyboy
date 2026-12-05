"""Sweep sheets: every parameter (primary and alternate) at 0/25/50/75/100 % with the others at
a preset, shown at its own position, in three poses: idle (no note yet), attack (100 ms after a
note-on) and held (the note held for half a second). The screen change between neighbouring steps is a number, so a dead or reversed
response is visible without an opinion."""
import json
import numpy as np
from PIL import Image

import common, raster, timeline

STEPS = (0.0, 0.25, 0.5, 0.75, 1.0)
IDLE_T, NOTE_T, ATTACK_T, HELD_T, NOTE = 0.25, 0.3, 0.4, 0.8, 'C2'
POSES = ('idle', 'attack', 'held')


def step_records(m, start, index, value, note=NOTE):
    """One step's timeline: page entered, the parameter shown and set, a note at NOTE_T."""
    name = m.params[index]['id']
    tl = timeline.Timeline(m.definition, f'length {HELD_T + 0.02}\nset {name} {value}\nshow {name}\n'
                           f'{NOTE_T} on {note}', values=start)
    recs = tl.frames()
    calls = [r for r in recs if r['op'] == 1]
    at = lambda t: max(i for i, r in enumerate(calls) if r['t'] <= t + 1e-9)
    return recs, [at(IDLE_T), at(ATTACK_T), at(HELD_T)]


def metrics(img):
    """Image metrics on the drawing area (below the 20 px header) at device size."""
    a = np.asarray(img.convert('RGB'), dtype=np.float32)[20:]
    lum = a.mean(axis=2)
    sat = a.max(axis=2) - a.min(axis=2)
    return dict(ink=float((lum > 40).mean() * 100), brightness=float(lum.mean() / 2.55),
                accent=float(((sat > 60) & (lum > 40)).mean() * 100))


def diff(a, b):
    """Mean absolute pixel change of the drawing area, % of full scale."""
    x = np.asarray(a.convert('L'), dtype=np.float32)[20:]
    y = np.asarray(b.convert('L'), dtype=np.float32)[20:]
    return float(np.abs(x - y).mean() / 2.55)


def positions_for(p, steps=STEPS):
    """0/25/50/75/100 % for continuous controls; each label's centre for enums (8 at most)."""
    if p['mapping']['kind'] != 'enum':
        return list(steps)
    n = len(p['mapping']['labels'])
    ks = list(range(n)) if n <= 8 else sorted(set(round(i * (n - 1) / 7) for i in range(8)))
    return [(k + 0.5) / n for k in ks]


def run(m, start=None, steps=STEPS, only=None):
    """Return {params: [...]} with images (device size) and metrics per step."""
    start = [p['default'] for p in m.params] if start is None else start
    records, picks, layout = [], [], []
    calls = 0
    for i, p in enumerate(m.params):
        if only is not None and i not in only:
            continue
        for v in positions_for(p, steps):
            recs, at = step_records(m, start, i, v)
            n = sum(1 for r in recs if r['op'] == 1)
            at = [calls + a for a in at]
            picks += at
            layout.append((i, v, at))
            records += recs
            calls += n
    frames = m.host_frames(records)
    images, art = common.render_all(m, records, frames, only=set(picks))
    flat = [f for f, _ in frames]
    out = []
    for i, p in enumerate(m.params):
        if only is not None and i not in only:
            continue
        entry = dict(index=i, id=p['id'], label=p['label'], position=m.positions[i],
                     alternate=i >= 4, enum=p['mapping']['kind'] == 'enum', steps=[])
        for (_, v, at) in [x for x in layout if x[0] == i]:
            step = dict(value=v, header=flat[at[-1]].header[m.positions[i]])
            for pose, k in zip(POSES, at):
                step[pose] = images[k].resize((480, 220), Image.LANCZOS)
                step[pose + '_metrics'] = metrics(step[pose])
            entry['steps'].append(step)
        for pose in POSES:
            ims = [s[pose] for s in entry['steps']]
            entry[f'{pose}_diffs'] = [diff(ims[j], ims[j + 1]) for j in range(len(ims) - 1)]
            entry[f'{pose}_span'] = diff(ims[0], ims[-1])
        entry['verdict'] = verdict(entry)
        out.append(entry)
    return dict(params=out, warnings=sorted(art.warnings), invalid=sum(1 for f in flat if not f.valid))


def verdict(e):
    """Weak spots: no response, a dead step, a lopsided travel or an ink reversal."""
    notes = []
    vals = [s['value'] for s in e['steps']]
    name = (lambda j: f'{e["steps"][j]["header"]}→{e["steps"][j + 1]["header"]}') if e['enum'] else \
        (lambda j: f'{vals[j]*100:.0f}-{vals[j + 1]*100:.0f}%')
    for pose in POSES:
        d = e[f'{pose}_diffs']
        if max(d) < 0.15:
            notes.append(f'{pose}: no visible response (max step {max(d):.2f}%)')
            continue
        dead = [name(j) for j, x in enumerate(d) if x < 0.05]
        if dead:
            notes.append(f'{pose}: no visible change {", ".join(dead)}')
        if e['enum']:
            continue
        if max(d) > 4 * (sorted(d)[1] + 0.05):
            j = d.index(max(d))
            notes.append(f'{pose}: lopsided, {max(d):.1f}% of change in {name(j)}')
        ink = [s[f'{pose}_metrics']['ink'] for s in e['steps']]
        dd = [b - a for a, b in zip(ink, ink[1:]) if abs(b - a) > 0.2]
        if max(ink) - min(ink) > 0.5 and dd and any(x > 0 for x in dd) and any(x < 0 for x in dd):
            notes.append(f'{pose}: ink not monotonic ({" ".join(f"{x:.1f}" for x in ink)} %)')
    return notes


def sheet(m, result, pose='attack', title=''):
    """Rows = parameters, columns = steps; each tile labelled with its header and change."""
    from PIL import Image as I
    cols = max(len(e['steps']) for e in result['params'])
    tiles, labels = [], []
    for e in result['params']:
        for j, s in enumerate(e['steps']):
            tiles.append(s[pose])
            ch = f' Δ{e[pose + "_diffs"][j - 1]:.1f}%' if j else f' span {e[pose + "_span"]:.1f}%'
            alt = ' (alt)' if e['alternate'] else ''
            labels.append(f'{e["id"]}{alt} {s["value"] * 100:.0f}% "{s["header"]}"{ch}')
        for _ in range(cols - len(e['steps'])):
            tiles.append(I.new('RGB', (480, 220), (40, 40, 40))); labels.append('')
    return common.contact_sheet(tiles, labels, cols=cols)


def preview(m, result, pose='attack', limit=64 * 1024):
    """A <= 64 KiB PNG of the sweep sheet for say-image: half-size tiles, short labels."""
    import io
    from PIL import Image as I, ImageDraw
    cols = max(len(e['steps']) for e in result['params'])
    tw, th, lh = 240, 110, 12
    for scale in (1.0, 0.85, 0.7, 0.6):
        w, h = int(tw * scale), int(th * scale)
        sheet = I.new('RGB', (cols * (w + 2) + 2, len(result['params']) * (h + lh + 2) + 2), (40, 40, 40))
        dr = ImageDraw.Draw(sheet)
        for r, e in enumerate(result['params']):
            y = 2 + r * (h + lh + 2)
            for c, s in enumerate(e['steps']):
                x = 2 + c * (w + 2)
                sheet.paste(s[pose].resize((w, h), I.LANCZOS), (x, y))
                d = f' Δ{e[pose + "_diffs"][c - 1]:.1f}' if c else ''
                dr.text((x + 2, y + h + lh - 2), f'{e["id"]} {s["header"]}{d}', fill=(210, 210, 210),
                        font=raster.font(10), anchor='ls')
        for colors in (64, 32, 16):
            buf = io.BytesIO()
            sheet.convert('P', palette=I.ADAPTIVE, colors=colors).save(buf, format='PNG', optimize=True)
            if buf.tell() <= limit:
                return buf.getvalue()
    return common.fit_png(sheet, limit)


def summary(result):
    """JSON-safe numbers (no images)."""
    out = []
    for e in result['params']:
        out.append({k: v for k, v in e.items() if k != 'steps'} |
                   dict(steps=[{k: v for k, v in s.items() if k not in POSES} for s in e['steps']]))
    return dict(params=out, warnings=result['warnings'], invalid=result['invalid'])
