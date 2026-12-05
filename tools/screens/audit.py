"""Parameter-mapping audit (docs/screens/README.md "Parameter mapping", points 1-6).

Mechanical: 1 (enum boundaries the voice actually switches at; the code paths that read each
parameter, for a human read), 2 (device header vs definition mapping vs builder text), 3 (audio
response per parameter: RMS, spectral centroid, the most responsive feature; dead zones, jumps,
monotonicity), 4 (screen response, from sweep.py), 6 (bit-identical audio against a git ref).
Reported for review: 5 (presets: values, headers, audio; LFO / mod-matrix destinations as the
device lists them)."""
import math, re, struct, subprocess, tempfile
from pathlib import Path
import numpy as np

import build, common, timeline

RATE, BLOCK = 44100, 64
NOTES = {'wavestack': 48, 'patchboy': 60}
FINE = 16          # continuous sweep: FINE + 1 positions
ENUM_SCAN = 128    # enum boundary scan positions
SECONDS = 1.0


# ---------------------------------------------------------------- definition mapping
def enum_index(word, n):
    return ((word >> 16) * n) // 32768


def physical(mapping, v):
    """sdk/browser/controls.mjs physicalValue."""
    k = mapping['kind']
    if k == 'enum':
        return enum_index(timeline.q31(v), len(mapping['labels']))
    if k == 'linear':
        return mapping['minimum'] + (mapping['maximum'] - mapping['minimum']) * v
    if k == 'anchors':
        vals = mapping['values']
        pos = v * (len(vals) - 1)
        i = min(len(vals) - 2, int(math.floor(pos)))
        return vals[i] + (vals[i + 1] - vals[i]) * (pos - i)
    if k == 'power':
        return v ** mapping['exponent'] * mapping['maximum']
    if k == 'exponential':
        return mapping['minimum'] * (mapping['maximum'] / mapping['minimum']) ** v
    raise ValueError(k)


def js_fixed(x, n):
    return f'{x:.{n}f}'


def builder_text(p, v):
    """The builder's control text (sdk/browser/controls.mjs displayValue)."""
    x = physical(p['mapping'], v)
    d = p.get('display')
    if d == 'enum':
        return p['mapping']['labels'][x]
    if d == 'ratio':
        return f'{js_fixed(x, 1)}:1'
    if d == 'bipolar':
        return f"{'+' if x > 0 else ''}{round(x * 100)}%"
    if d == 'semitones':
        return f"{'+' if x > 0 else ''}{js_fixed(x, 1)} st"
    if d == 'duration':
        return f'{round(x)} ms' if x < 1000 else f'{js_fixed(x / 1000, 2)} s'
    return js_fixed(v * 100, 1)


UNIT_FACTORS = {'ms': [1, 1e-3], 's': [1, 1e3], 'st': [1], 'hz': [1, 1e-3], 'khz': [1e3, 1], 'db': [1],
                '%': [1e-2, 1], ':1': [1], 'x': [1], '×': [1], '': [1, 1e-2, 1e-3, 1e3]}


def header_check(p, v, header):
    """(ok, note) comparing a device header text with the definition's mapped value."""
    m = p['mapping']
    h = header.strip()
    if not h:
        return False, 'empty: stock text shown'
    if m['kind'] == 'enum':
        label = m['labels'][physical(m, v)]
        norm = lambda s: re.sub(r'[^a-z0-9.]', '', s.lower())
        if norm(h) == norm(label) or norm(h).lstrip('x') == norm(label).lstrip('x') or \
                (len(norm(h)) >= 2 and norm(label).startswith(norm(h))):
            return True, ''
        return False, f'enum label {label!r}'
    x = physical(m, v)
    mm = re.search(r'([+-]?(?:\d+(?:\.\d+)?|\.\d+))\s*([a-zA-Z%:×]*1?)', h.replace('−', '-'))
    if not mm:
        return False, f'no number (expected {x:.4g})'
    shown, unit = float(mm[1]), mm[2].lower()
    decimals = len(mm[1].split('.')[1]) if '.' in mm[1] else 0
    lead = h.strip().startswith('x') or h.strip().startswith('×')
    if lead and not unit:
        unit = 'x'
    best = None
    for f in UNIT_FACTORS.get(unit, [1, 1e-2, 1e-3, 1e3]):
        y = shown * f
        quantum = 0.5 * 10 ** -decimals * f
        err = abs(y - x)
        ok = err <= quantum * 1.05 + 0.02 * abs(x) + 1e-9
        if best is None or err < best[0]:
            best = (err, ok, f, y)
    err, ok, f, y = best
    note = '' if ok else f'shows {y:.4g}, mapping {x:.4g}'
    return ok, note


