#include <opxy/sample_engine.hpp>
#include "analysis.h"
#include "ott.h"
#include <opxy/dsp_kernels.hpp>
namespace spectral {
struct Target {
    u32 ratio;
    i32 log, amp;
};
struct Voice {
    u32 phase[kPartials], ratio[kPartials];
    i32 amp[kPartials];
    const u32 *words;
    spectral_ott::State ott;
    Target target[kPartials];
    i32 controls[4];
    spectral_ott::Coefficients coefficients;
    i32 ott_controls[4];
};
// One partial's block, added to out at half scale: sum the lanes, then double once
// (modulo 2^32 that equals adding each lane doubled). The recurrence runs in
// difference form, d = y[n] - y[n-1]: d -= 4 k y, y += d is the same modulo-2^32
// arithmetic as y[n+1] = 2 y[n] - y[n-1] - 4 k y[n] with one operation fewer.
// The loop is the SDK resonator kernel (opxy/dsp_kernels.hpp); its own function keeps
// render_sample's registers out of the kernel's way.
__attribute__((noinline)) static void partial(i32 *out, u32 y, u32 d, i32 k, i32 amplitude, i32 step) {
    opxy::dsp::resonator_add(out, opxy::block_frames, y, d, k, amplitude, step);
}
void initialize(Voice &v, const opxy::SampleView &) {
    v = Voice();
    spectral_ott::reset(v.ott);
    for (u32 p = 0; p < kPartials; ++p)
        v.phase[p] = p * 2654435761u;
}
void start(Voice &v) {
    // A retrigger on a sounding voice keeps every partial's phase and level, the
    // compressor and the spectrum: the new pitch arrives through the block's pitch,
    // so the waveform runs on without a step (#2742, sound punch list #1). A silent
    // voice starts afresh, exactly as before.
    i32 sounding = 0;
    for (u32 p = 0; p < kPartials; ++p)
        sounding |= v.amp[p];
    if (v.words && sounding)
        return;
    v.words = nullptr;
    for (u32 p = 0; p < kPartials; ++p) {
        v.amp[p] = 0;
        v.ratio[p] = 0;
        v.phase[p] = p * 2654435761u;
    }
    spectral_ott::reset(v.ott);
}
void render_sample(Voice &v, const opxy::SampleBlock &b) {
    Bank bank;
    if (!bank_of(b.analysis, bank)) {
        for (u32 n = 0; n < opxy::block_frames; ++n)
            b.output[n] = 0;
        v.words = nullptr;
        for (u32 p = 0; p < kPartials; ++p)
            v.amp[p] = 0;
        spectral_ott::reset(v.ott);
        return;
    }
    bool retarget = v.words != bank.words;
    if (retarget) {
        v.words = bank.words;
        for (u32 p = 0; p < kPartials; ++p) {
            v.amp[p] = 0;
            v.ratio[p] = 0;
        }
        spectral_ott::reset(v.ott);
    }
    for (u32 k = 0; k < 4; ++k)
        if (v.controls[k] != b.parameters[k])
            retarget = true;
    if (retarget)
        for (u32 k = 0; k < 4; ++k)
            v.controls[k] = b.parameters[k];
    u32 highest = 0;
    for (u32 n = 0; n < opxy::block_frames; ++n) {
        b.output[n] = 0;
        if (b.pitch[n] > highest)
            highest = b.pitch[n];
    }
    // Reject a partial before phase multiplication can wrap. Fade the last
    // octave toward Nyquist; use the highest pitch in the entire block.
    const u32 safe = 0x7fffffffu / ((highest >> 16) + 1);
    const i32 pos = position_of(b.parameters[0]), smear = ctl(b.parameters[3]);
    const i32 stretch = spread_q15(b.parameters[1]) * 32768;
    const i32 focus = focus_log(b.parameters[2]), focus_wet = clamp(ctl(b.parameters[2]) * 8, 0, 32767);
    // Analysis words are immutable. Reuse the control-dependent spectrum;
    // ratio smoothing, amplitude ramps and pitch limits still run below.
    if (retarget)
        for (u32 p = 0; p < kPartials; ++p) {
            Target &target = v.target[p];
            i32 log, amp;
            spectrum_at(bank, p, pos, smear, log, amp);
            target.log = opxy::q31::multiply(log, stretch) * 2;
            target.ratio = exp2q16(target.log);
            target.amp = amp * focus_gain(target.log, focus, focus_wet) >> 15;
        }
    // #2677: one increment per block, from the block's middle pitch; the
    // phase still advances by exactly 64 of them (oscillator below).
    const i32 middle = static_cast<i32>(b.pitch[opxy::block_frames / 2] >> 1);
    for (u32 p = 0; p < kPartials; ++p) {
        const Target &target = v.target[p];
        const i32 wlog = target.log;
        const u32 wanted = target.ratio;
        u32 ratio = v.ratio[p];
        // ratio + (wanted - ratio) / 4, the division truncating toward zero, without a branch.
        const i32 change = static_cast<i32>(wanted) - static_cast<i32>(ratio);
        const u32 smoothed = static_cast<u32>(
            static_cast<i32>(ratio) + ((change + static_cast<i32>(static_cast<u32>(change >> 31) >> 30)) >> 2));
        ratio = ratio ? smoothed : wanted;
        v.ratio[p] = ratio;
        // Silent unless below the wrap limit and 10 octaves; fade the top octave.
        // (increment() is only used when audible, so it is made unconditionally.)
        const bool audible = (ratio < safe) & (highest != 0) & (wlog < 10 * 65536);
        i32 amp = target.amp;
        const u32 hzphase = increment(highest, ratio);
        if (__builtin_expect(hzphase > 0x60000000u, 0))
            amp = opxy::q31::multiply(amp, static_cast<i32>((0x80000000u - hzphase) << 2));
        amp = audible ? amp : 0;
        const i32 from = v.amp[p];
        v.amp[p] = amp;
        if (!(audible & ((from | amp) != 0)))
            continue;
        // Q31 frequency coefficient, ratio/1024. The phase error is <2048
        // units (<0.022 Hz).
        const i32 frequency = static_cast<i32>(ratio >= 67108864u ? 0x7fffffffu : ratio << 5);
        const u32 inc = static_cast<u32>(opxy::q31::multiply(middle, frequency)) << 11;
        // #2677: each partial is a two-multiply recurrence for the block instead of
        // an interpolated table read per sample: y[n+1] = 2 y[n] - y[n-1] - k y[n],
        // k = 4 sin^2(w/2) (Q29). It is seeded at the tracked phase with y[-1] made
        // from the same k, so seed rounding isn't amplified at low frequencies.
        // y runs at half scale (Q30) for headroom; sums are modulo 2^32.
        const u32 phase = v.phase[p];
        const i32 half = half_angle_sine(inc);
        const i32 k = opxy::q31::multiply(half, half);                 // sin^2 in Q31 = 4 sin^2(w/2) in Q29
        const i32 cw = (2147483647 - k) - k;                            // cos w
        const i32 sw = opxy::q31::multiply(half, sine(inc / 2 + 0x40000000u)) << 1;  // sin w
        const i32 s0 = sine(phase) >> 1, c0 = sine(phase + 0x40000000u) >> 1;
        const u32 y = static_cast<u32>(s0);
        const u32 prev = static_cast<u32>(opxy::q31::multiply(s0, cw) - opxy::q31::multiply(c0, sw));
        partial(b.output, y, y - prev, k, from * 65536, (amp - from) * 1024);
        v.phase[p] = phase + inc * opxy::block_frames;
    }
    bool recoefficient = !v.coefficients.attack;
    for (u32 k = 0; k < 4; ++k)
        if (v.ott_controls[k] != b.parameters[k + 4])
            recoefficient = true;
    if (recoefficient) {
        for (u32 k = 0; k < 4; ++k)
            v.ott_controls[k] = b.parameters[k + 4];
        const spectral_ott::Controls c = {b.parameters[4], b.parameters[5], b.parameters[6], b.parameters[7]};
        v.coefficients = spectral_ott::coefficients(c);
    }
    // partial() left every sample at half its Q31 value: process_block doubles it on read.
    spectral_ott::process_block<1>(v.ott, b.output, opxy::block_frames, v.coefficients);
}
} // namespace spectral
