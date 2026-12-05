"""Markdown report per machine from audit.py + sweep.py + native display cycles."""
import json, subprocess
from pathlib import Path

import audit, build, common, sweep, timeline

STRESS = '''length 4
0.2 on C2
0.2-3.2 ramp {p0} 0 1
0.2-3.2 ramp {p1} 1 0
0.2-3.2 ramp {p2} 0 1
0.2-3.2 ramp {p3} 1 0
0.6 on E2 G2 B2 D3 F3 A3 C4
1.0 show {a0}
1.4 show {a1}
1.8 show {a2}
2.2 show {a3}
2.6 off all
2.7 on C1
3.0 reduced on
3.4 reduced off
3.5 track 5
3.6 on C2
'''


def stress_timeline(m):
    ids = [p['id'] for p in m.params]
    alts = [next((p['id'] for i, p in enumerate(m.params) if i >= 4 and m.positions[i] == k), ids[k]) for k in range(4)]
    return STRESS.format(p0=ids[0], p1=ids[1], p2=ids[2], p3=ids[3], a0=alts[0], a1=alts[1], a2=alts[2], a3=alts[3])


def display_cost(m):
    """Blackfin cycles of display() per frame on the ISS, worst case over the default and the
    stress timeline, plus host/native frame equality."""
    out = {}
    for name, text in (('default', timeline.DEFAULT), ('stress', stress_timeline(m))):
        recs = timeline.Timeline(m.definition, text).frames()
        host = m.host_frames(recs)
        nat, cycles = m.native_frames(recs)
        same = sum(1 for (a, ra), (b, rb) in zip(host, nat) if ra == rb)
        out[name] = dict(frames=len(cycles), max=max(cycles), mean=round(sum(cycles) / len(cycles)),
                         first=cycles[0], native_identical=same == len(host),
                         differing=len(host) - same, invalid=sum(1 for f, _ in host if not f.valid))
    worst = max(v['max'] for v in out.values())
    out['worst'] = worst
    # One 60 Hz GUI frame on the 400 MHz GUI core: 400e6 / 60.06 cycles.
    out['share_of_frame'] = worst / (400e6 / timeline.DEVICE_FPS)
    return out


def preset_sheet(m):
    """Each preset 100 ms after a note-on (the attack pose), for point 5's look."""
    tiles, labels = [], []
    for name, vals in m.definition.get('presets', {}).items():
        values = [vals.get(p['id'], p['default']) for p in m.params]
        recs = timeline.Timeline(m.definition, f'length {sweep.ATTACK_T + 0.02}\n{sweep.NOTE_T} on {sweep.NOTE}',
                                 values=values).frames()
        n = sum(1 for r in recs if r['op'] == 1)
        images, _ = common.render_all(m, recs, m.host_frames(recs), only={n - 1})
        tiles.append(images[n - 1].resize((480, 220), common.Image.LANCZOS)); labels.append(name)
    return common.contact_sheet(tiles, labels, cols=min(4, max(1, len(tiles))))


def git(*args):
    return subprocess.run(['git', '-C', str(build.ROOT), *args], capture_output=True, text=True).stdout.strip()


def fmt(x, n=1):
    return f'{x:.{n}f}'


def run(m, out_dir, ref='task/2651', preset=None):
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    start = [p['default'] for p in m.params]
    if preset:
        start = [m.definition['presets'][preset].get(p['id'], p['default']) for p in m.params]
    note = audit.NOTES.get(m.id, 36)
    binary = build.host(m.folder)
    data = dict(machine=m.id, note=note, commit=git('rev-parse', '--short', 'HEAD'),
                sdk=subprocess.run(['git', '-C', str(build.sdk_root()), 'rev-parse', '--short', 'HEAD'],
                                   capture_output=True, text=True).stdout.strip())
    data['headers'] = audit.header_table(m, start)
    data['audio'] = audit.audio_sweep(m, start, note, binary)
    data['enums'] = audit.enum_boundaries(m, start, note, binary, data['audio'])
    sw = sweep.run(m, start)
    # A control that is silent at the defaults (an LFO at zero depth) is measured on screen in
    # the context where the audio sweep heard it, as well.
    ctxs = dict(audit.contexts(m, start))
    for a in data['audio']:
        e = sw['params'][a['index']]
        if a['context'] != 'defaults' and any('no visible response' in v for v in e['verdict']):
            again = sweep.run(m, ctxs[a['context']], only=[a['index']])['params'][0]
            again['context'] = a['context']
            again['verdict'] = [f"{v} (with {a['context']})" for v in again['verdict']]
            sw['params'][a['index']] = again
    for pose in sweep.POSES:
        im = sweep.sheet(m, sw, pose)
        im.save(out_dir / f'sweep-{pose}.png', optimize=True)
        (out_dir / f'sweep-{pose}-preview.png').write_bytes(sweep.preview(m, sw, pose))
    data['screen'] = sweep.summary(sw)
    data['presets'] = audit.presets(m, note, binary)
    preset_sheet(m).save(out_dir / 'presets.png', optimize=True)
    data['destinations'], data['destination_issues'] = audit.destinations(m)
    data['compat'] = audit.compat(m, ref, note) if ref else None
    data['display'] = display_cost(m)
    data['code'] = audit.code_paths(m)
    for a in data['audio']:
        a.pop('_bands', None)
    (out_dir / 'audit.json').write_text(json.dumps(data, indent=1, default=str))
    md = markdown(m, data)
    (out_dir / 'audit.md').write_text(md)
    return data, md


