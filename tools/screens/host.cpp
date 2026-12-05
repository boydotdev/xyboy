// Host build of one machine for tools/screens: its own engine.cpp and display.cpp, compiled
// with clang (-DMACHINE_NS=<id>). Two modes, both driven by files that screens.py writes:
//
//   host display STREAM FRAMES   STREAM: records {u32 op, Input (80 bytes)}; op 0 = reset
//                                (display_reset + path keys 0, as the SDK binding does),
//                                op 1 = one display() call. FRAMES: u32 sizeof(Frame), then
//                                per call the Frame bytes and a u32 opxy::draw::valid().
//   host audio JOBS PCM          JOBS: u32 count, then per job {u32 blocks, u32 restart_every,
//                                u32 increment, i32 params[8]}; one voice, initialize + start,
//                                render `blocks` 64-frame blocks (start again every
//                                restart_every blocks when nonzero). PCM: the i32 output.
//   host sizes                   prints sizeof(Frame) sizeof(Voice) sizeof(DisplayState)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "engine.cpp"
#include "display.cpp"

namespace M = MACHINE_NS;

static bool read_all(const char* path, std::vector<unsigned char>& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
    std::fclose(f);
    return true;
}

int main(int argc, char** argv) {
    if (argc >= 2 && !std::strcmp(argv[1], "sizes")) {
        std::printf("%zu %zu %zu\n", sizeof(M::Frame), sizeof(M::Voice), sizeof(M::DisplayState));
        return 0;
    }
    if (argc == 4 && !std::strcmp(argv[1], "display")) {
        std::vector<unsigned char> in;
        if (!read_all(argv[2], in)) { std::perror(argv[2]); return 1; }
        static M::DisplayState state;
        static M::Frame frame;
        std::memset(&state, 0, sizeof state);
        std::memset(&frame, 0, sizeof frame);
        FILE* out = std::fopen(argv[3], "wb");
        if (!out) { std::perror(argv[3]); return 1; }
        const opxy::u32 size = sizeof frame;
        std::fwrite(&size, 4, 1, out);
        const size_t record = 4 + sizeof(opxy::draw::Input);
        for (size_t at = 0; at + record <= in.size(); at += record) {
            opxy::u32 op;
            opxy::draw::Input input;
            std::memcpy(&op, &in[at], 4);
            std::memcpy(&input, &in[at + 4], sizeof input);
            if (op == 0) {
                M::display_reset(state);
                for (opxy::u32 i = 0; i < M::Frame::path_count; ++i) frame.paths[i].key = 0;
                continue;
            }
            M::display(state, input, frame);
            const opxy::u32 valid = opxy::draw::valid(frame);
            std::fwrite(&frame, sizeof frame, 1, out);
            std::fwrite(&valid, 4, 1, out);
        }
        std::fclose(out);
        return 0;
    }
    if (argc == 4 && !std::strcmp(argv[1], "audio")) {
        std::vector<unsigned char> in;
        if (!read_all(argv[2], in) || in.size() < 4) { std::perror(argv[2]); return 1; }
        FILE* out = std::fopen(argv[3], "wb");
        if (!out) { std::perror(argv[3]); return 1; }
        opxy::u32 count;
        std::memcpy(&count, &in[0], 4);
        size_t at = 4;
        static M::Voice voice;
        static M::Shared shared;
        for (opxy::u32 j = 0; j < count && at + 44 <= in.size(); ++j, at += 44) {
            opxy::u32 head[3];
            opxy::i32 params[8];
            std::memcpy(head, &in[at], 12);
            std::memcpy(params, &in[at + 12], 32);
            std::memset(&voice, 0, sizeof voice);
            std::memset(&shared, 0, sizeof shared);
            M::initialize(voice, shared, 1);
            M::start(voice, shared, 1);
            opxy::u32 pitch[opxy::block_frames];
            for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = head[2];
            opxy::i32 block[opxy::block_frames];
            for (opxy::u32 b = 0; b < head[0]; ++b) {
                if (head[1] && b && b % head[1] == 0) M::start(voice, shared, 1);
                M::render(voice, shared, 1, block, params, pitch);
                std::fwrite(block, 4, opxy::block_frames, out);
            }
        }
        std::fclose(out);
        return 0;
    }
    std::fprintf(stderr, "usage: host sizes | display STREAM FRAMES | audio JOBS PCM\n");
    return 2;
}
