#pragma once
#include <opxy/types.hpp>

// Patchboy's harmony: which chord each key plays, how it is voiced and led
// from the chord before, and where each of its notes goes. Pure integer code
// with caller-owned state, shared by the router (GUI), the audition voice
// (audio) and the screen.
namespace patchboy {
using opxy::i32;
using opxy::u32;
using opxy::u8;

// Parameter slots, in definition.json order.
enum Slot { kChords, kVoicing, kLead, kStrum, kKey, kScale, kOut, kSplit };

// Chord sets (Chords): stacked thirds of the scale degree each key names, or
// Patchboy's colours on them. Keys outside the scale borrow a major chord.
enum Set { kTriads, kSevenths, kNinths, kSus, kPower, kNeo, kJazz, kSets };
enum Voicing { kClose, kDrop2, kOpen, kSpread, kVoicings };
enum Scale { kMajor, kMinor, kDorian, kMixolydian, kHarmonic, kScales };
// Where the notes go, from track Out upwards: the whole chord; the root an
// octave down, then the chord; the root, the chord without its top and the top
// voice; every voice on its own track; the chord on two tracks.
enum Split { kChord, kBassChord, kBassChordTop, kVoices, kLayer, kSplits };

const u32 kKeys = 12, kOuts = 16;
const u32 kTones = 6;        // notes in a chord, at most
const u32 kNotes = 8;        // notes a key starts: opxy::route_notes
const u32 kStrumMs = 90;     // Strum's widest gap between voices
const i32 kLow = 24, kHigh = 108;  // the range chords stay in

// An enum control's choice, as the native Q31-to-Q15 path quantizes it.
static inline u32 choice(i32 q31, u32 count) {
    const u32 u = q31 < 0 ? 0 : static_cast<u32>(q31) >> 16;  // 0..32767
    const u32 index = (u * count) >> 15;
    return index < count ? index : count - 1;
}
static inline u32 unit15(i32 q31) { return q31 < 0 ? 0 : static_cast<u32>(q31) >> 16; }

struct Settings {
    u32 set, voicing, lead, strum_ms, key, scale, out, split;  // lead 0..256
};
static inline Settings settings(const i32* p) {
    Settings s;
    s.set = choice(p[kChords], kSets);
    s.voicing = choice(p[kVoicing], kVoicings);
    // Lead: 0 plays every chord at home and the top plays pure voice leading.
    // Between them the weight runs 38..187 of 256, the span where the choice
    // between voicings actually changes (#2746: on 0..256 linear the knob was
    // flat over 0-25 % and 60-99 %).
    const u32 lead = unit15(p[kLead]);
    s.lead = lead == 0 ? 0 : lead >= 32767 ? 256 : 38 + ((lead * 150) >> 15);
    const u32 strum = unit15(p[kStrum]);  // 0..32767, eased in: fine control of short rolls
    // / 65025 (255^2) without a divide: x >> 16 is low by less than one.
    const u32 rolled = (strum >> 7) * (strum >> 7) * kStrumMs + 32512;
    u32 ms = rolled >> 16;
    if ((ms + 1) * 65025 <= rolled) ++ms;
    s.strum_ms = ms;
    s.key = choice(p[kKey], kKeys);
    s.scale = choice(p[kScale], kScales);
    s.out = choice(p[kOut], kOuts);
    s.split = choice(p[kSplit], kSplits);
    return s;
}

static const u8 kScaleSteps[kScales][7] = {
    {0, 2, 4, 5, 7, 9, 11},  // major
    {0, 2, 3, 5, 7, 8, 10},  // natural minor
    {0, 2, 3, 5, 7, 9, 10},  // dorian
    {0, 2, 4, 5, 7, 9, 10},  // mixolydian
    {0, 2, 3, 5, 7, 8, 11},  // harmonic minor
};

// Pitch classes without divide calls: (n * 43) >> 9 is n / 12 for every MIDI note.
static inline u32 pitch_class(i32 note) {
    if (static_cast<u32>(note) < 128u) return static_cast<u32>(note - 12 * ((note * 43) >> 9));
    return static_cast<u32>(note % 12 + 12) % 12;
}
// t % 12 for a chord tone (0 <= t < 36).
static inline i32 tone_class(i32 t) {
    while (t >= 12) t -= 12;
    return t;
}

// Each set's scale steps above the degree (0 root, 2 third, 4 fifth, 6 seventh,
// 8 ninth, 12 thirteenth; sus takes the fourth, 3) and how many it stacks.
static const u8 kPicks[kSets][kTones] = {
    {0, 2, 4}, {0, 2, 4, 6}, {0, 2, 4, 6, 8}, {0, 3, 4}, {0, 4, 7}, {0, 2, 6, 8}, {0, 2, 6, 8, 12}};
static const u8 kPickCount[kSets] = {3, 4, 5, 3, 3, 4, 5};
// Borrowed chords: major, with the set's colours (a dominant seventh for 7ths).
static const u8 kBorrowed[kSets][kTones] = {
    {0, 4, 7}, {0, 4, 7, 10}, {0, 4, 7, 10, 14}, {0, 5, 7}, {0, 7, 12}, {0, 4, 11, 14}, {0, 4, 10, 14, 21}};

// A chord: semitones above its root, ascending, tones[0] = 0.
struct Chord {
    u32 count;
    u32 root;      // pitch class
    i32 degree;    // 0..6 in the scale, or -1 for a borrowed chord
    i32 tones[kTones];
};

static inline Chord chord_for(u32 key_pc, const Settings& s) {
    Chord c = {};
    c.root = key_pc;
    u32 rel = key_pc + 12 - s.key;  // (key_pc + 12 - s.key) % 12
    while (rel >= 12) rel -= 12;
    const u8* steps = kScaleSteps[s.scale];
    c.degree = -1;
    for (u32 d = 0; d < 7; ++d) {
        if (steps[d] == rel) c.degree = static_cast<i32>(d);
    }
    c.count = kPickCount[s.set];
    if (c.degree < 0) {
        for (u32 i = 0; i < c.count; ++i) c.tones[i] = kBorrowed[s.set][i];
        return c;
    }
    const u32 d = static_cast<u32>(c.degree);
    for (u32 i = 0; i < c.count; ++i) {
        u32 j = d + kPicks[s.set][i];  // j % 7 and j / 7
        i32 octaves = 0;
        while (j >= 7) j -= 7, octaves += 12;
        c.tones[i] = steps[j] + octaves - steps[d];
    }
    // Sus on a degree whose fourth is augmented (IV of major) takes a second.
    if (s.set == kSus && c.tones[1] == 6) c.tones[1] = d + 1 < 7 ? steps[d + 1] - steps[d] : steps[0] + 12 - steps[d];
    // Power chords are fifth and octave on every degree.
    if (s.set == kPower) c.tones[1] = 7, c.tones[2] = 12;
    return c;
}

static inline void sort(i32* v, u32 n) {
    for (u32 i = 1; i < n; ++i) {
        const i32 x = v[i];
        u32 j = i;
        while (j && v[j - 1] > x) { v[j] = v[j - 1]; --j; }
        v[j] = x;
    }
}

// The chord's pitch classes, ascending, each once.
static inline u32 classes(const Chord& c, i32* out) {
    u32 mask = 0;
    for (u32 i = 0; i < c.count; ++i) mask |= 1u << tone_class(c.tones[i]);
    u32 n = 0;
    for (i32 pc = 0; pc < 12; ++pc) {
        if (mask >> pc & 1) out[n++] = pc;
    }
    return n;
}
// Distinct classes below 12, ascending, then the same an octave up: the
// lowest k raised an octave (inversion k) are ext[k..k+n-1], ascending and
// spanning less than an octave.
static inline void extend(const i32* pcs, u32 n, i32* ext) {
    for (u32 i = 0; i < n; ++i) ext[i] = pcs[i], ext[i + n] = pcs[i] + 12;
}
// A voicing as a fixed reordering of an inversion's notes and their octave
// moves: note i is inversion[order[i]] + moved[i], ascending (the inversion
// spans less than an octave, so no sort is needed): Drop 2's lowered note goes
// first, Open and Spread keep the even voices then the raised odd ones, and
// Spread lowers the first.
struct Spacing { u32 order[kTones]; i32 moved[kTones]; };
static inline void spacing(u32 n, u32 voicing, Spacing& sp) {
    for (u32 i = 0; i < n; ++i) sp.order[i] = i, sp.moved[i] = 0;
    if (voicing == kDrop2 && n >= 3) {
        sp.order[0] = n - 2, sp.moved[0] = -12;
        for (u32 i = 0; i + 2 < n; ++i) sp.order[i + 1] = i;
    } else if (voicing == kOpen || voicing == kSpread) {
        u32 m = 0;
        for (u32 i = 0; i < n; i += 2) sp.order[m++] = i;
        for (u32 i = 1; i < n; i += 2) sp.order[m] = i, sp.moved[m++] = 12;
        if (voicing == kSpread && n) sp.moved[0] -= 12;
    }
}
// The classes on root note r, the lowest `inversion` of them raised an octave,
// spread by the voicing, ascending.
static inline void shape(const i32* pcs, u32 n, i32 r, u32 inversion, u32 voicing, i32* out) {
    i32 ext[2 * kTones];
    extend(pcs, n, ext);
    Spacing sp;
    spacing(n, voicing, sp);
    const i32* rot = ext + (inversion < n ? inversion : n);
    for (u32 i = 0; i < n; ++i) out[i] = r + rot[sp.order[i]] + sp.moved[i];
}
// The chord on root note r: its tones folded into one octave above r, the
// lowest `inversion` of them raised an octave, then spread by the voicing.
static inline u32 voice(const Chord& c, i32 r, u32 inversion, u32 voicing, i32* out) {
    i32 pcs[kTones];
    const u32 n = classes(c, pcs);
    shape(pcs, n, r, inversion, voicing, out);
    return n;
}

static inline i32 absolute(i32 v) { return v < 0 ? -v : v; }
// How far the voices move from one chord to the next, in semitones: matched
// voice by voice when both have as many, else each to its nearest.
static inline i32 movement(const i32* a, u32 an, const i32* b, u32 bn) {
    i32 total = 0;
    if (an == bn) {
        for (u32 i = 0; i < an; ++i) total += absolute(a[i] - b[i]);
        return total;
    }
    for (u32 i = 0; i < bn; ++i) {
        i32 nearest = 127;
        for (u32 k = 0; k < an; ++k) nearest = absolute(a[k] - b[i]) < nearest ? absolute(a[k] - b[i]) : nearest;
        total += nearest;
    }
    return total;
}

// x / m for 0 <= x < 8192 and m = 1..6: ceil(2^16 / m), exact over that range.
static const i32 kInverse[kTones + 1] = {0, 65536, 32768, 21846, 16384, 13108, 10923};

// The voiced chord for a key: Lead 0 plays it in root position where the key
// is; towards 1 it takes the inversion and octave that move the voices least
// from `previous` (prev_count 0: none), pulled back home the less Lead is up.
// Every candidate is voice(c, key + 12 octave, inversion): the key plus that
// inversion's shape, so each shape is built once.
static inline u32 lead(const Chord& c, i32 key, const Settings& s, const i32* previous, u32 prev_count, i32* out) {
    i32 pcs[kTones], ext[2 * kTones];
    const u32 n = classes(c, pcs);
    extend(pcs, n, ext);
    Spacing sp;
    spacing(n, s.voicing, sp);
    const u32 first = sp.order[0], last = sp.order[n - 1];
    const i32 low = sp.moved[0], high = sp.moved[n - 1];
    // With nothing to lead from (or Lead at 0), every candidate costs 256 x its distance from
    // home, and home (the key, inversion 0) is the only one at distance 0
    // (octave -1 is at least 12 away), so the search below would pick home
    // whenever it is in range. Skip the search then: the screen's twelve
    // plain chords and the first key of a part all take this path.
    if ((!prev_count || !s.lead) && key + ext[first] + low >= kLow && key + ext[last] + high <= kHigh) {
        for (u32 i = 0; i < n; ++i) out[i] = key + ext[sp.order[i]] + sp.moved[i];
        return n;
    }
    i32 best = 0x7fffffff, best_root = key;
    const i32* best_rot = ext;  // home (inversion 0 at the key), if no candidate is in range
    const i32 lead_weight = static_cast<i32>(s.lead), home_weight = static_cast<i32>(256 - s.lead);
    for (i32 octave = -1; octave <= 1; ++octave) {
        const i32 root = key + 12 * octave;
        for (u32 inversion = 0; inversion < n; ++inversion) {
            const i32* rot = ext + inversion;
            if (root + rot[first] + low < kLow || root + rot[last] + high > kHigh) continue;
            // |sum(candidate) - sum(home)| / n: raising k notes an octave adds 12 k.
            const i32 away = (absolute(12 * static_cast<i32>(inversion) + 12 * octave * static_cast<i32>(n)) * kInverse[n] >> 16) * 4 +
                             static_cast<i32>(inversion);
            i32 moved = away;
            if (prev_count && lead_weight) {
                i32 placed[kTones];
                for (u32 i = 0; i < n; ++i) placed[i] = root + rot[sp.order[i]] + sp.moved[i];
                moved = movement(previous, prev_count, placed, n) * 4;
            }
            const i32 cost = lead_weight * moved + home_weight * away;
            if (cost < best) {
                best = cost;
                best_root = root;
                best_rot = rot;
            }
        }
    }
    for (u32 i = 0; i < n; ++i) out[i] = best_root + best_rot[sp.order[i]] + sp.moved[i];
    return n;
}

// The bass note: the chord's root an octave below the key, in range.
static inline i32 bass(u32 root_pc, i32 key) {
    i32 b = key - 12 - static_cast<i32>(pitch_class(key)) + static_cast<i32>(root_pc);
    if (b > key - 12) b -= 12;
    while (b < kLow) b += 12;
    return b;
}

// One note of a key's chord: its pitch, the track it goes to (0-based) and
// its place in the strum.
struct Placed { i32 pitch; u32 track; u32 order; };
// Places a voiced chord (ascending) and its bass on tracks by the split.
static inline u32 place(const i32* voiced, u32 n, i32 bass_note, const Settings& s, Placed* out) {
    u32 count = 0;
    const u32 base = s.out;
    const bool has_bass = s.split == kBassChord || s.split == kBassChordTop;
    if (has_bass) out[count++] = Placed{bass_note, base, 0};
    const u32 upper = has_bass ? base + 1 : base;
    const u32 limit = s.split == kLayer ? 4 : kNotes - count;
    for (u32 i = 0; i < n && i < limit; ++i) {
        u32 track = upper;
        if (s.split == kBassChordTop && i + 1 == n && n > 1) track = base + 2;
        if (s.split == kVoices) track = base + (i < 3 ? i : 3);
        out[count++] = Placed{voiced[i], track, i + (has_bass ? 1 : 0)};
    }
    if (s.split == kLayer) {
        const u32 single = count;
        for (u32 i = 0; i < single && count < kNotes; ++i) out[count++] = Placed{out[i].pitch, base + 1, out[i].order};
    }
    return count;
}

// Names, at most 7 characters: "C", "Am7", "Bm7b5", "Fmaj9", "Gsus4", "D5".
static const char* const kNoteNames[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
static inline void chord_name(const Chord& c, char* out) {
    bool has[12] = {};
    bool ninth = false;
    for (u32 i = 0; i < c.count; ++i) {
        has[tone_class(c.tones[i])] = true;
        ninth |= tone_class(c.tones[i]) == 2 && c.tones[i] > 12;
    }
    const bool minor = has[3], major = has[4];
    ninth |= has[2] && (minor || major);
    const char* suffix;
    if (!minor && !major) suffix = has[5] ? "sus4" : has[2] ? "sus2" : "5";
    else if (minor && has[6]) suffix = has[10] ? "m7b5" : has[9] ? "dim7" : "dim";
    else if (major && has[8]) suffix = "+";
    else if (has[11]) suffix = minor ? "mM7" : ninth ? "maj9" : "maj7";
    else if (has[10]) suffix = minor ? (ninth ? "m9" : "m7") : (ninth ? "9" : "7");
    else suffix = ninth ? (minor ? "madd9" : "add9") : (minor ? "m" : "");
    u32 n = 0;
    for (const char* p = kNoteNames[c.root]; *p; ++p) out[n++] = *p;
    for (const char* p = suffix; *p && n < 7; ++p) out[n++] = *p;
    out[n] = 0;
}
// The chord's function in the key, against the major scale: "I", "vi", "viio",
// "bVII", "bIII" (so a minor key's own III reads bIII, as usual).
static const char* const kNumerals[12] = {"I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII"};
static inline void numeral(const Chord& c, const Settings& s, char* out) {
    bool minor = false, diminished = false;
    for (u32 i = 0; i < c.count; ++i) minor |= tone_class(c.tones[i]) == 3, diminished |= tone_class(c.tones[i]) == 6;
    u32 n = 0;
    u32 degree = c.root + 12 - s.key;
    while (degree >= 12) degree -= 12;
    for (const char* p = kNumerals[degree]; *p; ++p) {
        out[n++] = minor && *p >= 'A' && *p <= 'Z' ? static_cast<char>(*p - 'A' + 'a') : *p;
    }
    if (minor && diminished) out[n++] = 'o';
    out[n] = 0;
}
}
