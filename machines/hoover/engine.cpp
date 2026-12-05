#include "core.h"
#include "shape.h"
#include <opxy/q31.hpp>
#include <opxy/dsp.hpp>

// The hoover: the Roland Alpha Juno's PWM-saw ("What the", Dominator,
// Mentasm) stacked in octaves, smeared by an ensemble inside the voice, with a
// pitch swoop on every note. Controls: Morph, Stack, Dive, Ensemble. The
// OP-XY's envelope, filter, glide and sends finish the sound on the track.
namespace hoover {
namespace {
using opxy::i32;
using opxy::u32;

// y * y >> 15 for 0 <= y <= 32768, as a 16-bit product: 32768 becomes
// -32768 as a 16-bit number, whose square is the same.
inline i32 sq(i32 y) { return static_cast<opxy::i16>(y) * static_cast<opxy::i16>(y) >> 15; }

// Band-limited saw (PolyBLEP), rising over each cycle, as 0..65535 plus the
// wrap's correction: the Q15 saw is this minus 32768, an offset the caller
// adds once per block rather than per sample. The wrap's step is rounded off
// over one sample either side; recip turns a phase within one increment of the
// wrap into 0..1 (2^30 / (increment >> 12)).
inline i32 ramp(u32 phase, u32 increment, u32 recip) {
    i32 value = static_cast<i32>(phase >> 16);
    // Wrap corrections are rare; keep the ordinary ramp on the common path.
    if (__builtin_expect(phase < increment, 0)) {
        u32 x = (phase >> 12) * recip >> 15;
        if (x > 32768) x = 32768;
        const i32 y = 32768 - static_cast<i32>(x);
        value += sq(y);
    } else if (__builtin_expect(phase > ~increment, 0)) {
        u32 x = ((0u - phase) >> 12) * recip >> 15;
        if (x > 32768) x = 32768;
        const i32 y = 32768 - static_cast<i32>(x);
        value -= sq(y);
    }
    return value;
}

// Keep the PWM oscillator's working set independent of the rest of the voice.
// Without Morph (blend 0) the second saw's share is exactly 0: Pwm false skips it.
//
// With saw = ramp - 32768 and blend31 = blend 2^16, the layer's sample
// (saw1 - multiply(saw2, blend31)) gain is (ramp1 - multiply(ramp2, blend31))
// gain + (blend - 32768) gain exactly: floor((r - 32768) blend / 2^15) is
// floor(r blend / 2^15) - blend. render() puts the constant part of every
// layer into mix before the layers run, so the loop adds only the first part.
template <bool Pwm>
__attribute__((noinline))
u32 layer_block(u32 phase, u32 increment, i32 step, u32 recip, u32 width,
                i32 width_step, i32 blend31, i32 gain, i32* mix) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        phase += increment;
        width += static_cast<u32>(width_step);
        const i32 first = ramp(phase, increment, recip);
        const i32 shaped = Pwm ? first - opxy::q31::multiply(ramp(phase + width, increment, recip), blend31) : first;
        // |shaped| < 2^17 and gain < 2^12: the exact product (the saw's was
        // q31::multiply(saw 2^14, gain 2^17), the same number).
        mix[i] += opxy::dsp::mul32(shaped, gain);
        increment += static_cast<u32>(step);
    }
    return phase;
}

// The highest increment a layer plays: 8.3 kHz, so a dive or a stack above a
// high note bends no layer past the band. The note's own layer holds there;
// the stacked layers above it fall silent instead.
const u32 kCeiling = 0x30000000u;
// increment * ratio (Q12) in 32-bit arithmetic, held below the ceiling.
u32 scale(u32 increment, u32 r) {
    if ((increment >> 16) * r >= kCeiling >> 4) return kCeiling;
    return (increment >> 12) * r + ((increment & 4095) * r >> 12);
}

i32 clamp(i32 value, i32 low, i32 high) { return value < low ? low : value > high ? high : value; }

