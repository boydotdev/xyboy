#include "core.h"
#include "shape.h"
#include <opxy/dsp.hpp>

// Pitch-tracked beating saws over a clean sub. Beat specifies the reference
// rate at MIDI 36; public per-sample pitch carries tuning, bend and glide.
namespace reese {
namespace {
using opxy::i32;
using opxy::u32;

// y * y >> 15 for 0 <= y <= 32768, as a 16-bit product: 32768 becomes
// -32768 as a 16-bit number, whose square is the same.
inline i32 sq(i32 y) { return static_cast<opxy::i16>(y) * static_cast<opxy::i16>(y) >> 15; }

// Band-limited saw (PolyBLEP), rising over each cycle, as 0..65535 plus the
// wrap's correction: the Q15 saw is this minus 32768, an offset render() adds
// to the mix once per block rather than per sample.
// ramp is the (possibly phase-warped) ramp's phase; the wrap's step is
// rounded off over one sample either side of the true phase's wrap, where
// recip turns a phase within one increment of the wrap into 0..1
// (2^30 / (increment >> 12)).
inline i32 saw(u32 phase, u32 ramp, u32 increment, u32 recip) {
    i32 value = static_cast<i32>(ramp >> 16);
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

// Fixed oscillator directions and octave shifts avoid a general multiply and
// two variable shifts per sample, while preserving each layer's arithmetic.
// Keep the loops separate from the rest of the voice's live block state.
template <i32 Direction, u32 Shift>
__attribute__((noinline))
u32 layer_block(u32 phase, const u32* base, const u32* half, u32 recip, i32 gain, i32 b, i32* mix) {
    // The corrected ramp is within -32768..98303 and gain <= 1536: saw gain,
    // once q31::multiply(saw 2^14, gain 2^17), is the plain product, and its
    // -32768 gain part is already in mix.
    if (b) {
        // hump(phase) * b, exactly: with x = phase >> 16, x (65536 - x) is
        // 2^30 - (x - 32768)^2, a 16-bit square; hump = that >> 14 <= 65536
        // and |b| <= 13107, so (hump 2^14) (b 2^17) / 2^31 is the product.
        const i32 b17 = b * 131072;
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            const u32 increment = (base[i] >> Shift) + static_cast<u32>(Direction * static_cast<i32>(half[i] >> Shift));
            phase += increment;
            const opxy::i16 centred = static_cast<opxy::i16>((phase >> 16) ^ 0x8000u);
            const i32 hump14 = ((1 << 30) - centred * centred) >> 14 << 14;
            const u32 ramp = phase + static_cast<u32>(opxy::q31::multiply(hump14, b17));
            mix[i] += opxy::dsp::mul32(saw(phase, ramp, increment, recip), gain);  // Q27
        }
    } else {
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            const u32 increment = (base[i] >> Shift) + static_cast<u32>(Direction * static_cast<i32>(half[i] >> Shift));
            phase += increment;
            mix[i] += opxy::dsp::mul32(saw(phase, phase, increment, recip), gain);  // Q27
        }
    }
    return phase;
}

// A sine, Q15, from a phase: the parabola 4x(1-|x|), close enough for a sub.
inline i32 sine(u32 phase) {
    const i32 x = static_cast<i32>(phase) >> 16;  // -32768..32767 for -1/2..1/2 cycle
    const i32 magnitude = x < 0 ? -x : x;
    return x * (32768 - magnitude) >> 13;
}

i32 clamp(i32 value, i32 low, i32 high) { return value < low ? low : value > high ? high : value; }

void reset(Voice& voice) {
    for (unsigned s = 0; s < kSaws; ++s)
        voice.phase[s] = 0x80000000u + static_cast<u32>(kStart[s]) * kSpread;
    voice.sub = 0;  // the sub rises from zero as the centre saw passes its middle
}
}

// Callbacks run serially per voice; owner is a stable nonzero voice ID.
void initialize(Voice& voice, Shared&, u32 owner) {
    reset(voice);
    voice.seed = owner * 0x9e3779b9u + 0x6a09e667u;
    voice.wander = voice.aim = 0;
    voice.count = 0;
    dirt::reset(voice.dirt, owner);
}
// A note: every oscillator restarts at the same spread, so each note begins
// at the same point of the beat and a bassline throbs the same way each time.
// Drift's wander runs on.
void start(Voice& voice, Shared&, u32) { reset(voice); }
void destroy(Voice&, Shared&, u32) {}

