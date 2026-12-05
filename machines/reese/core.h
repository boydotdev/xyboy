#pragma once
#include <opxy/audio.hpp>
#include <opxy/haas.hpp>
#include "dirt.h"

namespace reese {
// The stack's saws, in this order: the beating pair (0 sharp, 1 flat), the
// centre, the outer pair (3 sharp, 4 flat) and the saw an octave down.
const unsigned kSaws = 6;

struct Voice {
    opxy::u32 phase[kSaws];  // each saw's phase, 2^32 per cycle
    opxy::u32 sub;           // the sine sub's phase, locked to the centre an octave down
    opxy::u32 seed;          // Drift's random walk
    opxy::i32 wander;        // Drift's current wander, -1..1 Q15
    opxy::i32 aim;           // where the wander is heading, -1..1 Q15
    opxy::u32 count;         // blocks until the wander picks a new aim
    dirt::State dirt;        // Noise and Drive (Squash gave its slot to Haas, #2757)
    opxy::haas::Voice haas;  // Haas (M3's alternate): the SDK's stereo stage
};
// State shared by every voice; empty when voices share nothing.
struct Shared {};
}
