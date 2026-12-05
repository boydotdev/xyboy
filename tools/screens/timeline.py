"""Scripted display timelines (see docs/screens/tools.md).

One event per line (or separated by ';'); '#' starts a comment. A leading time in seconds
(or a start-end interval for ramps) says when; lines without one apply at t = 0.

    length 3.5               seconds rendered (default 3.5)
    fps 60.06                frame cadence (default: the device's, DEVICE_FPS)
    preset Jawbreaker        start values from a definition preset (default: defaults)
    set bite 0.8             a parameter, normalized 0..1 (id, label or index)
    0.3 on C2 E2             note-ons: note_serial +1 per note, held_notes counts pitches
    1.5 off C2               note-off of a held pitch: held_notes -1, note_off_serial +1
    1.5 off all              release every held pitch
    0.5-2.5 ramp bite 0 1    linear ramp of a parameter over the interval
    1.0 show ratio           show an alternate at its own position (input.shown); `show bite` back
    2.0 reduced on|off       input.reduced_motion (stock 1.2.0 always passes 0 on the device)
    2.5 track 4              input.track (a track change resets NoteTracker baselines)
    3.0 reset                re-enter the page: display_reset, as the device does at screen init
    3.0 elapsed 34           Q10 elapsed per frame from here (34 = a dropped frame at 60 Hz)
"""
import re
import struct

# The OP-XY GUI draws one frame per tearing-effect pulse of its ST7796S panel, whose frame rate
# stock leaves at the controller default: 10^7 / ((168 + 16 + 32 * (15 - 10)) * (480 + 2 + 2))
# = 60.06 Hz. The compositor measures each frame's time (CYCLES, us) and converts it to Q10 with
# a truncating float conversion, so a steady 60 Hz frame arrives as elapsed = 17.
DEVICE_FPS = 1e7 / ((168 + 16 + 32 * 5) * (480 + 2 + 2))
DEVICE_ELAPSED = int(1024 / DEVICE_FPS)
NOTE_NAMES = {'c': 0, 'd': 2, 'e': 4, 'f': 5, 'g': 7, 'a': 9, 'b': 11}
Q31 = 0x7fffffff


def note_number(s):
    if re.fullmatch(r'\d+', s):
        return int(s)
    m = re.fullmatch(r'([a-gA-G])([#b]?)(-?\d+)', s)
    if not m:
        raise SystemExit(f'bad note {s!r} (C4 = 60)')
    return NOTE_NAMES[m[1].lower()] + {'#': 1, 'b': -1, '': 0}[m[2]] + 12 * (int(m[3]) + 1)


def positions(definition):
    return [p.get('control', i) for i, p in enumerate(definition['parameters'])]


def param_index(definition, name):
    ps = definition['parameters']
    if re.fullmatch(r'\d+', name) and int(name) < len(ps):
        return int(name)
    norm = lambda x: x.lower().replace(' ', '').replace('_', '')
    for i, p in enumerate(ps):
        if norm(p['id']) == norm(name) or norm(p['label']) == norm(name):
            return i
    raise SystemExit(f"no parameter {name!r} (have {', '.join(p['id'] for p in ps)})")


def q31(v):
    return max(0, min(Q31, int(round(float(v) * Q31))))


