#pragma once
#include <opxy/effect.hpp>
namespace compactor {
struct State {
    opxy::u32 write, written, hold[2];
    opxy::i32 gain[2];
    opxy::u32 mode;
    opxy::u32 release;   // Release's knob value + 1 when recovery was computed, 0 = not yet
    opxy::i32 recovery;
};
void initialize(State&);
void process(State&, opxy::Buffer, const opxy::Sidechain&, opxy::Channel, opxy::Channel, opxy::Parameters);
}