def findings(m, d):
    """Mechanical findings, one line each."""
    f = []
    by = {}
    for r in d['headers']:
        by.setdefault(r['id'], []).append(r)
    for pid, rows in by.items():
        bad = [r for r in rows if not r['ok']]
        if bad:
            ex = '; '.join(f"{r['value']*100:.0f}% \"{r['header']}\" ({r['note']})" for r in bad[:3])
            f.append(f"header `{pid}`: {len(bad)}/{len(rows)} values disagree with the definition: {ex}"
                     f"{' …' if len(bad) > 3 else ''}")
        differ = [r for r in rows if r['ok'] and not r['builder_ok']]
        if differ:
            ex = '; '.join(f"device \"{r['header']}\" vs builder \"{r['builder']}\"" for r in differ[:3])
            f.append(f"header `{pid}`: the builder shows a different value or unit at {len(differ)}/{len(rows)} "
                     f"positions: {ex}{' …' if len(differ) > 3 else ''}")
        long = sorted(set(r['header'] for r in rows if not r['length_ok']))
        if long:
            f.append(f"header `{pid}`: longer than 5 characters: {', '.join(repr(x) for x in long)}")
    for e in d['enums']:
        if not e['ok']:
            f.append(f"enum `{e['id']}`: sound switches at {e['audio_changes']} but the definition's labels change at "
                     f"{e['expected']} ({e['context']})")
    for a in d['audio']:
        for n in a['notes']:
            f.append(f"audio `{a['id']}`: {n}")
    for e in d['screen']['params']:
        for n in e['verdict']:
            f.append(f"screen `{e['id']}`: {n}")
    for w in d['screen']['warnings']:
        f.append(f'frame: {w}')
    if d['screen']['invalid']:
        f.append(f"frame: {d['screen']['invalid']} invalid frames (the device skips them)")
    for i in d['destination_issues']:
        f.append(f'destinations: {i}')
    for p in d['presets']:
        if p['missing']:
            f.append(f"preset {p['name']}: missing {', '.join(p['missing'])} (loads the default)")
    c = d['compat']
    if c and not c.get('error') and not c['identical']:
        bad = [r['case'] for r in c['cases'] if not r['saved_project']]
        f.append(f"compat vs {c['ref']}: audio differs for {', '.join(bad[:6])}{'…' if len(bad) > 6 else ''}")
    for k in ('default', 'stress'):
        if not d['display'][k]['native_identical']:
            f.append(f"display: native Blackfin frames differ from the host build in {d['display'][k]['differing']} "
                     f"of {d['display'][k]['frames']} frames ({k} timeline)")
    return f


