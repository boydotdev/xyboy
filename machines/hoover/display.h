#pragma once
#include <opxy/draw.hpp>
#include "dirtview.h"
#include "wall.h"
namespace hoover {
const opxy::u32 kNote=128, kStart=129;
using Frame=opxy::draw::Frame<0,0,130,0,9>;
struct Spectrum { opxy::i32 h[32]; };
struct DisplayState {
    Spectrum spectrum;
    opxy::u32 half;
    opxy::u8 history[8][16], current[16];
    opxy::u32 age,newest,pwm,chorus;
    opxy::i32 dive,land,blocks,since;
    opxy::u32 serial,track,initialized,note;
    dirtview::State dirt;
};
}
