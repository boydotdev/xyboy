// Exercise custom machines through the OS audio path in a generated private image.
import fs from 'node:fs';
import {boot} from './harness.mjs';
import {F, CTRL, PARAMS, setupTrack, initAudio} from './stock.mjs';
import {writeWav} from './wav.mjs';
const [packagePath, output] = process.argv.slice(2);
if (!packagePath || !output) throw new Error('usage: node tools/perf/review.mjs PACKAGE OUTPUT');
const layout = JSON.parse(fs.readFileSync(packagePath + '/layout.json'));
fs.mkdirSync(output,{recursive:true});
const m = boot(packagePath + '/candidate/os.ldr');
initAudio(m,{post:false});
const A=0x080f0000, B=0x080f0200;
// Prime the stock mixer before attributing its one-time initialization to a machine.
setupTrack(m,0,[32,'simple',10,0x40000000]);
m.bus.bytes(A,512).fill(0);
console.log('stock mixer warm-up cycles',m.call(F.render,[CTRL,A,B]).cyc);
const manifest = JSON.parse(fs.readFileSync(packagePath + '/manifest.json'));
for(const {path} of manifest.collection){
  const id = path.split('/').at(-1), identity = layout.machines[id];
  console.log('testing',id);
  setupTrack(m,0,[identity.engine,id,19,0x40000000]);
  m.call(F.setParam,[PARAMS,0,23,0x7fffffff]);
  for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,0x7fffffff);
  for(let note=48;note<56;note++)m.call(F.noteOn,[CTRL,0,note,127,1,0]);
  const samples=new Int32Array(120*128); let max=0; const cycles=[];
  for(let b=0;b<120;b++){
    if(b===80)for(let note=48;note<56;note++)m.call(F.noteOff,[CTRL,0,note,1]);
    m.bus.bytes(A,512).fill(0);const call=m.call(F.render,[CTRL,A,B]);max=Math.max(max,call.cyc);cycles.push(call.cyc);
    for(let i=0;i<128;i++)samples[b*128+i]=m.bus.read32(A+4*i)|0;
  }
  writeWav(output+'/'+id+'.wav',samples);
  fs.writeFileSync(output+'/'+id+'.json',JSON.stringify({id,engine:identity.engine,cycles,nonzero:samples.some(x=>x!==0)},null,2));
  console.log(id,identity.engine,'max OS block cycles',max,'at block',cycles.indexOf(max),'steady mean',Math.round(cycles.slice(4,80).reduce((a,b)=>a+b,0)/76),'nonzero',samples.some(x=>x!==0));
}
