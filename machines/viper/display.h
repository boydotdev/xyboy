#pragma once
#include <opxy/draw.hpp>

namespace viper {
// No mutable paths: 93 fixed shards and facets that the frame moves, scales, turns and repaints; 16 palette entries (four greys × four weights).
using Frame = opxy::draw::Frame<0, 0, 93, 0, 16>;
struct DisplayState {
    opxy::u32 serial, track, initialized;
    opxy::u32 seed;    // the noise's sparkle
    opxy::u32 scroll;  // the wave's phase at the tail; it travels towards the head
    opxy::u32 lfo;     // the screen's copy of the LFO
    opxy::i32 age;     // ms since the last note start (held at 4 s)
    opxy::i32 clock;   // ms, free-running (the sparkle's 30 Hz tick)
    opxy::i32 energy;  // Q15 note activity: rises on a hold, falls through the release
};
}
