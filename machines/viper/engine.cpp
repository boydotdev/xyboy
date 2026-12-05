#include "core.h"
#include "tables.h"
#include <opxy/dsp.hpp>
#include <opxy/q31.hpp>

// Viper: a bass wave with white noise whose volume the wave itself plays.
//
// After Viperactive's sub method: rather than distorting a sub and a noise
// layer together (and then cutting most of the noise to get the sub back),
// the noise oscillator's level is modulated by the bass oscillator at audio
// rate. The noise only speaks where the wave is up, so the buzz is locked to
// the note's pitch while the sub underneath stays clean.
//
//   wave (Wave: sine > triangle > saw > square, band-limited)
//     |---- Drive (saturator, sub harmonics) --> Filter (low-pass) --+
//     |                                                              +--> soft ceiling
//     +--> modulator --+                                              |
//          LFO (Rate) -+-- Mod --> level = Floor + Buzz x modulator --> x white noise (Tone)
//
// - Buzz: how far the modulator opens the noise (Serum's mod amount).
//   Level = Floor + Buzz * m, held to 0..1, so with no Floor the noise is
//   gated by the wave's upper half only, as in the original patch.
// - Mod: the modulator, from the wave itself (0) to a sine LFO (1), mixed
//   between. The LFO restarts at its peak on every note.
// - Drive: the sub is saturated on its own (asymmetric soft clip, gentle at
//   first and square by the top, DC-blocked, level-trimmed); the noise is
//   never distorted with it.
// - Filter: a low-pass on the tonal wave alone, after Drive and before the
//   noise joins it (task 2730): it tames a saw or a square (and what Drive
//   adds) toward a sine sub, while the noise, and the unfiltered wave that
//   plays its level, are never touched. Four one-poles, 24 dB an octave, the
//   cutoff following the note from the fundamental itself at 0 up an octave
//   every tenth of the knob to 1024 x its pitch (above the audio band for any
//   bass note), and at 100 out of circuit. Because the cutoff keeps its ratio
//   to the note, the fundamental loses the same on every key, and a fixed
//   make-up holds the sub's level.
// - Output: linear to half the ceiling, then a soft knee to it (half scale Q31).
namespace viper {
namespace {
using opxy::i32;
using opxy::u32;

// a * b >> 15 for any 32-bit a and 0 <= b <= 32767, as one fractional multiply.
inline i32 mul15(i32 a, i32 b) { return opxy::q31::multiply(a, b << 16); }
inline i32 clamp(i32 x, i32 low, i32 high) { return x < low ? low : x > high ? high : x; }

// A 0..65535 knob position along a 17-point table, interpolated.
inline i32 along(const i32 (&table)[17], u32 at) {
    const u32 i = at >> 12;
    if (i >= 16) return table[16];
    return table[i] + ((table[i + 1] - table[i]) * static_cast<i32>(at & 4095) >> 12);
}
inline u32 along(const u32 (&table)[17], u32 at) {
    const u32 i = at >> 12;
    if (i >= 16) return table[16];
    return table[i] + ((table[i + 1] - table[i]) * ((at & 4095) >> 4) >> 8);  // steps < 2^23
}
// 2^-x for x = x16 / 65536 >= 0, Q31 (2^31 at 0), along kExp2's 64 steps an octave.
inline u32 exp2_down(u32 x16) {
    const u32 octaves = x16 >> 16;
    if (octaves >= 31) return 0;
    const u32 i = (x16 >> 10) & 63;
    const i32 fraction31 = static_cast<i32>(x16 & 1023) << 21;
    const u32 step = static_cast<u32>(opxy::q31::multiply(static_cast<i32>(kExp2[i] - kExp2[i + 1]), fraction31));
    return (kExp2[i] - step) >> octaves;
}
inline u32 position(i32 control) { return control <= 0 ? 0 : static_cast<u32>(control) >> 15; }  // 0..65535

inline i32 sine(u32 phase) {
    const u32 at = phase >> 24;
    const i32 fraction = static_cast<i32>((phase >> 16) & 255);
    return sines[at] + ((sines[at + 1] - sines[at]) * fraction >> 8);
}
// Rising from 0 at phase 0, peak at a quarter.
inline i32 triangle(u32 phase) {
    const i32 a = static_cast<i32>(phase >> 15);  // 0..131071
    return a < 32768 ? a : a < 98304 ? 65536 - a : a - 131072;
}
// PolyBLEP residual 32768 (1 - x)^2 for a phase `distance` past (or before)
// a step, x = distance / increment; recip = 2^30 / (increment >> 12).
inline i32 blep(u32 distance, u32 recip) {
    u32 x = (distance >> 12) * recip >> 15;
    if (x > 32768) x = 32768;
    const i32 y = 32768 - static_cast<i32>(x);
    return y * y >> 15;
}
// Above C5 the residual widens to two samples a side (the integrated cubic B-spline, which
// folds 14-16 dB less than PolyBLEP at C6-G#7 and costs ~1.3 dB at 10 kHz), crossfaded in by
// `wide` (Q15) from C5 to C6 (Wide 1) and alone from C6 (Wide 2), so up to C5 the wave is
// unchanged. t = distance / increment, Q15 (two samples = 65536), with recip15 = recip << 15
// (no overflow: recip < 2^17 above C5); `distance` is within two increments.
template <int Wide>
inline i32 blep_wide(u32 distance, u32 recip15, i32 wide) {
    const i32 t = opxy::dsp::min(static_cast<i32>(opxy::dsp::mul_high(distance, recip15) >> 10), 65536);
    i32 broad;
    if (t < 32768) {
        const i32 t2 = t * t >> 15, t3 = t2 * t >> 15, t4 = t2 * t2 >> 15;
        broad = 32768 - ((4 * t - 2 * t3 + (3 * t4 >> 2)) * 10923 >> 15);  // 65536 (1/2 - (4t - 2t^3 + 3t^4/4) / 6)
        if (Wide == 1) {
            const i32 y = 32768 - t;
            const i32 narrow = y * y >> 15;                       // 32768 (1 - t)^2, as blep()
            broad = narrow + mul15(broad - narrow, wide);
        }
    } else {
        const i32 u = 65536 - t, u2 = u * u >> 15;
        broad = (u2 * u2 >> 15) * 2731 >> 15;                    // 65536 (2 - t)^4 / 24
        if (Wide == 1) broad = mul15(broad, wide);                // PolyBLEP is zero here
    }
    return broad;
}
// Rising from 0 at phase 0; falls at half a cycle.
inline i32 saw(u32 phase, u32 increment, u32 recip) {
    const u32 q = phase + 0x80000000u;
    i32 v = static_cast<i32>(q >> 16) - 32768;
    if (q < increment) v += blep(q, recip);
    else if (0u - q < increment) v -= blep(0u - q, recip);
    return v;
}
template <int Wide>
inline i32 saw_wide(u32 phase, u32 increment, u32 recip15, i32 wide) {
    const u32 q = phase + 0x80000000u;
    i32 v = static_cast<i32>(q >> 16) - 32768;
    if (q >> 1 < increment) v += blep_wide<Wide>(q, recip15, wide);
    else if ((0u - q) >> 1 < increment) v -= blep_wide<Wide>(0u - q, recip15, wide);
    return v;
}
// High for the first half of the cycle.
inline i32 square(u32 phase, u32 increment, u32 recip) {
    i32 v = phase < 0x80000000u ? 32768 : -32768;
    const u32 half = phase - 0x80000000u;
    if (phase < increment) v -= blep(phase, recip);
    else if (0u - phase < increment) v += blep(0u - phase, recip);
    else if (half < increment) v += blep(half, recip);
    else if (0u - half < increment) v -= blep(0u - half, recip);
    return v;
}
// Wave's morph: segment 0 sine > triangle, 1 triangle > saw, 2 saw > square.
template <int Segment>
inline i32 wave(u32 phase, i32 blend, u32 increment, u32 recip) {
    i32 a, b;
    if (Segment == 0) { a = sine(phase); b = triangle(phase); }
    else if (Segment == 1) { a = triangle(phase); b = saw(phase, increment, recip); }
    else { a = saw(phase, increment, recip); b = square(phase, increment, recip); }
    return a + mul15(b - a, blend);
}
// Above C5. The square is a saw less the saw half a cycle on (its steps are theirs), so
// saw + (square - saw) x blend = saw - (saw half a cycle on) x blend.
template <int Segment, int Wide>
inline i32 wave_wide(u32 phase, i32 blend, u32 increment, u32 recip15, i32 wide) {
    const i32 a = saw_wide<Wide>(phase, increment, recip15, wide);
    if (Segment == 1) return triangle(phase) + mul15(a - triangle(phase), blend);
    return a - mul15(saw_wide<Wide>(phase + 0x80000000u, increment, recip15, wide), blend);
}

// Linear to 0.5, then a soft knee reaching 1 at 1.25, Q15, for |y| <= 2^16. Branch-free: the
// knee lies on or below the line (soft(u) / 2 <= 3u / 4 < a - 0.5), and at or below 0.5 the knee
// reads 0.5, so the smaller of the two is the line below the knee and the knee above it.
inline i32 ceiling(i32 y) {
    namespace dsp = opxy::dsp;
    const i32 sign = y >> 31;
    const i32 a = (y ^ sign) - sign;
    const i32 u = dsp::min(dsp::mul32(dsp::max(a, 16384) - 16384, 21845) >> 14, 32768);  // (a - 0.5) * 4/3
    const i32 square = dsp::mul32(u, u) >> 15;
    const i32 knee = 16384 + ((3 * u - (dsp::mul32(square, u) >> 15)) >> 2);  // 0.5 + (1.5u - 0.5u^3) / 2
    const i32 out = dsp::min(a, knee);
    return (out ^ sign) - sign;
}

const i32 kSub31 = 15729 << 16;  // the bass wave's level, 0.48: a clean sub stays below the knee
const i32 kNoise = 18022;         // the noise's full level, 0.55
const u32 kFilterFade = 62258;      // 95 %: Filter's crossfade to bypass starts
inline u32 dsp_min_u(u32 a, u32 b) { return a < b ? a : b; }
const u32 kC5 = 12441;              // C5's phase increment >> 12 (523.25 Hz)
const i32 kDcPole = 2146806054;   // Q31 1 - 2 pi 5 / 44100: Drive's DC blocker at about 5 Hz
enum { kFlat = 0, kLowPass = 1, kHighPass = 2 };

// The block runs in passes, each with few live values (the Blackfin has
// eight data registers): the wave, the sub (with Drive), the noise added to it.

// The wave, Q15, from the delivered pitch (glide and bend move within a block).
template <int Segment>
__attribute__((noinline)) u32 waves(u32 phase, i32 blend, u32 recip, opxy::Pitch pitch, i32* w) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const u32 increment = pitch[i];
        phase += increment;
        w[i] = wave<Segment>(phase, blend, increment, recip);
    }
    return phase;
}
template <int Segment, int Wide>
__attribute__((noinline)) u32 waves_wide(u32 phase, i32 blend, u32 recip15, i32 wide, opxy::Pitch pitch, i32* w) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const u32 increment = pitch[i];
        phase += increment;
        w[i] = wave_wide<Segment, Wide>(phase, blend, increment, recip15, wide);
    }
    return phase;
}

