// Integration through stock OS voices, track sends, FX slots and mixer.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {boot} from '../perf/harness.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
import {writeWav} from '../perf/wav.mjs';
const [pkg,out]=process.argv.slice(2);fs.mkdirSync(out,{recursive:true});
const map=fs.readFileSync(pkg+'/analysis/module.map','utf8');
const symbol=name=>{const x=map.match(new RegExp('0x([0-9a-f]{16})\\s+'+name+'\\s*$','m'));if(!x)throw Error(name);return parseInt(x[1],16)>>>0;};
const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
const A=0x080f0000,B=0x080f0200,slots=0x84c6e3b8;
const set=(t,i,v)=>m.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
for(const t of [0,1]){setupTrack(m,t,[t===0?40:32,t===0?'reese':'simple',t===0?19:10,0x40000000]);set(t,23,1);}
for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,0x7fffffff);
const render=bp=>{m.bus.bytes(A,512).fill(0);return m.call(F.render,[CTRL,A,B],bp?{bp}:{});};
render();m.call(F.setEngine,[CTRL,14,21,0,1]);m.call(F.setEngine,[CTRL,15,21,0,1]);
for(let b=0;b<20;b++)render();
const vtable=symbol('compactor_fx_vtable');
assert.equal(m.bus.read32(slots+14*480)>>>0,vtable);
assert.equal(m.bus.read32(slots+15*480)>>>0,vtable);
// Key source on track0 -> FXI, program track1 -> FXII.
for(const t of [0,1]){set(t,20,0);set(t,21,0);}
set(0,22,1);set(0,23,0);set(1,22,0);set(1,23,1);
for(const t of [14,15])for(const [i,v] of [[0,0],[1,.4285714286],[2,0],[3,t===14?1:0],[4,0],[5,0],[6,0],[7,t===14?.625:.375],[23,0],[41,1],[15,1],[39,.5],[38,.5],[52,.5]])set(t,i,v);
m.call(F.noteOn,[CTRL,0,36,127,1,0]);m.call(F.noteOn,[CTRL,1,57,127,1,0]);
// Adapter process callback is shared by both Compactor instances; capture the
// actual callback order and independent input pointers at its real entry.
const fxProcess=m.bus.read32(vtable+16)>>>0,records=[],samples=[],costs=[];
const gainAddress=slot=>slots+slot*480+4+16; // State gain[0], after write/written/hold[2]
for(let b=0;b<160;b++){
 const order=[];
 const cyc=render({[fxProcess]:cpu=>{order.push({slot:(cpu.r[0]-slots)/480,left:cpu.r[1]>>>0,right:cpu.r[2]>>>0,input_peak:Math.max(...Array.from({length:64},(_,i)=>Math.abs(m.bus.read32((cpu.r[1]>>>0)+4*i)|0)))});}}).cyc;
 if(b>8){assert.deepEqual(order.map(x=>x.slot),[14,15]);}
 const input=order.find(x=>x.slot===15);
 if(b>8&&input){
  const fxL=Array.from({length:64},(_,i)=>m.bus.read32(input.left+4*i)|0);
  records.push({block:b,gain:m.bus.read32(gainAddress(15)),peak:Math.max(...fxL.map(Math.abs))});
 }
 costs.push(cyc);for(let i=0;i<128;i++)samples.push(m.bus.read32(A+4*i)|0);
 if(b===79)set(0,22,0); // disable key send, same ongoing notes/program
}
assert(records.slice(0,60).some(x=>x.gain<65536),'external key attenuates program');
assert(records.slice(-20).every(x=>x.gain===65536),'removing key restores unity, no stale key');
writeWav(out+'/stock-sidechain.wav',Int32Array.from(samples));
fs.writeFileSync(out+'/routing.json',JSON.stringify({order:'FX I then FX II',records,cycles:costs,max_cycles:Math.max(...costs)},null,2));
console.log('PASS real stock send order, independent key ducking, zero-key unity; max block',Math.max(...costs));
// Ordinary OTT bus operation, using a fresh stock scene and a single source.
const o=boot(pkg+'/candidate/os.ldr');initAudio(o,{post:false});
const setO=(t,i,v)=>o.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
setupTrack(o,0,[40,'reese',19,0x40000000]);
for(let t=0;t<16;t++)o.bus.write32(CTRL+0x48+4*t,0x7fffffff);
const renderO=()=>{o.bus.bytes(A,512).fill(0);return o.call(F.render,[CTRL,A,B]);};
renderO();o.call(F.setEngine,[CTRL,14,11,0,1]);for(let b=0;b<20;b++)renderO();
for(const [i,v] of [[20,0],[21,0],[22,1],[23,0]])setO(0,i,v);
for(const [i,v] of [[0,0],[1,.5],[2,.5],[3,0],[4,.8],[5,.85],[6,.5],[7,.5]])setO(14,i,v);
setO(14,23,0);setO(14,41,1);setO(14,15,1);setO(14,39,.5);setO(14,38,.5);setO(14,52,.5);
o.call(F.noteOn,[CTRL,0,45,127,1,0]);
const stages=[];
const ottVtable=symbol('ott_fx_vtable'),ottProcess=o.bus.read32(ottVtable+16)>>>0;
let inputPeak=0;
const renderObserved=()=>{o.bus.bytes(A,512).fill(0);return o.call(F.render,[CTRL,A,B],{bp:{[ottProcess]:cpu=>{
 for(let i=0;i<64;i++)inputPeak=Math.max(inputPeak,Math.abs(o.bus.read32((cpu.r[1]>>>0)+4*i)|0));
}}});};
for(const [name,settings] of [['neutral',[]],['full dynamics',[[14,0,1],[14,7,1]]],['wet muted',[[14,2,0]]],['source dry restored',[[14,3,1]]],['send zero',[[0,22,0]]]]){
 for(const [t,i,v] of settings)setO(t,i,v);
 let energy=0,peak=0,minGain=65536;inputPeak=0;
 for(let b=0;b<600;b++){renderObserved();if(b<500)continue;for(let i=0;i<3;i++)minGain=Math.min(minGain,o.bus.read32(slots+14*480+4+28+4*i));for(let i=0;i<128;i++){const x=o.bus.read32(A+4*i)|0;energy+=(x/2147483647)**2;peak=Math.max(peak,Math.abs(x));}}
 stages.push({name,rms:Math.sqrt(energy/(100*128)),peak,input_peak:inputPeak,min_gain:minGain,gains:Array.from({length:3},(_,i)=>o.bus.read32(slots+14*480+4+28+4*i))});
}
fs.writeFileSync(out+'/ott-routing.json',JSON.stringify(stages,null,2));console.log('OTT stages',stages);
assert(stages[0].rms>0);assert(stages[1].min_gain<65536,'OTT downward dynamics active on quiet actual bus with Sensitivity');
assert(stages[2].rms<stages[0].rms*.001,'full-send Dry0 removes original audio');
assert(stages[3].rms>stages[0].rms*.1,'Dry1 preserves the source with silent wet return');
assert(stages[4].rms>stages[0].rms*.1,'send0 preserves original audio');
fs.writeFileSync(out+'/ott-routing.json',JSON.stringify(stages,null,2));console.log('PASS OTT actual send replacement, wet gain, dry restore and zero-send',stages);
