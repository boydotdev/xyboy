// Checks for Patchboy, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine .
// Set PATCHBOY_WAV_DIR to also write the audition renders as WAV files.
#include "../engine.cpp"
#include "../router.cpp"
#include "../display.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}
using namespace patchboy;

// Q31 words for a control's normalized value.
opxy::i32 q31(double v) { return static_cast<opxy::i32>(v * 2147483647.0); }
opxy::i32 pick(unsigned index, unsigned count) { return q31((index + 0.5) / count); }

struct Controls {
    opxy::i32 words[8];
    Controls(unsigned set, unsigned voicing, double lead, double strum, unsigned key, unsigned scale, unsigned out,
             unsigned split) {
        words[kChords] = pick(set, kSets);
        words[kVoicing] = pick(voicing, kVoicings);
        words[kLead] = q31(lead);
        words[kStrum] = q31(strum);
        words[kKey] = pick(key, kKeys);
        words[kScale] = pick(scale, kScales);
        words[kOut] = pick(out, kOuts);
        words[kSplit] = pick(split, kSplits);
    }
};

bool tones(const Chord& c, std::initializer_list<int> expected) {
    if (c.count != expected.size()) return false;
    unsigned i = 0;
    for (int t : expected) if (c.tones[i++] != t) return false;
    return true;
}
std::string name_of(const Chord& c) { char b[8]; chord_name(c, b); return b; }
std::string numeral_of(const Chord& c, const Settings& s) { char b[8]; numeral(c, s, b); return b; }

void chords() {
    const Settings triads = settings(Controls(kTriads, kClose, 0, 0, 0, kMajor, 1, kBassChord).words);
    check("C major I", tones(chord_for(0, triads), {0, 4, 7}));
    check("C major ii", tones(chord_for(2, triads), {0, 3, 7}));
    check("C major vii dim", tones(chord_for(11, triads), {0, 3, 6}));
    check("borrowed bVII major", tones(chord_for(10, triads), {0, 4, 7}));
    check("names", name_of(chord_for(0, triads)) == "C" && name_of(chord_for(9, triads)) == "Am" &&
                       name_of(chord_for(11, triads)) == "Bdim");
    check("numerals", numeral_of(chord_for(9, triads), triads) == "vi" &&
                          numeral_of(chord_for(10, triads), triads) == "bVII" &&
                          numeral_of(chord_for(11, triads), triads) == "viio");
    const Settings sevenths = settings(Controls(kSevenths, kClose, 0, 0, 0, kMajor, 1, kBassChord).words);
    check("sevenths", name_of(chord_for(0, sevenths)) == "Cmaj7" && name_of(chord_for(2, sevenths)) == "Dm7" &&
                          name_of(chord_for(7, sevenths)) == "G7" && name_of(chord_for(11, sevenths)) == "Bm7b5");
    const Settings ninths = settings(Controls(kNinths, kClose, 0, 0, 0, kMajor, 1, kBassChord).words);
    check("ninths", name_of(chord_for(0, ninths)) == "Cmaj9" && name_of(chord_for(2, ninths)) == "Dm9");
    const Settings sus = settings(Controls(kSus, kClose, 0, 0, 0, kMajor, 1, kBassChord).words);
    check("sus4 on I, sus2 on IV", name_of(chord_for(0, sus)) == "Csus4" && name_of(chord_for(5, sus)) == "Fsus2");
    const Settings minor = settings(Controls(kTriads, kClose, 0, 0, 9, kMinor, 1, kBassChord).words);
    check("A minor i, bIII", name_of(chord_for(9, minor)) == "Am" && numeral_of(chord_for(0, minor), minor) == "bIII");
    // Every set, scale and key builds an ascending chord of at most kTones notes.
    for (unsigned set = 0; set < kSets; ++set)
        for (unsigned scale = 0; scale < kScales; ++scale)
            for (unsigned key = 0; key < 12; ++key)
                for (unsigned pc = 0; pc < 12; ++pc) {
                    const Chord c = chord_for(pc, settings(Controls(set, kClose, 0, 0, key, scale, 1, 0).words));
                    bool ascending = c.count >= 2 && c.count <= kTones && c.tones[0] == 0;
                    for (unsigned i = 1; i < c.count; ++i) ascending &= c.tones[i] > c.tones[i - 1];
                    if (!ascending) { check("ascending chord", false); return; }
                }
}

