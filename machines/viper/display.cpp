#include "display.h"
#include "tables.h"
#include <opxy/dsp.hpp>
#include <opxy/q31.hpp>

// Shard storm: twelve monochrome kites and three mirrored noise-shard rings.
// Drive thickens every stroke; Filter rounds and dims only the body. The raw wave gates noise.
// A note pops the head on a damped spring; texture updates at 30 Hz.
namespace viper {
namespace screen {
using namespace opxy::draw;
using opxy::i32;
using opxy::u32;

const u32 kStations = 12;
enum : u32 { kShard = 0, kCrown = 72, kFacet = 78, kFlare = 90, kHead = 91, kCore = 92 };
enum : u32 { kG3 = 0, kG2 = 1, kG1 = 2, kWhite = 3 };
const i32 kThreshold[3] = {983, 9830, 19661};
// A station's size at rest, Q10: the taper from tail to neck.
const i32 kTaper[kStations] = {330, 393, 456, 519, 582, 645, 709, 772, 835, 898, 961, 1024};
const u32 kSpacing = 357913941u;  // phase between stations: one cycle of the wave over the twelve
// A station's glow before activity, Q10: k * 3072 / 11 + 512 from tail (0) to neck (11).
const i32 kGlow[kStations] = {512, 791, 1070, 1349, 1629, 1908, 2187, 2466, 2746, 3025, 3304, 3584};
const u32 kFilled = 0x924u;  // stations 2, 5, 8 and 11 fill their facets

// Exact quotients by constants without a divide call: floor(n / d) = mul_high(n, ceil(2^(32+s) / d)) >> s
// over each use's range (checked exhaustively or by the error bound n (m d - 2^(32+s)) < 2^(32+s)).
inline u32 tenth(u32 n) { return opxy::dsp::mul_high(n, 429496730u); }                // n < 2^20: n / 10
inline u32 ticks(u32 ms) { return opxy::dsp::mul_high(ms, 130150525u); }              // ms < 2^20: ms / 33
inline u32 over_13107(u32 n) { return opxy::dsp::mul_high(n, 335549441u) >> 10; }   // n < 2^28
inline u32 over_13108(u32 n) { return opxy::dsp::mul_high(n, 167761921u) >> 9; }    // n < 2^29

inline u32 position(i32 control) { return control <= 0 ? 0 : static_cast<u32>(control) >> 15; }
inline i32 along(const i32 (&table)[17], u32 at) {
    const u32 i = at >> 12;
    if (i >= 16) return table[16];
    return table[i] + ((table[i + 1] - table[i]) * static_cast<i32>(at & 4095) >> 12);
}
inline i32 pop_at(i32 age_ms) { return age_ms < 256 ? along(kPop, static_cast<u32>(age_ms) << 8) : 0; }
inline u32 along(const u32 (&table)[17], u32 at) {
    const u32 i = at >> 12;
    if (i >= 16) return table[16];
    return table[i] + ((table[i + 1] - table[i]) * ((at & 4095) >> 4) >> 8);
}

inline i32 wave_sine(u32 phase) {
    const u32 at = phase >> 24;
    const i32 fraction = static_cast<i32>((phase >> 16) & 255);
    return sines[at] + ((sines[at + 1] - sines[at]) * fraction >> 8);
}
inline i32 wave_triangle(u32 phase) {
    const i32 a = static_cast<i32>(phase >> 15);
    return a < 32768 ? a : a < 98304 ? 65536 - a : a - 131072;
}
inline i32 wave_saw(u32 phase) { return static_cast<i32>((phase + 0x80000000u) >> 16) - 32768; }
inline i32 wave_square(u32 phase) { return phase < 0x80000000u ? 32767 : -32768; }
// The engine's morph (without its band-limiting), Q15.
i32 shape_at(u32 phase, u32 shape) {
    const u32 at = shape * 3;
    const i32 blend = static_cast<i32>((at & 65535) >> 1);
    i32 a, b;
    switch (at >> 16) {
    case 0: a = wave_sine(phase); b = wave_triangle(phase); break;
    case 1: a = wave_triangle(phase); b = wave_saw(phase); break;
    default: a = wave_saw(phase); b = wave_square(phase); break;
    }
    return a + ((b - a) * blend >> 15);
}
// Drive's look: the engine's push into its soft clipper, faded in the same way.
i32 driven(i32 w, i32 push, i32 wet) {
    i32 x = w * push >> 8;
    x = x > 32768 ? 32768 : x < -32768 ? -32768 : x;
    const i32 square = x * x >> 15;
    const i32 soft = (3 * x - (square * x >> 15)) >> 1;
    return w + ((soft - w) * wet >> 14);
}

// Unsigned decimal into text; returns the next free index.
u32 digits(char* text, u32 n, u32 value) {
    char buffer[6];
    u32 count = 0;
    do {
        const u32 q = tenth(value);
        buffer[count++] = static_cast<char>('0' + (value - q * 10));
        value = q;
    } while (value && count < 6);
    while (count) text[n++] = buffer[--count];
    return n;
}
// The headers. Rate in Hz: hundredths below 1 Hz (.25hz at 0), tenths below 10, then whole.
void rate_text(char* out, u32 rate) {
    const u32 centi = static_cast<u32>(along(kRateCenti, rate));
    char text[8];
    u32 n = 0;
    if (centi < 100) {
        text[n++] = '.';
        const u32 tens = tenth(centi);
        text[n++] = static_cast<char>('0' + tens);
        text[n++] = static_cast<char>('0' + (centi - tens * 10));
    } else if (centi < 995) {
        const u32 tenths = tenth(centi + 5), whole = tenth(tenths);
        n = digits(text, n, whole);
        text[n++] = '.';
        text[n++] = static_cast<char>('0' + (tenths - whole * 10));
    } else {
        n = digits(text, n, tenth(tenth(centi + 50)));
    }
    text[n++] = 'h';
    text[n++] = 'z';
    text[n] = 0;
    copy(out, header_capacity, text);
}
// A knob's position as a whole percentage (808lab's rounding): 0%..100%.
void percent_text(char* out, i32 control) {
    const u32 p = ((static_cast<u32>(control < 0 ? 0 : control) >> 16) * 100u + 16384u) >> 15;
    char text[8];
    u32 n = digits(text, 0, p);
    text[n++] = '%';
    text[n] = 0;
    copy(out, header_capacity, text);
}
// Tone: "white" at 49-51 %, else "lo" + the low-pass cutoff below it (lo300 .. lo22k) or "hi" + the
// high-pass cutoff above it (hi40 .. hi3k). ("hp385" would be 60 px of the header's 54; "hi385" is 50.)
void tone_text(char* out, u32 tone) {
    if (tone >= 32112 && tone <= 33423) { copy(out, header_capacity, "white"); return; }
    const bool low = tone < 32768;
    const u32 hz = static_cast<u32>(low ? along(kToneLowHz, tone << 1) : along(kToneHighHz, (tone - 32768) << 1));
    char text[8] = {low ? 'l' : 'h', low ? 'o' : 'i'};
    u32 n = 2;
    if (hz < 1000) {
        n = digits(text, n, hz);
    } else {
        n = digits(text, n, tenth(tenth(tenth(hz + 500))));
        text[n++] = 'k';
    }
    text[n] = 0;
    copy(out, header_capacity, text);
}
// Filter: "open" from 99.5 %, else its cutoff as a multiple of the note: 1x at 0 to 64x at 95 % (then
// the crossfade to bypass reads 64x).
void filter_text(char* out, u32 filter) {
    if (filter >= 65208) { copy(out, header_capacity, "open"); return; }
    const u32 x16 = (65535 - ((filter < 62258 ? filter : 62258) * 20696u >> 15)) * 10;  // octaves below 1024 x, Q16 (the taper)
    const u32 ratio = ((kExp2[(x16 >> 10) & 63] >> (x16 >> 16)) + (1u << 20)) >> 21;
    char text[8];
    u32 n = digits(text, 0, ratio);
    text[n++] = 'x';
    text[n] = 0;
    copy(out, header_capacity, text);
}
// The nearest shape's name. Between shapes the screen shows the morph; the header
// has room for one short word (a value gets about 55 px of the 20 px stock font).
const char* wave_name(u32 shape) {
    static const char* const kNames[4] = {"sine", "tri", "saw", "sqr"};
    const u32 nearest = (shape * 3 + 32768) >> 16;  // 0..3
    return kNames[nearest > 3 ? 3 : nearest];
}

inline u32 hash(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
// A first-quadrant fan and its mirror; lookup is exact to draw::rotation.
inline Turn fan_turn(i32 angle) { const Turn t = {kFanSine[900 - angle], kFanSine[angle]}; return t; }
inline Turn mirror(Turn t) { const Turn m = {t.cos, -t.sin}; return m; }
// Q15 smoothing towards `target` over a time constant given as 32768 / tau (ms).
inline i32 approach(i32 value, i32 target, i32 ms, i32 rate) {
    const i32 diff = target - value;
    const i32 step = (diff * ms >> 4) * rate >> 11;
    return (diff >= 0 ? step >= diff : step <= diff) ? target : value + step;
}
}

void display_reset(DisplayState& s) {
    s.serial = s.track = s.initialized = 0;
    s.seed = 0x1234567u;
    s.scroll = 0;
    s.lfo = 0x40000000u;
    s.age = 4000;
    s.clock = 0;
    s.energy = 0;
}

void display(DisplayState& s, const opxy::draw::Input& in, Frame& f) {
    using namespace screen;  // names below are qualified: the host tests compile engine.cpp beside this file
    const bool reduced = in.reduced_motion != 0;
    const i32 elapsed = reduced ? 0 : opxy::draw::clamp(in.elapsed, 0, 205);  // Q10 s, at most 0.2 s a frame
    const i32 ms = elapsed * 1000 >> 10;
    const u32 shape = screen::position(in.slots[0]), buzz = screen::position(in.slots[1]);
    const u32 mod = screen::position(in.slots[2]), drive = screen::position(in.slots[3]);
    const u32 tone = screen::position(in.slots[4]), floor = screen::position(in.slots[5]);
    const u32 rate = screen::position(in.slots[6]), filter = screen::position(in.slots[7]);
    const bool known = in.held_notes <= 128;
    const u32 held = known ? in.held_notes : 0;

    // Notes: a new start flares the head and restarts the screen's LFO at its peak, as the voice does.
    const bool fresh = !s.initialized || s.track != in.track;
    if (fresh) s.age = 4000;
    else if (s.serial != in.note_serial) { s.age = 0; s.lfo = 0x40000000u; }
    s.initialized = 1;
    s.serial = in.note_serial;
    s.track = in.track;
    s.age = opxy::draw::clamp(s.age + (reduced ? 4000 : ms), 0, 4000);
    // Activity rises within a frame or two of a hold, more for a chord, and falls through the release.
    const i32 target = held ? 27000 + 1900 * static_cast<i32>(held < 3 ? held : 3) : 0;
    s.energy = screen::approach(s.energy, target, reduced ? 205 : ms, target > s.energy ? 1311 : 126);
    const i32 energy = s.energy;
    const u32 tick = screen::ticks(static_cast<u32>(s.clock));
    s.clock = (s.clock + ms) & 0xfffff;
    if (!reduced && screen::ticks(static_cast<u32>(s.clock)) != tick) s.seed = screen::hash(s.seed + 0x9e3779b9u);  // the sparkle, at 30 Hz
    // The LFO advances by the samples this frame stands for (phase arithmetic wraps exactly).
    const u32 samples = static_cast<u32>(elapsed * 44100 >> 10);
    const u32 increment = screen::along(kRateInc, rate);
    s.lfo += increment * samples;
    // An LFO faster than about 9 Hz moves too far between frames to show: by 21 Hz the screen shows
    // the noise level it averages instead (the open half of its cycle), so it never aliases.
    const i32 cycles = static_cast<i32>((increment >> 8) * samples >> 8);  // Q16 per frame
    const i32 steady = cycles <= 9830 ? 32768 : cycles >= 22938 ? 0 : static_cast<i32>(screen::over_13108(static_cast<u32>(22938 - cycles) << 15));
    const i32 lfo_raw = screen::wave_sine(s.lfo);
    // The travel towards the head: a third of a cycle a second at rest, 1.2 held, faster for a higher note.
    i32 pitch = 1024;
    if (held && in.highest_note < 128) pitch = opxy::draw::clamp(1024 + (static_cast<i32>(in.highest_note) - 36) * 20, 640, 2048);
    const u32 rest = 1503238u, moving = (5153960u >> 4) * static_cast<u32>(pitch) >> 6;  // phase per ms
    const u32 speed = rest + static_cast<u32>(static_cast<i32>((moving - rest) >> 8) * energy >> 7);
    s.scroll += speed * static_cast<u32>(ms);

    // Headers: Wave's shape, Tone's filter, Mod's ends, Rate in Hz, Filter's cutoff, the rest in %.
    for (u32 c = 0; c < 4; ++c) f.header[c][0] = 0;
    if (in.shown[0] == 0) copy(f.header[0], header_capacity, wave_name(shape));
    else if (in.shown[0] == 4) screen::tone_text(f.header[0], tone);
    if (in.shown[1] == 1 || in.shown[1] == 5) screen::percent_text(f.header[1], in.slots[in.shown[1]]);
    if (in.shown[2] == 2 && mod < 656) copy(f.header[2], header_capacity, "wave");
    else if (in.shown[2] == 2 && mod > 64880) copy(f.header[2], header_capacity, "lfo");
    else if (in.shown[2] == 2) screen::percent_text(f.header[2], in.slots[2]);
    else if (in.shown[2] == 6) rate_text(f.header[2], rate);
    if (in.shown[3] == 3) screen::percent_text(f.header[3], in.slots[3]);
    else if (in.shown[3] == 7) screen::filter_text(f.header[3], filter);

    // Drive: the engine's curve and fade-in (they shape the swell), and how thick everything is drawn.
    const i32 d = static_cast<i32>(drive >> 1);
    const i32 d2 = opxy::q31::multiply(d, d << 16);
    const i32 push = 171 + (opxy::q31::multiply(d2, d << 16) * 3925 >> 15);
    const i32 wet = drive >= 13107 ? 16384 : static_cast<i32>(screen::over_13107(drive << 14));
    const u32 ink = (drive >> 14) * 4;                                   // the weight bank's first palette entry
    const i32 fat_drive = 1024 + static_cast<i32>(drive * 205 >> 16);   // facets up to 20 % fatter
    const i32 swell = 23591 * (18000 + (energy * 14767 >> 15)) >> 15;   // unchanged
    const i32 fat = 1068;                                                 // unchanged
    // The engine's taper: the 1024x-law position with the same cutoff, faded out over the top 5 %.
    const u32 closed = filter >= 65535 ? 0 : 65535 - ((filter < 62258 ? filter : 62258) * 20696u >> 15);
    const i32 fade = filter <= 62258 ? 32768 : static_cast<i32>((65535 - filter) * 10u);
    const i32 smooth = closed ? screen::along(kFilterSmooth, closed) * fade >> 15 : 0;
    // Filter tames the body: closing it on a bright wave (saw, square, or a driven one) dims the
    // facets by up to four greys; a sine has nothing to lose, so it stays lit. Never the noise.
    const u32 bright = shape + (drive * drive >> 16);
    const i32 dim = closed ? screen::along(kFilterTame, closed) * fade >> 15 : 0;  // the wave's brightness loss
    const i32 tame = (dim * static_cast<i32>(bright > 65535 ? 65535 : bright) >> 16) >> 3;  // Q10, up to four greys
    const i32 mix = static_cast<i32>(mod >> 1);
    const i32 b = screen::along(kBuzzTaper, buzz);  // Buzz^1.5, as the engine
    const i32 base = static_cast<i32>((floor >> 8) * (floor >> 8) >> 1);
    // Tone: the lit shard's grey and the shards' grain (SPARK scale, Q10: 1.22 dark .. 0.51 bright).
    const u32 lit = tone < 26214 ? kG2 : tone < 43254 ? kG1 : kWhite;
    const i32 grain = 1245 - static_cast<i32>(tone * 721 >> 16);
    const i32 pop = reduced ? 0 : screen::pop_at(s.age);                 // Q15, 32767 on a note start

    i32 head_level = 0;
    for (u32 k = 0; k <= kStations; ++k) {
        const u32 phase = s.scroll - k * kSpacing;
        const i32 raw = shape_at(phase, shape);
        const i32 w = raw + ((screen::wave_sine(phase) - raw) * smooth >> 15);
        const i32 dw = driven(w, push, wet);
        const i32 m = raw + ((lfo_raw - raw) * mix >> 15);
        i32 level = opxy::draw::clamp(base + (m * b >> 15), 0, 32767);
        if (steady < 32768) {
            const i32 wave_part = (raw * (32768 - mix) >> 15) * b >> 15;
            const i32 average = opxy::draw::clamp(base + wave_part + ((mix * b >> 15) * 10430 >> 15), 0, 32767);  // b / pi
            level = average + ((level - average) * steady >> 15);
        }
        if (k == kStations) { head_level = level; break; }
        const i32 x = (52 + static_cast<i32>(k) * 30) * unit, y = 128 * unit;
        i32 size = kTaper[k] * (20316 + (((dw + 32768) >> 1) * swell >> 15)) >> 15;   // unchanged
        size = opxy::draw::clamp(size * fat >> 10, 64, 2048);                        // unchanged
        i32 glow = kGlow[k] * (14746 + (energy * 18022 >> 15)) >> 15;  // unchanged
        const i32 front = static_cast<i32>(kStations - 1 - k) * 16;
        if (s.age >= front && s.age < front + 110) glow += 1024;                     // unchanged
        const u32 shade = static_cast<u32>(opxy::draw::clamp((glow - tame) >> 10, 0, 3));
        const i32 facet = opxy::draw::clamp((size * 710 >> 10) * fat_drive >> 10, 64, 2048);
        place(f, kFacet + k, x, y, facet, ink + shade, (kFilled >> k) & 1 ? fill_and_stroke : stroke);
        // The noise: up to three rings of mirrored shards beyond the facet's edge.
        const i32 edge = facet * 13 + 2 * unit;
        i32 sparkle = 0;
        for (u32 j = 0; j < 3; ++j) {
            const u32 up = kShard + 24 * j + k, down = up + 12;
            if (level < kThreshold[j]) { hide(f, up); hide(f, down); continue; }
            const i32 J = static_cast<i32>(j);
            const i32 fan = (180 + 300 * J) * (19661 + (level * 13107 >> 15)) >> 15;   // 18°/48°/78° x (0.6 + 0.4 level)
            const i32 reach = edge + (level * (16 + 16 * J) >> 5);                     // + 16/32/48 px x level
            const i32 sx = x - (2 + 4 * J) * unit;
            if (j < 2) sparkle = static_cast<i32>(screen::hash(s.seed ^ (k * 0x85ebca6bu) ^ (j * 0x27d4eb2fu)) >> 17);
            const u32 paint = ink + (sparkle < level + (held ? level >> 1 : 0) ? lit : kG3);
            const i32 scale = grain * (1024 - 184 * J) >> 10;
            const Turn wing = fan_turn(fan);
            place(f, up, sx, y - reach, scale, paint, fill_and_stroke);
            turn(f, up, screen::mirror(wing));
            place(f, down, sx, y + reach, scale, paint, fill_and_stroke);
            turn(f, down, wing);
        }
    }

    // The head: nudged forward by the pop, which springs back once past rest and settles.
    const i32 hx = 420 * unit + (pop * 6 >> 5), hy = 128 * unit;
    const i32 hs = 878 + (energy * 88 >> 15) + (pop * 132 >> 15);
    if (!reduced && s.age < 260)
        place(f, kFlare, hx, hy, opxy::draw::clamp(hs + (s.age * 9 >> 2), 64, 2048), ink + (s.age < 130 ? kWhite : kG3), stroke);
    else
        hide(f, kFlare);
    place(f, kHead, hx, hy, hs, ink + (energy > 8000 ? kWhite : kG1), stroke);
    place(f, kCore, hx, hy, hs * 410 >> 10, ink + kWhite, fill_and_stroke);
    // The crown: the head's noise as the same three rings, always lit.
    for (u32 j = 0; j < 3; ++j) {
        const u32 up = kCrown + 2 * j, down = up + 1;
        if (head_level < kThreshold[j]) { hide(f, up); hide(f, down); continue; }
        const i32 J = static_cast<i32>(j);
        const Turn wing = fan_turn(250 + 250 * J);                                     // 25°/50°/75°
        const i32 reach = 22 * unit + (head_level * (14 + 12 * J) >> 5);
        place(f, up, hx - 6 * J * unit, hy - reach, grain, ink + lit, fill_and_stroke);
        turn(f, up, screen::mirror(wing));
        place(f, down, hx - 6 * J * unit, hy + reach, grain, ink + lit, fill_and_stroke);
        turn(f, down, wing);
    }
}
}
