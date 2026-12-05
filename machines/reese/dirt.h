#pragma once
#include <opxy/types.hpp>
#include <opxy/q31.hpp>
#include <opxy/dsp.hpp>

// The dirt stage: Noise, Squash and Drive on a voice's finished block, Q15 in
// and out (at most half scale). All three at zero leave the block untouched,
// so sounds saved before the stage existed are bit-identical.
//
// - Noise: a hiss layer above about 900 Hz whose level breathes with the
//   voice's own loudness, so a beating stack throbs through it. Its level is
//   linear in dB along the knob, -30 dB to 0.45 of the voice, so the first
//   detent is already heard.
// - Squash: a per-voice compressor (about 0.2 ms attack, 45 ms release, gain
//   updated once a block). Along the knob its threshold falls from the voice's
//   own level (0.5 of the stage's scale) to 0.12 and its ratio climbs smoothly
//   from 1:1 to 10:1 (10^knob), with make-up gain rising to +4.5 dB, so the
//   quiet parts of the beat come up to meet a loud note, which falls (up to
//   about 8 dB at full Squash).
// - Drive: an asymmetric saturator after the squash (even and odd harmonics),
//   gain x1 to x12 into a soft clipper, DC-blocked, then matched block by block
//   to the level that went in (plus up to 2 dB), so it thickens without jumping.
//   The first quarter of the knob crossfades from the dry voice into it.
namespace dirt {
using opxy::i32;
using opxy::u32;

struct State {
    u32 seed;   // the noise generator
    i32 low;    // the noise's low part, removed to leave hiss
    i32 env;    // Squash's level follower, Q15
    i32 gain;   // Squash's applied gain, Q20 (fine enough that the slightest Squash glides)
    i32 last;   // Drive's DC blocker: previous input
    i32 held;   // Drive's DC blocker: previous output
    i32 level;  // Drive's level match, Q15 (0 until the first driven block)
    i32 target; // where the level match heads next block, Q15
};

inline void reset(State& s, u32 owner) {
    s.seed = owner * 0x2545f491u + 0x9e3779b9u;
    s.low = s.env = s.last = s.held = 0;
    s.gain = 4096 << 8;
    s.level = 0;
    s.target = 32768;
}

inline i32 clip(i32 x, i32 low, i32 high) { return x < low ? low : x > high ? high : x; }

// A 0..65535 knob position along a 17-entry table, interpolated. Entries are
// at most 2^16, so the products stay inside 32 bits.
inline i32 along(const i32 (&table)[17], u32 at) {
    const u32 i = at >> 12;
    if (i >= 16) return table[16];
    return table[i] + ((table[i + 1] - table[i]) * static_cast<i32>(at & 4095) >> 12);
}
// Noise's level, Q15 of the voice: 0, then -30 dB rising linearly in dB to 0.45.
const i32 kNoiseLevel[17] = {0,    579,  718,  891,  1106, 1372, 1703,  2113, 2622,
                             3254, 4038, 5011, 6218, 7717, 9576, 11883, 14746};
// Squash's slope above the threshold (1 / ratio), Q12: 1:1 to 10:1 as 10^knob.
const i32 kSquashSlope[17] = {4096, 3547, 3072, 2660, 2303, 1995, 1727, 1496, 1295,
                              1122, 971,  841,  728,  631,  546,  473,  410};
// Squash's make-up gain, Q12: x1 rising to +4.5 dB, linear in dB.
const i32 kSquashMakeup[17] = {4096, 4231, 4371, 4515, 4664, 4819, 4978, 5142, 5312,
                               5487, 5668, 5856, 6049, 6249, 6455, 6668, 6889};
// Squash's threshold, Q15 of the stage: the voice's level (0.5) down to 0.12.
inline i32 squash_threshold(u32 squash) { return 16384 - static_cast<i32>(squash * 12451u >> 16); }
// Drive's push into the clipper, Q8: x1..x12 along the square of the knob.
inline i32 drive_push(u32 drive) { return 256 + static_cast<i32>((drive >> 8) * (drive >> 8) * 11u >> 8); }
// Drive's bias (the asymmetry), Q15: up to 0.15.
inline i32 drive_bias(u32 drive) { return static_cast<i32>(drive * 4915u >> 16); }
// Drive's wet share, Q12: the first quarter of the knob fades the dry voice out.
inline i32 drive_mix(u32 drive) { return drive >= 16384 ? 4096 : static_cast<i32>(drive >> 2); }

// 1.5x - 0.5x^3, Q15, flat beyond +/-1.
inline i32 soft(i32 x) {
    if (x >= 32768) return 32768;
    if (x <= -32768) return -32768;
    const i32 square = x * x >> 15;
    return (3 * x - (square * x >> 15)) >> 1;
}

// Exact integer forms for the Blackfin's single-cycle fractional multiply
// (q31::multiply is floor(a * b / 2^31)): each call below pre-scales its
// operands so the product's shift lands on the multiply's own >> 31, keeping
// the arithmetic of the plain (three-cycle) 32-bit multiply it replaces. The
// comment beside each gives the plain form and the ranges that keep it exact.

// Noise on its own block; Last folds the stage's final clip into the store.
template <bool Last>
static inline __attribute__((always_inline)) void add_noise(State& s, i32* block, unsigned frames, u32 noise) {
    const i32 level = along(kNoiseLevel, noise);  // Q15
    const i32 level31 = level * 65536;
    // The generator runs offset by half its range: the same recurrence (the
    // multiplier is odd), and white noise is then its top half, signed.
    u32 seed = s.seed ^ 0x80000000u;
    i32 low = s.low;
    for (unsigned i = 0; i < frames; ++i) {
        seed = static_cast<u32>(opxy::dsp::mul32(static_cast<i32>(seed), 1664525)) + 1013904223u;  // the 1-cycle wrapping product
        const i32 white = static_cast<i32>(seed) >> 16;  // (seed >> 16) - 32768
        low += (white - low) >> 3;
        const i32 hiss = white - low;
        const i32 x = block[i];
        i32 size = 6554 + ((x < 0 ? -x : x) * 3 >> 1);  // 0.2 floor, breathes with the voice
        size = size > 32768 ? 32768 : size;  // never below 0.2
        // |hiss * level| < 2^31, so |shaded| < 2^15: shaded * size >> 15.
        const i32 shaded = opxy::q31::multiply(hiss, level31);
        const i32 out = x + opxy::q31::multiply(shaded * 65536, size);
        block[i] = Last ? clip(out, -32768, 32768) : out;
    }
    s.seed = seed ^ 0x80000000u;
    s.low = low;
}

// Drive's pass over the block (Full: the wet share is the whole voice).
template <bool Full>
static inline __attribute__((always_inline)) void drive_block(State& s, i32* block, unsigned frames, i32 push, i32 bias, i32 mix,
                                                               u32& in_sum, u32& out_sum) {
    const i32 push10 = push << 10;  // push <= 3050
    const i32 mix7 = mix << 7;      // mix <= 4096
    // Level match: each block is scaled by the in/out ratio measured over
    // the block before (plus up to 2 dB of "louder", within 0.1..1.5),
    // glided across the block, so a single pass does it all.
    const i32 level = s.level ? s.level : 32768;
    const i32 step = (s.target - level) / static_cast<i32>(frames);
    // Four times the level, so (level >> 1) << 3 is a mask.
    i32 level4 = level * 4;
    const i32 step4 = step * 4;
    i32 last = s.last, held = s.held;
    u32 in = 0, out = 0;
    for (unsigned i = 0; i < frames; ++i) {
        const i32 x = block[i];  // |x| < 2^18
        in += static_cast<u32>(x < 0 ? -x : x);
        // (x * push >> 8) + bias, into the clipper; soft() is flat beyond
        // +/-1, so clipping there first is the same as at +/-2.
        const i32 pushed = opxy::q31::multiply(x * 8192, push10) + bias;
        const i32 c = clip(pushed, -32768, 32768);
        // soft(c) = (3c - (c^2 >> 15) c >> 15) >> 1, with c 2^8 in both multiplies.
        const i32 c8 = c * 256;
        const i32 square = opxy::q31::multiply(c8, c8);
        const i32 shaped = (3 * c - opxy::q31::multiply(square * 256, c8)) >> 1;
        // DC blocker (about 20 Hz) removes the bias's offset.
        held = shaped - last + opxy::q31::multiply(held, 32604 * 65536);
        last = shaped;
        out += static_cast<u32>(held < 0 ? -held : held);
        level4 += step4;
        // held * (level >> 1) >> 14, |held| < 2^17: (held 2^14) ((level >> 1) 2^3) / 2^31.
        const i32 wet = opxy::q31::multiply(held * 16384, level4 & ~7);
        // x + ((wet - x) * mix >> 12), |wet - x| < 2^19, then the final clip.
        const i32 mixed = Full ? wet : x + opxy::q31::multiply((wet - x) * 4096, mix7);
        block[i] = clip(mixed, -32768, 32768);
    }
    s.last = last;
    s.held = held;
    s.level = level4 >> 2;
    in_sum = in;
    out_sum = out;
}

// noise, squash and drive are 0..65535 knob positions.
// Internal linkage keeps each machine's stage independent; the screen also
// includes this header, where the audio-only function is intentionally unused.
static __attribute__((noinline, unused)) void process(State& s, i32* block, unsigned frames, u32 noise, u32 squash, u32 drive) {
    if (!noise && !squash && !drive) return;

    if (noise) {
        if (squash || drive) add_noise<false>(s, block, frames, noise);
        else add_noise<true>(s, block, frames, noise);
    }

    if (squash) {
        const i32 threshold = squash_threshold(squash);
        const i32 slope = along(kSquashSlope, squash);  // Q12
        const i32 makeup = along(kSquashMakeup, squash);  // Q12
        // The gain is worked out once a block from the follower and glided
        // across it (divisions are costly on the Blackfin; the follower and
        // the glide are not).
        i32 env = s.env, gain = s.gain;
        i32 reduce = 4096;  // Q12
        if (env > threshold) reduce = ((threshold + ((env - threshold) * slope >> 12)) << 12) / env;
        const i32 step = (((reduce * makeup >> 12) << 8) - gain) / static_cast<i32>(frames);
        // The stage's clip, or the final one if Drive is off.
        const i32 top = drive ? 65536 : 32768;
        for (unsigned i = 0; i < frames; ++i) {
            const i32 x = block[i];
            const i32 level = x < 0 ? -x : x;
            // Follow up fast, down slowly. Only one of the two parts is
            // nonzero, so their sum is the branch's choice without a branch.
            const i32 rise = level - env, fall = env - level;
            env += ((rise > 0 ? rise : 0) >> 3) - ((fall > 0 ? fall : 0) >> 11);
            gain += step;
            // x * (gain >> 8) >> 12, |x| < 2^20: (x 2^11) (gain & ~255) / 2^31.
            i32 y = opxy::q31::multiply(x * 2048, gain & ~255);
            y = y < -top ? -top : y;
            block[i] = y > top ? top : y;
        }
        s.env = env;
        s.gain = gain;
    }

    if (drive) {
        const i32 push = drive_push(drive), bias = drive_bias(drive), mix = drive_mix(drive);
        u32 in, out;
        if (mix == 4096) drive_block<true>(s, block, frames, push, bias, mix, in, out);
        else drive_block<false>(s, block, frames, push, bias, mix, in, out);
        const u32 lift = 32768 + (drive * 8487u >> 16);  // up to 1.26
        i32 target = 32768;
        if (out >= 4096) {
            // 32-bit only (no 64-bit helpers in a machine): sums are at most
            // 2^22, so drop 6 bits from each before the multiply.
            const u32 ratio = ((in >> 6) * (lift >> 1) / (out >> 6)) << 1;
            target = clip(static_cast<i32>(ratio > 49152 ? 49152 : ratio), 3277, 49152);
        }
        s.target = target;
    }
}
}
