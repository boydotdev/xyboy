// Digests of Viper's audio and screen over a fixed corpus, at one Filter setting (task 2730).
// tests/sound.cpp checks that Filter at 100 gives exactly the digests Build 8.3 (xyboy c11ff30)
// gave with its Filter at 0, which was out of circuit there: the corpus is every other control at
// 0, 50 % and 100 % (3^7) on five notes, plus seeded random settings with glide and retriggers,
// and the screen over every 3^7 combination through attack, retrigger, chord and release.
// Include after engine.cpp and display.cpp.
#pragma once
#include <cstring>

namespace compat {
struct Digest {
    unsigned long long h = 1469598103934665603ull;
    void add(const void* data, unsigned bytes) {
        const unsigned char* p = static_cast<const unsigned char*>(data);
        for (unsigned i = 0; i < bytes; ++i) { h ^= p[i]; h *= 1099511628211ull; }
    }
};
inline opxy::i32 knob(double v) { return static_cast<opxy::i32>(v * 2147483647.0); }
inline opxy::u32 step(double hz) { return static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0); }
inline opxy::u32 lcg(opxy::u32& s) { s = s * 1664525u + 1013904223u; return s; }

inline unsigned long long audio(opxy::i32 filter) {
    Digest d;
    static viper::Voice voice;
    viper::Shared shared;
    opxy::i32 p[8], out[opxy::block_frames];
    opxy::u32 pitch[opxy::block_frames];
    const double levels[3] = {0, 0.5, 1};
    const double notes[5] = {27.5, 55.0, 220.0, 880.0, 3520.0};
    for (unsigned combo = 0; combo < 2187; ++combo) {
        unsigned c = combo;
        for (unsigned k = 0; k < 7; ++k) { p[k] = knob(levels[c % 3]); c /= 3; }
        p[7] = filter;
        for (double hz : notes) {
            viper::initialize(voice, shared, 1 + combo % 8);
            viper::start(voice, shared, 1);
            for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = step(hz);
            for (unsigned b = 0; b < 24; ++b) {
                viper::render(voice, shared, 1, out, p, pitch);
                d.add(out, sizeof out);
            }
        }
    }
    // Random settings, a glide within each block and a retrigger mid-note.
    opxy::u32 s = 2730;
    for (unsigned n = 0; n < 300; ++n) {
        for (unsigned k = 0; k < 7; ++k) p[k] = static_cast<opxy::i32>(lcg(s) >> 1);
        p[7] = filter;
        const double hz = 25.0 * (1 + (lcg(s) >> 20) / 64.0);
        viper::initialize(voice, shared, n);
        viper::start(voice, shared, n);
        for (unsigned b = 0; b < 120; ++b) {
            for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = step(hz * (1 + 0.0004 * (b * opxy::block_frames + i)));
            if (b == 70) viper::start(voice, shared, n);
            viper::render(voice, shared, n, out, p, pitch);
            d.add(out, sizeof out);
        }
    }
    return d.h;
}

inline unsigned long long screen(opxy::i32 filter) {
    Digest d;
    static viper::DisplayState state;
    static viper::Frame frame;
    opxy::draw::Input in;
    std::memset(&in, 0, sizeof in);
    in.elapsed = 17;
    const opxy::i32 levels[3] = {0, 0x7fffffff / 2, 0x7fffffff};
    for (unsigned combo = 0; combo < 2187; ++combo) {
        unsigned c = combo;
        for (unsigned k = 0; k < 7; ++k) { in.slots[k] = levels[c % 3]; c /= 3; }
        in.slots[7] = filter;
        for (unsigned k = 0; k < 4; ++k) {
            in.shown[k] = static_cast<opxy::u8>(combo & 1 ? k + 4 : k);
            in.parameters[k] = in.slots[in.shown[k]];
        }
        std::memset(&frame, 0, sizeof frame);
        viper::display_reset(state);
        for (unsigned f = 0; f < 24; ++f) {
            const bool holding = f >= 2 && f < 16;
            in.held_notes = holding ? (combo & 2 ? 8 : 1) : 0;
            in.highest_note = holding ? 36 + combo % 40 : opxy::draw::notes_unavailable;
            if (f == 2 || f == 9) in.note_serial += in.held_notes;
            if (f == 16) in.note_off_serial += 1;
            in.reduced_motion = combo % 7 == 0;
            viper::display(state, in, frame);
            d.add(&frame, sizeof frame);
        }
    }
    return d.h;
}
}
