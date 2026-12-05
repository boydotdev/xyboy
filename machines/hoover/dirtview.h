#pragma once
#include <opxy/draw.hpp>
#include "dirt.h"

// The dirt stage on screen, the one look Hoover and Reese share: copy this
// file and dirt.h verbatim. It draws round a round hero (centre, outer radius)
// from the dirt stage's own numbers in dirt.h:
//
// - Noise: air drawn in. Streaks fly inward from beyond the hero and vanish
//   into its edge, more of them and longer as Noise rises (its level is linear
//   in dB), faster and longer while a note sounds (the hiss breathes with the
//   voice's loudness), a slow trickle at rest (its 0.2 floor).
// - Squash: four clamp jaws round the hero's edge. Its threshold sets how
//   close they rest; on a note they bite in by the gain the compressor takes
//   off a loud voice (spring, a little overshoot) and let go on release. The
//   hero squeezes its own outline by squeeze().
// - Drive: heat. An orange core grows in the hero's centre with the knob and
//   swells while a note sounds; the hero draws its outline through heated(),
//   the voice's own asymmetric clipper, so its edges square off.
//
// Orange means heat and nothing else. Display code only; 32-bit arithmetic.
namespace dirtview {
// The two types a machine holds (identical in every copy); the code below has
// internal linkage, so each machine links its own.
struct Layout {
    opxy::u32 first_node;
    opxy::u32 air, air_dim, jaw, heat;  // palette entries
    opxy::i32 x, y;                     // the hero's centre, Q10 pixels
    opxy::i32 radius;                   // its outer edge, pixels
};
struct State {
    opxy::u32 flow;   // the streaks' travel inward, 2^32 per pass
    opxy::i32 loud;   // how hard the voice sounds (notes held), Q12, eased
    opxy::i32 bite;   // the jaws' bite, Q8 pixels
    opxy::i32 speed;  // ... and its speed, Q8 pixels a second
    opxy::i32 carry;  // time not yet spent on spring steps, Q10 seconds
};
namespace {
using opxy::i32;
using opxy::u32;

const u32 kStreaks = 20, kJaws = 4;
// Nodes from Layout::first_node: kStreaks streaks, kJaws jaws, the core.
const u32 kNodes = kStreaks + kJaws + 1;
// Artwork: a streak is a dash 12 px long through its origin along +x; a jaw is
// an arc of radius kJawArc px round its origin, either side of +x; the core is
// a filled circle of radius kCoreRadius px.
const i32 kJawArc = 64, kCoreRadius = 11;

inline void reset(State& s) {
    s.flow = 0;
    s.loud = s.bite = s.speed = s.carry = 0;
}

// sin of a turn (2^32 per turn), Q14, from a quarter wave of 64 steps.
const i32 kQuarter[66] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981,
    4370, 4756, 5139, 5520, 5897, 6270, 6639, 7005, 7366, 7723, 8076,
    8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702, 11003, 11297, 11585,
    11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256,
    14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893,
    15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384, 16384};
inline i32 sin14(u32 turn) {
    u32 x = turn & 0x3fffffffu;
    if (turn & 0x40000000u) x = 0x40000000u - x;
    const u32 i = x >> 24, part = (x >> 8) & 65535;
    const i32 v = kQuarter[i] + ((kQuarter[i + 1] - kQuarter[i]) * static_cast<i32>(part) >> 16);
    return turn & 0x80000000u ? -v : v;
}
inline i32 cos14(u32 turn) { return sin14(turn + 0x40000000u); }
inline opxy::draw::Turn facing(u32 turn) {
    const opxy::draw::Turn t = {cos14(turn) >> 4, sin14(turn) >> 4};
    return t;
}

// The gain Squash takes off a loud voice (0.75 of the stage's scale), Q12,
// worked out exactly as dirt::process does once a block.
inline i32 reduction(u32 squash) {
    if (!squash) return 4096;
    const i32 threshold = dirt::squash_threshold(squash), slope = dirt::along(dirt::kSquashSlope, squash);
    const i32 loud = 24576;
    return ((threshold + ((loud - threshold) * slope >> 12)) << 12) / loud;
}
// How far the jaws bite on a note, Q8 pixels: about 18 at full Squash.
inline i32 bite_depth(u32 squash) { return (4096 - reduction(squash)) * 24 >> 4; }

// Advances the stage's motion by elapsed (Q10 seconds); held: notes sound.
inline void update(State& s, u32 squash, bool held, i32 elapsed, bool reduced) {
    const i32 target = held ? 4096 : 0;
    const i32 bite = held && squash ? bite_depth(squash) : 0;
    if (reduced) {
        s.loud = target;
        s.bite = bite;
        s.speed = 0;
        return;
    }
    // Loudness eases in over about 60 ms and out over about 250 ms (the voice's release tail).
    s.loud += (target - s.loud) * opxy::draw::clamp(elapsed, 0, held ? 60 : 256) >> (held ? 6 : 8);
    // The air: a pass in 1.4 s at rest, 0.5 s while a note sounds.
    s.flow += static_cast<u32>(2995931 + s.loud * 1317) * static_cast<u32>(elapsed);
    // The jaws: a spring (6 Hz, damping 0.45), stepped every 2/1024 s.
    s.carry += elapsed;
    while (s.carry >= 2) {
        s.carry -= 2;
        s.speed += -((s.bite - bite) * 11368 >> 12) - (s.speed * 271 >> 12);
        s.bite += s.speed >> 9;
    }
}

// The factor the hero multiplies its outline's depth by while the jaws bite, Q12.
inline i32 squeeze(const State& s) { return 4096 - (opxy::draw::clamp(s.bite, 0, 32 << 8) * 91 >> 8); }

// Drive's clipper as the voice runs it, for drawing an outline through.
struct Heat {
    i32 push, bias, mix, rest, match;
};
// peak: the hero's largest sample, Q15 at the voice's level.
inline Heat heat(u32 drive, i32 peak) {
    Heat h;
    h.push = dirt::drive_push(drive);
    h.bias = dirt::drive_bias(drive);
    h.mix = drive ? dirt::drive_mix(drive) : 0;
    h.rest = dirt::soft(h.bias);
    // The level match, as the voice measures it (mean size in, mean size
    // out), over one ramp of a saw from -peak to +peak.
    u32 in = 0, out = 0;
    h.match = 4096;
    for (i32 k = -7; k <= 8; ++k) {
        const i32 x = peak * k >> 3;
        in += static_cast<u32>(x < 0 ? -x : x);
        const i32 y = dirt::soft(dirt::clip((x * h.push >> 8) + h.bias, -65536, 65536)) - h.rest;
        out += static_cast<u32>(y < 0 ? -y : y);
    }
    if (out > 64) h.match = static_cast<i32>((in << 6) / (out >> 6));
    return h;
}
inline i32 heated(const Heat& h, i32 x) {
    if (!h.mix) return x;
    const i32 y = (dirt::soft(dirt::clip((x * h.push >> 8) + h.bias, -65536, 65536)) - h.rest) * h.match >> 12;
    return x + ((y - x) * h.mix >> 12);
}

// The nodes. noise, squash and drive are 0..65535 knob positions.
template <class F>
void draw(F& frame, const State& s, const Layout& at, u32 noise, u32 squash, u32 drive, bool reduced) {
    using namespace opxy::draw;
    // Noise: n streaks on lanes a golden angle apart, each at its own point of
    // the pass inward from 50 px beyond the edge to 4 px beyond it, spiralling
    // a little as they go. They grow from nothing and shrink into the edge.
    const u32 shown = noise ? 4 + (noise * (kStreaks - 4) >> 16) : 0;
    const i32 far = at.radius + 56, near = at.radius + 4;
    const i32 length = 1024 + static_cast<i32>(noise >> 7) + (s.loud >> 3);  // Q10 scale at mid-pass
    for (u32 k = 0; k < kStreaks; ++k) {
        const u32 node = at.first_node + k;
        if (k >= shown) {
            hide(frame, node);
            continue;
        }
        const u32 pass = (reduced ? 0u : s.flow) + k * 0xb504f333u;  // staggered apart from the lanes
        const i32 p = static_cast<i32>(pass >> 20);  // 0..4095 of the way in
        const i32 envelope = p * (4096 - p) >> 10;  // 0..4096, 4096 half way
        const i32 size = length * envelope >> 12;
        if (size < 256) {
            hide(frame, node);
            continue;
        }
        const i32 r = far - ((far - near) * p >> 12);
        const u32 lane = k * 0x61c88647u + static_cast<u32>(p) * 0x15555u;  // a golden angle apart, turning 30 degrees inward
        const i32 c = cos14(lane), sn = sin14(lane);
        // Streaks beyond the screen's margin wait at its edge, out of view.
        place(frame, node, clamp(at.x + (r * c >> 4), node_left * unit, node_right * unit),
              clamp(at.y + (r * sn >> 4), node_top * unit, node_bottom * unit), size, (k * 5) % 8 < 1 + (noise >> 14) ? at.air : at.air_dim,
              stroke);
        turn(frame, node, facing(lane));
    }

    // Squash: four jaws on the diagonals, resting from 30 px beyond the edge
    // (a whisper of Squash) to 8 px (full), biting in on notes.
    for (u32 j = 0; j < kJaws; ++j) {
        const u32 node = at.first_node + kStreaks + j;
        if (!squash) {
            hide(frame, node);
            continue;
        }
        const i32 rest = (at.radius + 30) * unit - static_cast<i32>(squash * 22u >> 6);  // Q10 pixels
        const i32 r = clamp(rest - s.bite * 4, (at.radius - 24) * unit, 2 * kJawArc * unit);
        place(frame, node, at.x, at.y, r / kJawArc, at.jaw, stroke);
        turn(frame, node, facing(0x20000000u + j * 0x40000000u));
    }

    // Drive: the core, 2.5 px at a touch to 19 px at full, swelling 12 % with the voice.
    const u32 core = at.first_node + kStreaks + kJaws;
    if (!drive) {
        hide(frame, core);
    } else {
        const i32 size = 256 + static_cast<i32>(drive * 1536u >> 16);
        place(frame, core, at.x, at.y, size + (size * s.loud >> 15), at.heat, fill_and_stroke);
    }
}
}  // namespace
}  // namespace dirtview
