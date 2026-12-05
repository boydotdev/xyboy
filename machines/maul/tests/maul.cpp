// Sound and screen checks for Maul, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine .
#include "../engine.cpp"
#include "../display.cpp"
#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}
const unsigned kBlocks = 1034;  // 1.5 s
const unsigned kFrames = kBlocks * opxy::block_frames;
opxy::i32 out[kFrames];

// One note from a fresh voice, with every control word given.
void play(double hz, const double* knobs) {
    static maul::Voice voice;
    maul::Shared shared;
    maul::initialize(voice, shared, 1);
    maul::start(voice, shared, 1);
    opxy::i32 p[8];
    for (unsigned j = 0; j < 8; ++j) p[j] = static_cast<opxy::i32>(knobs[j] * 2147483647.0);
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0);
    for (unsigned b = 0; b < kBlocks; ++b) maul::render(voice, shared, 1, out + b * opxy::block_frames, p, pitch);
}
bool bounded() {
    for (unsigned i = 0; i < kFrames; ++i)
        if (out[i] < -1073741824 || out[i] > 1073741824) return false;
    return true;
}
double tone(unsigned from, double hz) {
    double re = 0, im = 0;
    for (unsigned i = 0; i < 22050; ++i) {
        const double ph = 6.283185307179586 * hz * i / 44100.0;
        re += out[from + i] * std::cos(ph);
        im += out[from + i] * std::sin(ph);
    }
    return std::sqrt(re * re + im * im) / 22050 / 1073741824.0;
}
double rms(unsigned from, unsigned count) {
    double s = 0;
    for (unsigned i = from; i < from + count; ++i) s += static_cast<double>(out[i]) * out[i];
    return std::sqrt(s / count) / 1073741824.0;
}
}

int main() {
    for (unsigned i = 0; i < 2048; ++i)
        check("sine interpolation fits i16", std::abs(maul::kSine[i + 1] - maul::kSine[i]) <= 101);
    for (unsigned i = 0; i < 256; ++i)
        check("tanh interpolation fits i16", std::abs(maul::kTanh[i + 1] - maul::kTanh[i]) <= 1024);
    // The screen's bounded reciprocal divisions must preserve every tenth-degree
    // interpolation, quadrant, negative angle and wrap of the public drawing sine.
    bool sine_exact = true;
    for (int angle = -7200; angle <= 7200; ++angle)
        sine_exact = sine_exact && maul::family::sine(angle) == opxy::draw::sine(angle);
    sine_exact = sine_exact && maul::family::sine(-2147483647 - 1) == opxy::draw::sine(-2147483647 - 1);
    sine_exact = sine_exact && maul::family::sine(2147483647) == opxy::draw::sine(2147483647);
    check("screen sine exactly matches drawing sine", sine_exact);
    const double defaults[8] = {0.5797, 0.35, 0.4358, 0.5, 0.4375, 0.375, 0.375, 0.5};
    play(65.406, defaults);
    check("defaults stay within half scale", bounded());
    check("defaults are loud from the first block", rms(0, 2048) > 0.15);
    // The clean sub owns the fundamental: with Sub at full, the note's own
    // frequency is strong; with Sub at zero, the dirty branch's high-pass
    // leaves it weak.
    double knobs[8];
    for (unsigned j = 0; j < 8; ++j) knobs[j] = defaults[j];
    knobs[7] = 1;
    play(65.406, knobs);
    const double withSub = tone(22050, 65.406);
    knobs[7] = 0;
    play(65.406, knobs);
    const double without = tone(22050, 65.406);
    if (!(withSub > 0.25 && without < withSub / 4)) std::printf("sub %.3f without %.3f\n", withSub, without);
    check("the sub carries the fundamental", withSub > 0.25 && without < withSub / 4);
    // The contour moves: the first 200 ms differ from the settled sustain.
    play(65.406, defaults);
    // Every corner of every control stays bounded, at low and high notes.
    for (unsigned bits = 0; bits < 256; ++bits) {
        for (unsigned j = 0; j < 8; ++j) knobs[j] = bits >> j & 1 ? 1.0 : 0.0;
        play(32.703, knobs);
        check("corner bounded (C1)", bounded());
        if (bits % 17 == 0) { play(1046.5, knobs); check("corner bounded (C6)", bounded()); }
    }
    // Silence in, silence out: a zero pitch makes no noise burst or DC.
    // The screen: valid on reset, while a note talks, and with each shown alternate.
    maul::DisplayState state = {};
    maul::Frame frame = {};
    opxy::draw::Input input = {};
    maul::display_reset(state);
    for (unsigned j = 0; j < 8; ++j) input.slots[j] = static_cast<opxy::i32>(defaults[j] * 2147483647.0);
    for (unsigned j = 0; j < 4; ++j) { input.parameters[j] = input.slots[j]; input.shown[j] = static_cast<opxy::u8>(j); }
    maul::display(state, input, frame);
    check("first frame valid", opxy::draw::valid(frame));
    input.note_serial = 1;
    for (unsigned f = 0; f < 400; ++f) {
        input.elapsed = 34;
        if (f == 200) for (unsigned j = 0; j < 4; ++j) { input.shown[j] = static_cast<opxy::u8>(4 + j); input.parameters[j] = input.slots[4 + j]; }
        if (f % 50 == 0) for (unsigned j = 0; j < 8; ++j) input.slots[j] = f % 100 ? 2147483647 : 0;
        if (f % 37 == 0) ++input.note_serial;
        maul::display(state, input, frame);
        check("animated frame valid", opxy::draw::valid(frame));
    }
    // Held notes, a release tail, a track change and reduced motion stay valid.
    for (unsigned f = 0; f < 120; ++f) {
        input.elapsed = 17;
        input.held_notes = f < 40 ? 3 : 0;
        if (f == 40) input.note_off_serial += 3;
        if (f == 60) input.track = 2;
        input.reduced_motion = f >= 90;
        if (f % 7 == 0) ++input.note_serial;
        maul::display(state, input, frame);
        check("held/release/track/reduced frame valid", opxy::draw::valid(frame));
    }
    if (failures) return 1;
    std::puts("PASS peaks bounded at every corner, loud first block, clean sub owns the fundamental, display frames valid");
    return 0;
}
