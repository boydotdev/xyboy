#pragma once
#include <opxy/draw.hpp>
namespace lab808 {
// Four age bands of one tracer, closed 64-point ribbons; one leading dot.
// Grid is static artwork. No idle waveform or other background illustration.
using Frame = opxy::draw::Frame<4, 64, 5, 0, 5>;
struct DisplayState {
    opxy::u32 serial, track, initialized, key;
    opxy::i32 age, release; // Q10 seconds; release = -1 while gated
    opxy::u32 pitch;
    opxy::draw::NoteTracker notes;
};
}
