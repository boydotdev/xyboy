#include "../sample.cpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
using namespace spectral;
int main(int argc, char **argv) {
    // A precisely known single-partial bank isolates oscillator band limiting
    // from FFT window leakage. It is only a test fixture, never a preset path.
    std::vector<u32> words(word_count(2), 0);
    words[0] = kMagic;
    words[1] = 2;
    words[2] = kPartials;
    words[kHeader + 1] = words[kHeader + kPartials * 2 + 1] = 12000;
    opxy::SampleAnalysis analysis{};
    analysis.words = words.data();
    analysis.word_count = words.size();
    i32 params[8] = {0, 715827882, 0, 0, 0, 0, 0, 0}, out[64];
    u32 pitch[64];
    opxy::SampleBlock block{out, params, pitch, opxy::Transport{}, opxy::SampleRegion{}, &analysis, 0, 1, 0, 0};
    for (double hz : {65.406, 440., 5000., 12000., 18000., 23000.}) {
        Voice v{};
        initialize(v, {});
        start(v);
        for (auto &p : pitch)
            p = static_cast<u32>(hz / 44100 * 4294967296.0);
        char path[4096];
        std::snprintf(path, sizeof(path), "%s/bandlimit-%.0f.raw", argc > 1 ? argv[1] : "", hz);
        FILE *f = argc > 1 ? std::fopen(path, "wb") : nullptr;
        double peak = 0;
        for (u32 b = 0; b < 1024; ++b) {
            render_sample(v, block);
            for (auto x : out)
                peak = std::fmax(peak, std::abs(x / 2147483648.));
            if (f)
                std::fwrite(out, 4, 64, f);
        }
        if (f)
            std::fclose(f);
        if (peak > .5 || (hz > 22050 && peak != 0) || (hz < 18000 && peak < .2))
            return 1;
        std::printf("bandlimit %.3f Hz peak %.8f\n", hz, peak);
    }
    return 0;
}
