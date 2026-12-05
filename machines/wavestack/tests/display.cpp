// Screen checks for Wavestack: every frame valid across the controls and the
// alternates, the strip lighting the playing frame, the table drawn in depth
// with the playing slice travelling through it, Warp reshaping the cycle, the
// unison sum only with Unison, the lid only with the filter LFO, the sub's beads
// only with a sub, the playing slice lifting on a note and settling after, and
// the headers.
#include "../display.cpp"
#include "../factory.cpp"
#include "../user.cpp"
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}
opxy::i32 control(double v) { return v >= 1 ? 0x7fffffff : static_cast<opxy::i32>(v * 2147483648.0); }
bool hidden(const wavestack::Frame& frame, opxy::u32 node) {
    return frame.nodes[node].x == opxy::draw::hidden_x * opxy::draw::unit;
}
}

int main() {
    using namespace wavestack;
    static wavestack::Frame frame;
    static DisplayState state;
    opxy::draw::Input input = {};
    input.track = 7;
    input.held_notes = 1;
    for (int i = 0; i < 4; ++i) input.shown[i] = static_cast<opxy::u8>(i);
    display_reset(state);
    double values[8] = {0.03, 0.5, 0, 0, 0, 0.4, 0.5, 0};
    auto show = [&](int frames = 1) {
        for (int f = 0; f < frames; ++f) {
            for (int i = 0; i < 8; ++i) input.slots[i] = control(values[i]);
            for (int i = 0; i < 4; ++i) input.parameters[i] = input.slots[input.shown[i]];
            input.elapsed = 17;
            display(state, input, frame);
        }
    };

    bool all_valid = true, labels_fit = true;
    for (int t = 0; t <= 16; ++t)
        for (double p : {0.0, 0.37, 1.0})
            for (double w : {0.0, 0.5, 1.0})
                for (double u : {0.0, 0.4, 1.0})
                    for (double m : {0.0, 0.5, 0.95}) {
                        const double v[8] = {t / 16.0, p, w, u, m, 1.0, t & 1 ? 0.0 : 1.0, 0.5};
                        std::memcpy(values, v, sizeof v);
                        ++input.note_serial;
                        for (int s = 0; s < 4; ++s) input.shown[s] = static_cast<opxy::u8>(s + (t & 2 ? 4 : 0));
                        show();
                        all_valid = all_valid && opxy::draw::valid(frame);
                        for (int h = 0; h < 4; ++h) labels_fit = labels_fit && std::strlen(frame.header[h]) <= 5;
                    }
    check("every frame is valid", all_valid);
    check("every header fits five characters", labels_fit);

    for (int i = 0; i < 4; ++i) input.shown[i] = static_cast<opxy::u8>(i);
    const double plain[8] = {0.03, 0.0, 0, 0, 0, 0.4, 0.5, 0};
    std::memcpy(values, plain, sizeof plain);
    show(40);  // past the new table's bounce
    const opxy::i32 cursor = frame.nodes[kCursor].x;
    opxy::draw::Point first[64];
    std::memcpy(first, frame.paths[kOutline].points, sizeof first);
    const opxy::u32 key = frame.paths[kOutline].key;
    values[1] = 1.0;
    show();
    check("Position moves the strip's cursor", frame.nodes[kCursor].x > cursor);
    check("Position changes the cycle", std::memcmp(first, frame.paths[kOutline].points, sizeof first) != 0);
    check("new points get a new key", frame.paths[kOutline].key != key);
    const opxy::u32 still = frame.paths[kOutline].key;
    show();
    check("still controls keep the key", frame.paths[kOutline].key == still);
    check("the frame header counts frames from 1", std::strcmp(frame.header[1], "12") == 0);

    values[0] = 0.09;  // PWM, plain, then warped
    show(40);
    std::memcpy(first, frame.paths[kOutline].points, sizeof first);
    values[2] = 0.8;
    show();
    check("Warp reshapes the cycle", std::memcmp(first, frame.paths[kOutline].points, sizeof first) != 0);
    check("Warp's header is its percentage", std::strcmp(frame.header[2], "80%") == 0);
    {
        // Without Unison the slice's way back runs 0.6 px under its way out.
        bool ribbon = true;
        for (int i = 0; i < 32; ++i)
            ribbon = ribbon && frame.paths[kOutline].points[63 - i].x == frame.paths[kOutline].points[i].x &&
                     frame.paths[kOutline].points[63 - i].y - frame.paths[kOutline].points[i].y == 307;
        check("no unison sum without Unison", ribbon);
    }
    check("the table stands in depth", !hidden(frame, kFrontSlices) && !hidden(frame, kMiddleSlices) &&
                                           !hidden(frame, kBackSlices));
    check("the stack runs back and up", frame.nodes[kBackSlices].x > frame.nodes[kFrontSlices].x &&
                                            frame.nodes[kBackSlices].y < frame.nodes[kFrontSlices].y);
    values[3] = 1.0;
    show(30);
    {
        bool apart = false;
        for (int i = 0; i < 32; ++i)
            apart = apart || frame.paths[kOutline].points[63 - i].y - frame.paths[kOutline].points[i].y != 307;
        check("full Unison draws the copies' sum", apart);
    }
    check("its header counts the copies", std::strcmp(frame.header[3], "x4") == 0);

    // The filter LFO: no lid when off, a lid with it on, lowering as the filter closes.
    values[3] = 0;
    show();
    check("no lid with the LFO off", hidden(frame, kLid));
    check("no beads without a sub", hidden(frame, kFirstBead));
    values[4] = 0.95;  // once
    values[5] = 0.0;   // a ten-second sweep
    values[6] = 1.0;   // closing
    ++input.note_serial;
    show();
    const opxy::i32 open_lid = frame.nodes[kLid].y;
    check("a lid with the LFO on", !hidden(frame, kLid) && frame.nodes[kLid].shade == kBlue);
    values[5] = 1.0;   // 25 ms
    ++input.note_serial;
    show(20);
    check("the lid lowers as the filter closes", frame.nodes[kLid].y > open_lid);

    // Subs: beads on the floor, blue when they follow the LFO.
    values[4] = 1.0 / 6;  // sub
    show();
    check("a sub strings its beads", !hidden(frame, kFirstBead) && frame.nodes[kFirstBead].shade == kSub);
    values[4] = 0.8;  // env
    show();
    check("a following sub is blue while filtering", frame.nodes[kFirstBead].shade == kBlueDot);

    // Position: the playing slice travels from the front of the stack to its back.
    values[1] = 0;
    show();
    const opxy::i32 front_x = frame.nodes[kOutline].x, front_y = frame.nodes[kOutline].y;
    values[1] = 1;
    show();
    check("Position carries the slice back through the stack",
          frame.nodes[kOutline].x > front_x && frame.nodes[kOutline].y < front_y);
    values[1] = 0.5;

    // Notes: the playing slice lifts while a note is held and sink after it.
    values[4] = 0;
    input.held_notes = 0;
    show(60);
    check("an idle slice rests in the stack", state.fill == 0);
    input.held_notes = 1;
    ++input.note_serial;
    show(30);
    check("a held note lifts the slice", state.fill > 3500);
    input.held_notes = 0;
    ++input.note_off_serial;
    show(60);
    check("a release settles it", state.fill == 0);

    // Alternate headers.
    for (int i = 0; i < 4; ++i) input.shown[i] = static_cast<opxy::u8>(i + 4);
    values[4] = 0.5;
    values[5] = 0.0;
    values[6] = 0.0;
    values[7] = 0.25;
    show();
    check("the LFO header names the choice", std::strcmp(frame.header[0], "loop") == 0);
    check("the slowest rate reads .05hz", std::strcmp(frame.header[1], ".05hz") == 0);
    check("full left Depth reads -100 (no %: it overran the slot)", std::strcmp(frame.header[2], "-100") == 0);
    check("Start reads 25%", std::strcmp(frame.header[3], "25%") == 0);
    values[5] = 0.75;
    values[6] = 0.5;
    show();
    check("rate at 75% reads 4.5hz", std::strcmp(frame.header[1], "4.5hz") == 0);
    check("centre Depth reads 0", std::strcmp(frame.header[2], "0") == 0);
    values[5] = 1.0;
    show();
    check("the fastest rate reads 20hz", std::strcmp(frame.header[1], "20hz") == 0);
    show(30);
    check("the lane shows its playhead", !hidden(frame, kPlayhead) && hidden(frame, kCursor));

    // Reduced motion: still controls, a still picture.
    input.reduced_motion = 1;
    values[3] = 1.0;
    show();
    show();
    const opxy::u32 frozen = frame.paths[kOutline].key, stack = frame.paths[kBackSlices].key;
    show(10);
    check("reduced motion holds the unison sum", frame.paths[kOutline].key == frozen);
    check("reduced motion holds the stack", frame.paths[kBackSlices].key == stack);

    if (failures) std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