void voicings() {
    const Settings s = settings(Controls(kSevenths, kClose, 0, 0, 0, kMajor, 1, kChord).words);
    const Chord cmaj7 = chord_for(0, s);
    opxy::i32 v[kTones];
    check("close", voice(cmaj7, 60, 0, kClose, v) == 4 && v[0] == 60 && v[1] == 64 && v[2] == 67 && v[3] == 71);
    check("drop2", voice(cmaj7, 60, 0, kDrop2, v) == 4 && v[0] == 55 && v[1] == 60 && v[2] == 64 && v[3] == 71);
    check("open", voice(cmaj7, 60, 0, kOpen, v) == 4 && v[0] == 60 && v[1] == 67 && v[2] == 76 && v[3] == 83);
    check("first inversion", voice(cmaj7, 60, 1, kClose, v) == 4 && v[0] == 64 && v[3] == 72);
}

// Total semitones the voices move over a progression, played on one router track.
opxy::i32 progression_movement(double lead) {
    TrackState t = {};
    const Settings s = settings(Controls(kTriads, kClose, lead, 0, 0, kMajor, 1, kChord).words);
    const opxy::i32 keys[] = {60, 65, 67, 69, 62, 67, 60};  // I IV V vi ii V I
    opxy::i32 total = 0;
    for (opxy::i32 key : keys) {
        Placed p[kNotes];
        const opxy::i32 before[3] = {t.previous[0], t.previous[1], t.previous[2]};
        const unsigned had = t.prev_count;
        chord_notes(t, key, s, p, true);
        if (had) total += movement(before, had, t.previous, t.prev_count);
    }
    return total;
}
void leading() {
    const opxy::i32 block = progression_movement(0), led = progression_movement(1);
    std::printf("voice movement over I IV V vi ii V I: block chords %d semitones, Lead 100%% %d\n", block, led);
    check("leading moves the voices less", led * 2 < block);
}

opxy::RouteKey key(unsigned note, const opxy::i32* params, bool shift = false) {
    return opxy::RouteKey{0, note, 100, true, shift, params};
}
void routing() {
    const Controls c(kSevenths, kDrop2, 0.7, 0.3, 0, kMajor, 1, kBassChord);  // Out t2, bass + chord
    router_state = RouterState{};
    opxy::RouteChord chord = {};
    route_press(key(62, c.words), chord);  // D: Dm7
    check("bass + 4 voices", chord.count == 5);
    check("bass on t2", chord.notes[0].track == 1 && chord.notes[0].pitch % 12 == 2 && chord.notes[0].delay_ms == 0);
    bool upper = true;
    for (unsigned i = 1; i < chord.count; ++i) upper &= chord.notes[i].track == 2;
    check("chord on t3", upper);
    check("strum rolls upwards", chord.notes[2].delay_ms > chord.notes[1].delay_ms && chord.notes[1].delay_ms > 0);
    route_release(key(62, c.words));
    // Shift programs E with an E7#9-ish cluster, played back an octave down.
    router_state = RouterState{};
    opxy::RouteChord ignored = {};
    route_press(key(64, c.words, true), ignored);
    check("capture auditions on Out", ignored.count == 1 && ignored.notes[0].track == 1);
    const unsigned notes[] = {56, 62, 67, 71};
    for (unsigned n : notes) { ignored = {}; route_press(key(n, c.words, true), ignored); }
    route_release(key(64, c.words, true));
    check("captured", router_state.tracks[0].custom[4].count == 4);
    opxy::RouteChord played = {};
    route_press(key(52, c.words), played);
    check("captured chord plays an octave down", played.count == 5 && played.notes[1].pitch == 44 &&
                                                   played.notes[4].pitch == 59);
    // An empty capture clears the key again.
    ignored = {};
    route_press(key(64, c.words, true), ignored);
    route_release(key(64, c.words, true));
    check("cleared", router_state.tracks[0].custom[4].count == 0);
    // Voices: one track per voice from Out.
    const Controls v(kSevenths, kOpen, 1, 0, 0, kMajor, 3, kVoices);
    opxy::RouteChord satb = {};
    route_press(key(60, v.words), satb);
    check("satb on t4..t7", satb.count == 4 && satb.notes[0].track == 3 && satb.notes[3].track == 6);
}

