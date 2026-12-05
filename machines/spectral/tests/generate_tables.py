#!/usr/bin/env python3
"""Regenerate integer mathematical tables; no recordings or third-party data."""
import math
from pathlib import Path
p=Path(__file__).resolve().parents[1]/'tables.h'
sine=[round(32767*math.sin(2*math.pi*i/1024)) for i in range(1025)]
# kSinePair: value << 16 | (next - value), one load per interpolated sine (#2677).
with p.open('w') as f:
 f.write('#pragma once\n#include <opxy/types.hpp>\n// Generated mathematical constants; regenerate with tests/generate_tables.py.\nnamespace spectral {\n')
 for name,typ,vals in [('kSine','i32',[round(32767*math.sin(2*math.pi*i/1024)) for i in range(1025)]),('kSinePair','u32',[((sine[i]&0xffff)<<16)|((sine[i+1]-sine[i])&0xffff) for i in range(1024)]),('kCos','i32',[round((2**31-1)*math.cos(2*math.pi*i/2048)) for i in range(2048)]),('kLog','i32',[round(math.log2(1+i/256)*65536) for i in range(257)]),('kExp','u32',[round(2**(i/256)*65536) for i in range(257)]),('kSafety','u16',[round(12000+(i*512)*4000/(4000+i*512)) for i in range(513)])]:
  f.write(f'static const opxy::{typ} {name}[{len(vals)}] = {{\n')
  for i in range(0,len(vals),12):f.write('    '+', '.join(map(str,vals[i:i+12]))+',\n')
  f.write('};\n')
 reverse=[int(f'{i:011b}'[::-1],2) for i in range(2048)]
 f.write('static const opxy::u16 kReverse[2048] = {\n')
 for i in range(0,len(reverse),12):f.write('    '+', '.join(map(str,reverse[i:i+12]))+',\n')
 f.write('};\n}\n')
