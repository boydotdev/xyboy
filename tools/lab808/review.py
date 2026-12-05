#!/usr/bin/env python3
"""Render the actual Transfer display, verify ISS/host equality and write review media.
Usage: OPEN_XY_SDK=... venv/bin/python3 tools/lab808/review.py /private/output
"""
import json, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/screens'))
import common, timeline
from PIL import Image
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
m=common.Machine(ROOT/'machines/lab808')
names=['CTM Ring 808','Deep Clip 808','Clipped Ring','808 Kick']
images=[]; reports=[]
for name in names:
    tl=f'length 5; preset {name}; 0.2 on C2; 1.2 on Eb2; 2.0 on G1; 2.5 off all'
    recs=timeline.Timeline(m.definition,tl).frames()
    host=m.host_frames(recs);native,cycles=m.native_frames(recs)
    assert len(host)==len(native)
    assert all(a[1]==b[1] for a,b in zip(host,native)),name
    assert all(fr.valid for fr,_ in host),name
    ims,art=common.render_all(m,recs,host,scale=1)
    assert not art.warnings and not art.skipped,(art.warnings,art.skipped)
    images.append(ims)
    reports.append(dict(preset=name,frames=len(host),native_identical=True,cycles_peak=max(cycles),cycles_mean=round(sum(cycles)/len(cycles))))
    print(name,reports[-1],flush=True)
# Add an explicit idle/released comparison to the four sounding states.
picks=[images[0][0]]+[x[100] for x in images]+[images[3][-1]]
labels=['Idle: grid only']+[n+' / playing' for n in names]+['Released: grid only']
common.contact_sheet(picks,labels,cols=3).save(out/'808lab-transfer-native-states.png')
cmd=['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','972x488','-r','30','-i','-','-an','-c:v','libx264','-pix_fmt','yuv420p','-crf','18','-movflags','+faststart',str(out/'808lab-transfer-native.mp4')]
p=subprocess.Popen(cmd,stdin=subprocess.PIPE)
for i in range(0,len(images[0]),2):
    frame=common.contact_sheet([x[i] for x in images],names,cols=2)
    assert frame.size==(972,488),frame.size
    p.stdin.write(frame.convert('RGB').tobytes())
p.stdin.close();assert p.wait()==0
(out/'native-review.json').write_text(json.dumps(reports,indent=2)+'\n')
