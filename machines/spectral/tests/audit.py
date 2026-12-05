#!/usr/bin/env python3
"""Knob sweeps through the real sample renderer, audio metrics and real headers."""
import argparse,json,os,subprocess,sys,struct,wave
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[3];sys.path.insert(0,str(root/'tools/screens'))
import common,raster
ap=argparse.ArgumentParser();ap.add_argument('work',type=Path);args=ap.parse_args();work=args.work.resolve();machine=root/'machines/spectral'
definition=json.loads((machine/'definition.json').read_text());d=definition['resources']['display'];size=raster.layout(d)['frame_bytes'];defaults=[p['default'] for p in definition['parameters']]
with wave.open(str(work/'samples/rim.wav'),'rb') as f:frames=f.getnframes();rate=f.getframerate();(work/'audit.pcm').write_bytes(f.readframes(frames))
rows={};images=[];labels=[]
for p in range(8):
 row=[];audios=[]
 for value in (0,.25,.5,.75,1):
  controls=defaults[:];controls[p]=value
  # Compression must be evaluated on content in the corresponding level range.
  if p==5:controls[0]=.5
  if p==6:controls[0]=0
  prefix=work/f'audit-{p}-{value:g}';motion=1 if p==7 else 0
  subprocess.run([str(work/'render'),str(work/'audit.pcm'),str(frames),str(rate),str(prefix),'1','261.6255653',str(motion),','.join(map(str,controls))],check=True)
  audio=np.fromfile(str(prefix)+'.raw',dtype='<i4').astype(float)/2147483648;audios.append(audio)
  spectrum=abs(np.fft.rfft(audio*np.hanning(len(audio))));freq=np.fft.rfftfreq(len(audio),1/44100)
  centroid=float((spectrum*freq).sum()/max(spectrum.sum(),1e-20))
  n=50 if p>=4 else 15;data=Path(str(prefix)+'.frames').read_bytes()[n*size:(n+1)*size];input_data=Path(str(prefix)+'.inputs').read_bytes()[n*76:(n+1)*76]
  decoded=raster.Decoded(d,data);art=raster.Artwork(machine,definition);art.apply(decoded)
  im=art.render(scale=1,shown=list(input_data[32:36]),values=struct.unpack_from('<8i',input_data,36),ss=2)
  images.append(im);labels.append(f"{definition['parameters'][p]['label']} {value:.0%}")
  row.append(dict(value=value,rms=float(np.sqrt(np.mean(audio**2))),peak=float(abs(audio).max()),centroid=centroid,header=decoded.header[p%4]))
 different=float(np.sqrt(np.mean((audios[-1]-audios[0])**2)))
 rows[definition['parameters'][p]['id']]=dict(steps=row,endpoint_difference_rms=different,context=controls)
 print(definition['parameters'][p]['id'], 'endpoint difference',different, 'RMS', [round(r['rms'],5) for r in row],flush=True)
 if different<1e-6:raise RuntimeError('inaudible endpoint control '+definition['parameters'][p]['id'])
common.contact_sheet(images,labels,cols=5).save(work/'mapping-sweep.png');(work/'mapping-audit.json').write_text(json.dumps(rows,indent=2)+'\n')
