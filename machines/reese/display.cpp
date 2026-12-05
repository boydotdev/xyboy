#include "display.h"
#include <opxy/haas.hpp>
#include "dirtview.h"
#include "shape.h"

// The Reese as its own oscillators: a few layered waveform ribbons, one lane per
// group of saws the voice runs (core.h, shape.h), stacked above the sum they make.
//
// The window is two cycles of the centre saw, like a scope triggered on it. Each
// ribbon is a closed loop out along one saw and back along its partner, drawn at
// the phase the voice gives that saw (its start spread plus its slip against the
// centre, kStart/kSlipQuarters), averaged over a column so a drop slides smoothly:
// - the beating pair (white): sharp out, flat back. They slide apart at the
//   pitch-tracked beat and line up again once a beat;
// - the centre saw with the octave-down saw: the centre never moves against the
//   window; the octave saw (one cycle across it) slips a quarter of its own back
//   per beat;
// - the outer pair: slides three times as far per beat as the pair.
// Each lane is revealed as Stack brings its saws in, drawn at that saw's own level
// (its amplitude and its shade fade in together; the stack's loudness hold shrinks
// the others as saws join), so Stack 0 / 50 / 100 % show 2 / 3 / 6 saws.
// Below them the sum: the same saws at the same phases, added with their gains and
// put through Grit's warp, drive and clipper, Squash's curve and Drive's clipper,
// scaled by the stack's share against the sub. It swells where the pair line up
// and halves to a saw an octave up where they cancel: the interference you hear
// as the beat. The sub (grey dots, joining after the dirt stage, clean) runs the
// whole width at half the centre's rate and never slides.
//
// The dirt stage works on the sum, so it draws on the sum line and nowhere else
// (the source ribbons stay the clean oscillators, the sub's dots stay still):
// - Drive weighs the line down (2 to 7 px, its hollow closing into a solid bar)
//   and makes it tremble like a struck string, pinned at the window's ends:
//   harder while a note sounds, with a jolt on each note, and swelling and
//   easing with the beat;
// - Noise fizzes the line's edges with static, a fresh frame of it about 32
//   times a second, breathing with the voice's loudness and the beat as the
//   hiss does;
// - Squash's clamps frame the line's outer edge and bite in on notes.
//
// Only the slip is the sound's: the shared carrier is drawn scrolling slowly (a
// window every four seconds) so the ribbons flow; at the note's real pitch it
// would be a blur. The slip follows the highest held note (its gate, not bend or
// glide), Beat's reference rate and Drift's walk, block by block as the voice
// runs it. Display code only: no audio state.
namespace reese {
namespace {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
using dirtview::sin14;

const i32 kX = 240;                 // the ribbons' centre, pixels; they span +/- 126 (scale 2)
const u32 kColumns = 32;            // columns per saw: out along one, back along the other
const i32 kSumY = 168;              // the sum's centre line, pixels
const i32 kSourcesY = 78;           // the source lanes' centre, pixels
const i32 kLane = 36;               // a full lane's height, pixels
const i32 kSource = 22;             // a saw's half height at the loudest it can sound (gain 1536), pixels
const i32 kSumHeight = 44;          // the sum's half height at full scale (32768), pixels
const u32 kStackSaws = 6;           // the stack's saws (core.h)
const i32 kBand = 1536;             // the sum's ribbon: its back edge 3 px below, Q10 path units
const u32 kKnots = 6;               // Drive's tremble: random bends across the window, pinned at its ends
// One column, 2^32 / 31 of the window: two centre cycles over 31 steps.
const u32 kColumnStep = 138547332u;
// The window's scroll: one window every four seconds, 2^32 / 4096 per Q10 second.
const u32 kFlowPerQ10 = 1048576u;
// Palette: pair, grey (sub), clamps, the four steps a fading source ribbon
// passes through, then the sum's ink at 2, 3, 4, 5, 6 and 7 px (Drive's weight).
const u32 kWhite = 0, kGrey = 1, kClamp = 2, kFade = 3, kSumInk = 7, kSumWeights = 6;
// The voice's level at the dirt stage (0.85 of its half scale), Q15.
const i32 kPeak = 27853;
// Note-off fallback when the host reports no note activity: a note "sounds"
// for this long after it starts, Q10 seconds.
const i32 kAssumedHold = 307;
// Each column's x, Q10 path units: -63 + 126 j / 31 (twice that on screen).
const i32 kColumnX[kColumns] = {-64512, -60350, -56188, -52026, -47864, -43702, -39540, -35378, -31216, -27054, -22892, -18730, -14568, -10406, -6244, -2082, 2081, 6243, 10405, 14567, 18729, 22891, 27053, 31215, 35377, 39539, 43701, 47863, 52025, 56187, 60349, 64512};
// A ribbon's ends close over five columns.
const i32 kTaper[kColumns] = {0, 1365, 2560, 3413, 3925, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 3925, 3413, 2560, 1365, 0};

// "60%": a control as whole percent.
void percent(char* out, i32 control) {
    const u32 p = ((position(control) * 100u) + 32768u) >> 16;
    char text[6];
    u32 n = 0;
    if (p >= 100) text[n++] = '1';
    if (p >= 10) text[n++] = static_cast<char>('0' + p / 10 % 10);
    text[n++] = static_cast<char>('0' + p % 10);
    text[n++] = '%';
    text[n] = 0;
    copy(out, header_capacity, text);
}
// Reference hertz at MIDI 36: "0.1hz" to "12hz" (the manual says it is the
// rate at C2, doubling per octave).
// The knob stays in reference Hz while the ribbons follow the held note.
void hertz(char* out, i32 control) {
    const u32 centi = along(kBeatCentiHz, position(control));
    char text[6];
    u32 n = 0;
    const u32 tenths = (centi + 5) / 10;
    if (tenths >= 100) {
        const u32 whole = (tenths + 5) / 10;  // rounded, as the tenths are: 11.9 reads 12
        text[n++] = static_cast<char>('0' + whole / 10 % 10);
        text[n++] = static_cast<char>('0' + whole % 10);
    } else {
        text[n++] = static_cast<char>('0' + tenths / 10);
        text[n++] = '.';
        text[n++] = static_cast<char>('0' + tenths % 10);
    }
    text[n++] = 'h';
    text[n++] = 'z';
    text[n] = 0;
    copy(out, header_capacity, text);
}
// Stack: how many saws sound, counting each by its level: "x2", "x2.5", "x3"
// (the centre in), "x5" (the outer pair in).
void saws(char* out, i32 control) {
    const u32 at = position(control);
    const u32 count = 8192 + along(kCentre, at) + along(kOuter, at) * 8192 / kOuter[16];  // Q12
    const u32 tenths = (count * 10 + 2048) >> 12;
    char text[6];
    u32 n = 0;
    text[n++] = 'x';
    text[n++] = static_cast<char>('0' + tenths / 10);
    if (tenths % 10) {
        text[n++] = '.';
        text[n++] = static_cast<char>('0' + tenths % 10);
    }
    text[n] = 0;
    copy(out, header_capacity, text);
}

// Equal-tempered MIDI gates at 44.1 kHz; oscillator bend/glide is not in
// the GUI gate map. Low octave table shifted by octave, bounded for note 127.
u32 note_pitch(u32 note) {
    static const u32 octave[12] = {kReferencePitch, 6748811u, 7150117u, 7575285u, 8025735u, 8502970u, 9008582u, 9544261u, 10111792u, 10713070u, 11350103u, 12025015u};
    return note >= 36 ? octave[note % 12] << (note / 12 - 3)
                      : octave[note % 12] >> (3 - note / 12);
}

// A saw at every column, Q15, each averaged over 1/16 of its own cycle round
// its phase there (the difference of its integral x^2 - x, so a drop slides
// between columns instead of jumping), with Grit's warp bending its ramp by
// hump * bend. step: the saw's phase per column. For a 16-bit e,
// floor(e * e / 65536) is one Q31 product of e 2^15 and e; |hump * bend| < 2^30.
__attribute__((noinline)) void saw_columns(i32 (&out)[kColumns], u32 phase, u32 step, i32 bend) {
    const u32 half = 2048u << 16;  // half the averaging width, 1/32 cycle
    for (u32 j = 0; j < kColumns; ++j) {
        const u32 a = (phase - half) >> 16, b = (phase + half) >> 16;
        const i32 below = opxy::q31::multiply(static_cast<i32>(a << 15), static_cast<i32>(a)) - static_cast<i32>(a);
        const i32 above = opxy::q31::multiply(static_cast<i32>(b << 15), static_cast<i32>(b)) - static_cast<i32>(b);
        i32 v = (above - below) * 8;  // over a width of 4096: x 32768 / 4096
        if (bend) {
            const opxy::i16 c = static_cast<opxy::i16>((phase >> 16) ^ 0x8000u);
            v += (((1 << 30) - c * c) >> 14) * bend >> 16;
        }
        out[j] = v;
        phase += step;
    }
}

// Squash's curve, as dirt.h sets it once the follower has caught the level: above
// the threshold the level climbs at 1/ratio, then make-up. Q15 sample in and out
// (the voice at half the stage's scale).
i32 squashed(i32 v, i32 threshold, i32 slope, i32 makeup) {
    const i32 level = (v < 0 ? -v : v) >> 1;
    i32 gain = 4096;
    // Both positive: the unsigned quotient is the same, without the signed wrapper.
    if (level > threshold) gain = static_cast<i32>(static_cast<u32>((threshold + ((level - threshold) * slope >> 12)) << 12) / static_cast<u32>(level));
    return (v * gain >> 12) * makeup >> 12;
}

// One ribbon: out along `top` and back along `bottom` (both Q10 path units,
// relative to the lane's centre line), half a pixel apart where they meet so
// every point stays distinct.
void loop(Frame::path_type& path, const i32 (&top)[kColumns], const i32 (&bottom)[kColumns]) {
    for (u32 j = 0; j < kColumns; ++j) {
        const i32 x = kColumnX[j];
        path.points[j].x = x;
        path.points[j].y = clamp(top[j], -path_extent * unit, path_extent * unit - 256);
        path.points[2 * kColumns - 1 - j].x = x;
        path.points[2 * kColumns - 1 - j].y = clamp(bottom[j], -path_extent * unit, path_extent * unit - 256) + 256;
    }
}
// A saw's ribbon edge: its columns at its gain, tapered at the ends, in path
// units (half a screen pixel each, scale 2). amplitude: Q10 path units at gain 1536.
void edge(i32 (&out)[kColumns], const i32 (&wave)[kColumns], i32 gain, i32 amplitude) {
    const i32 height = amplitude * gain / 1536;  // Q10 path units at a full-scale saw
    for (u32 j = 0; j < kColumns; ++j) out[j] = -((wave[j] * height >> 15) * kTaper[j] >> 12);
}
// The shade a source ribbon wears at a share of its full level (Q12): it fades in.
u32 fade(i32 share) { return kFade + static_cast<u32>(clamp(share >> 10, 0, 3)); }

// One of Drive's random poses: knot k's bend in pose `roll`, -4096..4095 (Q12).
// A hash, so the tremble needs no table in the state.
i32 pose(u32 roll, u32 k) {
    u32 x = (roll * kKnots + k) * 0x9e3779b9u;
    x ^= x >> 15;
    x *= 0x85ebca6bu;
    x ^= x >> 13;
    return static_cast<i32>(x >> 19) - 4096;
}
// A smooth step from 0 to 1024 over 0..1024 (Q10).
i32 smooth(i32 f) { return (f * f >> 10) * (3072 - 2 * f) >> 10; }
}

void display_reset(DisplayState& state) {
    state.beat = 0;
    state.snap = state.snap_speed = 0;
    state.pop = state.pop_speed = 0;
    state.steps = state.blocks = 0;
    state.seed = 0x6a09e667u;
    state.wander = state.aim = 0;
    state.count = 0;
    state.since = 8 << 10;
    state.serial = state.track = state.initialized = 0;
    state.key = 1;
    state.flow = 0;
    state.body = 0;
    state.kick = 0;
    state.roll = 0;
    state.roll_time = 0;
    state.grain = 0x3c6ef372u;
    state.grain_time = 0;
    state.pitch = kReferencePitch;
    dirtview::reset(state.dirt);
}

void display(DisplayState& state, const Input& input, Frame& frame) {
    const bool reduced = input.reduced_motion != 0;
    const i32 elapsed = reduced ? 0 : clamp(input.elapsed, 0, 205);  // at most 0.2 s per frame
    const u32 beat = position(input.slots[0]), stack = position(input.slots[1]);
    const u32 sub = position(input.slots[2]), grit = position(input.slots[3]);
    const u32 drift = position(input.slots[4]);
    // Slot 6 is Haas since #2757: no squash to draw.
    const u32 noise = position(input.slots[5]), squash = 0, drive = position(input.slots[7]);

    // Headers: Beat in reference Hz (r), Stack as a count, Haas as its leading
    // side and offset, the rest (and every other alternate) as percent.
    if (input.shown[0] == 0) hertz(frame.header[0], input.parameters[0]);
    else percent(frame.header[0], input.parameters[0]);
    if (input.shown[1] == 1) saws(frame.header[1], input.parameters[1]);
    else percent(frame.header[1], input.parameters[1]);
    if (input.shown[2] == 6) opxy::haas::header(frame.header[2], input.parameters[2]);  // Haas
    else percent(frame.header[2], input.parameters[2]);
    percent(frame.header[3], input.parameters[3]);

    // Notes: a new start resets the voice's saws, so the slip starts again
    // from the pair's start spread; the picture snaps there on a spring.
    const bool fresh = !state.initialized || state.track != input.track;
    const bool note = !fresh && input.note_serial != state.serial;
    if (fresh) state.pitch = kReferencePitch;
    if (input.held_notes && input.held_notes <= 128 && input.highest_note <= 127)
        state.pitch = note_pitch(input.highest_note);
    // Retain the last gated note through release; a track change clears it.
    if (fresh || reduced) {
        state.beat = 0;
        state.snap = state.snap_speed = 0;
        state.pop = state.pop_speed = 0;
        state.flow = 0;
        state.kick = 0;
    } else if (note) {
        state.snap = static_cast<i32>(state.beat + (static_cast<u32>(state.snap) << 20)) >> 20;  // Q12 of a beat
        state.beat = 0;
        // Impact: the ribbons swell (about 7 %) and Drive's line jolts, less when
        // notes come thick and fast.
        const i32 room = clamp(state.since, 0, 154);  // up to 0.15 s since the last start
        state.pop_speed += 460000 * room / 154;
        state.kick = clamp(state.kick + 4096 * room / 154, 0, 6144);
        state.since = 0;
    }
    state.initialized = 1;
    state.track = input.track;
    state.serial = input.note_serial;
    state.since = clamp(state.since + elapsed, 0, 8 << 10);
    const bool held = input.held_notes <= 128 ? input.held_notes != 0 : state.since < kAssumedHold;

    // The slip, block by block (64 samples, 1451 us) as the voice runs it:
    // half the beat either side of the highest held note, with Drift's walk.
    const u32 half = along(kHalfBeat, beat);
    // Without Drift the walk does not move the rate: one ratio serves every block.
    const i32 still = drift ? 0 : beat_ratio(half, 0, 0);
    const u32 still_half = drift ? 0u : tracked_half(state.pitch, still) << 7;
    state.blocks += elapsed * 15625 >> 4;  // microseconds
    while (state.blocks >= 1451) {
        state.blocks -= 1451;
        if (state.count == 0) {
            state.seed = state.seed * 1664525u + 1013904223u;
            state.aim = static_cast<i32>(state.seed >> 16) - 32768;
            state.count = 256;
        }
        --state.count;
        state.wander += (state.aim - state.wander) >> 7;
        state.beat += drift ? tracked_half(state.pitch, beat_ratio(half, state.wander, drift)) << 7 : still_half;  // the pair's difference: twice half, 64 samples
    }
    state.flow += kFlowPerQ10 * static_cast<u32>(elapsed);

    // Springs, stepped every 2/1024 s: the snap (12 Hz, damping 0.6) and the
    // swell (8 Hz, damping 0.45: one quick overshoot).
    state.steps += elapsed;
    while (state.steps >= 2) {
        state.steps -= 2;
        state.snap_speed += -(state.snap * 45470 >> 12) - (state.snap_speed * 724 >> 12);
        state.snap += state.snap_speed >> 9;
        state.pop_speed += -(state.pop * 20218 >> 12) - (state.pop_speed * 362 >> 12);
        state.pop += state.pop_speed >> 9;
    }
    dirtview::update(state.dirt, squash, held, elapsed, reduced);
    // The body the picture plays with: it lands with the note (80 % of the way
    // each frame, so it is there in two) and lets go with the voice's release
    // tail (about 250 ms), as dirtview's loudness does.
    if (reduced) state.body = held ? 4096 : 0;
    else if (held) state.body += (4096 - state.body) * clamp(elapsed * 3, 0, 64) >> 6;
    else state.body -= state.body * clamp(elapsed, 0, 256) >> 8;
    // Drive's jolt fades over about 0.12 s; its tremble moves to a new random
    // pose 10 to 18 times a second, faster with more Drive.
    state.kick = elapsed >= 128 ? 0 : state.kick - (state.kick * elapsed >> 7);
    state.roll_time += elapsed * (10 + static_cast<i32>(drive >> 13));
    while (state.roll_time >= 1024) {
        state.roll_time -= 1024;
        ++state.roll;
    }
    // A fresh frame of static about 32 times a second: every device frame would
    // smear into grey on the panel. Reduced motion freezes it.
    if (reduced) {
        state.grain = 0x3c6ef372u;
        state.grain_time = 0;
    } else {
        state.grain_time += elapsed;
        if (state.grain_time >= 32) {
            state.grain_time = state.grain_time >= 64 ? 0 : state.grain_time - 32;
            state.grain = state.grain * 0x2c9277b5u + 0xac564b05u;
        }
    }

    // Stack's levels and the stack's loudness hold, as the voice has them.
    const i32 norm = static_cast<i32>(along(kStackNorm, stack));
    const i32 centre = static_cast<i32>(along(kCentre, stack)), outer = static_cast<i32>(along(kOuter, stack));
    const i32 octave = static_cast<i32>(along(kOctave, stack));
    const i32 level[kStackSaws] = {4096, 4096, centre, outer, outer, octave};
    i32 gain[kStackSaws];
    for (u32 s = 0; s < kStackSaws; ++s) gain[s] = level[s] * norm >> 12;

    // The slip now: the voice's, eased back to each note's start on the snap,
    // leaned ahead or behind by up to an eighth of a beat the way Drift's walk
    // is pushing (a picture of the walk; the slip itself already carries it).
    const i32 push = (static_cast<i32>(drift >> 1) * state.wander) >> 15;  // -32768..32767
    const u32 slip = state.beat + (static_cast<u32>(state.snap) << 20) + static_cast<u32>(push * 16384);
    // Each saw's phase at the window's left edge: the carrier (the centre saw's,
    // drawn slowed; the octave saw's at half its rate) plus its start and slip.
    const u32 carrier = state.flow;  // 2^32 per window: two centre cycles, one octave cycle
    u32 phase[kStackSaws];
    for (u32 s = 0; s < kStackSaws; ++s)
        phase[s] = 0x80000000u + static_cast<u32>(kStart[s]) * kSpread + static_cast<u32>(kSlipQuarters[s]) * (slip >> 2) +
                   (s == 5 ? carrier : carrier << 1);
    // Grit's warp bends the pair's and the outer pair's ramps in opposite
    // directions, by the pair's phase difference (as the voice does per block).
    const i32 warp = static_cast<i32>(along(kWarp, grit)) * swing(phase[0] - phase[1]) >> 15;
    const i32 bend[kStackSaws] = {warp, -warp, 0, warp, -warp, 0};

    // The size: smaller at rest, full while a note sounds, swelling on each note.
    const i32 size = (2867 + (state.body * 1229 >> 12)) * (65536 + state.pop) >> 16;  // Q12: 0.7 at rest

    // Every saw at every column, and their sum (Q27, as the voice adds them).
    i32 wave[kStackSaws][kColumns];
    i32 mix[kColumns] = {};
    for (u32 s = 0; s < kStackSaws; ++s) {
        if (!gain[s]) continue;
        saw_columns(wave[s], phase[s], s == 5 ? kColumnStep : kColumnStep << 1, bend[s]);
        // |wave| < 2^17, gain <= 1536: 32-bit products.
        for (u32 j = 0; j < kColumns; ++j) mix[j] += wave[s][j] * gain[s];
    }

    // The source lanes, stacked from the outer pair (top) through the pair to the
    // centre lane, each as tall as its share of its full level, so a lane opens
    // as Stack brings its saws in and the stack stays centred.
    const i32 outer_share = outer * 4096 / static_cast<i32>(kOuter[16]);
    const i32 centre_share = centre;  // already Q12 of full
    const i32 amplitude = kSource * unit / 2 * size >> 12;  // path units (half pixels), Q10
    {
        const i32 total = kLane * (4096 + outer_share + centre_share);  // Q12 pixels
        i32 top = kSourcesY * 4096 - total / 2;
        const i32 outer_y = top + kLane * outer_share / 2;
        top += kLane * outer_share;
        const i32 pair_y = top + kLane * 4096 / 2;
        top += kLane * 4096;
        const i32 centre_y = top + kLane * centre_share / 2;
        i32 a[kColumns], b[kColumns];

        // The pair: always sounding, always white.
        edge(a, wave[0], gain[0], amplitude);
        edge(b, wave[1], gain[1], amplitude);
        loop(frame.paths[kPair], a, b);
        place(frame, kPair, kX * unit, pair_y >> 2, 2 * unit, kWhite, stroke);

        // The centre (from Stack's first detent) and the octave-down saw (from
        // its half way); until the octave saw sounds the loop closes on the centre.
        if (gain[2]) {
            edge(a, wave[2], gain[2], amplitude);
            if (gain[5]) edge(b, wave[5], gain[5], amplitude);
            else for (u32 j = 0; j < kColumns; ++j) b[j] = a[j];
            loop(frame.paths[kCentreLoop], a, b);
            place(frame, kCentreLoop, kX * unit, centre_y >> 2, 2 * unit, fade(centre_share), stroke);
        } else {
            hide(frame, kCentreLoop);
        }
        // The outer pair, from Stack's half way.
        if (gain[3]) {
            edge(a, wave[3], gain[3], amplitude);
            edge(b, wave[4], gain[4], amplitude);
            loop(frame.paths[kOuterLoop], a, b);
            place(frame, kOuterLoop, kX * unit, outer_y >> 2, 2 * unit, fade(outer_share), stroke);
        } else {
            hide(frame, kOuterLoop);
        }
    }

    // The sum through Grit's drive and clipper (the voice's exact q31 form,
    // engine.cpp), Squash's curve and Drive's clipper, at the stack's share
    // against the sub.
    const i32 drive_in = static_cast<i32>(along(kDrive, grit)), trim = static_cast<i32>(along(kTrim, grit));
    const i32 drive10 = drive_in << 10, trim5 = trim << 5;
    const i32 threshold = dirt::squash_threshold(squash), slope = dirt::along(dirt::kSquashSlope, squash);
    const i32 makeup = dirt::along(dirt::kSquashMakeup, squash);
    const dirtview::Heat heat = dirtview::heat(drive, kPeak);
    const i32 depth = static_cast<i32>(sub >> 1);  // Q15
    const i32 keep = 32768 - (depth >> 1);          // the stack's share: 1 down to 0.5
    i32 sum[kColumns], sum_back[kColumns];
    i32 high = 0, low = 0;  // the clean line's crests, Q10 path units
    i32 reach = 0;          // how far the static and the steady tremble can carry it past them

    // How hard the dirt stage is worked, Q12: a third at rest, full while a note
    // sounds, and with the beat: full where the pair line up, half where they
    // cancel (the voice's loudness, which the hiss follows and the clipper feels).
    const i32 swell = 4096 - ((swing(phase[0] - phase[1]) + 32768) >> 5);
    const i32 worked = (1434 + (state.body * 2662 >> 12)) * swell >> 12;
    // Drive's weight, Q8 pixels: 2 px clean, up to 7 px on a loud note. The ink
    // steps a pixel at a time; the ribbon's hollow (its back edge 3 px below)
    // widens to 5 px with it, so it closes into a solid bar by about a third.
    const i32 weight = 512 + (static_cast<i32>(drive * 1280u >> 16) * (2458 + (worked * 1638 >> 12)) >> 12);
    const i32 ink = clamp(weight >> 8, 2, 1 + static_cast<i32>(kSumWeights));
    const i32 band = (768 + (weight - 512) * 2 / 5) * 2;  // Q10 path units: 3 to 5 px
    {
        const i32 scale = kSumHeight * unit / 2 * size >> 12;  // path units at full scale, Q10
        for (u32 j = 0; j < kColumns; ++j) {
            const i32 c = clamp(opxy::q31::multiply((mix[j] >> 12) * 8192, drive10), -32768, 32768);
            const i32 c8 = c * 256;
            const i32 square = opxy::q31::multiply(c8, c8);
            i32 v = opxy::q31::multiply(((3 * c - opxy::q31::multiply(square * 256, c8)) >> 1) * 16384, trim5);
            if (squash) v = squashed(v, threshold, slope, makeup);
            v = dirtview::heated(heat, v) * keep >> 15;
            sum[j] = -((v * (scale >> 4) >> 11) * kTaper[j] >> 12);  // |v| <= 2^16, scale >> 4 < 2^13
            if (sum[j] < high) high = sum[j];
            if (sum[j] > low) low = sum[j];
        }

        // Drive: the line trembles like a struck string. Six knots across the
        // window bend it, each easing quickly (and then settling) towards a new
        // random pose 10-18 times a second; the bends join smoothly and the
        // string stays pinned at the window's ends. Up to 4 px on a loud note,
        // about 8 px in the jolt.
        const i32 throw_ = drive ? static_cast<i32>(drive >> 5) * (worked + (state.kick * 3 >> 2)) >> 12 : 0;
        i32 knot[kKnots];
        {
            const i32 t = 1024 - state.roll_time;
            const i32 eased = 1024 - (t * t >> 10);  // quick, then settling
            for (u32 k = 0; k < kKnots; ++k) {
                const i32 from = pose(state.roll - 1, k), to = pose(state.roll, k);
                knot[k] = from + ((to - from) * eased >> 10);
            }
        }
        // Noise: static on both edges, fresh 32 times a second, so the line fizzes into
        // the hash of a noisy trace. Up to 7 px either side on a loud note, a
        // third of that at rest.
        const i32 fizz = noise ? (static_cast<i32>(noise >> 5) * ((1434 + (state.body * 2662 >> 12)) * swell >> 12) >> 12) * 7 >> 1 : 0;
        reach = fizz + (drive ? static_cast<i32>(drive >> 5) * worked >> 12 : 0);
        u32 grain = state.grain;
        for (u32 j = 0; j < kColumns; ++j) {
            i32 front = sum[j], back = sum[j] + band;
            if (throw_) {
                const i32 at = static_cast<i32>(j) * 5 * 1024 / 31;  // Q10 knots
                const u32 k = static_cast<u32>(at >> 10);
                const i32 bent = k + 1 < kKnots ? knot[k] + ((knot[k + 1] - knot[k]) * smooth(at & 1023) >> 10) : knot[k];
                const i32 lift = (throw_ * bent >> 12) * kTaper[j] >> 12;
                front += lift;
                back += lift;
            }
            if (fizz) {
                // One draw per edge: a size of 30-100 % and a direction that
                // mostly flips at every column (the finest grain the line can hold,
                // so it reads as fizz, not wobble) but not always, so the two edges
                // never settle into a pattern.
                grain = grain * 1664525u + 1013904223u;
                const u32 a = grain >> 16;
                grain = grain * 1664525u + 1013904223u;
                const u32 b = grain >> 16;
                const i32 up = j & 1 ? 1 : -1;
                const i32 size_a = 614 + static_cast<i32>((a & 4095) * 1434u >> 12), size_b = 614 + static_cast<i32>((b & 4095) * 1434u >> 12);
                front += (a >> 14 ? up : -up) * ((fizz * size_a >> 11) * kTaper[j] >> 12);
                back += (b >> 14 ? -up : up) * ((fizz * size_b >> 11) * kTaper[j] >> 12);
            }
            sum[j] = front;
            sum_back[j] = back;
        }
        loop(frame.paths[kSum], sum, sum_back);
        place(frame, kSum, kX * unit, kSumY * unit, 2 * unit, kSumInk + static_cast<u32>(ink - 2), stroke);
    }

    // Sub: grey dots across the whole width every 13 px on a sine an octave below
    // the centre, as tall as its share of the output, clean and phase-locked: it
    // rises from zero where the centre saw passes its middle and never slides.
    {
        const i32 weight = depth * 14746 >> 15;  // the sub's share: up to 0.45 (Q15)
        const i32 height = kSumHeight * weight * size >> 15;  // Q12 pixels: up to 0.45 of the sum's full height
        const i32 dot = 1024 + static_cast<i32>(sub * 1024u >> 16);  // Q10 scale: 1.5 to 3 px (artwork 1.5 px)
        for (u32 k = 0; k < kSubDots; ++k) {
            if (!sub) {
                hide(frame, kSub + k);
                continue;
            }
            const i32 dx = 13 * static_cast<i32>(k) - 13 * 31 / 2;  // pixels from the window's centre
            // The window's 252 px hold one sub cycle (two of the centre's).
            const u32 at = carrier + static_cast<u32>((dx + 126) * 17043521);  // 2^32 / 252 px per pixel
            const i32 y = kSumY * unit - (sin14(at) * height >> 16);  // sin14 Q14, height Q12: Q10
            place(frame, kSub + k, (kX + dx) * unit, y, dot, kGrey, fill_and_stroke);
        }
    }

    // Squash: a clamp above the sum and one below, resting from 30 px off the
    // line's outer edge (a whisper of Squash) to 10 px (full), biting in on notes
    // (never closer than 6 px, so the jaws frame the line instead of cutting it).
    // They frame the line's static and tremble too, but never shake with it.
    {
        const i32 gap = clamp(30 * unit - static_cast<i32>(squash * 20u >> 6) - state.dirt.bite, 6 * unit, 30 * unit);
        const i32 half_ink = ink * unit / 2 + reach * 2;  // Q10 pixels
        for (u32 c = 0; c < 2; ++c) {
            if (!squash) {
                hide(frame, kClamps + c);
                continue;
            }
            const bool upper = c == 0;
            const i32 y = upper ? clamp(kSumY * unit + high * 2 - half_ink - gap, 120 * unit, kSumY * unit)
                                : clamp(kSumY * unit + (low + band) * 2 + half_ink + gap, kSumY * unit, 216 * unit);
            place(frame, kClamps + c, kX * unit, y, unit, kClamp, stroke);
            if (!upper) turn(frame, kClamps + c, dirtview::facing(0x80000000u));
        }
    }

    state.key = state.key % 0x7ffffffeu + 1;
    for (u32 p = 0; p < 4; ++p) frame.paths[p].key = state.key;
}
}
