#pragma once
#include <opxy/types.hpp>
#include <opxy/dsp.hpp>

// Wavestack's filter LFO: the four alternates (press an encoder) drive a
// per-voice low-pass that an LFO sweeps.
//
// - Mode: off, loop or once. Off (or Depth at its centre) bypasses the filter
//   entirely, so the voice is bit-identical to Wavestack without it.
// - Rate: 0.05 Hz to 20 Hz, exponential. In once mode it sets how long the
//   single sweep takes (half a cycle: 10 s down to 25 ms).
// - Depth: bipolar. Right of centre the LFO closes the filter from open (a
//   pluck in once mode); left of centre it starts closed and opens it (a swell).
//   Full travel spans the whole range, 14.5 kHz down to 40 Hz.
// - Start: where each note starts the LFO. Loop mode restarts from here on
//   every note (key sync); once mode skips this far into its sweep.
//
// The filter is a two-pole state-variable low-pass (topology-preserving
// transform, stable at every cutoff) with a gentle peak (Q about 1.25),
// recomputed every 16 samples.
namespace wavestack {
namespace lfo {
using opxy::i32;
using opxy::u32;

enum Mode : u32 { off = 0, loop = 1, once = 2, kModes = 3 };

// The LFO alternate is nine choices: each of Build 2's three modes split into
// exact thirds (floor(9k / 2^16) / 3 == floor(3k / 2^16) for every k), so the
// filter mode never changes for a saved value. In each third the sub is none,
// fixed or following the LFO; the third holding the default and every factory
// preset (0.0, 0.5, 0.9 and full right) keeps no sub.
//   off  sub  sub2 | loop+ loop pump | once+ env  once
enum Sub : u32 { no_sub = 0, sub_fixed = 1, sub_deep = 2, sub_follow = 3 };
const unsigned kChoices = 9;
const u32 kSubOf[kChoices] = {no_sub,    sub_fixed, sub_deep, sub_fixed, no_sub,
                              sub_follow, sub_fixed, sub_follow, no_sub};

// Rate: LFO phase advance per 16-sample step, 2^32 per cycle, for 0.05 Hz to
// 20 Hz (0.05 x 400^r), 17 points.
const u32 kStep[17] = {77913,   113303,  164767,  239606,  348439,   506705,   736858,   1071550, 1558265,
                       2266053, 3295329, 4792118, 6968772, 10134096, 14737159, 21431003, 31165296};
// Cutoff: tan(pi fc / fs), Q16, at 40 Hz x 2^(o/2) for o = 0..17 (40 Hz to 14.5 kHz).
const unsigned kCutoffs = 18;
const u32 kTan[kCutoffs] = {187,  264,  373,  528,   747,   1056,  1494,  2114,  2990,
                            4231, 5992, 8498, 12086, 17287, 25023, 37160, 58588, 109539};
const u32 kDamping = 52429;  // k = 1/Q = 0.8, Q16

struct State {
    u32 phase;   // the LFO's phase, 2^32 per cycle (once: 2^31 is the sweep's end)
    i32 band;    // the filter's two integrator states, Q14 signal
    i32 low;
    u32 active;  // 1 while the filter is in the path
    u32 wraps;   // the first copy's completed cycles: the sub's phase above its top bit
    u32 level;   // the sub's follow level last step, Q15 (~0 at a note's start)
};

inline u32 knob(i32 control) { return control < 0 ? 0u : static_cast<u32>(control) >> 15; }
inline u32 mode_of(i32 control) {
    const u32 i = (knob(control) * kModes) >> 16;
    return i < kModes ? i : kModes - 1;
}
// The nine-way choice, 0..8; choice / 3 == mode_of.
inline u32 choice_of(i32 control) {
    const u32 i = (knob(control) * kChoices) >> 16;
    return i < kChoices ? i : kChoices - 1;
}
inline u32 sub_of(i32 control) { return kSubOf[choice_of(control)]; }
// A following sub's level, Q15, for how open the filter is (0..65535): open
// squared, so a full sweep fades it like an envelope rather than a ramp.
// The sub's levels, of the table path's full scale (Q15): with a sub on, the
// table path is lowered to kSubTable and the sub peaks at kSubPeak.
const i32 kSubTable = 26214, kSubPeak = 13107;  // 0.8 and 0.4
inline u32 sub_level(u32 open) {
    const u32 o = open >> 1;
    return o * o >> 15;
}
// Depth, -65536..65536, with a small dead zone round the centre.
inline i32 depth_of(i32 control) {
    const i32 d = (static_cast<i32>(knob(control)) - 32768) * 2;
    return d > -1311 && d < 1311 ? 0 : d;
}
// A rising 17-point table at `at` (Q16 of the way along), interpolated. Unsigned:
// Build 2 multiplied in signed 32 bits, which overflowed on kStep's last segment
// (Rate above 99.1 % fell back to about 9 Hz instead of reaching 20 Hz).
inline u32 along(const u32 (&table)[17], u32 at) {
    const u32 i = at >> 12, part = at & 4095;
    if (i >= 16) return table[16];
    const u32 a = table[i], b = table[i + 1];
    return a + (((b - a) >> 4) * part >> 8);
}

// The LFO's phase at a note's start: Start of a cycle (loop), or that share
// of the sweep (once, whose sweep ends at 2^31).
inline u32 start_phase(u32 mode, i32 start_control) {
    const u32 at = knob(start_control);
    return mode == once ? at << 15 : at << 16;
}
inline void start(State& s, i32 mode_control, i32 start_control) {
    s.phase = start_phase(mode_of(mode_control), start_control);
    s.wraps = 0;
    s.level = ~0u;
}

// The LFO's value now, 0..65535: a triangle when looping, a ramp that stops at
// its end when once.
inline u32 shape(u32 mode, u32 phase) {
    if (mode == once) return phase >= 0x80000000u ? 65535u : phase >> 15;
    const u32 folded = phase & 0x80000000u ? ~phase : phase;
    return folded >> 15;
}

// How far closed the filter is, 0..65535, for the LFO's value m (shape) and
// Depth (depth_of, nonzero): right of centre m closes it from open, left of
// centre it starts closed and m opens it.
inline u32 closed_of(u32 m, i32 depth) {
    const u32 amount = static_cast<u32>(depth < 0 ? -depth : depth);  // 0..65536
    const u32 closed = ((depth > 0 ? m : 65535u - m) >> 1) * (amount >> 1) >> 14;
    return closed > 65535u ? 65535u : closed;
}
// One 16-sample step of the phase: wrapping (loop) or stopping at the sweep's end (once).
inline u32 advance(u32 mode, u32 phase, u32 step) {
    if (mode == once) return phase + step >= 0x80000000u || phase >= 0x80000000u ? 0x80000000u : phase + step;
    return phase + step;
}
// Rate as the phase advance per 16-sample step.
inline u32 step_of(i32 rate_control) { return along(kStep, knob(rate_control)); }
// The cutoff as a position along kTan, Q16 (0 = 40 Hz, (kCutoffs - 1) << 16 = 14.5 kHz):
// the table holds one cutoff every half octave from 40 Hz.
const u32 kLowestCutoffHz = 40;
inline u32 cutoff_at(u32 closed) { return (kCutoffs - 1) * (65535u - closed); }

// The low-pass at a cutoff `where` along kTan (Q16), and one sample through it:
// Q14 signal, its two integrator states band and low. Shared with the screen,
// which runs the same filter over the cycle it draws.
struct Coefficients { i32 a1, a2, a3; };
inline Coefficients coefficients(u32 where) {
    const u32 i = where >> 16, part = (where & 0xffffu) >> 4;
    const u32 g = i + 1 < kCutoffs ? kTan[i] + (((kTan[i + 1] - kTan[i]) * part) >> 12) : kTan[kCutoffs - 1];
    const u32 den = 65536u + ((g >> 4) * ((g + kDamping) >> 4) >> 8);  // 1 + g(g + k), Q16
    Coefficients c;
    c.a1 = static_cast<i32>((1u << 30) / den);                 // Q14
    c.a2 = static_cast<i32>(g * static_cast<u32>(c.a1) >> 16);  // Q14
    c.a3 = static_cast<i32>(g * static_cast<u32>(c.a2) >> 16);  // Q14
    return c;
}
inline i32 tick(const Coefficients& c, i32& band, i32& low, i32 x) {
    const i32 v3 = x - low;
    const i32 v1 = (opxy::dsp::mul32(c.a1, band) + opxy::dsp::mul32(c.a2, v3)) >> 14;
    const i32 v2 = low + ((opxy::dsp::mul32(c.a2, band) + opxy::dsp::mul32(c.a3, v3)) >> 14);
    band = 2 * v1 - band;
    low = 2 * v2 - low;
    return v2;
}

// The filter's plan for one block when the mode and depth call for it: the
// coefficients for each of its 16-sample steps (the cutoff is recomputed every
// 16 samples), and in `open`, when given, how open the filter is at each,
// 0..65535 (65535 fully open): the value a following sub's level tracks.
// False when the filter is bypassed. The voice runs the ticks itself, fused with
// the stages around the filter.
inline bool plan(State& s, unsigned steps, i32 mode_control, i32 rate_control, i32 depth_control, Coefficients* c,
                 u32* open = nullptr) {
    const u32 mode = mode_of(mode_control);
    const i32 depth = depth_of(depth_control);
    if (mode == off || !depth) {
        s.active = 0;
        return false;
    }
    if (!s.active) s.band = s.low = 0;
    s.active = 1;
    const u32 step = step_of(rate_control);
    for (unsigned j = 0; j < steps; ++j) {
        const u32 m = shape(mode, s.phase);
        s.phase = advance(mode, s.phase, step);
        // How far closed, 0..65535, then the cutoff along the table from the top.
        const u32 closed = closed_of(m, depth);
        if (open) open[j] = 65535u - closed;
        c[j] = coefficients(cutoff_at(closed));
    }
    return true;
}
}
}