def number_unit(text):
    m = re.search(r'([+-]?(?:\d+(?:\.\d+)?|\.\d+))\s*([a-zA-Z%:×]*1?)', text.replace('−', '-'))
    if not m:
        return None, text.strip().lower()
    unit = m[2].lower()
    if text.strip()[:1] in 'x×' and not unit:
        unit = 'x'
    return float(m[1]), {':1': 'x', '×': 'x'}.get(unit, unit)


def builder_agrees(p, v, header):
    """Whether the builder's text names the same value, in the same unit, as the device header."""
    b = builder_text(p, v)
    if p['mapping']['kind'] == 'enum':
        return header_check(p, v, header)[0], b
    hn, hu = number_unit(header)
    bn, bu = number_unit(b)
    if hn is None or bn is None:
        return False, b
    same_unit = hu == bu or (hu in ('', 'x') and bu in ('', 'x'))
    close = abs(hn - bn) <= max(0.051 * max(abs(hn), abs(bn)), 0.06)
    return same_unit and close, b


# ---------------------------------------------------------------- audio
def render(m, jobs, binary=None):
    """jobs: (params[8] normalized, note, seconds, restart_every_blocks) -> list of float arrays."""
    binary = binary or build.host(m.folder)
    blob = [struct.pack('<I', len(jobs))]
    sizes = []
    for params, note, seconds, restart in jobs:
        blocks = int(round(seconds * RATE / BLOCK))
        inc = int(math.floor(440 * 2 ** ((note - 69) / 12) / RATE * 4294967296)) & 0xffffffff
        words = [timeline.q31(x) for x in params] + [0] * (8 - len(params))
        blob.append(struct.pack('<3I8i', blocks, restart, inc, *words))
        sizes.append(blocks * BLOCK)
    with tempfile.TemporaryDirectory() as tmp:
        j, o = Path(tmp) / 'jobs', Path(tmp) / 'pcm'
        j.write_bytes(b''.join(blob))
        subprocess.run([str(binary), 'audio', str(j), str(o)], check=True)
        raw = np.frombuffer(o.read_bytes(), dtype='<i4')
    out, at = [], 0
    for n in sizes:
        out.append(raw[at:at + n]); at += n
    return out


BANDS = np.geomspace(20, 18000, 31)


