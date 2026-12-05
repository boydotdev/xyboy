#pragma once
#include <opxy/sample_display.hpp>
namespace spectral {
using Frame = opxy::draw::Frame<2, 64, 54, 4, 4>;
struct DisplayState {
    opxy::u32 serial, key;
    opxy::i32 glow, speed;  // the note spring: position (Q15, 1.0 = held) and its per-4-ms step
    opxy::i32 spare[4];  // the declared display resource stays 32 bytes (definition.json)
};
static_assert(sizeof(DisplayState) == 32, "display resource size");
} // namespace spectral
