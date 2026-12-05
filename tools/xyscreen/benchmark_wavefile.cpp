// Feed tools/screens timelines to Wavefile's real sample-display callback, with
// the factory Shapes table as an already-prepared file. Host benchmark only.
#include <cstdio>
#include <cstring>
#include <vector>
#include "display.cpp"
#include "../wavestack/factory.cpp"

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    FILE* in = std::fopen(argv[1], "rb");
    FILE* out = std::fopen(argv[2], "wb");
    if (!in || !out) return 1;
    const auto source = wavestack::bank_records(wavestack::factory_bank)[0];
    const unsigned words = 2 + 8 + source.frames * ((2u << source.bits) - 8u) / 2;
    std::vector<opxy::u32> bank(words);
    bank[0] = wavestack::kMagic; bank[1] = 0x10001;
    auto& record = *reinterpret_cast<wavestack::TableRecord*>(bank.data() + 2);
    record = source; record.offset = 40;
    std::memcpy(bank.data() + 10, reinterpret_cast<const char*>(wavestack::factory_bank) + source.offset,
                (words - 10) * 4);
    opxy::draw::SampleInput sample = {};
    sample.status = opxy::draw::sample_ready; sample.serial = 1;
    sample.analysis.words = bank.data(); sample.analysis.word_count = words;
    std::strcpy(sample.name, "Shapes");
    wavefile::DisplayState state = {};
    wavefile::Frame frame = {};
    const opxy::u32 size = sizeof frame;
    std::fwrite(&size, 4, 1, out);
    opxy::u32 op;
    opxy::draw::Input input;
    while (std::fread(&op, 4, 1, in) && std::fread(&input, sizeof input, 1, in)) {
        if (!op) {
            wavefile::display_reset(state);
            for (unsigned i = 0; i < wavefile::Frame::path_count; ++i) frame.paths[i].key = 0;
        } else {
            wavefile::display(state, input, sample, frame);
            const opxy::u32 valid = opxy::draw::valid(frame);
            std::fwrite(&frame, sizeof frame, 1, out); std::fwrite(&valid, 4, 1, out);
        }
    }
    std::fclose(in); std::fclose(out);
}
