#pragma once
#include <opxy/draw.hpp>

namespace rupture {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
// Paths 0..2: the trace, oldest third to newest (31 samples each, drawn as flat
// ribbons); path 3: the pen arm. Node 4 is the arm's pivot, 5 the nib, 6..12 the
// paper's horizontal rules (6 is the centre line) and 13..20 its scrolling time lines.
using Frame = opxy::draw::Frame<4, 64, 21, 0, 8>;
// Committed samples on the paper; the live sample at the nib is the 91st.
const unsigned kSamples = 90;
struct DisplayState {
    opxy::u32 time;          // the gesture's time since the last note, Q16 of Strike
    opxy::u32 serial;        // the last note start seen
    opxy::u32 track;
    opxy::u32 initialized;   // nonzero after the first frame
    opxy::u32 key;           // the outlines' geometry key
    opxy::u8 which;          // last gesture strike (0..3), or 255: none yet
    opxy::u8 tail;           // the release tail still sounding, Q10 seconds (0..205)
    opxy::u16 energy;        // strike energy, Q15 (0..32768)
    opxy::u32 headers;       // all four caption identities, including units/enums
    opxy::u32 comb;          // cached g (low 15 bits) and its ring decay tau (Q10 s) above
    opxy::i32 ring;          // the comb's ringing tail, Q10 px
    opxy::u32 phase;         // its phase, Q10 tenths of a degree
    opxy::i32 swell;         // the sub's slow swell of the baseline, Q10 px
    opxy::u32 drift;         // its phase, Q10 tenths of a degree
    opxy::i32 scroll;        // paper travelled into the current 4 px sample, Q10 px
    opxy::u32 seed;          // the burst's grain counter
    opxy::i16 grain;         // the burst's current grain, Q15
    opxy::u8 hold;           // samples left on this grain
    opxy::u8 head;           // the oldest committed sample in history
    opxy::u16 glow;          // the ink's heat after a strike, Q15
    opxy::u8 tick;           // samples since the last time line, 0..11
    opxy::u8 pad;
    opxy::i16 history[kSamples];  // committed samples, Q4 px above the centre line
    opxy::draw::NoteTracker notes;
};
}
