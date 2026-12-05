#pragma once
#include <opxy/draw.hpp>

// The 3D table's frame and state (shared with Wavefile; keep the copies identical).
namespace wavestack {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
// Paths: 0 the cycle you hear (out along it, back along the unison copies' sum), 1..3
// the table's slices in depth (front, middle, back; each snakes through up to four).
// Nodes 4..179: the table's frames as a strip of dots, which become the LFO lane while
// a filter-LFO alternate is shown; 180..199: the sub's beads along the floor; then the
// lid (200), the strip's cursor (201), the lane's playhead (202), its note tick (203)
// and its open and closed rails (204, 205).
// Texts: the table's name, its warp mode, the filter LFO and the sub.
using Frame = opxy::draw::Frame<4, 64, 206, 4, 13>;
struct DisplayState {
    // Reuse the former, unused NoteTracker's four words for settled slice geometry.
    // Notes are driven by serial/held_notes below; the observer's result was unused.
    opxy::u32 slice_table, slice_mode;
    opxy::i32 slice_amount;
    opxy::u32 slices_valid;
    opxy::u32 serial;      // the last note start seen
    opxy::u32 track;
    opxy::u32 initialized;
    opxy::u32 table;       // the table index last drawn
    opxy::u32 lfo;         // the filter LFO's phase, stepped as the voice steps it
    opxy::u32 lfo_steps;   // Q10 16-sample steps not yet taken
    opxy::u32 lfo_time;    // Q10 seconds since the LFO last started
    opxy::i32 since_note;  // Q10 seconds since the last note start
    opxy::i32 since_table; // Q10 seconds since the table changed
    opxy::i32 fill;        // the playing slice's lift, Q12 (4096 = a held note's)
    opxy::i32 fill_speed;  // its speed, Q12 per second
    opxy::i32 drift[3];    // each unison copy's phase against the first, Q16 cycles
    opxy::i32 lane;        // Q10: 0 the table strip, 1024 the LFO lane
};
}