def markdown(m, d):
    L = [f"# {m.definition['name']} — mapping audit", '',
         f"Generated by `tools/screens/screens.py audit` at xyboy `{d['commit']}`, SDK `{d['sdk']}`. "
         f"Audio: one voice, MIDI note {d['note']}, {audit.SECONDS:g} s from note start, before the OS envelope; "
         f"other parameters at the defaults. Sweep sheets (`sweep-idle/attack/held.png`) and `audit.json` are written "
         f"beside the generated report under the private work directory.", '']
    fs = findings(m, d)
    L += ['## Mechanical findings', '']
    L += [f'- {x}' for x in fs] or ['- none']
    L += ['', '## 1. Mapping the voice uses', '',
          'Enum boundaries: where a fine scan of the control changes the audio, against where the definition\'s '
          'labels change (`floor((word >> 16) * n / 32768)`).', '']
    if d['enums']:
        L += ['| Parameter | Labels | Audio switches at | Definition switches at | OK |', '|---|---|---|---|---|']
        for e in d['enums']:
            L.append(f"| {e['id']} | {', '.join(e['labels'])} | {e['audio_changes']} | {e['expected']} | "
                     f"{'yes' if e['ok'] else '**no**'} |")
    else:
        L.append('No enum parameters.')
    L += ['', 'Code that reads each parameter (for the human check of continuous mappings):', '']
    for i, p in enumerate(m.params):
        mp = p['mapping']
        desc = ', '.join(f'{k} {v}' for k, v in mp.items() if k != 'kind')
        L.append(f"- **{i} {p['id']}** — {mp['kind']} ({desc}), display `{p.get('display')}`")
        for line in d['code'].get(i, [])[:6]:
            L.append(f'  - `{line}`')
    L += ['', '## 2. Headers', '',
          'Device header with the parameter shown at its position, against the definition\'s mapped value and '
          'the builder\'s text for the same value.', '',
          '| Parameter | Value | Device header | Definition | Builder | OK |', '|---|---|---|---|---|---|']
    for r in d['headers']:
        ok = 'yes' if r['ok'] and r['length_ok'] else f"**no** {r['note']}" + ('' if r['length_ok'] else ' (>5 chars)')
        if r['ok'] and not r['builder_ok']:
            ok += ' (builder differs)'
        L.append(f"| {r['id']} | {r['value']*100:.1f}% | `{r['header']}` | {r['definition']} | `{r['builder']}` | {ok} |")
    L += ['', '## 3. Audio response', '',
          'Per step: audible change between neighbouring positions (mean dB over time x 1/3-octave bands). '
          'Feature: the one named for the control (audit.RELEVANT) or else the most responsive of RMS, centroid, '
          'brightness (centroid above 1.5 f0), flatness, low-band ratio (< 1.5 f0) and motion (spread of frame level '
          'and centroid over the second); ρ = its rank correlation with the control.', '',
          '| Parameter | Context | RMS dB (0 → 1) | Centroid Hz (0 → 1) | Feature (0 → 1), ρ | 0 vs 1 dB | Step change dB | Notes |',
          '|---|---|---|---|---|---|---|---|']
    for a in d['audio']:
        fe = a['features']
        L.append(f"| {a['id']} | {a['context']} | {fmt(fe['rms_db'][0])} → {fmt(fe['rms_db'][-1])} | {fe['centroid'][0]:.0f} → "
                 f"{fe['centroid'][-1]:.0f} | {a['feature']} ({fe[a['feature']][0]:.3g} → {fe[a['feature']][-1]:.3g}), {a['rho']:+.2f} | {a['span']:.1f} | "
                 f"{' '.join(fmt(x) for x in a['distances'])} | {'; '.join(a['notes']) or 'ok'} |")
    L += ['', '## 4. Screen response', '',
          'Mean pixel change (% of full scale) of the drawing area between 0/25/50/75/100 %, the parameter '
          'shown, in three poses: idle, attack (100 ms after a note-on), held (500 ms).', '',
          '| Parameter | Idle span, steps | Attack span, steps | Held span, steps | Weak spots |', '|---|---|---|---|---|']
    for e in d['screen']['params']:
        cells = [f"{e[p + '_span']:.1f} ({' '.join(f'{x:.1f}' for x in e[p + '_diffs'])})" for p in sweep.POSES]
        ctx = f" ({e['context']})" if e.get('context') else ''
        L.append(f"| {e['id']}{' (alt)' if e['alternate'] else ''}{ctx} | {' | '.join(cells)} | {'; '.join(e['verdict']) or 'ok'} |")
    L += ['', '## 5. Presets and destinations', '',
          '| Preset | Headers | RMS dB | Centroid Hz | Motion | Values |', '|---|---|---|---|---|---|']
    for p in d['presets']:
        vals = ', '.join(f'{k} {v}' for k, v in p['values'].items())
        L.append(f"| {p['name']} | {' · '.join(p['headers'])} | {p['rms_db']} | {p['centroid']} | {p['motion']} | {vals} |")
    L += ['', 'LFO engine destinations (Value / Random / Element) in device order, and mod-matrix targets:', '',
          '| # | Destination | Encoder icon | Alternate | Mod matrix |', '|---|---|---|---|---|']
    for r in d['destinations']:
        L.append(f"| {r['index']} | {r['name']} | {r['encoder']} | {'yes' if r['alternate'] else ''} | {r['matrix']} |")
    L += ['', '## 6. Appended-parameter compatibility', '']
    c = d['compat']
    if not c:
        L.append('Not run.')
    elif c.get('error'):
        L.append(c['error'])
    else:
        L.append(f"Against `{c['ref']}`: {c['old_count']} → {c['new_count']} parameters"
                 f"{' (appended: ' + ', '.join(c['appended']) + ')' if c['appended'] else ''}"
                 f"{'; renamed ids: ' + str(c['renamed']) if c['renamed'] else ''}. "
                 f"Old project (appended slots 0): **{'bit-identical' if c['identical'] else 'DIFFERENT'}** over "
                 f"{len(c['cases'])} cases (defaults, presets, each parameter at 0 and 1). New defaults identical: "
                 f"{sum(r['new_defaults'] for r in c['cases'])}/{len(c['cases'])}.")
    dc = d['display']
    L += ['', '## Display cost', '',
          f"Blackfin ISS cycles of `display()` per frame (ideal memory): default timeline max {dc['default']['max']:,} "
          f"(mean {dc['default']['mean']:,}), stress timeline max {dc['stress']['max']:,} (mean {dc['stress']['mean']:,}); "
          f"worst {dc['worst']:,} = {dc['share_of_frame']*100:.1f}% of a 60 Hz frame on the 400 MHz GUI core. "
          f"Native frames {'match' if dc['default']['native_identical'] and dc['stress']['native_identical'] else 'DIFFER from'} "
          f"the host build.", '']
    return '\n'.join(L) + '\n'
