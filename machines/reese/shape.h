#pragma once
#include <opxy/types.hpp>
#include <opxy/q31.hpp>

// How each knob's travel maps onto the sound, shared by the engine and the
// screen so the picture moves the way the voice does. Every sweep is a
// 17-point table along the control, interpolated.
namespace reese {
// Beat: half the pair's beat rate as a per-sample phase increment (2^32 per
// cycle), so the pair sits this far either side of the note in Hz. The beat
// runs 0.1 Hz to 12 Hz at MIDI 36 (65.406391 Hz), then tracks render pitch.
// Exponential reference curve (0.1 * 120^b), unchanged from task/2658.
const opxy::u32 kHalfBeat[17] = {4870,   6568,   8859,   11949,  16117,  21739,  29321,  39549, 53344,
                                 71950,  97046,  130897, 176554, 238137, 321200, 433235, 584349};
// The reference beat in hundredths of a hertz, for the caption.
const opxy::u32 kBeatCentiHz[17] = {10, 14, 18, 25, 33, 45, 60, 81, 110, 148, 199, 269, 363, 489, 660, 890, 1200};

// Stack: each saw's level, Q12, along the knob. The pair always sounds; the
// centre fades in over the first half (2 saws -> 3, reaching it exactly at
// 50 %); the outer pair and the octave-down saw fade in over the second (3 ->
// the 5-saw neuro stack). Every step of the knob moves a level: no plateaus.
const opxy::u32 kCentre[17] = {0, 512, 1024, 1536, 2048, 2560, 3072, 3584, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096};
const opxy::u32 kOuter[17] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 486, 973, 1459, 1946, 2432, 2918, 3379, 3891};
const opxy::u32 kOctave[17] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 384, 768, 1152, 1536, 1920, 2304, 2560, 3072};
// The level that holds the stack's loudness about steady as saws join, Q12.
const opxy::u32 kStackNorm[17] = {1536, 1531, 1515, 1491, 1458, 1420, 1377, 1332, 1283, 1278, 1258, 1227, 1187, 1142, 1093, 1044, 998};

// Grit: the drive into the soft clipper, x1 to x9 (Q8), ...
const opxy::u32 kDrive[17] = {256, 294, 337, 387, 443, 509, 584, 669, 768, 881, 1011, 1160, 1330, 1526, 1751, 2008, 2304};
// ...the level after it that keeps loudness about steady (Q12), ...
const opxy::u32 kTrim[17] = {3686, 3410, 3175, 2973, 2811, 2681, 2574, 2489, 2419, 2361, 2311, 2271, 2236, 2208, 2184, 2162, 2145};
// ...and the phase-warp's depth, in cycles Q16 (at most 0.2 so the bent ramp
// keeps rising).
const opxy::u32 kWarp[17] = {0, 410, 820, 1229, 1638, 2458, 3277, 4096, 4915, 5734, 6554, 7373, 8192, 9011, 9830, 11469, 13107};

// Where every note starts each saw (and the sub, at 0), so every note starts
// at the same point of its beat: the pair 0.12 cycle apart, the outer pair 0.36.
const opxy::u32 kSpread = 0x0f5c28f6u;  // 0.06 cycle

// Each saw of the stack (the pair, sharp then flat; the centre; the outer
// pair; the saw an octave down), as the voice runs it:
// - where a note starts it, in kSpread steps from the middle of its cycle
//   (where a saw is silent, so the note starts without a click), so every
//   note begins at the same point of its beat;
// - how far it slips per beat against the centre, in quarter cycles of its
//   own: the pair half a cycle either way (one cycle apart per beat), the
//   outer pair three times that, the octave-down saw a quarter back.
const opxy::i32 kStart[6] = {1, -1, 0, 3, -3, 0};
const opxy::i32 kSlipQuarters[6] = {2, -2, 0, 6, -6, -1};

