#pragma once
#include <opxy/dsp.hpp>
#include <opxy/q31.hpp>
// Shared by engine.cpp and display.cpp (#2757): the Transfer screen draws the
// voice with the engine's own control tables and clipper.
namespace lab808 {
namespace {
// A 33-point table at a Q31 control: 32 intervals, a 15-bit fraction.
inline __attribute__((always_inline)) opxy::i32 interpolate(const opxy::i32* table, opxy::i32 control) {
    const opxy::u32 x = static_cast<opxy::u32>(control < 0 ? 0 : control) >> 11, at = x >> 15;
    return table[at] + opxy::q31::multiply(table[at + 1] - table[at], static_cast<opxy::i32>((x & 32767u) << 16));
}
// Clip's soft clipper, in units of its ceiling 2^26: linear to 0.75, a quadratic
// knee to 1.25 (slope 1 to 0), then flat at 1.0. tools/lab808/tables.py matches it.
const opxy::i32 kKnee = 50331648, kSpan = 33554432;
inline __attribute__((always_inline)) opxy::i32 soft_clip(opxy::i32 x) {
    namespace dsp = opxy::dsp;
    const opxy::i32 sign = x >> 31, magnitude = dsp::abs_sat(x);
    const opxy::i32 d = dsp::clamp(magnitude - kKnee, 0, kSpan);
    // min(): the knee's truncated square can land one unit over the ceiling.
    const opxy::i32 y = dsp::min(dsp::min(magnitude, kKnee) + d - opxy::q31::multiply(d * 4, d * 8), 67108864);
    return (y ^ sign) - sign;
}
}
}
