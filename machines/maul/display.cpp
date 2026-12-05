#include "display.h"
#include "family.h"
#include "shape.h"

// Maul's screen: Feed Me's stage rig. A ring of lavender LED panels seen from
// the floor, a wide U whose ends leave the screen at the top, cut into
// interlocking fangs by a dark zigzag truss, and two angry amber eye wedges
// hanging in the U's cup. No head, no lips.
//
// The voice speaks through two formants placed by formants(jaw, open, throat).
// The rig draws those arguments, one knob each: Jaw is the vowel (its F2
// spreads the U, idle too; its F1 parts the truss as the contour opens the
// jaw, so the fangs pull apart), and Throat is the rig's size (a longer
// throat, lower formants, a bigger face).
//
// The fangs are the growl. Bite's PM index (with the contour's share, as the
// voice opens it) sets their length, which is the band's depth; Ratio sets
// how many. Crush adds square flecks (2 to 16 px) and at most two pixels of shake
// while sounding, following the contour. The eyes are the attitude: Bite slants them
// from wary to furious (furrowing with each note's bite), Crush narrows them
// from its first dB, each note opens them, and they blink while the rig is
// silent. Under the rig the clean sub is a calm slab, as thick as Sub is
// loud: it never takes heat and never jolts. Below, the chew strip is Shape's
// contour drawn as long as Motion, with a playhead.
//
// A note is a chomp: the contour restarts (the truss snaps open from wherever
// it was), the fangs lengthen, the rig drops by the voice's pitch snap and
// springs back, the pixel fry follows the contour. Display code only.
//
// How it is drawn (the device fills only artwork, at a uniform scale): the
// band is a lit half-ellipse with a smaller one in the backdrop colour over
// it, both topped flat on the line under the header; each is the union of
// two neighbouring authored aspects, one at the exact width and one at the
// exact depth. The band, eyes and lids are filled only, painted as authored
// (keep): a same-colour stroke under them doubled their stock raster cost. The
// truss is two stroked outlines (a left and a right half;
// each reaches 128 px), with bevel joins and eight widths.
// Artwork: tools/maul/panel.py.
namespace maul {
namespace {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;

// Layout, pixels: the rig's centre, its flat top (just under the header), its
// depth below that at size 1 and the lowest its bottom may rest (clear of the
// thickest slab through the jolt).
const i32 kCentreX = 240, kTop = 22, kDeep = 128;
// The truss halves' origins: each outline reaches 128 px either way at scale 2.
const i32 kTrussLeft = 114, kTrussRight = 366, kTrussY = 96, kReach = 126;
// The ring's artwork: half-ellipses 150 px either side, kAspect (Q12) x 150 deep.
const u32 kAspects = 20;
const i32 kAspect[kAspects] = {328, 370, 418, 471, 532, 601, 678, 765, 864, 975,
                               1101, 1243, 1403, 1584, 1788, 2018, 2278, 2572, 2903, 3277};
// The eye's artwork: its outer edge is kEyeH tall; it is 52 long.
const i32 kEyeH = 19;
// Nodes.
const u32 kLeft = 0, kRight = 1, kFloor = 2, kStrip = 3, kPlayhead = 4;
const u32 kOuter = 5, kInner = 25, kCracks = 45, kEmbers = 57, kEyes = 69, kLids = 71;
const u32 kMostTeeth = 12;
// Palette: then the truss's widths from kTruss on.
const u32 kPanel = 0, kBack = 1, kHeat = 2, kEye = 3, kLit = 4, kSlab = 5, kLine = 6, kDot = 7, kTruss = 8;
const u32 kWidths = 8;
const i32 kWidth[kWidths] = {3584, 4608, 5632, 7168, 8704, 10752, 13312, 16384};  // on screen, Q10 px
// The idle blink: every 3.2 s of silence (the first a second after the page
// opens), shut and open in 160 ms (Q10 s).
const i32 kBlinkEvery = 3277, kBlinkTime = 164;

const u32 kTeethFor[kRatios] = {5, 6, 7, 8, 9, 10, 11, 12};  // Ratio: the modulator's speed as tooth count
const char* const kShapeNames[kShapes] = {"jab", "yowl", "twice", "hold"};  // header-width: "punch" overran
const char* const kVowels[7] = {"oh", "o-ah", "ah", "a-eh", "eh", "e-ye", "yeah"};  // header-width: "oh-ah" overran
const char* const kRatioNames[kRatios] = {"x0.5", "x1", "x1.5", "x2", "x3", "x4", "x6", "x8"};

using family::clampi;
using family::absi;
// Exact nonnegative quotient below 2^31: the floored Q31 reciprocal
// undershoots by at most one, which its remainder detects.
template <i32 Divisor>
i32 quotient(i32 n) {
    const i32 inverse = static_cast<i32>(0x80000000u / static_cast<u32>(Divisor));
    const i32 q = opxy::q31::multiply(n, inverse);
    return q + (n - q * Divisor >= Divisor);
}
// Bite's reach (Q10 px) for a PM index (cycles Q16): 5 px for a pure sine,
// 36 px at 6 radians, on a square root so the first radian shows.
i32 reach(i32 index) {
    return 5 * unit + static_cast<i32>(family::root(static_cast<u32>(clampi(index, 0, 65535)) << 14)) * 31 * unit / 32768;
}

// A half-ellipse `a` either side and `b` deep (Q10 px), its flat top centred
// at (x, y): the union of the two authored aspects either side of b / a, the
// shallower at the exact width and the deeper at the exact depth. Both lie
// inside the true curve and touch it at the sides and the bottom.
const i32 kAspectInverse[kAspects] = {
    6547206, 5804009, 5137520, 4559413, 4036623, 3573184, 3167380, 2807168, 2485513, 2202547,
    1950484, 1727661, 1530636, 1355734, 1201053, 1064164, 942705, 834946, 739746, 655320
};
u32 ring(Frame& frame, u32 first, i32 x, i32 y, i32 a, i32 b, u32 shade, u32 previous) {
    const i32 numerator = (b >> 4) * 4096, divisor = (a >> 4) + 1;
    // Compare the aspect thresholds before division; floor(n/d) >= t iff
    // n >= t*d. Search only aspects 1..18, as the last pair is 18 and 19.
    u32 k = 0, end = kAspects - 1;
    while (k + 1 < end) {
        const u32 middle = (k + end) / 2;
        if (numerator >= kAspect[middle] * divisor) k = middle;
        else end = middle;
    }
    if (previous >= kAspects) {
        for (u32 i = 0; i < kAspects; ++i) hide(frame, first + i);
    } else if (previous != k) {
        hide(frame, first + previous); hide(frame, first + previous + 1);
    }
    // ceil(2^31/150) is exact for the nonnegative widths and depths (<300000).
    const i32 wide = opxy::q31::multiply(a, 14316558);
    const i32 deep = opxy::q31::multiply(b, 14316558) * 4096;
    i32 scale = opxy::q31::multiply(deep, kAspectInverse[k + 1]);
    if (deep - scale * kAspect[k + 1] >= kAspect[k + 1]) ++scale;
    place(frame, first + k, x, y, clampi(wide, 1, 2 * unit), shade, keep);
    place(frame, first + k + 1, x, y, clampi(scale, 1, 2 * unit), shade, keep);
    return k;
}
// sqrt(1 - (x / a)^2), Q15: how deep a half-ellipse is at x, as a share of its depth.
i32 depth_at(i32 x, i32 a, i32 inverse) {
    const i32 numerator = (absi(x) >> 4) * 32768, divisor = (a >> 4) + 1;
    // The numerator is nonnegative and below 2^31. A floored Q31 reciprocal
    // underestimates its quotient by at most one; the remainder corrects it.
    i32 q = opxy::q31::multiply(numerator, inverse);
    if (numerator - q * divisor >= divisor) ++q;
    q = clampi(q, 0, 32768);
    return static_cast<i32>(family::root((1u << 30) - static_cast<u32>(q * q)));
}
// The vertex angles depend only on Ratio. These are the drawing sine's
// exact Q10 results for the authored sweep, including its integer rounding:
// u = -32768 + k*32768/n; f = |u|*(40960 - (|u|>>2))>>15;
// theta = sign(u)*(820*f>>15); each pair is sine(theta), sine(theta+900).
// The rounded results are exactly symmetric; store only the left half.
const opxy::i16 kVertexSine[kRatios][13][2] = {
    {  // 5 teeth
        {-1014, 143}, {-954, 370}, {-829, 600}, {-625, 810}, {-343, 964},
        {0, 1024}
    },
    {  // 6 teeth
        {-1014, 143}, {-968, 331}, {-879, 524}, {-738, 709}, {-539, 870},
        {-290, 981}, {0, 1024}
    },
    {  // 7 teeth
        {-1014, 143}, {-977, 304}, {-909, 469}, {-804, 632}, {-659, 782},
        {-474, 907}, {-251, 993}, {0, 1024}
    },
    {  // 8 teeth
        {-1014, 143}, {-983, 283}, {-930, 427}, {-849, 573}, {-738, 709},
        {-594, 833}, {-421, 932}, {-219, 1000}, {0, 1024}
    },
    {  // 9 teeth
        {-1014, 143}, {-988, 266}, {-944, 395}, {-879, 524}, {-791, 649},
        {-678, 767}, {-539, 870}, {-378, 951}, {-196, 1004}, {0, 1024}
    },
    {  // 10 teeth
        {-1014, 143}, {-992, 254}, {-954, 370}, {-901, 485}, {-829, 600},
        {-738, 709}, {-625, 810}, {-494, 896}, {-343, 964}, {-178, 1008},
        {0, 1024}
    },
    {  // 11 teeth
        {-1014, 143}, {-994, 244}, {-962, 348}, {-917, 453}, {-858, 559},
        {-781, 660}, {-688, 757}, {-580, 844}, {-455, 916}, {-314, 974},
        {-161, 1010}, {0, 1024}
    },
    {  // 12 teeth
        {-1014, 143}, {-996, 235}, {-968, 331}, {-930, 427}, {-879, 524},
        {-815, 618}, {-738, 709}, {-645, 794}, {-539, 870}, {-421, 932},
        {-290, 981}, {-148, 1013}, {0, 1024}
    },
};
// The truss's vertex k of 2n: odd vertices on the bottom edge, even
// vertices above them on the inner curve or on the flat top past its end.
void vertex(u32 k, u32 ratio, i32 a, i32 b, i32 ai, i32 bi, i32 inverse, i32& x, i32& y) {
    x = (a >> 4) * kVertexSine[ratio][k][0] >> 6;
    if (k & 1) y = (b >> 4) * kVertexSine[ratio][k][1] >> 6;
    else y = absi(x) < ai ? (bi >> 5) * depth_at(x, ai, inverse) >> 10 : 0;
}
// The pad divisor is 67 - 2*m. Deltas are below 2^20, so these upward
// Q31 reciprocals give the exact positive quotient, before restoring its sign.
const i32 kPadInverse[17] = {
    32051995, 33038210, 34087043, 35204650, 36398028, 37675152, 39045158, 40518560, 42107523,
    43826197, 45691142, 47721859, 49941481, 52377650, 55063684, 58040099, 61356676
};
// Clipping bounds x to -126..128 px from its origin, including the centre's
// <2 px shake. Truss y stays in 8..179 px, relative to the 96 px origin.
// At scale 2 both coordinates already fit the path extent without saturation.
// One half of the truss, traced out and back. Bevel joins are required:
// stock miter and round expansion can exhaust its rasterizer on a reversal.
// Walk the original vertices in either direction; only the clipped endpoint
// needs separate storage.
template <i32 Step>
void truss(Frame& frame, u32 node, i32 origin, const i32* xs, const i32* ys, u32 count, i32 edge) {
    const i32* const first_x = xs;
    const i32* const first_y = ys;
    u32 m = 0;
    i32 end_x = 0, end_y = 0;
    bool clipped = false;
    for (u32 i = 0; i < count && m < 16; ++i, xs += Step, ys += Step) {
        if (Step < 0 ? *xs < edge : *xs > edge) {
            if (m) {
                const i32 previous_x = xs[-Step], previous_y = ys[-Step];
                const i32 span = (*xs - previous_x) >> 4;
                const i32 share = span ? ((edge - previous_x) >> 4) * 4096 / span : 0;
                end_y = previous_y + ((*ys - previous_y) * share >> 12);
                end_x = edge;
                ++m;
                clipped = true;
            }
            break;
        }
        ++m;
    }
    if (m < 2) {
        end_x = *first_x + Step * unit; end_y = *first_y;
        m = 2; clipped = true;
    }
    const u32 pads = 64 - (2 * m - 2);
    const i32 dx = (clipped && m == 2 ? end_x : first_x[Step]) - *first_x;
    const i32 dy = (clipped && m == 2 ? end_y : first_y[Step]) - *first_y;
    const i32 qx = opxy::q31::multiply(absi(dx), kPadInverse[m]);
    const i32 qy = opxy::q31::multiply(absi(dy), kPadInverse[m]);
    const i32 sx = dx < 0 ? -qx : qx, sy = dy < 0 ? -qy : qy;
    auto* out = frame.paths[node].points;
    i32 px = *first_x - origin, py = *first_y - kTrussY * unit;
    out->x = px >> 1; out->y = py >> 1; ++out;
    for (u32 j = 1; j <= pads; ++j) {
        px += sx; py += sy;
        out->x = px >> 1; out->y = py >> 1; ++out;
    }
    xs = first_x + Step; ys = first_y + Step;
    for (u32 i = 1; i < m; ++i, xs += Step, ys += Step) {
        const bool last = clipped && i + 1 == m;
        out->x = ((last ? end_x : *xs) - origin) >> 1;
        out->y = ((last ? end_y : *ys) - kTrussY * unit) >> 1;
        ++out;
    }
    xs = first_x + Step * static_cast<i32>(m - 2);
    ys = first_y + Step * static_cast<i32>(m - 2);
    for (u32 i = m - 2; i >= 1; --i, xs -= Step, ys -= Step) {
        out->x = (*xs - origin + 2) >> 1;
        out->y = (*ys - kTrussY * unit + 2) >> 1;
        ++out;
    }
}
// The quantized caption values, including each shown parameter's units, fit
// in 30 bits. Reuse all four strings only when this exact key matches.
__attribute__((noinline)) void headers(DisplayState& state, const Input& input, Frame& frame) {
    const u32 p0 = position(input.parameters[0]), p1 = position(input.parameters[1]);
    const u32 p2 = position(input.parameters[2]), p3 = position(input.parameters[3]);
    const u32 first = input.shown[0] == 4 ? 61 + choice(input.parameters[0], kRatios) :
                      static_cast<u32>(quotient<10>(static_cast<i32>(along(kIndexCenti, p0)) + 5));
    const u32 second = input.shown[1] == 5 ? 7 + ((p1 * 24 + 32768) >> 16) : (p1 * 12 / 65536 + 1) / 2;
    const u32 third = input.shown[2] == 6 ? 2001 + choice(input.parameters[2], kShapes) :
                      p2 >= 65535 ? 2000 : along(kMotionMs, p2);
    const u32 fourth = input.shown[3] == 7 ? 25 + ((p3 * 100 + 32768) >> 16) : (p3 * 24 + 32768) >> 16;
    const u32 key = first | (second << 7) | (third << 12) | (fourth << 23) | (1u << 31);
    const bool fresh = !state.initialized || state.track != input.track || !frame.paths[kLeft].key;
    if (!fresh && state.captions == key) return;
    if (first >= 61) copy(frame.header[0], sizeof(frame.header[0]), kRatioNames[first - 61]);
    else family::tenths(frame.header[0], sizeof(frame.header[0]), first, "");
    if (second >= 7) {
        // Signed off the centre; the centre itself is plain "0st".
        const i32 st = static_cast<i32>(second) - 19;
        char text[8] = {st < 0 ? '-' : '+', 0};
        family::number(text + (st != 0), 8 - (st != 0), static_cast<u32>(st < 0 ? -st : st), "st");
        copy(frame.header[1], sizeof(frame.header[1]), text);
    } else copy(frame.header[1], sizeof(frame.header[1]), kVowels[second]);
    if (third >= 2001) copy(frame.header[2], sizeof(frame.header[2]), kShapeNames[third - 2001]);
    else family::duration(frame.header[2], sizeof(frame.header[2]), third);
    family::number(frame.header[3], sizeof(frame.header[3]), fourth >= 25 ? fourth - 25 : fourth, fourth >= 25 ? "%" : "db");
    state.captions = key;
}

}

void display_reset(DisplayState& state) {
    state.time = 65536;
    state.serial = state.track = state.initialized = 0;
    state.key = 1;
    state.open = 0;
    state.drop = state.speed = state.cache = state.tail = 0;
    state.breath = 0;
    state.captions = 0;
    state.rig[0] = state.rig[1] = 0;
    state.blink = kBlinkEvery - 1024;
    state.notes.reset();
}

void display(DisplayState& state, const Input& input, Frame& frame) {
    const bool still = input.reduced_motion != 0;
    const i32 elapsed = still ? 0 : clampi(input.elapsed, 0, 205);
    headers(state, input, frame);

    const u32 bite = position(input.slots[0]), jaw = position(input.slots[1]);
    const u32 motion = position(input.slots[2]), crush = position(input.slots[3]);
    const u32 ratio = choice(input.slots[4], kRatios), shape = choice(input.slots[6], kShapes);
    const u32 sub = position(input.slots[7]);

    // Notes. A start restarts the contour, as the voice does; a track change
    // or the first frame never fabricates one.
    const NoteEvents events = state.notes.update(input);
    const bool known = input.held_notes <= 128;
    bool struck = false;
    if (!state.initialized || state.track != input.track) {
        state.time = 65536;
        state.drop = state.speed = state.cache = state.tail = 0;
        state.rig[0] = state.rig[1] = 0;
    } else if (input.note_serial != state.serial) {
        state.time = 0;
        struck = true;
    }
    state.initialized = 1;
    state.track = input.track;
    state.serial = input.note_serial;
    if (state.time < 65536) {
        const u32 ms = along(kMotionMs, motion);
        state.time += static_cast<u32>(elapsed) * 64000u / ms;  // Q10 s -> Q16 of Motion
        if (state.time > 65536) state.time = 65536;
    }
    if (events.hold_ended) state.tail = 205;  // the amp's release, about 0.2 s
    else if (known && input.held_notes) state.tail = 0;
    else state.tail = state.tail > elapsed ? state.tail - elapsed : 0;
    const bool sounding = known ? (input.held_notes != 0 || state.tail > 0 || struck) : state.time < 65536;

    // The contour, and the mouth following it (the voice's jaw lags a few
    // blocks; when the sound has gone the mouth relaxes shut).
    const i32 c = contour(shape, state.time);
    if (still) state.open = 32767;
    else {
        const i32 target = sounding ? c : 0;
        const i32 lag = target < state.open && !sounding ? 154 : 16;  // Q10 s: 150 ms relax, 16 ms follow
        state.open += (target - state.open) * elapsed / (elapsed + lag);
    }
    const i32 open = state.open;

    // The impact: the face drops by the voice's pitch snap (Punch's octave,
    // the others' third) and springs back. Springs run on elapsed time in
    // steps of at most 9 ms.
    if (struck) family::jolt_kick(state.speed, (shape == 0 ? 620 : 300) * unit);  // peaks ~8 px (Punch) / ~4 px
    const i32 drop = family::jolt_step(state.drop, state.speed, elapsed);

    // No breath: a sub-pixel drift only read as hitching on the device's
    // 1x raster (fit M4). The rig holds still between gestures; blinks and
    // the strip's playhead are its idle and held life.

    // The teeth: Bite's index with the contour's share (as the voice opens
    // it), and Crush's fold depth with its contour share.
    const i32 index = static_cast<i32>(along(kIndex, bite) * static_cast<u32>(16384 + (16384 * open >> 15)) >> 15);
    const i32 tooth = reach(index);
    const i32 fry = sounding && !still ? static_cast<i32>(crush >> 6) * (16384 + (open >> 1)) >> 15 : 0;
    // The fry re-seeds at 30 Hz only while the jaw is open; at rest it holds
    // one pattern per note, and the shake follows the opening alone, so a
    // held note between gestures is still (fit M4: no sub-pixel jitter).
    const bool chewing = open > 2048;
    const i32 shake = chewing && fry ? static_cast<i32>(crush >> 6) * open >> 15 : 0;
    u32 grain = (chewing ? state.key / 2 : state.serial) * 1664525u + 1013904223u;
    const i32 gx = static_cast<i32>(grain >> 16), gy = static_cast<i32>(grain >> 24);
    const i32 shake_x = (gx - quotient<5>(gx) * 5 - 2) * shake;
    const i32 shake_y = (gy - quotient<5>(gy) * 5 - 2) * shake;
    const i32 size = 4096 - (throat(input.slots[5]) * 328 >> 12);  // Q12: 1.08 (-12 st) .. 0.92 (+12 st)

    // The chew strip: Shape's contour over Motion's length (40 .. 256 px on
    // Motion's log time), a playhead riding it while the note sounds.
    const i32 length = 40 * unit + static_cast<i32>(motion) * 216 / 64;
    const bool live = sounding && !still;
    // The state word keeps an exact Motion/Shape key (bits 0..18), then the
    // two ring aspect indices (19..28) and their validity (29). Reset and
    // track changes clear it; a cleared path key also forces a full rebuild.
    const u32 strip_key = motion | (shape << 16) | (1u << 18);
    const bool rebuild_strip = !frame.paths[kStrip].key || (state.cache & ((1u << 19) - 1)) != strip_key;
    family::strip(frame, kStrip, kPlayhead, kContour[shape], length, static_cast<i32>(state.time), c, live, kLine, kLit, kDot, rebuild_strip);

    // The rig at Throat's size, riding the jolt. Jaw's vowel spreads it (F2:
    // 220 .. 268 px either side, so wide vowels run off the screen) and parts
    // the truss (F1, up to 8 px more); Bite's fangs are the band's depth
    // (56 .. 90 px), the ends a little over half as thick.
    i32 peak[2], at[2];
    formants(jaw, 32767, 0, peak);
    formants(jaw, open, 0, at);
    const i32 spread = clampi((peak[1] - kRest[1]) * 24 / (kVowel[3][1] - kRest[1]), 0, 24);
    const i32 a = (220 + 2 * spread) * size >> 2;  // Q10 px (size is Q12)
    const i32 b = clampi(kDeep * size >> 2, 0, (kLowest - kTop) * unit);
    const i32 h = (56 * unit + quotient<31>((tooth - 5 * unit) * 34)) * (size >> 2) >> 10;
    const i32 w = h * 9 / 16;
    const i32 ai = a - w, bi = b - h + unit;  // the inner curve, raised a pixel over the flat top
    const i32 inverse = static_cast<i32>(0x80000000u / static_cast<u32>((ai >> 4) + 1));
    const i32 gape = clampi((at[0] - kRest[0]) * 8 * unit / (kVowel[3][0] - kRest[0]), 0, 8 * unit);
    const i32 mx = kCentreX * unit + shake_x, top = kTop * unit + drop + shake_y;
    const bool rings_known = (state.cache & (1u << 29)) && frame.paths[kLeft].key;
    const u32 outer = ring(frame, kOuter, mx, top, a, b, kPanel, rings_known ? (state.cache >> 19) & 31 : kAspects);
    const u32 inner = ring(frame, kInner, mx, top - unit, ai, bi, kBack, rings_known ? (state.cache >> 24) & 31 : kAspects);
    state.cache = strip_key | (outer << 19) | (inner << 24) | (1u << 29);

    // The truss: a strut an eighth of the fang, parted by the jaw.
    const i32 thick = h / 8 + gape;
    u32 width = 0;
    while (width + 1 < kWidths && thick > (kWidth[width] + kWidth[width + 1]) / 2) ++width;
    const u32 teeth = kTeethFor[ratio];
    i32 xs[2 * kMostTeeth + 1], ys[2 * kMostTeeth + 1];
    // The truss depends on size, spread, band thickness, width, Ratio and
    // its translated origin. With fry <128 no fleck reads the vertex arrays.
    // Pack every input exactly: h:17, size-3584:10, spread:5; then width:3,
    // Ratio:3, shake_x+256:9, top-(kTop-13)*unit:15 and a validity bit.
    bool reuse = false;
    if (fry < 128) {
        const u32 first = static_cast<u32>(h) | (static_cast<u32>(size - 3584) << 17) | (static_cast<u32>(spread) << 27);
        const u32 second = width | (ratio << 3) | (static_cast<u32>(shake_x + 256) << 6) |
                           (static_cast<u32>(top - (kTop - 13) * unit) << 15) | (1u << 31);
        reuse = frame.paths[kLeft].key && state.rig[0] == first && state.rig[1] == second;
        state.rig[0] = first; state.rig[1] = second;
    } else state.rig[1] = 0;
    if (!reuse) {
        for (u32 k = 0; k <= teeth; ++k) {
            i32 x, y;
            vertex(k, ratio, a, b, ai, bi, inverse, x, y);
            // Each side keeps its own signed-shift rounding. Reuse the inner
            // depth only when both rounded x values select the same input bin.
            const i32 rx = (-(a >> 4) * kVertexSine[ratio][k][0]) >> 6;
            i32 ry = y;
            if (!(k & 1) && ((absi(x) >> 4) != (rx >> 4) || (absi(x) < ai) != (rx < ai)))
                ry = rx < ai ? (bi >> 5) * depth_at(rx, ai, inverse) >> 10 : 0;
            const i32 offset = k & 1 ? top : top - unit;
            y += offset; ry += offset;
            if (!(k & 1)) {
                const i32 low = top + kWidth[width] / 2 + unit;
                y = y < low ? low : y; ry = ry < low ? low : ry;
            }
            xs[k] = mx + x; xs[2 * teeth - k] = mx + rx;
            ys[k] = y; ys[2 * teeth - k] = ry;
        }
        {
            truss<-1>(frame, kLeft, kTrussLeft * unit, xs + teeth, ys + teeth, teeth + 1, (kTrussLeft - kReach) * unit);
            truss<1>(frame, kRight, kTrussRight * unit, xs + teeth, ys + teeth, teeth + 1, (kTrussRight + kReach) * unit);
            place(frame, kLeft, kTrussLeft * unit, kTrussY * unit, 2 * unit, kTruss + width, stroke);
            place(frame, kRight, kTrussRight * unit, kTrussY * unit, 2 * unit, kTruss + width, stroke);
        }
    }

    // Crush fries the panels with small square flecks, never cracks or embers.
    // Only sounding notes move them; density and size follow drive/contour.
    {
        for (u32 t = 0; t < kMostTeeth; ++t) {
            grain = grain * 1664525u + 1013904223u;
            if (t >= teeth || fry < 128 || static_cast<i32>(grain >> 24) > fry / 2) {
                hide(frame, kCracks + t); hide(frame, kEmbers + t); continue;
            }
            const i32 tx = xs[2 * t + 1];
            const i32 upper = (ys[2 * t] + ys[2 * t + 2]) / 2;
            const i32 ty = (ys[2 * t + 1] + upper) / 2;
            const i32 pixel = unit / 4 + (fry * 7 >> 2);  // the art is 8 px: 2 .. 16 px squares
            place(frame, kCracks + t, tx, ty, pixel, kBack, keep);
            place(frame, kEmbers + t, tx + 3 * unit, ty - 2 * unit, pixel / 2, kLit, keep);
        }
    }

    // The eyes: two amber wedges in the U's cup, points to the nose, just
    // clear of the band. Their slant is Bite's attitude, the same index the
    // fangs show (with the contour's share): wary at a pure sine, furious at
    // 6 rad, so they furrow on each note's bite. The lids are Crush's squint
    // (up to three quarters shut, on a square root so the first dB show),
    // which each note's opening widens by a quarter; silent, they blink. A lid is the eye's
    // own shape in the backdrop colour, lowered onto it along its slant.
    {
        const i32 slant = -100 + quotient<62582>(index * 200);  // tenths of a degree from the photo's, inner ends down
        i32 lid = static_cast<i32>(family::root(crush << 14)) * 24576 / 32768 * (32767 - (open >> 2)) >> 15;
        if (still || sounding) state.blink = 0;
        else {
            state.blink += elapsed;
            if (state.blink >= kBlinkEvery + kBlinkTime) state.blink -= kBlinkEvery + kBlinkTime;
            if (state.blink > kBlinkEvery) {
                const i32 bt = state.blink - kBlinkEvery, edge = kBlinkTime / 2;
                const i32 shut = quotient<kBlinkTime / 2>(32767 * (bt < edge ? bt : kBlinkTime - bt));
                if (shut > lid) lid = shut;
            }
        }
        const i32 dx = quotient<100>(a * 27);
        // The band's top edge under the eye's point, which hangs lowest. The
        // eye (1.12 x its art) sits 24 px at its scale above it, and its lid
        // reaches 34 px above the eye, under the header: long fangs crowd
        // the eyes smaller.
        const i32 edge = top - unit + ((bi >> 5) * depth_at(dx - 29 * (size >> 2), ai, inverse) >> 10);
        const i32 scale = clampi(quotient<58>(edge - top), unit / 2, (size >> 2) * 9 / 8);
        const i32 ey = clampi(edge - 24 * scale, top + 34 * scale, top + 80 * unit);
        const i32 cosine = family::sine(900 + absi(slant));
        const i32 positive = family::sine(absi(slant));
        const i32 sine = slant < 0 ? -positive : positive;
        for (u32 e = 0; e < 2; ++e) {
            const i32 side = e ? 1 : -1, nose = -side;
            const i32 ex = mx + side * dx;
            const Turn t = {cosine, nose * sine};
            place(frame, kEyes + e, ex, ey, scale, kEye, keep);
            turn(frame, kEyes + e, t);
            if (lid > 512) {
                const i32 lift = (kEyeH * (32767 - lid) >> 5) * scale >> 10;  // Q10 px: the lid's copy sits this far up
                place(frame, kLids + e, ex + (t.sin * lift >> 10), ey - (t.cos * lift >> 10), scale, kBack, keep);
                turn(frame, kLids + e, t);
            } else hide(frame, kLids + e);
        }
    }

    // The clean sub: a calm slab under the rig, thickness from Sub's level, lit while it sounds.
    family::slab(frame, kFloor, sub, sounding, kSlab, kLine);

    state.key = state.key == 0x7ffffffeu ? 1 : state.key + 1;
    for (u32 p = 0; p < 4; ++p) frame.paths[p].key = state.key;
}
}