// A triangle 0..32767 from a phase.
inline i32 triangle(u32 phase) {
    const u32 folded = phase & 0x80000000u ? ~phase : phase;
    return static_cast<i32>(folded >> 16);
}
// Keep the delay taps and filter state separate from the oscillator stack.
// Two passes: the block's stack into the line (and finished), then the taps.
// The taps reach at least 52 samples back (centre >= 1.2 ms + depth, sweep
// <= depth) and at most 627 (< 1024 - 64), so every tap reads a sample
// written before its own, as in a single pass, and none a slot this block
// overwrites.
__attribute__((noinline))
void ensemble_block(Voice& voice, const i32* mix, i32* finished, u32 ensemble) {
    const i32 wet = static_cast<i32>(along(kChorusWet, ensemble));
    const u32 write = voice.write;
    opxy::i16* line = voice.line;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 stacked = clamp(mix[i] >> 12, -32767, 32767);  // Q15
        line[(write + i) & kDelayMask] = static_cast<opxy::i16>(stacked);
        finished[i] = stacked;  // within +/-32768: the dry voice as it is
    }
    line[kDelay] = line[0];
    voice.write = write + opxy::block_frames;
    if (!wet) return;

    const i32 dry = static_cast<i32>(along(kChorusDry, ensemble));  // <= 27406 here
    const i32 wet17 = wet * 131072;  // wet <= 9830
    const i32 depth = static_cast<i32>(along(kChorusDepth, ensemble));  // samples Q8
    const i32 depth4 = depth * 16;
    const u32 rate = along(kChorusRate, ensemble);
    u32 chorus = voice.chorus;
    i32 dark = voice.wet;
    // The taps' delays, Q8 samples: near = centre + sweep = 13548 + swing and
    // far = centre - sweep = 2 depth + 13548 - swing, where swing =
    // multiply(t 2^16, depth4) = sweep + depth exactly (2048 2^16 depth4 is
    // depth 2^31). A tap at delay n reads line[at - (n >> 8)] and the sample
    // before it, (n & 255) / 256 of the way; with Y = (at - 1) 256 + 255 - n,
    // Y >> 8 is that earlier sample and 255 - (Y & 255) is n & 255. near_base
    // and far_base are Y's per-sample parts, stepping 256 a sample.
    u32 near_base = (write - 1) * 256u + 255u - 13548u;
    u32 far_base = near_base - static_cast<u32>(2 * depth);
    // Three passes, each with few enough values for the registers: the
    // sweep, the taps (their sum into finished's partner, taps), then the
    // darkening filter and the mix.
    i32 taps[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        chorus += rate;
        const u32 folded = chorus ^ static_cast<u32>(static_cast<i32>(chorus) >> 31);  // triangle(chorus) << 16
        taps[i] = opxy::q31::multiply(static_cast<i32>((folded >> 19) << 16), depth4);
    }
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 swing = taps[i];
        const u32 ya = near_base - static_cast<u32>(swing), yb = far_base + static_cast<u32>(swing);
        near_base += 256;
        far_base += 256;
        // a + ((a1 - a) f >> 8) = a + multiply(a1 - a, f 2^23).
        const opxy::i16* pa = line + ((ya >> 8) & kDelayMask);
        const opxy::i16* pb = line + ((yb >> 8) & kDelayMask);
        const i32 ta = pa[1] + opxy::q31::multiply(pa[0] - pa[1], static_cast<i32>((~ya << 24) >> 1));
        const i32 tb = pb[1] + opxy::q31::multiply(pb[0] - pb[1], static_cast<i32>((~yb << 24) >> 1));
        taps[i] = ta + tb;
    }
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        dark += opxy::q31::multiply(taps[i] - dark, 18700 * 65536);  // about 6 kHz
        // (stacked dry + dark wet) >> 15: stacked and dry are 16-bit; |dark| < 2^17.
        const i32 out = (static_cast<opxy::i16>(finished[i]) * static_cast<opxy::i16>(dry)
                         + opxy::q31::multiply(dark * 16384, wet17)) >> 15;
        finished[i] = clamp(out, -32768, 32768);
    }
    voice.chorus = chorus;
    voice.wet = dark;
}

}

// Callbacks run serially per voice; owner is a stable nonzero voice ID.
inline void initialize(Voice& voice, Shared&, u32 owner) {
    for (unsigned l = 0; l < kLayers; ++l) voice.phase[l] = owner * (0x9e3779b9u + l * 0x3c6ef372u);
    // Each voice's sweeps start at their own point, so a chord shimmers rather than pulses.
    voice.pwm = owner * 0x6a09e667u;
    voice.chorus = owner * 0xbb67ae85u;
    voice.width = 0x80000000u;
    voice.dive = voice.land = 0;
    voice.fresh = 1;
    voice.wet = 0;
    voice.write = 0;
    for (unsigned i = 0; i <= kDelay; ++i) voice.line[i] = 0;
    dirt::reset(voice.dirt, owner);
}
// A note: the swoop restarts. Oscillators and sweeps run on, as on the Juno.
inline void start(Voice& voice, Shared&, u32) { voice.fresh = 1; }
inline void destroy(Voice&, Shared&, u32) {}

