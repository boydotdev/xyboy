// Renders Wavestack demos to 16-bit mono WAV on the host, with the machine's own
// engine. The OP-XY applies the amp envelope, glide and filter after the engine;
// this harness stands in for them (ADSR, linear glide, a two-pole low-pass), so
// the renders sound like a track, not a bare oscillator.
//   render <scene> <out.wav>     scenes: sweep, pad, lead, bass, serum
// Build with -DUSER_BANK='"path/to/user.cpp"' (the empty bank, or an imported one).
#include "engine.cpp"
#include "factory.cpp"
#include USER_BANK
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
const double kRate = 44100.0;
const unsigned kBlock = opxy::block_frames;

struct Note { double start, length, midi, velocity; };
struct Scene {
    double seconds;
    double table, position, warp, unison;        // 0..1 controls
    double position_depth, position_rate;        // a triangle LFO on Position (M4 Value), cycles/s
    double warp_depth, warp_rate;                // and on Warp
    double attack, decay, sustain, release;      // amp envelope, seconds / level
    double cutoff, cutoff_env, resonance;        // filter: Hz, env amount in octaves, 0..1
    double glide;                                // seconds, mono legato when > 0
    std::vector<Note> notes;
    double gain;
};

opxy::i32 q31(double v) { return v >= 1 ? 0x7fffffff : v <= 0 ? 0 : static_cast<opxy::i32>(v * 2147483648.0); }
double triangle(double t, double rate) {
    const double x = std::fmod(t * rate, 1.0);
    return x < 0.5 ? 2 * x : 2 - 2 * x;
}
double hz(double midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12); }

struct Player {
    wavestack::Voice voice;
    wavestack::Shared shared;
    const Note* note = nullptr;
    double from_midi = 0, env = 0, time = 0, released = -1, low = 0, band = 0, release_level = 0, onset = 0;
    bool active = false;
};

