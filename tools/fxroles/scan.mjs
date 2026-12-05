// Task 2704 probe 1: effect registry + what the stock mixer does with an effect type in
// auxiliary slots 8..13. Usage: node tools/fxroles/scan.mjs <package-dir>
import fs from 'node:fs';
import {boot,hex} from '../perf/harness.mjs';
import {F,CTRL,PARAMS,setupTrack,initAudio} from '../perf/stock.mjs';
const pkg=process.argv[2];
const map=fs.readFileSync(pkg+'/analysis/module.map','utf8');
const sym=n=>{const x=map.match(new RegExp('0x([0-9a-f]{16})\\s+'+n+'(?:\\s|$)','m'));if(!x)throw Error(n);return parseInt(x[1],16)>>>0;};
const m=boot(pkg+'/candidate/os.ldr');initAudio(m,{post:false});
const REG=sym('__stock_effect_records'),TYPE=0x8403f808,CUR=0x84049c40,SLOTS=0x84c6e3b8;
const str=a=>{let s='';for(let i=0;i<24&&m.bus.read8(a+i);i++)s+=String.fromCharCode(m.bus.read8(a+i));return s;};
const reg=[];for(let i=0;i<63;i++){const a=REG+48*i,f=m.bus.read32(a)>>>0;if(f)reg.push({id:i,factory:hex(f),name:str(a+16),w12:m.bus.read32(a+12)});}
console.log(JSON.stringify(reg));
console.log('type table',Array.from({length:16},(_,t)=>m.bus.read32(TYPE+4*t)).join(','));
console.log('cur table ',Array.from({length:16},(_,t)=>m.bus.read32(CUR+4*t)|0).join(','));
console.log('slot vt   ',Array.from({length:16},(_,t)=>hex(m.bus.read32(SLOTS+480*t))).join(' '));
