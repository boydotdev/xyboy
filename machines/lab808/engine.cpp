#include "core.h"
#include "tables.h"
#include "voice.h"
#include "shape.h"
#include <opxy/q31.hpp>
#include <opxy/dsp.hpp>
// 808lab (#2757): the two 808s Will plays, and the sounds between them.
// - Ring: the Chase the Money "ring mod 808". The sine is ring-modulated 1:1
//   by a narrow pulse locked to its own phase and mixed with the dry sine: a
//   bed of every harmonic under the boom, the same all through the decay
//   (measured on the CTM 808 sample, which is Tone2 Nemesis' "Broken808").
// - Clip: the deep clipped 808. A soft clipper AFTER the body envelope, so a
//   driven note holds flat at the ceiling and lets go as it decays: square
//   at the hit, a clean sine in the tail. Its trim keeps the hit's level.
// - Punch: the pitch drop, 0 (the CTM 808 has none) to two octaves.
// - Length: the body decay, which also times the drop.
// - Haas (Ring's alternate): one channel a hair late, at most 0.68 ms, where
//   left and right still fuse into one image leaning to the earlier side;
//   0/100 % centred, 25 % right leads, 75 % left leads (opxy/haas.hpp).
namespace lab808 {
namespace {
using opxy::i32; using opxy::u32;
namespace dsp = opxy::dsp;
// The sine table's steps, sines[i + 1] - sines[i], as 16-bit values so the
// interpolation is a 16 x 16 multiply.
const opxy::i16 kSteps[256] = {804,804,802,802,799,797,794,791,786,783,777,773,766,761,754,746,740,731,722,714,705,695,684,674,664,651,640,628,616,602,589,576,561,548,532,518,503,487,471,455,438,422,405,388,370,353,335,317,298,281,261,243,224,205,186,166,148,127,109,88,69,50,29,10,-10,-29,-50,-69,-88,-109,-127,-148,-166,-186,-205,-224,-243,-261,-281,-298,-317,-335,-353,-370,-388,-405,-422,-438,-455,-471,-487,-503,-518,-532,-548,-561,-576,-589,-602,-616,-628,-640,-651,-664,-674,-684,-695,-705,-714,-722,-731,-740,-746,-754,-761,-766,-773,-777,-783,-786,-791,-794,-797,-799,-802,-802,-804,-804,-804,-804,-802,-802,-799,-797,-794,-791,-786,-783,-777,-773,-766,-761,-754,-746,-740,-731,-722,-714,-705,-695,-684,-674,-664,-651,-640,-628,-616,-602,-589,-576,-561,-548,-532,-518,-503,-487,-471,-455,-438,-422,-405,-388,-370,-353,-335,-317,-298,-281,-261,-243,-224,-205,-186,-166,-148,-127,-109,-88,-69,-50,-29,-10,10,29,50,69,88,109,127,148,166,186,205,224,243,261,281,298,317,335,353,370,388,405,422,438,455,471,487,503,518,532,548,561,576,589,602,616,628,640,651,664,674,684,695,705,714,722,731,740,746,754,761,766,773,777,783,786,791,794,797,799,802,802,804,804};
i32 sine(u32 phase) {
    const u32 at = phase >> 24;
    const opxy::i16 fraction = static_cast<opxy::i16>((phase >> 16) & 255);
    return sines[at] + (kSteps[at] * fraction >> 8);
}
// A ring table at the same phase, interpolated the same way (its steps can pass
// 16 bits, so a 32-bit multiply).
i32 ring(const opxy::i16* table, u32 phase) {
    const u32 at = phase >> 24;
    return table[at] + (dsp::mul32(table[at + 1] - table[at], static_cast<i32>((phase >> 16) & 255)) >> 8);
}
// x / 2^k toward zero without a branch (bias negatives by 2^k - 1).
template <int k> i32 divide(i32 x) { return (x + ((x >> 31) & ((1 << k) - 1))) >> k; }
i32 clip(i32 x) { return dsp::clamp(x, -32767, 32767); }
// Exact x / 704 toward zero for the click's |x| <= 32768 * 44.
// 3050403 * 704 = 2^31 + 64: the reciprocal error stays below 1/704.
__attribute__((unused)) i32 click_level(i32 x) {  // kClick below; tests/sound.cpp checks it
    const i32 sign = x >> 31;
    const i32 magnitude = (x ^ sign) - sign;
    const i32 quotient = opxy::q31::multiply(magnitude, 3050403);
    return (quotient ^ sign) - sign;
}
// The click's samples, click_level(sine(n * 389566195) * (44 - n)) for n = 0..43.
const i32 kClick[44] = {0,1079,1775,1889,1413,522,-484,-1291,-1655,-1489,-872,-21,785,1302,1385,1037,393,-327,-895,-1147,-1027,-603,
                        -29,503,834,878,651,249,-183,-510,-640,-560,-321,-21,234,372,370,256,91,-54,-134,-136,-86,-27};
// The 0.5 ms onset ramp at click sample n: min(1489 (n + 1), 32767). start()
// zeroes click and attack together and both step once a frame, so the attack
// is always this function of the click count (full from n = 22 on).
const i32 kRamp[44] = {1489,2978,4467,5956,7445,8934,10423,11912,13401,14890,16379,17868,19357,20846,22335,23824,25313,26802,28291,29780,31269,32758,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767,32767};
// Raised-cosine fade of a retriggered note's cut level over the onset's 44
// samples (1 ms): 0.5 (1 + cos(pi (n + 1) / 45)), Q31, so it leaves the old
// level with no step or kink and reaches zero as smoothly.
const i32 kFade[44] = {2144868066,2137034065,2124019812,2105888710,2082729092,2054653789,2021799582,1984326533,1942417206,1896275781,1846127052,1792215341,1734803299,1674170631,1610612735,1544439258,1475972590,1405546295,1333503481,1260195134,1185978406,1111214873,1036268774,961505241,887288513,813980166,741937352,671511057,603044389,536870912,473313016,412680348,355268306,301356595,251207866,205066441,163157114,125684065,92829858,64754555,41594937,23463835,10449582,2615581};
__attribute__((noinline)) void fade_out(opxy::Output out, i32 level) {
    for (u32 n = 0; n < 44; ++n)
        out[n] = dsp::clamp(out[n] + opxy::q31::multiply(level, kFade[n]), -1073741824, 1073741824);
}
// Band-limited ring tables by the block's highest pitch (with the drop):
// 48 harmonics up to 417 Hz, 12 up to 1667 Hz, then 3. The thresholds are
// phase increments / 16.
const u32 kBelow417 = 2538267u, kBelow1667 = 10146982u;
}
// A note restarts from phase 0 with the onset click; its first block sets the
// drop from Punch. On a retrigger the old note's level at the cut fades out
// over 1 ms under it, so the restart doesn't step.
inline void start(Voice& v, Shared&, u32) {
    // haas keeps the old note's last samples: a late channel finishes them.
    v.phase = v.click = 0;
    v.body = 2147483647; v.sweep = v.attack = v.dc = 0;
    v.first = 1;
    v.fade = v.last;
}
inline void initialize(Voice& v, Shared& s, u32 owner) {
    start(v,s,owner);
    v.last = v.fade = 0;
}
inline void destroy(Voice&, Shared&, u32) {}
static inline void render(Voice& v, Shared&, u32, opxy::Output out, opxy::Parameters p, opxy::Pitch pitch) {
    const i32 decay = interpolate(bodyDecay, p[0]), drop = interpolate(pitchDecay, p[0]);
    const i32 dry = interpolate(kRingDry, p[3]), wet = interpolate(kRingWet, p[3]);
    const i32 gain = interpolate(kClipGain, p[2]), trim = interpolate(kClipTrim, p[2]);
    if (v.first) {
        v.dry = dry; v.wet = wet; v.gain = gain; v.trim = trim;
        v.sweep = interpolate(kPunch, p[1]);
        v.first = 0;
    }
    // Ring and Clip move per sample, from last block's values to this block's
    // over the 64 frames, so turning or modulating them doesn't zipper.
    i32 dryA = v.dry << 15, wetA = v.wet << 15, gainA = v.gain, trimA = v.trim;
    const i32 dryD = (dry - v.dry) * 512, wetD = (wet - v.wet) * 512;
    const i32 gainD = divide<6>(gain - v.gain), trimD = divide<6>(trim - v.trim);
    v.dry = dry; v.wet = wet; v.gain = gain; v.trim = trim;
    u32 phase = v.phase, click = v.click;
    i32 sweep = v.sweep, body = v.body, attack = v.attack, dc = v.dc;
    {   // The ring table for the block's highest pitch: its start, with the drop.
        const i32 high = static_cast<i32>(pitch[0] >> 4);
        const u32 now = static_cast<u32>(high + opxy::q31::multiply(high, sweep) * 4);
        const opxy::i16* table = now < kBelow417 ? kRing0 : now < kBelow1667 ? kRing1 : kRing2;
        // Pass 1: the sine and its pulse-ringed twin, mixed by Ring.
        for (u32 i = 0; i < opxy::block_frames; ++i) {
            dryA += dryD; wetA += wetD;
            // The ring weight is stored halved (it reaches 2).
            out[i] = (dsp::mul16(sine(phase), dryA >> 15) + dsp::mul16(ring(table, phase), wetA >> 15) * 2) >> 15;
            sweep = opxy::q31::multiply(sweep, drop);
            const u32 inc = pitch[i];
            // The drop: inc (1 + 4 sweep). The product wraps like the phase.
            phase += inc + (inc >> 16) * static_cast<u32>(sweep >> 13);
        }
    }
    // Pass 2: onset, the body envelope, then the clipper, so a clipped note holds
    // at the ceiling until the envelope falls under it; DC rejection; level.
    auto finish = [&](u32 i, bool onset) __attribute__((always_inline)) {
        i32 wave = out[i];
        // Quiet 1 ms sine click; phase-zero body and 0.5 ms onset avoid a step.
        if (onset) { wave += kClick[click]; attack = kRamp[click]; ++click; }
        wave = dsp::mul16(clip(wave), attack) >> 15;
        gainA += gainD; trimA += trimD;
        // Drive x envelope (Q26), then the voice into the clipper (ceiling 2^26).
        // The ringed wave is asymmetric, so clipping it leaves an offset; dc
        // biases the clipper's input until its output has none (a fixed 6.9 Hz
        // DC servo, signal hygiene, not a filter). Unclipped, it is the plain
        // one-pole DC blocker; clipped, the flat tops stay flat (a blocker after
        // the clipper would tilt them past the ceiling).
        const i32 drive = opxy::q31::multiply(body, gainA);
        const i32 y = soft_clip(opxy::q31::multiply(wave * 65536, drive) - dc);
        body = opxy::q31::multiply(body, decay);
        // Driven n times past the ceiling, the clipper passes about 1/n of the
        // wave, so the servo steps n times as far: the same 23 ms either way.
        dc += divide<10>(y) * (1 + (drive >> 26));
        // The ceiling is half scale; the trim keeps a sine's RMS as Clip rises.
        out[i] = opxy::q31::multiply(y * 16, trimA);
    };
    u32 i = 0;
    for (; i < opxy::block_frames && click < 44; ++i) finish(i, true);
    for (; i < opxy::block_frames; ++i) finish(i, false);
    // A retrigger's first block (start() zeroed the click, so all 44 onset
    // samples are in it): the old note's cut level fades out under them.
    if (v.fade) { fade_out(out, v.fade); v.fade = 0; }
    v.last = out[opxy::block_frames - 1];
    // Haas: the mono voice becomes 64 interleaved left/right frames.
    opxy::haas::stereo(v.haas, opxy::haas::offset(p[4]), out);
    v.phase = phase; v.click = click;
    v.sweep = sweep; v.body = body; v.attack = attack; v.dc = dc;
}
}
