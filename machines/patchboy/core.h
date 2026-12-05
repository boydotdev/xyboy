#pragma once
#include <opxy/audio.hpp>
#include "router.h"

// Patchboy plays other tracks: on the device its track's notes go to the
// router (router.cpp) and this voice never starts. Where a note does reach it,
// as in the browser preview and the sound checks, it auditions the key's
// chord as the router would place it, on soft triangles.
namespace patchboy {
struct Voice {
    u32 phase[kNotes];      // each note's phase, 2^32 per cycle
    u32 increment[kNotes];  // each note's phase step, from the stock tuning table
    u32 wait[kNotes];       // samples until each note starts (Strum)
    u32 level[kNotes];      // each note's fade-in, 0..4096
    u32 count;              // notes in the chord; 0 until the first block
    u32 started;
};
// The audition's own leading state, never the router's.
struct Shared {
    TrackState leading;
};
}
