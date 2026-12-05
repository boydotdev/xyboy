#pragma once
#include <opxy/audio.hpp>

namespace maul {
struct Voice {
    opxy::u32 carrier, modulator, sub;  // phases, 2^32 per cycle
    opxy::u32 time;                     // where the note is in its contour, Q16 of Motion (65536 = done)
    opxy::i32 jaw;                      // the formants' lagging share of the contour, Q15
    opxy::i32 snap;                     // the dirty branch's pitch snap, Q12 of an octave-ish (4096 = x2)
    opxy::u32 index;                    // PM index last block, cycles Q16
    opxy::u32 f1, f2;                   // the two formants' coefficients last block, Q31
    opxy::i32 low1, low2;               // the key-tracked high-pass's two smoothing stages, Q27
    opxy::i32 lp1, bp1, lp2, bp2;       // the formant resonators' states, Q27
    opxy::i32 split;                    // the squash's crossover low band, Q27
    opxy::i32 level[2];                 // the squash's gain per band, log2 Q8
    opxy::i32 linear[2];                // the same gains, linear Q12, as last applied
    opxy::i32 smooth;                   // the final gentle low-pass, Q15
    opxy::i32 dc;                       // the dirty branch's DC blocker output, Q27
};
struct Shared {};
}
