// Task 2704 probe 2: does the stock mixer construct and PROCESS an effect written into an
// auxiliary slot other than 14/15, and does any instrument send reach it?
// Usage: node tools/fxroles/aux-slot.mjs <package-dir> <slot> <effect-id>
import fs from 'node:fs';
import {boot,hex} from '../perf/harness.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
const [pkg,slotArg,idArg]=process.argv.slice(2);const SLOT=+slotArg,ID=+idArg;
const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
const TYPE=0x8403f808,CUR=0x84049c40,SLOTS=0x84c6e3b8,A=0x080f0000,B=0x080f0200;
const set=(t,i,v)=>m.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
setupTrack(m,0,[40,'reese',19,0x40000000]);
for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,0x7fffffff);
const render=bp=>{m.bus.bytes(A,512).fill(0);return m.call(F.render,[CTRL,A,B],bp?{bp}:{});};
render();
// Stock API path first (expected no-op for 8..13), then a direct table write.
m.call(F.setEngine,[CTRL,SLOT,ID,0,1]);
const viaApi=m.bus.read32(TYPE+4*SLOT);
if(viaApi!==ID)m.bus.write32(TYPE+4*SLOT,ID);
const logs=[];
for(let b=0;b<12;b++)render();
const vt=m.bus.read32(SLOTS+480*SLOT)>>>0;
const out={slot:SLOT,id:ID,setEngine_stored:viaApi===ID,type:m.bus.read32(TYPE+4*SLOT),constructed:m.bus.read32(CUR+4*SLOT)|0,vtable:hex(vt)};
if(vt){
 const proc=m.bus.read32(vt+16)>>>0;const calls=[];
 for(const [i,v] of [[20,0],[21,0],[22,1],[23,1]])set(0,i,v);
 m.call(F.noteOn,[CTRL,0,45,127,1,0]);
 let e=0;
 for(let b=0;b<40;b++){const r=render({[proc]:c=>calls.push({b,slot:(c.r[0]-SLOTS)/480,inPeak:Math.max(...Array.from({length:64},(_,i)=>Math.abs(m.bus.read32((c.r[1]>>>0)+4*i)|0)))})});if(b>30)for(let i=0;i<128;i++)e+=(m.bus.read32(A+4*i)|0)**2;}
 out.process=hex(proc);out.processSlots=[...new Set(calls.map(c=>c.slot))];
 out.slotCalls=calls.filter(c=>c.slot===SLOT).length;out.slotInputPeak=Math.max(0,...calls.filter(c=>c.slot===SLOT).map(c=>c.inPeak));
 out.outRms=Math.sqrt(e/(9*128))/2147483647;
}
console.log(JSON.stringify(out));