void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters,
                   opxy::Pitch pitch) {
    const u32 morph = position(parameters[0]), stack = position(parameters[1]);
    const u32 ensemble = position(parameters[3]);
    // Slot 5 was Squash; it is Haas since #2757 (the dirt stage's squash is off).
    const u32 noise = position(parameters[4]), drive = position(parameters[6]);

    // Dive: on the note's first block the swoop starts at its depth above (or
    // below) the note, then falls away exponentially, ever faster as it lands.
    const Swoop dive = swoop(parameters[2]);
    if (voice.fresh) {
        voice.fresh = 0;
        const i32 depth = static_cast<i32>(along(kDiveDepth, dive.amount));
        voice.dive = dive.direction * depth;
        voice.land = depth / 20;
    }
    const i32 dive_start = voice.dive;
    if (voice.dive) {
        // Each block keeps a fraction of the way to a point just past the
        // note, so the swoop lands (in about three time constants) instead of
        // creeping in for ever.
        const i32 magnitude = voice.dive < 0 ? -voice.dive : voice.dive;
        const i32 next = swoop_fall(magnitude, voice.land, static_cast<i32>(along(kDiveCoefficient, dive.amount)));
        voice.dive = voice.dive < 0 ? -next : next;
    }
    const i32 dive_end = voice.dive;

    // Morph: the second saw's weight (0 plain saw, 1 a pulse) and the PWM sweep.
    const i32 blend = static_cast<i32>(morph >> 1);  // Q15
    const i32 blend31 = blend * 65536;  // same weight, promoted once per block
    voice.pwm += along(kPwmRate, morph) << 6;
    const u32 width_end = pwm_width(voice.pwm, morph);
    const i32 width_step = static_cast<i32>(width_end - voice.width) / 64;

    // Stack: layer levels, and loudness held about level as the stack grows
    // and as Morph turns the saw into a (louder) pulse.
    u32 level[kLayers], extra = 0;
    for (unsigned l = 0; l < kLayers; ++l) {
        level[l] = layer_level(stack, l);
        if (l) extra += level[l];
    }
    const u32 denominator = ((4096 + (static_cast<u32>(blend) >> 3)) * (4096 + (extra * 9 >> 4))) >> 12;  // Q12
    const u32 norm = 14260633u / denominator;  // Q12, peaks at 0.85 of half scale
    const i32 spread = static_cast<i32>(stack * 11796u >> 16);  // up to 18 cents, semitones Q16

    // Each sounding layer's gain and increments, then the saws' constant part
    // (see layer_block) summed into mix before the layers add the rest.
    i32 gain[kLayers];
    u32 from[kLayers], to[kLayers];
    bool sounds[kLayers];
    i32 offset_sum = 0;
    for (unsigned l = 0; l < kLayers; ++l) {
        sounds[l] = false;
        if (!level[l]) continue;
        const i32 offset = (kInterval[l] << 16) + spread * kSpread[l] / 8;
        from[l] = scale(pitch[0], ratio(offset + dive_start));
        to[l] = scale(pitch[opxy::block_frames - 1], ratio(offset + dive_end));
        // A layer pushed past the ceiling would sound a wrong pitch: it rests
        // until the note (or its swoop) brings it back under.
        if (l && (from[l] == kCeiling || to[l] == kCeiling)) continue;
        sounds[l] = true;
        gain[l] = static_cast<i32>(level[l] * norm >> 12);  // Q12
        offset_sum += (blend - 32768) * gain[l];
    }
    i32 mix[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) mix[i] = offset_sum;
    for (unsigned l = 0; l < kLayers; ++l) {
        if (!sounds[l]) continue;
        const i32 step = (static_cast<i32>(to[l] >> 1) - static_cast<i32>(from[l] >> 1)) / 32;
        const u32 middle = (from[l] >> 1) + (to[l] >> 1);
        const u32 coarse = middle >> 12;
        const u32 recip = coarse ? (1u << 30) / coarse : 1u << 30;
        voice.phase[l] = blend31 ? layer_block<true>(voice.phase[l], from[l], step, recip, voice.width,
                                                     width_step, blend31, gain[l], mix)
                                 : layer_block<false>(voice.phase[l], from[l], step, recip, voice.width,
                                                      width_step, blend31, gain[l], mix);
    }
    voice.width += static_cast<u32>(width_step) * opxy::block_frames;

    // Ensemble: the stack through a short delay line read by two taps whose
    // delays sweep in opposite directions (a BBD chorus, summed to mono), then
    // darkened like a bucket brigade. At 0 the voice is dry.
    i32 finished[opxy::block_frames];
    ensemble_block(voice, mix, finished, ensemble);
    // The dirt stage (Noise, Drive; Squash off since #2757) after the ensemble: the whole voice.
    if (noise || drive)
        dirt::process(voice.dirt, finished, opxy::block_frames, noise, 0, drive);  // squash 0 (#2757)
    for (unsigned i = 0; i < opxy::block_frames; ++i) output[i] = finished[i] * 32768;  // at most half scale
    // Haas (#2757): one channel a hair late; centred, left and right are the voice.
    opxy::haas::stereo(voice.haas, opxy::haas::offset(parameters[5]), output);
}
}
