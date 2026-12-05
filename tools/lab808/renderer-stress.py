#!/usr/bin/env python3
"""Probe the Transfer tracer on the stock rasterizer: 128 cases, 576 sampled poses.
64 corners across Length/Punch/Clip and eight Ring steps (#2757); 64 seeded samples.
Also covers low/high notes, release and the trace near silence. No device writes.
"""
import itertools, os, random, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
cases=list(itertools.product((0,1),(0,1),(0,1),(0,.125,.25,.4,.55,.7,.85,1)))
rng=random.Random(2717)
cases += [tuple(rng.random() for _ in range(4)) for _ in range(64)]
for start in range(0,len(cases),8):
    batch=cases[start:start+8]
    lines=[f'length {len(batch)*1.5}','fps 60']
    for i,case in enumerate(batch):
        at=i*1.5
        lines += [f'{at} off all', f'{at} reset']
        lines += [f'{at} set {n} {v}' for n,v in zip(('length','punch','clip','ring'),case)]
        note=('C0','C2','C4','C7')[(start+i)%4]
        lines += [f'{at+.03} on {note}', f'{at+.8} off all']
    env=dict(os.environ,PATH_VISIBLE='1',PATH_EVERY='20',PATH_MATCH='lab808_node_')
    with tempfile.TemporaryFile(mode='w+') as log:
        r=subprocess.run([str(root/'bin/check-stock-paths'),'machines/lab808','; '.join(lines)],cwd=root,env=env,stdout=log,stderr=subprocess.STDOUT)
        log.seek(0); output=log.read()
    if r.returncode:
        raise SystemExit(f'Failed cases {start}..{start+len(batch)-1}:\n{output[-5000:]}')
    print(f'Passed {start+len(batch)}/{len(cases)} parameter cases',flush=True)
