#pragma once
#include <opxy/audio.hpp>

namespace rupture {
const unsigned kRing = 512;  // the comb's delay ring, samples (24..480 used)

struct Voice {
    opxy::u32 phase, sub;      // the exciter's and the clean sub's phases, 2^32 per cycle
    opxy::u32 time;            // where the note is in its strike gesture, Q16 of Strike (65536 = done)
    opxy::u16 strike;          // the strike last heard (for its noise burst), +1; 0 = none yet
    opxy::u16 lifted;          // a strike has lifted the exciter this note (its phase needs easing back)
    opxy::i32 noise;           // the burst's level, Q15
    opxy::u32 seed;            // the burst's noise
    opxy::i32 last;            // the last noise sample, for its high-pass
    opxy::u32 delay;           // the comb's delay last block, samples Q8
    opxy::i32 feedback;        // the comb's signed feedback, Q31, glided through zero
    opxy::i32 damp;            // the feedback's one-pole damping state, Q27
    opxy::u32 write;           // the ring's write position
    opxy::u32 notchAt;         // the notch's coefficient last block, Q31
    opxy::i32 nlp, nbp;        // the notch's resonator states, Q27
    opxy::i32 low1, low2;      // the key-tracked high-pass's stages, Q27
    opxy::i32 split;           // the squash's crossover low band, Q27
    opxy::i32 level[2];        // the squash's gains, log2 Q8
    opxy::i32 linear[2];       // the same, linear Q12, as last applied
    opxy::i32 dcIn, dcOut;     // the dirty branch's DC blocker: last input and output, Q29
    alignas(opxy::i32) opxy::i16 ring[kRing + 2]; // pad, wrap sample, then the comb's Q15 memory
};
struct Shared {};
}
