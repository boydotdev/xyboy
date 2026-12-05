#pragma once
#include <opxy/audio.hpp>

namespace viper {
struct Voice {
    opxy::u32 phase;     // the bass wave, 2^32 per cycle
    opxy::u32 lfo;       // the LFO's phase
    opxy::i32 lfo_last;  // the LFO's value at the end of the last block, Q15
    opxy::u32 seed;      // the white-noise generator
    opxy::i32 low;       // Tone's filter state (the high-pass keeps its low part), Q15
    opxy::i32 last;      // Drive's DC blocker: previous input
    opxy::i32 held;      // Drive's DC blocker: previous output, Q27 (12 fraction bits)
    opxy::i32 lp[4];     // Filter's four low-pass states, Q27 (the sub << 12)
};
// State shared by every voice; empty when voices share nothing.
struct Shared {};
}
