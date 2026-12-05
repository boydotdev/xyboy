#pragma once
#include <opxy/q31.hpp>
#include "tables.h"
namespace spectral {
using opxy::i16;
using opxy::i32;
using opxy::u32;
const u32 kFFT = 2048, kBins = kFFT / 2, kPartials = 16, kFrames = 96;
const u32 kMagic = 0x53504331, kHeader = 8;
inline i32 ctl(i32 v) { return v < 0 ? 0 : v >> 16; }
// Position, squared: file time = knob^2, so the first half of the knob covers the first
// quarter of the file (the attack and body of a hit), where the sound is.
inline i32 position_of(i32 word) { const i32 c = ctl(word); return c * c >> 15; }
inline i32 abs32(i32 v) { return v < 0 ? -v : v; }
inline i32 clamp(i32 v, i32 lo, i32 hi) { return v < lo ? lo : v > hi ? hi : v; }
// 16 x 16 -> 32-bit product, one Blackfin cycle instead of three for a 32-bit
// multiply. Only for operands known to fit in 16 bits signed.
inline i32 mul16(i32 a, i32 b) { return static_cast<i32>(static_cast<i16>(a)) * static_cast<i16>(b); }
// log2 of a positive Q16 ratio; no floating point or 64-bit helpers.
inline i32 log2q16(u32 x) {
    if (!x)
        return -16 * 65536;
    // Index of the highest set bit: Blackfin SIGNBITS (clrsb) for x < 2^31.
    const i32 bit = static_cast<i32>(x) < 0 ? 31 : 30 - __builtin_clrsb(static_cast<i32>(x));
    const i32 e = bit - 16;
    // x >> e or x << -e: shift the top bit to bit 31 (lossless), then down to bit 16.
    x = (x << (31 - bit)) >> 15;
    const u32 at = (x - 65536) >> 8, f = x & 255;
    // Neighbouring kLog entries differ by < 2^9 and f < 2^8: a 16-bit product.
    return e * 65536 + kLog[at] + (mul16(kLog[at + 1] - kLog[at], static_cast<i32>(f)) >> 8);
}
inline u32 exp2q16(i32 x) {
    x = clamp(x, -16 * 65536, 10 * 65536);
    const i32 e = x >> 16;
    const u32 at = (static_cast<u32>(x) & 65535) >> 8, f = x & 255;
    // Neighbouring kExp entries differ by < 2^9 and f < 2^8: a 16-bit product.
    const u32 v = kExp[at] + (static_cast<u32>(mul16(static_cast<i32>(kExp[at + 1] - kExp[at]), static_cast<i32>(f))) >> 8);
    // v < 2^18 and -16 <= e <= 10: (v << 14) >> (14 - e) is v << e or v >> -e exactly, without a branch.
    return (v << 14) >> (14 - e);
}
// Spread: octave-distance around the sample's C4 anchor, 0.5x .. 2x.
inline i32 spread_q15(i32 word) { return 16384 + ctl(word) * 3 / 2; }
inline i32 warped_log(i32 log, i32 word) { return opxy::q31::multiply(log, spread_q15(word) * 32768) * 2; }
// Focus is a broad spectral emphasis, 80..8192 Hz at C4. On the left it
// opens fully; over the first 1/8 it fades into a travelling 2-octave bell.
inline i32 focus_log(i32 word) { return -112008 + opxy::q31::multiply(word < 0 ? 0 : word, 437633); }
inline i32 focus_gain(i32 log, i32 centre, i32 wet) {
    const i32 distance = abs32(log - centre);
    const i32 bell = clamp(32767 - (distance >> 2), 0, 32767);
    return 32767 - (((32767 - bell) * wet >> 15) * 3 >> 2);
}
inline i32 focus_gain(i32 log, i32 word) {
    return focus_gain(log, focus_log(word), clamp(ctl(word) * 8, 0, 32767));
}
// Interpolated 1024-point sine, Q31. One load: kSinePair holds the value in
// its high half and the step to the next in its low half (same result as
// kSine[at] * 65536 + (kSine[at + 1] - kSine[at]) * 65536 * f).
inline i32 sine(u32 phase) {
    const u32 w = kSinePair[phase >> 22], f = (phase >> 7) & 32767;
    return static_cast<i32>(w & 0xffff0000u) + opxy::q31::multiply(static_cast<i32>(w << 16), static_cast<i32>(f << 16));
}
// sin(w / 2) in Q31 for a phase increment w (2^32 = a turn), by Taylor series
// instead of the 16-bit table: the partial oscillators' recurrence takes its
// frequency from this, and the table's rounding would detune low partials and
// leave a step at every block. Error under 4e-6 across the whole range.
inline i32 half_angle_sine(u32 inc) {
    using opxy::q31::multiply;
    if (inc < (1u << 30)) {  // x = w / 2 < pi / 4: sin x
        const i32 x = multiply(static_cast<i32>(inc << 1), 1686629713);  // inc * pi / 2 in Q31
        const i32 x2 = multiply(x, x), x3 = multiply(x2, x), x5 = multiply(x3, x2);
        return x - multiply(x3, 357913941) + multiply(x5, 17895697) - multiply(multiply(x5, x2), 426088);
    }
    // pi / 4 <= x <= pi / 2: cos(pi / 2 - x)
    const i32 y = multiply(static_cast<i32>((0x80000000u - inc) << 1), 1686629713);
    const i32 y2 = multiply(y, y), y4 = multiply(y2, y2);
    return 2147483647 - (y2 >> 1) + multiply(y4, 89478485) - multiply(multiply(y4, y2), 2982616);
}
// Multiply a pitch increment by a Q16 ratio without overflowing, after
// checking the block's highest pitch against Nyquist. Low bits kept separately.
inline u32 increment(u32 pitch, u32 ratio) {
    return (pitch >> 8) * (ratio >> 8) + (((pitch >> 8) * (ratio & 255)) >> 8) + (((pitch & 255) * (ratio >> 8)) >> 8);
}
} // namespace spectral
