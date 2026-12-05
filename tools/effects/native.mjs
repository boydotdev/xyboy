// Execute the same packet stream as the host effect shim on real BF707 code.
import fs from 'node:fs';
import {Cpu,SP,RETS} from '../xyemu/cpu.mjs';
import {Memory} from '../xyemu/memory.mjs';
const [dir]=process.argv.slice(2);
const symbols=new Map(fs.readFileSync(dir+'/symbols.txt','utf8').split('\n').map(l=>{const t=l.trim().split(/\s+/);return[t.at(-1),parseInt(t[0],16)];}));
const sym=n=>{const a=symbols.get('_'+n);if(!a)throw Error(n);return a;};
const base=0x8d44a000,mem=new Memory();mem.map('module',base,0x100000).u8.set(fs.readFileSync(dir+'/module.bin'));mem.map('stack',0x11a00000,0x80000);
const cpu=new Cpu(mem),stop=0xfffffff0;
function call(n){cpu.r[SP]=0x11a7ff00;cpu.r[RETS]=stop;cpu.pc=sym(n);const t=cpu.cycles;cpu.run(stop,2e6);return cpu.cycles-t;}
const input=fs.readFileSync(dir+'/packets.bin'),packetWords=265,output=[],cycles=[];
for(let at=0;at<input.length;at+=packetWords*4){
 if(input.readInt32LE(at))call('fx_reset');
 for(const [name,offset,count] of [['fx_params',1,8],['fx_left',9,64],['fx_right',73,64],['fx_key_left',137,64],['fx_key_right',201,64]]){
  for(let i=0;i<count;++i)mem.write32(sym(name)+i*4,input.readInt32LE(at+(offset+i)*4));
 }
 cycles.push(call('fx_run'));
 output.push(Buffer.from(mem.bytes(sym('fx_left'),256)),Buffer.from(mem.bytes(sym('fx_right'),256)));
}
const raw=Buffer.concat(output);fs.writeFileSync(dir+'/native.raw',raw);
const same=raw.equals(fs.readFileSync(dir+'/host.raw'));
const sorted=[...cycles].sort((a,b)=>a-b),mean=cycles.reduce((a,b)=>a+b,0)/cycles.length;
const report={blocks:cycles.length,bit_identical:same,mean_cycles:mean,p99_cycles:sorted[Math.floor(sorted.length*.99)],max_cycles:sorted.at(-1),max_percent_core:100*sorted.at(-1)/580499,cycles};
fs.writeFileSync(dir+'/native.json',JSON.stringify(report,null,2));console.log(JSON.stringify({...report,cycles:undefined}));if(!same)process.exitCode=1;
