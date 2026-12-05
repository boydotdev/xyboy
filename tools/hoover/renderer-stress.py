#!/usr/bin/env python3
"""Probe actual Hoover frames, in bounded batches, on the stock Blackfin renderer.
Writes raw polygons, probe logs and per-pose costs outside the checkout.
"""
import argparse
import itertools
import json
import math
import random
import re
import subprocess
import sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
from common import Machine
from timeline import Timeline
from raster import mul, apply
from wallmock import STRESS


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args(); args.out.mkdir(parents=True, exist_ok=True)
    m = Machine(str(ROOT / 'machines/hoover'))
    poses = []
    def case(label, text, picks):
        records = Timeline(m.definition, text).frames()
        frames = m.host_frames(records)
        art = m.artwork()
        indices = {min(len(frames)-1, round(p*60.062)) for p in picks}
        for i,(frame,_) in enumerate(frames):
            art.apply(frame)
            if i not in indices: continue
            name = f'{label}@{i}'
            shapes=[]
            for el in art.elements:
                if el.tag != 'path': continue
                matrix=mul(el.parent_m,el.m)
                for pts,closed in el.subs:
                    assert closed
                    world=[apply(matrix,x,y) for x,y in pts]
                    if max(x for x,y in world)<0 or min(x for x,y in world)>=480 or max(y for x,y in world)<0 or min(y for x,y in world)>=224: continue
                    shapes.append(dict(id=f'{name}:{el.id}',points=pts,matrix=matrix,join={'miter':0,'round':1,'bevel':2}[el.join],width=el.width if el.stroke not in (None,'none') else 0,fill=el.fill not in (None,'none')))
            poses.append((name,shapes))
    for label,preset,events,pick in [('idle','Mentasm','',.0),('Mentasm','Mentasm','0.05 on C2',.6),('Pad','Pad','0.05 on C3 E3 G3',1),('Warehouse','Warehouse','0.05 on C2',.6)]:
        case(label,f'length {pick+.02}; preset {preset}; {events}',[pick])
    for label,knobs,events,picks in STRESS:
        # wallmock's STRESS predates #2757: its Squash slot is Haas now.
        lines=[f'length {max(picks)+.02}']+[f'set {"haas" if k == "squash" else k} {v}' for k,v in knobs.items()]
        for t,ev,*notes in events:
            lines.append(f'{t} {ev} '+(' '.join(str(n) for n in notes[0]) if notes else 'all'))
        case(label,'; '.join(lines),picks)
    names=['morph','stack','dive','ensemble','noise','haas','drive']  # slot 5: Haas since #2757
    cases=list(itertools.product((0,1),repeat=7))
    rng=random.Random(2712)
    cases += [tuple(rng.random() for _ in names) for _ in range(64)]
    for i,knobs in enumerate(cases):
        text='; '.join([f'set {k} {v}' for k,v in zip(names,knobs)])
        case(f'corner-{i}' if i<128 else f'seed-{i}',f'length .62; {text}; 0.05 on C2 E2 G2; 0.4 off all',[.1,.35,.6] if i<128 else [.35])
    for control in names:
        for value in (0,.25,.5,.75,1):
            case(f'sweep-{control}-{value}',f'length .82; set {control} {value}; 0.3 on C2; 0.65 off all',[.25,.4,.8])
    # Colour has no effect on tessellation. Prove every pose maps to a probed
    # geometry, rather than rerun the same 128 retained cells thousands of times.
    unique={}; references={}
    for name,shapes in poses:
        refs=[]
        for shape in shapes:
            key=json.dumps({k:v for k,v in shape.items() if k!='id'},sort_keys=True)
            if key not in unique: unique[key]=shape
            refs.append(unique[key]['id'])
        references[name]=refs
    items=list(unique.values())
    (args.out/'pose-coverage.json').write_text(json.dumps(references,indent=2))
    (args.out/'polygons.json').write_text(json.dumps(items))
    costs={s['id']:dict(prepare=0,draw=0) for s in items}
    for i in range(0,len(items),20):
        result=subprocess.run(['node',str(ROOT/'tools/screens/stock-paths.mjs')],input=json.dumps(items[i:i+20]),text=True,capture_output=True,cwd=ROOT)
        (args.out/f'probe-{i//20:04}.log').write_text(result.stdout+result.stderr)
        if result.returncode: raise RuntimeError(result.stdout+result.stderr)
        for name,kind,cycles in re.findall(r'^path (\S+:hoover_node_\d+) (prepare|fill|fill-blit|stroke|stroke-blit) (\d+)',result.stdout,re.M):
            costs[name]['prepare' if kind=='prepare' else 'draw']+=int(cycles)
        if i%200==0: print(f'{i+len(items[i:i+20])}/{len(items)} polygons passed',flush=True)
    totals={name:dict(prepare=sum(costs[s]['prepare'] for s in refs),draw=sum(costs[s]['draw'] for s in refs),polygons=len(refs)) for name,refs in references.items()}
    assert all(c['draw']>0 for c in costs.values()), 'unparsed or missing probe result'
    (args.out/'summary.json').write_text(json.dumps(totals,indent=2)+'\n')
    print('PASS',len(poses),'poses;',len(items),'polygons; worst',max(totals.items(),key=lambda x:x[1]['draw']),flush=True)
if __name__=='__main__': main()
