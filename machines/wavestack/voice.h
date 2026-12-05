#pragma once
#include "core.h"
#include "unison.h"
#include "warp.h"
#include "sub.h"
#include <opxy/q31.hpp>
#include <opxy/dsp.hpp>

// Wavestack's voice, shared by Wavestack (engine.cpp, tables compiled into the
// firmware) and Wavefile (sample.cpp, a table prepared from a file on the
// device): the same oscillator, warp, unison, filter LFO and sub for any table
// in the bank format (bank.h). Everything here has internal linkage, so both
// machines can sit in one firmware. Keep the two copies identical
// (machines/wavefile/tests checks it).
//
// A wavetable oscillator for Serum-format tables. Each table is a stack of
// single-cycle frames; Position scans through the stack, crossfading between
// neighbouring frames; Warp reshapes the cycle the way the table's warp mode
// says; Unison adds up to three detuned copies. Every frame is stored with
// band-limited mip levels (see bank.h); each block the voice reads the level
// whose harmonics stay below Nyquist at its highest copy's pitch, so high
// notes don't alias. Filter, envelopes, LFO and width stay on the track.
namespace wavestack {
namespace {

// Output gain for the copies' summed level n = 1, 1.25, ... 4 (Q13): 0.75 n^-0.55,
// which keeps unison near the single copy's loudness. A single copy peaks at
// three quarters of the declared peak; above that a soft knee (limit) rounds the
// moments when detuned copies peak together.
const i32 kUnisonGain[13] = {6143, 5434, 4915, 4516, 4196, 3933, 3711, 3522, 3357, 3213, 3084, 2969, 2866};
const i32 kKnee = 201326592, kCeiling = 268435455;  // Q28: 0.75 and 1 (the declared peak)

u32 next_random(u32& seed) {
    seed = seed * 1664525u + 1013904223u;
    return seed;
}

// The mip level for phase increment `increment`, read up to `speed` (Q12)
// faster by the warp: the longest level whose top harmonic stays below
// 1.25 x Nyquist (the top quarter of each level is tapered, so what folds
// back is faint), and no longer than the mix buffer.
u32 mip_level(const TableRecord& r, u32 increment, u32 speed) {
    // (increment x speed) / 2^18, without overflow: increment / 2^16 x speed / 4.
    const u32 effective = (increment >> 16) * (speed >> 2);
    u32 level = r.bits > 10 ? r.bits - 10 : 0;  // at most kMixLength samples
    for (; level + 1 < r.levels; ++level)
        if (effective <= (41943040u >> (r.bits - 1 - level))) break;  // 1.25 x 2^31 / 2^6
    return level;
}

// out = a + (b - a) mix / 2^15 = (a (32768 - mix) + b mix) / 2^15, floored, for mix
// 1..32767: both factors fit 16 bits, so each product is one 16 x 16 multiply.
__attribute__((noinline))
void crossfade(i16* out, const i16* a, const i16* b, u32 length, i32 mix) {
    opxy::dsp::crossfade(out, a, b, length, mix);
}

// Blocks a table change takes to morph (16 x 1.45 ms = 23 ms): one step per block of a
// sixteenth of the change, where a hard switch stepped the whole cycle at once and
// buzzed as Table turned (sound audit #2741: zipper on Table).
const u32 kMorphBlocks = 16;

// The frame this block plays: frames `frame` and `frame + 1` of the table at
// `level`, crossfaded by `mix` (Q15), into voice.mixed with a guard sample.
// Unchanged since the last block, it is already there. A new table of the same
// length morphs in from the frame that was playing (kMorphBlocks).
void mix_frames(Voice& voice, const Table& table, u32 level, u32 frame, i32 mix) {
    const u32 frames = (table.index << 16) | frame, shape = (level << 16) | static_cast<u32>(mix);
    const u32 length = (1u << table.record->bits) >> level;
    if (voice.mixed_frames != 0xffffffffu && (voice.mixed_frames >> 16) != table.index) {
        // The table changed under a sounding voice: morph from what it was playing.
        voice.morph = voice.mixed_length == length ? kMorphBlocks - 1 : 0;
        if (voice.morph)
            for (u32 i = 0; i <= length; ++i) voice.from[i] = voice.mixed[i];
    }
    if (!voice.morph && voice.mixed_frames == frames && voice.mixed_shape == shape) return;
    voice.mixed_frames = frames;
    voice.mixed_shape = shape;
    voice.mixed_length = length;
    const i16* a = frame_at(table, level, frame);
    i16* out = voice.mixed;
    if (!mix || frame + 1 >= table.record->frames) {
        for (u32 i = 0; i < length; ++i) out[i] = a[i];
    } else {
        const i16* b = a + length;  // a level's frames are consecutive
        crossfade(out, a, b, length, mix);
    }
    if (voice.morph) {
        // The new frame's share: 1/16, 2/16 ... 15/16 over the blocks after the change.
        crossfade(out, voice.from, out, length, static_cast<i32>((kMorphBlocks - voice.morph) * (32768 / kMorphBlocks)));
        --voice.morph;
        voice.mixed_shape = 0xffffffffu;  // a blend: mix again next block
    }
    out[length] = out[0];
}

// One copy for one block, added into acc at its gain (Q15). `wave` is the
// mixed frame, 2^(32 - shift) samples plus its guard sample.
template <u32 Mode>
void copy_block(Copy& copy, const WarpSetup& setup, const i16* wave, u32 shift, i32 gain, u32 detune,
                const u32* pitch, i32* acc) {
    const WarpSetup warp = setup;  // a local copy: the stores to acc cannot alias it
    u32 phase = copy.phase;
    const u32 part_shift = shift - 15;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const u32 at = warp_phase<Mode>(warp, phase);
        // The sample index and the Q15 fraction between it and the next, from one shift.
        const u32 v = at >> part_shift;
        const i16* x = wave + (v >> 15);
        const i32 y = x[0] + (mul32(x[1] - x[0], static_cast<i32>(v & 0x7fffu)) >> 15);
        if (Mode == flip) {
            // Flip negates the cycle from A on; -(s gain) rather than (-s) gain keeps
            // the product 16 x 16 (-s can be +32768).
            const i32 product = mul16(y, gain);
            acc[i] += (phase < warp.a ? product : -product) >> 15;
        } else {
            const i32 s = warp_sample<Mode>(warp, phase, y);
            acc[i] += mul16(s, gain) >> 15;  // every other mode stays in signed Q15
        }
        phase += pitch[i] + detune;
    }
    copy.phase = phase;
}

// Keep oscillator loops separate from the LFO/sub render state so their
// working registers do not compete with the rest of the voice.
__attribute__((noinline))
void dispatch(Copy& copy, const WarpSetup& warp, const i16* wave, u32 shift, i32 gain, u32 detune,
              const u32* pitch, i32* acc) {
    switch (warp.mode) {
    case sync: copy_block<sync>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case formant: copy_block<formant>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case pwm: copy_block<pwm>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case mirror: copy_block<mirror>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case asym: copy_block<asym>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case flip: copy_block<flip>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case quantize: copy_block<quantize>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case fm: copy_block<fm>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    case fold: copy_block<fold>(copy, warp, wave, shift, gain, detune, pitch, acc); break;
    default:
        if (warp.amount) copy_block<bend>(copy, warp, wave, shift, gain, detune, pitch, acc);
        else copy_block<kWarpModes>(copy, warp, wave, shift, gain, detune, pitch, acc);  // no warp at all
        break;
    }
}
// Unity below the knee, then y = knee + d - d^2 up to d = 0.5, reaching the
// ceiling with zero slope; beyond that, the ceiling. Q28 in and out (|y| < 2^31).
// Branch-free, every case in one pass: with d = max(|y| - knee, 0) and c = min(d, 0.5),
// |y| - (d - c) - (c >> 14)^2 is |y| below the knee, the curve on it, and
// knee + 0.5 - 0.25 (one over the ceiling) beyond, which the ceiling's min takes
// (as it takes the truncated square's overshoot by a hair).
__attribute__((always_inline)) inline i32 limit(i32 y) {
    const i32 sign = y >> 31;
    const i32 magnitude = (y ^ sign) - sign;
    i32 d = magnitude - kKnee;
    d &= ~(d >> 31);                               // max(d, 0)
    const i32 over = d - 134217728;
    const i32 c = d - (over & ~(over >> 31));      // min(d, 0.5)
    const i32 q = c >> 14;
    i32 bent = magnitude - (d - c) - mul16(q, q);
    const i32 above = bent - kCeiling;
    bent -= above & ~(above >> 31);                // min(bent, ceiling)
    return (bent ^ sign) - sign;
}

// The knee is rare: most blocks never reach it, and a single copy can't (its
// unison gain keeps a full-scale frame just below it). So the voice scales a
// block first, noting its peak, and only a block that reaches the knee goes
// through limit(); below the knee limit() is the identity, so the result is the
// same sample for sample.
//
// y = acc x gain in place (Q28); true if any |y| passes the knee.
__attribute__((noinline))
bool scale_block(i32* acc, i32 gain) {
    i32 peak = 0;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 y = mul32(acc[i], gain);
        acc[i] = y;
        peak = max32(peak, y < 0 ? -y : y);
    }
    return peak > kKnee;
}
// Q28 to the output (Q30: half scale), through the knee if `over`.
__attribute__((noinline))
void finish_block(const i32* y, bool over, opxy::Output output) {
    if (over)
        for (unsigned i = 0; i < opxy::block_frames; ++i) output[i] = limit(y[i]) * 4;
    else
        for (unsigned i = 0; i < opxy::block_frames; ++i) output[i] = y[i] * 4;
}
// limit() in place.
__attribute__((noinline))
void limit_block(i32* y) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) y[i] = limit(y[i]);
}
// The copies' sum less its running mean: a one-pole high-pass at about 7 Hz
// (44.1 kHz / 2 pi 1024), so warps that lean the cycle (pwm's silent tail, asym,
// flip, fm, bend) and lopsided tables carry no DC into the track (sound audit
// #2741: up to -31 dBFS). The mean is tracked x 64 for precision. Returns the
// block's peak |acc| afterwards, the bound the knee test needs (the mean's
// removal can lift one side above the copies' summed gain).
__attribute__((noinline))
i32 remove_dc(i32& state, i32* acc) {
    i32 mean = state, peak = 0;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 x = acc[i] << 6;
        mean += (x - mean) >> 10;
        const i32 y = (x - mean) >> 6;
        acc[i] = y;
        peak = max32(peak, y < 0 ? -y : y);
    }
    state = mean;
    return peak;
}
// The copies' sum (|acc| <= peak) at `gain`
// can't reach the knee.
inline bool below_knee(i32 peak, i32 gain) { return peak * gain <= kKnee; }