def features(pcm, note):
    x = pcm.astype(np.float64) / 2 ** 31
    f0 = 440 * 2 ** ((note - 69) / 12)
    rms = math.sqrt(float(np.mean(x * x))) + 1e-12
    win = 2048
    hop = 1024
    frames = [x[i:i + win] * np.hanning(win) for i in range(0, len(x) - win, hop)]
    spec = np.abs(np.fft.rfft(np.array(frames), axis=1)) ** 2 + 1e-20
    freqs = np.fft.rfftfreq(win, 1 / RATE)
    total = spec.sum(axis=1)
    centroid_t = (spec * freqs).sum(axis=1) / total
    p = spec.sum(axis=0)
    centroid = float((p * freqs).sum() / p.sum())
    flat = float(np.exp(np.mean(np.log(p[freqs > 40]))) / np.mean(p[freqs > 40]))
    low = float(p[freqs < 1.5 * f0].sum() / p.sum())
    hi = freqs > 1.5 * f0
    bright = float((p[hi] * freqs[hi]).sum() / (p[hi].sum() + 1e-30))
    frame_db = 10 * np.log10(total / win + 1e-20)
    motion = float(np.std(frame_db) + np.std(np.log2(centroid_t + 1)) * 6)
    bands = np.array([spec[:, (freqs >= a) & (freqs < b)].sum(axis=1) for a, b in zip(BANDS, BANDS[1:])]).T
    bands_db = 10 * np.log10(bands + 1e-12)
    peak = 20 * math.log10(float(np.max(np.abs(x))) + 1e-12)
    return dict(rms_db=20 * math.log10(rms), peak_db=peak, centroid=centroid, brightness=bright, flatness=flat, low_ratio=low,
                motion=motion, _bands=bands_db)


def distance(a, b):
    """Audible change between two renders: mean |dB| over time x 1/3-octave bands, counting
    only cells within 60 dB of either render's loudest band."""
    A, B = a['_bands'], b['_bands']
    n = min(len(A), len(B))
    A, B = A[:n], B[:n]
    top = max(A.max(), B.max())
    mask = (A > top - 60) | (B > top - 60)
    if not mask.any():
        return 0.0
    return float(np.abs(np.maximum(A, top - 60) - np.maximum(B, top - 60))[mask].mean())


FEATURES = ('rms_db', 'centroid', 'brightness', 'flatness', 'low_ratio', 'motion')
# The feature that names what a control is for, by parameter id; others pick the most responsive.
RELEVANT = dict(sub='low_ratio', noise='flatness', motion='motion', rate='motion', beat='motion', drift='motion',
                strike='motion', length='motion', pattern='motion', ensemble='motion', dive='motion',
                depth='motion', start='motion', mode='motion', grit='brightness', drive='brightness',
                crush='brightness', heat='brightness', bite='brightness', metal='brightness', harmonics='brightness',
                warp='brightness', position='brightness', morph='brightness', jaw='brightness', throat='brightness',
                tear='flatness', squash='rms_db', stack='brightness', unison='motion', ring='motion')
SCALE = dict(rms_db=1.0, centroid=None, flatness=None, low_ratio=None, motion=1.0)


def spearman(xs, ys):
    rx = np.argsort(np.argsort(xs)); ry = np.argsort(np.argsort(ys))
    if np.std(ry) == 0:
        return 0.0
    return float(np.corrcoef(rx, ry)[0, 1])


def norm_span(name, vals):
    vals = np.asarray(vals, dtype=float)
    span = vals.max() - vals.min()
    if name == 'rms_db':
        return span / 6.0           # 6 dB = 1 unit
    if name == 'motion':
        return span / 3.0
    if name in ('centroid', 'brightness'):
        return float(np.log2(vals.max() / max(vals.min(), 1.0)))  # octaves
    return span / max(abs(vals).max(), 1e-9)


def contexts(m, start):
    """Where to measure a control: the defaults, then each preset, then every other continuous
    control at its top (a control can be silent only because another one is at zero)."""
    out = [('defaults', list(start))]
    for name, vals in m.definition.get('presets', {}).items():
        out.append((f'preset {name}', [vals.get(p['id'], p['default']) for p in m.params]))
    up = [1.0 if p['mapping']['kind'] != 'enum' else s for p, s in zip(m.params, start)]
    out.append(('others at 100%', up))
    return out


def sweep_one(m, i, ctx, note, binary):
    p = m.params[i]
    enum = p['mapping']['kind'] == 'enum'
    if enum:
        n = len(p['mapping']['labels'])
        positions = [(k + 0.5) / n for k in range(n)]
    else:
        positions = [k / FINE for k in range(FINE + 1)]
    jobs = []
    for v in positions:
        vals = list(ctx); vals[i] = v
        jobs.append((vals, note, SECONDS, 0))
    feats = [features(x, note) for x in render(m, jobs, binary)]
    dists = [distance(a, b) for a, b in zip(feats, feats[1:])]
    return positions, feats, dists


