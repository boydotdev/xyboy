#pragma once
#include "spectral_math.h"
// Independently usable mono three-band upward/downward compressor. 32-bit
// fixed point only. Coefficients are made per block, state belongs to a voice.
namespace spectral_ott {
using opxy::i32;
using opxy::u32;
struct Controls {
    i32 depth, up, down, time;
};
struct Coefficients {
    i32 depth, up, down, attack, release;
    i32 attack8, release8;  // the same one-poles applied once per 8 samples
};
struct State {
    i32 low, high, env[3], gain[3], wet;
    u32 tick;
    i32 step[3], peak[3];
};
inline void reset(State &s) {
    s = State();
    for (u32 b = 0; b < 3; ++b)
        s.gain[b] = 32768;
}
inline Coefficients coefficients(const Controls &c) {
    // 0.2..8 ms attack, 12..400 ms release. Coefficients at 44.1 kHz,
    // rational one-pole: 1/(1+tau_samples), adequate at these time scales.
    const i32 t = spectral::ctl(c.time);
    Coefficients k = {spectral::ctl(c.depth), spectral::ctl(c.up), spectral::ctl(c.down),
                      2147483647 / (10 + (t * 344 >> 15)), 2147483647 / (530 + (t * 17110 >> 15))};
    if (k.release < 1)
        k.release = 1;
    // 1 - (1 - r)^8: envelopes run once per 8 samples on the 8 samples' peak.
    i32 q = 2147483647 - k.attack;
    q = opxy::q31::multiply(q, q); q = opxy::q31::multiply(q, q); q = opxy::q31::multiply(q, q);
    k.attack8 = 2147483647 - q;
    q = 2147483647 - k.release;
    q = opxy::q31::multiply(q, q); q = opxy::q31::multiply(q, q); q = opxy::q31::multiply(q, q);
    k.release8 = 2147483647 - q;
    return k;
}
// Piecewise power-law gain in log space. Up lifts material below -42dB;
// Down squeezes above -30dB. Max upward gain +24dB, downward ratio 12:1.
// A -72..-60dB gate avoids raising numerical residue or digital silence.
inline i32 target_gain(i32 env, const Coefficients &k) {
    if (env <= 8)
        return 32768;
    const i32 log = spectral::log2q16(static_cast<u32>(env) * 2); // env /32768
    i32 change = 0;
    const i32 lo = -7 * 65536, hi = -5 * 65536;
    if (log < lo)
        change = opxy::q31::multiply(lo - log, k.up * 65536) * 3 / 4;
    if (change > 4 * 65536)
        change = 4 * 65536;
    if (log > hi)
        change = -opxy::q31::multiply(opxy::q31::multiply(log - hi, k.down * 65536), 1968526677); // x 11/12, no divide call
    i32 gain = static_cast<i32>(spectral::exp2q16(change) >> 1);
    if (env < 32 && gain > 32768)
        gain = 32768 + (((gain - 32768) >> 4) * (env - 8) * 1365 >> 11); // /24 without a divide call or overflow
    return gain;
}
inline void split(i32 x, i32 &low, i32 &high) {
    low += opxy::q31::multiply(x - low, 830 << 16);
    high += opxy::q31::multiply(x - high, 9814 << 16);
    if (__builtin_expect(!x, 0)) {
        if (spectral::abs32(low) < 64)
            low = 0;
        if (spectral::abs32(high) < 8)
            high = 0;
    }
}
// Process samples in place (Q31 in, Q31 out). #2677: the per-sample version
// cost ~340 Blackfin cycles a sample (over half of a voice). Now the band split,
// gains and mix run per sample with the state in locals; the envelopes follow
// each 8 samples' mean level; gain targets (log/exp) are made every 32 samples and
// approached in a straight line over the next 32.
// in_shift: io holds the Q31 input shifted right by this many bits (modulo 2^32).
template <u32 in_shift = 0>
inline void process_block(State &s, i32 *io, u32 count, const Coefficients &k) {
    // Gains and their steps are kept times 256 (the wet mix multiplies g << 8):
    // modulo 2^32 that is the same sum, and |gain| < 2^20 so >> 8 restores it exactly.
    i32 low = s.low, high = s.high;
    u32 g0 = static_cast<u32>(s.gain[0]) << 8, g1 = static_cast<u32>(s.gain[1]) << 8,
        g2 = static_cast<u32>(s.gain[2]) << 8;
    u32 d0 = static_cast<u32>(s.step[0]) << 8, d1 = static_cast<u32>(s.step[1]) << 8,
        d2 = static_cast<u32>(s.step[2]) << 8;
    i32 p0 = s.peak[0], p1 = s.peak[1], p2 = s.peak[2];
    u32 tick = s.tick;
    const i32 makeup = k.depth * 65536;
    for (u32 done = 0; done < count;) {
        const u32 phase = tick & 7, run = 8 - phase < count - done ? 8 - phase : count - done;
        if (!(tick & 31)) {
            s.step[0] = (target_gain(s.env[0], k) - (static_cast<i32>(g0) >> 8)) >> 5;
            s.step[1] = (target_gain(s.env[1], k) - (static_cast<i32>(g1) >> 8)) >> 5;
            s.step[2] = (target_gain(s.env[2], k) - (static_cast<i32>(g2) >> 8)) >> 5;
            d0 = static_cast<u32>(s.step[0]) << 8;
            d1 = static_cast<u32>(s.step[1]) << 8;
            d2 = static_cast<u32>(s.step[2]) << 8;
        }
        const i32 wet = s.wet * 65536;
        i32 *x_at = io + done;
        if (!wet) {
            // The mix is exactly dry, but keep all followers and gain ramps
            // ready for a later depth change. Only the discarded wet sum goes.
            for (u32 n = 0; n < run; ++n) {
                const i32 x = static_cast<i32>(static_cast<u32>(x_at[n]) << in_shift) >> 16;
                split(x, low, high);
                p0 += spectral::abs32(low);
                p1 += spectral::abs32(high - low);
                p2 += spectral::abs32(x - high);
                x_at[n] = spectral::clamp(x, -16384, 16383) * 65536;
            }
            g0 += d0 * run;
            g1 += d1 * run;
            g2 += d2 * run;
        } else {
            for (u32 n = 0; n < run; ++n) {
                // Internal Q15 with headroom. Complementary one-pole bands sum exactly
                // to dry at unity. Crossovers ~180 Hz and 2.5 kHz; not an OTT clone.
                // Fractional multiplies: one cycle each on Blackfin.
                const i32 x = static_cast<i32>(static_cast<u32>(x_at[n]) << in_shift) >> 16;
                split(x, low, high);
                // x is 16-bit and the one-poles average it, so |b0| <= 2^15 and |b1|, |b2| <= 2^16:
                // the multiplies below stay in range without clamping each band.
                const i32 b0 = low, b1 = high - low, b2 = x - high;
                p0 += spectral::abs32(b0);
                p1 += spectral::abs32(b1);
                p2 += spectral::abs32(b2);
                g0 += d0;
                g1 += d1;
                g2 += d2;
                i32 result = opxy::q31::multiply(b0 << 8, static_cast<i32>(g0)) +
                             opxy::q31::multiply(b1 << 8, static_cast<i32>(g1)) +
                             opxy::q31::multiply(b2 << 8, static_cast<i32>(g2));
                result = spectral::clamp(result, -65535, 65535);
                // Depth also provides up to 9.5 dB makeup, before the smooth safety curve.
                result += opxy::q31::multiply(result, makeup) * 2;
                // Smooth bounded saturation, outside the dry path. No gain for silence.
                const i32 a = spectral::abs32(result);
                if (__builtin_expect(a > 12000, 0)) {
                    const u32 at = static_cast<u32>(a - 12000) >> 9, fraction = (a - 12000) & 511;
                    const i32 lo = spectral::kSafety[at], hi = spectral::kSafety[at + 1];
                    const i32 v = lo + ((hi - lo) * static_cast<i32>(fraction) >> 9);
                    result = result < 0 ? -v : v;
                }
                x_at[n] = spectral::clamp(x + opxy::q31::multiply(result - x, wet), -16384, 16383) * 65536;
            }
        }
        tick += run;
        done += run;
        if (!(tick & 7)) {
            p0 >>= 3; p1 >>= 3; p2 >>= 3;  // the 8 samples' mean level
            s.wet += (k.depth - s.wet) >> 3;
            s.env[0] += opxy::q31::multiply(p0 - s.env[0], p0 > s.env[0] ? k.attack8 : k.release8);
            s.env[1] += opxy::q31::multiply(p1 - s.env[1], p1 > s.env[1] ? k.attack8 : k.release8);
            s.env[2] += opxy::q31::multiply(p2 - s.env[2], p2 > s.env[2] ? k.attack8 : k.release8);
            p0 = p1 = p2 = 0;
        }
    }
    s.low = low; s.high = high;
    s.gain[0] = static_cast<i32>(g0) >> 8; s.gain[1] = static_cast<i32>(g1) >> 8; s.gain[2] = static_cast<i32>(g2) >> 8;
    s.peak[0] = p0; s.peak[1] = p1; s.peak[2] = p2;
    s.tick = tick;
}
inline i32 process(State &s, i32 input, const Coefficients &k) {
    process_block(s, &input, 1, k);
    return input;
}
} // namespace spectral_ott
