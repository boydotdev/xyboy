// Kernels for tools/perfdeep/dsp.mjs (task 2739): every opxy/dsp.hpp helper over input
// arrays, compiled for the Blackfin (run on the ISS) and for the host (run natively) from
// this one file, so the two results can be compared word for word. The c_* kernels are
// the plain C a machine writes today for the same result; their ISS cycles are the
// "before" column of open-xy docs/dsp.md.
#include <opxy/dsp.hpp>
using namespace opxy;
namespace d = opxy::dsp;

#define K extern "C" __attribute__((noinline)) void
#define LOOP for (u32 i = 0; i < count; ++i)
#define I32(x) static_cast<i32>(x)

// The loop floor: two loads, one ALU op, one store.
K k_add(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = a[i] + b[i]; }
K k_mul16(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::mul16(I32(a[i]), I32(b[i])); }
K k_min(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::min(I32(a[i]), I32(b[i])); }
K k_max(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::max(I32(a[i]), I32(b[i])); }
K k_clamp(const u32* a, const u32* b, const u32* c, u32* o, u32 count) { LOOP o[i] = d::clamp(I32(a[i]), I32(b[i]), I32(c[i])); }
K k_add_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::add_sat(I32(a[i]), I32(b[i])); }
K k_sub_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::sub_sat(I32(a[i]), I32(b[i])); }
K k_abs_sat(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::abs_sat(I32(a[i])); }
K k_neg_sat(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::neg_sat(I32(a[i])); }
K k_shift_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::shift_sat(I32(a[i]), I32(b[i])); }
K k_sign_bits(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::sign_bits(I32(a[i])); }
K k_leading_zeros(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::leading_zeros(a[i]); }
K k_pack(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::pack(I32(a[i]), I32(b[i])); }
K k_low(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::low(a[i]); }
K k_high(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::high(a[i]); }
K k_add2_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::add2_sat(a[i], b[i]); }
K k_sub2_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::sub2_sat(a[i], b[i]); }
K k_min2(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::min2(a[i], b[i]); }
K k_max2(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::max2(a[i], b[i]); }
K k_mul_q15(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::mul_q15(d::low(a[i]), d::low(b[i])); }
K k_mul2_q15(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::mul2_q15(a[i], b[i]); }
K k_dot2(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::dot2(a[i], b[i]); }
K k_mul32(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::mul32(I32(a[i]), I32(b[i])); }
K k_mul_high(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = d::mul_high(a[i], b[i]); }
K k_reciprocal(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = d::reciprocal(a[i]).multiplier; }
// b: the divisor's multiplier (reciprocal(c).multiplier), c: the divisor.
K k_divide(const u32* a, const u32* b, const u32* c, u32* o, u32 count) {
    LOOP o[i] = d::divide(a[i], d::Reciprocal{b[i], c[i]});
}