// The sub oscillator (the LFO alternate's sub choices, lfo.h): a sine one
// octave (sub2: two) below the first copy, phase-locked to it, added after the
// filter so the sweep never thins it.
//
// Levels, of the table path's full scale (Q28): the table path is lowered to
// kSubTable and the sub peaks at kSubPeak, so a full-scale frame and the sub
// sum to about the knee's input range and limit() rounds the rest. Fixed: the
// sub at kSubPeak. Follow: kSubPeak x open^2, open being how open the filter
// is, step by step, the same value that sets the cutoff (lfo::process).
using lfo::kSubTable;  // 0.8, Q15 (lfo.h: shared with the screen)
using lfo::kSubPeak;   // 0.4, Q15

// The sub's phase is the first copy's, shifted down an octave (two), with the
// copy's completed cycles above it. Each block starts from that exact phase;
// inside the block it advances by pitch >> octaves (a few units of 2^-32
// cycle of rounding, discarded at the next block). The block's end fixes how
// many cycles the copy completed: the one choice of the top bits that lands
// nearest the advanced phase.
// The table path plus the sub (Q28, in place in wave): acc at Q14 (Filtered) or
// acc x table; true if any of it passes the knee.
template <bool Filtered>
__attribute__((noinline))
bool add_table(const i32* acc, i32 table, i32* wave) {
    i32 peak = 0;
    for (unsigned n = 0; n < opxy::block_frames; ++n) {
        const i32 y = (Filtered ? acc[n] << 14 : mul32(acc[n], table)) + wave[n];
        wave[n] = y;
        peak = max32(peak, y < 0 ? -y : y);
    }
    return peak > kKnee;
}

