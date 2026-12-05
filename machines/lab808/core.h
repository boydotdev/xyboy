#pragma once
#include <opxy/audio.hpp>
#include <opxy/haas.hpp>
namespace lab808 {
struct Voice {
    // phase: the sine's (and the ring pulse's) phase. sweep: the pitch drop,
    // depth/4 x its decay, Q31. body: the boom's envelope, Q31.
    opxy::u32 phase, click; opxy::i32 sweep, body, attack, dc;
    // Last block's Ring weights (Q15) and Clip gain/trim, ramped per sample
    // into this block's (no zipper). first: the block after start() takes its
    // own values and sets the punch.
    opxy::i32 dry, wet, gain, trim; opxy::u32 first;
    // The last output sample, and on a retrigger the level the old note was
    // cut at, faded out under the restart (0 = nothing to fade).
    opxy::i32 last, fade;
    // Haas (#2757, Ring's alternate): the SDK's stereo stage (opxy/haas.hpp).
    opxy::haas::Voice haas;
};
struct Shared {};
}
