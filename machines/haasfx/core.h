#pragma once
#include <opxy/effect.hpp>
#include <opxy/haas.hpp>
namespace haasfx {
// The SDK's Haas stage on the send buffers (opxy/haas.hpp): the offset last
// block ended on and the last 32 samples of each channel.
struct State { opxy::haas::Send send; };
void initialize(State&);
void process(State&, opxy::Channel, opxy::Channel, opxy::Parameters);
}
