// Host evidence renderer. PCM and artifacts are explicitly external arguments.
// The short envelope here is an audition aid, not machine DSP or a device test.
#include "../sample.cpp"
#include "../display.cpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <cstring>
using namespace spectral;
int main(int argc, char **argv) {
    if (argc == 1)
        return 0;
    if (argc != 9) {
        std::fprintf(stderr, "pcm frames rate out-prefix seconds hz motion params\n");
        return 2;
    }
    const u32 frames = std::strtoul(argv[2], nullptr, 10), rate = std::strtoul(argv[3], nullptr, 10);
    const double seconds = std::atof(argv[5]), hz = std::atof(argv[6]);
    const int motion = std::atoi(argv[7]);
    std::vector<i16> pcm(frames);
    FILE *file = std::fopen(argv[1], "rb");
    if (!file)
        return 3;
    if (std::fread(pcm.data(), 2, frames, file) != frames)
        return 4;
    std::fclose(file);
    opxy::SampleView source{pcm.data(), frames, rate, 1};
    std::vector<u32> words(analysis_words(source));
    Preparation prep{};
    if (!prepare_begin(prep, source, words.data(), words.size()))
        return 5;
    u32 cursor = 0;
    while (prepare_step(prep, 4096, cursor) == opxy::prepare_running) {
    }
    opxy::SampleAnalysis analysis{};
    if (!prepared(prep, analysis))
        return 6;
    double settings[8];
    char *text = argv[8];
    for (auto &x : settings) {
        x = std::strtod(text, &text);
        if (*text == ',')
            ++text;
    }
    char path[4096];
    std::snprintf(path, sizeof(path), "%s.raw", argv[4]);
    FILE *audio = std::fopen(path, "wb");
    std::snprintf(path, sizeof(path), "%s.frames", argv[4]);
    FILE *pictures = std::fopen(path, "wb");
    std::snprintf(path, sizeof(path), "%s.inputs", argv[4]);
    FILE *inputs = std::fopen(path, "wb");
    Voice voice{};
    initialize(voice, source);
    start(voice);
    DisplayState ds{};
    display_reset(ds);
    Frame drawing{};
    i32 params[8], out[64];
    u32 pitch[64];
    opxy::SampleBlock block{out, params, pitch, opxy::Transport{}, opxy::SampleRegion{}, &analysis, 0, 1, 0, 0};
    const u32 blocks = static_cast<u32>(seconds * 44100 / 64);
    double next_frame = 0;
    for (u32 b = 0; b < blocks; ++b) {
        const double t = b * 64. / 44100;
        for (u32 p = 0; p < 8; ++p)
            params[p] = static_cast<i32>(settings[p] * 2147483647.0);
        // Mode1 = reversed triangle Position LFO; mode2 = continuous Spread;
        // mode3 = reference-like decaying scan retriggered each eighth note.
        const double beat = std::fmod(t, .25) / .25;
        if (motion == 1)
            params[0] = static_cast<i32>((.02 + .7 * std::abs(2 * beat - 1)) * 2147483647.0);
        if (motion == 2)
            params[1] = static_cast<i32>((t / seconds) * 2147483647.0);
        if (motion == 3) {
            params[0] = static_cast<i32>((.015 + .7 * std::pow(beat, .65)) * 2147483647.0);
            if (b && std::fmod(t, .25) < 64. / 44100)
                start(voice);
        }
        for (u32 n = 0; n < 64; ++n)
            pitch[n] = static_cast<u32>(hz / 44100 * 4294967296.0);
        render_sample(voice, block);
        for (u32 n = 0; n < 64; ++n) {
            const double now = (b * 64 + n) / 44100.;
            const double env = std::min(1., now / .003) * std::min(1., std::max(0., (seconds - now) / .18));
            const i32 value = static_cast<i32>(out[n] * env);
            std::fwrite(&value, 4, 1, audio);
        }
        if (t >= next_frame) {
            opxy::draw::Input in{};
            in.elapsed = 17;
            in.track = 0;
            in.note_serial = motion == 3 ? 1 + static_cast<u32>(t * 4) : 1;
            in.held_notes = t < seconds - .18 ? 1 : 0;
            in.note_off_serial = !in.held_notes;
            for (u32 p = 0; p < 8; ++p)
                in.slots[p] = params[p];
            for (u32 p = 0; p < 4; ++p) {
                in.shown[p] = t > seconds * .6 ? p + 4 : p;
                in.parameters[p] = params[in.shown[p]];
            }
            opxy::draw::SampleInput si{};
            si.status = opxy::draw::sample_ready;
            si.serial = 1;
            si.analysis = analysis;
            const char *name = std::strrchr(argv[1], '/');
            name = name ? name + 1 : argv[1];
            opxy::draw::copy(si.name, 32, name);
            display(ds, in, si, drawing);
            if (!opxy::draw::valid(drawing))
                return 7;
            std::fwrite(&drawing, sizeof(drawing), 1, pictures);
            std::fwrite(&in, sizeof(in), 1, inputs);
            next_frame += 1. / 60.06;
        }
    }
    std::fclose(audio);
    std::fclose(pictures);
    std::fclose(inputs);
    return 0;
}