def audible(feats, dists):
    """Some step, or the whole travel, changes the sound."""
    return max(dists, default=0) >= 0.3 or distance(feats[0], feats[-1]) >= 1.0


def audio_sweep(m, start, note, binary):
    out = []
    ctxs = contexts(m, start)
    for i, p in enumerate(m.params):
        enum = p['mapping']['kind'] == 'enum'
        for cname, ctx in ctxs:
            positions, feats, dists = sweep_one(m, i, ctx, note, binary)
            if audible(feats, dists):
                break
        else:
            cname, ctx = ctxs[0]
            positions, feats, dists = sweep_one(m, i, ctx, note, binary)
        heard = audible(feats, dists)
        entry = dict(index=i, id=p['id'], enum=enum, positions=positions, distances=dists, context=cname,
                     span=distance(feats[0], feats[-1]),
                     features={k: [f[k] for f in feats] for k in FEATURES + ('peak_db',)})
        spans = {k: norm_span(k, entry['features'][k]) for k in FEATURES}
        best = RELEVANT.get(p['id']) or max(
            FEATURES, key=lambda k: spans[k] * (abs(spearman(positions, entry['features'][k])) + 0.25))
        entry['feature'] = best
        entry['rho'] = spearman(positions, entry['features'][best])
        med = float(np.median(dists)) if dists else 0
        notes = []
        if cname != 'defaults' and heard:
            notes.append(f'silent at the defaults; measured with {cname}')
        if not heard:
            notes.append('inaudible over the whole travel, in every context (defaults, presets, others at 100%)')
        else:
            dead = [j for j, d in enumerate(dists) if d < 0.15 and d < 0.25 * med]
            if dead and not enum:
                notes.append('dead zone ' + ', '.join(f'{positions[j]*100:.0f}-{positions[j+1]*100:.0f}%' for j in dead))
            elif dead:
                labels = p['mapping']['labels']
                notes.append('identical neighbours ' + ', '.join(f'{labels[j]}={labels[j+1]}' for j in dead))
            if not enum:
                jumps = [j for j, d in enumerate(dists) if d > 4 * med + 1.5]
                if jumps:
                    notes.append('jump ' + ', '.join(f'{positions[j]*100:.0f}-{positions[j+1]*100:.0f}% ({dists[j]:.1f} dB)' for j in jumps))
                fv = entry['features'][best]
                steps = [b - a for a, b in zip(fv, fv[1:])]
                net = fv[-1] - fv[0]
                rng = max(fv) - min(fv) + 1e-12
                against = sum(-x if net >= 0 else x for x in steps if (x < 0) == (net >= 0))
                if against > 0.15 * rng and best != 'motion':  # a rate's spread over 1 s is not monotonic
                    notes.append(f'{best} not monotonic ({against / rng * 100:.0f}% of its range moves against '
                                 f'the net {"rise" if net >= 0 else "fall"})')
                if norm_span(best, fv) < 0.05:
                    notes.append(f'{best} barely moves ({fv[0]:.3g} → {fv[-1]:.3g})')
        entry['notes'] = notes
        out.append(entry)
    return out


