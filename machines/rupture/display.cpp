#include "display.h"
#include "family.h"
#include "shape.h"

// Rupture's screen: a seismograph.
//
// A pen on an arm writes the voice onto paper that scrolls left a steady
// 3 px a frame (about 180 px/s), so the screen keeps the last 2 s of history. Every strike of the
// gesture (the same gesture() the voice runs, so Pattern's slam, twice, roll
// and ring land as one, two or four bursts, or one that rings on) scrawls a burst: as tall
// as Tear makes the strike, as long as Strike lasts. Behind each strike the
// comb rings, a sine tail as deep as Metal's wet share that dies away as the
// comb's feedback lets it (three of its decay times: about 0.2 s at Metal 0,
// 1.5 s at 100). Body sets how fine the burst's grain is and how fast the tail
// rings; Hollow plus writes with a split, hollow nib (a double line). Heat is
// the ink: after a strike the newest stretch of trace and the nib run orange,
// thicker when hotter, and cool as the strike fades. The clean sub is a slow
// swell of the baseline while a note sounds.
//
// The burst's grain is a fixed hash sequence (deterministic, never per-frame
// noise); a held note keeps the pen alive with a 1 px hum. Display code only.
namespace rupture {
namespace {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
using family::clampi;

// Layout, pixels: the centre line, the nib's x, the pivot's x; each path's centre.
const i32 kMidY = 121, kPenX = 380, kPivotX = 468;
const i32 kPathX[3] = {80, 200, 320};
// Paper: 4 px per sample at ~180 px/s (45 samples a second); a time line every
// 12 samples (48 px, about 0.27 s), eight of them between the outer rules.
const i32 kSampleStep = 4, kSpeed = 180, kLines = 8, kLineSamples = 12;
const i32 kRuleY[7] = {0, -26, 26, -52, 52, -78, 78};
// The trace's reach above and below the centre line, Q10 px.
const i32 kReach = 76 * 1024;
// Nodes.
const u32 kTrace = 0, kArm = 3, kPivot = 4, kNib = 5, kRules = 6, kTimeLines = 13;
// Palette.
const u32 kInk = 0, kHot = 1, kWarm = 2, kArmShade = 3, kNibShade = 4, kNibHot = 5, kEmber = 6;
// Heat's ink, coolest first: white, then orange at 1.5, 2 and 2.5 px.
const u32 kInks[4] = {kInk, kWarm, kEmber, kHot};

const char* const kPatternNames[kPatterns] = {"slam", "twice", "roll", "ring"};
const char* const kBodyNames[kBodies] = {"x1", "x2", "x3", "x4", "x6", "x8"};
// Body: samples per burst grain (coarse to fine), and the tail's ring rate,
// Q10 tenths of a degree per Q10 second (5 .. 10 Hz; 40 samples a second
// would alias anything faster).
const opxy::u8 kGrain[kBodies] = {3, 2, 2, 1, 1, 1};
const i32 kRingRate[kBodies] = {18000, 21600, 25200, 28800, 32400, 36000};
const i32 kTurn = 3600 << 10;

// Gain spans 11468..28834. Seed the root, bandwidth and decay at 256-step
// gain intervals, then correct against their exact integer definitions. Across
// the entire range the seeds differ by at most 2, 1 and 1 respectively.
struct CombSeed { opxy::u16 root, band, tau; };
const CombSeed kCombSeed[70] = {
    {19211, 11674, 62}, {19429, 11406, 63}, {19643, 11146, 64}, {19856, 10892, 64},
    {20066, 10645, 65}, {20274, 10404, 66}, {20480, 10169, 67}, {20683, 9940, 68},
    {20885, 9716, 69}, {21085, 9497, 69}, {21283, 9283, 70}, {21479, 9074, 71},
    {21673, 8870, 72}, {21866, 8669, 73}, {22057, 8473, 74}, {22246, 8281, 76},
    {22434, 8093, 77}, {22620, 7908, 78}, {22805, 7727, 79}, {22988, 7549, 80},
    {23170, 7375, 82}, {23350, 7204, 83}, {23529, 7035, 84}, {23707, 6870, 86},
    {23883, 6707, 87}, {24058, 6548, 88}, {24232, 6390, 90}, {24404, 6236, 92},
    {24576, 6084, 93}, {24746, 5934, 95}, {24914, 5787, 97}, {25082, 5642, 99},
    {25249, 5498, 100}, {25415, 5358, 102}, {25579, 5219, 104}, {25742, 5082, 107},
    {25905, 4947, 109}, {26066, 4814, 111}, {26227, 4683, 114}, {26386, 4553, 116},
    {26545, 4425, 119}, {26702, 4299, 122}, {26859, 4175, 124}, {27014, 4052, 128},
    {27169, 3931, 131}, {27323, 3811, 134}, {27476, 3692, 138}, {27629, 3575, 141},
    {27780, 3460, 145}, {27930, 3345, 149}, {28080, 3233, 154}, {28229, 3121, 159},
    {28377, 3010, 164}, {28525, 2901, 169}, {28672, 2793, 174}, {28817, 2687, 180},
    {28963, 2581, 187}, {29107, 2476, 194}, {29251, 2373, 201}, {29394, 2270, 209},
    {29536, 2169, 218}, {29678, 2069, 228}, {29819, 1969, 238}, {29959, 1871, 249},
    {30099, 1774, 262}, {30238, 1677, 276}, {30376, 1582, 291}, {30514, 1487, 308},
    {30651, 1393, 328}, {30788, 1300, 349},
};
void coefficients(i32 g, i32& band, i32& tau) {
    const CombSeed* seed = kCombSeed + (g >> 8) - 44;
    const i32 part = g & 255;
    i32 root = seed[0].root + ((seed[1].root - seed[0].root) * part >> 8);
    const i32 square = g << 15;
    while (root * root > square) --root;
    while ((root + 1) * (root + 1) <= square) ++root;
    const i32 gap = 32768 - g, numerator = gap * 10430;
    band = seed[0].band + ((seed[1].band - seed[0].band) * part >> 8);
    while (band * root > numerator) --band;
    while ((band + 1) * root <= numerator) ++band;
    tau = seed[0].tau + ((seed[1].tau - seed[0].tau) * part >> 8);
    while (tau * gap > 41 * 32768) --tau;
    while ((tau + 1) * gap <= 41 * 32768) ++tau;
}

// Common captions already padded to the SDK header width.
const char kAmount[126][header_capacity] = {
    "0db", "1db", "2db", "3db", "4db", "5db", "6db", "7db", "8db",
    "9db", "10db", "11db", "12db", "13db", "14db", "15db", "16db", "17db",
    "18db", "19db", "20db", "21db", "22db", "23db", "24db", "0%", "1%",
    "2%", "3%", "4%", "5%", "6%", "7%", "8%", "9%", "10%",
    "11%", "12%", "13%", "14%", "15%", "16%", "17%", "18%", "19%",
    "20%", "21%", "22%", "23%", "24%", "25%", "26%", "27%", "28%",
    "29%", "30%", "31%", "32%", "33%", "34%", "35%", "36%", "37%",
    "38%", "39%", "40%", "41%", "42%", "43%", "44%", "45%", "46%",
    "47%", "48%", "49%", "50%", "51%", "52%", "53%", "54%", "55%",
    "56%", "57%", "58%", "59%", "60%", "61%", "62%", "63%", "64%",
    "65%", "66%", "67%", "68%", "69%", "70%", "71%", "72%", "73%",
    "74%", "75%", "76%", "77%", "78%", "79%", "80%", "81%", "82%",
    "83%", "84%", "85%", "86%", "87%", "88%", "89%", "90%", "91%",
    "92%", "93%", "94%", "95%", "96%", "97%", "98%", "99%", "100%",
};
void amount(char* out, u32 index) {
    const char* text = kAmount[index];
    for (u32 i = 0; i < header_capacity; ++i) out[i] = text[i];
}

// Captions here are at most three digits (994 ms), or 1.0 .. 1.2 s.
// Rounded-up Q31 reciprocals give exact /10 and /100 over these bounds.
void number(char* out, u32 capacity, u32 value, const char* suffix) {
    u32 n = 0;
    if (value >= 100) {
        const u32 hundreds = opxy::q31::multiply(static_cast<i32>(value), 21474837);
        out[n++] = static_cast<char>('0' + hundreds);
        value -= hundreds * 100;
        const u32 tens = opxy::q31::multiply(static_cast<i32>(value), 214748365);
        out[n++] = static_cast<char>('0' + tens);
        value -= tens * 10;
    } else if (value >= 10) {
        const u32 tens = opxy::q31::multiply(static_cast<i32>(value), 214748365);
        out[n++] = static_cast<char>('0' + tens);
        value -= tens * 10;
    }
    out[n++] = static_cast<char>('0' + value);
    while (*suffix) out[n++] = *suffix++;
    while (n < capacity) out[n++] = 0;
}
// "40ms" .. "99ms", ".10s" .. ".99s", "1.0s" ..: three-digit milliseconds overran the
// header slot on the device (task 2700), so they read as hundredths of a second.
void duration(char* out, u32 capacity, u32 ms) {
    if (ms < 100) { number(out, capacity, ms, "ms"); return; }
    if (ms < 995) {
        const u32 h = opxy::q31::multiply(static_cast<i32>(ms + 5), 214748365);  // (ms + 5) / 10, 10 .. 99
        const u32 tens = opxy::q31::multiply(static_cast<i32>(h), 214748365);
        out[0] = '.';
        out[1] = static_cast<char>('0' + tens);
        out[2] = static_cast<char>('0' + h - tens * 10);
        out[3] = 's';
        for (u32 n = 4; n < capacity; ++n) out[n] = 0;
        return;
    }
    const i32 tenths = opxy::q31::multiply(static_cast<i32>(ms + 50), 21474837);
    const i32 whole = opxy::q31::multiply(tenths, 214748365);
    out[0] = static_cast<char>('0' + whole);
    out[1] = '.';
    out[2] = static_cast<char>('0' + tenths - whole * 10);
    out[3] = 's';
    for (u32 n = 4; n < capacity; ++n) out[n] = 0;
}

// The burst's next grain, Q15: alternating up and down (a pen scrawls, it
// never drifts to one side) by 0.7 .. 1 of the reach, from a fixed integer
// hash of a counter.
opxy::i16 grain(u32 n) {
    u32 h = n ^ (n >> 16);
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    const i32 size = 22938 + static_cast<i32>((h & 32767u) * 9829u >> 15);
    return static_cast<opxy::i16>(n & 1 ? -size : size);
}

// One ribbon point, Q10 path units at scale 2 (half a pixel each).
void put(Frame::path_type& path, u32 i, i32 x, i32 y) {
    path.points[i].x = x >> 1;
    path.points[i].y = y >> 1;
}
}

void display_reset(DisplayState& state) {
    state.time = 65536;
    state.serial = state.track = state.initialized = 0;
    state.key = 1;
    state.which = 255;
    state.energy = 0;
    state.tail = 0;
    state.comb = 0;
    state.ring = state.swell = 0;
    state.phase = state.drift = 0;
    state.scroll = 0;
    state.seed = 0;
    state.grain = 0;
    state.hold = 0;
    state.head = 0;
    state.glow = 0;
    state.tick = 0;
    state.pad = 0;
    for (u32 i = 0; i < kSamples; ++i) state.history[i] = 0;
    state.notes.reset();
}

void display(DisplayState& state, const Input& input, Frame& frame) {
    const bool still = input.reduced_motion != 0;
    const i32 elapsed = still ? 0 : clampi(input.elapsed, 0, 205);
    const i32 metal = static_cast<i32>(position(input.slots[0]) >> 1);  // Q15, as the voice
    const u32 tear = position(input.slots[1]), strike = position(input.slots[2]);
    const u32 heat = position(input.slots[3]);
    const bool split = choice(input.slots[4], 2) == 1;  // Hollow plus: a split nib
    const u32 bodyIndex = choice(input.slots[5], kBodies);
    const u32 pattern = choice(input.slots[6], kPatterns);
    const u32 sub = position(input.slots[7]);

    // Caption identities fit exactly in 7 + 7 + 11 + 7 bits, including
    // their units/enums. Keep the output until any caption or frame changes.
    const u32 a = input.shown[0] == 4 ? 101 + choice(input.parameters[0], 2)
        : (position(input.parameters[0]) * 100 + 32768) >> 16;
    const u32 b = input.shown[1] == 5 ? 101 + choice(input.parameters[1], kBodies)
        : (position(input.parameters[1]) * 100 + 32768) >> 16;
    const u32 c = input.shown[2] == 6 ? 1201 + choice(input.parameters[2], kPatterns)
        : along(kStrikeMs, position(input.parameters[2]));
    const u32 d = input.shown[3] == 7 ? 25 + ((position(input.parameters[3]) * 100 + 32768) >> 16)
        : (position(input.parameters[3]) * 24 + 32768) >> 16;
    const u32 headers = a | (b << 7) | (c << 14) | (d << 25);
    if (!state.initialized || !frame.paths[0].key || state.headers != headers) {
        if (a >= 101) copy(frame.header[0], sizeof(frame.header[0]), a == 101 ? "neg" : "pos");  // = the definition labels
        else amount(frame.header[0], 25 + a);
        if (b >= 101) copy(frame.header[1], sizeof(frame.header[1]), kBodyNames[b - 101]);
        else amount(frame.header[1], 25 + b);
        if (c >= 1201) copy(frame.header[2], sizeof(frame.header[2]), kPatternNames[c - 1201]);
        else duration(frame.header[2], sizeof(frame.header[2]), c);
        amount(frame.header[3], d);
        state.headers = headers;
    }

    // Notes. A start restarts the gesture, as the voice does; a track change
    // or the first frame never fabricates one.
    const NoteEvents events = state.notes.update(input);
    const bool known = input.held_notes <= 128;
    bool started = false;
    if (!state.initialized || state.track != input.track) {
        state.time = 65536;
        state.which = 255;
        state.energy = state.tail = 0;
        state.ring = state.swell = state.glow = 0;
    } else if (input.note_serial != state.serial) {
        state.time = 0;
        state.which = 255;
        started = true;
    }
    state.track = input.track;
    state.serial = input.note_serial;
    if (state.time < 65536) {
        state.time += static_cast<u32>(elapsed) * 64000u / along(kStrikeMs, strike);  // Q10 s -> Q16 of Strike
        if (state.time > 65536) state.time = 65536;
    }
    if (events.hold_ended) state.tail = 205;  // the amp's release, about 0.2 s
    else if (known && input.held_notes) state.tail = 0;
    else state.tail = state.tail > elapsed ? state.tail - elapsed : 0;
    const bool sounding = known ? (input.held_notes != 0 || state.tail > 0 || started) : state.time < 65536;

    // The gesture, as the voice runs it; a new strike of the pattern (the
    // note's, or its next) is an impact.
    u32 which;
    const i32 e = gesture(pattern, state.time, which);
    const bool struck = state.which != which && e > 0 && state.time < 65536 && !still;
    state.which = which;
    if (still) state.energy = 0;  // the truthful still pose: the paper stops, the pen rests
    else if (sounding) state.energy = e;
    else if (state.energy && elapsed) state.energy += (0 - state.energy) * elapsed / (elapsed + 154);  // relaxes over ~150 ms
    const i32 energy = state.energy;


    // A track change or the first frame starts on clean paper.
    if (!state.initialized || state.track != input.track) {
        for (u32 i = 0; i < kSamples; ++i) state.history[i] = 0;
        state.scroll = 0;
        state.head = 0;
        state.hold = 0;
    }

    // The comb's ring decay, as its feedback g sets it (Q10 s), cached on g.
    const i32 g = comb_gain(metal) >> 16;  // Q15
    i32 tau;
    if (state.initialized && (state.comb & 32767u) == static_cast<u32>(g)) {
        tau = static_cast<i32>(state.comb >> 15);
    } else {
        i32 band;
        coefficients(g, band, tau);
        state.comb = static_cast<u32>(g) | (static_cast<u32>(tau) << 15);
    }

    // A strike rings the comb: a tail as deep as Metal's wet share (6 .. 22 px).
    if (struck) {
        const i32 depth = 24 * (comb_wet(metal) >> 5) * (e >> 5) >> 10;  // Q10 px
        if (depth > state.ring) state.ring = depth;
        // The ink holds the pattern's strongest strike (its peak, not this
        // frame's sample of it), so Roll's quieter later strikes keep it warm.
        const i32 peak = pattern == 2 ? kRatchet[which] : pattern == 1 && which ? 19661 : 32767;
        if (peak > state.glow) state.glow = static_cast<opxy::u16>(peak > 32767 ? 32767 : peak);
    }
    if (elapsed) {
        // Three decay times: the tail stays visible about as long as it is heard.
        if (state.ring) state.ring -= state.ring * elapsed / (elapsed + 3 * tau);
        // Hotter ink cools slower: ~0.15 s at 0 dB to ~0.6 s at 24 dB.
        const i32 cool = 154 + (static_cast<i32>(heat >> 6) * 461 >> 10);
        if (state.glow) state.glow = static_cast<opxy::u16>(state.glow - state.glow * elapsed / (elapsed + cool));
        // Up to two turns in a late frame (205 ms at 10 Hz).
        state.phase += static_cast<u32>(elapsed * kRingRate[bodyIndex]);
        while (state.phase >= static_cast<u32>(kTurn)) state.phase -= kTurn;
        state.drift += static_cast<u32>(elapsed) * 4500;  // 1.25 Hz
        if (state.drift >= static_cast<u32>(kTurn)) state.drift -= kTurn;
        // The sub's swell eases toward its level (0 .. 10 px) over ~0.2 s.
        const i32 target = sounding ? static_cast<i32>(sub * 10 >> 6) : 0;  // Q10 px
        state.swell += (target - state.swell) * elapsed / (elapsed + 205);
    }
    // While a note sounds the saw keeps the comb talking: a 1 px hum. Ring's
    // steady excitation (half a strike, forever) keeps the tail at half a
    // strike's depth instead: the comb rings on rather than the pen scrawling.
    if (sounding && !still) {
        const i32 hum = pattern == 3 ? 12 * (comb_wet(metal) >> 5) * (16384 >> 5) >> 10 : unit;
        if (state.ring < hum) state.ring = hum;
    }

    // The pen: burst + tail + swell, Q10 px above the centre line.
    if (!state.hold) {
        state.grain = grain(state.seed++);
        state.hold = kGrain[bodyIndex];
    }
    i32 pen = 0;
    if (!still) {
        const i32 reach = 20 * unit + static_cast<i32>(tear * 56 >> 6);  // 20 .. 76 px at a full strike
        // The strike's energy drawn as loudness, e(2 - e): a strike reads as a
        // full burst, not as its first sample. Ring bursts only on its onset
        // (energy above its steady half), rescaled to a full strike.
        i32 en = energy > 32767 ? 32767 : energy;
        if (pattern == 3) en = en > 16384 ? (en - 16384) * 2 : 0;
        if (en > 32767) en = 32767;
        const i32 loud = en * (65536 - en) >> 15;  // Q15, 0 .. 32768
        const i32 burst = state.grain * (loud > 32767 ? 32767 : loud) >> 15;  // Q15
        pen = burst * (reach >> 6) >> 9;
        pen += state.ring * family::sine(static_cast<i32>(state.phase >> 10)) >> 10;
        // The sub lifts the baseline steadily and swells on top, swell (1 + sin) / 2,
        // so every sounding frame shows it.
        pen += state.swell * (1024 + family::sine(static_cast<i32>(state.drift >> 10))) >> 11;
        pen = clampi(pen, -kReach, kReach);
    }

    // Reduced motion: the paper stays put, so a note writes its whole strike
    // in place, ending at the nib: the burst as tall as Tear makes it, as
    // long as Strike (45 samples a second, 4 .. 60 of them), shaped by the
    // same gesture() and loudness as the moving pen.
    if (still && started) {
        const i32 reach = 20 * unit + static_cast<i32>(tear * 56 >> 6);
        u32 n = along(kStrikeMs, strike) * 45 / 1000;
        n = n < 4 ? 4 : n > 60 ? 60 : n;
        const opxy::dsp::Reciprocal per = opxy::dsp::reciprocal(n);
        u32 at = state.head + kSamples - n;
        if (at >= kSamples) at -= kSamples;
        for (u32 j = 0; j < n; ++j) {
            u32 w;
            i32 en = gesture(pattern, opxy::dsp::divide(j * 65536, per), w);
            if (en > 32767) en = 32767;
            if (pattern == 3) en = en > 16384 ? (en - 16384) * 2 : 0;
            if (en > 32767) en = 32767;
            const i32 loud = en * (65536 - en) >> 15;
            const i32 burst = grain(state.seed++) * (loud > 32767 ? 32767 : loud) >> 15;
            state.history[at] = static_cast<opxy::i16>((burst * (reach >> 6) >> 9) >> 6);
            at = at + 1 == kSamples ? 0 : at + 1;
        }
    }

    // The paper moves; every 4 px the pen's value is committed to history.
    if (elapsed) {
        // Whole pixels a frame (3 at 60 Hz): fractional steps alternated
        // 3, 3, 2 px and the paper shimmered (task 2743).
        state.scroll += ((elapsed * kSpeed + 512) >> 10) * unit;
        while (state.scroll >= kSampleStep * unit) {
            state.scroll -= kSampleStep * unit;
            state.history[state.head] = static_cast<opxy::i16>(pen >> 6);
            state.head = static_cast<opxy::u8>(state.head + 1 == kSamples ? 0 : state.head + 1);
            if (state.hold) --state.hold;
            state.tick = static_cast<opxy::u8>(state.tick + 1 == kLineSamples ? 0 : state.tick + 1);
        }
    }
    const i32 frac = state.scroll;  // Q10 px, 0 .. 4 px

    // The ink: orange behind a strike when Heat is up, hotter = thicker and a
    // longer stretch (the newest third, then the middle third too), cooling
    // slower. While a note sounds the drive never stops, so the ink keeps a
    // half of Heat's warmth.
    i32 warmth = static_cast<i32>(heat >> 1) * state.glow >> 15;  // Q15
    if (sounding && !still && warmth < static_cast<i32>(heat >> 2)) warmth = static_cast<i32>(heat >> 2);
    const u32 newest = warmth < 1638 ? 0 : warmth < 8192 ? 1 : warmth < 14746 ? 2 : 3;
    const u32 middle = warmth < 16384 ? 0 : warmth < 21299 ? 1 : warmth < 26214 ? 2 : 3;
    const i32 gap = split ? 5 * unit : unit;  // the ribbon's return: a split nib, or a 1 px line

    // The trace: path k holds samples 30k .. 30k + 30; sample 90 is the live pen.
    u32 at = state.head;  // the oldest committed sample
    for (u32 k = 0; k < 3; ++k) {
        auto& path = frame.paths[kTrace + k];
        i32 x = -60 * unit - frac;
        for (u32 j = 0; j <= 30; ++j, x += kSampleStep * unit) {
            i32 y, px = x;
            if (k == 2 && j == 30) { y = pen; px = 60 * unit; }
            else {
                y = static_cast<i32>(state.history[at]) << 6;
                if (j < 30) at = at + 1 == kSamples ? 0 : at + 1;
            }
            put(path, j, px, -y);
            put(path, 63 - j, px, gap - y);
        }
        path.points[31] = path.points[30];
        path.points[32] = path.points[33];
        place(frame, kTrace + k, kPathX[k] * unit, kMidY * unit, 2 * unit, kInks[k == 2 ? newest : k == 1 ? middle : 0], stroke);
    }

    // The arm, pivot to nib, and the nib. The knobs set the pen's mechanics
    // live, so a turn shows on its frame while the paper keeps its history:
    // Tear cocks the pivot up to 16 px (how far a strike throws the pen),
    // Strike sizes the pivot (4 .. 8 px: a heavier swing, a longer strike),
    // Metal thickens the arm (1.5 .. 4.5 px: how long it rings).
    {
        auto& path = frame.paths[kArm];
        const i32 lift = static_cast<i32>(tear >> 6) * 16;  // Q10 px
        const i32 thick = 3 * unit / 2 + (metal * 3 * unit >> 15);
        // 31 equal steps from the pivot; the last lands exactly on the nib.
        const i32 dx = (kPenX - kPivotX) * unit, sx = dx / 31, sy = (lift - pen) / 31;
        i32 x = 0, y = 0;
        for (u32 j = 0; j < 31; ++j, x += sx, y += sy) {
            put(path, j, x, y);
            put(path, 63 - j, x, y + thick);
        }
        put(path, 31, dx, lift - pen);
        put(path, 32, dx, thick + lift - pen);
        const i32 pivot = 683 + (static_cast<i32>(strike >> 6) * 683 >> 10);
        place(frame, kArm, kPivotX * unit, kMidY * unit - lift, 2 * unit, kArmShade, stroke);
        place(frame, kPivot, kPivotX * unit, kMidY * unit - lift, pivot, kArmShade, fill_and_stroke);
        // The nib grows with Heat (3.5 .. 6.5 px) and glows while the ink is warm.
        const i32 nib = unit + (static_cast<i32>(heat >> 6) * 877 >> 10);
        place(frame, kNib, kPenX * unit, kMidY * unit - pen, nib, newest ? kNibHot : kNibShade, fill_and_stroke);
    }

    // The paper's rules stay put; its time lines travel with it.
    {
        for (u32 r = 0; r < 7; ++r) place(frame, kRules + r, 240 * unit, (kMidY + kRuleY[r]) * unit, unit, kInk, keep);
        const i32 offset = static_cast<i32>(state.tick) * kSampleStep * unit + frac;  // 0 .. 48 px
        for (u32 l = 0; l < static_cast<u32>(kLines); ++l)
            place(frame, kTimeLines + l, kPenX * unit - static_cast<i32>(l) * 48 * unit - offset, kMidY * unit, unit, kInk, keep);
    }

    state.initialized = 1;
    state.key = state.key == 0x7ffffffeu ? 1 : state.key + 1;
    for (u32 p = 0; p < Frame::path_count; ++p) frame.paths[p].key = state.key;
}
}
