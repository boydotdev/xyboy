#!/usr/bin/env python3
"""Render actual machine audio/screens, using the project's retained rasterizer."""
import argparse,json,os,subprocess,sys,wave,struct
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(root/'tools/screens'))
import common,raster
ap=argparse.ArgumentParser();ap.add_argument('work',type=Path);args=ap.parse_args();work=args.work.resolve();work.mkdir(parents=True,exist_ok=True)
sdk=Path(os.environ['OPEN_XY_SDK']);machine=Path(__file__).resolve().parents[1]
binary=work/'render'
subprocess.run(['clang++','-O2','-std=c++11','-Wall','-Wextra','-I'+str(sdk/'sdk/include'),str(machine/'tests/render.cpp'),'-o',str(binary)],check=True)
definition=json.loads((machine/'definition.json').read_text());d=definition['resources']['display'];frame_bytes=raster.layout(d)['frame_bytes']
reports={};selected=[];labels=[]
cases=[('dry-source','rim','Dry Source',0,261.6255653),('rim-cannon','rim','Rim Cannon',3,65.4063913),('hollow-wub','rim','Hollow Wub',1,65.4063913),('spread-sweep','scrap','Metal Teeth',2,130.8127827),('frozen-bell','bell','Frozen Bell',0,261.6255653),('ghost-tail','bell','Ghost Tail',1,130.8127827)]
for name,sample,preset,motion,hz in cases:
 with wave.open(str(work/'samples'/f'{sample}.wav'),'rb') as w:pcm=w.readframes(w.getnframes());frames=w.getnframes();rate=w.getframerate()
 raw=work/f'{sample}.pcm';raw.write_bytes(pcm)
 controls=definition['presets'][preset];params=','.join(str(controls[x['id']]) for x in definition['parameters']);prefix=work/name
 subprocess.run([str(binary),str(raw),str(frames),str(rate),str(prefix),'3',str(hz),str(motion),params],check=True)
 audio=np.fromfile(str(prefix)+'.raw',dtype='<i4').astype(float)/2147483648
 reports[name]=dict(peak=float(abs(audio).max()),rms=float(np.sqrt(np.mean(audio**2))),preset=preset,source=sample,motion=motion,hz=hz)
 with wave.open(str(prefix)+'.wav','wb') as w:w.setnchannels(1);w.setsampwidth(2);w.setframerate(44100);w.writeframes(np.clip(np.rint(audio*32767),-32768,32767).astype('<i2').tobytes())
 frames_blob=Path(str(prefix)+'.frames').read_bytes();ins=Path(str(prefix)+'.inputs').read_bytes();art=raster.Artwork(machine,definition);images=[]
 for n in range(len(frames_blob)//frame_bytes):
  art.apply(raster.Decoded(d,frames_blob[n*frame_bytes:(n+1)*frame_bytes]));shown=list(ins[n*76+32:n*76+36]);words=struct.unpack_from('<8i',ins,n*76+36)
  images.append(art.render(scale=1,shown=shown,values=words,ss=2))
 if art.skipped or art.warnings:raise RuntimeError((art.skipped,art.warnings))
 images[15].save(str(prefix)+'.png');selected.append(images[15]);labels.append(preset)
 if name in ('rim-cannon','spread-sweep','hollow-wub'):
  (work/(name+'.gif')).write_bytes(common.gif_bytes(images,[n/60.06 for n in range(len(images))],20))
  preview,extension=common.preview(images,[n/60.06 for n in range(len(images))]);(work/(name+'-inline.'+extension)).write_bytes(preview)
 common.contact_sheet([images[n] for n in (0,15,45,90,120,160)],['0ms','250ms','750ms','1.5s','OTT','Release'],cols=3).save(str(prefix)+'-sheet.png')
 print(name,reports[name],flush=True)
common.contact_sheet(selected,labels,cols=3).save(work/'presets.png')
(work/'audio-metrics.json').write_text(json.dumps(reports,indent=2)+'\n')
