// Host-only preparation oracle for verify.py; never linked into the machine.
#include "sample.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 6) return 2;
    const unsigned frames = std::strtoul(argv[2], nullptr, 10), channels = std::strtoul(argv[3], nullptr, 10);
    std::vector<opxy::i16> pcm(frames * channels);
    FILE* f = std::fopen(argv[1], "rb");
    if (!f || std::fread(pcm.data(), 2, pcm.size(), f) != pcm.size()) return 3;
    std::fclose(f);
    const opxy::SampleView view{pcm.data(), frames, 44100, channels};
    const unsigned count = wavefile::analysis_words(view);
    std::vector<opxy::u32> bank(count);
    static wavefile::Preparation job;
    if (!wavefile::prepare_begin(job, view, bank.data(), count)) return 4;
    opxy::u32 cursor = 0, steps = 0;
    while (wavefile::prepare_step(job, std::strtoul(argv[5], nullptr, 10), cursor) == opxy::prepare_running) {
        if (++steps > 100000) return 5;
    }
    opxy::SampleAnalysis ready{};
    if (!wavefile::prepared(job, ready)) return 6;
    f = std::fopen(argv[4], "wb");
    if (!f) return 7;
    std::fwrite(bank.data(), 4, count, f); std::fclose(f);
    std::printf("%u source cycles of %u samples -> %u kept, %u steps, %u words\n", job.count, job.cycle, job.kept, steps + 1, count);
}
