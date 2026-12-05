#pragma once
#include <opxy/draw.hpp>
#include <opxy/q31.hpp>

// The Maul/Rupture family pieces, drawn the same way on both screens
// (docs/screens/README.md, "Maul/Rupture family"). Maul owns this file;
// Rupture copies it verbatim and renames the namespace. Display code only.
//
//   press   the two-band squash: two grey brackets either side of the hero,
//           closing in with the dirt knob and grabbing on each note
//   slab    the clean sub: a calm light capsule under the hero, as thick as
//           the sub is loud, grey while silent; it never jolts or heats
//   embers  heat/drive: orange dots on the hero's stress points, as big as
//           the drive, flaring with the note's contour (orange means heat only)
//   jolt    the note-reset impact: the hero kicked down by the voice's own
//           transient on a spring (one light overshoot, settled in ~150 ms)
//   strip   the note-reset contour drawn under everything, as long as its
//           time knob, with a playhead riding it while a note sounds
//
// Palette roles: light #F0F0F0 (hero, slab sounding, playhead), grey
// #8A8A8A (press, slab silent, strip, dots), orange #FF6A1F (embers).
namespace rupture {
namespace {
using opxy::i32;
using opxy::u32;

namespace family {
const i32 unit = opxy::draw::unit;
// Layout, pixels: the slab's centre line and half length, the strip's base line and height.
const i32 kSlabY = 178, kSlabHalf = 84, kStripY = 212, kStripHeight = 16;

inline i32 clampi(i32 v, i32 lo, i32 hi) { return v < lo ? lo : v > hi ? hi : v; }
inline i32 absi(i32 v) { return v < 0 ? -v : v; }
// 1 - u^2 for u in -1..1 (Q15), Q15: a curve that comes to a point at its ends.
inline i32 lens(i32 u) {
    const i32 a = clampi(absi(u), 0, 32768);
    return 32767 - (a * a >> 15);
}
// The public drawing sine's exact Q10 table and interpolation. Fold an already
// normalized angle without a second modulo, and divide the bounded 0..900
// degree numerator (and <=162 interpolation numerator) by ten with Q31. For
// these bounds ceil(2^31/10) gives the exact quotient, with no correction.
inline i32 sine(i32 tenths) {
    if (tenths < 0 || tenths >= 3600) {
        tenths %= 3600;
        if (tenths < 0) tenths += 3600;
    }
    const bool negative = tenths >= 1800;
    if (negative) tenths -= 1800;
    if (tenths > 900) tenths = 1800 - tenths;
    const i32 degree = opxy::q31::multiply(tenths, 214748365);
    const i32 fraction = tenths - degree * 10;
    const i32 low = opxy::draw::sine_q10[degree];
    const i32 high = opxy::draw::sine_q10[degree < 90 ? degree + 1 : 90];
    const i32 value = low + opxy::q31::multiply((high - low) * fraction, 214748365);
    return negative ? -value : value;
}
// floor(sqrt(i) * 65536), built with integer square roots of i << 32.
const i32 kRootQ16[257] = {
    0, 65536, 92681, 113511, 131072, 146542, 160529, 173391,
    185363, 196608, 207243, 217358, 227023, 236293, 245213, 253819,
    262144, 270211, 278045, 285664, 293085, 300323, 307391, 314299,
    321059, 327680, 334169, 340535, 346783, 352922, 358955, 364889,
    370727, 376475, 382137, 387716, 393216, 398639, 403991, 409272,
    414486, 419635, 424721, 429748, 434716, 439628, 444486, 449292,
    454046, 458752, 463409, 468020, 472586, 477109, 481589, 486027,
    490426, 494785, 499107, 503391, 507639, 511852, 516030, 520175,
    524288, 528368, 532416, 536435, 540423, 544382, 548313, 552216,
    556091, 559939, 563761, 567558, 571329, 575076, 578798, 582496,
    586171, 589824, 593453, 597061, 600647, 604212, 607755, 611279,
    614782, 618265, 621729, 625173, 628599, 632006, 635395, 638765,
    642119, 645454, 648773, 652074, 655360, 658628, 661881, 665117,
    668338, 671544, 674734, 677909, 681070, 684215, 687347, 690464,
    693567, 696657, 699733, 702795, 705844, 708880, 711903, 714913,
    717910, 720896, 723868, 726829, 729778, 732714, 735639, 738553,
    741455, 744345, 747225, 750093, 752951, 755798, 758634, 761459,
    764274, 767079, 769873, 772658, 775432, 778196, 780951, 783696,
    786432, 789157, 791874, 794581, 797279, 799968, 802648, 805319,
    807982, 810635, 813280, 815916, 818544, 821163, 823774, 826377,
    828972, 831558, 834137, 836707, 839270, 841825, 844372, 846911,
    849443, 851968, 854484, 856994, 859496, 861991, 864479, 866959,
    869433, 871899, 874359, 876811, 879257, 881696, 884128, 886554,
    888973, 891385, 893791, 896191, 898584, 900971, 903351, 905725,
    908093, 910455, 912810, 915160, 917504, 919841, 922173, 924499,
    926819, 929133, 931441, 933744, 936041, 938332, 940618, 942898,
    945173, 947442, 949706, 951965, 954218, 956466, 958709, 960946,
    963178, 965405, 967627, 969844, 972055, 974262, 976464, 978661,
    980853, 983040, 985222, 987399, 989571, 991739, 993902, 996060,
    998214, 1000363, 1002508, 1004647, 1006783, 1008913, 1011040, 1013161,
    1015279, 1017392, 1019500, 1021605, 1023705, 1025800, 1027891, 1029979,
    1032061, 1034140, 1036215, 1038285, 1040351, 1042413, 1044471, 1046525,
    1048576
};
// Integer square root. Normalize to 64..255 plus a fraction, interpolate a
// lower bound between the Q16 roots, then correct with integer square tests.
// Concavity and Q16 truncation bound the underestimate below two root units
// across the u32 range. No approximate result escapes the correction.
// (Rupture's screen draws its own slab and never calls it.)
__attribute__((unused)) u32 root(u32 x) {
    if (x < 256) return static_cast<u32>(kRootQ16[x]) >> 16;
    u32 high = x, shift = 0;
    if (high >= 65536) { high >>= 16; shift = 16; }
    if (high >= 256) { high >>= 8; shift += 8; }
    if (high < 16) { shift -= 4; high = x >> shift; }
    if (high < 64) { shift -= 2; high = x >> shift; }
    const i32 fraction = static_cast<i32>((x - (high << shift)) << (31 - shift));
    const i32 low = kRootQ16[high], delta = kRootQ16[high + 1] - low;
    u32 r = static_cast<u32>(low + opxy::q31::multiply(delta, fraction)) >> (16 - shift / 2);
    while (r < 65535 && (r + 1) * (r + 1) <= x) ++r;
    return r;
}
// A path point from screen pixels (Q10) relative to a scale-2 node.
template <class P>
inline void put(P& path, u32 i, i32 x, i32 y) {
    const i32 e = opxy::draw::path_extent * unit;
    path.points[i].x = clampi(x >> 1, -e, e);
    path.points[i].y = clampi(y >> 1, -e, e);
}

// The impact. Kick on a note start with the transient's speed (Q10 px/s);
// the kick replaces the speed, so a fast arp never piles up. Then step every
// frame by elapsed (Q10 s): a spring at 40 rad/s, damping 0.55, in steps of
// at most 9 ms. Returns the drop (Q10 px, down is positive).
inline void jolt_kick(i32& speed, i32 kick) { speed = kick; }
inline i32 jolt_step(i32& drop, i32& speed, i32 elapsed) {
    for (i32 left = elapsed; left > 0; left -= 9) {
        const i32 dt = left < 9 ? left : 9;
        speed += (-1600 * drop - 44 * speed) / 64 * dt / 16;
        drop += speed * dt >> 10;
    }
    if (speed > -64 && speed < 64 && drop > -64 && drop < 64) drop = speed = 0;
    return clampi(drop, -12 * unit, 16 * unit);
}

// The press: brackets `reach` (Q10 px) either side of x at y. The dirt knob
// (0..65535) closes them 20 px; `grab` (Q10 px) adds the note's squeeze.
// Grab on a note with press_grab, release it every frame with press_release.
inline i32 press_grab(u32 dirt) { return 5 * unit + static_cast<i32>(dirt >> 6) * 7; }  // 5..12 px
inline void press_release(i32& grab, i32 elapsed) { grab -= grab * elapsed / (elapsed + 92); }  // ~90 ms
template <class F>
inline void press(F& frame, u32 node, i32 x, i32 y, i32 reach, u32 dirt, i32 grab, u32 shade) {
    using namespace opxy::draw;
    const i32 r = reach - static_cast<i32>(dirt >> 6) * 20 - grab;
    place(frame, node, x - r, y, unit, shade, fill_and_stroke);
    place(frame, node + 1, x + r, y, unit, shade, fill_and_stroke);
    turn(frame, node + 1, rotation(1800));
}

// sqrt(4*row*(31-row))/31, rounded down in Q31: a circle's chord
// at each ideal row. Rounded pixel rows are corrected with exact square tests.
const i32 kSlabChord[16] = {
    0, 758854990, 1055145045, 1269807273, 1439826111, 1579682633, 1696851344, 1795778667,
    1879347449, 1949533770, 2007741587, 2054989029, 2092018838, 2119366650, 2137404138, 2146366039
};
// The slab: a capsule 2 x kSlabHalf long, 1.5 .. 12.5 px thick with the sub
// knob (0..65535), drawn as 32 close rows of a scale-2 stroked path.
template <class F>
__attribute__((noinline)) void slab(F& frame, u32 node, u32 sub, bool sounding, u32 lit, u32 quiet) {
    const i32 thick = 3 * unit / 2 + static_cast<i32>(sub >> 6) * 11;
    auto& path = frame.paths[node];
    const i32 radius = thick / 2;
    // Frames persist. The last point's y is exactly radius (no clamping here).
    // Thickness grows by 11 per Sub step, so radius uniquely identifies its
    // geometry. A reset clears path keys and always rebuilds the whole path.
    if (!path.key || path.points[63].y != radius) {
        // ceil(2^31/31) is exact for these nonnegative numerators (<400000).
        for (u32 row = 0; row < 16; ++row) {
            const i32 y = opxy::q31::multiply(thick * static_cast<i32>(row), 69273667), d = y - radius;
            // The row estimate is within three chord units at every thickness.
            // Correct it exactly, then correct the partner (|d| differs by <=1).
            const i32 first_square = clampi(radius * radius - d * d, 0, radius * radius);
            i32 chord = opxy::q31::multiply(radius, kSlabChord[row]);
            while (chord * chord > first_square) --chord;
            while ((chord + 1) * (chord + 1) <= first_square) ++chord;
            const i32 x = kSlabHalf * unit - radius + chord;
            const i32 dir = row & 1 ? -1 : 1;
            // Half length <=84 px and thickness <12.5 px: scale-2 points
            // already fit +/-64 px, so there is no saturation to perform.
            path.points[2 * row].x = -dir * x >> 1;
            path.points[2 * row + 1].x = dir * x >> 1;
            path.points[2 * row].y = path.points[2 * row + 1].y = y >> 1;
            const u32 other = 31 - row;
            const i32 oy = opxy::q31::multiply(thick * static_cast<i32>(other), 69273667), od = oy - radius;
            const i32 square = clampi(radius * radius - od * od, 0, radius * radius);
            while (chord * chord > square) --chord;
            while ((chord + 1) * (chord + 1) <= square) ++chord;
            const i32 ox = kSlabHalf * unit - radius + chord;
            path.points[2 * other].x = dir * ox >> 1;
            path.points[2 * other + 1].x = -dir * ox >> 1;
            path.points[2 * other].y = path.points[2 * other + 1].y = oy >> 1;
        }
    }
    opxy::draw::place(frame, node, 240 * unit, kSlabY * unit, 2 * unit, sounding ? lit : quiet, opxy::draw::stroke);
}

// Embers' node scale (artwork r = 4 px): 1.2 .. 3 px with the drive knob
// (0..65535), flaring with the contour (Q15) as a fold or strike opens. 0 = hide.
inline i32 ember_scale(u32 drive, i32 contour) {
    if (drive < 1024) return 0;
    const i32 r = static_cast<i32>(drive >> 6) * (19661 + (13107 * clampi(contour, 0, 32767) >> 15)) >> 15;
    return unit * 3 / 10 + r * 9 / 20;
}

// The playhead's place (Q10 px on screen) for a strip `length` long, at `at`
// (0..65536 of the contour) and height `now` (Q15) while live, else parked at the start.
inline void strip_head(i32 length, i32 at, i32 now, bool live, i32& x, i32& y) {
    at = clampi(at, 0, 65536);
    x = 240 * unit + (live ? -length / 2 + (length >> 6) * (at >> 4) / 64 : -length / 2);
    y = kStripY * unit - (live ? (kStripHeight * unit) * (clampi(now, 0, 32767) >> 3) >> 12 : 0);
}

// The strip: a 33-point contour (Q15) over `length` (Q10 px) on the strip's
// base line, closed along it; and the playhead at `at` (0..65536 of the
// contour) and height `now` (Q15) while live, parked at the start otherwise.
template <class F>
inline void strip(F& frame, u32 node, u32 head, const i32* contour, i32 length, i32 at, i32 now, bool live,
                  u32 line, u32 lit, u32 quiet, bool rebuild = true) {
    using namespace opxy::draw;
    auto& path = frame.paths[node];
    if (rebuild) {
        // Length is 40..256 px and height <=16 px. At scale 2 every point
        // fits the path extent, so its coordinates need no saturation.
        // Combining the two floor shifts keeps the half-width's rounding:
        // floor((floor(length*k/32) - floor(length/2))/2).
        i32 x = -(length >> 1) * 32;
        for (u32 k = 0; k <= 32; ++k, x += length) {
            path.points[k].x = x >> 6;
            path.points[k].y = -(contour[k] >> 3) * 2;  // height 16, scale 2
        }
        for (u32 k = 31; k >= 1; --k) {
            path.points[64 - k].x = path.points[k].x;
            path.points[64 - k].y = 0;
        }
    }
    place(frame, node, 240 * unit, kStripY * unit, 2 * unit, line, stroke);
    i32 x, y;
    strip_head(length, at, now, live, x, y);
    place(frame, head, x, y, unit, live ? lit : quiet, fill_and_stroke);
}

// Exact u32 division by ten. Halving first keeps the multiply's input
// nonnegative; floor(2^31/5) undershoots by at most one quotient unit.
u32 tenth(u32 value) {
    const u32 q = static_cast<u32>(opxy::q31::multiply(static_cast<i32>(value >> 1), 429496729));
    return q + (value - q * 10 >= 10);
}
// Header text: a number and suffix ("12db", "50%"), or tenths ("2.4", "1.5s").
inline void number(char* out, u32 capacity, u32 value, const char* suffix) {
    char text[8];
    u32 n = 0, d = 0;
    char digits[6];
    do {
        const u32 q = tenth(value);
        digits[d++] = static_cast<char>('0' + value - q * 10);
        value = q;
    } while (value && d < 5);
    while (d && n < 7) text[n++] = digits[--d];
    while (*suffix && n < 7) text[n++] = *suffix++;
    text[n] = 0;
    opxy::draw::copy(out, capacity, text);
}
inline void tenths(char* out, u32 capacity, u32 t, const char* suffix) {
    char text[8] = {0};
    u32 n = 0;
    u32 tens = tenth(t);
    const u32 ones = t - tens * 10;
    if (t >= 100) {
        const u32 hundreds = tenth(tens);
        text[n++] = static_cast<char>('0' + hundreds - tenth(hundreds) * 10);
        tens -= hundreds * 10;
    }
    text[n++] = static_cast<char>('0' + tens);
    text[n++] = '.';
    text[n++] = static_cast<char>('0' + ones);
    while (*suffix && n < 7) text[n++] = *suffix++;
    text[n] = 0;
    opxy::draw::copy(out, capacity, text);
}
// A time as "40ms" .. "99ms", ".10s" .. ".99s", then "1.0s" .. "2.0s". A value gets about
// 55 px of the device's 20 px header font: "196ms" ran into the next title on the
// OP-XY (task 2700), so three-digit milliseconds read as hundredths of a second.
inline void duration(char* out, u32 capacity, u32 ms) {
    if (ms >= 995) tenths(out, capacity, tenth(tenth(ms + 50)), "s");
    else if (ms >= 100) {
        const u32 h = tenth(ms + 5), tens = tenth(h);  // hundredths, 10 .. 99
        const char text[5] = {'.', static_cast<char>('0' + tens), static_cast<char>('0' + h - tens * 10), 's', 0};
        opxy::draw::copy(out, capacity, text);
    } else number(out, capacity, ms, "ms");
}
}
}
}
