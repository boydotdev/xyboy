// Prints Wavestack's display frame as JSON, for tools/wavestack/screen.py.
//   frame <table> <position> <warp> <unison> [frames of 1/60 s]   (controls 0..1)
#include "display.cpp"
#include "factory.cpp"
#include USER_BANK
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    using namespace wavestack;
    static wavestack::Frame frame;
    static DisplayState state;
    opxy::draw::Input input = {};
    for (int i = 0; i < 4 && i + 1 < argc; ++i) {
        const double v = std::atof(argv[i + 1]);
        input.slots[i] = input.parameters[i] = static_cast<opxy::i32>(v >= 1 ? 2147483647.0 : v * 2147483648.0);
        input.shown[i] = static_cast<opxy::u8>(i);
    }
    const int ticks = argc > 5 ? std::atoi(argv[5]) : 1;
    input.track = 1;
    input.held_notes = 1;
    display_reset(state);
    for (int t = 0; t < ticks; ++t) {
        input.elapsed = t ? 17 : 0;
        display(state, input, frame);
    }
    if (!opxy::draw::valid(frame)) { std::puts("{\"valid\": false}"); return 1; }
    std::printf("{\"valid\": true, \"paths\": [");
    for (unsigned p = 0; p < wavestack::Frame::path_count; ++p) {
        std::printf("%s[", p ? "," : "");
        for (unsigned i = 0; i < wavestack::Frame::point_count; ++i)
            std::printf("%s[%d,%d]", i ? "," : "", frame.paths[p].points[i].x, frame.paths[p].points[i].y);
        std::printf("]");
    }
    std::printf("], \"nodes\": [");
    for (unsigned n = 0; n < wavestack::Frame::node_count; ++n) {
        const opxy::draw::Node& node = frame.nodes[n];
        std::printf("%s[%d,%d,%d,%d,%d,%u,%u]", n ? "," : "", node.x, node.y, node.scale, node.cos, node.sin,
                    node.shade, static_cast<unsigned>(node.paint));
    }
    std::printf("], \"texts\": [");
    for (unsigned t = 0; t < wavestack::Frame::text_count; ++t)
        std::printf("%s[%d,%d,%d,\"%s\"]", t ? "," : "", frame.texts[t].x, frame.texts[t].y, frame.texts[t].scale,
                    frame.texts[t].chars);
    std::printf("], \"header\": [");
    for (unsigned h = 0; h < 4; ++h) std::printf("%s\"%s\"", h ? "," : "", frame.header[h]);
    std::printf("]}\n");
    return 0;
}