void screen() {
    router_state = RouterState{};
    const Controls c(kSevenths, kDrop2, 0.7, 0.3, 0, kMajor, 1, kBassChord);
    opxy::RouteChord chord = {};
    route_press(key(60, c.words), chord);
    route_press(key(65, c.words), chord);
    DisplayState state;
    display_reset(state);
    patchboy::Frame frame = {};
    opxy::draw::Input input = {};
    for (unsigned i = 0; i < 4; ++i) { input.parameters[i] = c.words[i]; input.shown[i] = static_cast<opxy::u8>(i); }
    for (unsigned i = 0; i < 8; ++i) input.slots[i] = c.words[i];
    input.shown[0] = kKey;
    display(state, input, frame);
    check("frame valid", opxy::draw::valid(frame));
    check("chord named", std::strcmp(frame.texts[0].chars, "Fmaj7") == 0);
    check("routing named", std::strcmp(frame.texts[2].chars, "bass t2 chord t3") == 0);
    check("key header", std::strcmp(frame.header[0], "C") == 0);
    std::printf("screen: \"%s\" \"%s\" \"%s\" \"%s\"\n", frame.texts[0].chars, frame.texts[1].chars,
                frame.texts[2].chars, frame.texts[3].chars);
}

// The audition voice: a progression, one chord every half second.
void wav(const char* path, const Controls& c) {
    static Shared shared;
    shared = Shared{};
    const unsigned keys[] = {60, 65, 67, 69, 62, 67, 60, 60};
    const unsigned blocks_per_chord = 345, total = 8 * blocks_per_chord;
    static opxy::i32 samples[8 * 345 * 64];
    opxy::i32 peak = 0;
    for (unsigned k = 0; k < 8; ++k) {
        Voice voice = {};
        initialize(voice, shared, 1);
        start(voice, shared, 1);
        opxy::u32 pitch[64];
        for (unsigned i = 0; i < 64; ++i) pitch[i] = note_increment(static_cast<opxy::i32>(keys[k]));
        for (unsigned b = 0; b < blocks_per_chord; ++b) {
            opxy::i32* out = samples + (k * blocks_per_chord + b) * 64;
            render(voice, shared, 1, out, c.words, pitch);
            for (unsigned i = 0; i < 64; ++i) {
                const unsigned at = b * 64 + i, fade = blocks_per_chord * 64 - at;
                if (fade < 2000) out[i] = static_cast<opxy::i32>(static_cast<long long>(out[i]) * fade / 2000);
                peak = out[i] > peak ? out[i] : -out[i] > peak ? -out[i] : peak;
            }
        }
    }
    check("audition stays within half scale", peak <= 0x40000000);
    check("audition sounds", peak > 0x01000000);
    FILE* f = std::fopen(path, "wb");
    if (!f) { check("wav open", false); return; }
    const unsigned frames = total * 64, bytes = frames * 2;
    auto u32le = [&](unsigned v) { unsigned char b[4] = {(unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16), (unsigned char)(v >> 24)}; std::fwrite(b, 1, 4, f); };
    auto u16le = [&](unsigned v) { unsigned char b[2] = {(unsigned char)v, (unsigned char)(v >> 8)}; std::fwrite(b, 1, 2, f); };
    std::fwrite("RIFF", 1, 4, f); u32le(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32le(16); u16le(1); u16le(1); u32le(44100); u32le(88200); u16le(2); u16le(16);
    std::fwrite("data", 1, 4, f); u32le(bytes);
    for (unsigned i = 0; i < frames; ++i) u16le(static_cast<unsigned>(static_cast<short>(samples[i] >> 15)) & 0xffff);
    std::fclose(f);
}
}

int main() {
    chords();
    voicings();
    leading();
    routing();
    screen();
    if (const char* dir = std::getenv("PATCHBOY_WAV_DIR")) {
        std::string base(dir);
        wav((base + "/patchboy-triads-block.wav").c_str(), Controls(kTriads, kClose, 0, 0, 0, kMajor, 1, kChord));
        wav((base + "/patchboy-sevenths-led.wav").c_str(), Controls(kSevenths, kDrop2, 1, 0.3, 0, kMajor, 1, kChord));
        wav((base + "/patchboy-neo-strum.wav").c_str(), Controls(kNeo, kOpen, 0.9, 0.7, 0, kMajor, 1, kChord));
    }
    if (failures) return 1;
    std::printf("patchboy: all checks passed\n");
    return 0;
}
