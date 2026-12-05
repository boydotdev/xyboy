// Sound and screen checks for Viper, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine .
#include "../engine.cpp"
#include "../display.cpp"
#include "compat.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

const unsigned kBlocks = 690;  // one second
const unsigned kFrames = kBlocks * opxy::block_frames;
const opxy::i32 kFull = 0x7fffffff;
// Audio: Build 8.3 (c11ff30), Filter 0/out of circuit; unchanged in Build 8.4 at Filter 100, and
// deliberately re-recorded in #2745 for Drive's DC blocker (12 fraction bits: no DC) and for a
// retrigger keeping the wave's phase (the corpus retriggers at block 70), and for the wave's wider
// band-limiting and Drive's easing above C5 (the corpus plays 880 and 3520 Hz).
// Build 9.1 (#2748): audio re-recorded for Buzz^1.5 (#12) together with Tone high-pass from 200 Hz (#13); screen for Buzz^1.5.
// Screen: deliberately re-recorded for #2732's Shard storm, over the same compat.h corpus.
const unsigned long long kFilterOpenAudio = 0xad070f6e281e11e7ull, kBuild85Screen = 0x37bc3afd9b28f9c4ull;
opxy::i32 q(double v) { return static_cast<opxy::i32>(v * 2147483647.0); }
opxy::u32 increment(double hz) { return static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0); }
double rate_control(double hz) { return std::log(hz / 0.25) / std::log(160.0); }

struct Knobs { double wave, buzz, mod, drive, tone, floor, rate, filter; };
void controls(const Knobs& k, opxy::i32* p) {
    const double v[8] = {k.wave, k.buzz, k.mod, k.drive, k.tone, k.floor, k.rate, k.filter};
    for (unsigned i = 0; i < 8; ++i) p[i] = q(v[i]);
}

// One note from a fresh voice; the oscillator's phase starts at 0.
void play(double hz, const Knobs& k, opxy::i32* out, opxy::u32 owner = 1) {
    static viper::Voice voice;
    viper::Shared shared;
    opxy::i32 p[8];
    controls(k, p);
    viper::initialize(voice, shared, owner);
    viper::start(voice, shared, owner);
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = increment(hz);
    for (unsigned b = 0; b < kBlocks; ++b) viper::render(voice, shared, owner, out + b * opxy::block_frames, p, pitch);
}

bool bounded(const opxy::i32* out) {
    for (unsigned i = 0; i < kFrames; ++i)
        if (out[i] < -1073741824 || out[i] > 1073741824) return false;
    return true;
}
double rms(const opxy::i32* out, unsigned from, unsigned count) {
    double sum = 0;
    for (unsigned i = from; i < from + count; ++i) sum += static_cast<double>(out[i]) * out[i];
    return std::sqrt(sum / count);
}
// Amplitude at hz over half a second from `from`.
double tone(const opxy::i32* out, unsigned from, double hz) {
    // Hann-windowed, so a fundamental that is not a whole number of cycles leaks nowhere near its harmonics.
    double re = 0, im = 0;
    for (unsigned i = 0; i < 22050; ++i) {
        const double phase = 6.283185307179586 * hz * i / 44100.0;
        const double w = 0.5 - 0.5 * std::cos(6.283185307179586 * i / 22050.0);
        re += w * out[from + i] * std::cos(phase);
        im += w * out[from + i] * std::sin(phase);
    }
    return 4 * std::sqrt(re * re + im * im) / 22050;
}
// The noise's share: the second difference, which all but removes a low wave.
double hiss(const opxy::i32* out, unsigned i) {
    return static_cast<double>(out[i]) - 2.0 * out[i - 1] + out[i - 2];
}
// Hiss energy where the oscillator (phase 0 at sample 0) is in its upper vs lower half.
void halves(const opxy::i32* out, double hz, double& upper, double& lower) {
    upper = lower = 0;
    for (unsigned i = 4410; i < kFrames; ++i) {
        const double cycle = std::fmod(hz * (i + 1) / 44100.0, 1.0);
        if (cycle > 0.05 && cycle < 0.45) upper += hiss(out, i) * hiss(out, i);
        if (cycle > 0.55 && cycle < 0.95) lower += hiss(out, i) * hiss(out, i);
    }
}
// The rate, between 0.5 and 20 Hz, at which the hiss throbs (5 ms windows).
double throb(const opxy::i32* out) {
    const unsigned w = 220, n = kFrames / w;
    static double env[kFrames / 220];
    double mean = 0;
    for (unsigned k = 1; k < n; ++k) {
        double e = 0;
        for (unsigned i = k * w; i < (k + 1) * w; ++i) e += hiss(out, i) * hiss(out, i);
        env[k] = std::sqrt(e / w);
        mean += env[k] / n;
    }
    double best = 0, found = 0;
    for (double hz = 0.5; hz <= 20.0; hz += 0.02) {
        double re = 0, im = 0;
        for (unsigned k = 1; k < n; ++k) {
            const double phase = 6.283185307179586 * hz * k * w / 44100.0;
            re += (env[k] - mean) * std::cos(phase);
            im += (env[k] - mean) * std::sin(phase);
        }
        if (re * re + im * im > best) { best = re * re + im * im; found = hz; }
    }
    return found;
}
double hiss_rms(const opxy::i32* out) {
    double e = 0;
    for (unsigned i = 4410; i < kFrames; ++i) e += hiss(out, i) * hiss(out, i);
    return std::sqrt(e / (kFrames - 4410));
}
}