// Drive: the wave alone, offset a little (even harmonics) and pushed into the
// soft clipper, DC-blocked, crossfaded in over the first fifth of the knob
// and trimmed to the clean level; then the sub's level. Every multiply is the
// Blackfin's single-cycle fractional one, pre-scaled to the plain product.
__attribute__((noinline)) void drive_sub(Voice& v, const i32* w, i32* sub, i32 push, i32 bias, i32 wet, i32 trim) {
    const i32 push8 = push << 8, wet4 = wet << 4, trim16 = trim << 16;
    i32 last = v.last, held = v.held;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        // ((w + bias) * push >> 8), |w + bias| < 2^16, push < 2^12.
        const i32 x = clamp(opxy::q31::multiply((w[i] + bias) << 15, push8), -32768, 32768);
        // soft(x) = (3x - (x^2 >> 15) x >> 15) >> 1.
        const i32 square = opxy::q31::multiply(x << 15, x << 1);
        const i32 shaped = (3 * x - opxy::q31::multiply(square << 15, x << 1)) >> 1;
        // The blocker's state carries 12 fraction bits: its multiply rounds down, and in Q15 that
        // bias, gained by 1 / (1 - pole), was a DC of ~700 steps (-40 dBFS) on every driven note.
        held = ((shaped - last) << 12) + opxy::q31::multiply(held, kDcPole);
        last = shaped;
        // w + ((held * trim >> 15) - w) * wet >> 14, |difference| < 2^17.
        const i32 driven = w[i] + opxy::q31::multiply((opxy::q31::multiply(held >> 12, trim16) - w[i]) << 13, wet4);
        sub[i] = opxy::q31::multiply(driven, kSub31);
    }
    v.last = last;
    v.held = held;
}
__attribute__((noinline)) void clean_sub(const i32* w, i32* sub) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) sub[i] = opxy::q31::multiply(w[i], kSub31);
}

