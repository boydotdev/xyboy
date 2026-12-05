// Sound checks for Wavestack, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine machines/wavestack
#include "../engine.cpp"
#include "../factory.cpp"
#include "../user.cpp"
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

const unsigned kBlocks = 345;  // half a second
const unsigned kLength = kBlocks * opxy::block_frames;
const opxy::i32 kFull = 0x7fffffff, kHalf = 0x40000000;
opxy::i32 out[kLength];

// The Table control's value for table t (the middle of its slot).
opxy::i32 table_control(unsigned t) { return static_cast<opxy::i32>((t * 2 + 1) * (1u << 26)); }

void play(double hz, const opxy::i32* parameters, unsigned owner = 1) {
    static wavestack::Voice voice;
    wavestack::Shared shared;
    wavestack::initialize(voice, shared, owner);
    wavestack::start(voice, shared, owner);
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0);
    for (unsigned b = 0; b < kBlocks; ++b)
        wavestack::render(voice, shared, owner, out + b * opxy::block_frames, parameters, pitch);
}

bool bounded() {
    for (unsigned i = 0; i < kLength; ++i)
        if (out[i] < -1073741824 || out[i] > 1073741824) return false;
    return true;
}
double rms(unsigned from = 4096) {
    double sum = 0;
    for (unsigned i = from; i < kLength; ++i) sum += static_cast<double>(out[i]) * out[i];
    return std::sqrt(sum / (kLength - from)) / 1073741824.0;
}
// Energy at frequency f over 8192 samples (Hann window), relative to full scale.
double tone(double f, unsigned from = 8192) {
    double re = 0, im = 0;
    for (unsigned i = 0; i < 8192; ++i) {
        const double w = 0.5 - 0.5 * std::cos(6.283185307179586 * i / 8192);
        const double phase = 6.283185307179586 * f * i / 44100.0;
        re += w * out[from + i] * std::cos(phase);
        im += w * out[from + i] * std::sin(phase);
    }
    return (re * re + im * im) / (4096.0 * 4096.0 * 1073741824.0 * 1073741824.0);
}
// The shortest lag between 0.5 ms and 25 ms where the signal nearly matches itself.
double period(unsigned from = 8192) {
    static double score[1103];
    double best = 0;
    for (unsigned lag = 22; lag < 1103; ++lag) {
        double sum = 0;
        for (unsigned i = from; i < from + 4096; ++i) sum += static_cast<double>(out[i]) * out[i + lag];
        score[lag] = sum;
        if (sum > best) best = sum;
    }
    for (unsigned lag = 23; lag + 1 < 1103; ++lag)
        if (score[lag] >= 0.9 * best && score[lag] >= score[lag - 1] && score[lag] >= score[lag + 1]) {
            const double a = score[lag - 1], b = score[lag], c = score[lag + 1], d = a - 2 * b + c;
            return lag + (d ? 0.5 * (a - c) / d : 0);
        }
    return 0;
}
}

