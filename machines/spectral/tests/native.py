#!/usr/bin/env python3
"""Native/host analysis, audio and display checks at full pooled polyphony."""
import argparse,concurrent.futures,json,os,re,subprocess
from pathlib import Path
ap=argparse.ArgumentParser();ap.add_argument('work',type=Path);args=ap.parse_args();work=args.work.resolve();work.mkdir(parents=True,exist_ok=True)
root=Path(__file__).resolve().parents[3];definition=json.loads((root/'machines/spectral/definition.json').read_text());defaults=[p['default'] for p in definition['parameters']]
cases=[('default',defaults,65.406, 'rim',96),('all-max',[1]*8,65.406,'rim',64),('all-zero',[0]*8,65.406,'rim',64),('high-alias',[.1,1,0,0,0,0,0,0],12000,'sine440',64),('max-file',defaults,261.625565,'maximum20s',32)]
for i in range(8):
 for value in [0,.5,1]:
  c=defaults[:];c[i]=value;cases.append((f'control-{i}-{value:g}',c,130.8128,'rim',32))
def run(case):
 name,controls,hz,sample,blocks=case
 env=dict(os.environ,TMPDIR=str(work))
 cmd=[str(root/'bin/cycles-sample'),str(root/'machines/spectral'),'--wav',str(work/'samples'/f'{sample}.wav'),'--poly','4','--blocks',str(blocks),'--hz',str(hz),'--set',','.join(map(str,controls))]
 result=subprocess.run(cmd,env=env,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 (work/(name+'-native.log')).write_text(result.stdout)
 if result.returncode:raise RuntimeError(name+'\n'+result.stdout)
 stats={}
 for key,pattern in [('cycles',r'cycles per voice block: mean (\d+), p99 (\d+), max (\d+)'),('prepare',r'preparation: (\d+) cycles .*worst step (\d+)'),('display',r'display cycles per frame: first (\d+), then mean (\d+), max (\d+)')]:
  m=re.search(pattern,result.stdout);stats[key]=list(map(int,m.groups())) if m else []
 print(name,stats,flush=True);return name,stats
results={}
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as executor:
 for name,result in executor.map(run,cases):
  results[name]=result;(work/'native-results.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS',len(results),'native cases; max callback',max(x['cycles'][-1] for x in results.values()))
