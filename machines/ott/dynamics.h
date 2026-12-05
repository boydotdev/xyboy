#pragma once
#include <opxy/q31.hpp>
// Small portable stereo-linked OTT core. All audio arithmetic is bounded Q23;
// no allocation, floating point, or I/O. Mono callers pass identical L/R.
namespace ott_dsp {
using opxy::i32; using opxy::u32;
inline i32 clamp(i32 x, i32 lo, i32 hi) { return x < lo ? lo : x > hi ? hi : x; }
inline i32 abs(i32 x) { return x < 0 ? -x : x; } // Q23 only
inline i32 control(i32 x) { return x < 0 ? 0 : static_cast<i32>((static_cast<u32>(x) + 32768u) >> 16); }
inline i32 mul(i32 x, i32 gain) { // Q23 sample * Q16 gain (0..16)
    return opxy::q31::multiply(x, clamp(gain, 0, 1048575) * 2048) * 16;
}
inline i32 out(i32 x) { return clamp(x, -8388608, 8388607) * 256; }
inline i32 mix(i32 a, i32 b, i32 q15) { return a + ((b - a) / 32768) * q15 + ((b-a) % 32768) * q15 / 32768; }
struct Split { i32 low, upper; };
// TPT complementary splits: each band's sample sum is EXACTLY the input.
inline void split(Split& s, i32 x, i32* bands) {
    if (x == 0 && abs(s.low) < 256) s.low = 0;
    const i32 lo = s.low + opxy::q31::multiply(x - s.low, 22705680); // tan(pi*150/fs)/(1+tan)
    s.low = 2 * lo - s.low;
    const i32 rest = x - lo;
    if (rest == 0 && abs(s.upper) < 256) s.upper = 0;
    const i32 mid = s.upper + opxy::q31::multiply(rest - s.upper, 327999072); // 2500Hz
    s.upper = 2 * mid - s.upper;
    if (x == 0 && abs(s.low) < 4) s.low = 0;
    if (rest == 0 && abs(s.upper) < 4) s.upper = 0;
    bands[0] = lo; bands[1] = mid; bands[2] = rest - mid;
}
// log2 of positive Q23, Q8. Linear mantissa is monotonic and bounded; error
// <0.52dB. The control law is intentionally independent of platform libm.
inline i32 log2(i32 x) {
    if (x <= 0) return -24 * 256;
    const u32 v = static_cast<u32>(x);
    u32 n=v; i32 exponent=0;
    if(n>=65536u){n>>=16;exponent+=16;}
    if(n>=256u){n>>=8;exponent+=8;}
    if(n>=16u){n>>=4;exponent+=4;}
    if(n>=4u){n>>=2;exponent+=2;}
    if(n>=2u)++exponent;
    const u32 base = 1u << exponent;
    return (exponent - 23) * 256 + static_cast<i32>(((v - base) << 8) >> exponent);
}
inline i32 exp2(i32 x) { // Q8 exponent -> Q16 gain, -8..7 octaves
    x = clamp(x, -2048, 1792);
    const i32 whole = x / 256 - (x < 0 && x % 256 != 0);
    const i32 part = x - whole * 256;
    // Quadratic 2^f approximation, exact at integer powers, max error0.3%.
    const i32 fraction = 65536 + 177 * part + (part * part * 79) / 256;
    return whole >= 0 ? fraction << whole : fraction >> -whole;
}
struct Controls { i32 depth, up, down, time; };
struct Coefficients { i32 depth, up, down, attack, release; };
inline Coefficients coefficients(Controls c) {
    // Time 0..1: attack0.2..20ms, release10..1000ms, logarithmic 100x.
    const i32 scale = exp2(control(c.time) * 1701 / 32768); // 2^6.644
    return {control(c.depth), control(c.up), control(c.down),
            static_cast<i32>(2147483647u / ((static_cast<u32>(scale) * 9u >> 16))),
            static_cast<i32>(2147483647u / ((static_cast<u32>(scale) * 441u >> 16)))};
}
struct State { Split channels[2]; i32 envelope[3], gain[3]; u32 sample; };
inline void reset(State& s) { s = State(); for (unsigned b=0;b<3;++b) s.gain[b]=65536; }
inline void process(State& s, const Coefficients& c, i32& left, i32& right,
                    i32 low=65536, i32 high=65536, i32 sensitivity=0) {
    i32 a[3], b[3]; split(s.channels[0], left >> 8, a); split(s.channels[1], right >> 8, b);
    i32 l=0,r=0;
    for (unsigned k=0;k<3;++k) {
        const i32 peak = abs(a[k]) > abs(b[k]) ? abs(a[k]) : abs(b[k]);
        i32& env=s.envelope[k];
        env += opxy::q31::multiply(peak-env, peak>env ? c.attack : c.release);
        if (env < 4 && peak == 0) env=0;
        if (!(s.sample & 7)) {
            const i32 level=log2(env) + clamp(sensitivity, 0, 3072);
            // -36dB up threshold; -18dB down. 12dB max lift, 4:1 down.
            const i32 lift=clamp(-1536-level,0,512)*c.up/32768;
            const i32 cut=clamp(level+768,0,2048)*3/4*c.down/32768;
            const i32 gain=exp2((lift-cut)*c.depth/32768);
            s.gain[k]=gain;
        }
        const i32 colour=k==0 ? low : k==2 ? high : 65536;
        // Colour is 0.5..2x, total bounded to8x here (lift<=4x).
        const i32 gain=(s.gain[k] / 256) * (colour / 256);
        l+=mul(a[k],gain); r+=mul(b[k],gain);
    }
    ++s.sample;
    // A zero Depth is an exact route-through; filter history stays warm.
    if (c.depth == 0 && low == 65536 && high == 65536) return;
    left=out(l); right=out(r);
}
}
