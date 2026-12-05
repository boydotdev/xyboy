import assert from 'node:assert/strict';
import { readFileSync, writeFileSync } from 'node:fs';
import { parseBlackfinElf, validateKit, linkMachines } from '../src/core.js';

const load = path => parseBlackfinElf(new Uint8Array(readFileSync(path)));
const smoke = load('build/toolchain/smoke.o');
const upstream = load('kit/objects/fm2op/voice.o');
const divide = load('kit/objects/sdk/divide.o');
const comment = object => new TextDecoder().decode(object.sections.find(s => s.name === '.comment').data).replaceAll('\0', '').trim();
assert.equal(comment(smoke), 'GCC: (GNU) 8.0.0 20171013 (experimental)');
assert.equal(comment(smoke), comment(upstream));
const functionBytes = (object, name) => {
  const symbol = object.symbols.find(s => s.name === name);
  assert(symbol && symbol.section && symbol.size > 0);
  return object.sections[symbol.section].data.subarray(symbol.value, symbol.value + symbol.size);
};
assert.deepEqual(functionBytes(smoke, '_xy_destroy'), functionBytes(upstream, '_fm2op_destroy'));

for (const section of smoke.sections.filter(s => s.flags & 2)) {
  assert.match(section.name, /^\.(text|rodata|data|bss)(\.|$)/);
}
const imports = object => [...new Set(object.symbols.filter(s => !s.section && s.name).map(s => s.name))].sort();
const expected = ['___divsi3', '___modsi3', '___udivsi3'].sort();
assert.deepEqual(imports(smoke), expected);
assert.deepEqual(imports(divide), []);
for (const name of expected) assert(divide.symbols.some(s => s.name === name && s.section && s.binding === 1));
const rawKit = JSON.parse(readFileSync('upstream/2026-10-25/kit.json'));
const kit = await validateKit(rawKit);
// Exercise the same browser linker with only our object and the shipped helpers:
// no stock absolute definitions can accidentally supply a libc/libgcc dependency.
const testKit = { ...kit, definitions: {}, machines: [kit.machines.find(m => m.id === 'fm2op')],
  objects: [{ ...smoke, name: 'smoke.o', owner: 'fm2op' }, { ...divide, name: 'divide.o', owner: null }] };
const linked = linkMachines(testKit, ['fm2op']);
// Also prove coexistence with the actual full kit, including its startup symbols.
linkMachines({ ...kit, objects: [...kit.objects, { ...smoke, name: 'smoke.o', owner: 'fm2op' }] }, kit.machines.map(m => m.id));
const wasm = new WebAssembly.Module(readFileSync('build/toolchain/smoke.wasm'));
assert.deepEqual(WebAssembly.Module.imports(wasm), []);
const instance = new WebAssembly.Instance(wasm);
assert.equal(instance.exports.xy_add(2, 3, 4), 9);
assert.equal(instance.exports.xy_signed(-17, 5), -3);
assert.equal(instance.exports.xy_unsigned(17, 5), 3);
assert.equal(instance.exports.xy_mod(-17, 5), -2);
const report = { compilerComment: comment(smoke), relocations: [...new Set(smoke.relocations.map(r => r.type))].sort((a,b) => a-b), imports: imports(smoke), upstreamImports: imports(upstream), wasmImports: [], linkedBytes: linked.module.length };
writeFileSync('build/toolchain/report.json', JSON.stringify(report, null, 2) + '\n');
console.log('PASS: browser ELF validator, isolated divide.o link, full-kit link, exact GCC comment, import-free WASM execution');
console.log(report);
