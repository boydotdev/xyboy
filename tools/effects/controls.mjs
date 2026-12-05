// Executes the built firmware's stock FX header loop and SDK turn hooks. The
// text widget sink is captured, so labels/values come from Blackfin code.
import fs from 'node:fs';import assert from 'node:assert/strict';
import {createMachine} from '../xyemu/boot.mjs';import {SP,FP,RETS} from '../xyemu/cpu.mjs';
const [pkg,out]=process.argv.slice(2);fs.mkdirSync(out,{recursive:true});
const {bus,cpu}=createMachine(pkg+'/candidate/os.ldr',{role:'gui'});
const map=fs.readFileSync(pkg+'/analysis/module.map','utf8');
const sym=n=>{const x=map.match(new RegExp('0x([0-9a-f]{16})\\s+'+n+'(?:\\s|$)','m'));if(!x)throw Error(n);return parseInt(x[1],16)>>>0;};
const stop=0x7ffffff0,area=0x8f100000,words=area+1024,vec=area+800,screen=area+2048,event=area+512;
let shift=0,engine=11,track=14,captured=[],turns=[];
const text=a=>{let s='';for(let i=0;i<100&&bus.read8(a+i);i++)s+=String.fromCharCode(bus.read8(a+i));return s;};
const ret=fn=>c=>{c.r[0]=(typeof fn==='function'?fn(c):fn)>>>0;c.pc=c.r[RETS]>>>0;};
for(const [addr,fn] of Object.entries({
  0x8d4d78cc:()=>track,0x8d585eb4:()=>engine,0x8d51e5bc:()=>shift,
  0x8d4d7c60:()=>vec,0x8d5ff080:c=>{captured.push({widget:c.r[0]>>>0,text:text(c.r[1]>>>0)});return 0;},
  0x8d5ab8ec:c=>{turns.push({track:c.r[1],slot:c.r[2],step:bus.read32(c.r[3]>>>0)});return 0;},
 }))cpu.traps.set(+addr,ret(fn));
// The caller records four arguments on stack. Turn's setter receives R3 as
// its fourth argument only through stack, so record there, not a caller reg.
cpu.traps.set(0x8d5ab8ec,ret(c=>{const ep=bus.read32((c.r[SP]>>>0)+12);turns.push({track:c.r[1],slot:c.r[2],step:bus.read32(ep)});return 0;}));
for(const id of ['ott','compactor'])cpu.traps.set(sym(id+'_ready'),ret(1));
function call(addr,args=[],end=stop){cpu.r[SP]=0x8f0ff000;cpu.r[FP]=0;cpu.r[RETS]=stop;for(let i=0;i<3;i++)cpu.r[i]=args[i]||0;for(let i=3;i<args.length;i++)bus.write32(0x8f0ff000+12+4*(i-3),args[i]);cpu.pc=addr;const t=cpu.cycles;cpu.run(end,1e6);return cpu.cycles-t;}
// Registry population is outside this function-level GUI probe.
for(const [id,n] of [['ott',11],['compactor',21]]){const a=sym('__stock_effect_records')+n*48;bus.write32(a,sym(id+'_fx_factory'));bus.write32(a+4,sym(id+'_fx_parameter_name'));bus.write32(a+12,21);for(let i=0;i<id.length;i++)bus.write8(a+16+i,id.charCodeAt(i));}
// Skip stock redundant integer sprintf; SDK supplies all eight value captions.
cpu.traps.set(0x8d53aa5e,c=>{c.pc=0x8d53aa66;});
bus.write32(vec+4,words);bus.write32(vec+8,words+32);
for(let i=0;i<4;i++){bus.write32(screen+24+4*i,area+3000+i);bus.write32(screen+40+4*i,area+3010+i);}
bus.write32(event,10000);bus.write32(event+4,1);bus.write32(event+8,0);
const frames=[];
for(const [id,number] of [['ott',11],['compactor',21]]){
 engine=number;
 const d=JSON.parse(fs.readFileSync(new URL('../../machines/'+id+'/definition.json',import.meta.url)));
 for(let i=0;i<8;i++)bus.write32(words+4*i,Math.round(d.parameters[i].default*2147483647));
 for(shift=0;shift<2;shift++){
  captured=[];turns=[];
  for(let i=0;i<4;i++)call(sym('sdk_effect_turn'),[0,track,i,event]);
  assert.deepEqual(turns.map(t=>t.slot),Array.from({length:4},(_,i)=>i+4*shift));
  assert(turns.every(t=>t.step===10000));
  // Stop after stock has updated all four title/value pairs, before metering.
  const cycles=call(0x8d53a9cc,[screen],0x8d53aa98);
  const titles=Array.from({length:4},(_,i)=>captured.find(x=>x.widget===area+3010+i)?.text);
  const values=Array.from({length:4},(_,i)=>captured.find(x=>x.widget===area+3000+i)?.text);
  assert.deepEqual(titles,d.parameters.slice(shift*4,shift*4+4).map(p=>p.label.toLowerCase()));
  assert(values.every(x=>x!==undefined));
  frames.push({id,shift:Boolean(shift),titles,values,cycles});
 }
}
fs.writeFileSync(out+'/headers.json',JSON.stringify(frames,null,2));console.log(JSON.stringify(frames,null,2));
