// Function-level probe of stock 1.2.0 path tessellation, not a full OS boot.
import fs from 'node:fs';
import {createMachine} from '../xyemu/boot.mjs';
import {SP, FP, RETS} from '../xyemu/cpu.mjs';
import {ROM} from '../xyemu/rom.mjs';
const {bus, cpu} = createMachine(process.env.HOME + '/Library/Application Support/OPXY-SDK/private/stock-1.2.0/os.ldr', {role: 'gui'});
const input = JSON.parse(fs.readFileSync(0, 'utf8'));
const data = process.env.PATH_ONLY ? input.filter(item => item.id === process.env.PATH_ONLY)
  : process.env.PATH_MATCH ? input.filter(item => new RegExp(process.env.PATH_MATCH).test(item.id)) : input;
if (!Array.isArray(data) || !data.length) throw new Error('no polygon paths to probe (circles/text are not supported)');
data.unshift({id: 'control-square', points: [[10,10],[20,10],[20,20],[10,20]], matrix: [1,0,0,1,0,0], fill: true, width: 0});
data.splice(1,0,{id: 'control-stroke', points: [[30,10],[40,10],[40,20],[30,20]], matrix: [1,0,0,1,0,0], fill: false, width: 4});
const STOP = 0x7ffffff0;
let heap = 0x8f200000;
function alloc(n) {
  const p = heap; heap += (n + 7) & ~7;
  if (heap >= 0x8ff00000) throw new Error('probe heap exhausted');
  for(let at=p;at<heap;at+=4) bus.write32(at, 0);
  return p;
}
const ret = (fn) => c => { c.r[0] = fn(c.r) >>> 0; c.pc = c.r[RETS]; };
for (const a of Object.keys(ROM)) cpu.traps.set(Number(a), c => c.romTrap(Number(a)));
cpu.traps.set(0x8d4d32a4, ret(r => alloc(r[0])));
cpu.traps.set(0x8d4d32b4, ret(() => 0));
cpu.traps.set(0x8fed516c, ret(r => alloc(r[0]))); // operator new[]
cpu.traps.set(0x8fed4abc, ret(() => 0)); // operator delete[]
cpu.traps.set(0x8fed4b36, ret(() => 0)); // destructor registration
cpu.traps.set(0x8fed2b34, c => {throw new Error('stock abort from '+c.r[RETS].toString(16));});
cpu.traps.set(0x8c043064, c => {
  const ptr=bus.read32(c.r[SP]+12); let s='';
  for(let p=ptr,i=0;i<160&&bus.read8(p);i++,p++)s+=String.fromCharCode(bus.read8(p));
  throw new Error('stock log: '+s+' args '+bus.read32(c.r[SP]+16)+', '+bus.read32(c.r[SP]+20)+' heap '+(heap-0x8f200000)+' caller '+c.r[RETS].toString(16));
});
cpu.traps.set(0x8fed1048, c => {
  let s=''; for(let p=c.r[0],i=0;i<160&&bus.read8(p);i++,p++)s+=String.fromCharCode(bus.read8(p));
  throw new Error('stock printf format: '+s+' from '+c.r[RETS].toString(16));
});
cpu.traps.set(0x8c043094, c => {
  let s = ''; for (let p=c.r[0];bus.read8(p);p++) s+=String.fromCharCode(bus.read8(p));
  throw new Error('stock assertion: ' + s);
});
function call(fn, args=[], limit=1e7) {
  const r=cpu.r, sp=0x8f100000;
  r[SP]=sp; r[FP]=0; r[RETS]=STOP;
  for(let i=0;i<3;i++) r[i]=args[i]??0;
  for(let i=3;i<args.length;i++) bus.write32(sp+12+4*(i-3),args[i]);
  cpu.pc=fn; const begin=cpu.cycles;
  try { cpu.run(STOP,limit); }
  catch(e) { throw new Error(e.message+' at 0x'+cpu.pc.toString(16), {cause:e}); }
  return cpu.cycles-begin;
}
call(0x8d5ee6b4); // stock trigonometry tables used by stroke expansion
call(0x8d5fd08c); // stock SVG renderer globals + scratch rasterizer
const framebuffer = alloc(480 * 224 * 2), color = alloc(12);
[framebuffer, 480, 224, 960, 0, 0, 480, 224].forEach((v, i) => bus.write32(0x86c0f994 + i * 4, v));
bus.write32(color, 0xffffffff); bus.write32(color + 4, 0xffff); bus.write32(color + 8, 0x07e0f81f);
for (const item of data) {
  if (process.env.PATH_CASE) fs.writeFileSync(process.env.PATH_CASE, JSON.stringify([item]) + '\n');
  const n=item.id;
  const records = [...item.points.map((p,i)=>[i?2:1,...p]), [5]];
  const path=alloc(32), commands=alloc(records.length*32), matrix=alloc(36), style=alloc(20), raster=alloc(64);
  for(let i=0;i<records.length;i++) {
    records[i].slice(1).forEach((v,j)=>bus.write32(commands+32*i+4*j,Math.round(v*1024)));
    bus.write8(commands+32*i+24,records[i][0]);
  }
  bus.write32(path+8,commands);bus.write32(path+12,commands+32*records.length);bus.write32(path+16,commands+32*records.length);
  const [a,b,c,d,x,y]=item.matrix.map(v=>Math.round(v*1024));
  [a,b,0,c,d,0,x,y,1024].forEach((v,i)=>bus.write32(matrix+4*i,v));
  bus.write32(style,0xffffff); bus.write32(style+4,Math.round(item.width*1024)); bus.write32(style+16,4096);
  bus.write32(style+12, Number(process.env.PATH_JOIN ?? item.join ?? 0));
  call(0x8d5eaeee,[raster]);
  console.log('path',n,'prepare',call(0x8d5f90f8,[path]));
  if(item.fill) {
    console.log('path',n,'fill',call(0x8d5fc0fc,[path,raster,matrix]));
    console.log('path',n,'fill-blit',call(0x8d5ebf74,[raster,color,0]));
  }
  if(item.width > 0) {
    console.log('path',n,'stroke',call(0x8d5fb994,[path,style,raster,matrix]),'heap',heap-0x8f200000);
    console.log('path',n,'stroke-blit',call(0x8d5ebf74,[raster,color,0]));
  }
  if(n === 'control-square' || n === 'control-stroke') {
    let pixels = 0;
    for(let p = framebuffer; p < framebuffer + 480 * 224 * 2; p += 2) if(bus.read16(p)) pixels++;
    if(n === 'control-square' ? pixels !== 100 : (pixels < 240 || pixels > 320 || bus.read16(framebuffer+2*(15*480+35))))
      throw new Error(n+': unexpected painted area '+pixels+' or filled stroke centre');
  }
}
console.log('Completed', data.length - 2, 'polygon path instances; stock SVG parsing, curves, cache lifetime and OS scheduling are not covered.');