// Drift: half the beat pushed about by the random walk (wander, -1..1 Q15)
// times the knob (0..65535): from standing still to twice as fast at the
// extremes of the walk. The product is split so it stays inside 32 bits
// (exactly half * factor / 4096, rounded down): taken whole, it overflowed at
// the top of Beat on a wide walk, and the beat collapsed for a moment.
inline opxy::u32 drifted(opxy::u32 half, opxy::i32 wander, opxy::u32 drift) {
    if (!drift) return half;
    const opxy::u32 factor = static_cast<opxy::u32>(4096 + (wander * static_cast<opxy::i32>(drift) >> 19));
    return (half >> 12) * factor + ((half & 4095) * factor >> 12);
}

// MIDI 36, A4=440 Hz, at 44100 samples/s: floor(Hz * 2^32 / 44100).
const opxy::u32 kReferencePitch = 6370029u;
// Guard pathological public pitch values; even the sharp outer saw stays
// below Nyquist (1.3 * max < 2^31), and the octave saw stays above 4096.
inline opxy::u32 safe_pitch(opxy::u32 pitch) {
    return pitch < 16384u ? 16384u : pitch > 0x60000000u ? 0x60000000u : pitch;
}
// Fractional long division, once per block. Each remainder is < reference;
// doubling it fits 24 bits. No 64-bit runtime helpers or per-sample divides.
// Drift is applied BEFORE tracking, with the old tenth-of-pitch safety cap.
inline opxy::i32 beat_ratio(opxy::u32 half, opxy::i32 wander, opxy::u32 drift) {
    opxy::u32 rest = drifted(half, wander, drift);
    if (rest > kReferencePitch / 10) rest = kReferencePitch / 10;
    opxy::u32 ratio = 0;
    for (unsigned bit = 0; bit < 31; ++bit) {
        rest <<= 1;
        // All ones when the reference fits (rest < 2 reference < 2^31), by
        // arithmetic rather than a branch.
        const opxy::u32 fits = static_cast<opxy::u32>(static_cast<opxy::i32>(kReferencePitch - 1 - rest) >> 31);
        rest -= kReferencePitch & fits;
        ratio = (ratio << 1) - fits;
    }
    return static_cast<opxy::i32>(ratio);
}
inline opxy::u32 tracked_half(opxy::u32 pitch, opxy::i32 ratio) {
    return static_cast<opxy::u32>(opxy::q31::multiply(static_cast<opxy::i32>(safe_pitch(pitch)), ratio));
}
// A Q31 control (0..1) as 0..65535.
inline opxy::u32 position(opxy::i32 control) {
    return control < 0 ? 0u : static_cast<opxy::u32>(control) >> 15;
}
// A table's value at a 0..65535 position, interpolated between its 17 entries.
// Tables hold at most 2^24, so the products stay inside 32 bits.
inline opxy::u32 along(const opxy::u32 (&table)[17], opxy::u32 at) {
    const opxy::u32 i = at >> 12, part = at & 4095;
    if (i >= 16) return table[16];
    const opxy::u32 low = table[i], high = table[i + 1];
    if (high >= low) return low + (((high - low) >> 8) * part >> 4) + (((high - low) & 255) * part >> 12);
    return low - (((low - high) >> 8) * part >> 4) - (((low - high) & 255) * part >> 12);
}

// The soft clipper, Q15 in and out: 1.5x - 0.5x^3, flat beyond +/-1.
inline opxy::i32 soften(opxy::i32 x) {
    if (x >= 32768) return 32768;
    if (x <= -32768) return -32768;
    const opxy::i32 square = x * x >> 15;
    return (3 * x - (square * x >> 15)) >> 1;
}
// A signed triangle, -32768..32767, from a phase.
inline opxy::i32 swing(opxy::u32 phase) {
    const opxy::u32 folded = phase & 0x80000000u ? ~phase : phase;
    return static_cast<opxy::i32>(folded >> 15) - 32768;
}
// The phase-warp's bend: 4p(1-p) of the cycle, Q16, zero at the wrap.
inline opxy::u32 hump(opxy::u32 phase) {
    const opxy::u32 x = phase >> 16;
    return x * (65536 - x) >> 14;
}
}
