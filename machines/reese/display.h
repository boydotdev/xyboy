#pragma once
#include <opxy/draw.hpp>
#include "dirtview.h"

namespace reese {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
// Paths 0..3 are the ribbons, each a closed loop of 64 points: out along one
// saw (32 columns) and back along its partner. 0: the beating pair (sharp
// out, flat back); 1: the centre saw out, the octave-down saw back; 2: the
// outer pair (sharp out, flat back); 3: the sum after Grit and the dirt stage
// (Drive weighs it down and shakes it, Noise fizzes its edges).
// Nodes 4..35: the sub's dots; 36..37: the squash clamps (above, below).
const opxy::u32 kPair = 0, kCentreLoop = 1, kOuterLoop = 2, kSum = 3;
const opxy::u32 kSub = 4, kSubDots = 32, kClamps = 36, kNodes = 38;
using Frame = opxy::draw::Frame<4, 64, kNodes, 0, 13>;
struct DisplayState {
    opxy::u32 pitch;        // Highest held gate; retained through release, reset per track
    opxy::u32 beat;         // the pair's slip since the note began, 2^32 per beat
    opxy::i32 snap;         // the slip still to settle after a note's reset, Q16 of a beat
    opxy::i32 snap_speed;   // ... and its speed
    opxy::i32 pop;          // the ribbons' swell on a note, Q16 of their size
    opxy::i32 pop_speed;    // ... and its speed
    opxy::i32 steps;        // time not yet spent on spring steps, Q10 seconds
    opxy::i32 blocks;       // time not yet spent on whole audio blocks, microseconds
    opxy::u32 seed;         // Drift's random walk, as the voice runs it
    opxy::i32 wander;
    opxy::i32 aim;
    opxy::u32 count;
    opxy::i32 since;        // Q10 seconds since the last note start (held at 8 s)
    opxy::u32 serial;       // the last note start seen
    opxy::u32 track;
    opxy::u32 initialized;
    opxy::u32 key;          // the ribbons' geometry key
    opxy::u32 flow;         // the shared carrier's drawn scroll, 2^32 per window (two centre cycles)
    opxy::i32 body;         // how hard the voice sounds, Q12: up in two frames on a note, down over its release
    opxy::i32 kick;         // Drive's jolt on a note, Q12, decaying
    opxy::u32 roll;         // Drive's tremble: which random pose the sum is shaking towards
    opxy::i32 roll_time;    // ... and how far it has got there, Q10
    opxy::u32 grain;        // Noise's static: the seed of the static now on screen
    opxy::i32 grain_time;   // ... and how long it has shown, Q10 seconds (a fresh one every 31 ms)
    dirtview::State dirt;   // the dirt stage's motion (dirtview.h)
};
}
