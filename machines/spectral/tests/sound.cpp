#include "../sample.cpp"
#include "../display.cpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <cstring>
namespace {
void check(bool ok, const char *why) {
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", why);
        std::exit(1);
    }
}
using namespace spectral;
struct Prepared {
    std::vector<u32> words;
    opxy::SampleAnalysis a;
    Prepared(const opxy::SampleView &s, u32 chunk = 4096) : words(analysis_words(s)), a{} {
        Preparation j{};
        check(prepare_begin(j, s, words.data(), words.size()), "prepare_begin");
        u32 cursor = 0, previous = 0, steps = 0;
        while (prepare_step(j, chunk, cursor) == opxy::prepare_running) {
            check(cursor >= previous, "cursor monotonic");
            previous = cursor;
            check(++steps < 100000, "bounded analysis");
        }
        check(prepared(j, a), "prepared");
    }
};
i32 q(double v) { return static_cast<i32>(std::round(v * 2147483647.0)); }
} // namespace
int main() {
    using namespace spectral;
    std::vector<i16> pcm(8192);
    for (u32 n = 0; n < pcm.size(); ++n)
        pcm[n] = static_cast<i16>(14000 * std::sin(2 * 3.141592653589793 * 440 * n / 44100) +
                                  6000 * std::sin(2 * 3.141592653589793 * 1070 * n / 44100));
    const opxy::SampleView s{pcm.data(), static_cast<u32>(pcm.size()), 44100, 1};
    Prepared a(s), chunked(s, 127);
    check(a.words == chunked.words, "analysis independent of worker chunk size");
    Bank bank;
    check(bank_of(&a.a, bank), "bank valid");
    bool found = false;
    for (u32 p = 0; p < kPartials; ++p) {
        const i32 *x = pair(bank, bank.frames / 2, p);
        if (x[1] > 2000 && std::abs(x[0] / 65536.0 - std::log2(440 / 261.6255653)) < .03)
            found = true;
    }
    check(found, "analysis recovers known partial frequency and level");
    opxy::SampleView invalid = s;
    invalid.frames = 0;
    check(!analysis_words(invalid), "empty declined");
    invalid = s;
    invalid.rate = 0;
    check(!analysis_words(invalid), "rate declined");
    Voice v{};
    initialize(v, s);
    start(v);
    i32 out[64], params[8] = {q(.3), q(1. / 3), 0, 0, q(.7), q(.8), q(.9), q(.3)};
    u32 pitch[64];
    for (u32 n = 0; n < 64; ++n)
        pitch[n] = static_cast<u32>(261.6255653 / 44100 * 4294967296.0);
    opxy::SampleBlock block{out, params, pitch, opxy::Transport{}, opxy::SampleRegion{}, nullptr, 0, 1, 0, 0};
    render_sample(v, block);
    for (auto x : out)
        check(!x, "pending is silent");
    block.analysis = &a.a;
    unsigned seed = 1;
    bool sounded = false;
    for (u32 k = 0; k < 600; ++k) {
        if (k % 7 == 0)
            for (auto &p : params) {
                seed = seed * 1664525u + 1013904223u;
                p = static_cast<i32>(seed & 0x7fffffff);
            }
        if (k % 13 == 0)
            for (auto &p : params)
                p = 0x7fffffff;
        for (u32 n = 0; n < 64; ++n)
            pitch[n] = static_cast<u32>((15 + 20000. * ((k * 64 + n) % 20000) / 20000) / 44100 * 4294967296.0);
        render_sample(v, block);
        for (auto x : out) {
            check(x >= -1073741824 && x <= 1073741823, "bounded output extremes");
            sounded |= x != 0;
        }
    }
    check(sounded, "prepared sample is audible");
    block.analysis = nullptr;
    render_sample(v, block);
    for (auto x : out)
        check(!x, "sample removed clears old audio");
    block.analysis = &chunked.a;
    render_sample(v, block);
    check(v.words == chunked.a.words, "sample changed safely");
    // A different file must change the played spectrum, and stereo duplicate
    // channels must analyze identically to mono (the loader owns WAV decoding).
    std::vector<i16> other_pcm(pcm.size()), stereo(pcm.size() * 2);
    for (u32 n = 0; n < pcm.size(); ++n) {
        other_pcm[n] = static_cast<i16>(18000 * std::sin(2 * 3.141592653589793 * 880 * n / 44100));
        stereo[2 * n] = stereo[2 * n + 1] = pcm[n];
    }
    Prepared different({other_pcm.data(), static_cast<u32>(other_pcm.size()), 44100, 1});
    Prepared doubled({stereo.data(), static_cast<u32>(pcm.size()), 44100, 2});
    check(doubled.words == a.words, "stereo average matches duplicated mono");
    check(different.words != a.words, "different sample changes spectrum");
    for (u32 k = 0; k < 256; ++k) {
        for (u32 n = 0; n < 8; ++n)
            params[n] = (k >> n) & 1 ? 0x7fffffff : 0;
        for (auto &p : pitch)
            p = static_cast<u32>(65.406 / 44100 * 4294967296.0);
        block.analysis = k & 1 ? &a.a : &different.a;
        render_sample(v, block);
        for (auto x : out)
            check(x >= -1073741824 && x <= 1073741823, "256 corners and live source swaps bounded");
    }
    // Drawing remains valid with pending/ready/failed states, note/release and
    // every primary/alternate at endpoints. Shared frequency functions are used.
    DisplayState state{};
    Frame frame{};
    opxy::draw::Input input{};
    input.elapsed = 17;
    for (u32 status = 0; status < 4; ++status)
        for (u32 mode = 0; mode < 8; ++mode)
            for (u32 endpoint = 0; endpoint < 3; ++endpoint) {
                for (u32 n = 0; n < 8; ++n)
                    input.slots[n] = endpoint == 0 ? 0 : endpoint == 1 ? q(.5) : 0x7fffffff;
                for (u32 n = 0; n < 4; ++n)
                    input.shown[n] = n;
                input.shown[mode % 4] = mode;
                input.held_notes = endpoint;
                input.note_serial += endpoint;
                input.note_off_serial += !endpoint;
                opxy::draw::SampleInput si{};
                si.status = status;
                si.serial = 9;
                si.analysis = a.a;
                display(state, input, si, frame);
                if (!opxy::draw::valid(frame))
                    std::fprintf(stderr, "bad frame status %u mode %u endpoint %u\n", status, mode, endpoint);
                check(opxy::draw::valid(frame), "display validity");
            }
    // Exact silence must not become a normalized oscillator or upward hiss.
    for (auto &x : pcm)
        x = 0;
    Prepared silence(s);
    block.analysis = &silence.a;
    initialize(v, s);
    start(v);
    for (auto &p : params)
        p = 0x7fffffff;
    for (u32 n = 0; n < 30; ++n) {
        render_sample(v, block);
        for (auto x : out)
            check(x == 0, "silent input remains silent with max OTT");
    }
    for (auto &x : pcm)
        x = 18000;
    Prepared dc(s);
    for (u32 n = kHeader + 1; n < dc.words.size(); n += 2)
        check(dc.words[n] == 0, "DC stripped including padded boundaries");
    spectral_ott::State compressor{};
    spectral_ott::reset(compressor);
    const auto coefficients = spectral_ott::coefficients({q(1), q(1), q(1), q(0)});
    check(spectral_ott::target_gain(128, coefficients) > 32768, "strong upward gain below threshold");
    check(spectral_ott::target_gain(16000, coefficients) < 10000, "strong downward gain above threshold");
    for (u32 n = 0; n < 4000; ++n)
        spectral_ott::process(compressor, n & 1 ? 0x40000000 : -0x40000000, coefficients);
    i32 tail = 1;
    for (u32 n = 0; n < 44100; ++n)
        tail = spectral_ott::process(compressor, 0, coefficients);
    check(tail == 0, "compressor returns to exact silence");
    std::printf("PASS analysis/chunks, peaks, sample lifecycle, extremes, silence, display. Voice %zu; preparation "
                "%zu; analysis %zu bytes\n",
                sizeof(Voice), sizeof(Preparation), a.words.size() * 4);
}
