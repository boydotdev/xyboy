#!/usr/bin/env python3
"""Host/native packet comparison and reproducible sound examples for send effects.
Outputs belong outside the checkout. Needs OPEN_XY_SDK and the local toolchain.
"""
import argparse, json, os, subprocess, sys, wave
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
SUPPORT=Path.home()/'Library/Application Support/OPXY-SDK'
SDK=Path(os.environ['OPEN_XY_SDK'])
sys.path.insert(0,str(SDK))
from tooling.native import CXX_FLAGS

def run(*a,**kw):subprocess.run(list(map(str,a)),check=True,**kw)
def wav(path,pcm):
 with wave.open(str(path),'wb') as f:
  f.setparams((2,2,44100,0,'NONE','not compressed'));f.writeframes(np.clip(pcm*32767,-32768,32767).astype('<i2').tobytes())
def main():
 ap=argparse.ArgumentParser();ap.add_argument('machine',choices=['ott','compactor']);ap.add_argument('output',type=Path);args=ap.parse_args()
 out=args.output.resolve();out.mkdir(parents=True,exist_ok=True);machine=ROOT/'machines'/args.machine
 definition=json.loads((machine/'definition.json').read_text());defaults=[p['default'] for p in definition['parameters']]
 side=args.machine=='compactor'
 call=f'{args.machine}::process(state, '+('opxy::Buffer{scratch,256}, opxy::Sidechain{fx_key_left,fx_key_right}, ' if side else '')+'fx_left,fx_right,fx_params);'
 shim='''#include "fx.cpp"
extern "C" {
opxy::i32 fx_params[8],fx_left[64],fx_right[64],fx_key_left[64],fx_key_right[64];
'''+f'{args.machine}::State state;\nopxy::i32 scratch[256];\nvoid fx_reset(){{{args.machine}::initialize(state);}}\nvoid fx_run(){{{call}}}\n}}\n'
 (out/'shim.cpp').write_text(shim)
 host='''#include <cstdio>
#include "shim.cpp"
int main(int argc,char** argv){if(argc!=3)return 2;FILE* in=fopen(argv[1],"rb"),*out=fopen(argv[2],"wb");if(!in||!out)return 3;int p[265];while(fread(p,4,265,in)==265){if(p[0])fx_reset();for(int i=0;i<8;++i)fx_params[i]=p[1+i];for(int i=0;i<64;++i){fx_left[i]=p[9+i];fx_right[i]=p[73+i];fx_key_left[i]=p[137+i];fx_key_right[i]=p[201+i];}fx_run();fwrite(fx_left,4,64,out);fwrite(fx_right,4,64,out);}fclose(in);fclose(out);}
'''
 (out/'host.cpp').write_text(host)
 includes=['-I'+str(SDK/'sdk/include'),'-I'+str(machine)]
 run('clang++','-O2','-std=c++11','-Wall','-Wextra',*includes,out/'host.cpp','-o',out/'host')
 tc=SUPPORT/'toolchain/bin';objects=[]
 for name,src in [('effect',out/'shim.cpp'),('memory',SDK/'sdk/platform/blackfin/memory.cpp')]:
  run(tc/'bfin-elf-g++',*CXX_FLAGS,*includes,'-S',src,'-o',out/(name+'.s'))
  run(tc/'bfin-elf-as','-mcpu=bf707',out/(name+'.s'),'-o',out/(name+'.o'));objects.append(out/(name+'.o'))
 run(tc/'bfin-elf-as','-mcpu=bf707',SDK/'sdk/platform/blackfin/divide.s','-o',out/'divide.o')
 run(tc/'bfin-elf-ld','-Ttext=0x8d44a000','-e','0','--no-check-sections','-o',out/'module.elf',*objects,out/'divide.o')
 run(tc/'bfin-elf-objcopy','-O','binary',out/'module.elf',out/'module.bin')
 with (out/'symbols.txt').open('w') as f:run(tc/'bfin-elf-objdump','-t',out/'module.elf',stdout=f)
 # Each case is independent; input and external key have unrelated content.
 cases=[];rng=np.random.default_rng(2667);n=64*64;t=np.arange(n)/44100
 audio=np.stack([.45*np.sin(2*np.pi*80*t)+.12*np.sin(2*np.pi*3200*t),.3*np.sin(2*np.pi*121*t)+.08*np.sin(2*np.pi*4200*t)],axis=1)
 key=np.tile((.7*np.sin(2*np.pi*63*t)*np.exp(-t*35))[:,None],(1,2))
 def add(name,p,x=audio,k=key):cases.append((name,p,np.asarray(x),np.asarray(k)))
 add('defaults',defaults)
 for i in range(8):
  for v in [0,.5,1]:
   p=defaults.copy();p[i]=v;add(f'control-{i}-{v}',p)
 if side:
  for mode in [.125,.375,.625,.875]:
   for edge in [0,1]:
    p=[edge]*8;p[7]=mode
    add(f'mode-{mode}-extreme-{edge}',p,audio,np.tile([[1,-1],[-1,1]],(n//2,1)))
 add('all-max',[1]*8)
 add('silence',defaults,np.zeros_like(audio),np.zeros_like(key))
 add('full-scale',[1]*8,np.tile([[1,-1],[-1,1]],(n//2,1)))
 for db in [-60,-42,-30,-18,-6]:
  tone=np.tile((10**(db/20)*np.sin(2*np.pi*800*t))[:,None],(1,2));add(f'tone-{db}dB',defaults,tone,np.zeros_like(key))
 for freq in [40,150,800,2500,10000]:
  tone=np.tile((.25*np.sin(2*np.pi*freq*t))[:,None],(1,2));p=defaults.copy();p[0]=0 if not side else p[0];add(f'crossover-{freq}',p,tone,np.zeros_like(key))
 # Four-second musical comparison: transient rich bass/percussion, then silence.
 duration=44100*4;mt=np.arange(duration)/44100;phase=mt%.5
 bass=.25*np.sin(2*np.pi*(55*mt+2*np.sin(2*np.pi*2*mt)))+.06*np.sin(2*np.pi*1760*mt)
 drums=.55*np.sin(2*np.pi*(50*phase+3*(1-np.exp(-phase*30))))*np.exp(-phase*25)
 hats=rng.uniform(-1,1,duration)*.09*np.exp(-(mt%.125)*100)
 program=np.stack([bass+hats,bass-hats*.6],axis=1);keys=np.tile(drums[:,None],(1,2))
 if not side:program+=keys
 program[-4410:]=0;keys[-4410:]=0
 size=(len(program)//64)*64;program=program[:size];keys=keys[:size]
 for name,preset in definition['presets'].items():add('music-'+name,list(preset.values()),program,keys)
 packets=[];offset=0;index=[]
 for name,p,x,k in cases:
  blocks=len(x)//64;index.append({'name':name,'start':offset,'blocks':blocks,'parameters':p});offset+=blocks
  for b in range(blocks):
   quant=lambda a:np.clip(np.rint(np.asarray(a)*2147483647),-2147483648,2147483647).astype('<i4')
   packets.append(np.concatenate([np.array([b==0],dtype='<i4'),quant(p),quant(x[b*64:b*64+64,0]),quant(x[b*64:b*64+64,1]),quant(k[b*64:b*64+64,0]),quant(k[b*64:b*64+64,1])]))
 np.concatenate(packets).astype('<i4').tofile(out/'packets.bin');(out/'cases.json').write_text(json.dumps(index,indent=2))
 run(out/'host',out/'packets.bin',out/'host.raw')
 # Native pass covers every control and stress/tone case; music checked via host
 # and stock-mixer integration separately, keeping the ISS run bounded.
 native_blocks=next(c['start'] for c in index if c['name'].startswith('music-'))
 packetdata=(out/'packets.bin').read_bytes();hostdata=(out/'host.raw').read_bytes()
 (out/'packets.bin').write_bytes(packetdata[:native_blocks*265*4]);(out/'host.raw').write_bytes(hostdata[:native_blocks*128*4])
 run('node',ROOT/'tools/effects/native.mjs',out)
 (out/'packets.bin').write_bytes(packetdata);(out/'host.raw').write_bytes(hostdata)
 rendered=np.frombuffer(hostdata,dtype='<i4').reshape(-1,2,64).transpose(0,2,1).reshape(-1,2)/2147483647
 metrics=[]
 for case in index:
  x=rendered[case['start']*64:(case['start']+case['blocks'])*64]
  metrics.append({**case,'peak':float(np.max(np.abs(x))),'rms':float(np.sqrt(np.mean(x*x)))})
  if case['name'].startswith('music-'):
   wav(out/(case['name']+'.wav'),x)
 wav(out/'music-input.wav',program);wav(out/'music-key.wav',keys)
 (out/'metrics.json').write_text(json.dumps(metrics,indent=2))
 print(f'{len(cases)} cases; {native_blocks} native blocks; WAV comparisons in {out}')
if __name__=='__main__':main()
