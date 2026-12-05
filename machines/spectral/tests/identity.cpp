// Golden words/audio from 873dd5f, before the bit-identical #2682 rework.
// Integer PCM and controls make these independent of host libm rounding.
#include "../sample.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace spectral;
namespace {
struct Prepared {
    std::vector<u32> words;
    opxy::SampleAnalysis analysis;
    Prepared(opxy::SampleView sample, u32 chunk) : words(analysis_words(sample)), analysis{} {
        Preparation job{};
        if (!prepare_begin(job, sample, words.data(), words.size())) std::abort();
        u32 cursor = 0;
        while (prepare_step(job, chunk, cursor) == opxy::prepare_running) {}
        if (!prepared(job, analysis)) std::abort();
    }
};
u32 hash_word(u32 hash, u32 value) {
    for (u32 byte = 0; byte < 4; ++byte) {
        hash = (hash ^ (value & 255)) * 16777619u;
        value >>= 8;
    }
    return hash;
}
}
int main() {
    const u32 frames[] = {1, 257, 8193, 52920, 882000};
    const u32 channels[] = {1, 2, 1, 2, 1};
    const u32 rates[] = {8000, 48000, 44100, 192000, 44100};
    const u32 chunks[] = {1, 127, 2048, 4096, 127};
    const u32 analysis_hashes[] = {0x1992b146, 0xedc7c875, 0x8a58cf85, 0x91584fad, 0xdd8698e1};
    const u32 audio_hashes[] = {0x5e509dc5, 0x4cde3f20, 0x96848344, 0xa8f3aef8, 0xa0018bc5};  // proposals: squared Position + Smear reach +-25 %
    for (u32 test = 0; test < 5; ++test) {
        std::vector<i16> pcm(frames[test] * channels[test]);
        u32 random = 2682;
        for (auto &value : pcm) {
            random = random * 1664525u + 1013904223u;
            value = static_cast<i16>(static_cast<i32>(random >> 16) - 32768);
        }
        opxy::SampleView sample{pcm.data(), frames[test], rates[test], channels[test]};
        Prepared original(sample, chunks[test]);
        sample.rate = rates[test] == 48000 ? 44100 : 48000;
        Prepared alternate(sample, 4096);
        u32 analysis_hash = 2166136261u;
        for (auto word : original.words) analysis_hash = hash_word(analysis_hash, word);
        Voice voice{};
        initialize(voice, sample);
        start(voice);
        i32 out[64], parameters[8] = {};
        u32 pitch[64];
        opxy::SampleBlock block{out, parameters, pitch, opxy::Transport{}, opxy::SampleRegion{},
                                &original.analysis, 0, 1, 0, 0};
        u32 audio_hash = 2166136261u;
        for (u32 b = 0; b < 256; ++b) {
            if (b % 13 == 0)
                for (auto &value : parameters) {
                    random = random * 1664525u + 1013904223u;
                    value = static_cast<i32>(random & 0x7fffffffu);
                }
            parameters[4] = b < 40 ? 0 : b < 160 ? 0x7fffffff : 0x40000000;
            if (b % 97 == 0) start(voice);
            for (u32 n = 0; n < 64; ++n) pitch[n] = 6380000 + (b & 1 ? n * 12345 : 0);
            block.analysis = b % 61 == 0 ? nullptr : (b / 32) & 1 ? &alternate.analysis : &original.analysis;
            render_sample(voice, block);
            for (auto value : out) audio_hash = hash_word(audio_hash, static_cast<u32>(value));
        }
        if (analysis_hash != analysis_hashes[test] || audio_hash != audio_hashes[test]) {
            std::fprintf(stderr, "FAIL identity case %u: analysis %08x != %08x, audio %08x != %08x\n",
                         test, analysis_hash, analysis_hashes[test], audio_hash, audio_hashes[test]);
            return 1;
        }
    }
    std::puts("PASS original analysis/audio goldens, worker chunks, live bank/control/pitch changes and dry/wet state");
}