class Timeline:
    def __init__(self, definition, text='', values=None):
        self.definition = definition
        self.length, self.fps = 3.5, DEVICE_FPS
        ps = definition['parameters']
        self.start = [p['default'] for p in ps] if values is None else list(values)
        self.events = []  # (t0, t1, kind, args)
        for raw in re.split(r'[\n;]', text):
            line = raw.split('#')[0].strip()
            if not line:
                continue
            t0 = t1 = 0.0
            m = re.match(r'^(\d+(?:\.\d+)?)(?:-(\d+(?:\.\d+)?))?\s+(.*)$', line)
            if m:
                t0 = float(m[1]); t1 = float(m[2]) if m[2] else t0; line = m[3]
            word, *args = line.split()
            if word == 'length':
                self.length = float(args[0])
            elif word == 'fps':
                self.fps = float(args[0])
            elif word == 'preset':
                name = ' '.join(args)
                presets = definition.get('presets', {})
                if name not in presets:
                    raise SystemExit(f'no preset {name!r} (have {", ".join(presets)})')
                self.start = [presets[name].get(p['id'], p['default']) for p in ps]
            elif word == 'set' and t0 == 0 and not m:
                self.start[param_index(definition, args[0])] = float(args[1])
            elif word in ('set', 'on', 'off', 'ramp', 'show', 'reduced', 'track', 'reset', 'elapsed'):
                self.events.append((t0, t1, word, args))
            else:
                raise SystemExit(f'unknown timeline line {raw.strip()!r}')
        self.events.sort(key=lambda e: e[0])

    def frames(self):
        """Per-frame records: dict(t, op, input bytes, words, shown, held, label)."""
        d = self.definition
        ps = d['parameters']
        pos = positions(d)
        values = list(self.start)
        shown = [0, 1, 2, 3]
        held, serial, off_serial, track, reduced, elapsed = set(), 0, 0, 3, 0, DEVICE_ELAPSED
        if abs(self.fps - DEVICE_FPS) > 1e-6:
            elapsed = int(1024 / self.fps)
        ramps, pending = [], list(self.events)
        out = [dict(t=0.0, op=0, input=bytes(80), label='reset')]
        n = int(round(self.length * self.fps))
        for k in range(n):
            t = k / self.fps
            labels = []
            while pending and pending[0][0] <= t + 1e-9:
                t0, t1, kind, args = pending.pop(0)
                if kind == 'set':
                    values[param_index(d, args[0])] = float(args[1]); labels.append(f'{args[0]}={args[1]}')
                elif kind == 'ramp':
                    ramps.append((t0, t1, param_index(d, args[0]), float(args[1]), float(args[2])))
                    labels.append(f'ramp {args[0]}')
                elif kind == 'on':
                    for a in args:
                        nn = note_number(a)
                        serial += 1
                        held.add(nn)
                    labels.append('on ' + ' '.join(args))
                elif kind == 'off':
                    targets = list(held) if args == ['all'] else [note_number(a) for a in args]
                    for nn in targets:
                        if nn in held:
                            held.discard(nn); off_serial += 1
                    labels.append('off ' + ' '.join(args))
                elif kind == 'show':
                    i = param_index(d, args[0]); shown[pos[i]] = i; labels.append(f'show {ps[i]["id"]}')
                elif kind == 'reduced':
                    reduced = 1 if args[0] in ('on', '1', 'true') else 0; labels.append(f'reduced {args[0]}')
                elif kind == 'track':
                    track = int(args[0]); labels.append(f'track {track}')
                elif kind == 'reset':
                    out.append(dict(t=t, op=0, input=bytes(80), label='reset')); labels.append('reset')
                elif kind == 'elapsed':
                    elapsed = int(args[0]); labels.append(f'elapsed {elapsed}')
            for (t0, t1, i, a, b) in ramps:
                if t0 <= t <= t1 + 1e-9:
                    u = 1.0 if t1 <= t0 else (t - t0) / (t1 - t0)
                    values[i] = a + (b - a) * min(1.0, u)
            words = [q31(v) for v in values] + [0] * (8 - len(values))
            inp = struct.pack('<4iiIII4B8iIII', *[words[s] for s in shown], elapsed, track, serial & 0xffffffff,
                              reduced, *shown, *words, len(held), off_serial & 0xffffffff, max(held) if held else 0xffffffff)
            out.append(dict(t=t, op=1, input=inp, words=words, shown=list(shown), held=len(held),
                            label=', '.join(labels)))
        return out


def stream(records):
    return b''.join(struct.pack('<I', r['op']) + r['input'] for r in records)


DEFAULT = '''length 3.5
0.4 on C2
1.4 off C2
1.8 on C2 G2 C3
2.8 off all
'''
