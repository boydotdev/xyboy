#pragma once
#include <opxy/audio.hpp>
#include "bank.h"
#include "lfo.h"

namespace wavestack {
// Unison: up to four copies of the oscillator, the first in tune.
const unsigned kCopies = 4;
struct Copy {
    u32 phase;
};
// The longest frame the oscillator reads: 1024 samples (511 harmonics, enough
// below 27 Hz). A 2048-sample table plays its second level down there.
const unsigned kMixLength = 1024;
struct Voice {
    Copy copies[kCopies];
    u32 seed;      // unison start phases
    // The frame the copies read this block: the two frames at Position, crossfaded,
    // at one mip level, plus a copy of its first sample so reads never wrap.
    // Kept while table, level, frames and crossfade hold still.
    u32 mixed_frames;   // table index << 16 | first frame; ~0 when nothing is mixed
    u32 mixed_shape;    // level << 16 | crossfade (Q15)
    lfo::State lfo;     // the filter LFO (alternates 5-8)
    i16 mixed[kMixLength + 2];
    // A table change morphs: `from` holds the frame playing when the table changed,
    // and for `morph` more blocks the mixed frame blends from it to the new table's.
    i32 dc;             // the copies' running mean, x 64 (remove_dc)
    u32 fade;           // 1: the next block fades in (a new or stolen voice's first)
    u32 morph;
    u32 mixed_length;   // samples in `mixed` (without its guard)
    i16 from[kMixLength + 2];
};
struct Shared {};
}
