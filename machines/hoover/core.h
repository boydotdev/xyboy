#pragma once
#include <opxy/audio.hpp>
#include <opxy/haas.hpp>
#include "dirt.h"

namespace hoover {
// The ensemble's delay line: 1024 samples (23 ms) holds the deepest, slowest
// "seasick" sweep with room for its centre delay.
const unsigned kDelay = 1024, kDelayMask = kDelay - 1;
// Four stacked layers: the note, a sub octave, an octave up and a fifth.
const unsigned kLayers = 4;

struct Voice {
    opxy::u32 phase[kLayers];  // each layer's saw phase, 2^32 per cycle
    opxy::u32 width;           // the PWM offset of each layer's second saw, 2^32 per cycle
    opxy::u32 pwm;             // the PWM sweep's own phase
    opxy::u32 chorus;          // the ensemble sweep's phase
    opxy::i32 dive;            // the note's remaining swoop, semitones Q16 (+ above, - below)
    opxy::i32 land;            // where the swoop aims, just past the note, semitones Q16
    opxy::i32 wet;             // the ensemble's darkening filter, Q15 state
    opxy::u32 write;           // next delay-line position
    dirt::State dirt;          // Noise and Drive (Squash gave its slot to Haas, #2757)
    opxy::u16 fresh;           // 1 from start until the first block sets the swoop
    // The mono stack, Q15 at half scale; the last entry repeats the first, so
    // a tap's two neighbours are adjacent even across the wrap. (fresh is
    // 16-bit to make room: the voice keeps its declared size.)
    opxy::i16 line[kDelay + 1];
    opxy::haas::Voice haas;    // Haas (M3's alternate): the SDK's stereo stage
};
// State shared by every voice; empty when voices share nothing.
struct Shared {};
}
