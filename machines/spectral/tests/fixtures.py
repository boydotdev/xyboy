#!/usr/bin/env python3
"""Original, redistributable tonal percussion for review; writes outside the repo."""
import argparse, math, wave, struct, random
from pathlib import Path
ap=argparse.ArgumentParser();ap.add_argument('out',type=Path);args=ap.parse_args();args.out.mkdir(parents=True,exist_ok=True)
rng=random.Random(2666)
def write(name,values,rate=44100):
 with wave.open(str(args.out/(name+'.wav')),'wb') as w:
  w.setnchannels(1);w.setsampwidth(2);w.setframerate(rate)
  w.writeframes(b''.join(struct.pack('<h',max(-32767,min(32767,round(x*32767)))) for x in values))
for name,ratios,decay in [('rim',[1,1.47,2.19,3.7,5.13,7.92,11.71],.19),('bell',[1,2.01,2.73,4.08,5.41,6.82,9.3],.65),('scrap',[1,1.31,1.91,3.03,4.61,6.17,10.41,15.1],.31)]:
 rate=44100;seconds=1.3;freq=261.6255653
 values=[]
 for n in range(round(rate*seconds)):
  t=n/rate
  y=sum(math.sin(2*math.pi*freq*r*t+.13*k)*math.exp(-t/(decay/(1+k*.12)))/(1+k*.45) for k,r in enumerate(ratios))*.23
  y+=rng.uniform(-1,1)*math.exp(-t/.006)*.12
  values.append(y)
 write(name,values)
write('sine440',[.7*math.sin(2*math.pi*440*n/44100) for n in range(22050)])
write('maximum20s',[.5*math.sin(2*math.pi*(261.6255653+200*(n/882000))*n/44100) for n in range(882000)])
