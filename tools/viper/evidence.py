#!/usr/bin/env python3
"""Build reproducible screen evidence outside the checkout; --before is a read-only Build 8.4 machine.
Run with the SDK venv Python and OPEN_XY_SDK set. Also validates native/host bytes and stock
polygon raster costs for every selected control/state pose. No device operations.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import math
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import common
import raster
import sweep
import timeline


def polygons(m, records, frames, picks):
    art = m.artwork()
    result = []
    frames = iter(frames)
    index = 0
    for record in records:
        if record['op'] == 0:
            art = m.artwork()
            continue
        fr, _ = next(frames)
        art.apply(fr)
        if index in picks:
            paths = []
            for el in art.elements:
                if el.tag != 'path':
                    continue
                matrix = raster.mul(el.parent_m, el.m)
                for pts, closed in el.subs:
                    assert closed
                    world = [raster.apply(matrix, x, y) for x, y in pts]
                    margin = el.width * math.hypot(matrix[0], matrix[1])
                    if (max(p[0] for p in world) + margin < 0 or min(p[0] for p in world) - margin >= 480
                            or max(p[1] for p in world) + margin < 0 or min(p[1] for p in world) - margin >= 224):
                        continue
                    paths.append(dict(id=f'{index}:{el.id}', points=pts, matrix=matrix,
                                      join={'miter': 0, 'round': 1, 'bevel': 2}[el.join],
                                      width=el.width if el.stroke not in (None, 'none') else 0,
                                      fill=el.fill not in (None, 'none')))
            result.append(paths)
        index += 1
    return result


def probe(batch):
    p = subprocess.run(['node', str(ROOT / 'tools/screens/stock-paths.mjs')],
                       input=json.dumps([path for frame in batch for path in frame]),
                       text=True, capture_output=True, check=True)
    totals = {}
    for f, cycles in re.findall(r'^path (\d+):\S+ (?:prepare|fill|fill-blit|stroke|stroke-blit) (\d+)', p.stdout, re.M):
        totals[int(f)] = totals.get(int(f), 0) + int(cycles)
    assert len(totals) == len(batch)
    assert max(totals.values()) < 6660000, totals
    return totals


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', required=True, type=Path)
    ap.add_argument('--before', required=True)
    args = ap.parse_args(); args.out.mkdir(parents=True, exist_ok=True)
    m = common.Machine(ROOT / 'machines/viper')
    old = common.Machine(args.before)
    report, all_polygons = {}, []
    for context in ('Viper Sub', 'Buzz Saw', 'Chop LFO'):
        start = [m.definition['presets'][context].get(p['id'], p['default']) for p in m.params]
        records, picks = [], []
        count = 0
        for i in range(8):
            for v in sweep.STEPS:
                r, indices = sweep.step_records(m, start, i, v)
                records += r; picks += [count + j for j in indices]
                count += sum(x['op'] == 1 for x in r)
        host = m.host_frames(records); native, cycles = m.native_frames(records)
        assert len(host) == len(native) and all(a[1] == b[1] for a, b in zip(host, native))
        assert all(f.valid for f, _ in host)
        all_polygons += polygons(m, records, host, set(picks))
        report[context] = dict(native_host_identical=True, frames=len(host), poses=len(picks),
                               peak=max(cycles), mean=round(sum(cycles)/len(cycles)))
        print(context, report[context], flush=True)
    # State sheet and paired before/after, same controls and clock on both revisions.
    states = [('idle', 'length .25'), ('attack', 'length .34; 0.3 on C2'),
              ('held / mono', 'length .8; 0.3 on C2'), ('release', 'length 1.1; 0.3 on C2; 0.8 off all'),
              ('chord', 'length .8; 0.3 on C2 E2 G2 B2 C3 E3 G3 B3'),
              ('reduced motion', 'length .8; 0.3 on C2; 0.4 reduced on')]
    states += [(name, f'length .8; preset {name}; 0.3 on C2') for name in m.definition['presets']]
    after, before, state_labels = [], [], []
    state_records = []
    picks = []; count = 0
    for label, text in states:
        r = timeline.Timeline(m.definition, text).frames()
        host = m.host_frames(r); prior = old.host_frames(r)
        after.append(common.render_all(m, r, host, scale=1, only={len(host)-1})[0][len(host)-1])
        before.append(common.render_all(old, r, prior, scale=1, only={len(prior)-1})[0][len(prior)-1])
        state_labels.append(label)
        state_records += r; count += len(host); picks.append(count-1)
    host = m.host_frames(state_records); native, cycles = m.native_frames(state_records)
    assert all(a[1] == b[1] for a,b in zip(host,native))
    all_polygons += polygons(m, state_records, host, set(picks))
    report['states'] = dict(native_host_identical=True, frames=len(host), poses=len(picks))
    common.contact_sheet(after, state_labels, cols=3).save(args.out/'states.png')
    pairs = [im for a,b in zip(before,after) for im in (a,b)]
    labels = [label+' · '+version for label in state_labels for version in ('Build 8.4','Shard storm')]
    common.contact_sheet(pairs, labels, cols=4).save(args.out/'before-after.png')
    with ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(probe, [all_polygons[i:i+4] for i in range(0,len(all_polygons),4)]))
    totals = [v for r in results for v in r.values()]
    report['stock'] = dict(poses=len(totals), peak=max(totals), mean=round(sum(totals)/len(totals)), batches=results)
    (args.out/'evidence.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS stock', report['stock']['poses'], 'poses; peak', max(totals), flush=True)


if __name__ == '__main__':
    main()
