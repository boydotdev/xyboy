#pragma once
#include <opxy/types.hpp>

// Maul's knob travel and its talking contour, shared by the voice and the
// screen so the picture moves the way the sound does.
namespace maul {
const unsigned kRatios = 8, kShapes = 4;
// Ratio: modulator/carrier, doubled so half ratios stay whole: 0.5 1 1.5 2 3 4 6 8.
const opxy::u32 kRatio2[kRatios] = {1, 2, 3, 4, 6, 8, 12, 16};

// Bite: the PM index, 0..6 radians as cycles Q16, on a v^1.6 curve so the
// first half stays round and the second half snarls.
const opxy::u32 kIndex[17] = {0, 741, 2247, 4298, 6810, 9732, 13029, 16673, 20644, 24926, 29503, 34363,
    39496, 44892, 50543, 56442, 62582};
// The same in hundredths of a radian, for the caption.
const opxy::u32 kIndexCenti[17] = {0, 7, 22, 41, 65, 93, 125, 160, 198, 239, 283, 329,
    379, 430, 485, 541, 600};
// Motion: how far a block moves the contour (Q16 of its length), 40 ms .. 2 s.
const opxy::u32 kStep[17] = {2378, 1862, 1458, 1142, 894, 700, 548, 429, 336, 263, 206, 161,
    126, 99, 78, 61, 48};
const opxy::u32 kMotionMs[17] = {40, 51, 65, 83, 106, 136, 173, 221, 283, 361, 461, 589,
    752, 960, 1226, 1566, 2000};
// Crush: the drive into the jaw, 0..24 dB, Q8.
const opxy::u32 kCrushGain[17] = {256, 304, 362, 430, 511, 607, 722, 858, 1019, 1211, 1440, 1711,
    2033, 2417, 2872, 3414, 4057};

// The contour's four shapes, Q15, over the note's first Motion (33 points).
// Punch snaps open and falls back; Yowl rises then falls; Double bites
// twice; Hold opens and stays open while the note sounds.
const opxy::i32 kContour[kShapes][33] = {
    {0, 25599, 29109, 24697, 20953, 17777, 15082, 12795, 10856, 9210, 7814, 6629, 5624, 4771, 4048, 3434, 2913,
     2472, 2097, 1779, 1509, 1280, 1086, 922, 782, 663, 563, 477, 405, 344, 291, 247, 0},
    {0, 737, 2761, 5793, 9553, 13761, 18136, 22399, 26271, 29471, 31719, 32736, 32625, 32073, 31146, 29886, 28337,
     26544, 24551, 22399, 20134, 17800, 15439, 13095, 10813, 8636, 6607, 4770, 3169, 1848, 851, 220, 0},
    {0, 5509, 17407, 28749, 32739, 31415, 28494, 24507, 19988, 15469, 11482, 8561, 7237, 8074, 10887, 14842, 19099,
     22819, 25161, 25478, 24741, 23337, 21392, 19033, 16386, 13577, 10733, 7980, 5444, 3252, 1529, 403, 0},
    {0, 1408, 5120, 10368, 16384, 22399, 27647, 31359, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767,
     32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767}};

// Formant centres as octaves above 125 Hz, Q12. The jaw rests on a dark
// "oo" (250/600 Hz) and opens toward Jaw's vowel: oh, ah, eh, yeah.
const opxy::i32 kRest[2] = {4096, 9269};
const opxy::i32 kVowel[4][2] = {{6084, 11665}, {9269, 15065}, {6873, 17461}, {10588, 18780}};
const opxy::i32 kLowest = 2155, kHighest = 23349;  // 180 Hz .. 6.5 kHz

// A Q31 control (0..1) as 0..65535.
inline opxy::u32 position(opxy::i32 control) {
    return control < 0 ? 0u : static_cast<opxy::u32>(control) >> 15;
}
// A Q31 enum control as its choice, as the stock menu quantizes it.
inline opxy::u32 choice(opxy::i32 control, opxy::u32 count) {
    const opxy::u32 i = control < 0 ? 0u : ((static_cast<opxy::u32>(control) >> 16) * count) >> 15;
    return i < count ? i : count - 1;
}
// A 17-entry table at a 0..65535 position, interpolated.
inline opxy::u32 along(const opxy::u32 (&table)[17], opxy::u32 at) {
    const opxy::u32 i = at >> 12, part = at & 4095;
    if (i >= 16) return table[16];
    const opxy::u32 low = table[i], high = table[i + 1];
    if (high >= low) return low + (((high - low) >> 8) * part >> 4) + (((high - low) & 255) * part >> 12);
    return low - (((low - high) >> 8) * part >> 4) - (((low - high) & 255) * part >> 12);
}
// The contour of a shape at a time (Q16 of Motion), Q15.
inline opxy::i32 contour(opxy::u32 shape, opxy::u32 time) {
    if (time >= 65536) return kContour[shape][32];
    const opxy::u32 i = time >> 11;
    const opxy::i32 part = static_cast<opxy::i32>(time & 2047);
    const opxy::i32 a = kContour[shape][i], b = kContour[shape][i + 1];
    return a + ((b - a) * part >> 11);
}
// Where the two formants sit (octaves above 125 Hz, Q12) for a jaw position
// (0..65535), the formants' share of the contour (Q15) and a throat
// transpose (Q12 octaves).
inline void formants(opxy::u32 jaw, opxy::i32 open, opxy::i32 throat, opxy::i32* out) {
    const opxy::u32 x = jaw * 3;
    opxy::u32 segment = x >> 16;
    opxy::i32 part = static_cast<opxy::i32>(x & 65535) >> 1;  // Q15
    if (segment >= 3) { segment = 2; part = 32768; }
    // The rest leans a quarter of the way to Jaw's vowel, so Jaw is heard
    // (and seen) on a held note after the gesture, not only during it.
    open = 8192 + (open * 3 >> 2);
    for (unsigned k = 0; k < 2; ++k) {
        const opxy::i32 a = kVowel[segment][k], b = kVowel[segment + 1][k];
        const opxy::i32 vowel = a + ((b - a) * part >> 15);
        opxy::i32 at = kRest[k] + ((vowel - kRest[k]) * open >> 15) + throat;
        out[k] = at < kLowest ? kLowest : at > kHighest ? kHighest : at;
    }
}
// The throat's transpose, -1..+1 octave (Q12), from its control.
inline opxy::i32 throat(opxy::i32 control) {
    return (static_cast<opxy::i32>(position(control)) - 32768) >> 3;
}
}