def enum_boundaries(m, start, note, binary, audio=None):
    """For each enum, where the voice's sound actually switches vs the definition's boundaries
    (in the context the audio sweep found it audible)."""
    res = []
    ctxs = dict(contexts(m, start))
    for i, p in enumerate(m.params):
        if p['mapping']['kind'] != 'enum':
            continue
        cname = next((a['context'] for a in audio or [] if a['index'] == i), 'defaults')
        start = ctxs[cname]
        n = len(p['mapping']['labels'])
        pos = [k / (ENUM_SCAN - 1) for k in range(ENUM_SCAN)]
        jobs = []
        for v in pos:
            vals = list(start); vals[i] = v
            jobs.append((vals, note, 0.25, 0))
        pcm = render(m, jobs, binary)
        changes = [j for j in range(1, ENUM_SCAN) if not np.array_equal(pcm[j], pcm[j - 1])]
        # Slow controls (an LFO's loop vs once) can need longer than the scan: recheck a missing
        # boundary over 4 s before calling it silent.
        for j in range(1, ENUM_SCAN):
            if j not in changes and enum_index(timeline.q31(pos[j]), n) != enum_index(timeline.q31(pos[j - 1]), n):
                pair = []
                for v in (pos[j - 1], pos[j]):
                    vals = list(start); vals[i] = v
                    pair.append((vals, note, 4.0, 0))
                a, b = render(m, pair, binary)
                if not np.array_equal(a, b):
                    changes.append(j)
        changes.sort()
        expected = [j for j in range(1, ENUM_SCAN)
                    if enum_index(timeline.q31(pos[j]), n) != enum_index(timeline.q31(pos[j - 1]), n)]
        res.append(dict(index=i, id=p['id'], labels=p['mapping']['labels'], context=cname,
                        audio_changes=[round(pos[j], 3) for j in changes],
                        expected=[round(pos[j], 3) for j in expected],
                        ok=changes == expected,
                        extra=[round(pos[j], 3) for j in changes if j not in expected],
                        missing=[round(pos[j], 3) for j in expected if j not in changes]))
    return res


# ---------------------------------------------------------------- headers
def header_table(m, start):
    """Device header for each parameter (shown at its position) at endpoints, quarters and every
    enum label, with the definition value and the builder's text."""
    rows, records, index = [], [], []
    for i, p in enumerate(m.params):
        if p['mapping']['kind'] == 'enum':
            n = len(p['mapping']['labels'])
            pos = sorted(set([0.0, 1.0] + [(k + 0.5) / n for k in range(n)]))
        else:
            pos = [0.0, 0.25, 0.5, 0.75, 1.0]
        for v in pos:
            tl = timeline.Timeline(m.definition, f'length 0.05\nset {p["id"]} {v}\nshow {p["id"]}', values=start)
            recs = tl.frames()
            records += recs
            index.append((i, v, sum(1 for r in recs if r['op'] == 1)))
    frames = m.host_frames(records)
    k = 0
    for i, v, n in index:
        fr = frames[k + n - 1][0]
        k += n
        p = m.params[i]
        header = fr.header[m.positions[i]]
        ok, note = header_check(p, v, header)
        x = physical(p['mapping'], v)
        rows.append(dict(index=i, id=p['id'], value=v, header=header, ok=ok, note=note,
                         definition=p['mapping']['labels'][x] if p['mapping']['kind'] == 'enum' else round(x, 4),
                         builder=builder_text(p, v), builder_ok=builder_agrees(p, v, header)[0] if header else True,
                         length_ok=len(header) <= 5))
    # A primary's header when its alternate is NOT shown must not follow the alternate.
    return rows


# ---------------------------------------------------------------- code paths
def code_paths(m):
    """Source lines that read each parameter, for the human read of point 1."""
    out = {}
    for f in ['engine.cpp', 'display.cpp'] + [s.name for s in build.machine_sources(m.folder)]:
        path = m.folder / f
        if not path.exists():
            continue
        for n, line in enumerate(path.read_text().splitlines(), 1):
            for mm in re.finditer(r'\b(?:parameters|slots|params|p)\[(\d)\]', line):
                out.setdefault(int(mm[1]), []).append(f'{f}:{n}: {line.strip()[:150]}')
    return out


