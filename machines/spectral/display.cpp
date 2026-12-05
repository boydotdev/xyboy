#include "display.h"
#include "bank.h"
#include <opxy/dsp.hpp>
namespace spectral {
namespace {
// Header values written straight into the frame: header() of the label,
// i.e. its characters and zeros to header_capacity. v / 10 = v * 205 >> 11 for
// v <= 100; v = (c * 100 + 16383) / 32767 = (c * 100 + 16383) * 2097217 >> 36
// for 0 <= c <= 32767.
void percent(char *h, i32 word) {
    const u32 v = static_cast<u32>(opxy::q31::multiply(ctl(word) * 100 + 16383, 2097217) >> 5);
    const u32 tens = v * 205 >> 11, ones = v - tens * 10;
    for (u32 i = 0; i < opxy::draw::header_capacity; ++i)
        h[i] = 0;
    if (v == 100) {
        h[0] = '1';
        h[1] = '0';
        h[2] = '0';
        h[3] = '%';
    } else if (v >= 10) {
        h[0] = static_cast<char>('0' + tens);
        h[1] = static_cast<char>('0' + ones);
        h[2] = '%';
    } else {
        h[0] = static_cast<char>('0' + ones);
        h[1] = '%';
    }
}
void stretch_text(char *h, i32 word) {
    const i32 v = (spread_q15(word) * 10 + 16384) >> 15, tens = v * 205 >> 11;
    h[0] = static_cast<char>('0' + tens);
    h[1] = '.';
    h[2] = static_cast<char>('0' + v - tens * 10);
    h[3] = ':';
    h[4] = '1';
    h[5] = 0;
    h[6] = 0;
    h[7] = 0;
}
// Writes v (0..9999) then the unit into a cleared header.
void number(char *h, u32 v, const char *unit) {
    for (u32 i = 0; i < opxy::draw::header_capacity; ++i)
        h[i] = 0;
    char digits[4];
    u32 n = 0;
    do {
        const u32 q = v * 6554 >> 16;  // v / 10, exact for v < 16384
        digits[n++] = static_cast<char>('0' + v - q * 10);
        v = q;
    } while (v && n < 4);
    u32 at = 0;
    while (n)
        h[at++] = digits[--n];
    while (*unit)
        h[at++] = *unit++;
}
// Focus: the emphasis centre at the sample's C4, 80hz .. 99hz, .10k .. .99k, 1.0k .. 8.2k,
// "off" while the knob is fully left (focus_log and focus_wet of the audio).
void focus_text(char *h, i32 word) {
    if (ctl(word) <= 0) {
        number(h, 0, "");
        h[0] = 'o';
        h[1] = 'f';
        h[2] = 'f';
        return;
    }
    // C4 = 261.63 Hz: hz = ratio_q16 * 261.63 / 65536 = (ratio >> 4) * 4186 >> 16.
    const u32 hz = (exp2q16(focus_log(word)) >> 4) * 4186u >> 16;
    if (hz < 100) {
        number(h, hz, "hz");
    } else if (hz < 995) {  // ".10k" .. ".99k": three digits and "hz" overran the slot
        number(h, opxy::q31::multiply(static_cast<i32>(hz + 5), 214748365), "k");  // / 10, exact
        h[3] = h[2];
        h[2] = h[1];
        h[1] = h[0];
        h[0] = '.';
    } else {
        number(h, opxy::q31::multiply(static_cast<i32>(hz + 50), 21474837), "k");  // / 100, exact: "1.0k" .. "8.2k"
        h[3] = h[2];
        h[2] = h[1];
        h[1] = '.';
    }
}
// Time: the compressor's release, 12ms .. 99ms then .10s .. .40s (ott.h: 530 .. 17,640 samples).
void time_text(char *h, i32 word) {
    const u32 samples = 530 + (static_cast<u32>(ctl(word)) * 17110 >> 15);
    const u32 ms = opxy::q31::multiply(static_cast<i32>(samples * 10 + 220), 4869578);  // / 441, exact here
    if (ms < 100) {
        number(h, ms, "ms");
    } else {  // ".10s" .. ".40s", as Rupture: "400ms" overran the slot
        number(h, opxy::q31::multiply(static_cast<i32>(ms + 5), 214748365), "s");
        h[3] = h[2];
        h[2] = h[1];
        h[1] = h[0];
        h[0] = '.';
    }
}
void blank(opxy::draw::Text &t) {
    t.x = 0;
    t.y = 0;
    t.scale = opxy::draw::unit;
    __builtin_memset(t.chars, 0, sizeof t.chars);
}
// clamp(root(amp) * 3, 4, 100) for amp > 0, root being floor(sqrt). Every
// amp from 1156 = 34 * 34 up gives 100, so the search stops at 1156 and the
// 7-step loop becomes six unrolled, branch-free steps on 16-bit products.
i32 height_of(i32 amp) {
    const i32 a = amp < 1156 ? amp : 1156;
    i32 r = 0;
    for (i32 bit = 32; bit; bit >>= 1) {
        const i32 n = r + bit;
        r = static_cast<i16>(n) * static_cast<i16>(n) <= a ? n : r;
    }
    return clamp(r * 3, 4, 100);
}
void set_path(Frame &f, u32 path, u32 &key) {
    f.paths[path].key = ++key;
    if (!key)
        f.paths[path].key = ++key;
}
// clamp(70 + (log + 2 * 65536) / 1050, 54, 426) without a divide: n is cut to
// the span whose quotient is inside the clamp (-16800 and 373800 give -16 and
// 356), truncation toward zero becomes a floor by adding 1049 to negatives,
// and m / 1050 = m * 2045223 >> 31 is exact for 0 <= m <= 390600.
i32 x_of(i32 log) {
    const i32 n = clamp(static_cast<i32>(static_cast<u32>(log) + 2 * 65536), -16800, 373800);
    const i32 m = n + 16800 + (n >> 31 & 1049);
    return 54 + opxy::q31::multiply(m, 2045223);
}
// The time interpolation of at() for one position, shared by every partial.
struct Lane {
    const i32 *a, *z;
    i32 mix;
};
Lane lane_at(const Bank &b, i32 pos) {
    pos = clamp(pos, 0, 32767);
    const u32 t = pos == 32767 ? (b.frames - 1) * 32768 : static_cast<u32>(pos) * (b.frames - 1);
    const u32 f = t >> 15, next = f + 1 < b.frames ? f + 1 : f;
    return {pair(b, f, 0), pair(b, next, 0), static_cast<i32>(t & 32767)};
}
i32 lane_amp(const Lane &l, u32 p) {
    const i32 a = l.a[2 * p + 1];
    return a + ((l.z[2 * p + 1] - a) * l.mix >> 15);
}
} // namespace
void display_reset(DisplayState &s) { s = DisplayState(); }
void display(DisplayState &s, const opxy::draw::Input &in, const opxy::draw::SampleInput &sample, Frame &f) {
    using namespace opxy::draw;
    // Notes are a gesture: a spring (40 rad/s, damping 0.55, ~13 % overshoot, settled
    // in ~200 ms) pulls the rack toward held (1.0) or rest (0), semi-implicit Euler in
    // 4 ms steps: u += w^2 dt^2 (target - x) - 2 z w dt u; x += u. A new note while
    // held kicks it again. The rack grows 8 % and the tip dots light with it.
    // Reduced motion: no spring, the true pose (lit only while a note is held).
    const bool hit = in.note_serial != s.serial;
    s.serial = in.note_serial;
    const i32 target = in.held_notes && in.held_notes <= 128 ? 32768 : 0;
    if (in.reduced_motion) {
        s.glow = target;
        s.speed = 0;
    } else {
        if (hit && target)
            s.speed += s.glow > 16384 ? 2400 : 0;
        for (i32 steps = (clamp(in.elapsed, 1, 100) + 2) >> 2; steps > 0; --steps) {
            s.speed += ((target - s.glow) * 839 >> 15) - (s.speed * 5767 >> 15);
            s.glow += s.speed;
        }
        if (abs32(target - s.glow) < 16 && abs32(s.speed) < 16) {
            s.glow = target;
            s.speed = 0;
        }
    }
    for (u32 n = 0; n < Frame::node_count; ++n)
        hide(f, n);
    // Text slots 0 and 1 are always written below; 2 only without a sample.
    blank(f.texts[2]);
    blank(f.texts[3]);
    for (u32 n = 0; n < 4; ++n) {
        const u32 slot = in.shown[n] < 8 ? in.shown[n] : n;
        if (slot == 1)
            stretch_text(f.header[n], in.slots[slot]);
        else if (slot == 2)
            focus_text(f.header[n], in.slots[slot]);
        else if (slot == 7)
            time_text(f.header[n], in.slots[slot]);
        else
            percent(f.header[n], in.slots[slot]);
    }
    Bank bank{};
    const bool ready = sample.status == sample_ready && bank_of(&sample.analysis, bank);
    text(f, 0, 24 * unit, 31 * unit, unit, sample.name[0] ? sample.name : ready ? "SPECTRAL" : "NO SAMPLE");
    if (!ready) {
        const char *msg = sample.status == sample_none      ? "SHIFT + SAMPLE TO LOAD"
                          : sample.status == sample_pending ? "ANALYSING SPECTRUM"
                                                            : "NO AUDIO / NO CACHE ROOM";
        text(f, 1, 82 * unit, 116 * unit, unit, msg);
        text(f, 2, 92 * unit, 146 * unit, unit, "TRY A TONAL PERCUSSION");
        for (u32 path = 0; path < 2; ++path) {
            for (u32 n = 0; n < 64; ++n)
                f.paths[path].points[n] = {0, 0};
            set_path(f, path, s.key);
        }
        return;
    }
    // One object: a rack of spectral tines. Their positions and heights use
    // exactly the warped frequencies, time interpolation and focus of audio.
    const i32 pos = position_of(in.slots[0]), smear = ctl(in.slots[3]);
    const i32 spring = clamp(s.glow, -8192, 49152);
    const i32 pulse = spring * 650 >> 15, grow = spring * 2621 >> 15;  // 650 lit, 8 % taller
    // spectrum_at() for every partial, its time interpolation done once.
    const i32 radius_t = smear >> 2;
    const Lane centre = lane_at(bank, pos), early = lane_at(bank, pos - radius_t), late = lane_at(bank, pos + radius_t);
    const i32 spread = spread_q15(in.slots[1]) * 32768;
    const i32 focus = focus_log(in.slots[2]), wet = clamp(ctl(in.slots[2]) * 8, 0, 32767);
    const i32 glow_base = 600 + pulse / 4;
    for (u32 p = 0; p < kPartials; ++p) {
        const i32 *a = centre.a + 2 * p, *z = centre.z + 2 * p;
        const i32 log = a[0] + opxy::q31::multiply(z[0] - a[0], centre.mix * 65536);
        i32 amp = a[1] + ((z[1] - a[1]) * centre.mix >> 15);
        if (radius_t)
            amp = (2 * amp + lane_amp(early, p) + lane_amp(late, p)) / 4;
        const i32 wlog = opxy::q31::multiply(log, spread) * 2;
        amp = amp * focus_gain(wlog, focus, wet) >> 15;
        if (amp > 0) {
            const i32 x = x_of(wlog), rest = height_of(amp),
                      height = opxy::dsp::min(rest + (rest * grow >> 15), 100);  // node scale <= 2 units
            const i32 y = 151 - height;
            // height * unit / 50 = height * 5243 >> 8 for 3 <= height <= 100;
            // amp / 12 = amp * 1431655766 >> 34 for every positive amp.
            place(f, 2 + p, x * unit, y * unit, height * 5243 >> 8, 0, fill_and_stroke);
            if (pulse > 10)
                place(f, 18 + p, x * unit, (y - 3) * unit, glow_base + (opxy::q31::multiply(amp, 1431655766) >> 3), 2,
                      fill_and_stroke);
        }
    }
    // A spectral focus collar, distinct from time Position's bottom rail.
    const i32 fx = x_of(focus_log(in.slots[2]));
    if (ctl(in.slots[2]) > 0)
        place(f, 34, fx * unit, 104 * unit, unit, 1, stroke);
    // Fixed bottom time rail shows a truthful source amplitude contour.
    // frame = n * (frames - 1) / 31 = n * (frames - 1) * 4229 >> 17 (products
    // up to 31 * 95); total / 900 = total * 1221679587 >> 40 below 2^30.
    static const signed char rail_x[32] = {-60, -57, -53, -49, -45, -41, -37, -33, -30, -26, -22,
                                           -18, -14, -10, -6,  -2,  1,   5,   9,   13,  17,  21,
                                           25,  29,  32,  36,  40,  44,  48,  52,  56,  60};
    const i32 last = static_cast<i32>(bank.frames) - 1;
    i32 reach = 0;  // n * (frames - 1)
    for (u32 n = 0; n < 32; ++n, reach += last) {
        u32 total = 0;
        const u32 frame = static_cast<u32>(static_cast<i16>(reach) * 4229) >> 17;
        const i32 *amps = pair(bank, frame, 0) + 1;
        for (u32 p = 0; p < kPartials; ++p)
            total += static_cast<u32>(amps[2 * p]);
        const u32 level = total < (1u << 30)
                              ? static_cast<u32>(opxy::q31::multiply(static_cast<i32>(total), 1221679587) >> 9)
                              : total / 900;
        const i32 x = rail_x[n] * unit, y = -static_cast<i32>(level) * unit;
        f.paths[0].points[n] = {x, y};
        f.paths[0].points[63 - n] = {x, y + 256};
    }
    set_path(f, 0, s.key);
    place(f, 0, 240 * unit, 184 * unit, 2 * unit, 1, stroke);
    // pos * 240 / 32767 and smear * 30 / 32767, exact for 0..32767.
    const i32 px = 120 + (opxy::q31::multiply(pos * 240, 8388865) >> 7);
    place(f, 35, px * unit, 181 * unit, unit, 2, stroke);
    const i32 radius = (opxy::q31::multiply(smear * 30, 524305) >> 3) * 2;  // the +-25 % reach on the 240 px rail
    place(f, 36, (px - radius) * unit, 180 * unit, unit, 1, stroke);
    place(f, 37, (px + radius) * unit, 180 * unit, unit, 1, stroke);
    // Alternate bank reveals three compressor clamps: amount, upward lift,
    // downward squeeze and response time. These are settings, not GR meters:
    // the GUI has no audio-envelope telemetry.
    bool alt = false;
    for (u32 n = 0; n < 4; ++n)
        alt |= in.shown[n] >= 4;
    if (alt) {
        const i32 wet = ctl(in.slots[4]), up = ctl(in.slots[5]), down = ctl(in.slots[6]), time = ctl(in.slots[7]);
        // v * 30 / 32767 and v * 24 / 32767, exact for 0 <= v <= 32767.
        const i32 top = 73 + (opxy::q31::multiply((down * wet >> 15) * 30, 524305) >> 3);
        const i32 bottom = 148 - (opxy::q31::multiply((up * wet >> 15) * 24, 262153) >> 2);
        for (u32 b = 0; b < 3; ++b) {
            const i32 x = 166 + 74 * b;
            place(f, 38 + b * 2, x * unit, top * unit, unit, 3, stroke);
            place(f, 39 + b * 2, x * unit, bottom * unit, unit, 3, stroke);
        }
        // The release wedge: a slope from 24 px down to the base whose length follows
        // log(release), 8 px at 12 ms to 56 px at 400 ms (ott.h: 530 .. 17,640 samples,
        // 5.06 octaves), then the base out to 63 px. The outline runs out on even x
        // and back on odd x, 2 px apart, so it closes on itself.
        const u32 samples = 530 + (static_cast<u32>(time) * 17110 >> 15);
        const i32 octaves = log2q16(samples << 7) - log2q16(530u << 7);  // 0 .. 331,4xx
        const i32 length = 8 + opxy::q31::multiply(octaves * 48, 6479);  // 48 / 331,447 in Q31
        // 24 (length - x) / length = 24 (length - x) * ceil(2^31 / length) >> 31, exact here.
        const i32 k = 0x7fffffff / length + 1;
        for (u32 n = 0; n < 32; ++n) {
            const i32 x = 2 * static_cast<i32>(n);
            const i32 y = x < length ? -opxy::q31::multiply(24 * (length - x), k) : 0;
            f.paths[1].points[n] = {(x - 30) * unit, y * unit};
            const i32 xb = x + 1, yb = xb < length ? -opxy::q31::multiply(24 * (length - xb), k) : 0;
            f.paths[1].points[63 - n] = {(xb - 30) * unit, yb * unit};
        }
        set_path(f, 1, s.key);
        place(f, 1, 403 * unit, 142 * unit, unit, 3, stroke);
        text(f, 1, 104 * unit, 210 * unit, unit, "OTT: LIFT / SQUEEZE");
    } else {
        for (u32 n = 0; n < 64; ++n)
            f.paths[1].points[n] = {0, 0};
        set_path(f, 1, s.key);
        text(f, 1, 105 * unit, 210 * unit, unit, "M4 > POSITION TO SCAN");
    }
}
} // namespace spectral