template <bool Filtered, u32 Octaves>
void sub_block(Voice& voice, opxy::Output output, opxy::Pitch pitch, const i32* acc, i32 gain, u32 sub,
               const u32* open, u32 phase0) {
    const u32 top = 32 - Octaves;
    u32 angle = (voice.lfo.wraps << top) | (phase0 >> Octaves);
    // The sub, Q28, step by step at its ramped level.
    i32 wave[opxy::block_frames];
    i32* w = wave;
    const u32* p = pitch;
    for (unsigned j = 0; j < opxy::block_frames / 16; ++j) {
        // This step's sub level, Q15, ramped from the last step's.
        const i32 target = sub == lfo::sub_follow ? static_cast<i32>(lfo::sub_level(open[j])) : 32767;
        const i32 from = voice.lfo.level == ~0u ? target : static_cast<i32>(voice.lfo.level);
        voice.lfo.level = static_cast<u32>(target);
        const i32 slope = ((target - from) * kSubPeak) >> 19;  // a sixteenth of the change
        i32 amp = (from * kSubPeak) >> 15;
        for (unsigned n = 0; n < 16; ++n) {
            amp += slope;
            *w++ = mul16(sub_sine(angle), amp) >> 2;  // Q15 x Q15 >> 2: Q28
            angle += *p++ >> Octaves;
        }
    }
    const u32 low = voice.copies[0].phase >> Octaves;
    voice.lfo.wraps = (angle - low + (1u << (top - 1))) >> top;
    // The table path, lowered to kSubTable, plus the sub, through the knee.
    // Lowered before the filter (render_with_sub; the filter's gentle peak stays well
    // inside 2^17, so the shift can't overflow), or here: the unison gain x 0.8.
    finish_block(wave, add_table<Filtered>(acc, Filtered ? 0 : gain * kSubTable >> 15, wave), output);
}