std::vector<float> render(const Scene& s) {
    const unsigned total = static_cast<unsigned>(s.seconds * kRate) / kBlock * kBlock;
    std::vector<float> out(total, 0.0f);
    const unsigned voices = s.glide > 0 ? 1 : 8;
    static Player players[8];
    for (unsigned v = 0; v < voices; ++v) {
        players[v] = Player();
        wavestack::initialize(players[v].voice, players[v].shared, v + 1);
    }
    std::vector<bool> started(s.notes.size(), false);
    opxy::i32 block[kBlock];
    opxy::u32 pitch[kBlock];
    for (unsigned b = 0; b < total; b += kBlock) {
        const double now = b / kRate;
        // Note starts: a free (or the oldest) player, or with glide the one player legato.
        for (size_t n = 0; n < s.notes.size(); ++n) {
            if (started[n] || s.notes[n].start > now) continue;
            started[n] = true;
            Player* p = &players[0];
            if (voices > 1) {
                for (unsigned v = 0; v < voices; ++v)
                    if (!players[v].active) { p = &players[v]; break; }
            }
            const bool legato = s.glide > 0 && p->active && p->released < 0;
            if (legato) {
                const double elapsed = std::fmin(1.0, p->time / s.glide);
                p->from_midi = p->from_midi + (p->note->midi - p->from_midi) * elapsed;
            } else {
                p->from_midi = s.notes[n].midi;
                wavestack::start(p->voice, p->shared, 1);
                if (!p->active) p->env = p->low = p->band = 0;
            }
            p->onset = p->env;  // a retriggered voice attacks from where its release had got to
            {
            }
            p->note = &s.notes[n];
            p->time = 0;
            p->released = -1;
            p->active = true;
        }
        const double lfo_p = triangle(now, s.position_rate) - 0.5, lfo_w = triangle(now, s.warp_rate);
        const opxy::i32 parameters[8] = {q31(s.table), q31(s.position + s.position_depth * lfo_p),
                                         q31(s.warp + s.warp_depth * lfo_w), q31(s.unison), 0, 0, 0, 0};
        for (unsigned v = 0; v < voices; ++v) {
            Player& p = players[v];
            if (!p.active) continue;
            if (p.released < 0 && p.time >= p.note->length) {
                p.released = 0;
                p.release_level = p.env;
            }
            double midi = p.note->midi;
            if (s.glide > 0 && p.time < s.glide) midi = p.from_midi + (p.note->midi - p.from_midi) * p.time / s.glide;
            for (unsigned i = 0; i < kBlock; ++i) pitch[i] = static_cast<opxy::u32>(hz(midi) / kRate * 4294967296.0);
            wavestack::render(p.voice, p.shared, v + 1, block, parameters, pitch);
            for (unsigned i = 0; i < kBlock; ++i) {
                const double t = p.time + i / kRate;
                double env;
                if (p.released >= 0) {
                    const double r = p.released + i / kRate;
                    env = p.release_level * std::exp(-r * 5.0 / s.release);
                } else if (t < s.attack) {
                    env = p.onset + (1 - p.onset) * t / s.attack;
                } else {
                    env = s.sustain + (1 - s.sustain) * std::exp(-(t - s.attack) * 5.0 / s.decay);
                }
                p.env = env;
                // Chamberlin state-variable low-pass: cutoff opens with the envelope.
                double cutoff = s.cutoff * std::pow(2.0, s.cutoff_env * env);
                if (cutoff > 7000) cutoff = 7000;  // where this simple filter stays stable
                const double f = 2 * std::sin(3.141592653589793 * cutoff / kRate / 2);
                const double q = 1.9 - 1.75 * s.resonance;
                const double x = block[i] / 2147483648.0;
                p.low += f * p.band;
                const double high = x - p.low - q * p.band;
                p.band += f * high;
                const double y = s.cutoff >= 15000 ? x : p.low;  // 15 kHz and up: no filter
                out[b + i] += static_cast<float>(y * env * p.note->velocity * s.gain);
            }
            p.time += kBlock / kRate;
            if (p.released >= 0) {
                p.released += kBlock / kRate;
                if (p.released > s.release * 1.5) p.active = false;
            }
        }
    }
    // Normalize to -1 dBFS peak, as a bounce would.
    float peak = 0;
    for (float x : out) peak = std::fmax(peak, std::fabs(x));
    if (peak > 0)
        for (float& x : out) x *= 0.89f / peak;
    return out;
}

void write_wav(const char* path, const std::vector<float>& samples) {
    FILE* f = std::fopen(path, "wb");
    const unsigned bytes = static_cast<unsigned>(samples.size() * 2);
    auto u32 = [&](unsigned v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](unsigned short v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(1); u32(44100); u32(88200); u16(2); u16(16);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (float x : samples) {
        const double y = std::fmax(-1.0, std::fmin(1.0, x));
        const short v = static_cast<short>(std::lround(y * 32767));
        std::fwrite(&v, 2, 1, f);
    }
    std::fclose(f);
}

double slot(int table) { return (2 * table + 1) / 32.0; }

Scene base() {
    Scene s = {};
    s.attack = 0.01; s.decay = 0.4; s.sustain = 0.8; s.release = 0.3;
    s.cutoff = 20000; s.cutoff_env = 0; s.resonance = 0.1; s.gain = 1;
    return s;
}
}