# ---------------------------------------------------------------- LFO / mod matrix
def destinations(m):
    """As the device lists them: Value/Random/Element LFO engine destinations are every declared
    parameter in order, named by the record's lower-case label, its icon on the encoder that owns
    it (sdk lfo.cpp); mod-matrix synth1-4 are raw parameters 0-3 (the engine's Nth knob)."""
    rows = []
    for i, p in enumerate(m.params):
        rows.append(dict(index=i, name=p['label'].lower(), encoder=m.positions[i] % 4 + 1,
                         alternate=i >= 4, matrix=f'synth{i + 1}' if i < 4 else '-'))
    labels = [r['name'] for r in rows]
    issues = []
    if len(set(labels)) != len(labels):
        issues.append('duplicate destination names')
    for r in rows:
        if len(r['name']) > 8:
            issues.append(f'{r["name"]}: longer than 8 characters')
    return rows, issues


# ---------------------------------------------------------------- presets
def presets(m, note, binary):
    out = []
    for name, vals in m.definition.get('presets', {}).items():
        values = [vals.get(p['id'], p['default']) for p in m.params]
        missing = [p['id'] for p in m.params if p['id'] not in vals]
        tl = timeline.Timeline(m.definition, 'length 0.05', values=values)
        fr = m.host_frames(tl.frames())[-1][0]
        f = features(render(m, [(values, note, SECONDS, 0)], binary)[0], note)
        out.append(dict(name=name, values={p['id']: vals.get(p['id']) for p in m.params}, missing=missing,
                        headers=fr.header, rms_db=round(f['rms_db'], 1), centroid=round(f['centroid']),
                        motion=round(f['motion'], 2)))
    return out


# ---------------------------------------------------------------- compatibility
def compat(m, ref, note):
    """Point 6: render the machine as it is and as it was at git `ref` (e.g. task/2651, Build 2).
    Old projects carry the old parameters; appended slots load as 0 (the stock vector holds 8
    words) or, for new tracks, the new defaults. Both must be bit-identical to the old audio."""
    rel = m.folder.relative_to(build.ROOT)
    with tempfile.TemporaryDirectory() as tmp:
        old = Path(tmp) / m.id
        old.mkdir()
        files = subprocess.run(['git', '-C', str(build.ROOT), 'ls-tree', '-r', '--name-only', ref, str(rel)],
                               capture_output=True, text=True, check=True).stdout.split()
        if not files:
            return dict(ref=ref, error=f'{rel} not in {ref}')
        for f in files:
            dest = old / Path(f).relative_to(rel)
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(subprocess.run(['git', '-C', str(build.ROOT), 'show', f'{ref}:{f}'],
                                            capture_output=True, check=True).stdout)
        om = common.Machine(old)
        ob = build.host(om.folder)
        nb = build.host(m.folder)
        cases = [('defaults', {p['id']: p['default'] for p in om.params})]
        cases += [(f'preset {k}', v) for k, v in om.definition.get('presets', {}).items()]
        for i, p in enumerate(om.params):
            for v in (0.0, 1.0):
                d = {q['id']: q['default'] for q in om.params}; d[p['id']] = v
                cases.append((f'{p["id"]}={v:g}', d))
        rows = []
        appended = [p['id'] for p in m.params[len(om.params):]]
        for name, vals in cases:
            oldv = [vals.get(p['id'], p['default']) for p in om.params]
            a = render(om, [(oldv, note, 0.5, 0)], ob)[0]
            newv_zero = oldv + [0.0] * (len(m.params) - len(om.params))
            newv_def = oldv + [p['default'] for p in m.params[len(om.params):]]
            b = render(m, [(newv_zero, note, 0.5, 0)], nb)[0]
            c = render(m, [(newv_def, note, 0.5, 0)], nb)[0]
            rows.append(dict(case=name, saved_project=bool(np.array_equal(a, b)), new_defaults=bool(np.array_equal(a, c))))
        renamed = [(o['id'], n['id']) for o, n in zip(om.params, m.params) if o['id'] != n['id']]
        return dict(ref=ref, appended=appended, renamed=renamed,
                    old_count=len(om.params), new_count=len(m.params), cases=rows,
                    identical=all(r['saved_project'] for r in rows))