int main() {
    using namespace wavestack;
    check("eight factory tables, an empty user bank", bank_count(factory_bank) == 8 && bank_count(user_bank) == 0);
    for (unsigned t = 0; t < 8; ++t) {
        const Table table = table_at(t);
        check("every factory table is usable", usable(*table.record) && table.index == t);
        check("the Table knob reaches each table", table_for(table_control(t)).index == t);
        check("past the last table the knob wraps", table_for(table_control(t + 8)).index == t);
    }
    check("full Table is the last slot, wrapped", table_for(kFull).index == 15 % 8);

    // Tuning, level and peak: every table, at both ends of Position and full Warp and Unison.
    for (unsigned t = 0; t < 8; ++t)
        for (opxy::i32 position : {0, kFull})
            for (double hz : {55.0, 220.0, 880.0}) {
                const opxy::i32 plain[8] = {table_control(t), position, 0, 0};
                play(hz, plain);
                // In tune: the energy sits on the note's harmonics, not between them.
                double on = 0, off = 0;
                for (double k = 1; k * hz < 20000; ++k) {
                    on = std::fmax(on, tone(k * hz));
                    off = std::fmax(off, tone((k + 0.5) * hz));
                }
                char what[96];
                std::snprintf(what, sizeof what, "table %u harmonic at %.0f Hz (%.1f dB between harmonics)", t, hz,
                              10 * std::log10(off / on + 1e-30));
                check(what, off < on * 1e-3);
                if (t == 0 || t == 1 || t == 5 || t == 7) {  // tables with a strong fundamental: period
                    const double found = period(), expected = 44100.0 / hz;
                    check("in tune", std::fabs(found - expected) < expected * 0.01);
                }
                check("sounds", rms() > 0.02);
                check("within the declared peak", bounded());
                const opxy::i32 heavy[8] = {table_control(t), position, kFull, kFull};
                play(hz, heavy);
                check("full Warp and Unison within the declared peak", bounded());
                std::snprintf(what, sizeof what, "table %u sounds at full Warp and Unison, %.0f Hz (rms %.4f)", t,
                              hz, rms());
                // At 880 Hz full Formant reads the vowel four times faster: its formants pass Nyquist and the
                // band-limited levels leave it faint.
                check(what, rms() > 0.02 || (t == 2 && hz > 800));
            }

    // The soft knee never passes the declared peak, whatever goes in.
    bool within = true;
    for (opxy::i32 y = -1073741823; y < 1073741823; y += 65521) within = within && limit(y) >= -268435455 &&
                                                                         limit(y) <= 268435455;
    check("the limiter holds the ceiling", within);

    // Warp at 0 is the plain table in every mode.
    for (unsigned mode = 0; mode < kWarpModes; ++mode) {
        const WarpSetup w = warp_setup(mode, 0);
        bool same = true;
        for (opxy::u32 p = 0; p < 0xfff00000u; p += 0x00fedcbau) same = same && warp_phase_any(w, p) == p;
        check("Warp 0 reads the plain cycle", same && w.mode == bend);
    }

    // Unison 0 is one copy; Unison adds detuned copies that beat.
    const opxy::i32 single[8] = {table_control(0), kHalf, 0, 0}, wide[8] = {table_control(0), kHalf, 0, kFull};
    play(110.0, single);
    const double one = tone(110.0);
    play(110.0, wide);
    check("Unison keeps the fundamental", tone(110.0) > one * 0.05);
    double centre = tone(110.0), beside = tone(110.0 * std::pow(2.0, 20 / 1200.0));
    check("Unison spreads energy beside the note", beside > 0.01 * centre);

    // Anti-aliasing: a 3.5 kHz saw (Analog, half way) has nothing loud between its harmonics.
    const opxy::i32 saw[8] = {static_cast<opxy::i32>(table_control(0)), kHalf, 0, 0};
    play(3520.0, saw);
    const double fundamental = tone(3520.0);
    double worst = 0;
    for (double f = 300; f < 21000; f += 37.0) {
        double nearest = std::fmod(f, 3520.0);
        if (nearest < 250 || nearest > 3520 - 250) continue;  // skip the harmonics themselves
        const double e = tone(f);
        if (e > worst) worst = e;
    }
    char what[96];
    std::snprintf(what, sizeof what, "high notes don't alias (worst %.1f dB below the fundamental)",
                  10 * std::log10(fundamental / (worst + 1e-30)));
    check(what, worst < fundamental * 1e-4);

    // Position moves the timbre: the first and last Analog frames differ.
    const opxy::i32 first[8] = {table_control(0), 0, 0, 0}, last[8] = {table_control(0), kFull, 0, 0};
    play(220.0, first);
    const double sine_second = tone(440.0) / tone(220.0);
    play(220.0, last);
    check("Position scans the table", tone(440.0) / tone(220.0) > sine_second * 100);

    // Half Warp stays harmonic in every mode: no chaos, little aliasing.
    for (unsigned t = 0; t < 8; ++t) {
        const opxy::i32 warped[8] = {table_control(t), kHalf, kHalf, 0};
        play(130.0, warped);
        double on = 0, off = 0;
        for (double k = 1; k * 130.0 < 15000; ++k) {
            on += tone(k * 130.0);
            off += tone((k + 0.5) * 130.0);
        }
        std::snprintf(what, sizeof what, "table %u at half Warp stays harmonic (%.1f dB between)", t,
                      10 * std::log10(off / on));
        check(what, off < on * 3e-4);
    }

    // Each warp mode changes the sound.
    for (unsigned t = 0; t < 8; ++t) {
        const opxy::i32 plain[8] = {table_control(t), kHalf, 0, 0}, warped[8] = {table_control(t), kHalf, kHalf, 0};
        play(220.0, plain);
        static opxy::i32 before[kLength];
        for (unsigned i = 0; i < kLength; ++i) before[i] = out[i];
        play(220.0, warped);
        double diff = 0;
        for (unsigned i = 4096; i < kLength; ++i) diff += std::fabs(static_cast<double>(out[i]) - before[i]);
        check("Warp changes the sound", diff / (kLength - 4096) > 1e6);
    }


    // The sub (the LFO alternate's nine choices). Every Build 2 value keeps its filter mode.
    bool same_mode = true;
    for (opxy::u32 k = 0; k < 65536; ++k) {
        const opxy::i32 word = static_cast<opxy::i32>(k << 15);
        same_mode = same_mode && lfo::choice_of(word) / 3 == lfo::mode_of(word);
    }
    check("each choice keeps its Build 2 filter mode", same_mode);
    // The choice's centre, as a control word.
    auto choice = [](unsigned c) { return static_cast<opxy::i32>((c * 2 + 1) * (0x7fffffffu / 18)); };
    check("default, presets and full right keep no sub",
          lfo::sub_of(0) == lfo::no_sub && lfo::sub_of(kHalf) == lfo::no_sub &&
              lfo::sub_of(static_cast<opxy::i32>(0.9 * 2147483648.0)) == lfo::no_sub && lfo::sub_of(kFull) == lfo::no_sub);
    for (unsigned c = 0; c < lfo::kChoices; ++c) check("choice centres land", lfo::choice_of(choice(c)) == c);
    // Within the declared peak for every table and choice, at full Warp and Unison.
    for (unsigned t = 0; t < 8; ++t)
        for (unsigned c = 0; c < lfo::kChoices; ++c)
            for (double hz : {41.2, 220.0, 880.0}) {
                const opxy::i32 heavy[8] = {table_control(t), kHalf, kFull, kFull, choice(c), kHalf, kFull, 0};
                play(hz, heavy);
                std::snprintf(what, sizeof what, "table %u choice %u at %.0f Hz within the declared peak", t, c, hz);
                check(what, bounded());
            }
    // sub adds a sine an octave down, sub2 two; off adds nothing there.
    {
        const double hz = 220.0;
        opxy::i32 p[8] = {table_control(0), kHalf, 0, 0, choice(0), kHalf, kHalf, 0};
        play(hz, p);
        const double none = tone(hz / 2), top = tone(hz);
        p[4] = choice(1);
        play(hz, p);
        const double one = tone(hz / 2);
        std::snprintf(what, sizeof what, "sub sounds an octave down (%.1f dB re the table's fundamental)",
                      10 * std::log10(one / top));
        check(what, one > none * 1e4 && one > top * 0.1 && one < top * 4);
        check("sub is in tune", tone(hz / 2 * 1.12) < one * 0.01 && tone(hz / 2 * 0.88) < one * 0.01);
        p[4] = choice(2);
        play(hz, p);
        check("sub2 sounds two octaves down", tone(hz / 4) > one * 0.5 && tone(hz / 2) < one * 1e-3);
    }
    // env follows the filter's once sweep: a sub pluck (Depth right), a swell (left).
    {
        const double hz = 110.0;
        opxy::i32 p[8] = {table_control(0), kHalf, 0, 0, choice(7), static_cast<opxy::i32>(0.5 * kFull), kFull, 0};
        play(hz, p);
        const double early = tone(hz / 2, 0), late = tone(hz / 2, kLength - 8192);
        std::snprintf(what, sizeof what, "env with Depth right is a sub pluck (%.1f dB down)", 10 * std::log10(early / late));
        check(what, early > late * 100);
        p[6] = 0;
        play(hz, p);
        check("env with Depth left is a sub swell", tone(hz / 2, kLength - 8192) > tone(hz / 2, 0) * 100);
        // pump follows the loop: the sub's level rises and falls.
        p[4] = choice(5);
        p[5] = static_cast<opxy::i32>(0.6 * kFull);  // 1.8 Hz
        p[6] = kFull;
        play(hz, p);
        double lo = 1e30, hi = 0;
        for (unsigned from = 0; from + 2048 <= kLength; from += 1024) {
            double re = 0, im = 0;
            for (unsigned i = 0; i < 2048; ++i) {
                const double ph = 6.283185307179586 * hz / 2 * (from + i) / 44100.0;
                re += out[from + i] * std::cos(ph);
                im += out[from + i] * std::sin(ph);
            }
            const double e = re * re + im * im;
            lo = std::fmin(lo, e);
            hi = std::fmax(hi, e);
        }
        check("pump moves the sub's level", hi > lo * 30);
    }

    // The sub stays phase-locked to the first copy: after any number of blocks
    // its phase is exactly half (a quarter of) the copy's 33-bit (34-bit) phase.
    for (unsigned c : {1u, 2u})
        for (double hz : {27.5, 261.6, 3951.0}) {
            static Voice v;
            Shared sh;
            initialize(v, sh, 1);
            start(v, sh, 1);
            const opxy::i32 p[8] = {table_control(0), kHalf, 0, kFull, choice(c), kHalf, kHalf, 0};
            opxy::u32 pitch[opxy::block_frames];
            unsigned long long total = 0;
            bool locked = true;
            for (unsigned b = 0; b < 3000; ++b) {
                for (unsigned i = 0; i < opxy::block_frames; ++i) {
                    pitch[i] = static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0 * (1 + 0.02 * ((b + i) % 7)));
                    total += pitch[i];
                }
                render(v, sh, 1, out, p, pitch);
                locked = locked && v.copies[0].phase == static_cast<opxy::u32>(total) &&
                         v.lfo.wraps == ((total >> 32) & (c == 2 ? 3u : 1u));
            }
            std::snprintf(what, sizeof what, "sub%s stays phase-locked at %.0f Hz under a moving pitch", c == 2 ? "2" : "", hz);
            check(what, locked);
        }

    if (failures) std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