// Plain C today, same results (the cost reference).
K c_mul16(const u32* a, const u32* b, const u32*, u32* o, u32 count) {
    LOOP o[i] = static_cast<i32>(static_cast<i16>(static_cast<u16>(a[i]))) * static_cast<i16>(static_cast<u16>(b[i]));
}
K c_min(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = I32(a[i]) < I32(b[i]) ? a[i] : b[i]; }
K c_max(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = I32(a[i]) > I32(b[i]) ? a[i] : b[i]; }
K c_clamp(const u32* a, const u32* b, const u32* c, u32* o, u32 count) {
    LOOP { const i32 x = I32(a[i]), lo = I32(b[i]), hi = I32(c[i]); o[i] = x < lo ? (lo > hi ? hi : lo) : x > hi ? hi : x; }
}
K c_add_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) {
    LOOP { const u32 s = a[i] + b[i]; o[i] = (~(a[i] ^ b[i]) & (a[i] ^ s)) >> 31 ? (a[i] >> 31 ? 0x80000000u : 0x7fffffffu) : s; }
}
K c_sub_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) {
    LOOP { const u32 s = a[i] - b[i]; o[i] = ((a[i] ^ b[i]) & (a[i] ^ s)) >> 31 ? (a[i] >> 31 ? 0x80000000u : 0x7fffffffu) : s; }
}
K c_abs_sat(const u32* a, const u32*, const u32*, u32* o, u32 count) {
    LOOP o[i] = a[i] == 0x80000000u ? 0x7fffffffu : I32(a[i]) < 0 ? 0u - a[i] : a[i];
}
K c_neg_sat(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = a[i] == 0x80000000u ? 0x7fffffffu : 0u - a[i]; }
K c_shift_sat(const u32* a, const u32* b, const u32*, u32* o, u32 count) {
    LOOP {
        const i32 x = I32(a[i]), n = I32(b[i]);
        if (n < 0) { o[i] = static_cast<u32>(x >> -n); continue; }
        const i32 limit = 0x7fffffff >> n;
        o[i] = x > limit ? 0x7fffffffu : x < -limit - 1 ? 0x80000000u : static_cast<u32>(x) << n;
    }
}
K c_sign_bits(const u32* a, const u32*, const u32*, u32* o, u32 count) { LOOP o[i] = __builtin_clrsb(I32(a[i])); }
K c_leading_zeros(const u32* a, const u32*, const u32*, u32* o, u32 count) {
    LOOP { u32 x = a[i], n = 32; while (x) { x >>= 1; --n; } o[i] = n; }
}
K c_dot2(const u32* a, const u32* b, const u32*, u32* o, u32 count) {
    LOOP {
        const i32 l = static_cast<i32>(static_cast<i16>(a[i])) * static_cast<i16>(b[i]);
        const i32 h = static_cast<i32>(static_cast<i16>(a[i] >> 16)) * static_cast<i16>(b[i] >> 16);
        const u32 s = static_cast<u32>(l) + static_cast<u32>(h);
        o[i] = l > 0 && h > 0 && I32(s) < 0 ? 0x7fffffffu : s;  // only -32768 squared twice overflows
    }
}
K c_mul32(const u32* a, const u32* b, const u32*, u32* o, u32 count) { LOOP o[i] = a[i] * b[i]; }
K c_mul_high(const u32* a, const u32* b, const u32*, u32* o, u32 count) {
    LOOP {
        const u32 al = a[i] & 0xffff, ah = a[i] >> 16, bl = b[i] & 0xffff, bh = b[i] >> 16;
        const u32 mid = ((al * bl) >> 16) + (ah * bl & 0xffff) + (al * bh & 0xffff);
        o[i] = ah * bh + (ah * bl >> 16) + (al * bh >> 16) + (mid >> 16);
    }
}
K c_divide(const u32* a, const u32*, const u32* c, u32* o, u32 count) { LOOP o[i] = a[i] / c[i]; }

// Block helpers.
extern "C" __attribute__((noinline)) void k_crossfade(i16* out, const i16* a, const i16* b, u32 length, i32 mix) {
    d::crossfade(out, a, b, length, mix);
}
extern "C" __attribute__((noinline)) void c_crossfade(i16* out, const i16* a, const i16* b, u32 length, i32 mix) {
    for (u32 i = 0; i < length; ++i) out[i] = static_cast<i16>(a[i] + ((b[i] - a[i]) * mix >> 15));
}
extern "C" __attribute__((noinline)) i32 k_dot16(const i16* a, const i16* b, u32 length) { return d::dot16(a, b, length); }
extern "C" __attribute__((noinline)) i32 c_dot16(const i16* a, const i16* b, u32 length) {
    i32 sum = 0;  // the plain loop (no saturation: equal while |sum| < 2^31)
    for (u32 i = 0; i < length; ++i) sum += static_cast<i32>(a[i]) * b[i];
    return sum;
}

// The SDK's division helpers (sdk/platform/blackfin/divide.s on the Blackfin), as GCC calls them.
K c_udiv(const u32* a, const u32*, const u32* c, u32* o, u32 count) { LOOP o[i] = a[i] / c[i]; }
K c_umod(const u32* a, const u32*, const u32* c, u32* o, u32 count) { LOOP o[i] = a[i] % c[i]; }
K c_sdiv(const u32* a, const u32*, const u32* c, u32* o, u32 count) { LOOP o[i] = static_cast<u32>(I32(a[i]) / I32(c[i])); }
K c_smod(const u32* a, const u32*, const u32* c, u32* o, u32 count) { LOOP o[i] = static_cast<u32>(I32(a[i]) % I32(c[i])); }
// One division per call, for its cycles alone.
extern "C" __attribute__((noinline)) u32 c_udiv1(u32 n, u32 d) { return n / d; }

// The SDK's freestanding memset/memcpy (sdk/platform/blackfin/memory.cpp).
extern "C" void* memset(void*, int, unsigned long);
extern "C" void* memcpy(void*, const void*, unsigned long);
extern "C" __attribute__((noinline)) void c_memset(unsigned char* d, u32 value, u32 size) { memset(d, static_cast<int>(value), size); }
extern "C" __attribute__((noinline)) void c_memcpy(unsigned char* d, const unsigned char* s, u32 size) { memcpy(d, s, size); }