// The filter (alternates), fused with the stages either side of it, one 16-sample
// plan step at a time: limit(acc x gain) at Q14 through the low-pass, then either
// clamped to the output (Q14 to Q30: half scale) or, under a sub, kept in acc (Q14).
const unsigned kSteps = opxy::block_frames / 16;
// The filter's input: limit(acc x gain) >> 14, as acc x gain when that can't reach
// the knee, else from a block already scaled (scale_block) and, if it reaches the
// knee, limited in place (a pass of its own: fused, the filter runs out of registers).
enum FilterInput { scale_in, scaled_in };
template <bool ToOutput, FilterInput Input>
__attribute__((noinline))
void filter_block(lfo::State& s, const lfo::Coefficients* c, i32* acc, i32 gain, opxy::Output output) {
    i32 band = s.band, low = s.low;
    for (unsigned j = 0; j < kSteps; ++j) {
        const lfo::Coefficients k = c[j];
        for (unsigned n = 0; n < 16; ++n) {
            const i32 x = Input == scale_in ? mul32(*acc, gain) : *acc;
            const i32 y = lfo::tick(k, band, low, x >> 14);
            if (ToOutput) *output++ = max32(min32(y, 16384), -16384) * 65536;
            else *acc = y;
            ++acc;
        }
    }
    s.band = band;
    s.low = low;
}
// The filter at `gain`, from the copies' sum `acc` and its peak.
template <bool ToOutput>
void filter(lfo::State& s, const lfo::Coefficients* c, i32* acc, i32 peak, i32 gain, opxy::Output output) {
    if (below_knee(peak, gain)) {
        filter_block<ToOutput, scale_in>(s, c, acc, gain, output);
        return;
    }
    if (scale_block(acc, gain)) limit_block(acc);
    filter_block<ToOutput, scaled_in>(s, c, acc, gain, output);
}

