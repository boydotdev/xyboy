#pragma once
#include <opxy/types.hpp>

// How each knob's travel maps onto the sound, shared by the engine and the
// screen so the picture moves the way the voice does. Every sweep is a
// 17-point table along the control, interpolated.
namespace hoover {
// Morph: the PWM sweep's speed, 0.3 Hz rising to 6 Hz (0.3 * 20^m), as a
// per-sample phase increment (2^32 per cycle).
const opxy::u32 kPwmRate[17] = {29217,  35234,  42488,  51237,  61787,  74510,  89852,  108354, 130664,
                                157569, 190014, 229140, 276322, 333219, 401831, 484572, 584349};
// Morph: how far the second saw's offset swings either side of half a
// cycle, 6% to 42% of a cycle, Q16 cycles.
const opxy::u32 kPwmDepth[17] = {3932,  5407,  6881,  8356,  9830,  11305, 12780, 14254, 15729,
                                 17203, 18678, 20152, 21627, 23101, 24576, 26051, 27525};
// Ensemble: its sweep, 0.5 Hz (a gentle Juno-style shimmer) to 2.2 Hz.
const opxy::u32 kChorusRate[17] = {48696,  53420,  58603,  64289,  70527,  77370,  84876,  93111, 102145,
                                   112056, 122928, 134854, 147938, 162292, 178038, 195312, 214261};
// Ensemble: each tap's swing, 0.15 ms to 6.5 ms (seasick), samples Q8.
const opxy::u32 kChorusDepth[17] = {1693,  1973,  2814,  4214,  6174,  8694,  11775, 15415, 19616,
                                    24376, 29697, 35578, 42018, 49019, 56580, 64701, 73382};
// Ensemble: each tap's level (0.3 at most) and the dry stack's, the rest,
// Q15: together they never add up past the stack's own peak.
const opxy::u32 kChorusWet[17] = {0, 2681, 4355, 5784, 7074, 8270, 9396, 9830, 9830, 9830, 9830, 9830, 9830, 9830, 9830, 9830, 9830};
const opxy::u32 kChorusDry[17] = {32768, 27406, 24058, 21200, 18620, 16228, 13976, 13108, 13108, 13108, 13108, 13108, 13108, 13108, 13108, 13108, 13108};
// Dive, by its distance from the centre: where the swoop starts, a quarter
// semitone to two octaves from the note (semitones Q16)...
const opxy::u32 kDiveDepth[17] = {16384,  34815,  72257,  123276,  185758,  258433,  340420,  431060, 529831,
                                  636310, 750140, 871017, 998678, 1132890, 1273445, 1420159, 1572864};
// ...and how fast it lands: what remains after each 64-sample block, Q14,
// for a time constant of 6 ms growing to 180 ms with the depth.
const opxy::u32 kDiveCoefficient[17] = {12864, 13474, 13988, 14418, 14775, 15071, 15314, 15513, 15676, 15809, 15918, 16006, 16078, 16136, 16183, 16221, 16252};
// 2^(n/12) for n = 0..12, Q16.
const opxy::u32 kSemitones[13] = {65536, 69433, 73562,  77936,  82570,  87480, 92682,
                                  98193, 104032, 110218, 116772, 123715, 131072};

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

// Dive's knob: the centre (a 2% dead zone either side) is no swoop; to the
// right the note dives down into its pitch, to the left it scoops up into it.
// amount is 0..65535 beyond the dead zone; direction +1 dives, -1 rises, 0 none.
struct Swoop { opxy::u32 amount; opxy::i32 direction; };
inline Swoop swoop(opxy::i32 control) {
    const opxy::i32 at = static_cast<opxy::i32>(position(control)) - 32768;  // -32768..32767
    const opxy::i32 dead = 1311;                                          // 2% of the travel
    const opxy::i32 magnitude = at < 0 ? -at : at;
    Swoop result;
    if (magnitude <= dead) {
        result.amount = 0;
        result.direction = 0;
        return result;
    }
    // (magnitude - dead) * 65535 / (32768 - dead), as a multiply: no division per block.
    opxy::u32 amount = static_cast<opxy::u32>(magnitude - dead) * 68267u >> 15;
    result.amount = amount > 65535 ? 65535 : amount;
    result.direction = at > 0 ? 1 : -1;
    return result;
}

// Morph's PWM: the second saw's offset (2^32 per cycle) at the sweep's phase:
// half a cycle, swung either side by kPwmDepth along a triangle.
inline opxy::u32 pwm_width(opxy::u32 sweep_phase, opxy::u32 morph) {
    const opxy::i32 swing = static_cast<opxy::i32>(along(kPwmDepth, morph));  // Q16 cycles
    const opxy::u32 folded = sweep_phase & 0x80000000u ? ~sweep_phase : sweep_phase;
    const opxy::i32 sweep = static_cast<opxy::i32>(folded >> 16) * 2 - 32767;  // -1..1, Q15
    return 0x80000000u + (static_cast<opxy::u32>(sweep * (swing >> 1) >> 14) << 16);
}
// The swoop's fall over one 64-sample block: what remains of magnitude
// (semitones Q16) on its way to a point just past the note.
inline opxy::i32 swoop_fall(opxy::i32 magnitude, opxy::i32 land, opxy::i32 coefficient) {
    const opxy::i32 next = (((magnitude + land) >> 4) * coefficient >> 10) - land;
    return next < 0 ? 0 : next;
}
// 2^(semitones / 12), Q12, for semitones Q16 within about -48..+48.
inline opxy::u32 ratio(opxy::i32 semitones) {
    opxy::i32 octave = 0;
    while (semitones < 0) { semitones += 12 << 16; --octave; }
    while (semitones >= 12 << 16) { semitones -= 12 << 16; ++octave; }
    const opxy::u32 n = static_cast<opxy::u32>(semitones) >> 16, part = (static_cast<opxy::u32>(semitones) & 65535) >> 4;
    const opxy::u32 r = kSemitones[n] + ((kSemitones[n + 1] - kSemitones[n]) * part >> 12);  // Q16, 1..2
    return octave >= 0 ? (r >> 4) << octave : (r >> 4) >> -octave;
}

// Stack's three extra layers fade in one after another over its travel: the
// sub octave (first third), the octave up (second) and the fifth (last).
// How far a layer has faded in, Q12 (0..4096), at a 0..65535 position.
inline opxy::u32 layer_fade(opxy::u32 at, unsigned layer) {
    if (layer == 0) return 4096;
    const opxy::u32 start = (layer - 1) * 21845u;
    return at <= start ? 0 : at - start >= 21845 ? 4096 : (at - start) * 3 >> 4;  // 4096 / 21845
}
// Each layer's level, Q12: its fade times its weight. The sub carries the most
// weight; the octave and the fifth add edge.
const opxy::u32 kLayerWeight[4] = {4096, 3277, 2458, 1843};  // 1, 0.8, 0.6, 0.45
inline opxy::u32 layer_level(opxy::u32 at, unsigned layer) {
    return layer_fade(at, layer) * kLayerWeight[layer] >> 12;
}
// Each layer's interval from the note, semitones: unison, sub, octave, fifth.
const opxy::i32 kInterval[4] = {0, -12, 12, 7};
// Stack also spreads the layers apart, up to 18 cents at full travel, each
// layer a different share of it (eighths): the stack never beats in step.
const opxy::i32 kSpread[4] = {-2, 4, 8, -6};
}
