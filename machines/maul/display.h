#pragma once
#include <opxy/draw.hpp>

namespace maul {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
// Paths: the truss's left and right halves (0, 1), the sub's floor slab (2)
// and the chew strip, Shape's contour over Motion's length (3). Node 4 is the
// strip's playhead; 5..24 the band's lit outer half-ellipses and 25..44 its
// inner ones (20 aspects each); 45..56 dark pixel flecks, 57..68 light
// flecks; 69..70 the eyes and 71..72 their lids (left, right).
// Artwork: tools/maul/panel.py writes panel.svg.fragment.
using Frame = opxy::draw::Frame<4, 64, 73, 0, 16>;
struct DisplayState {
    opxy::u32 time;          // the contour's time since the last note, Q16 of Motion
    opxy::u32 serial;        // the last note start seen
    opxy::u32 track;
    opxy::u8 initialized;
    opxy::u8 tail;           // release tail, 0..205 Q10 seconds
    opxy::i16 blink;         // silence since blink, 0..3440 Q10 seconds
    opxy::u32 key;           // the outlines' geometry key
    opxy::i16 open;          // how far the mouth is open, 0..32767 Q15
    opxy::u16 breath;        // unused (was the idle breath's phase); kept for the state layout
    opxy::i32 drop, speed;   // the impact's jolt: offset (Q10 px) and velocity (Q10 px/s)
    opxy::u32 cache;         // strip Motion/Shape and the rings' last active aspects
    opxy::u32 captions;      // exact quantized header values and their shown units
    opxy::u32 rig[2];        // exact truss geometry key while pixel fry is below 128
    opxy::draw::NoteTracker notes;
};
static_assert(sizeof(DisplayState) == 64, "Maul display state budget");
}
