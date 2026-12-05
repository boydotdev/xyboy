// Task 2704 probe 3: what one more send bus costs. For each send effect in the registry,
// put it in the real FX I slot (14) with Reese sending to it, and report the whole stock render
// block's cycles minus the same scene with FX I empty (= effect DSP + stock send helper), plus the
// delay memory its construction asks stock scratch() for (slots 11/12 have no scratch region).
// ISS cycles, ideal memory; not device CPU. Usage: node tools/fxroles/effect-cost.mjs <package-dir>
import fs from 'node:fs';
import {boot} from '../perf/harness.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
const pkg=process.argv[2];
const map=fs.readFileSync(pkg+'/analysis/module.map','utf8');
const sym=n=>{const x=map.match(new RegExp('0x([0-9a-f]{16})\\s+'+n+'(?:\\s|$)','m'));if(!x)throw Error(n);return parseInt(x[1],16)>>>0;};
const REG=sym('__stock_effect_records'),SCRATCH=0x8d50d9c8,A=0x080f0000,B=0x080f0200,BUDGET=580499;
const str=(m,a)=>{let s='';for(let i=0;i<24&&m.bus.read8(a+i);i++)s+=String.fromCharCode(m.bus.read8(a+i));return s;};
function scene(id){
 const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
 const set=(t,i,v)=>m.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
 setupTrack(m,0,[40,'reese',19,0x40000000]);for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,0x7fffffff);
 const render=bp=>{m.bus.bytes(A,512).fill(0);return m.call(F.render,[CTRL,A,B],bp?{bp}:{});};
 render();if(id!==null)m.call(F.setEngine,[CTRL,14,id,0,1]);
 const scratch=[];for(let b=0;b<12;b++)render({[SCRATCH]:c=>scratch.push(c.r[1]>>>0)});
 for(const [i,v] of [[20,0],[21,0],[22,1],[23,0]])set(0,i,v);
 if(id!==null)for(let i=0;i<8;i++)set(14,i,.75);
 m.call(F.noteOn,[CTRL,0,45,127,1,0]);
 const cyc=[];for(let b=0;b<80;b++){const r=render();if(b>=16)cyc.push(r.cyc);}
 return {m,scratch,mean:cyc.reduce((a,b)=>a+b,0)/cyc.length,max:Math.max(...cyc)};
}
const base=scene(null);
const ids=[];for(let i=0;i<63;i++){const a=REG+48*i;if(base.m.bus.read32(a)&&base.m.bus.read32(a+12)===21)ids.push([i,str(base.m,a+16)]);}
const rows=[{id:null,name:'(FX I empty)',render_mean:Math.round(base.mean),render_max:base.max}];
for(const [id,name] of ids){const s=scene(id);rows.push({id,name,scratch_bytes:s.scratch.reduce((a,b)=>a+b,0),scratch_requests:s.scratch.length,
 added_mean:Math.round(s.mean-base.mean),added_max:s.max-base.max,added_max_pct:+(100*(s.max-base.max)/BUDGET).toFixed(2)});}
console.log(JSON.stringify(rows));
