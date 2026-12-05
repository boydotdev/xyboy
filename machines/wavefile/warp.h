#pragma once
#include "bank.h"

// The Warp knob: one amount, 0..1, applied the way the table's warp mode says
// (chosen per table in the builder). Each mode reshapes the read phase (where
// in the frame each output sample comes from) or the sample read there, like
// Serum's warp modes. Amount 0 is always the plain table. Shared by the sound
// (engine.cpp) and the screen (display.cpp), so what you see is what plays.
namespace wavestack {

struct WarpSetup {
    u32 mode;
    i32 amount;   // Q15, 0..32767
    u32 a, b, c;  // the mode's per-block constants: breakpoints, ratios, Q12 reciprocals
    u32 speed;    // Q12: how much faster than the note the warped cycle reads at its quickest,
                  // so the oscillator reads a mip level with fewer harmonics
};

// Per block: the mode's constants. Divisions happen here, never per sample.
inline WarpSetup warp_setup(u32 mode, i32 amount) {
    WarpSetup w = {mode, amount < 0 ? 0 : amount > 32767 ? 32767 : amount, 0, 0, 0, 4096};
    if (!w.amount || mode >= kWarpModes) {
        w.mode = bend;  // bend at 0 is exactly the plain table
        w.amount = 0;
        return w;
    }
    const u32 amt = static_cast<u32>(w.amount);
    switch (mode) {
    case bend:
        // Read phase x' = x (1 - w + w|x|) about the cycle's centre: the middle of
        // the frame stretches, its ends squeeze.
        w.speed = 4096 + (amt >> 3);
        break;
    case sync:
    case formant:
        // Hard sync: the frame restarts up to 8 times per note cycle. Formant fades a
        // window over each note cycle, so the restarts are soft: a moving formant.
        // Sync reaches 8 cycles per note cycle; formant 4 (two octaves of formant shift).
        w.a = 4096 + (mode == sync ? amt * 7 >> 3 : amt * 3 >> 3);  // the ratio, Q12
        w.b = amt * 4 > 32767 ? 32767 : amt * 4;  // the window's depth, full a quarter of the way
        w.speed = w.a;
        break;
    case pwm:
        // The whole frame squeezes into the first L of the cycle (down to 5 %); then silence.
        w.a = 0xffffffffu - ((amt * 31130u >> 15) << 17);
        w.b = 0xffffffffu / ((w.a >> 12) + 1);  // Q12: 2^32 / L
        w.speed = w.b;
        break;
    case mirror:
        // Forward through the frame over the first A of the cycle (down to half),
        // then backwards through it over the rest.
        w.a = 0xffffffffu - (amt << 16);
        w.b = 0xffffffffu / ((w.a >> 12) + 1);
        w.c = 0xffffffffu / (((~w.a) >> 12) + 1);
        w.speed = w.b;
        break;
    case asym:
        // The frame's first half plays in the first D of the cycle (down to 5 %), its
        // second half in the rest: a phase-distortion lean.
        w.a = 0x80000000u - ((amt * 29491u >> 15) << 16);
        w.b = 0x7fffffffu / ((w.a >> 12) + 1);
        w.c = 0x7fffffffu / (((0xffffffffu - w.a) >> 12) + 1);
        w.speed = w.b > 8192 ? 8192 : w.b;  // the squeezed half may alias rather than dull the rest
        break;
    case flip:
        w.a = 0xffffffffu - (amt << 16);  // the cycle inverts from A to its end (from half way at full)
        break;
    case quantize:
        w.a = 10 - (amt * 7 >> 15);  // the read phase snaps to 2^a steps per cycle: 1024 down to 8
        break;
    case fm:
        // Phase modulation by a sine at the note's pitch (Serum's FM from B, with B a
        // sine): up to a quarter cycle each way, so the read speeds up to 1 + pi/2 times.
        w.speed = 4096 + (amt * 6434 >> 15);
        break;
    case fold:
        w.a = 32767 + amt * 3;  // gain into the wavefolder, Q15: 1 to 4
        break;
    }
    return w;
}

// The read phase for the cycle phase p.
template <u32 Mode>
inline u32 warp_phase(const WarpSetup& w, u32 p) {
    if (Mode == bend) {
        // x = p - 1/2 (signed); returns x - 2 (x >> 16) d + 1/2 = p - 2 (x >> 16) d, with
        // d = amount (1 - |x|): 16 x 16 products only (amount (32768 - m) = amount (32767 - m)
        // + amount; 32767 - m >= -1 and d <= 32767 fit 16 bits), and no branch.
        const i32 h = static_cast<i16>(static_cast<u16>((p >> 16) ^ 0x8000u));  // Q15, -32768..32767
        const i32 magnitude = h < 0 ? -h : h;                       // |x|, Q15
        const i32 d = (mul16(w.amount, 32767 - magnitude) + w.amount) >> 15;
        return p - static_cast<u32>(mul16(h, d) * 2);
    }
    if (Mode == sync || Mode == formant) return static_cast<u32>(mul32(static_cast<i32>(p >> 12), static_cast<i32>(w.a)));
    if (Mode == pwm) return p < w.a ? static_cast<u32>(mul32(static_cast<i32>(p >> 12), static_cast<i32>(w.b))) : 0;
    if (Mode == mirror || Mode == asym) {
        // One product for either part: from the part's start, at its ratio (selected,
        // not branched). Mirror's second part runs backwards; asym's starts half way.
        const bool first = p < w.a;
        u32 from = p - w.a, ratio = w.c;
        if (first) from = p, ratio = w.b;
        const u32 read = static_cast<u32>(mul32(static_cast<i32>(from >> 12), static_cast<i32>(ratio)));
        if (Mode == mirror) return first ? read : 0u - read;
        return first ? read : 0x80000000u + read;
    }
    if (Mode == quantize) return p & ~((1u << (32 - w.a)) - 1);
    if (Mode == fm) {
        const i32 x = static_cast<i16>(static_cast<u16>(p >> 16));     // the cycle, -0.5..0.5, Q16
        // x (32768 - |x|) as x (32767 - |x|) + x: a 16 x 16 product (32767 - |x| >= -1).
        const i32 sine = (mul16(x, 32767 - (x < 0 ? -x : x)) + x) >> 13;  // a parabolic sine, Q15
        return p + static_cast<u32>(sine * w.amount);                  // up to a quarter cycle (Q32)
    }
    return p;
}

// The sample read at that phase (Q15), finished for the cycle phase p.
template <u32 Mode>
inline i32 warp_sample(const WarpSetup& w, u32 p, i32 s) {
    if (Mode == formant) {
        // Every factor fits 16 bits: q and 32767 - q, the window (<= 32766) and
        // 32767 - window, the depth, and the gain 32767 - (...) >= 1.
        const i32 q = static_cast<i32>(p >> 17);             // the note cycle, Q15
        const i32 window = mul16(q, 32767 - q) >> 13;        // a parabola: 0 at the ends, 1 in the middle
        const i32 depth = static_cast<i32>(w.b);
        return mul16(s, 32767 - (mul16(32767 - window, depth) >> 15)) >> 15;
    }
    if (Mode == pwm) return p < w.a ? s : 0;
    if (Mode == flip) return p < w.a ? s : -s;
    if (Mode == fold) {
        const i32 y = mul16(s, static_cast<i32>(w.a >> 2)) >> 13;  // s x gain, up to 4x full scale
        const i32 t = (y + 32768) & 131071;                       // a triangle fold, period 4x full scale
        return min32(t, 131071 - t) - 32768;                      // the falling half where t >= 65536
    }
    return s;
}

// Runtime dispatch for the screen, which draws a few hundred points a frame.
inline u32 warp_phase_any(const WarpSetup& w, u32 p) {
    switch (w.mode) {
    case bend: return warp_phase<bend>(w, p);
    case sync: return warp_phase<sync>(w, p);
    case formant: return warp_phase<formant>(w, p);
    case pwm: return warp_phase<pwm>(w, p);
    case mirror: return warp_phase<mirror>(w, p);
    case asym: return warp_phase<asym>(w, p);
    case quantize: return warp_phase<quantize>(w, p);
    case fm: return warp_phase<fm>(w, p);
    default: return p;
    }
}
inline i32 warp_sample_any(const WarpSetup& w, u32 p, i32 s) {
    switch (w.mode) {
    case formant: return warp_sample<formant>(w, p, s);
    case pwm: return warp_sample<pwm>(w, p, s);
    case flip: return warp_sample<flip>(w, p, s);
    case fold: return warp_sample<fold>(w, p, s);
    default: return s;
    }
}
}
