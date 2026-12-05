#pragma once
#include "frame.h"
#include "bank.h"
#include "unison.h"
#include "warp.h"
#include "lfo.h"
#include <opxy/dsp.hpp>

// Wavestack's screen, shared by Wavestack (display.cpp) and Wavefile (display.cpp,
// a table prepared from a file on the device): the wavetable in 3D, as Serum
// draws it. A wavetable is a stack of single-cycle drawings, so the hero is the
// stack itself: up to twelve of the table's real frames as slices standing in
// depth, the first at the front, the last at the back, and the cycle the voice
// plays drawn bright among them at Position's depth (Position's crossfade of two
// real frames from the bank the voice reads, reshaped by Warp and run through the
// same low-pass the filter LFO sweeps). A note lifts it out of the stack; it
// settles back when the note ends. Its outline runs out along that cycle and back
// along what the unison copies add up to, sliding at their detune. Under it the
// table runs as a strip of its real frames, the playing one lit; while a
// filter-LFO alternate is shown, the strip's dots become the LFO's lane. The
// filter LFO is a lid that lowers onto the playing slice as the filter closes; a
// sub is the floor that slice rides on, a string of beads along its sine. Display
// code only: it reads the same tables and the same math as the sound, never
// audio state.
//
// Everything here has internal linkage, so both machines can sit in one firmware.
// Keep the two copies identical (machines/wavefile/tests checks it).
namespace wavestack {
namespace {
using namespace opxy::draw;
using opxy::dsp::Reciprocal;
// n / r.divisor, exactly, without a __udivsi3 call (one reciprocal per frame instead).
inline u32 quotient(u32 n, const Reciprocal& r) { return opxy::dsp::divide(n, r); }

// Nodes: the playing slice, then the stack's front, middle and back slices.
const u32 kOutline = 0, kFrontSlices = 1, kMiddleSlices = 2, kBackSlices = 3;
const u32 kFirstDot = 4, kDots = 176;
const u32 kFirstBead = 180, kBeads = 20;
const u32 kLid = 200, kCursor = 201, kPlayhead = 202, kStartTick = 203, kRailOpen = 204, kRailClosed = 205;
// Palette: the cycle, (unused), the stack's slices (near, mid, far), the strip's dots and
// what is lit, the filter LFO's blue, quiet structure, the fixed sub; then the dots' own
// fill-only lit, blue and grey (kDot and kSub are fill-only too): a dot or bead is a filled
// circle, the size its old 0.5 px outline reached, so the stock renderer fills it and
// strokes nothing.
const u32 kWhite = 0, kStem = 1, kCopyNear = 2, kCopyMid = 3, kCopyFar = 4, kDot = 5, kLit = 6, kBlue = 7,
          kGuide = 8, kSub = 9, kLitDot = 10, kBlueDot = 11, kGuideDot = 12;

// The stack: the first frame's slice centred at (kFrontX, kFrontY), the last frame's
// (kDepthX, kDepthY) further back; every slice kHalf pixels each side, a full-scale
// sample kHeight pixels high; at most kSlices of the table's frames. The playing
// slice lifts kLift pixels out of the stack while a note sounds. Paths are drawn
// at scale 2.
const i32 kFrontX = 180, kFrontY = 140, kDepthX = 112, kDepthY = -72, kHalf = 100, kHeight = 32, kLift = 7;
const u32 kSlices = 12;
// Exact sample positions for the playing cycle (32 points) and stack slices
// (16 or 32): i * 65535 / (points - 1), evaluated once.
const u16 kSampleU16[16] = {
    0, 4369, 8738, 13107, 17476, 21845, 26214, 30583,
    34952, 39321, 43690, 48059, 52428, 56797, 61166, 65535,
};
const u16 kSampleU32[32] = {
    0, 2114, 4228, 6342, 8456, 10570, 12684, 14798,
    16912, 19026, 21140, 23254, 25368, 27482, 29596, 31710,
    33824, 35938, 38052, 40166, 42280, 44394, 46508, 48622,
    50736, 52850, 54964, 57078, 59192, 61306, 63420, 65535,
};
const u8 kGroups[kSlices / 2 + 1][3] = {{0, 0, 0}, {1, 1, 0}, {2, 2, 0}, {2, 2, 2}, {4, 2, 2}, {4, 4, 2}, {4, 4, 4}};
const u32 kGroupShade[3] = {kCopyNear, kCopyMid, kCopyFar};
// Where the sub's beads sit, Q16 across the cycle: (2 s + 1) 65536 / (2 kBeads).
const u16 kBeadU[kBeads] = {1638,  4915,  8192,  11468, 14745, 18022, 21299, 24576, 27852, 31129,
                            34406, 37683, 40960, 44236, 47513, 50790, 54067, 57344, 60620, 63897};
// The table strip and the LFO lane below it, pixels.
const i32 kStripLeft = 32, kStripWidth = 416, kStripY = 196, kStripHeight = 8, kCursorY = 210;
const i32 kLaneLeft = 40, kLaneWidth = 400, kLaneTop = 172, kLaneHeight = 34;
const i32 kLidOpen = 30;  // the lid's height with the filter open

// The spring every gesture settles with (a step from 0 to 1 that overshoots by a
// fifth and settles in about 0.3 s): Q10, every 16 ms of its first half second.
const i32 kSpring[33] = {0,    111,  367,  668,  937,  1131, 1237, 1263, 1232, 1170, 1099,
                         1038, 995,  973,  968,  977,  992,  1008, 1022, 1032, 1036, 1037,
                         1035, 1031, 1027, 1024, 1022, 1021, 1021, 1022, 1022, 1023, 1024};
i32 spring(i32 t) {  // t: Q10 seconds since the step
    if (t <= 0) return 0;
    const i32 at = t * 1000 >> 10;  // milliseconds
    if (at >= 512) return unit;
    const i32 i = at >> 4, part = at & 15;
    return kSpring[i] + ((kSpring[i + 1] - kSpring[i]) * part >> 4);
}
i32 since(i32 t, i32 elapsed) { return t > 30 * unit ? t : t + elapsed; }
// A new table's riffle runs the same spring kRiffle times faster, its per-frame delays
// (Q10, at that speed) included, so the whole riffle settles in about 230 ms.
const i32 kRiffle = 3;
i32 riffle_spring(i32 since_table, i32 delay) { return spring(kRiffle * since_table - delay); }

// The cycle the voice plays, read off the table at `samples` = 2^k samples a cycle
// (the table's own band-limited level), at frame position `position` (Q16 frames)
// and read phase `read`: two frames, crossfaded and interpolated, as the voice reads them.
const u32 kWave = 64, kDrawBits = 5, kReference = 3;
struct LevelReader {
    const i16* a;
    const i16* b;
    i32 mix;
};
inline LevelReader level_reader(const Table& table, u32 position) {
    const TableRecord& r = *table.record;
    const u32 frame = position >> 16, second = frame + 1 < r.frames ? frame + 1 : frame;
    const LevelReader reader = {frame_at(table, r.bits - kDrawBits, frame), frame_at(table, r.bits - kDrawBits, second),
                                static_cast<i32>((position & 0xffffu) >> 1)};
    return reader;
}
// One real frame `a` (a reader whose mix is 0) at read phase `read`.
inline i32 read_frame(const i16* a, u32 read) {
    const u32 shift = 32 - kDrawBits, index = read >> shift, next = (index + 1) & ((1u << kDrawBits) - 1);
    const i32 part = static_cast<i32>((read >> (shift - 15)) & 0x7fffu);
    return a[index] + (((a[next] - a[index]) * part) >> 15);
}
inline i32 read_level(const LevelReader& reader, u32 read) {
    const u32 shift = 32 - kDrawBits, index = read >> shift, next = (index + 1) & ((1u << kDrawBits) - 1);
    const i32 part = static_cast<i32>((read >> (shift - 15)) & 0x7fffu);
    const i32 x = reader.a[index] + (((reader.a[next] - reader.a[index]) * part) >> 15);
    if (!reader.mix) return x;  // the slices and strip read one real frame
    const i32 y = reader.b[index] + (((reader.b[next] - reader.b[index]) * part) >> 15);
    return x + (((y - x) * reader.mix) >> 15);
}

// One cycle as kWave samples (Q15): Position's frame, warped as the voice warps it,
// then (with the filter LFO closing) through the voice's own low-pass, run round the
// cycle until it settles: the cycle's steady shape at a reference note. kReference
// puts the cycle's 64 samples a period at 44.1 kHz / 2^(3/2), so the voice's cutoff
// table read kReference half-octaves higher is this cycle's: a note of 244 Hz, about B3
// (the middle of Wavestack's leads and pads; lower notes keep more of the fundamental).
void cycle(i32* wave, const Table& table, const WarpSetup& warp, u32 position, u32 closed) {
    const LevelReader reader = level_reader(table, position);
    for (u32 j = 0; j < kWave; ++j) {
        const u32 p = j << 26;
        wave[j] = warp_sample_any(warp, p, read_level(reader, warp_phase_any(warp, p)));
    }
    const u32 where = lfo::cutoff_at(closed) + (kReference << 16);
    if (!closed || where >= (lfo::kCutoffs - 1) << 16) return;
    const lfo::Coefficients c = lfo::coefficients(where);
    i32 band = 0, low = 0;
    for (u32 pass = 0; pass < 3; ++pass)
        for (u32 j = 0; j < kWave; ++j) {
            const i32 y = lfo::tick(c, band, low, wave[j] >> 1);  // Q14, as the voice filters
            if (pass == 2) wave[j] = y * 2;
        }
}
// The cycle at u (Q16 of the way across), shifted by `drift` (Q16 cycles).
i32 at_cycle(const i32* wave, u32 u, u32 drift) {
    const u32 x = ((u + drift) & 0xffffu) * kWave;  // Q16 samples
    const u32 i = x >> 16, next = (i + 1) & (kWave - 1);
    const i32 part = static_cast<i32>((x & 0xffffu) >> 1);
    return wave[i] + (((wave[next] - wave[i]) * part) >> 15);
}

// opxy::draw::sine for 0 <= tenths < 1800, exactly: x / 10 as (x * 6554) >> 16, which is
// exact for every x <= 1800 (GCC calls __divsi3 for each constant divisor on this chip).
i32 sine_half(u32 tenths) {
    if (tenths > 900) tenths = 1800 - tenths;
    const u32 degree = tenths * 6554u >> 16, fraction = tenths - degree * 10;
    const i32 low = sine_q10[degree], high = sine_q10[degree < 90 ? degree + 1 : 90];
    return low + static_cast<i32>(static_cast<u32>(high - low) * fraction * 6554u >> 16);
}
// The sub at u (Q16 across one cycle of the note): its sine an octave (two) down,
// Q10 of its peak. The cycle shows half (a quarter) of the sub's own.
i32 sub_at(u32 sub, u32 u) { return sine_half((u * (sub == lfo::sub_deep ? 900u : 1800u)) >> 16); }

// A path point in Q10, from pixels relative to the node (paths are drawn at scale 2).
void put(Point& point, i32 x, i32 y) {
    point.x = opxy::dsp::clamp(x / 2, -path_extent * unit, path_extent * unit);
    point.y = opxy::dsp::clamp(y / 2, -path_extent * unit, path_extent * unit);
}
// One slice's points along a path: the real frame `reader` reads (its mix is 0),
// warped as the voice warps it, `per` points (backwards if `reverse`) at height
// `amount` (Q15), offset (dx, dy). One warp mode per call, so the points need no
// per-point dispatch; the direction is a stride, not a per-point choice.
template <u32 Mode>
void slice_points_as(Point* out, const LevelReader& reader, const WarpSetup& warp, const u16* samples, u32 per,
                     bool reverse, i32 amount, i32 dx, i32 dy) {
    const i16* frame = reader.a;
    const i32 scale = amount >> 3;
    Point* to = reverse ? out + per - 1 : out;
    const i32 stride = reverse ? -1 : 1;
    for (u32 along = 0; along < per; ++along, to += stride) {
        const u32 u = samples[along], p = u << 16;
        const i32 v = warp_sample<Mode>(warp, p, read_frame(frame, warp_phase<Mode>(warp, p)));
        const i32 x = (static_cast<i32>(u) - 32768) * (2 * kHalf) >> 6;
        const i32 y = (v * scale >> 12) * kHeight >> 5;
        put(*to, x + dx, -y + dy);
    }
}
__attribute__((noinline))
void slice_points(Point* out, const LevelReader& reader, const WarpSetup& warp, const u16* samples, u32 per,
                  bool reverse, i32 amount, i32 dx, i32 dy) {
    switch (warp.mode) {
    case bend: slice_points_as<bend>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case sync: slice_points_as<sync>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case formant: slice_points_as<formant>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case pwm: slice_points_as<pwm>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case mirror: slice_points_as<mirror>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case asym: slice_points_as<asym>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case flip: slice_points_as<flip>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case quantize: slice_points_as<quantize>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case fm: slice_points_as<fm>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    case fold: slice_points_as<fold>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    default: slice_points_as<kWarpModes>(out, reader, warp, samples, per, reverse, amount, dx, dy); break;
    }
}

// A path's key from its points: unchanged points keep their key, so the renderer
// redraws only what moved.
u32 key_of(const Frame::path_type& path) {
    u32 h = 2166136261u;
    for (u32 i = 0; i < Frame::point_count; i += 2) {
        h = (h ^ static_cast<u32>(path.points[i].x)) * 16777619u;
        h = (h ^ static_cast<u32>(path.points[i].y)) * 16777619u;
        h = (h ^ static_cast<u32>(path.points[i + 1].x)) * 16777619u;
        h = (h ^ static_cast<u32>(path.points[i + 1].y)) * 16777619u;
    }
    return h ? h : 1;
}

// Captions.
void number(char* out, u32 value) {
    char digits[11];
    u32 n = 0;
    do { digits[n++] = static_cast<char>('0' + value % 10); value /= 10; } while (value && n < 10);
    for (u32 i = 0; i < n; ++i) out[i] = digits[n - 1 - i];
    out[n] = 0;
}
void append(char* out, u32 capacity, const char* text) {
    u32 at = 0;
    while (at + 1 < capacity && out[at]) ++at;
    for (u32 i = 0; at + 1 < capacity && text[i]; ++i) out[at++] = text[i];
    out[at] = 0;
}
void append_number(char* out, u32 capacity, u32 value) {
    char digits[12];
    number(digits, value);
    append(out, capacity, digits);
}
// A label cut to what fits a header value's slot (about 55 px of the device's 20 px
// UniversNextPro-Light; a longer value runs into the next control's title). Widths are
// tenths of a pixel for printable ASCII, the model of tools/screens/headers.py.
const opxy::u8 kHeaderWidth[95] = {56, 48, 74, 111, 111, 178, 122, 56, 48, 48, 70, 120, 56, 74, 56, 67, 111, 111, 111, 111, 111, 111, 111, 111, 111, 111, 56, 56, 120, 120, 120, 107, 160, 149, 157, 166, 162, 140, 127, 175, 166, 52, 118, 153, 127, 194, 166, 175, 149, 175, 157, 149, 131, 162, 140, 214, 136, 144, 136, 48, 67, 48, 120, 100, 37, 122, 136, 122, 136, 122, 61, 131, 127, 44, 44, 118, 44, 197, 127, 131, 136, 136, 74, 114, 70, 127, 109, 175, 114, 109, 109, 67, 44, 67, 120};
void fit(char* out, u32 capacity, const char* text) {
    u32 width = 0, n = 0;
    for (; text[n] && n + 1 < capacity; ++n) {
        const u32 c = static_cast<opxy::u8>(text[n]);
        width += c >= 32 && c < 127 ? kHeaderWidth[c - 32] : 111;
        if (width > 540) break;
        out[n] = text[n];
    }
    out[n] = 0;
}
// The LFO's rate in micro-hertz, from the step the voice takes every 16 samples:
// step x 44100 / 16 / 2^32 Hz = step x 0.64174 uHz.
u32 micro_hertz(u32 step) { return (step >> 16) * 42057u + ((step & 0xffffu) * 42057u >> 16); }
// Hertz in at most three characters plus "hz": .05hz, 4.5hz, 20hz (rounded to nearest).
void hertz(char* out, u32 capacity, u32 micro) {
    out[0] = 0;
    if (micro < 995000u) {
        const u32 centi = (micro + 5000u) / 10000u;
        append(out, capacity, ".");
        if (centi < 10) append(out, capacity, "0");
        append_number(out, capacity, centi);
    } else if (micro < 9950000u) {
        const u32 tenths = (micro + 50000u) / 100000u;
        append_number(out, capacity, tenths / 10);
        append(out, capacity, ".");
        append_number(out, capacity, tenths % 10);
    } else {
        append_number(out, capacity, (micro + 500000u) / 1000000u);
    }
    append(out, capacity, "hz");
}
// A once sweep's length (half an LFO cycle) for a rate: "250MS", "1.2S", "10S".
void sweep_time(char* out, u32 capacity, u32 micro) {
    const u32 ms = micro ? (500000000u + micro / 2) / micro : 0;
    if (ms < 1000) {
        append_number(out, capacity, ms);
        append(out, capacity, "MS");
    } else if (ms < 9950) {
        const u32 tenths = (ms + 50) / 100;
        append_number(out, capacity, tenths / 10);
        append(out, capacity, ".");
        append_number(out, capacity, tenths % 10);
        append(out, capacity, "S");
    } else {
        append_number(out, capacity, (ms + 500) / 1000);
        append(out, capacity, "S");
    }
}
u32 percent(i32 control) {
    const i32 v = control < 0 ? 0 : control >> 16;
    return static_cast<u32>((v * 100 + 16383) / 32767);
}
// The corner's words for the warp modes, as Wavefile's Mode header names them (asym is
// SKEW, quantize STEP).
const char* const kWarpNames[kWarpModes] = {"BEND", "SYNC", "FORMANT", "PWM", "MIRROR", "SKEW", "FLIP", "STEP",
                                            "FM", "FOLD"};
// Header abbreviations (the corner spells the mode out): "loop+", "pump" and "once+"
// overran a value's slot in the device's 20 px header font (task 2700).
const char* const kChoiceNames[lfo::kChoices] = {"off", "sub", "sub2", "lp+", "loop", "pmp", "1x+", "env", "once"};

// The LFO lane is the first second after a note: u (Q16 across the lane) is how
// many 16-sample steps the voice has taken by then (2756.25 a second), and the
// LFO's phase there is Start plus that many steps, wrapping (loop) or stopping
// at the sweep's end (once), exactly as lfo::advance takes them one by one.
// Fixed lane grid: the trace's 118 samples interleaved with 58 guide samples. Each
// dot's u (Q16 across the lane, the original integer division onto 0..65535) is
// stored as what the frame needs of it: x, Q10 pixels (kLaneLeft + u x kLaneWidth),
// and steps, lane_steps(u); delay is d * 512 / kDots. Exact quotients, stored
// instead of computed for every dot of every frame.
struct LanePoint { i32 x; u16 steps, delay; };
const LanePoint kLanePoints[kDots] = {
    {40960, 0, 0}, {44460, 23, 2}, {40960, 0, 5}, {47960, 47, 8}, {51460, 70, 11}, {48141, 48, 14},
    {54960, 94, 17}, {58460, 117, 20}, {55328, 96, 23}, {61960, 141, 26}, {65460, 164, 29}, {62516, 145, 32},
    {68966, 188, 34}, {72466, 212, 37}, {69697, 193, 40}, {75966, 235, 43}, {79466, 259, 46}, {76885, 241, 49},
    {82966, 282, 52}, {86466, 306, 55}, {84072, 290, 58}, {89966, 329, 61}, {93466, 353, 64}, {91260, 338, 66},
    {96972, 376, 69}, {100472, 400, 72}, {98441, 386, 75}, {103972, 424, 78}, {107472, 447, 81}, {105628, 435, 84},
    {110972, 471, 87}, {114472, 494, 90}, {112816, 483, 93}, {117972, 518, 96}, {121472, 541, 98}, {120003, 531, 101},
    {124978, 565, 104}, {128478, 588, 107}, {127185, 580, 110}, {131978, 612, 113}, {135478, 636, 116}, {134372, 628, 119},
    {138978, 659, 122}, {142478, 683, 125}, {141560, 676, 128}, {145978, 706, 130}, {149478, 730, 133}, {148747, 725, 136},
    {152985, 753, 139}, {156485, 777, 142}, {155928, 773, 145}, {159985, 800, 148}, {163485, 824, 151}, {163116, 822, 154},
    {166985, 848, 157}, {170485, 871, 160}, {170303, 870, 162}, {173985, 895, 165}, {177491, 918, 168}, {177491, 918, 171},
    {180991, 942, 174}, {184491, 965, 177}, {184672, 967, 180}, {187991, 989, 183}, {191491, 1012, 186}, {191860, 1015, 189},
    {194991, 1036, 192}, {198491, 1060, 194}, {199047, 1063, 197}, {201991, 1083, 200}, {205497, 1107, 203}, {206228, 1112, 206},
    {208997, 1130, 209}, {212497, 1154, 212}, {213416, 1160, 215}, {215997, 1177, 218}, {219497, 1201, 221}, {220603, 1208, 224},
    {222997, 1224, 226}, {226497, 1248, 229}, {227791, 1257, 232}, {229997, 1272, 235}, {233503, 1295, 238}, {234972, 1305, 241},
    {237003, 1319, 244}, {240503, 1342, 247}, {242160, 1353, 250}, {244003, 1366, 253}, {247503, 1389, 256}, {249347, 1402, 258},
    {251003, 1413, 261}, {254503, 1436, 264}, {256535, 1450, 267}, {258003, 1460, 270}, {261510, 1484, 273}, {263716, 1498, 276},
    {265010, 1507, 279}, {268510, 1531, 282}, {270903, 1547, 285}, {272010, 1554, 288}, {275510, 1578, 290}, {278091, 1595, 293},
    {279010, 1601, 296}, {282510, 1625, 299}, {285278, 1644, 302}, {286010, 1648, 305}, {289516, 1672, 308}, {292460, 1692, 311},
    {293016, 1696, 314}, {296516, 1719, 317}, {299647, 1740, 320}, {300016, 1743, 322}, {303516, 1766, 325}, {306835, 1789, 328},
    {307016, 1790, 331}, {310516, 1813, 334}, {314022, 1837, 337}, {314022, 1837, 340}, {317522, 1861, 343}, {321203, 1885, 346},
    {321022, 1884, 349}, {324522, 1908, 352}, {328391, 1934, 354}, {328022, 1931, 357}, {331522, 1955, 360}, {335578, 1982, 363},
    {335022, 1978, 366}, {338522, 2002, 369}, {342760, 2030, 372}, {342028, 2025, 375}, {345528, 2049, 378}, {349947, 2079, 381},
    {349028, 2073, 384}, {352528, 2096, 386}, {357135, 2127, 389}, {356028, 2120, 392}, {359528, 2143, 395}, {364322, 2175, 398},
    {363028, 2167, 401}, {366528, 2190, 404}, {371503, 2224, 407}, {370035, 2214, 410}, {373535, 2237, 413}, {378691, 2272, 416},
    {377035, 2261, 418}, {380535, 2285, 421}, {385878, 2321, 424}, {384035, 2308, 427}, {387535, 2332, 430}, {393066, 2369, 433},
    {391035, 2355, 436}, {394535, 2379, 439}, {400247, 2417, 442}, {398041, 2402, 445}, {401541, 2426, 448}, {407435, 2466, 450},
    {405041, 2449, 453}, {408541, 2473, 456}, {414622, 2514, 459}, {412041, 2497, 462}, {415541, 2520, 465}, {421810, 2562, 468},
    {419041, 2544, 471}, {422541, 2567, 474}, {428991, 2611, 477}, {426047, 2591, 480}, {429547, 2614, 482}, {436178, 2659, 485},
    {433047, 2638, 488}, {436547, 2661, 491}, {443366, 2707, 494}, {440047, 2685, 497}, {443547, 2709, 500}, {450553, 2756, 503},
    {447047, 2732, 506}, {450553, 2756, 509},
};
u32 lane_steps(u32 u) { return (u * 2756u + u / 4u) >> 16; }
u32 phase_after(u32 mode, u32 begin, u32 step, u32 steps) {
    if (mode != lfo::once) return begin + step * steps;
    if (begin >= 0x80000000u) return 0x80000000u;
    return steps && step > (0x80000000u - begin) / steps ? 0x80000000u : begin + step * steps;
}

// The lane's dots, drawn from the grid without per-dot branches: the trace (two dots
// in three) at Depth, the guide (every third) at full Depth the same way round.
struct Lane {
    u32 begin, step;   // the LFO's phase at the note and its step per 16 samples
    u32 cap;           // once: the steps to the sweep's end, plus one (0 with no step)
    u32 invert;        // 0xffff left of centre (Depth opens the filter), else 0
    u32 amount;        // |Depth| / 2: the trace's closing (0 at the centre: flat)
    u32 trace_shade;   // blue while the filter LFO filters, else grey
};
// How far closed (0..65535) a dot `steps` steps after the note draws: lfo::shape, then
// lfo::closed_of. Once stops at the sweep's end (a phase of 2^31 or more reads 65535);
// loop folds into a triangle. The guide's closed_of at +-65536 is (m >> 1) x 32768 >> 14.
template <bool Once, bool Trace>
inline u32 lane_closed(const Lane& lane, u32 steps) {
    u32 m;
    if (Once) {
        const u32 phase = lane.begin + lane.step * static_cast<u32>(opxy::dsp::min(static_cast<i32>(steps), static_cast<i32>(lane.cap)));
        m = static_cast<u32>(opxy::dsp::min(static_cast<i32>(phase >> 15), 65535));
    } else {
        const u32 phase = lane.begin + lane.step * steps;
        m = (phase ^ (0u - (phase >> 31))) >> 15;
    }
    m ^= lane.invert;
    if (!Trace) return m & ~1u;
    return static_cast<u32>(opxy::dsp::min(static_cast<i32>((m >> 1) * lane.amount >> 14), 65535));
}
inline i32 lane_y(u32 closed) { return kLaneTop * unit + static_cast<i32>((closed >> 4) * static_cast<u32>(kLaneHeight * unit >> 4) >> 8); }
// x / 32 truncated toward zero, as C divides.
inline i32 div32(i32 x) { return (x + ((x >> 31) & 31)) >> 5; }
// The first dot whose delay is at least `reach` (delays rise with d).
u32 lane_dots_before(i32 reach) {
    u32 low = 0, high = kDots;
    while (low < high) {
        const u32 mid = (low + high) >> 1;
        if (kLanePoints[mid].delay < reach) low = mid + 1;
        else high = mid;
    }
    return low;
}
// Dot d on its way into the lane: a 1/32 step of t (Q10) of the rest of the way, and
// (Repaint) the lane's paint and size.
template <bool Once, bool Trace, bool Repaint>
inline void lane_move(Frame& frame, const Lane& lane, u32 d, i32 reach) {
    const LanePoint& grid = kLanePoints[d];
    const i32 t = opxy::dsp::min(reach - grid.delay, unit);
    const i32 ly = lane_y(lane_closed<Once, Trace>(lane, grid.steps));
    Node& node = frame.nodes[kFirstDot + d];
    node.x += div32(((grid.x - node.x) >> 5) * t);
    node.y += div32(((ly - node.y) >> 5) * t);
    if (Repaint) {
        node.shade = Trace ? lane.trace_shade : kGuideDot;
        node.scale = Trace ? 1280 : unit;
    }
}
template <bool Once, bool Repaint>
void lane_moves(Frame& frame, const Lane& lane, i32 reach, u32 from, u32 to) {
    u32 d = from, third = from - (from * 43691u >> 17) * 3;  // from % 3
    for (; d < to && third; ++d, third = third == 2 ? 0 : third + 1) {
        if (third == 2) lane_move<Once, false, Repaint>(frame, lane, d, reach);
        else lane_move<Once, true, Repaint>(frame, lane, d, reach);
    }
    for (; d + 3 <= to; d += 3) {
        lane_move<Once, true, Repaint>(frame, lane, d, reach);
        lane_move<Once, true, Repaint>(frame, lane, d + 1, reach);
        lane_move<Once, false, Repaint>(frame, lane, d + 2, reach);
    }
    for (; d < to; ++d) lane_move<Once, true, Repaint>(frame, lane, d, reach);  // at most two, both trace
}
// Every dot at its place in the lane.
template <bool Once, bool Trace>
inline void lane_place(Frame& frame, const Lane& lane, u32 d) {
    const LanePoint& grid = kLanePoints[d];
    place(frame, kFirstDot + d, grid.x, lane_y(lane_closed<Once, Trace>(lane, grid.steps)), Trace ? 1280 : unit,
          Trace ? lane.trace_shade : kGuideDot, fill_and_stroke);
}
template <bool Once>
void lane_places(Frame& frame, const Lane& lane) {
    u32 d = 0;
    for (; d + 3 <= kDots; d += 3) {
        lane_place<Once, true>(frame, lane, d);
        lane_place<Once, true>(frame, lane, d + 1);
        lane_place<Once, false>(frame, lane, d + 2);
    }
    for (; d < kDots; ++d) lane_place<Once, true>(frame, lane, d);
}

void reset_screen(DisplayState& state) {
    state.slices_valid = 0;
    state.serial = state.track = state.initialized = 0;
    state.table = 0xffffffffu;
    state.lfo = state.lfo_steps = 0;
    state.lfo_time = 0;
    state.since_note = state.since_table = 31 * unit;
    state.fill = state.fill_speed = 0;
    for (u32 k = 0; k < 3; ++k) state.drift[k] = 0;
    state.lane = 0;
}

// One frame of `table` (its record's label, warp mode and frames). The corner's
// first line is `name`, else the record's name; its second `detail`, else the
// table's warp mode.
void draw(DisplayState& state, const Input& input, const Table& table, const char* name, const char* detail,
          Frame& frame) {
    const i32 elapsed = clamp(input.elapsed, 0, 205);  // at most 0.2 s per frame
    const bool still = input.reduced_motion != 0;
    const bool fresh = !state.initialized || state.track != input.track;
    const bool struck = !fresh && input.note_serial != state.serial;
    state.serial = input.note_serial;
    state.track = input.track;
    state.initialized = 1;
    state.since_note = struck ? 0 : since(state.since_note, elapsed);
    const bool held = input.held_notes <= 128 ? input.held_notes != 0 : state.since_note < 410;  // 0.4 s

    // The table, Position, Warp and Unison, as the voice reads them.
    const TableRecord& record = *table.record;
    const u32 frames = record.frames;
    const u32 position = position_of(input.slots[1], record);
    const WarpSetup warp = warp_setup(record.warp, input.slots[2] < 0 ? 0 : input.slots[2] >> 16);
    const i32 unison = input.slots[3] < 0 ? 0 : input.slots[3] >> 16;
    if (table.index != state.table) {
        state.since_table = fresh || still ? 31 * unit : 0;
        state.table = table.index;
    } else {
        state.since_table = since(state.since_table, elapsed);
    }

    // The filter LFO, stepped exactly as the voice steps it (2756.25 steps a
    // second), restarted from Start by every note.
    const u32 mode = lfo::mode_of(input.slots[4]);
    const i32 depth = lfo::depth_of(input.slots[6]);
    const u32 step = lfo::step_of(input.slots[5]);
    // With the LFO off, the lane previews a loop in grey, so Rate, Depth and Start always show.
    const u32 lane_mode = mode == lfo::off ? static_cast<u32>(lfo::loop) : mode;
    const u32 begin = lfo::start_phase(lane_mode, input.slots[7]);
    // The voices' LFOs run while they sound; silent, the next note's starts at Start.
    const bool sounding = held || state.fill > 0;
    if (struck || fresh || still || !sounding) {
        state.lfo = begin;
        state.lfo_steps = 0;
        state.lfo_time = 0;
    } else {
        state.lfo_steps += static_cast<u32>(elapsed) * 2756u + static_cast<u32>(elapsed) / 4u;
        for (u32 n = state.lfo_steps >> 10; n; --n) state.lfo = lfo::advance(lane_mode, state.lfo, step);
        state.lfo_steps &= 1023;
        state.lfo_time += static_cast<u32>(elapsed);
    }
    const bool filtering = mode != lfo::off && depth != 0;
    const u32 closed = filtering ? lfo::closed_of(lfo::shape(mode, state.lfo), depth) : 0;
    const u32 sub = lfo::sub_of(input.slots[4]);
    // The sub's level, Q15, as the voice sets it (a following sub tracks how open the filter is).
    const i32 sub_level = !sub ? 0 : sub == lfo::sub_follow ? static_cast<i32>(lfo::sub_level(65535u - closed)) : 32767;

    // The stems: a spring toward the outline while notes are held, toward the floor
    // after. A note start drops them and kicks them up again: strike, overshoot, settle.
    const i32 target = held ? 4096 : 0;
    if (fresh || still) {
        state.fill = target;
        state.fill_speed = 0;
    } else {
        if (struck) {
            state.fill = state.fill * 3 >> 3;
            state.fill_speed = 60000;  // Q12 a second
        }
        // Semi-implicit Euler in steps of at most 4 ms: rising at 6 Hz, damping 0.45;
        // sinking, critically damped at 4 Hz.
        for (i32 left = elapsed; left > 0; left -= 4) {
            const i32 dt = left < 4 ? left : 4;  // Q10 seconds
            const i32 x = state.fill - target, v = state.fill_speed;
            const i32 a = held ? -1421 * x - 34 * v : -632 * x - 50 * v;
            state.fill_speed = v + (a * dt >> 10);
            state.fill += state.fill_speed * dt >> 10;
            if (!held && state.fill < 0) state.fill = state.fill_speed = 0;
        }
        // Settled: exactly at rest, so a still picture keeps its keys.
        if (state.fill - target < 24 && target - state.fill < 24 && state.fill_speed < 512 && state.fill_speed > -512) {
            state.fill = target;
            state.fill_speed = 0;
        }
        state.fill = clamp(state.fill, 0, 5600);
    }

    // Unison: each copy beats against the first at its detune, at the reference note.
    const i32 cents = unison_cents(unison);  // Q8
    if (!still)
        for (u32 k = 0; k < 3; ++k) {
            // 244 Hz x 2^(cents/1200) - 244 Hz: 0.141 Hz a cent, 9240 Q16 cycles a second.
            const i32 rate = (9240 * (cents >> 4) >> 4) * kDetuneShape[k + 1] >> 10;  // Q16 cycles a second
            state.drift[k] = (state.drift[k] + (rate * elapsed >> 10)) & 0xffff;
        }

    // The lane: strip <-> LFO lane over a quarter second while an LFO alternate is shown.
    const bool lane_shown = input.shown[0] >= 4 || input.shown[1] >= 4 || input.shown[2] >= 4 || input.shown[3] >= 4;
    if (fresh || still) state.lane = lane_shown ? unit : 0;
    else state.lane = clamp(state.lane + (lane_shown ? 1 : -1) * elapsed * 4, 0, unit);
    // Eased: out of the strip quickly, settling into the lane (and the same way back).
    const i32 lane_ease = lane_shown ? unit - ((unit - state.lane) * (unit - state.lane) >> 10)
                                     : state.lane * state.lane >> 10;

    // The cycle.
    i32 wave[kWave];
    cycle(wave, table, warp, position, closed);
    const i32 table_scale = sub ? lfo::kSubTable : 32767;              // Q15: lowered to 0.8 under a sub
    const i32 flip = 614 + (410 * riffle_spring(state.since_table, 0) >> 10);  // Q10: a new table lands with a bounce
    const i32 pop = state.fill > 4096 ? unit + ((state.fill - 4096) >> 4) : unit;  // the strike's overshoot
    const i32 gain = (table_scale * flip >> 10) * pop >> 10;           // Q15
    // The sub's peak, Q10 pixels: 0.4 of a full-scale frame's height, at its level.
    const i32 sub_peak = (lfo::kSubPeak * kHeight * unit / 32767) * sub_level >> 15;
    // Heights in Q10 pixels at u (Q16): the floor (the sub) and the outline above it.
    auto floor_at = [&](u32 u) { return sub ? sub_peak * sub_at(sub, u) >> 10 : 0; };
    auto table_at = [&](u32 u, u32 drift) {
        return (at_cycle(wave, u, drift) * (gain >> 3) >> 12) * kHeight >> 5;  // Q15 x Q15 -> Q10 pixels
    };

    // Where the playing slice sits: Position's depth in the stack (the first frame at
    // the front, the last at the back), lifted out of it while a note sounds.
    const i32 deep = frames > 1 ? static_cast<i32>(position / (frames - 1)) : 0;  // Q16 of the stack
    const i32 raised = state.fill > 4096 ? 4096 + ((state.fill - 4096) >> 1) : state.fill;
    const i32 hx = kFrontX * unit + (deep * kDepthX >> 6);
    const i32 hy = kFrontY * unit + (deep * kDepthY >> 6) - raised * kLift / 4;  // Q10 pixels

    // Unison: the copies at their levels and their true phases against the first.
    i32 level[3], weight = 1024;
    for (u32 k = 0; k < 3; ++k) {
        level[k] = unison_gain(unison, k + 1);
        weight += level[k] >> 5;
    }
    const Reciprocal per_weight = opxy::dsp::reciprocal(level[0] ? static_cast<u32>(weight) : 1u);

    // The playing slice: out along the frame the voice plays, back along what the
    // unison copies add up to (the same line, 0.6 px under it, without Unison).
    Frame::path_type& outline = frame.paths[kOutline];
    i32 top = -(1 << 30);  // the slice's highest point, Q10 pixels above its centre
    for (u32 i = 0; i < 32; ++i) {
        const u32 u = kSampleU32[i];
        const i32 x = (static_cast<i32>(u) - 32768) * (2 * kHalf) >> 6;  // Q10 pixels
        const i32 f = floor_at(u), one = table_at(u, 0);
        i32 all = one;
        if (level[0]) {
            i32 sum = one * 1024;
            for (u32 k = 0; k < 3; ++k)
                if (level[k]) sum += (level[k] >> 5) * table_at(u, static_cast<u32>(state.drift[k]));
            // sum / weight, truncated toward zero as C divides.
            all = sum < 0 ? -static_cast<i32>(quotient(static_cast<u32>(-sum), per_weight))
                          : static_cast<i32>(quotient(static_cast<u32>(sum), per_weight));
        }
        if (f + one > top) top = f + one;
        if (f + all > top) top = f + all;
        put(outline.points[i], x, -(f + one));
        put(outline.points[63 - i], x, -(f + all) + 614);
    }
    place(frame, kOutline, hx, hy, 2 * unit, kWhite, stroke);

    // The lid: off, it isn't there; at zero Depth it waits, open and grey; sweeping,
    // it travels from open (the top) to resting on the slice in step with how far the
    // filter is closed (40 Hz to 14.5 kHz on a log scale), so it lowers and lifts with
    // the LFO while the slice under it rounds off as the low-pass does.
    const i32 resting = clamp(hy - top - 4 * unit, kLidOpen * unit, hy);
    const i32 lid_y = kLidOpen * unit + static_cast<i32>((closed >> 4) * static_cast<u32>(resting - kLidOpen * unit) >> 12);
    if (mode == lfo::off) hide(frame, kLid);
    else place(frame, kLid, hx, lid_y, unit, filtering ? kBlue : kGuide, fill_and_stroke);

    // The sub: beads along the floor the playing slice rides on; a following sub's are
    // blue only while the filter LFO moves them (as the lid), grey at rest.
    for (u32 s = 0; s < kBeads; ++s) {
        const u32 u = kBeadU[s];
        const i32 x = (static_cast<i32>(u) - 32768) * (2 * kHalf) >> 6;
        if (sub) place(frame, kFirstBead + s, hx + x, hy - floor_at(u), unit,
                       sub == lfo::sub_follow && filtering ? kBlueDot : kSub, fill_and_stroke);
        else hide(frame, kFirstBead + s);
    }

    // The table in depth, as Serum draws it: up to twelve of its real frames, evenly
    // spaced from the first (front, low, left) to the last (back, high, right), each
    // warped as the voice warps it, sixteen points a cycle. Three paths carry them,
    // front to back, each snaking out along one slice and back along the next, so the
    // turns at either end draw the stack's side walls. A new table riffles in from
    // the front. Slices are the table itself: the sub, the filter and the unison
    // belong to the playing slice.
    const u32 slices = frames >= kSlices ? kSlices : frames & ~1u;
    // After the last slice's spring settles, only Table and Warp affect these
    // paths. The playing cycle, lid, strip and notes still animate independently.
    // The last slice's spring is at rest once kRiffle x t - 110 reaches 525 Q10 (512 ms):
    // t >= 212; 224 leaves a margin.
    const bool settled = state.since_table >= 224;
    const bool cached_slices = settled && state.slices_valid && frame.paths[kFrontSlices].key &&
                               state.slice_table == table.index && state.slice_mode == warp.mode &&
                               state.slice_amount == warp.amount;
    if (!cached_slices) {
        const Reciprocal per_gap = opxy::dsp::reciprocal(slices > 1 ? slices - 1 : 1u);  // between slices
        for (u32 g = 0, first = 0; g < 3; ++g) {
            const u32 path_index = kFrontSlices + g, count = kGroups[slices / 2][g];
            if (!count) {
                hide(frame, path_index);
                continue;
            }
            // The group's middle depth, Q16 of the stack: its node sits there.
            const i32 middle = static_cast<i32>(quotient((2 * first + count - 1) << 15, per_gap));
            Frame::path_type& path = frame.paths[path_index];
            const u32 per = count == 1 ? 32 : 64 / count;
            const u16* samples = per == 16 ? kSampleU16 : kSampleU32;
            u32 n = 0;
            for (u32 s = 0; s < count; ++s) {
                const u32 k = first + s;
                const i32 d = static_cast<i32>(quotient(k << 16, per_gap)) - middle;
                const u32 index = quotient(k * (frames - 1) + (slices - 1) / 2, per_gap);
                const i32 dx = d * kDepthX >> 6, dy = d * kDepthY >> 6;  // Q10 pixels from the node
                const i32 riffle = 614 + (410 * riffle_spring(state.since_table, static_cast<i32>(k) * 10) >> 10);
                const i32 amount = 32767 * riffle >> 10;  // Q15
                slice_points(path.points + n, level_reader(table, index << 16), warp, samples, per, s & 1, amount, dx, dy);
                n += per;
                if (count == 1)  // one slice alone: back along itself, a ribbon
                    for (u32 m = 0; m < per; ++m) {
                        path.points[n] = path.points[per - 1 - m];
                        path.points[n++].y += 300;
                    }
            }
            place(frame, path_index, kFrontX * unit + (middle * kDepthX >> 6), kFrontY * unit + (middle * kDepthY >> 6),
                  2 * unit, kGroupShade[g], stroke);
            first += count;
        }
        state.slice_table = table.index;
        state.slice_mode = warp.mode;
        state.slice_amount = warp.amount;
        state.slices_valid = settled;
    }
    frame.paths[kOutline].key = key_of(frame.paths[kOutline]);
    if (!cached_slices)
        for (u32 p = kFrontSlices; p < Frame::path_count; ++p) frame.paths[p].key = key_of(frame.paths[p]);

    // The strip: up to 16 real frames, each a row of dots, the one playing lit; a
    // new table riffles in from the left. Its dots double as the LFO lane's.
    const u32 shown = frames < 16 ? frames : 16;
    u32 per = kDots / shown;
    if (per > 32) per = 32;
    const u32 used = per * shown;
    const i32 thumb = kStripWidth * unit / static_cast<i32>(shown);  // Q10 pixels
    const u32 lit = shown > 1 ? (position / (frames - 1) * (shown - 1) + 32768) >> 16 : 0;
    // Strip first, into the dots' nodes.
    if (lane_ease < unit) {
        const u32 u_step = per > 1 ? 65535 / (per - 1) : 0;
        const i32 x_step = per > 1 ? (thumb - 8 * unit) / static_cast<i32>(per - 1) : 0;
        const Reciprocal per_thumb = opxy::dsp::reciprocal(shown > 1 ? shown - 1 : 1u);  // between thumbs
        for (u32 k = 0; k < shown; ++k) {
            const u32 frame_index = shown > 1 ? quotient(k * (frames - 1) + (shown - 1) / 2, per_thumb) : 0;
            const i32 riffle = (riffle_spring(state.since_table, static_cast<i32>(k) * 12) - unit) * 16;  // Q10 pixels
            const u32 paint_as = k == lit ? kLitDot : riffle < -2 * unit ? kGuideDot : kDot;
            const i32 x0 = kStripLeft * unit + static_cast<i32>(k) * thumb + (per > 1 ? 4 * unit : thumb / 2);
            const LevelReader reader = level_reader(table, frame_index << 16);
            for (u32 i = 0; i < per; ++i) {
                const u32 u = i * u_step;
                const i32 value = read_level(reader, u >= 65535 ? 0xffffffffu : u << 16);
                place(frame, kFirstDot + k * per + i, x0 + static_cast<i32>(i) * x_step,
                      kStripY * unit - value * kStripHeight / 32 + riffle, paint_as == kLitDot ? 1280 : unit, paint_as,
                      fill_and_stroke);
            }
        }
        // Dots beyond the strip: parked off screen while the strip shows alone; while the
        // lane takes them, they set off from earlier dots' places.
        for (u32 d = used, from = 0; d < kDots; ++d) {
            if (!lane_ease) {
                hide(frame, kFirstDot + d);
                continue;
            }
            frame.nodes[kFirstDot + d] = frame.nodes[kFirstDot + from];
            frame.nodes[kFirstDot + d].shade = frame.nodes[kFirstDot + from].shade == kLitDot ? kDot : frame.nodes[kFirstDot + from].shade;
            frame.nodes[kFirstDot + d].scale = unit;
            if (++from == used) from = 0;
        }
    }
    // Then the lane, each dot setting off a little after the one before it: the trace
    // (two dots in three, blue while it filters) and the LFO's own shape at full Depth (grey).
    if (lane_ease > 0) {
        Lane lane;
        lane.begin = begin;
        lane.step = step;
        // Once: the steps until the sweep's end, so each dot's phase needs no division.
        const u32 to_end = lane_mode == lfo::once && step ? (begin >= 0x80000000u ? 0 : (0x80000000u - begin) / step) : 0xffffffffu;
        lane.cap = lane_mode == lfo::once && step ? to_end + 1 : 0;
        lane.invert = depth < 0 ? 0xffffu : 0;
        lane.amount = static_cast<u32>(depth < 0 ? -depth : depth) >> 1;
        lane.trace_shade = filtering ? kBlueDot : kGuideDot;
        const i32 reach = lane_ease * 3 >> 1;
        if (lane_ease >= unit) {
            if (lane_mode == lfo::once) lane_places<true>(frame, lane);
            else lane_places<false>(frame, lane);
        } else {
            // Dots move while their delay is under reach, and repaint from half way.
            const u32 moving = lane_dots_before(reach), painted = lane_dots_before(reach - 511);
            if (lane_mode == lfo::once) {
                lane_moves<true, true>(frame, lane, reach, 0, painted);
                lane_moves<true, false>(frame, lane, reach, painted, moving);
            } else {
                lane_moves<false, true>(frame, lane, reach, 0, painted);
                lane_moves<false, false>(frame, lane, reach, painted, moving);
            }
        }
    }
    // The cursor under the strip, or the lane's playhead, Start tick and rails.
    if (lane_ease < 512) {
        const i32 at = shown > 1 ? static_cast<i32>(position / (frames - 1) * (shown - 1) >> 6) : 0;  // Q10 thumbs
        place(frame, kCursor, kStripLeft * unit + thumb / 2 + (at * (thumb >> 4) >> 6), kCursorY * unit, unit, kLit,
              fill_and_stroke);
        hide(frame, kPlayhead);
        hide(frame, kStartTick);
        hide(frame, kRailOpen);
        hide(frame, kRailClosed);
    } else {
        hide(frame, kCursor);
        // The playhead: the lane's second, again and again since the note, on the trace.
        const u32 now = (state.lfo_time & 1023u) << 6;  // Q16 across the lane
        const u32 c = depth ? lfo::closed_of(lfo::shape(lane_mode, phase_after(lane_mode, begin, step, lane_steps(now))), depth) : 0;
        place(frame, kPlayhead, kLaneLeft * unit + static_cast<i32>(now) * (kLaneWidth * unit >> 6) / 1024,
              kLaneTop * unit + static_cast<i32>(c >> 4) * (kLaneHeight * unit >> 4) / 256, unit, kLit,
              fill_and_stroke);
        // The note's start, where Start puts the LFO.
        place(frame, kStartTick, kLaneLeft * unit, (kLaneTop + kLaneHeight / 2) * unit, unit, kLit, fill_and_stroke);
        place(frame, kRailOpen, (kLaneLeft + kLaneWidth / 2) * unit, kLaneTop * unit, unit, kGuide, stroke);
        place(frame, kRailClosed, (kLaneLeft + kLaneWidth / 2) * unit, (kLaneTop + kLaneHeight) * unit, unit, kGuide,
              stroke);
    }

    // Headers: the table's label, the frame, Warp, the copies; or the alternates' own values.
    char text[24];
    fit(text, 8, input.shown[0] == 4 ? kChoiceNames[lfo::choice_of(input.parameters[0])] : record.label);
    header(frame, 0, text);
    text[0] = 0;
    if (input.shown[1] == 5) hertz(text, 8, micro_hertz(lfo::step_of(input.parameters[1])));
    else append_number(text, sizeof text, ((position + 32768) >> 16) + 1);
    header(frame, 1, text);
    text[0] = 0;
    if (input.shown[2] == 6) {
        const i32 d = lfo::depth_of(input.parameters[2]);
        const u32 amount = (static_cast<u32>(d < 0 ? -d : d) * 100 + 32768) >> 16;
        if (amount) append(text, sizeof text, d < 0 ? "-" : "+");
        append_number(text, sizeof text, amount);  // no "%": "-100%" overran the slot
    } else {
        append_number(text, sizeof text, percent(input.slots[2]));  // as the builder shows a percent control
        append(text, sizeof text, "%");  // "100%" is 51 px: it fits the slot
    }
    header(frame, 2, text);
    text[0] = 0;
    if (input.shown[3] == 7) {
        append_number(text, sizeof text, percent(input.parameters[3]));
        append(text, sizeof text, "%");
    } else {
        u32 copies = 1;
        for (u32 k = 0; k < 3; ++k) copies += level[k] > 0;
        append(text, sizeof text, "x");
        append_number(text, sizeof text, copies);
    }
    header(frame, 3, text);

    // The corner: the table's name and warp mode, then the filter LFO and the sub in words.
    opxy::draw::text(frame, 0, 14 * unit, 38 * unit, unit, name ? name : record.name);
    if (detail) {
        copy(text, sizeof text, detail);
    } else {
        copy(text, sizeof text, "WARP ");
        append(text, sizeof text, kWarpNames[record.warp < kWarpModes ? record.warp : 0]);
    }
    opxy::draw::text(frame, 1, 14 * unit, 52 * unit, unit, text);
    i32 line = 66;
    text[0] = 0;
    if (mode != lfo::off) {
        const u32 micro = micro_hertz(step);
        if (mode == lfo::loop) {
            append(text, sizeof text, "LOOP ");
            char rate[8];
            hertz(rate, sizeof rate, micro);
            for (u32 i = 0; rate[i]; ++i) rate[i] = rate[i] == 'h' ? 'H' : rate[i] == 'z' ? 'Z' : rate[i];
            append(text, sizeof text, rate);
        } else {
            append(text, sizeof text, "ONCE ");
            sweep_time(text, sizeof text, micro);
        }
        append(text, sizeof text, depth > 0 ? " CLOSES" : depth < 0 ? " OPENS" : " AT REST");
    }
    opxy::draw::text(frame, 2, 14 * unit, line * unit, unit, text);
    if (text[0]) line += 12;
    text[0] = 0;
    if (sub) {
        append(text, sizeof text, sub == lfo::sub_deep ? "SUB -2 OCT" : "SUB -1 OCT");
        if (sub == lfo::sub_follow) append(text, sizeof text, " FOLLOWS");
    }
    opxy::draw::text(frame, 3, 14 * unit, line * unit, unit, text);
}
}
}
