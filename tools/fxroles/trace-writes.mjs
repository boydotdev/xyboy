// Task 2705 probe: which stock render PCs write the render output buffers A/B and the three
// internal 512-byte buses, with Reese on track 0 and one chosen send word up.
// Usage: node tools/fxroles/trace-writes.mjs <package-dir> <word> [t12w3]
import {boot,hex} from '../perf/harness.mjs';
import {RETS} from '../xyemu/cpu.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
const [pkg,wordArg,w3]=process.argv.slice(2);
const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
const A=0x080f0000,B=0x080f0200;const set=(t,i,v)=>m.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
setupTrack(m,0,[40,'reese',19,0x40000000]);for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,0x7fffffff);
const render=()=>{m.bus.bytes(A,512).fill(0);m.bus.bytes(B,512).fill(0);return m.call(F.render,[CTRL,A,B]);};
render();for(const i of [20,21,22,23])set(0,i,0);set(0,+wordArg,1);if(w3)set(12,3,+w3);
m.call(F.noteOn,[CTRL,0,45,127,1,0]);for(let b=0;b<10;b++)render();
const regions={A:[A,512],B:[B,512],fx1:[0x84cb1960,512],fx2:[0x84cb1b60,512],bus3:[0x84cb1d60,512],tmpL:[0x84cb1760,256],tmpR:[0x84cb1860,256]};
const hits={};const mem=m.cpu.mem;const w32=mem.write32.bind(mem);
mem.write32=(a,v)=>{a>>>=0;for(const [k,[b,n]] of Object.entries(regions))if(a>=b&&a<b+n){const key=k+' '+hex(m.cpu.pc)+' rets '+hex(m.cpu.r[RETS]);const h=hits[key]??={n:0,nz:0};h.n++;if(v)h.nz++;}return w32(a,v);};
render();mem.write32=w32;
for(const [k,v] of Object.entries(hits).sort())console.log(k.padEnd(18),JSON.stringify(v));
