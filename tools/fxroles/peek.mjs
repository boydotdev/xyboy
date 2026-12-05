import {Bus} from '../xyemu/bus.mjs';import {loadLdr} from '../xyemu/ldr.mjs';
const bus=new Bus();loadLdr(bus,process.env.HOME+'/Library/Application Support/OPXY-SDK/private/stock-1.2.0/os.ldr');
const hex=v=>'0x'+(v>>>0).toString(16);
for(const a of process.argv.slice(2)){const [addr,kind,n]=a.split(':');const x=Number(addr);
 if(kind==='s'){let s='';for(let i=0;i<64;i++){const c=bus.read8(x+i);if(!c)break;s+=String.fromCharCode(c);}console.log(addr,JSON.stringify(s));}
 else {const o=[];for(let i=0;i<(+n||8);i++)o.push(hex(bus.read32(x+4*i)));console.log(addr,o.join(' '));}}
