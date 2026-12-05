// Callers of stock addresses: relative CALL/JUMP.L (e2/e3) and absolute CALL.A (de00 hi lo 0).
import fs from 'node:fs';import path from 'node:path';import os from 'node:os';
import {readLdr} from '../xyemu/ldr.mjs';
const {blocks}=readLdr(path.join(os.homedir(),'Library/Application Support/OPXY-SDK/private/stock-1.2.0/os.ldr'));
const targets=new Set(process.argv.slice(2).map(Number));
for(const b of blocks){if(!b.payload)continue;const p=b.payload;
 for(let i=0;i+4<=p.length;i+=2){const w0=p.readUInt16LE(i),w1=p.readUInt16LE(i+2);const site=b.target+i;
  if((w0&0xfe00)===0xe200){let off=((w0&0xff)<<16)|w1;if(off&0x800000)off-=1<<24;const t=(site+off*2)>>>0;if(targets.has(t))console.log((w0&0x100?'CALL':'JUMP.L')+' 0x'+site.toString(16)+' -> 0x'+t.toString(16));}
  if(w0===0xde00&&i+8<=p.length&&p.readUInt16LE(i+6)===0){const t=((w1<<16)|p.readUInt16LE(i+4))>>>0;if(targets.has(t))console.log('CALL.A 0x'+site.toString(16)+' -> 0x'+t.toString(16));}
  if(p.readUInt32LE(i)>>>0&&targets.has(p.readUInt32LE(i)>>>0))console.log('ptr 0x'+site.toString(16)+' -> 0x'+(p.readUInt32LE(i)>>>0).toString(16));
 }}
