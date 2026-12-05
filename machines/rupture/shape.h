#pragma once
#include <opxy/dsp.hpp>
#include <opxy/types.hpp>

// Rupture's knob travel and strike gesture, shared by the voice and the
// screen so the picture moves the way the sound does.
namespace rupture {
const unsigned kBodies = 6, kPatterns = 4;
// Body: the comb's tooth spacing as a multiple of the note.
const opxy::u32 kBody[kBodies] = {1, 2, 3, 4, 6, 8};
// Strike: how far a block moves the gesture (Q16 of its length), 20 ms .. 1.2 s.
const opxy::u32 kStep[17] = {4755, 3682, 2851, 2207, 1709, 1323, 1024, 793, 614, 475, 368, 285, 221, 171, 132, 102, 79};
const opxy::u32 kStrikeMs[17] = {20, 26, 33, 43, 56, 72, 93, 120, 155, 200, 258, 334, 431, 557, 719, 929, 1200};
// Heat: the drive into the asymmetric saturator, 0..24 dB, Q8.
const opxy::u32 kHeat[17] = {256, 304, 362, 430, 511, 607, 722, 858, 1019, 1211, 1440, 1711, 2033, 2417, 2872, 3414, 4057};
// 2^x for x in 0..1 (33 steps), Q15.
const opxy::u32 kExp2[33] = {32768, 33486, 34219, 34968, 35734, 36516, 37316, 38133, 38968, 39821, 40693, 41584,
    42495, 43425, 44376, 45348, 46341, 47356, 48393, 49452, 50535, 51642, 52773, 53928,
    55109, 56316, 57549, 58809, 60097, 61413, 62757, 64132, 65536};
// 2^(octaves), Q12, for 0..3 octaves (Q12).
inline opxy::u32 power(opxy::u32 octaves) {
    const opxy::u32 whole = octaves >> 12;
    return (kExp2[(octaves & 4095) >> 7] << whole) >> 3;
}
// Metal (Q15) -> the comb's feedback, Q31: 0.35 .. 0.88 on m(2 - m).
inline opxy::i32 comb_gain(opxy::i32 metal) {
    return 751619277 + static_cast<opxy::i32>((1138166333 >> 15) * (metal * (65536 - metal) >> 15));
}
// Metal (Q15) -> the comb's wet share, Q15: 0.25 .. 0.9.
inline opxy::i32 comb_wet(opxy::i32 metal) { return 8192 + (metal * 21299 >> 15); }
// The strike's tear: Tear (0..65535) times the gesture's energy (Q15), Q15.
inline opxy::i32 tear_energy(opxy::u32 tear, opxy::i32 e) { return static_cast<opxy::i32>(tear >> 1) * e >> 15; }
// The exciter's pitch multiplier, Q12: up to two octaves above the note at a full tear.
inline opxy::u32 exciter_lift(opxy::i32 tearE) { return power(static_cast<opxy::u32>(tearE) >> 2); }
// The comb's delay multiplier, Q12: its teeth up to an octave below their place at a full tear.
inline opxy::u32 comb_stretch(opxy::i32 tearE) { return power(static_cast<opxy::u32>(tearE) >> 3); }
// Ratchet's four strike levels, Q15.
const opxy::i32 kRatchet[4] = {32768, 24576, 18022, 11469};

inline opxy::u32 position(opxy::i32 control) {
    return control < 0 ? 0u : static_cast<opxy::u32>(control) >> 15;
}
inline opxy::u32 choice(opxy::i32 control, opxy::u32 count) {
    const opxy::u32 i = control < 0 ? 0u : ((static_cast<opxy::u32>(control) >> 16) * count) >> 15;
    return i < count ? i : count - 1;
}
inline opxy::u32 along(const opxy::u32 (&table)[17], opxy::u32 at) {
    const opxy::u32 i = at >> 12, part = at & 4095;
    if (i >= 16) return table[16];
    const opxy::u32 low = table[i], high = table[i + 1];
    if (high >= low) return low + (((high - low) >> 8) * part >> 4) + (((high - low) & 255) * part >> 12);
    return low - (((low - high) >> 8) * part >> 4) - (((low - high) & 255) * part >> 12);
}
// The strike gesture at a time (Q16 of Strike): its energy (Q15) and which
// strike it is in (0..3). Slam is one downward strike; Twice a second,
// quieter one at 55%; Roll four decaying strikes (a ratchet); Ring a short onset
// into steady excitation that never ends.
inline opxy::i32 gesture(opxy::u32 pattern, opxy::u32 time, opxy::u32& which) {
    which = 0;
    if (pattern == 3) {
        if (time >= 9830) return 16384;
        // time * 16384 / 9830, exactly, without a divide call.
        return 32768 - static_cast<opxy::i32>(opxy::dsp::divide(time * 16384, opxy::dsp::Reciprocal{0xffffffffu / 9830, 9830}));
    }
    if (time >= 65536) { which = pattern == 2 ? 3 : pattern == 1 ? 1 : 0; return 0; }
    opxy::i32 level = 32768;
    opxy::u32 local;  // 0..65535 within the strike
    if (pattern == 0) local = time;
    else if (pattern == 1) {
        if (time < 36045) local = time * 465 >> 8;  // / 0.55
        else { which = 1; level = 19661; local = (time - 36045) * 569 >> 8; }  // / 0.45
    } else {
        which = time >> 14;
        level = kRatchet[which];
        local = (time & 16383) << 2;
    }
    if (local > 65535) local = 65535;
    const opxy::i32 fall = 32768 - static_cast<opxy::i32>(local >> 1);  // Q15
    return (fall * fall >> 15) * level >> 15;
}
}