// Filter: four one-pole low-passes in turn on the sub (states Q27, the sub << 12; the sub with Drive
// stays below 2^15, so the states below 2^27), coefficient g31 (Q31), then the make-up:
// makeup17 = make-up Q12 << 17, so (s * makeup17) >> 31 >> 10 is s * make-up >> 24, back to the
// sub's Q15. Before the noise joins it, so the noise is never filtered.
// wet15 (Q15, 32768 = all filtered) crossfades the dry sub in over Filter's top 5 %.
__attribute__((noinline)) void filter_sub(Voice& v, i32* sub, i32 g31, i32 makeup17, i32 wet15) {
    i32 a = v.lp[0], b = v.lp[1], c = v.lp[2], d = v.lp[3];
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 dry = sub[i];
        a += opxy::q31::multiply((dry << 12) - a, g31);
        b += opxy::q31::multiply(a - b, g31);
        c += opxy::q31::multiply(b - c, g31);
        d += opxy::q31::multiply(c - d, g31);
        const i32 y = opxy::q31::multiply(d, makeup17) >> 10;
        sub[i] = wet15 >= 32768 ? y : dry + ((y - dry) * wet15 >> 15);
    }
    v.lp[0] = a;
    v.lp[1] = b;
    v.lp[2] = c;
    v.lp[3] = d;
}

