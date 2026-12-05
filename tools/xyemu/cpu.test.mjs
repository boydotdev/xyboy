import test from 'node:test';
import assert from 'node:assert/strict';
import {decode, ASTAT, A0X, A0W, A1X, A1W, F_AZ, F_AN, F_V, F_VC, F_VS, F_AC0} from './cpu.mjs';
import {Memory} from './memory.mjs';

function halfword({subtract = false, high = false, sources = 0, a, b, flags = 0}) {
  const mem = new Memory();
  mem.map('instruction', 0x1000, 4);
  // R0.H/L = R1.H/L +/- R2.H/L (NS), Blackfin DSP32ALU encoding.
  mem.write16(0x1000, 0xc400 | (high ? 0x20 : 0) | (subtract ? 3 : 2));
  mem.write16(0x1002, (sources << 14) | (1 << 3) | 2);
  const before = new Uint32Array(65);
  before[0] = 0xabcd1234; before[1] = a; before[2] = b; before[ASTAT] = flags;
  const after = before.slice();
  decode(mem, 0x1000).ex({}, before, after);
  return after;
}

test('halfword subtraction sets zero independently of the preserved destination half', () => {
  const r = halfword({subtract: true, a: 23, b: 23, flags: F_AN | F_V | F_VC | F_AC0});
  assert.equal(r[0], 0xabcd0000);
  assert.equal(r[ASTAT], F_AZ | F_AC0);
});

test('high-half operation selects each source half and preserves the low destination', () => {
  const r = halfword({subtract: true, high: true, sources: 2, a: 0x00071234, b: 8});
  assert.equal(r[0], 0xffff1234);
  assert.equal(r[ASTAT], F_AN);
});

test('wrapping halfword addition reports overflow and retains sticky overflow', () => {
  const r = halfword({sources: 1, a: 32767, b: 0x00010000});
  assert.equal(r[0], 0xabcd8000);
  assert.equal(r[ASTAT], F_AN | F_V | F_VC | F_VS);
  const next = halfword({a: 1, b: 1, flags: r[ASTAT]});
  assert.equal(next[ASTAT], F_VS);
});

test('halfword subtraction detects signed overflow', () => {
  const r = halfword({subtract: true, a: 0x8000, b: 1});
  assert.equal(r[0], 0xabcd7fff);
  assert.equal(r[ASTAT], F_V | F_VC | F_VS);
});

// Task 2739 (opxy/dsp.hpp): dual saturating halfword add/subtract and Dreg = (A0 += A1).
function run(iw0, iw1, setup) {
  const mem = new Memory();
  mem.map('instruction', 0x1000, 4);
  mem.write16(0x1000, iw0); mem.write16(0x1002, iw1);
  const before = new Uint32Array(65);
  setup(before);
  const after = before.slice();
  decode(mem, 0x1000).ex({}, before, after);
  return after;
}

test('R0 = R1 +|+ R2 (S) and -|- (S) saturate each half', () => {
  const add = run(0xc400, 0x200a, (r) => { r[1] = 0x7fff8000; r[2] = 0x00018000; });
  assert.equal(add[0], 0x7fff8000);
  const sub = run(0xc400, 0xe00a, (r) => { r[1] = 0x80007fff; r[2] = 0x0001ffff; });
  assert.equal(sub[0], 0x80007fff);
  const plain = run(0xc400, 0x200a, (r) => { r[1] = 0x00050003; r[2] = 0xfffe0004; });
  assert.equal(plain[0], 0x00030007);
});

test('R0 = (A0 += A1) adds at 40 bits and saturates R0 to 32', () => {
  const r = run(0xc40b, 0x003f, (r) => { r[A0W] = 0x7fffffff; r[A0X] = 0; r[A1W] = 1; r[A1X] = 0; });
  assert.equal(r[0], 0x7fffffff);
  assert.equal(r[A0W], 0x80000000);
  assert.equal(r[A0X] & 0xff, 0);
  const n = run(0xc40b, 0x003f, (r) => { r[A0W] = 0xfffffff0; r[A0X] = 0xff; r[A1W] = 3; r[A1X] = 0; });
  assert.equal(n[0], 0xfffffff3);
});
