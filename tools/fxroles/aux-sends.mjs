// Task 2704 probe 5: where the stock instrument send words 20 (audio-in track 12) and 21 (tape
// track 13) go. Renders Reese with only one send word up and reports master energy against
// the aux track's own controls. Usage: node tools/fxroles/aux-sends.mjs <package-dir>
import {boot} from '../perf/harness.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
const pkg=process.argv[2];
function run(cfg){
 const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
 const A=0x080f0000,B=0x080f0200;const set=(t,i,v)=>m.call(F.setParam,[PARAMS,t,i,Math.round(v*2147483647)]);
 setupTrack(m,0,[40,'reese',19,0x40000000]);for(let t=0;t<16;t++)m.bus.write32(CTRL+0x48+4*t,cfg.vol?.[t]??0x7fffffff);
 const render=()=>{m.bus.bytes(A,512).fill(0);m.bus.bytes(B,512).fill(0);return m.call(F.render,[CTRL,A,B]);};
 render();for(const [t,i,v] of cfg.p)set(t,i,v);m.call(F.noteOn,[CTRL,0,45,127,1,0]);
 let ea=0,eb=0;for(let b=0;b<60;b++){render();if(b>=40)for(let i=0;i<128;i++){ea+=((m.bus.read32(A+4*i)|0)/2147483647)**2;eb+=((m.bus.read32(B+4*i)|0)/2147483647)**2;}}
 return {rmsA:+Math.sqrt(ea/2560).toFixed(5),rmsB:+Math.sqrt(eb/2560).toFixed(5)};
}
const base=[[0,22,0],[0,23,0],[0,20,0],[0,21,0]];
const cases={
 'all sends 0':base,
 'word20=1':[...base,[0,20,1]],
 'word20=1, t12.w3=0':[...base,[0,20,1],[12,3,0]],
 'word20=1, t12.w3=1':[...base,[0,20,1],[12,3,1]],
 'word20=1, t12 vol 0':[...base,[0,20,1]],
 'word21=1':[...base,[0,21,1]],
 'word21=1, t13 vol 0':[...base,[0,21,1]],
 'source vol 0, word20=1':[...base,[0,20,1]],
};
const vols={'word20=1, t12 vol 0':{12:0},'word21=1, t13 vol 0':{13:0},'source vol 0, word20=1':{0:0}};
for(const [k,p] of Object.entries(cases))console.log(k.padEnd(26),JSON.stringify(run({p,vol:vols[k]})));
