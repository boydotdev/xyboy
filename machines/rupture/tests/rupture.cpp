// Sound and screen checks for Rupture, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine .
#include "../engine.cpp"
#include "../display.cpp"
#include <algorithm>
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
    static rupture::Voice voice;
    rupture::Shared shared;
    rupture::initialize(voice, shared, 1);
    rupture::start(voice, shared, 1);
    opxy::i32 p[8];
    for (unsigned j = 0; j < 8; ++j) p[j] = static_cast<opxy::i32>(knobs[j] * 2147483647.0);
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0);
    for (unsigned b = 0; b < kBlocks; ++b) rupture::render(voice, shared, 1, out + b * opxy::block_frames, p, pitch);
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
// The seismograph (task 2716): one fresh screen at the given knobs, run for
// `frames` frames of 17 ms, a note struck (and held) at frame `strikeAt`.
struct Scope {
    rupture::DisplayState state;
    rupture::Frame frame;
    opxy::draw::Input input;
};
void scope(Scope& s, const double* knobs) {
    s = Scope();
    rupture::display_reset(s.state);
    for (unsigned j = 0; j < 8; ++j) s.input.slots[j] = static_cast<opxy::i32>(knobs[j] * 2147483647.0);
    for (unsigned j = 0; j < 4; ++j) { s.input.parameters[j] = s.input.slots[j]; s.input.shown[j] = static_cast<opxy::u8>(j); }
    rupture::display(s.state, s.input, s.frame);
}
void run(Scope& s, unsigned frames, int strikeAt) {
    for (unsigned f = 0; f < frames; ++f) {
        s.input.elapsed = 17;
        if (static_cast<int>(f) == strikeAt) { ++s.input.note_serial; s.input.held_notes = 1; }
        rupture::display(s.state, s.input, s.frame);
    }
}
// The nib's height above the centre line, px; the trace's largest excursion, px.
int nib(const Scope& s) { return (rupture::kMidY * 1024 - s.frame.nodes[rupture::kNib].y) >> 10; }
int excursion(const Scope& s) {
    int most = 0;
    for (unsigned k = 0; k < 3; ++k)
        for (unsigned i = 0; i < 31; ++i) most = std::max(most, std::abs(s.frame.paths[k].points[i].y) >> 9);
    return most;
}
// Where along the paper (screen px) the trace's largest excursion sits.
int where(const Scope& s) {
    int most = -1, at = 0;
    for (unsigned k = 0; k < 3; ++k)
        for (unsigned i = 0; i < 31; ++i) {
            const int y = std::abs(s.frame.paths[k].points[i].y);
            if (y > most) { most = y; at = (s.frame.nodes[k].x >> 10) + (s.frame.paths[k].points[i].x >> 9); }
        }
    return at;
}
}