// The noise's level is Floor + Buzz * modulator, held to 0..1, where the
// modulator is the wave crossfaded (Mod) toward the LFO. floor, buzz and top
// carry the noise's level and Tone's make-up, Q27. White noise through Tone,
// at that level, joins the sub.
template <int Filter>
__attribute__((noinline)) void noise(Voice& v, const i32* w, i32* mix, i32 lfo, i32 lfo_step, i32 blend31, i32 floor, i32 buzz,
                                     i32 top, i32 coefficient31) {
    u32 seed = v.seed;
    i32 state = v.low;
    const i32 buzz1 = buzz << 1;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 m = w[i] + opxy::q31::multiply(lfo - w[i], blend31);
        lfo += lfo_step;
        // floor + m * buzz >> 15, |m| <= 2^15.
        const i32 level = clamp(floor + opxy::q31::multiply(m << 15, buzz1), 0, top);
        seed = seed * 1664525u + 1013904223u;
        const i32 white = static_cast<i32>(seed) >> 16;
        i32 n = white;
        if (Filter == kLowPass) { state += opxy::q31::multiply(white - state, coefficient31); n = state; }
        if (Filter == kHighPass) { state += opxy::q31::multiply(white - state, coefficient31); n = white - state; }
        mix[i] += opxy::q31::multiply(n << 4, level);  // n * level >> 27
    }
    v.seed = seed;
    v.low = Filter == kFlat ? 0 : state;
}
}

