#!/usr/bin/env python3
"""Display input streams for tools/perfdeep, one per screen state, from tools/screens' timeline
language (the same 84-byte records tools/screens/native.mjs reads: op, then draw::Input).

    display_cases.py MACHINE_DIR OUT_DIR

Writes OUT_DIR/<state>.stream and OUT_DIR/index.json. Every stream starts with a reset (the
device resets at screen init). States: idle page, the default note timeline, the stress ramps
(primaries then alternates), every control swept through its positions, each preset with its
alternates shown, eight held notes up to G#7 with every control ramping, reduced motion, a
track change, and dropped frames (elapsed 34).
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'screens'))
import common  # noqa: E402
import report  # noqa: E402
import sweep  # noqa: E402
import timeline  # noqa: E402


def main():
    folder, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    m = common.Machine(folder)
    d = m.definition
    ids = [p['id'] for p in m.params]
    alts = [i for i in ids[4:]]
    cases = {}
    T = lambda text: timeline.Timeline(d, text).frames()
    cases['idle'] = T('length 0.5')
    cases['default'] = T(timeline.DEFAULT)
    cases['stress'] = T(report.stress_timeline(m))
    start = [p['default'] for p in m.params]
    recs = []
    for i, p in enumerate(m.params):
        for v in sweep.positions_for(p):
            recs += sweep.step_records(m, start, i, v)[0]
    cases['sweep'] = recs
    recs = []
    for name in d.get('presets', {}):
        recs += T(f'preset {name}\n' + timeline.DEFAULT + ''.join(f'\n0 show {a}' for a in alts))
    if recs:
        cases['presets-alternates'] = recs
    ramps = ''.join(f'0.1-1.4 ramp {x} {k % 2} {1 - k % 2}\n' for k, x in enumerate(ids[:4]))
    aramps = ''.join(f'1.5-2.8 ramp {x} {k % 2} {1 - k % 2}\n' for k, x in enumerate(alts))
    shows = ''.join(f'1.5 show {x}\n' for x in alts)
    cases['chord8-ramps'] = T('length 3\n0.05 on C2 E2 G2 B2 D3 F3 A3 C4\n' + ramps + shows + aramps +
                              '2.9 off all\n')
    cases['high-notes'] = T('length 1.5\n0.05 on C7 E7 G7 104\n' + ramps + '1.0 off all\n')
    cases['extremes'] = T('length 1.2\n' + ''.join(f'set {x} 1\n' for x in ids) + '0.05 on C2 104\n' +
                          ''.join(f'0.6 set {x} 0\n' for x in ids) + '1.0 off all\n')
    cases['reduced'] = T('reduced on\n' + report.stress_timeline(m))
    cases['retrigger'] = T('length 1.5\n' + ''.join(f'{0.05 + 0.1 * k:.2f} on C{2 + k % 3}\n{0.1 + 0.1 * k:.2f} off all\n'
                                                     for k in range(13)))
    cases['dropped-frames'] = T('elapsed 34\n' + report.stress_timeline(m))
    cases['track-change'] = T('length 1\n0.1 on C2\n0.4 track 5\n0.5 reset\n0.6 on G2\n0.9 off all\n')
    index = {}
    for name, records in cases.items():
        (out / f'{name}.stream').write_bytes(timeline.stream(records))
        index[name] = sum(1 for r in records if r['op'])
    (out / 'index.json').write_text(json.dumps(index, indent=1) + '\n')


if __name__ == '__main__':
    main()
