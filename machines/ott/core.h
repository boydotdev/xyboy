#pragma once
#include <opxy/effect.hpp>
#include "dynamics.h"
namespace ott {
// time/attack/release: Time's coefficients, kept until Time moves (their two
// divides are the only ones in the block path).
struct State { ott_dsp::State dsp; opxy::i32 time, attack, release; };
void initialize(State&);
void process(State&, opxy::Channel, opxy::Channel, opxy::Parameters);
}