void initialize(Voice& v, Shared&, u32 owner) {
    v.phase = 0;
    v.lfo = 0x40000000u;
    v.lfo_last = 32767;
    v.seed = owner * 0x9e3779b9u + 0x6a09e667u;
    v.low = v.last = v.held = 0;
    v.lp[0] = v.lp[1] = v.lp[2] = v.lp[3] = 0;
}
// A note: the LFO restarts at its peak, so every note opens the noise the
// same way. A new voice's wave starts at zero (initialize, or destroy at the
// end of its last note); a retrigger of a sounding voice keeps the wave's
// phase, so a mono line never restarts the sub mid-cycle (that step was a
// click). Filters and the DC blocker run on.
void start(Voice& v, Shared&, u32) {
    v.lfo = 0x40000000u;
    v.lfo_last = 32767;
}
void destroy(Voice& v, Shared&, u32) { v.phase = 0; }

void render(Voice& v, Shared&, u32, opxy::Output output, opxy::Parameters parameters, opxy::Pitch pitch) {
    const u32 shape = position(parameters[0]), buzz = position(parameters[1]);
    const u32 mod = position(parameters[2]), drive = position(parameters[3]);
    const u32 tone = position(parameters[4]), floor = position(parameters[5]);
    const u32 rate = position(parameters[6]), filter = position(parameters[7]);

    const u32 at = shape * 3;  // three morph segments
    const int segment = static_cast<int>(at >> 16);
    const i32 blend = static_cast<i32>((at & 65535) >> 1);
    const u32 coarse = pitch[opxy::block_frames / 2] >> 12;
    const u32 recip = coarse ? (1u << 30) / coarse : 1u << 30;
    i32 w[opxy::block_frames], mix[opxy::block_frames];
    // Above C5: the wide residual's share (0 at C5, all of it from C6) and C5 / f (Q15) for Drive.
    const bool high = coarse > kC5;
    const i32 wide = high ? opxy::dsp::min(static_cast<i32>((coarse < 2 * kC5 ? coarse : 2 * kC5) * 86308u >> 15) - 32768, 32767) : 0;
    const i32 below = high ? static_cast<i32>(kC5 * recip >> 15) : 32768;
    if (segment == 0 || !high) {  // sine > triangle has no steps
        if (segment == 0) v.phase = waves<0>(v.phase, blend, recip, pitch, w);
        else if (segment == 1) v.phase = waves<1>(v.phase, blend, recip, pitch, w);
        else v.phase = waves<2>(v.phase, blend, recip, pitch, w);
    } else if (wide < 32767) {
        if (segment == 1) v.phase = waves_wide<1, 1>(v.phase, blend, recip << 15, wide, pitch, w);
        else v.phase = waves_wide<2, 1>(v.phase, blend, recip << 15, wide, pitch, w);
    } else {
        if (segment == 1) v.phase = waves_wide<1, 2>(v.phase, blend, recip << 15, wide, pitch, w);
        else v.phase = waves_wide<2, 2>(v.phase, blend, recip << 15, wide, pitch, w);
    }

    // Drive: x2/3 (just shy of the clipper's knee) to x16 along the cube of
    // the knob, an offset up to 0.12, the dry wave fading out over the first
    // fifth, the level trimmed to match.
    // At zero the stage rests (its DC blocker cleared); turning it up fades
    // its wet share in from nothing, so it starts without a thump.
    if (drive) {
        const i32 d = static_cast<i32>(drive >> 1);  // Q15
        i32 grit = mul15(mul15(d, d), d) * 3925 >> 15;  // the push above the clean x2/3, Q8
        i32 wet = drive >= 13107 ? 16384 : static_cast<i32>(drive * 16384 / 13107);
        if (high) {  // above C5 the clipper's harmonics would fold: Drive eases off as (C5 / f)^2
            const i32 ease = mul15(below, below);
            grit = mul15(grit, ease);
            wet = mul15(wet, ease);
        }
        const i32 push = 171 + grit;
        const i32 bias = d * 3932 >> 15;
        const i32 trim = 32767 - (d * 9830 >> 15);  // down to 0.7
        drive_sub(v, w, mix, push, bias, wet, trim);
    } else {
        clean_sub(w, mix);
        v.last = v.held = 0;
    }

    // Filter, on the sub alone (the wave after Drive), before the noise joins it; the noise and the
    // modulator read nothing it touches. The knob closes from the top: c = 1 - knob. The cutoff is
    // a ratio of the note's pitch, R = 1024^(1 - c) = 2^(10 knob), so the cutoff over the sample
    // rate is F = increment x R / 2^32 (Q22 below: increment x (R / 1024, Q31) >> 31). The
    // coefficient is the one-pole's exact g = 1 - e^-w, w = 2 pi F, as 1 - 2^-(w log2 e): it
    // reaches 1 (no filtering) as the cutoff passes the sample rate, so the open end of the knob
    // is seamless, and it is stable at any cutoff. At 100 the stage rests with its states on the
    // sub, so turning it down starts without a step.
    // Taper (#2745 proposal): 0..95 % sweeps the cutoff 1x -> 64x the note (an octave every 15.8 %),
    // then 95..100 % crossfades the filtered sub to the dry one, so 100 is still out of circuit and
    // leaving it makes no step. `closed` is the 1024x-law position with the same cutoff.
    const u32 closed = filter >= 65535 ? 0 : 65535 - (dsp_min_u(filter, kFilterFade) * 20696u >> 15);
    const i32 wet15 = filter <= kFilterFade ? 32768 : static_cast<i32>((65535 - filter) * 10u);  // 32768 / 3277 ~ 10
    if (closed) {
        const u32 increment = pitch[opxy::block_frames / 2];
        const u32 ratio = exp2_down(closed * 10);  // R / 1024, Q31
        const i32 f22 = opxy::q31::multiply(static_cast<i32>(increment > 0x7fffffffu ? 0x7fffffffu : increment),
                                            static_cast<i32>(ratio > 0x7fffffffu ? 0x7fffffffu : ratio));
        // Past 4 x the sample rate, e^-w is below 2^-36: g is 1.
        const u32 rest = f22 >= (1 << 24) ? 0 : exp2_down(static_cast<u32>(opxy::q31::multiply(f22, kLog2eTwoPi)));
        const i32 g31 = rest >= 0x7fffffffu ? 0 : static_cast<i32>(0x7fffffffu - rest);
        filter_sub(v, mix, g31, along(kFilterMakeup, closed) << 17, wet15);
    } else {
        v.lp[0] = v.lp[1] = v.lp[2] = v.lp[3] = mix[opxy::block_frames - 1] << 12;
    }

    // The LFO, interpolated across the block from its last value.
    v.lfo += along(kRateInc, rate) * opxy::block_frames;
    const i32 lfo_end = sine(v.lfo);
    const i32 lfo_start = v.lfo_last;
    v.lfo_last = lfo_end;

    if (buzz || floor) {
        // Q27 levels: the noise's full level with Tone's make-up (at most 2.2 x 2^27).
        const i32 top = mul15(along(kToneMakeup, tone) << 15, kNoise);
        const i32 base = static_cast<i32>((floor >> 8) * (floor >> 8) >> 1);  // the square of the knob: fine at the bottom
        const i32 lfo_step = (lfo_end - lfo_start) / static_cast<i32>(opxy::block_frames);
        const i32 blend31 = static_cast<i32>(mod >> 1) << 16;
        const i32 low = along(kToneLow, tone), high = along(kToneHigh, tone);
        const i32 f = mul15(top, base), b = mul15(top, along(kBuzzTaper, buzz));  // Buzz^1.5
        if (high) noise<kHighPass>(v, w, mix, lfo_start, lfo_step, blend31, f, b, top, high << 16);
        else if (low < 32767) noise<kLowPass>(v, w, mix, lfo_start, lfo_step, blend31, f, b, top, low << 16);
        else noise<kFlat>(v, w, mix, lfo_start, lfo_step, blend31, f, b, top, 0);
    }

    for (unsigned i = 0; i < opxy::block_frames; ++i) output[i] = ceiling(opxy::dsp::clamp(mix[i], -65536, 65536)) << 15;
}
}
