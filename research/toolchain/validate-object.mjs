// Fast parser gate for future machines; linking with their real SDK is still required.
import { readFileSync } from 'node:fs';
import { parseBlackfinElf } from '../src/core.js';
if (process.argv.length < 3) throw Error('Usage: node toolchain/validate-object.mjs FILE.o [...]');
for (const path of process.argv.slice(2)) {
  const object = parseBlackfinElf(readFileSync(path));
  const imports = object.symbols.filter(s => s.name && !s.section).map(s => s.name);
  console.log(path, 'accepted; imports:', imports.join(', ') || '(none)');
}
