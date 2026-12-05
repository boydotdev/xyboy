// Task 2704 probe 4: which parameter words of each track the stock audio render reads
// (PARAMS + track*0xe8 + word*4, 58 words). Proves what an auxiliary track's vector means to
// audio, i.e. which words FX III/IV may not reuse. Usage: node tools/fxroles/param-reads.mjs <package-dir>
import {boot} from '../perf/harness.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
const pkg=process.argv[2];
const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
const A=0x080f0000,B=0x080f0200,STRIDE=0xe8,WORDS=58;
const set=(t,i,v)=>m.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
setupTrack(m,0,[40,'reese',19,0x40000000]);for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,0x7fffffff);
const render=()=>{m.bus.bytes(A,512).fill(0);return m.call(F.render,[CTRL,A,B]);};
render();m.call(F.setEngine,[CTRL,14,5,0,1]);m.call(F.setEngine,[CTRL,15,0,0,1]);
for(const [i,v] of [[20,.5],[21,.5],[22,.5],[23,.5]])set(0,i,v);
for(const t of [8,9,10,11,12,13,14,15])for(let i=0;i<8;i++)set(t,i,.5);
m.call(F.noteOn,[CTRL,0,45,127,1,0]);
for(let b=0;b<8;b++)render();
const mem=m.cpu.mem,orig=mem.read32.bind(mem),seen=Array.from({length:16},()=>new Set());
const lo=PARAMS,hi=PARAMS+16*STRIDE;
mem.read32=a=>{a>>>=0;if(a>=lo&&a<hi){const o=a-lo;seen[Math.floor(o/STRIDE)].add((o%STRIDE)>>2);}return orig(a);};
for(let b=0;b<16;b++)render();
mem.read32=orig;
const names=['i1','i2','i3','i4','i5','i6','i7','i8','brain','punch','midi','cv','audio-in','tape','fx1','fx2'];
for(let t=0;t<16;t++)console.log(String(t).padStart(2),names[t].padEnd(8),[...seen[t]].sort((a,b)=>a-b).join(','));