int main(int argc, char** argv) {
    if (argc < 3) { std::puts("usage: render <sweep|pad|lead|bass|serum> <out.wav>"); return 1; }
    Scene s = base();
    const char* name = argv[1];
    if (!std::strcmp(name, "sweep")) {
        // Every factory table in turn: one held C3, Position swept front to back and back by a triangle LFO.
        std::vector<float> all;
        for (int t = 0; t < 8; ++t) {
            Scene one = base();
            one.seconds = 3.0; one.table = slot(t); one.position = 0.5; one.position_depth = 1.0;
            one.position_rate = 1 / 2.6; one.attack = 0.02; one.release = 0.25; one.sustain = 1;
            one.notes = {{0.0, 2.6, 48, 1.0}};
            const std::vector<float> part = render(one);
            all.insert(all.end(), part.begin(), part.end());
        }
        write_wav(argv[2], all);
        return 0;
    }
    if (!std::strcmp(name, "pad")) {
        // PWM table, full-ish unison, slow Position drift, soft filter: a chord pad.
        s.seconds = 13; s.table = slot(1); s.position = 0.4; s.position_depth = 0.5; s.position_rate = 0.11;
        s.warp = 0.15; s.unison = 0.85; s.attack = 0.9; s.decay = 2; s.sustain = 0.9; s.release = 1.6;
        s.cutoff = 900; s.cutoff_env = 2.2; s.resonance = 0.2; s.gain = 0.3;
        const double chords[4][4] = {{48, 55, 59, 64}, {45, 52, 55, 60}, {41, 48, 52, 57}, {43, 50, 53, 59}};
        for (int c = 0; c < 4; ++c)
            for (int n = 0; n < 4; ++n) s.notes.push_back({c * 3.0, 2.7, chords[c][n], 0.8});
    } else if (!std::strcmp(name, "lead")) {
        // Vocal table with the Formant warp swept by an LFO, a touch of unison and glide.
        s.seconds = 11; s.table = slot(2); s.position = 0.45; s.position_depth = 0.6; s.position_rate = 0.23;
        s.warp = 0.1; s.warp_depth = 0.55; s.warp_rate = 0.37; s.unison = 0.25;
        s.attack = 0.02; s.decay = 0.6; s.sustain = 0.85; s.release = 0.35; s.glide = 0.07;
        s.cutoff = 3500; s.cutoff_env = 1.2; s.resonance = 0.25;
        const double melody[][2] = {{67, 0.5}, {70, 0.5}, {72, 1.0}, {74, 0.5}, {72, 0.5}, {70, 1.0}, {67, 0.75},
                                    {65, 0.25}, {67, 1.5}, {62, 0.5}, {65, 0.5}, {67, 0.5}, {70, 0.5}, {72, 2.0}};
        double t = 0.2;
        for (auto& m : melody) { s.notes.push_back({t, m[1] * 0.95, m[0], 1.0}); t += m[1] * 0.75; }
    } else if (!std::strcmp(name, "bass")) {
        // Growl table, FM warp pumped by an LFO, mono with glide: a wobbly growl bass.
        s.seconds = 9; s.table = slot(5); s.position = 0.5; s.position_depth = 0.8; s.position_rate = 1.5;
        s.warp = 0.15; s.warp_depth = 0.5; s.warp_rate = 0.75; s.unison = 0.3;
        s.attack = 0.005; s.decay = 0.3; s.sustain = 0.9; s.release = 0.12; s.glide = 0.05;
        s.cutoff = 1800; s.cutoff_env = 1.5; s.resonance = 0.3;
        const double line[][2] = {{36, 0.75}, {36, 0.25}, {39, 0.5}, {36, 0.5}, {43, 0.75}, {41, 0.25},
                                   {39, 0.5}, {34, 0.5}, {36, 1.0}, {36, 0.5}, {48, 0.5}, {46, 0.5}, {43, 1.5}};
        double t = 0.1;
        for (auto& m : line) { s.notes.push_back({t, m[1] * 0.55 * 0.9, m[0], 1.0}); t += m[1] * 0.55; }
    } else if (!std::strcmp(name, "serum")) {
        // The first user table (slot 8): a held chord swept through, then a bass line.
        s.seconds = 12; s.table = slot(8); s.position = 0.5; s.position_depth = 1.0; s.position_rate = 0.16;
        s.unison = 0.5; s.attack = 0.05; s.decay = 1; s.sustain = 0.9; s.release = 0.8;
        s.cutoff = 5000; s.cutoff_env = 1; s.resonance = 0.15; s.gain = 0.35;
        for (double n : {48.0, 55.0, 60.0, 63.0}) s.notes.push_back({0.0, 5.5, n, 0.8});
        const double line[] = {36, 36, 43, 36, 39, 36, 46, 43};
        for (int i = 0; i < 8; ++i) s.notes.push_back({6.3 + i * 0.6, 0.45, line[i], 1.0});
    } else {
        std::puts("unknown scene");
        return 1;
    }
    write_wav(argv[2], render(s));
    return 0;
}