int main() {
    static opxy::i32 out[kFrames], other[kFrames];
    const Knobs clean = {0, 0, 0, 0, 0.5, 0, 0.5, 1};

    // Bounded and sounding everywhere: presets' corners, all-min, all-max, low to high notes.
    const Knobs corners[] = {clean, {1, 1, 1, 1, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 0}, {0.67, 1, 0, 1, 0, 1, 0, 1},
                             {1, 1, 0.5, 1, 1, 1, 1, 0}, {0.33, 0.5, 0.3, 0.6, 0.22, 0.15, 0.3, 0.6}};
    for (const Knobs& k : corners)
        for (double hz : {27.5, 55.0, 220.0, 880.0, 3520.0}) {
            play(hz, k, out);
            check("bounded", bounded(out));
            check("sounding", rms(out, 22050, 22050) > 0.05 * 1073741824);
        }

    // Clean: Wave at sine with no noise, drive or filter is a clean sine.
    for (double hz : {41.2, 110.0}) {
        play(hz, clean, out);
        const double f = tone(out, 22050, hz);
        std::printf("clean sub %.1f Hz: fundamental %.3f of half scale, 2nd %.1f dB, 3rd %.1f dB\n", hz, f / 1073741824,
                    20 * std::log10(tone(out, 22050, 2 * hz) / f), 20 * std::log10(tone(out, 22050, 3 * hz) / f));
        check("clean sub level", f > 0.45 * 1073741824 && f < 0.5 * 1073741824);
        check("clean sub is clean", tone(out, 22050, 2 * hz) < 0.003 * f && tone(out, 22050, 3 * hz) < 0.003 * f);
    }

    // The method: with no Floor, the wave's upper half opens the noise and its lower half shuts it.
    for (double hz : {41.2, 55.0, 98.0}) {
        play(hz, {0, 1, 0, 0, 0.5, 0, 0.5, 1}, out);
        double up, down;
        halves(out, hz, up, down);
        std::printf("wave-gated noise %.1f Hz: upper/lower hiss energy %.1f\n", hz, up / (down + 1));
        check("noise follows the wave", up > 50 * down);
        // Square: the gate is hard on/off.
        play(hz, {1, 1, 0, 0, 0.5, 0, 0.5, 1}, out);
        halves(out, hz, up, down);
        check("square gates hard", up > 50 * down);
    }
    // Floor brings the noise up in the gaps.
    {
        play(55.0, {0, 0, 0, 0, 0.5, 1, 0.5, 1}, out);
        double up, down;
        halves(out, 55.0, up, down);
        check("floor alone is steady", up < 1.3 * down && down < 1.3 * up);
        play(55.0, {0, 0.6, 0, 0, 0.5, 0.8, 0.5, 1}, out);
        halves(out, 55.0, up, down);
        check("floor fills the gaps", down > 0.02 * up && up > 1.5 * down);
    }
    // LFO: the noise throbs at Rate whatever the note.
    for (double rate : {2.0, 4.0, 9.0})
        for (double hz : {41.2, 82.4}) {
            play(hz, {0, 1, 1, 0, 0.5, 0, rate_control(rate), 1}, out);
            const double found = throb(out);
            std::printf("lfo %.1f Hz at note %.1f Hz: hiss throbs at %.2f Hz\n", rate, hz, found);
            check("lfo rate", std::fabs(found - rate) < 0.06 * rate + 0.1);
        }
    // Drive: sub harmonics, odd and (with its bias) even.
    {
        play(55.0, {0, 0, 0, 1, 0.5, 0, 0.5, 1}, out);
        const double f = tone(out, 22050, 55.0);
        std::printf("drive: 2nd %.1f dB, 3rd %.1f dB\n", 20 * std::log10(tone(out, 22050, 110.0) / f),
                    20 * std::log10(tone(out, 22050, 165.0) / f));
        check("drive adds the 3rd", tone(out, 22050, 165.0) > 0.15 * f);
        check("drive adds the 2nd", tone(out, 22050, 110.0) > 0.01 * f);
        play(55.0, clean, other);
        check("drive keeps the level", rms(out, 22050, 22050) < 1.5 * rms(other, 22050, 22050));
    }
    // Tone: dark noise has far less top than bright.
    {
        play(55.0, {0, 0, 0, 0, 0.0, 1, 0.5, 1}, out);
        const double dark = hiss_rms(out);
        play(55.0, {0, 0, 0, 0, 1.0, 1, 0.5, 1}, out);
        const double bright = hiss_rms(out);
        std::printf("tone: dark/bright hiss %.3f\n", dark / bright);
        check("tone darkens", dark < 0.25 * bright);
    }
    // Filter (task 2730): a low-pass on the tonal wave alone, after Drive and before the noise joins
    // it. 0 is the hardest (the cutoff at the note's fundamental), 100 is out of circuit.
    // At 100 it is out of circuit: the golden is Build 8.3's audio with its Filter at 0 over compat.h's
    // corpus, re-recorded only for the fixes listed at kFilterOpenAudio. The screen changed for #2732.
    {
        const unsigned long long audio = compat::audio(kFull), screen = compat::screen(kFull);
        std::printf("filter 100 audio golden: %s; Shard storm screen golden: %s\n", audio == kFilterOpenAudio ? "identical" : "DIFFERENT",
                    screen == kBuild85Screen ? "identical" : "DIFFERENT");
        std::printf("filter 100 audio digest: 0x%llx\n", audio);
        check("filter 100 audio golden (out of circuit)", audio == kFilterOpenAudio);
        std::printf("Shard storm digest: 0x%llx\n", screen);
        check("Shard storm screen golden", screen == kBuild85Screen);
    }
    // Direction: the sub's harmonics fall steadily as the knob comes down from 100, the same on every
    // key (the cutoff follows the note), while the fundamental keeps its level.
    const double sweep[] = {1.0, 0.4, 0.3, 0.2, 0.1, 0.0};
    for (double wave : {0.6667, 1.0}) {
        double last = 1e9;
        for (double hz : {27.5, 41.2, 55.0, 110.0, 220.0, 440.0}) {
            double f0 = 0, rel[6];
            for (int s = 0; s < 6; ++s) {
                play(hz, {wave, 0, 0, 0, 0.5, 0, 0.5, sweep[s]}, out);
                const double f = tone(out, 22050, hz);
                if (s == 0) f0 = f;
                const unsigned h = wave < 1 ? 2 : 3;
                rel[s] = tone(out, 22050, h * hz) / f;
                if (s > 0) check("filter: harmonics fall as the knob comes down", rel[s] < rel[s - 1] * (s == 1 ? 0.995 : 0.97));
                if (s == 5) {
                    std::printf("filter %s %.1f Hz: harmonic %u %.1f dB at 100, %.1f dB at 0; fundamental x%.3f\n",
                                wave < 1 ? "saw" : "sqr", hz, h, 20 * std::log10(rel[0]), 20 * std::log10(rel[5]), f / f0);
                    // Tamed to a near-sine sub: saw 2nd below -20 dB, square 3rd below -35 dB.
                    check("filter at 0 tames the saw or square", 20 * std::log10(rel[5]) < (wave < 1 ? -20 : -35));
                    check("filter keeps the fundamental's level on every key", f > 0.85 * f0 && f < 1.15 * f0);
                    if (last < 1e8) check("filter follows the note", std::fabs(20 * std::log10(rel[5] / last)) < 2.5);
                    last = rel[5];
                }
            }
        }
    }
    // A sine passes unchanged: its level, and still clean, at any setting.
    for (double hz : {41.2, 110.0}) {
        play(hz, clean, other);
        const double f1 = tone(other, 22050, hz);
        for (double at : {0.0, 0.3, 0.7}) {
            Knobs k = clean;
            k.filter = at;
            play(hz, k, out);
            const double f = tone(out, 22050, hz);
            check("filter keeps a sine's level", f > 0.985 * f1 && f < 1.015 * f1);
            check("filter keeps a sine clean", tone(out, 22050, 2 * hz) < 0.003 * f && tone(out, 22050, 3 * hz) < 0.003 * f);
        }
    }
    // After Drive: at 0 even a fully driven saw comes out a sub.
    {
        play(55.0, {0.6667, 0, 0, 1, 0.5, 0, 0.5, 1}, other);
        play(55.0, {0.6667, 0, 0, 1, 0.5, 0, 0.5, 0}, out);
        const double f = tone(out, 22050, 55.0);
        std::printf("filter on a driven saw: 2nd %.1f -> %.1f dB, 3rd %.1f -> %.1f dB\n",
                    20 * std::log10(tone(other, 22050, 110.0) / tone(other, 22050, 55.0)), 20 * std::log10(tone(out, 22050, 110.0) / f),
                    20 * std::log10(tone(other, 22050, 165.0) / tone(other, 22050, 55.0)), 20 * std::log10(tone(out, 22050, 165.0) / f));
        check("filter tames Drive's harmonics", tone(out, 22050, 110.0) < 0.1 * f && tone(out, 22050, 165.0) < 0.03 * f);
    }
    // The noise is never filtered. Where the output is in its linear range (below the soft
    // ceiling's knee), the voice minus its sub alone is exactly the noise layer: it must be the same
    // samples at every Filter value, with the modulator still reading the unfiltered wave (a square
    // chops the noise as hard with Filter at 0 as at 100).
    {
        const Knobs noisy[] = {{1, 0.5, 0, 0, 0.5, 0, 0.5, 0}, {0.6667, 0.8, 0, 0.4, 0.62, 0.08, 0.5, 0},
                               {1, 0.7, 0, 0.2, 0.72, 0.04, 0.5, 0}, {0.33, 0.5, 0.3, 0.6, 0.22, 0.15, 0.3, 0},
                               {0, 0.6, 0.5, 1, 0.9, 0.3, 0.7, 0}, {0.8, 1, 1, 0.5, 0.1, 0.2, 0.6, 0}};
        static opxy::i32 sub_open[kFrames], sub_at[kFrames];
        const opxy::i32 linear = 536870912;  // half scale: ceiling() is exact below its knee (the knee's first step lands on it)
        bool same = true;
        double compared = 0, energy = 0;
        for (const Knobs& base : noisy)
            for (double hz : {41.2, 98.0, 330.0}) {
                Knobs k = base, quiet = base;
                quiet.buzz = quiet.floor = 0;
                k.filter = quiet.filter = 1;
                play(hz, k, other);
                play(hz, quiet, sub_open);
                for (double at : {0.0, 0.25, 0.6, 0.97}) {
                    k.filter = quiet.filter = at;
                    play(hz, k, out);
                    play(hz, quiet, sub_at);
                    for (unsigned i = 0; i < kFrames; ++i) {
                        if (std::abs(other[i]) >= linear || std::abs(sub_open[i]) >= linear || std::abs(out[i]) >= linear ||
                            std::abs(sub_at[i]) >= linear)
                            continue;
                        const opxy::i32 n_open = other[i] - sub_open[i], n_at = out[i] - sub_at[i];
                        same = same && n_open == n_at;
                        compared += 1;
                        energy += static_cast<double>(n_at) * n_at;
                    }
                }
            }
        std::printf("filter leaves the noise alone: %.0f samples compared, all identical: %s\n", compared, same ? "yes" : "NO");
        check("filter never touches the noise", same && compared > 0.3 * 6 * 3 * 4 * kFrames && energy > 0);
        // The square still gates the noise hard with the filter fully closed.
        play(55.0, {1, 1, 0, 0, 0.5, 0, 0.5, 0}, out);
        double up, down;
        halves(out, 55.0, up, down);
        check("filter at 0: a square still chops the noise", up > 50 * down);
    }
    // No step: leaving 100 changes next to nothing; along the knob the 2nd harmonic moves by under
    // 2.5 dB per 2.5 % and its slope bends gently (no kink), and a live sweep 100 -> 0 -> 100 over a held saw never jumps further than the open
    // saw itself does.
    for (double hz : {27.5, 55.0, 220.0}) {
        play(hz, {0.6667, 0, 0, 0.3, 0.5, 0, 0.5, 1}, other);
        play(hz, {0.6667, 0, 0, 0.3, 0.5, 0, 0.5, 0.999}, out);
        double diff = 0;
        for (unsigned i = 22050; i < kFrames; ++i) diff += (static_cast<double>(out[i]) - other[i]) * (static_cast<double>(out[i]) - other[i]);
        const double leave = std::sqrt(diff / 22050) / rms(other, 22050, 22050);
        double previous = 0, worst = 0, step = 0, kink = 0;
        for (int s = 0; s <= 40; ++s) {
            play(hz, {0.6667, 0, 0, 0.3, 0.5, 0, 0.5, 1 - s / 40.0}, out);
            const double h2 = 20 * std::log10(tone(out, 22050, 2 * hz) / tone(out, 22050, hz));
            if (s > 1) kink = std::fmax(kink, std::fabs((h2 - previous) - step));
            if (s > 0) { worst = std::fmax(worst, std::fabs(h2 - previous)); step = h2 - previous; }
            if (s > 0) check("filter sweeps smoothly down", h2 <= previous + 0.05);
            previous = h2;
        }
        std::printf("filter no step %.1f Hz: leaving 100 changes %.1f dB of the saw; the 2nd harmonic moves at most %.2f dB per 2.5 %%,"
                    " its slope changing by at most %.2f dB\n", hz, 20 * std::log10(leave + 1e-12), worst, kink);
        check("filter leaves 100 without a step", leave < 0.03);
        check("filter has no step along the knob", worst < 2.5 && kink < 0.5);
    }
    {
        // Live sweep, the knob moving every block, on a buzzing saw.
        static viper::Voice voice;
        viper::Shared shared;
        opxy::i32 p[8];
        controls({0.6667, 0, 0, 0.4, 0.5, 0, 0.5, 1}, p);
        opxy::u32 pitch[opxy::block_frames];
        for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = increment(55.0);
        viper::initialize(voice, shared, 1);
        viper::start(voice, shared, 1);
        for (unsigned b = 0; b < kBlocks; ++b) {
            const double t = static_cast<double>(b) / kBlocks;
            p[7] = q(t < 0.5 ? 1 - 2 * t : 2 * t - 1);
            viper::render(voice, shared, 1, out + b * opxy::block_frames, p, pitch);
        }
        play(55.0, {0.6667, 0, 0, 0.4, 0.5, 0, 0.5, 1}, other);
        double jump = 0, open = 0;
        for (unsigned i = 1; i < kFrames; ++i) {
            jump = std::fmax(jump, std::fabs(static_cast<double>(out[i]) - out[i - 1]));
            open = std::fmax(open, std::fabs(static_cast<double>(other[i]) - other[i - 1]));
        }
        std::printf("filter live sweep 100 -> 0 -> 100: largest sample step x%.2f of the open saw's\n", jump / open);
        check("filter live sweep has no click", bounded(out) && jump <= 1.01 * open);
    }
    // Saw and square are band-limited: little energy between the harmonics of a high note.
    {
        const double hz = 1046.5;
        play(hz, {0.6667, 0, 0, 0, 0.5, 0, 0.5, 1}, out);
        double between = 0, on = 0;
        for (int h = 1; h <= 18; ++h) {
            on += tone(out, 22050, hz * h);
            between += tone(out, 22050, hz * (h + 0.5));
        }
        std::printf("saw at %.0f Hz: between/on harmonics %.4f\n", hz, between / on);
        check("saw band-limited", between < 0.03 * on);
    }

    // The screen: every frame valid across controls, notes and alternates; headers read right.
    {
        static viper::DisplayState state;
        static viper::Frame frame;
        std::memset(&frame, 0, sizeof frame);
        viper::display_reset(state);
        opxy::draw::Input in;
        std::memset(&in, 0, sizeof in);
        in.elapsed = 17;
        bool ok = true;
        for (unsigned f = 0; f < 600; ++f) {
            for (unsigned c = 0; c < 8; ++c) in.slots[c] = static_cast<opxy::i32>((f * (c + 3) * 7919u) % 2147483647u);
            if (f % 50 == 0) { in.slots[0] = f % 100 ? 0 : kFull; }
            for (unsigned c = 0; c < 4; ++c) {
                in.shown[c] = static_cast<opxy::u8>(f % 3 == 0 ? c + 4 : c);
                in.parameters[c] = in.slots[in.shown[c]];
            }
            in.note_serial = f / 40;
            in.held_notes = (f / 20) & 1;
            in.reduced_motion = f > 560;
            viper::display(state, in, frame);
            ok = ok && opxy::draw::valid(frame);
        }
        check("screen frames valid", ok);
        in.slots[0] = 0; in.shown[0] = 0; in.parameters[0] = 0;
        in.slots[2] = 0; in.shown[2] = 2; in.parameters[2] = 0;
        viper::display(state, in, frame);
        check("header sine", std::strcmp(frame.header[0], "sine") == 0);
        check("header wave", std::strcmp(frame.header[2], "wave") == 0);
        in.slots[0] = kFull; in.parameters[0] = kFull;
        in.slots[6] = q(rate_control(4.0)); in.shown[2] = 6; in.parameters[2] = in.slots[6];
        viper::display(state, in, frame);
        std::printf("headers: %s %s\n", frame.header[0], frame.header[2]);
        check("header sqr", std::strcmp(frame.header[0], "sqr") == 0);
        check("header hz", std::strcmp(frame.header[2], "4.0hz") == 0);
        in.slots[0] = q(0.40); in.parameters[0] = in.slots[0];
        viper::display(state, in, frame);
        check("header tri", std::strcmp(frame.header[0], "tri") == 0);
    }

    // Every control at 0, 50 % and 100 % in every combination (3^8), idle, attacked, held as an
    // eight-note chord and released: valid, on screen, and the head always reads as the head:
    // furthest right, larger and at least as bright as every facet; shards extend 10 px behind the tail.
    {
        static viper::DisplayState state;
        static viper::Frame frame;
        opxy::draw::Input in;
        std::memset(&in, 0, sizeof in);
        in.elapsed = 17;
        in.highest_note = opxy::draw::notes_unavailable;
        bool ok = true, onscreen = true, head = true;
        const opxy::i32 levels[3] = {0, kFull / 2, kFull};
        for (unsigned combo = 0; combo < 6561; ++combo) {
            unsigned c = combo;
            for (unsigned p = 0; p < 8; ++p) { in.slots[p] = levels[c % 3]; c /= 3; }
            for (unsigned p = 0; p < 4; ++p) { in.shown[p] = static_cast<opxy::u8>(p); in.parameters[p] = in.slots[p]; }
            std::memset(&frame, 0, sizeof frame);
            viper::display_reset(state);
            for (unsigned f = 0; f < 24; ++f) {
                const bool holding = f >= 2 && f < 16;
                in.held_notes = holding ? (combo & 1 ? 8 : 1) : 0;
                in.highest_note = holding ? 36 + combo % 40 : opxy::draw::notes_unavailable;
                if (f == 2 || f == 9) in.note_serial += in.held_notes;  // an attack, then a retrigger
                if (f == 16) in.note_off_serial += 1;
                viper::display(state, in, frame);
                ok = ok && opxy::draw::valid(frame);
                const opxy::draw::Node& h = frame.nodes[91];
                for (unsigned n = 0; n < viper::Frame::node_count; ++n) {
                    const opxy::draw::Node& node = frame.nodes[n];
                    if (node.x == opxy::draw::hidden_x * opxy::draw::unit && node.y == opxy::draw::hidden_y * opxy::draw::unit) continue;
                    onscreen = onscreen && node.x >= 10 * opxy::draw::unit && node.x <= 470 * opxy::draw::unit &&
                               node.y >= 44 * opxy::draw::unit && node.y <= 212 * opxy::draw::unit;
                    const bool leads = (n >= 90 || node.x <= h.x) && node.x >= frame.nodes[78].x - 10 * opxy::draw::unit;
                    if (head && !leads) std::printf("combo %u frame %u: node %u at x %d (head %d, tail %d)\n", combo, f, n,
                                                    node.x >> 10, h.x >> 10, frame.nodes[78].x >> 10);
                    head = head && leads;
                }
                for (unsigned k = 0; k < 12; ++k) {
                    const opxy::draw::Node& station = frame.nodes[78 + k];
                    // a station's facet is 27 px long at scale 1, the head 46 px
                    const bool smaller = station.shade <= h.shade && station.scale * 27 < h.scale * 46;
                    if (head && !smaller) std::printf("combo %u frame %u: station %u shade %u scale %d (head %u, %d)\n", combo, f, k,
                                                      station.shade, station.scale, h.shade, h.scale);
                    head = head && smaller;
                }
            }
        }
        check("every control combination: frames valid", ok);
        check("every control combination: on screen", onscreen);
        check("every control combination: head leads, largest and brightest; shards stay within tail margin", head);
    }


    // Display-only contract for the picked Shard storm screen. Identical seeded poses isolate knobs.
    {
        using namespace opxy::draw;
        auto visible = [](const Node& n) { return n.x != hidden_x * unit; };
        auto pose = [](const Knobs& k, unsigned steps = 24, bool reduced = false) {
            viper::DisplayState state; viper::display_reset(state);
            viper::Frame f{}; Input in{}; in.elapsed = 0; in.highest_note = 36;
            controls(k, in.slots); viper::display(state, in, f);
            in.elapsed = 17; in.note_serial = 1; in.held_notes = 1; in.reduced_motion = reduced;
            for (unsigned i = 0; i < steps; ++i) viper::display(state, in, f);
            return f;
        };
        bool turns = true;
        for (int a = 0; a <= 900; ++a) {
            const auto fast = viper::screen::fan_turn(a), generic = rotation(a);
            turns &= fast.cos == generic.cos && fast.sin == generic.sin;
        }
        check("fan lookup exactly matches SDK rotation at every angle", turns);
        Knobs k = {0, 1, 0, 0, .5, 1, .25, 1};
        bool weights = true, grows = true;
        viper::Frame previous{};
        const double drives[] = {0, .30, .60, 1};
        for (unsigned bank = 0; bank < 4; ++bank) {
            k.drive = drives[bank]; const auto f = pose(k, 1, true);
            for (const auto& n : f.nodes) if (visible(n)) weights &= (n.shade >> 2) == bank;
            for (unsigned j : {78u, 84u}) if (bank) grows &= f.nodes[j].scale >= previous.nodes[j].scale;
            previous = f;
        }
        check("Drive chooses thicker weight banks for every visible node", weights);
        check("Drive fattens facets at a fixed zero-crossing pose", grows);
        bool noise = true;
        // Include raw saw/square, partial LFO and high-rate averaging: Filter must not gate noise.
        for (double wave : {0.0, .6667, 1.0}) for (double mod : {0.0, .5, 1.0})
        for (double rate : {.2, 1.0}) {
            k = {wave, 1, mod, .6, .5, .1, rate, 1}; const auto ref = pose(k);
            for (double filter : {0.0, .5}) {
                k.filter = filter; const auto f = pose(k);
                for (unsigned j = 0; j < 78; ++j) {
                    const auto& a = ref.nodes[j]; const auto& b = f.nodes[j];
                    noise &= visible(a) == visible(b);
                    if (!visible(a)) continue;
                    noise &= a.x == b.x && a.scale == b.scale && a.shade == b.shade && a.cos == b.cos && a.sin == b.sin;
                    if (j < 72) {
                        const int edgeA = ref.nodes[78 + j % 12].scale * 13 + 2 * unit;
                        const int edgeB = f.nodes[78 + j % 12].scale * 13 + 2 * unit;
                        noise &= std::abs(a.y - 128 * unit) - edgeA == std::abs(b.y - 128 * unit) - edgeB;
                    } else noise &= a.y == b.y;
                }
            }
        }
        check("Filter leaves every noise ring's gate, grain, shade, turn and extra reach unchanged", noise);
        // #2733: closing Filter dims the body of a bright wave by greys (never the head); a sine keeps its greys.
        bool dims = true, sine_kept = true;
        for (double wave : {.6667, 1.0}) for (double drive : {0.0, .6}) {
            k = {wave, .6, 0, drive, .5, 0, .25, 1};
            const auto open = pose(k); k.filter = 0; const auto closed = pose(k);
            unsigned lit_open = 0, lit_closed = 0;
            for (unsigned j = 78; j < 90; ++j) { lit_open += open.nodes[j].shade & 3; lit_closed += closed.nodes[j].shade & 3; }
            dims &= lit_closed + 6 <= lit_open;
            for (unsigned j = 90; j < 93; ++j) dims &= open.nodes[j].shade == closed.nodes[j].shade;
        }
        k = {0, .6, 0, 0, .5, 0, .25, 1}; const auto sine_open = pose(k); k.filter = 0; const auto sine_closed = pose(k);
        for (unsigned j = 78; j < 90; ++j) sine_kept &= sine_open.nodes[j].shade == sine_closed.nodes[j].shade;
        check("Filter closed dims a saw's or square's facets, not the head", dims);
        check("Filter leaves a clean sine's facets lit", sine_kept);
        k = {0, 1, 0, 0, .5, 0, .25, 1};
        const auto wave = pose(k, 1, true);
        bool gate = true, crest = false;
        for (unsigned j = 0; j < 12; ++j) {
            const auto raw = viper::screen::wave_sine(0u - j * viper::screen::kSpacing);
            if (visible(wave.nodes[j])) gate &= raw > 0;
            crest |= visible(wave.nodes[48 + j]);
        }
        check("wave gate opens only on upper half and all three rings open at crest", gate && crest);
        k.mod = 1; const auto lfo = pose(k, 1, true); bool together = true;
        for (unsigned ring = 0; ring < 3; ++ring) for (unsigned j = 1; j < 12; ++j)
            together &= visible(lfo.nodes[ring * 24 + j]) == visible(lfo.nodes[ring * 24]);
        check("LFO opens each ring together", together);
        k.buzz = 0; k.floor = 1; const auto floor = pose(k); bool steady = true;
        for (unsigned j = 0; j < 12; ++j) steady &= visible(floor.nodes[j]);
        check("Floor alone keeps noise open everywhere", steady);
        bool pop = true;
        for (unsigned step = 1; step <= 20; ++step) {
            const auto f = pose(k, step); const int dx = f.nodes[91].x - 420 * unit;
            if (step == 1) pop &= dx > 0;
            if (step >= 3) pop &= std::abs(dx) < unit;
            pop &= dx >= -unit;
            if (step >= 16) pop &= dx == 0;
        }
        const auto still = pose(k, 1, true);
        check("note pop lands within two frames, undershoots once and settles", pop);
        check("reduced motion freezes pop and hides flare", still.nodes[91].x == 420 * unit && !visible(still.nodes[90]));
        bool tone = true; int oldscale = 9999;
        for (unsigned t = 0; t < 3; ++t) {
            k.tone = t * .5; const auto f = pose(k);
            tone &= (f.nodes[0].shade & 3) == t + 1 && f.nodes[0].scale < oldscale;
            oldscale = f.nodes[0].scale;
        }
        check("Tone moves from coarse grey to fine white shards", tone);
    }

    if (failures) std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
