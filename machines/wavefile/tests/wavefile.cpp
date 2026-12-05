#include "../sample.cpp"
#include "../display.cpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <fstream>
#include <iterator>
#include <vector>
namespace {
void check(bool ok, const char* what) { if (!ok) { std::fprintf(stderr, "FAIL %s\n", what); std::exit(1); } }
std::string read(const std::string& p) { std::ifstream f(p); return std::string(std::istreambuf_iterator<char>(f), {}); }
}
int main() {
    using namespace wavefile;
    // These are the same machine's voice and illustration, including every LFO/sub fix.
    const std::string here = __FILE__;
    const std::string base = here.substr(0, here.find_last_of("/\\")) + "/../";
    for (const char* name : {"bank.h", "core.h", "frame.h", "voice.h", "screen.h", "warp.h", "unison.h", "lfo.h", "sub.h"}) {
        const std::string ours = read(base + name), original = read(base + "../wavestack/" + name);
        check(!ours.empty() && ours == original, name);
    }
    {
        // Lengths alone: a view's samples are read only for the 16384-sample case.
        auto length = [](u32 frames) { return cycle_of(opxy::SampleView{nullptr, frames, 44100, 1}); };
        check(length(256 * 2048) == 2048 && length(5 * 1024) == 1024 && length(3 * 2048) == 2048, "Serum lengths");
        check(length(12345) == 0 && length(0) == 0 && length(882000) == 0, "unsupported lengths declined");
        // 16384 samples: WaveEdit's 64 x 256 (each 256 a whole cycle) or Serum's 8 x 2048, by content.
        std::vector<i16> eight(16384);
        for (unsigned n = 0; n < eight.size(); ++n)
            eight[n] = static_cast<i16>(std::floor((8000 + 300 * (n >> 8)) * std::sin(n * 6.283185307179586 / 256) + 0.5));
        opxy::SampleView edit{eight.data(), 16384, 44100, 1};
        check(cycle_of(edit) == 256 && analysis_words(edit) == bank_words(64), "WaveEdit 64 x 256");
        for (unsigned n = 0; n < eight.size(); ++n)
            eight[n] = static_cast<i16>(std::floor((8000 + 2000 * (n >> 11)) * std::sin(n * 6.283185307179586 / 2048) + 0.5));
        check(cycle_of(edit) == 2048 && analysis_words(edit) == bank_words(8), "Serum 8 x 2048");
        for (unsigned n = 0; n < eight.size(); ++n)  // a saw: a fundamental, but half its energy elsewhere
            eight[n] = static_cast<i16>((n & 2047) * 16 - 16384);
        check(cycle_of(edit) == 2048, "Serum 8 x 2048 saw");
        for (auto& x : eight) x = 0;
        check(cycle_of(edit) == 256, "silence stays WaveEdit");
    }
    check(source_of(0, 256, 64) == 0 && source_of(63, 256, 64) == 255, "thinning keeps both ends");
    for (unsigned k = 0; k < 32768; ++k) check(mode_of(static_cast<i32>(k << 16)) == k * 10 / 32768, "Mode enum mapping");
    std::vector<i16> pcm(3 * 2048);
    for (unsigned f = 0; f < 3; ++f)
        for (unsigned n = 0; n < 2048; ++n)
            pcm[f * 2048 + n] = static_cast<i16>(std::floor((f + 1) * 9000 * std::sin(n * 6.283185307179586 / 2048) + 0.5));
    const opxy::SampleView view{pcm.data(), static_cast<u32>(pcm.size()), 48000, 1};
    std::vector<u32> bank(analysis_words(view));
    static Preparation job;
    check(prepare_begin(job, view, bank.data(), bank.size()), "prepare starts");
    u32 cursor = 0, last = 0, steps = 0;
    while (prepare_step(job, 4096, cursor) == opxy::prepare_running) {
        check(cursor >= last && ++steps < 1000, "bounded preparation progress"); last = cursor;
    }
    opxy::SampleAnalysis analysis{};
    check(prepared(job, analysis), "ready");
    wavestack::Table table; TableRecord record;
    check(table_of(&analysis, 1, table, record) && record.frames == 3 && record.levels == 6, "common bank format");
    const i16* first = wavestack::frame_at(table, 0, 0), *last_frame = wavestack::frame_at(table, 0, 2);
    check(std::abs(last_frame[64] - 32000) < 8 && std::abs(first[64] - 10667) < 8, "joint peak preserves frame levels");
    // Sample rate does not set oscillator pitch, and a pending table stays silent.
    Voice voice{}; initialize(voice, view); start(voice);
    i32 out[64], p[8] = {0x13333333, 0, 0, 0, 0, 0, 0x40000000, 0}; u32 pitch[64];
    for (auto& x : pitch) x = static_cast<u32>(440.0 / 44100 * 4294967296.0);
    opxy::SampleBlock block{out, p, pitch, opxy::Transport{}, opxy::SampleRegion{}, nullptr, 0, 1, 0, 0};
    render_sample(voice, block); for (auto x : out) check(x == 0, "pending is silent");
    block.analysis = &analysis; render_sample(voice, block);
    bool sounded = false; for (auto x : out) sounded |= x != 0; check(sounded, "ready plays");
    DisplayState state{}; Frame frame{}; opxy::draw::Input input{};
    input.elapsed = 17; for (unsigned i = 0; i < 4; ++i) input.shown[i] = i;
    for (unsigned status = 0; status < 4; ++status) {
        opxy::draw::SampleInput sample{}; sample.status = status; sample.serial = 9; sample.analysis = analysis;
        std::strcpy(sample.name, "Sine test"); display_reset(state); display(state, input, sample, frame);
        check(opxy::draw::valid(frame), "all display states valid");
        check(!std::strcmp(frame.texts[0].chars, status ? "Sine test" : "NO TABLE"), "file name and empty state");
    }
    analysis.word_count = 11; check(!table_of(&analysis, 1, table, record), "short bank rejected");
    // Neither a constant offset nor source Nyquist may be normalized into noise.
    pcm.resize(2048);
    for (unsigned kind = 0; kind < 3; ++kind) {
        for (unsigned n = 0; n < pcm.size(); ++n)
            pcm[n] = kind == 0 ? 0 : kind == 1 ? 23000 : n & 1 ? -23000 : 23000;
        const opxy::SampleView edge{pcm.data(), 2048, 44100, 1};
        bank.resize(analysis_words(edge));
        check(prepare_begin(job, edge, bank.data(), bank.size()), "DC/Nyquist preparation");
        cursor = 0;
        while (prepare_step(job, 128, cursor) == opxy::prepare_running) {}
        check(prepared(job, analysis), "DC/Nyquist ready");
        const i16* samples = reinterpret_cast<const i16*>(analysis.words + kHeaderWords);
        for (unsigned n = 0; n < kFrameSamples; ++n) check(samples[n] == 0, "DC/Nyquist removed exactly");
    }
    std::puts("PASS drift, frame detection, thinning, enum, normalization, audio and screen states");
}