void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters,
            opxy::Pitch pitch) {
    const u32 beat = position(parameters[0]), stack = position(parameters[1]);
    const u32 sub = position(parameters[2]), grit = position(parameters[3]);
    const u32 drift = position(parameters[4]);
    // Slot 6 was Squash; it is Haas since #2757 (the dirt stage's squash is off).
    const u32 noise = position(parameters[5]), drive = position(parameters[7]);

    // Drift: a slow random walk of the beat rate, up to half again faster or
    // slower, heading somewhere new about three times a second.
    if (voice.count == 0) {
        voice.seed = voice.seed * 1664525u + 1013904223u;
        voice.aim = static_cast<i32>(voice.seed >> 16) - 32768;
        voice.count = 256;
    }
    --voice.count;
    voice.wander += (voice.aim - voice.wander) >> 7;  // about 0.19 s to settle

    // Track every delivered pitch sample, including movement inside a block.
    const i32 ratio = beat_ratio(along(kHalfBeat, beat), voice.wander, drift);
    u32 base[opxy::block_frames], half[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        base[i] = safe_pitch(pitch[i]);
        half[i] = static_cast<u32>(opxy::q31::multiply(static_cast<i32>(base[i]), ratio));
    }

    // Stack: which saws sound, and how loud, held about level as they join.
    const u32 norm = along(kStackNorm, stack);
    const u32 centre = along(kCentre, stack), outer = along(kOuter, stack), octave = along(kOctave, stack);
    const u32 level[kSaws] = {4096, 4096, centre, outer, outer, octave};

    // Grit's phase-warp bends the pair's ramps in opposite directions, with
    // a depth that swings with the beat itself, so the growl moves with it.
    const i32 warp = static_cast<i32>(along(kWarp, grit)) * swing(voice.phase[0] - voice.phase[1]) >> 15;
    const i32 bend[kSaws] = {warp, -warp, 0, warp, -warp, 0};

    // Every sounding saw's constant part (-32768 gain, see saw()) first.
    i32 offset_sum = 0;
    for (unsigned s = 0; s < kSaws; ++s)
        if (level[s]) offset_sum -= 32768 * static_cast<i32>(level[s] * norm >> 12);
    i32 mix[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) mix[i] = offset_sum;
    for (unsigned s = 0; s < kSaws; ++s) {
        if (!level[s]) continue;
        const i32 gain = static_cast<i32>(level[s] * norm >> 12);  // Q12
        const i32 directions[kSaws] = {1, -1, 0, 3, -3, -1};
        const i32 direction = directions[s];
        const u32 shift = s == 5 ? 1 : 0;
        const u32 typical = (base[opxy::block_frames / 2] >> shift)
            + static_cast<u32>(direction * static_cast<i32>(half[opxy::block_frames / 2] >> shift));
        const u32 coarse = typical >> 12;
        const u32 recip = coarse ? (1u << 30) / coarse : 1u << 30;
        const i32 b = bend[s];
        u32 phase = voice.phase[s];
        switch (s) {
        case 0: phase = layer_block<1, 0>(phase, base, half, recip, gain, b, mix); break;
        case 1: phase = layer_block<-1, 0>(phase, base, half, recip, gain, b, mix); break;
        case 2: phase = layer_block<0, 0>(phase, base, half, recip, gain, b, mix); break;
        case 3: phase = layer_block<3, 0>(phase, base, half, recip, gain, b, mix); break;
        case 4: phase = layer_block<-3, 0>(phase, base, half, recip, gain, b, mix); break;
        default: phase = layer_block<-1, 1>(phase, base, half, recip, gain, b, mix); break;
        }
        voice.phase[s] = phase;
    }

    // Grit's drive into the soft clipper squares the stack off where the saws
    // add up and leaves it clean where they cancel, exaggerating the beat.
    // The sub joins after it, clean and phase-locked to the centre saw.
    const i32 drive_in = static_cast<i32>(along(kDrive, grit));
    const i32 trim = static_cast<i32>(along(kTrim, grit));
    const i32 depth = static_cast<i32>(sub >> 1);       // Q15
    const i32 keep = 32768 - (depth >> 1);              // the stack's share: 1 down to 0.5
    const i32 weight = depth * 14746 >> 15;            // the sub's: up to 0.45
    // The dirt stage (Noise, Drive; Squash off since #2757) works on the stack alone, so the
    // sub under it stays clean and mono-solid however hard the top is pushed.
    // Exact single-cycle q31 forms of the plain products (see dirt.h):
    // (mix >> 12) * drive_in >> 8 with |mix >> 12| < 2^17 and drive_in <= 2304;
    // soften() is flat beyond +/-1, so clipping there first is the same as at
    // +/-2; soften(c) * trim >> 12 with trim <= 3686.
    const i32 drive10 = drive_in << 10, trim5 = trim << 5;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 c = clamp(opxy::q31::multiply((mix[i] >> 12) * 8192, drive10), -32768, 32768);
        const i32 c8 = c * 256;
        const i32 square = opxy::q31::multiply(c8, c8);                           // c^2 >> 15
        const i32 soft = (3 * c - opxy::q31::multiply(square * 256, c8)) >> 1;  // soften(c)
        mix[i] = opxy::q31::multiply(soft * 16384, trim5);
    }
    if (noise || drive)
        dirt::process(voice.dirt, mix, opxy::block_frames, noise, 0, drive);  // squash 0 (#2757)
    // mix * keep >> 15 (|mix| <= 32768, keep <= 32768) and sine * weight >> 15
    // (|sine| <= 32768, weight <= 14745); sine() is x (32768 - |x|) >> 13.
    // A silent sub (weight 0) adds exactly 0.
    const i32 keep1 = keep * 2, weight1 = weight * 2;
    u32 low = voice.sub;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        low += base[i] >> 1;
        const i32 x = static_cast<i32>(low) >> 16;
        const i32 sine = opxy::q31::multiply(x * 512, (32768 - (x < 0 ? -x : x)) * 512);
        const i32 out = opxy::q31::multiply(mix[i] * 32768, keep1) + opxy::q31::multiply(sine * 32768, weight1);
        output[i] = clamp(out, -32768, 32768) * 32768;  // at most half scale
    }
    voice.sub = low;
    // Haas (#2757): one channel a hair late; centred, left and right are the voice.
    opxy::haas::stereo(voice.haas, opxy::haas::offset(parameters[6]), output);
}
}
