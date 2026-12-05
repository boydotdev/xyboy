// Feed tools/screens timelines to Spectral's real sample-display callback, with a
// prepared analysis of a generated bell (no libm: decaying two-term recurrences from
// literal coefficients, so the source is the same on every host). Host benchmark only.
#include <cstdio>
#include <cstring>
#include <vector>
#include "display.cpp"
#include "analysis.h"

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    FILE* in = std::fopen(argv[1], "rb");
    FILE* out = std::fopen(argv[2], "wb");
    if (!in || !out) return 1;
    // 1.2 s at 44.1 kHz: five inharmonic partials of a struck bell around C4,
    // each y[n+1] = c y[n] - r^2 y[n-1] with c = 2 r cos(w).
    const unsigned frames = 52920;
    const double c[5] = {1.9962553, 1.9853203, 1.9620935, 1.9298112, 1.8752027};
    const double r2[5] = {0.99996, 0.99993, 0.99990, 0.99986, 0.99980};
    const double level[5] = {9000, 7000, 5200, 3600, 2400};
    double y0[5] = {}, y1[5];
    for (int p = 0; p < 5; ++p) y1[p] = level[p];
    std::vector<opxy::i16> pcm(frames);
    for (unsigned n = 0; n < frames; ++n) {
        double sum = 0;
        for (int p = 0; p < 5; ++p) {
            const double y = c[p] * y1[p] - r2[p] * y0[p];
            y0[p] = y1[p]; y1[p] = y; sum += y;
        }
        pcm[n] = static_cast<opxy::i16>(sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum);
    }
    const opxy::SampleView source{pcm.data(), frames, 44100, 1};
    std::vector<opxy::u32> words(spectral::analysis_words(source));
    spectral::Preparation job{};
    opxy::draw::SampleInput sample = {};
    if (!spectral::prepare_begin(job, source, words.data(), static_cast<opxy::u32>(words.size()))) return 1;
    opxy::u32 cursor = 0;
    while (spectral::prepare_step(job, 4096, cursor) == opxy::prepare_running) {}
    if (!spectral::prepared(job, sample.analysis)) return 1;
    sample.status = opxy::draw::sample_ready; sample.serial = 1;
    std::strcpy(sample.name, "bell");
    spectral::DisplayState state = {};
    spectral::Frame frame = {};
    const opxy::u32 size = sizeof frame;
    std::fwrite(&size, 4, 1, out);
    opxy::u32 op;
    opxy::draw::Input input;
    while (std::fread(&op, 4, 1, in) && std::fread(&input, sizeof input, 1, in)) {
        if (!op) {
            spectral::display_reset(state);
            for (unsigned i = 0; i < spectral::Frame::path_count; ++i) frame.paths[i].key = 0;
        } else {
            spectral::display(state, input, sample, frame);
            const opxy::u32 valid = opxy::draw::valid(frame);
            std::fwrite(&frame, sizeof frame, 1, out); std::fwrite(&valid, 4, 1, out);
        }
    }
    std::fclose(in); std::fclose(out);
}