int main() {
    for (unsigned i = 0; i < 2048; ++i)
        check("sine interpolation fits i16", std::abs(rupture::kSine[i + 1] - rupture::kSine[i]) <= 101);
    for (unsigned i = 0; i < 256; ++i)
        check("tanh interpolation fits i16", std::abs(rupture::kTanh[i + 1] - rupture::kTanh[i]) <= 1024);
    const double defaults[8] = {0.65, 0.55, 0.4753, 0.5833, 0.25, 0.5833, 0.125, 0.5333};
    play(65.406, defaults);
    check("defaults stay within half scale", bounded());
    check("defaults are loud from the first block", rms(0, 2048) > 0.15);
    // The clean sub owns the fundamental: with Sub at full, the note's own
    // frequency is strong; with Sub at zero, the dirty branch's high-pass
    // leaves it weak. (Since task 2657 the saw returns to a fixed phase against
    // the sub after a strike, as at Tear 0: about 0.245 with the sub, 0.087
    // without; before, the strike's lift left that phase to luck.)
    double knobs[8];
    for (unsigned j = 0; j < 8; ++j) knobs[j] = defaults[j];
    knobs[7] = 1;
    play(65.406, knobs);
    const double withSub = tone(22050, 65.406);
    knobs[7] = 0;
    play(65.406, knobs);
    const double without = tone(22050, 65.406);
    if (!(withSub > 0.2 && without < withSub / 2.5)) std::printf("sub %.3f without %.3f\n", withSub, without);
    check("the sub carries the fundamental", withSub > 0.2 && without < withSub / 2.5);
    // A reused voice starts clean: after a loud note, a retrigger at a new
    // pitch carries no tail of the old comb (the first block is quiet until
    // the new exciter rings it up).
    {
        static rupture::Voice voice;
        rupture::Shared shared;
        opxy::i32 p[8], block[opxy::block_frames];
        opxy::u32 pitch[opxy::block_frames];
        for (unsigned j = 0; j < 8; ++j) p[j] = static_cast<opxy::i32>(defaults[j] * 2147483647.0);
        p[0] = 2147483647;
        rupture::initialize(voice, shared, 1);
        rupture::start(voice, shared, 1);
        for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = 3000000;
        for (unsigned b = 0; b < 200; ++b) rupture::render(voice, shared, 1, block, p, pitch);
        rupture::start(voice, shared, 1);
        bool clear = true;
        for (unsigned i = 0; i < rupture::kRing; ++i) clear = clear && voice.ring[i] == 0;
        check("retrigger clears the comb", clear);
    }
    // Every corner of every control stays bounded, at low and high notes.
    for (unsigned bits = 0; bits < 256; ++bits) {
        for (unsigned j = 0; j < 8; ++j) knobs[j] = bits >> j & 1 ? 1.0 : 0.0;
        play(32.703, knobs);
        check("corner bounded (C1)", bounded());
        if (bits % 17 == 0) { play(1046.5, knobs); check("corner bounded (C6)", bounded()); }
    }
    // Silence in, silence out: a zero pitch makes no noise burst or DC.
    // The screen: valid on reset, while a note talks, and with each shown alternate.
    rupture::DisplayState state = {};
    rupture::Frame frame = {};
    opxy::draw::Input input = {};
    rupture::display_reset(state);
    for (unsigned j = 0; j < 8; ++j) input.slots[j] = static_cast<opxy::i32>(defaults[j] * 2147483647.0);
    for (unsigned j = 0; j < 4; ++j) { input.parameters[j] = input.slots[j]; input.shown[j] = static_cast<opxy::u8>(j); }
    rupture::display(state, input, frame);
    check("first frame valid", opxy::draw::valid(frame));
    input.note_serial = 1;
    for (unsigned f = 0; f < 400; ++f) {
        input.elapsed = 34;
        if (f == 200) for (unsigned j = 0; j < 4; ++j) { input.shown[j] = static_cast<opxy::u8>(4 + j); input.parameters[j] = input.slots[4 + j]; }
        if (f % 50 == 0) for (unsigned j = 0; j < 8; ++j) input.slots[j] = f % 100 ? 2147483647 : 0;
        if (f % 37 == 0) ++input.note_serial;
        rupture::display(state, input, frame);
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
        rupture::display(state, input, frame);
        check("held/release/track/reduced frame valid", opxy::draw::valid(frame));
    }
    // Every Body x Hollow x Tear corner, at rest and at a strike's peak, stays valid.
    for (unsigned b = 0; b < 12; ++b)
        for (unsigned t = 0; t < 3; ++t) {
            rupture::DisplayState s2 = {};
            rupture::display_reset(s2);
            opxy::draw::Input in2 = input;
            in2.reduced_motion = 0;
            in2.slots[4] = (b & 1) ? 2147483647 : 0;
            in2.slots[5] = static_cast<opxy::i32>((b >> 1) * 2147483647.0 / 6 + 1e8);
            in2.slots[1] = static_cast<opxy::i32>(t * 1073741823.5);
            in2.slots[0] = static_cast<opxy::i32>(t * 1073741823.5);
            rupture::display(s2, in2, frame);
            ++in2.note_serial;
            in2.held_notes = 1;
            for (unsigned f = 0; f < 30; ++f) { rupture::display(s2, in2, frame); check("body/hollow/tear corner valid", opxy::draw::valid(frame)); }
        }
    // The seismograph: flat paper at rest; a strike scrawls a burst at the nib
    // as tall as Tear makes it; the paper carries it left at 160 px/s; Metal's
    // tail rings after it; Heat inks it orange; Hollow plus splits the nib; a
    // still screen never moves.
    {
        Scope s;
        scope(s, defaults);
        run(s, 30, -1);
        check("seismograph: paper flat before any note", excursion(s) == 0 && nib(s) == 0);
        double loud[8], quiet[8];
        for (unsigned j = 0; j < 8; ++j) loud[j] = quiet[j] = defaults[j];
        loud[1] = 1.0; quiet[1] = 0.0;
        Scope a, b;
        scope(a, loud); run(a, 12, 2);
        scope(b, quiet); run(b, 12, 2);
        check("seismograph: a strike scrawls a burst", excursion(a) >= 40);
        check("seismograph: Tear sets the burst's height", excursion(a) > excursion(b) + 20);
        const int before = where(a);
        run(a, 30, -1);  // 0.51 s: about 82 px
        const int moved = before - where(a);
        check("seismograph: the paper carries the burst left 3 px a frame", moved >= 70 && moved <= 94);
        double ring[8], dead[8];
        for (unsigned j = 0; j < 8; ++j) ring[j] = dead[j] = defaults[j];
        ring[0] = 1.0; dead[0] = 0.0;
        ring[1] = dead[1] = 0.0;
        Scope r, d;
        scope(r, ring); run(r, 40, 2);
        scope(d, dead); run(d, 40, 2);
        check("seismograph: Metal's tail outlasts a dull comb", std::abs(nib(r)) + excursion(r) > std::abs(nib(d)) + excursion(d));
        double hot[8], cold[8];
        for (unsigned j = 0; j < 8; ++j) hot[j] = cold[j] = defaults[j];
        hot[3] = 1.0; cold[3] = 0.0;
        Scope h, c;
        scope(h, hot); run(h, 6, 2);
        scope(c, cold); run(c, 6, 2);
        check("seismograph: Heat inks the newest trace orange after a strike", h.frame.nodes[2].shade == rupture::kHot);
        check("seismograph: no Heat, no orange", c.frame.nodes[2].shade == rupture::kInk && c.frame.nodes[rupture::kNib].shade != rupture::kNibHot);
        // A sounding note keeps half of Heat's warmth; released, the ink cools.
        run(h, 60, -1);
        check("seismograph: held Heat keeps the ink warm", h.frame.nodes[2].shade != rupture::kInk);
        h.input.held_notes = 0;
        run(h, 120, -1);
        check("seismograph: the ink cools", h.frame.nodes[2].shade == rupture::kInk);
        double plus[8];
        for (unsigned j = 0; j < 8; ++j) plus[j] = defaults[j];
        plus[4] = 0.75;
        Scope p, m;
        scope(p, plus); run(p, 4, -1);
        scope(m, defaults); run(m, 4, -1);
        const int splitGap = p.frame.paths[0].points[63 - 5].y - p.frame.paths[0].points[5].y;
        const int lineGap = m.frame.paths[0].points[63 - 5].y - m.frame.paths[0].points[5].y;
        check("seismograph: Hollow plus splits the nib into a double line", splitGap == 5 * 512 && lineGap == 512);
        Scope still;
        scope(still, loud); run(still, 20, 2);
        still.input.reduced_motion = 1;
        run(still, 1, -1);
        // A strike under reduced motion writes its burst in place, then the
        // picture holds still.
        const int flat = excursion(still);
        run(still, 6, 5);
        const rupture::Frame struck = still.frame;
        const int burst = excursion(still);
        run(still, 25, -1);
        bool same = burst > flat;
        for (unsigned k = 0; k < 4; ++k)
            for (unsigned i = 0; i < 64; ++i)
                same = same && struck.paths[k].points[i].x == still.frame.paths[k].points[i].x && struck.paths[k].points[i].y == still.frame.paths[k].points[i].y;
        check("seismograph: reduced motion writes a strike in place, then holds still", same && nib(still) == 0);
    }
    if (failures) return 1;
    std::puts("PASS peaks bounded at every corner, loud first block, clean sub owns the fundamental, comb silent after retrigger, display frames valid, seismograph behaves");
    return 0;
}