// The voice's last stage when a sub choice is on. acc holds the copies' sum
// (as render builds it) and gain its unison gain; phase0 is the first copy's
// phase at the block's start.
void render_with_sub(Voice& voice, opxy::Output output, opxy::Parameters parameters, opxy::Pitch pitch, i32* acc,
                     i32 peak, i32 gain, u32 sub, u32 phase0) {
    u32 open[kSteps];
    lfo::Coefficients c[kSteps];
    if (!lfo::plan(voice.lfo, kSteps, parameters[4], parameters[5], parameters[6], c, open)) {
        for (unsigned j = 0; j < kSteps; ++j) open[j] = 65535;
        if (sub == lfo::sub_deep) sub_block<false, 2>(voice, output, pitch, acc, gain, sub, open, phase0);
        else sub_block<false, 1>(voice, output, pitch, acc, gain, sub, open, phase0);
        return;
    }
    filter<false>(voice.lfo, c, acc, peak, gain * kSubTable >> 15, output);  // the unison gain x 0.8
    sub_block<true, 1>(voice, output, pitch, acc, gain, sub, open, phase0);  // sub2 is an LFO-off choice
}

// In the warps that make hard edges (sync's restarts, pwm's cut to silence, the
// wavefolder, the step quantizer) Warp eases off above C5, in proportion to the
// pitch (half at C6, a quarter at C7): above C5 their extra partials fold back
// past Nyquist as inharmonic tones (sound audit #2741: aliasing at C6/C7). Below
// C5, and in the other modes, the knob is exactly as before.
const u32 kWarpEaseFrom = 50960238u;  // C5, 523.25 Hz, as a phase increment at 44.1 kHz
inline i32 eased_warp(u32 mode, i32 amount, u32 pitch) {
    if (pitch <= kWarpEaseFrom || amount <= 0) return amount;
    if (mode != sync && mode != pwm && mode != fold && mode != quantize) return amount;
    const i32 ratio = static_cast<i32>(kWarpEaseFrom / (pitch >> 15));  // Q15, below 1
    return mul16(amount, ratio) >> 15;
}

// The voice's state for a new owner: nothing mixed, the LFO and sub at rest.
// `seed` (odd) starts the unison copies' random phases.
void reset_voice(Voice& voice, u32 seed) {
    for (u32 k = 0; k < kCopies; ++k) voice.copies[k].phase = 0;
    voice.seed = seed;
    voice.mixed_frames = 0xffffffffu;
    voice.mixed_shape = 0;
    voice.morph = 0;
    voice.mixed_length = 0;
    voice.dc = 0;
    voice.fade = 0;
    voice.lfo.phase = 0;
    voice.lfo.band = voice.lfo.low = 0;
    voice.lfo.active = 0;
    voice.lfo.wraps = 0;
    voice.lfo.level = ~0u;
}

// A note on a voice that is already playing (a retrigger) carries its copies'
// phases, frame and mean on, so the cycle doesn't jump (restarting it stepped
// the output by up to 6 dB over its RMS: sound audit #2741). A new voice (or one
// the SDK cleared for a stolen note) starts the first copy at the cycle's start,
// for a steady attack, the other copies anywhere, as Serum's unison does, and
// fades in over its first block. The filter LFO restarts from Start either way.
void start_voice(Voice& voice) {
    voice.lfo.phase = ~0u;  // restarted from Start by the first render, which knows the controls
    if (voice.mixed_frames != 0xffffffffu) return;
    for (u32 k = 0; k < kCopies; ++k) voice.copies[k].phase = k ? next_random(voice.seed) : 0;
    voice.morph = 0;                  // a new note starts on its own table, never a morph
    voice.dc = 0;
    voice.fade = 1;
}

// The first block of a new voice, faded in from silence (1.45 ms, linear), so a
// cycle that starts away from zero doesn't start on a step. Q30 >> 6 x 64 fits.
__attribute__((noinline))
void fade_in(opxy::Output output) {
    for (unsigned i = 0; i < opxy::block_frames; ++i)
        output[i] = mul32(output[i] >> 6, static_cast<i32>(i + 1));
}

