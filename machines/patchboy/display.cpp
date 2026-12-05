#include "display.h"
#include "router.h"

// The key map: one column per key of the octave, its chord's notes as dots
// above it by pitch (the bass an octave down at the foot), each coloured by
// the track it goes to. Captured keys glow, the last key played is lit and
// its column swells, and four lines on the right show how its voices moved
// from the chord before. The text names the chord, its function, the routing
// and the set. Display code only: it reads the router's state, never audio.
namespace patchboy {
namespace {
using namespace opxy::draw;

const i32 kColumn0 = 26, kColumnStep = 26;  // key columns, pixels
const i32 kKeyY = 202, kBassY = 182;         // the keys and the bass row
const i32 kPixelsPerSemitone = 3;            // dot height above the bass row: (pitch - key + 12) * 3
const i32 kPanelX = 336;
const i32 kLinesX = 410, kLinesY = 132;       // the leading lines' centre
const i32 kLineHalf = 44;                     // their half width, pixels
// Palette: the four tracks from Out, keys in and out of the scale, a captured
// key, the key played, faint and bright lines.
enum { kTrack0 = 0, kKeyIn = 4, kKeyOut = 5, kKeyCustom = 6, kKeyPlayed = 7, kLineFaint = 8, kLineBright = 9 };

const char* const kSetNames[kSets] = {"triads", "7ths", "9ths", "sus", "power", "neo", "jazz"};
const char* const kVoicingNames[kVoicings] = {"close", "drop2", "open", "spread"};
const char* const kScaleNames[kScales] = {"maj", "min", "dor", "mix", "hmin"};
const char* const kSplitHeaders[kSplits] = {"all", "b+c", "bc+t", "satb", "layer"};  // header-width: "chord", "b+c+t" overran
const char* const kSetHeaders[kSets] = {"triad", "7th", "9th", "sus", "5th", "neo", "jazz"};  // header-width: "power" overran
const char* const kVoicingHeaders[kVoicings] = {"close", "drp2", "open", "sprd"};  // header-width: "drop2" overran

struct Words {
    char chars[text_capacity];
    unsigned n;
    Words() : n(0) { chars[0] = 0; }
    Words& add(const char* s) {
        while (*s && n + 1 < text_capacity) chars[n++] = *s++;
        chars[n] = 0;
        return *this;
    }
    Words& add(u32 v) {
        char digits[4];
        unsigned k = 0;
        do { digits[k++] = static_cast<char>('0' + v % 10); v /= 10; } while (v && k < 4);
        while (k && n + 1 < text_capacity) chars[n++] = digits[--k];
        chars[n] = 0;
        return *this;
    }
};
// A track Patchboy can play, or "-" past t16, where the router drops the notes.
Words track_name(u32 track) {
    Words t;
    if (track < kOuts) t.add("t").add(track + 1);
    else t.add("-");
    return t;
}

// The header for whichever parameter a position shows.
void header_for(Frame& frame, unsigned position, u32 slot, const i32* slots) {
    Words t;
    switch (slot) {
    case kChords: t.add(kSetHeaders[choice(slots[slot], kSets)]); break;
    case kVoicing: t.add(kVoicingHeaders[choice(slots[slot], kVoicings)]); break;
    case kLead: t.add((unit15(slots[slot]) * 100 + 16383) >> 15).add("%"); break;
    case kStrum: t.add(settings(slots).strum_ms).add("ms"); break;
    case kKey: t.add(kNoteNames[choice(slots[slot], kKeys)]); break;
    case kScale: t.add(kScaleNames[choice(slots[slot], kScales)]); break;
    case kOut: t = track_name(choice(slots[slot], kOuts)); break;
    case kSplit: t.add(kSplitHeaders[choice(slots[slot], kSplits)]); break;
    default: break;
    }
    header(frame, position, t.chars);
}

Words routing(const Settings& s) {
    Words t;
    switch (s.split) {
    case kChord: t.add("chord ").add(track_name(s.out).chars); break;
    case kBassChord: t.add("bass ").add(track_name(s.out).chars).add(" chord ").add(track_name(s.out + 1).chars); break;
    case kBassChordTop:
        t.add("b ").add(track_name(s.out).chars).add(" c ").add(track_name(s.out + 1).chars).add(" top ")
            .add(track_name(s.out + 2).chars);
        break;
    case kVoices:
        t.add("voices ").add(track_name(s.out).chars);
        if (s.out + 3 < kOuts) t.add("-").add(track_name(s.out + 3).chars + 1);
        else if (s.out + 1 < kOuts) t.add("-").add(track_name(kOuts - 1).chars + 1).add(" -");
        else t.add(" -");
        break;
    default:
        t.add("chord ").add(track_name(s.out).chars);
        if (s.out + 1 < kOuts) t.add("+").add(track_name(s.out + 1).chars + 1);
        else t.add(" + -");
        break;
    }
    return t;
}

// A dot's colour: its track's place from Out; grey past t16 (not played).
u32 dot_shade(u32 track, const Settings& s) {
    if (track >= kOuts) return kKeyOut;
    const u32 step = track >= s.out ? track - s.out : 0;
    return kTrack0 + (step < 4 ? step : 3);
}

// The played column's dot size, Q10, every 8 ms after its strum time: a spring
// 1.0 -> 1.5 (9 % overshoot, settled by 120 ms), and back over 120 ms after release.
const opxy::u16 kSpring[26] = {1024, 1051, 1118, 1203, 1292, 1375, 1446, 1501, 1541, 1566, 1580, 1584, 1583,
                         1577, 1569, 1560, 1552, 1546, 1540, 1536, 1533, 1532, 1531, 1532, 1532, 1533};
const opxy::u16 kEaseBack[16] = {1536, 1470, 1409, 1352, 1299, 1252, 1208, 1170, 1136, 1106, 1081, 1060, 1044, 1033, 1026, 1024};
i32 sprung(u32 ms) { return ms >> 3 < 26 ? kSpring[ms >> 3] : unit * 3 / 2; }

// A line from one pitch to another across the leading box, Q10 path units.
void line(Frame::path_type& path, i32 from, i32 to) {
    for (u32 i = 0; i < kLinePoints; ++i) {
        const i32 x = -kLineHalf + static_cast<i32>(i) * 2 * kLineHalf / static_cast<i32>(kLinePoints - 1);
        const i32 a = clamp(-(from - 60) * 2, -60, 60), b = clamp(-(to - 60) * 2, -60, 60);
        path.points[i].x = x * unit;
        path.points[i].y = (a + (b - a) * static_cast<i32>(i) / static_cast<i32>(kLinePoints - 1)) * unit +
                           static_cast<i32>(i);  // distinct points, a pixel's fraction apart
    }
}
}

void display_reset(DisplayState& state) { state = DisplayState{}; }

void display(DisplayState& state, const Input& input, Frame& frame) {
    const Settings s = settings(input.slots);
    static TrackState none;
    TrackState& t = input.track < kRouterTracks ? router_state.tracks[input.track] : none;
    const Played& last = t.last;
    const bool played = last.valid != 0;
    const u32 lit = played ? pitch_class(last.key) : 12;

    // The map: every key's chord where it would sound by itself (no leading),
    // recomputed only when what shapes it changes.
    const u32 tag0 = s.set | s.voicing << 4 | s.key << 8 | s.scale << 12 | s.out << 16 | s.split << 24;
    const u32 tag1 = input.track, tag2 = t.custom_serial;
    if (!state.initialized || state.map_tag[0] != tag0 || state.map_tag[1] != tag1 || state.map_tag[2] != tag2) {
        state.map_tag[0] = tag0, state.map_tag[1] = tag1, state.map_tag[2] = tag2;
        Settings plain = s;
        plain.lead = 0;
        for (u32 k = 0; k < 12; ++k) {
            const i32 key = 60 + static_cast<i32>(k);
            Placed placed[kNotes];
            const u32 count = plain_chord_notes(t.custom[k], key, plain, placed);
            const u32 dots = count < kDotsPerKey ? count : kDotsPerKey;
            state.dots[k] = static_cast<u8>(dots);
            for (u32 i = 0; i < dots; ++i) {
                state.dot_y[k][i] = static_cast<u8>(clamp(placed[i].pitch - key + 12, 0, 50));
                state.dot_shade[k][i] = static_cast<u8>(dot_shade(placed[i].track, s));
                state.dot_order[k][i] = static_cast<u8>(placed[i].order);
            }
        }
    }
    // The played key's gesture. A new key restarts it; the column eases back
    // once the key is let go (only where the OS reports held notes for this
    // track; otherwise it stays lit until the next key, as before).
    const bool reduced = input.reduced_motion != 0;
    const u32 step_ms = reduced ? 0 : static_cast<u32>(clamp(input.elapsed, 0, 205) * 1000 >> 10);
    if (state.seen_serial != t.serial || !state.initialized) {
        state.seen_serial = t.serial;
        state.press_ms = 8;  // the first frame already shows the column moving
        state.holding = 0;
        state.released = 0;
    } else if (state.press_ms < 60000) {
        state.press_ms += step_ms;
    }
    const bool known = input.held_notes <= 128;
    if (known && input.held_notes) state.holding = 1;
    if (known && !input.held_notes && state.holding && !state.released) state.released = 1, state.release_ms = 0;
    else if (state.released && state.release_ms < 60000) state.release_ms += step_ms;
    const u32 strum = s.strum_ms;
    for (u32 k = 0; k < 12; ++k) {
        const i32 x = (kColumn0 + kColumnStep * static_cast<i32>(k)) * unit;
        u32 dot = 0;
        for (; dot < state.dots[k]; ++dot) {
            i32 size = unit;
            if (k == lit) {
                if (reduced) {
                    size = state.released ? unit : unit * 3 / 2;
                } else {
                    const u32 at = state.dot_order[k][dot] * strum;  // this dot's strum time
                    size = state.press_ms >= at ? sprung(state.press_ms - at) : unit;
                    if (state.released) {
                        const u32 r = state.release_ms >> 3;
                        const i32 back = r < 16 ? kEaseBack[r] : unit;
                        size = size < back ? size : back;
                    }
                }
            }
            const i32 y = kBassY - static_cast<i32>(state.dot_y[k][dot]) * kPixelsPerSemitone;
            place(frame, kFirstDot + k * kDotsPerKey + dot, x, y * unit, size, state.dot_shade[k][dot], fill_and_stroke);
        }
        for (; dot < kDotsPerKey; ++dot) hide(frame, kFirstDot + k * kDotsPerKey + dot);
        bool in_scale = false;
        const u32 degree = k + 12 - s.key < 12 ? k + 12 - s.key : k - s.key;  // (k + 12 - s.key) % 12
        for (u32 d = 0; d < 7; ++d) in_scale |= degree == kScaleSteps[s.scale][d];
        const u32 shade = k == lit ? kKeyPlayed : t.custom[k].count ? kKeyCustom : in_scale ? kKeyIn : kKeyOut;
        place(frame, kFirstKey + k, x, kKeyY * unit, unit, shade, fill_and_stroke);
    }

    // Leading: the last chord's top four voices, from where they were.
    const u32 voices = played && t.prev_count ? (t.prev_count < kLines ? t.prev_count : kLines) : 0;
    const bool redraw = !state.initialized || state.track != input.track || state.serial != t.serial;
    for (u32 v = 0; v < kLines; ++v) {
        if (v < voices) {
            const u32 now = t.prev_count - voices + v;
            const i32 to = t.previous[now];
            i32 from = to;
            if (t.before_count) {
                const u32 j = t.before_count >= voices ? t.before_count - voices + v : (v < t.before_count ? v : t.before_count - 1);
                from = t.before[j];
            }
            if (redraw) line(frame.paths[v], from, to);
            place(frame, v, kLinesX * unit, kLinesY * unit, unit, from == to ? kLineFaint : kLineBright, stroke);
        } else {
            if (redraw) line(frame.paths[v], 60, 60);
            hide(frame, v);
        }
    }
    if (redraw) {
        state.key = state.key % 0x7ffffffeu + 1;
        for (u32 p = 0; p < kLines; ++p) frame.paths[p].key = state.key;
        state.serial = t.serial;
        state.track = input.track;
        state.initialized = 1;
    }

    // Text: the chord and its function, the routing, the set or a capture.
    Words name, function, status;
    if (played && !last.custom) {
        const Chord c = chord_for(pitch_class(last.key), s);
        char buffer[8];
        chord_name(c, buffer);
        name.add(buffer);
        numeral(c, s, buffer);
        function.add(buffer).add("  ");
    } else if (played) {
        name.add(kNoteNames[pitch_class(last.key)]).add(" own");
        function.add("captured  ");
    } else {
        name.add(kNoteNames[s.key]).add(" ").add(kScaleNames[s.scale]);
    }
    function.add(kNoteNames[s.key]).add(" ").add(kScaleNames[s.scale]);
    if (t.capturing) {
        status.add("capture ").add(kNoteNames[pitch_class(t.target)]).add(" +").add(t.captured);
    } else {
        status.add(kSetNames[s.set]).add(" ").add(kVoicingNames[s.voicing]);
    }
    text(frame, 0, kPanelX * unit, 50 * unit, unit, name.chars);
    text(frame, 1, kPanelX * unit, 70 * unit, unit, function.chars);
    text(frame, 2, kPanelX * unit, 186 * unit, unit, routing(s).chars);
    text(frame, 3, kPanelX * unit, 204 * unit, unit, status.chars);
    for (unsigned p = 0; p < opxy::page_controls; ++p) header_for(frame, p, input.shown[p], input.slots);
}
}