// One block of `table` (its record's warp mode). Controls: [0] the table's
// choice (read by the caller), Position, Warp, Unison; alternates Mode, Rate,
// Depth, Start (lfo.h).
void render_voice(Voice& voice, const Table& table, opxy::Output output, opxy::Parameters parameters,
                  opxy::Pitch pitch) {
    const TableRecord& record = *table.record;
    // Position, Q16 frames: a pair of neighbouring frames and their crossfade.
    const u32 position = position_of(parameters[1], record);
    const WarpSetup warp = warp_setup(record.warp, eased_warp(record.warp, parameters[2] >> 16, pitch[0]));
    const i32 unison = parameters[3] < 0 ? 0 : parameters[3] >> 16;
    const i32 spread = unison_cents(unison) * 9695 >> 16;  // Q16 pitch ratio offset: 1 cent = 37.87

    // Each sounding copy's gain and detune; the sharpest picks the mip level.
    i32 gains[kCopies];
    u32 detunes[kCopies];
    u32 highest = pitch[0];
    i32 total = 0;
    for (u32 k = 0; k < kCopies; ++k) {
        gains[k] = unison_gain(unison, k);
        total += gains[k];
        const i32 ratio = spread * kDetuneShape[k] >> 10;  // Q16
        const i32 magnitude = static_cast<i32>((pitch[0] >> 14) * static_cast<u32>(ratio < 0 ? -ratio : ratio)) >> 2;
        detunes[k] = static_cast<u32>(ratio < 0 ? -magnitude : magnitude);
        if (gains[k] && ratio > 0 && pitch[0] + detunes[k] > highest) highest = pitch[0] + detunes[k];
    }
    const u32 level = mip_level(record, highest, warp.speed);
    mix_frames(voice, table, level, position >> 16, static_cast<i32>((position & 0xffffu) >> 1));
    const u32 shift = 32 - (record.bits - level);

    i32 acc[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) acc[i] = 0;
    const u32 phase0 = voice.copies[0].phase;  // the sub locks to the first copy (always sounding, in tune)
    for (u32 k = 0; k < kCopies; ++k)
        if (gains[k]) dispatch(voice.copies[k], warp, voice.mixed, shift, gains[k], detunes[k], pitch, acc);

    // The copies' summed gain, 1 to 4, picks the output gain (Q13).
    const i32 step = (total - 32767) >> 13, part = (total - 32767) & 8191;
    const i32 peak = remove_dc(voice.dc, acc);
    const i32 gain = step >= 12 ? kUnisonGain[12]
                                : kUnisonGain[step] + (((kUnisonGain[step + 1] - kUnisonGain[step]) * part) >> 13);
    // The filter LFO (alternates): Mode, Rate, Depth, Start. Bypassed, the
    // voice is exactly what it was before the filter existed.
    if (voice.lfo.phase == ~0u) lfo::start(voice.lfo, parameters[4], parameters[7]);
    const u32 sub = lfo::sub_of(parameters[4]);
    if (sub) {
        render_with_sub(voice, output, parameters, pitch, acc, peak, gain, sub, phase0);
        return;
    }
    lfo::Coefficients c[kSteps];
    if (lfo::plan(voice.lfo, kSteps, parameters[4], parameters[5], parameters[6], c))
        filter<true>(voice.lfo, c, acc, peak, gain, output);
    else if (below_knee(peak, gain))
        for (unsigned i = 0; i < opxy::block_frames; ++i) output[i] = mul32(acc[i], gain) * 4;
    else
        finish_block(acc, scale_block(acc, gain), output);
}

// One block of the voice; a new voice's first block fades in.
void render_table(Voice& voice, const Table& table, opxy::Output output, opxy::Parameters parameters,
                  opxy::Pitch pitch) {
    const u32 fade = voice.fade;
    voice.fade = 0;
    render_voice(voice, table, output, parameters, pitch);
    if (fade) fade_in(output);
}
}
}
