// Sound checks for Reese, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine .
#include "../engine.cpp"
#include "../display.cpp"
#include <cmath>
#include <cstdio>
#include <initializer_list>

// The voice is stereo since #2757 (Haas): render a block and keep the left
// channel, which with Haas centred is the mono voice (and equals the right).
static void mono_render(reese::Voice& v, reese::Shared& s, opxy::u32 owner, opxy::i32* out, const opxy::i32* p, const opxy::u32* pitch) {
    opxy::i32 pair[2 * opxy::block_frames];
    reese::render(v, s, owner, pair, p, pitch);
    for (unsigned i = 0; i < opxy::block_frames; ++i) out[i] = pair[2 * i];
}


namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

const unsigned kBlocks = 1380;  // two seconds
const unsigned kFrames = kBlocks * opxy::block_frames;
const opxy::i32 kHalf = 0x40000000, kFull = 0x7fffffff;

opxy::u32 increment(double hz) { return static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0); }

// Renders one note for two seconds from a fresh voice.
void play(double hz, const opxy::i32* parameters, opxy::i32* out, opxy::u32 owner = 1) {
    static reese::Voice voice;
    reese::Shared shared;
    reese::initialize(voice, shared, owner);
    reese::start(voice, shared, owner);
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = increment(hz);
    for (unsigned b = 0; b < kBlocks; ++b)
        mono_render(voice, shared, owner, out + b * opxy::block_frames, parameters, pitch);
}

bool bounded(const opxy::i32* out) {
    for (unsigned i = 0; i < kFrames; ++i)
        if (out[i] < -1073741824 || out[i] > 1073741824) return false;
    return true;
}
double rms(const opxy::i32* out, unsigned from, unsigned count) {
    double sum = 0;
    for (unsigned i = from; i < from + count; ++i) sum += static_cast<double>(out[i]) * out[i];
    return std::sqrt(sum / count);
}
// Energy at hz over half a second from `from`.
double tone(const opxy::i32* out, unsigned from, double hz) {
    double re = 0, im = 0;
    for (unsigned i = 0; i < 22050; ++i) {
        const double phase = 6.283185307179586 * hz * i / 44100.0;
        re += out[from + i] * std::cos(phase);
        im += out[from + i] * std::sin(phase);
    }
    return std::sqrt(re * re + im * im) / 22050;
}
double clipped(const opxy::i32* out) {
    unsigned n = 0;
    for (unsigned i = 0; i < kFrames; ++i) n += out[i] == 1073741824 || out[i] == -1073741824;
    return static_cast<double>(n) / kFrames;
}
// The rate, between 1 and 8 Hz, at which the loudness throbs: the strongest
// component of the 5 ms loudness envelope.
double throb(const opxy::i32* out) {
    static double envelope[kFrames / 220];
    const unsigned n = kFrames / 220;
    for (unsigned k = 0; k < n; ++k) envelope[k] = rms(out, k * 220, 220);
    double mean = 0;
    for (unsigned k = 0; k < n; ++k) mean += envelope[k] / n;
    double best = 0, found = 0;
    for (double hz = 1.0; hz <= 8.0; hz += 0.01) {
        double re = 0, im = 0;
        for (unsigned k = 0; k < n; ++k) {
            const double phase = 6.283185307179586 * hz * k * 220 / 44100.0;
            re += (envelope[k] - mean) * std::cos(phase);
            im += (envelope[k] - mean) * std::sin(phase);
        }
        const double e = re * re + im * im;
        if (e > best) { best = e; found = hz; }
    }
    return found;
}
}

int main() {
    {   // Haas (#2757), slot 6: centred, left == right; 25 % puts the left channel
        // 30 samples (0.68 ms) behind the right, 75 % the right behind the left.
        for (double at : {0.0, 0.25, 0.75}) {
            reese::Voice v = {}; reese::Shared s; reese::initialize(v, s, 1); reese::start(v, s, 1);
            const double H = at, knobs[8] = {0.68, 0, 0.5, 0.35, 0.15, 0, H, 0};
            opxy::i32 p[8]; for (int j = 0; j < 8; ++j) p[j] = static_cast<opxy::i32>(knobs[j] * 2147483647.0);
            opxy::u32 pitch[opxy::block_frames]; for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = increment(110);
            static opxy::i32 L[40 * 64], R[40 * 64]; opxy::i32 pair[128]; bool same = true;
            for (unsigned b = 0; b < 40; ++b) {
                reese::render(v, s, 1, pair, p, pitch);
                for (unsigned i = 0; i < 64; ++i) { L[b * 64 + i] = pair[2 * i]; R[b * 64 + i] = pair[2 * i + 1]; same = same && pair[2 * i] == pair[2 * i + 1]; }
            }
            int best = 0; double top = -1e300;  // L[n] ~ R[n - lag]
            for (int lag = -40; lag <= 40; ++lag) { double c = 0; for (int n = 640; n < 2500; ++n) c += double(L[n]) * R[n - lag]; if (c > top) { top = c; best = lag; } }
            if (at == 0) check("Haas centred: left == right", same);
            else check(at < 0.5 ? "Haas 25 %: left 30 samples late" : "Haas 75 %: right 30 samples late", best == (at < 0.5 ? 30 : -30));
        }
    }
    static opxy::i32 out[kFrames], again[kFrames];
    // Beat, Stack, Sub, Grit, Drift.
    // The pair alone, with the slowest beat, is in tune and loud.
    for (double hz : {41.2, 110.0, 440.0}) {
        const opxy::i32 plain[8] = {0, 0, 0, 0, 0};
        play(hz, plain, out);
        check("in tune", tone(out, 44100, hz) > 4 * tone(out, 44100, hz * 1.12));
        check("heard", rms(out, 44100, 22050) > 0.2 * 1073741824);
    }
    // Audio-envelope evidence: half/double the reference beat per octave.
    for (double hz : {32.7031956626, 65.4063913251, 130.8127826503}) {
        const opxy::i32 locked[8] = {static_cast<opxy::i32>(0.75 * kFull), 0, 0, 0, 0};
        play(hz, locked, out);
        const double rate = throb(out);
        const double expected = 3.63 * hz / 65.4063913251;
        std::printf("envelope %.6f Hz: %.3f Hz (expected %.3f)\n", hz, rate, expected);
        check("audio beat tracks pitch", std::abs(rate - expected) < 0.22);
    }
    // Phase integration checks exercise render itself, every active saw,
    // intra-block glide/bend, octave scaling, saturation, arps and eight voices.
    // The oracle uses 64-bit rational arithmetic ONLY in this host test.
    for (opxy::i32 beat : {0, kHalf / 2, kHalf, kHalf + kHalf / 2, kFull})
        for (opxy::i32 stack : {0, kHalf, kFull})
            for (opxy::i32 drift : {0, kFull}) {
                reese::Voice voices[8]{}; reese::Shared shared{};
                const opxy::i32 p[8] = {beat, stack, 0, 0, drift};
                for (unsigned v = 0; v < 8; ++v) reese::initialize(voices[v], shared, v + 1);
                for (unsigned block = 0; block < 12; ++block)
                    for (unsigned v = 0; v < 8; ++v) {
                        auto& voice = voices[v];
                        if (block == 0 || block >= 8) reese::start(voice, shared, v + 1); // rapid arp
                        opxy::u32 before[6], pitch[64]; opxy::i32 samples[64];
                        for (unsigned j = 0; j < 6; ++j) before[j] = voice.phase[j];
                        for (unsigned i = 0; i < 64; ++i) {
                            const opxy::u32 base = reese::kReferencePitch;
                            // low/reference/high held, then continuous intra-block movement,
                            // then extreme low/high input, including unsigned-invalid pitch.
                            pitch[i] = block < 3 ? base >> (2 - block) : block < 6 ? base << (block - 3)
                                : block == 6 ? base / 2 + (base * (i + v * 64)) / 64
                                : block == 7 ? (i < 32 ? 0u : 0xffffffffu)
                                : increment(32.7 * std::pow(2.0, (v + block) / 12.0));
                        }
                        mono_render(voice, shared, v + 1, samples, p, pitch);
                        unsigned long long half = reese::drifted(reese::along(reese::kHalfBeat, reese::position(beat)), voice.wander, reese::position(drift));
                        if (half > reese::kReferencePitch / 10) half = reese::kReferencePitch / 10;
                        const unsigned long long ratio = (half << 31) / reese::kReferencePitch;
                        for (unsigned saw = 0; saw < 6; ++saw) {
                            const auto at = reese::position(stack);
                            if ((saw == 2 && !reese::along(reese::kCentre, at)) ||
                                ((saw == 3 || saw == 4) && !reese::along(reese::kOuter, at)) ||
                                (saw == 5 && !reese::along(reese::kOctave, at))) continue;
                            opxy::u32 total = 0;
                            for (unsigned i = 0; i < 64; ++i) {
                                const auto base = reese::safe_pitch(pitch[i]);
                                const opxy::u32 h = (base * ratio) >> 31;
                                const opxy::u32 expected = saw == 0 ? base + h : saw == 1 ? base - h
                                    : saw == 3 ? base + 3*h : saw == 4 ? base - 3*h
                                    : saw == 5 ? base/2 - h/2 : base;
                                check("every saw safe", expected >= 4096 && expected < 0x80000000u);
                                total += expected;
                            }
                            check("render integrates tracked pitch for every saw", voice.phase[saw] - before[saw] == total);
                        }
                        for (auto sample : samples) check("chord/glide/arp bounded", sample >= -1073741824 && sample <= 1073741824);
                    }
            }
    for (unsigned b = 0; b <= 16; ++b) {
        const auto ratio = reese::beat_ratio(reese::kHalfBeat[b], 0, 0);
        const auto low = reese::tracked_half(reese::kReferencePitch / 2, ratio);
        const auto ref = reese::tracked_half(reese::kReferencePitch, ratio);
        const auto high = reese::tracked_half(reese::kReferencePitch * 2, ratio);
        check("octave half/double within integer rounding", ref >= 2*low && ref <= 2*low+2 && high >= 2*ref && high <= 2*ref+1);
        check("reference sound preserved within one phase unit", reese::kHalfBeat[b] - ref <= 1);
    }
    // Every corner of the five knobs stays within the declared peak, rarely
    // reaches the clamp and never falls silent.
    for (opxy::i32 beat : {0, kHalf, kFull})
        for (opxy::i32 stack : {0, kHalf, kFull})
            for (opxy::i32 sub : {0, kHalf, kFull})
                for (opxy::i32 grit : {0, kHalf, kFull})
                    for (opxy::i32 drift : {0, kFull})
                        for (double hz : {30.0, 220.0, 2000.0}) {
                            const opxy::i32 p[8] = {beat, stack, sub, grit, drift};
                            play(hz, p, out);
                            check("within the declared peak", bounded(out));
                            check("rarely clamped", clipped(out) < 0.002);
                            check("never silent", rms(out, 44100, 22050) > 0.05 * 1073741824);
                        }
    // Every note starts the same: two voices (with different drift seeds) at
    // the same note match exactly while Drift is off.
    {
        const opxy::i32 p[8] = {kHalf, kHalf, kHalf, kHalf, 0};
        play(110.0, p, out, 1);
        play(110.0, p, again, 5);
        bool same = true;
        for (unsigned i = 0; i < kFrames; ++i) same = same && out[i] == again[i];
        check("every note starts at the same point of its beat", same);
        check("a note starts without a click", out[0] > -0.1 * 1073741824 && out[0] < 0.1 * 1073741824);
    }
    // Sub adds the octave down; the stack alone barely has it.
    {
        const opxy::i32 none[8] = {kHalf, 0, 0, 0, 0}, full[8] = {kHalf, 0, kFull, 0, 0};
        play(110.0, none, out);
        const double without = tone(out, 44100, 55.0);
        play(110.0, full, out);
        check("Sub adds the octave down", tone(out, 44100, 55.0) > 10 * without + 1e6);
    }
    // Stack: full adds the octave-down saw and the outer pair.
    {
        const opxy::i32 two[8] = {kHalf, 0, 0, 0, 0}, five[8] = {kHalf, kFull, 0, 0, 0};
        play(220.0, two, out);
        const double low = tone(out, 44100, 110.0 - 0.55 * 220.0 / 65.4063913251);  // the octave saw sits a quarter beat flat
        play(220.0, five, out);
        check("Stack adds the octave-down saw", tone(out, 44100, 110.0 - 0.55 * 220.0 / 65.4063913251) > 10 * low + 1e6);
    }
    // Drift wanders the beat: the same note differs with it on.
    {
        const opxy::i32 off[8] = {kHalf, 0, 0, 0, 0}, on[8] = {kHalf, 0, 0, 0, kFull};
        play(110.0, off, out);
        play(110.0, on, again);
        bool differ = false;
        for (unsigned i = 0; i < kFrames; ++i) differ = differ || out[i] != again[i];
        check("Drift wanders the beat", differ);
    }
    // Drift never overflows: at the top of Beat the widest walk doubles the
    // beat or stops it, exactly half * factor / 4096.
    for (opxy::i32 wander : {-32768, -1, 0, 1, 16384, 32767}) {
        const opxy::u32 half = reese::kHalfBeat[16];
        const opxy::u32 factor = static_cast<opxy::u32>(4096 + (wander * 65535 >> 19));
        const unsigned long long exact = static_cast<unsigned long long>(half) * factor >> 12;
        check("drift product exact", reese::drifted(half, wander, 65535) == exact);
    }
    // Stack has no plateau: every step of its table moves a level.
    for (unsigned i = 0; i < 16; ++i)
        check("stack moves", reese::kCentre[i] != reese::kCentre[i + 1] || reese::kOuter[i] != reese::kOuter[i + 1]);
    // Display follows the audio calculation at each held gate, including octaves.
    for (unsigned midi : {24u,36u,48u}) for (opxy::i32 drift : {0, kFull}) {
        reese::DisplayState state{}; reese::Frame frame{};
        opxy::draw::Input input{};
        reese::display_reset(state);
        input.elapsed = 17; input.track = 1; input.held_notes = 1; input.highest_note = midi;
        for (unsigned i = 0; i < 4; ++i) input.shown[i] = i;
        input.slots[0] = input.parameters[0] = kFull;
        input.slots[4] = drift;
        reese::Voice oracle{}; reese::Shared shared{};
        reese::initialize(oracle, shared, 0); // display's documented random seed
        opxy::u32 pitch[64]; opxy::i32 samples[64], p[8] = {kFull, 0, 0, 0, drift};
        for (auto& value : pitch) value = midi == 24 ? reese::kReferencePitch / 2 : midi == 48 ? reese::kReferencePitch * 2 : reese::kReferencePitch;
        unsigned long long microseconds = 0, blocks = 0;
        for (unsigned f = 0; f < 120; ++f) {
            reese::display(state, input, frame);
            microseconds += (17 * 15625) >> 4;
            while (blocks < microseconds / 1451) {
                mono_render(oracle, shared, 0, samples, p, pitch); ++blocks;
            }
            check("reference display slip matches audio phase difference", state.beat ==
                oracle.phase[0] - oracle.phase[1] - 2 * reese::kSpread);
            check("reference header marked hz", frame.header[0][2] == 'h' && frame.header[0][3] == 'z');
            check("display frame valid", opxy::draw::valid(frame));
        }
    }
    {
        reese::DisplayState state{}; reese::Frame frame{}; opxy::draw::Input input{};
        reese::display_reset(state); input.elapsed=17; input.track=0;
        input.held_notes=2; input.highest_note=48;
        reese::display(state,input,frame);
        check("highest chord note drives the string", state.pitch == reese::kReferencePitch*2);
        input.held_notes=1; input.highest_note=24; reese::display(state,input,frame);
        check("partial release follows lower gate", state.pitch == reese::kReferencePitch/2);
        input.held_notes=0; input.highest_note=opxy::draw::notes_unavailable; reese::display(state,input,frame);
        check("release retains pitch", state.pitch == reese::kReferencePitch/2);
        input.track=1; reese::display(state,input,frame);
        check("track switch clears pitch", state.pitch == reese::kReferencePitch);
        input.held_notes=1; input.highest_note=127; input.reduced_motion=1; reese::display(state,input,frame);
        check("reduced motion holds phase", state.beat==0);
        check("highest MIDI drawing valid",opxy::draw::valid(frame));
    }
    // The picture: Stack reveals the ribbons; every knob shows; the dirt parts only with their knobs.
    {
        auto hidden = [](const reese::Frame& f, opxy::u32 n) { return f.nodes[n].x == opxy::draw::hidden_x * opxy::draw::unit; };
        reese::DisplayState state{}; reese::Frame frame{}; opxy::draw::Input input{};
        reese::display_reset(state);
        input.elapsed = 17; input.track = 2; input.held_notes = 1; input.highest_note = 36;
        for (unsigned i = 0; i < 4; ++i) input.shown[i] = i;
        auto run = [&](const double (&v)[8], int frames) {
            for (unsigned i = 0; i < 8; ++i) input.slots[i] = static_cast<opxy::i32>(v[i] * 2147483647.0);
            for (unsigned i = 0; i < 4; ++i) input.parameters[i] = input.slots[i];
            bool valid = true;
            for (int f = 0; f < frames; ++f) { reese::display(state, input, frame); valid = valid && opxy::draw::valid(frame); }
            return valid;
        };
        check("plain frames valid", run({0.68, 0, 0, 0.35, 0.15, 0, 0, 0}, 40));
        check("the pair always shows", !hidden(frame, reese::kPair) && !hidden(frame, reese::kSum));
        check("Stack 0: no centre lane", hidden(frame, reese::kCentreLoop));
        check("Stack 0: no outer lane", hidden(frame, reese::kOuterLoop));
        check("no sub without Sub", hidden(frame, reese::kSub));
        check("no clamps (Squash gave its slot to Haas, #2757)", hidden(frame, reese::kClamps));
        check("the sum at 2 px without Drive", frame.nodes[reese::kSum].shade == 7);
        {
            bool even = true;  // no Noise: the sum's hollow is the same everywhere
            for (unsigned j = 0; j < 32; ++j) even = even && frame.paths[reese::kSum].points[63 - j].y - frame.paths[reese::kSum].points[j].y == 1536 + 256;
            check("no static without Noise", even);
        }
        // The centre fades in over the first half, both in shade and in height.
        run({0.68, 0.125, 0, 0, 0, 0, 0, 0}, 2);
        const opxy::u32 faint = frame.nodes[reese::kCentreLoop].shade;
        auto height = [&](opxy::u32 path) {
            opxy::i32 lo = 0, hi = 0;
            for (unsigned j = 0; j < 32; ++j) {
                const opxy::i32 y = frame.paths[path].points[j].y;
                lo = y < lo ? y : lo; hi = y > hi ? y : hi;
            }
            return hi - lo;
        };
        const opxy::i32 small = height(reese::kCentreLoop);
        check("Stack 1/8: the centre comes in", !hidden(frame, reese::kCentreLoop) && hidden(frame, reese::kOuterLoop));
        run({0.68, 0.5, 0, 0, 0, 0, 0, 0}, 2);
        check("Stack 1/2: the centre at full shade", frame.nodes[reese::kCentreLoop].shade > faint);
        check("Stack 1/2: the centre grows", height(reese::kCentreLoop) > small);
        bool closed = true;  // no octave saw yet: the centre lane is one saw
        for (unsigned j = 0; j < 32; ++j) closed = closed && frame.paths[reese::kCentreLoop].points[63 - j].y == frame.paths[reese::kCentreLoop].points[j].y + 256;
        check("Stack 1/2: no octave saw yet", closed && hidden(frame, reese::kOuterLoop));
        run({0.68, 0.75, 0, 0, 0, 0, 0, 0}, 2);
        bool octave = false;
        for (unsigned j = 0; j < 32; ++j) octave = octave || frame.paths[reese::kCentreLoop].points[63 - j].y != frame.paths[reese::kCentreLoop].points[j].y + 256;
        check("Stack 3/4: the octave saw and the outer pair come in", octave && !hidden(frame, reese::kOuterLoop));
        // Interference: when the voice's pair line up the pair's edges meet and the
        // sum is at its tallest; half a beat later they are apart and it shrinks.
        auto at_slip = [&](opxy::u32 slip) {
            run({0.68, 0, 0, 0, 0, 0, 0, 0}, 1);
            input.elapsed = 0;
            state.beat = slip; state.snap = state.snap_speed = 0;
            run({0.68, 0, 0, 0, 0, 0, 0, 0}, 1);
            input.elapsed = 17;
        };
        at_slip(0u - 2u * reese::kSpread);
        bool met = true;
        for (unsigned j = 0; j < 32; ++j) met = met && frame.paths[reese::kPair].points[63 - j].y == frame.paths[reese::kPair].points[j].y + 256;
        const opxy::i32 together = height(reese::kSum);
        at_slip(0x80000000u - 2u * reese::kSpread);
        bool apart = false;
        for (unsigned j = 0; j < 32; ++j) {
            const opxy::i32 d = frame.paths[reese::kPair].points[63 - j].y - frame.paths[reese::kPair].points[j].y - 256;
            apart = apart || d > 8 * 1024 || d < -8 * 1024;
        }
        check("the pair's ribbons meet when the saws line up", met);
        check("half a beat later they are apart", apart);
        check("the sum swells where the pair line up", together > height(reese::kSum) * 3 / 2);
        check("dirt frames valid", run({0.68, 0.6, 1, 1, 1, 1, 1, 1}, 40));
        check("Sub draws its dots", !hidden(frame, reese::kSub + 5));
        check("no clamps even with slot 6 (Haas) up", hidden(frame, reese::kClamps) && hidden(frame, reese::kClamps + 1));
        // The dirt stage draws on the sum and nowhere else: from the same moment,
        // Drive and Noise leave the source ribbons and the sub exactly as they were.
        {
            const reese::DisplayState before = state;
            run({0.68, 0.75, 0.5, 0.35, 0.15, 0, 0, 0}, 1);
            const reese::Frame clean = frame;
            auto same_path = [&](opxy::u32 p) {
                bool same = true;
                for (unsigned i = 0; i < 64; ++i) same = same && frame.paths[p].points[i].y == clean.paths[p].points[i].y;
                return same;
            };
            state = before;
            run({0.68, 0.75, 0.5, 0.35, 0.15, 0, 0, 1}, 1);
            check("Drive weighs the sum down (6 or 7 px while a note sounds)", frame.nodes[reese::kSum].shade >= 11);
            bool shaken = false;  // the string's bends, not a shift: it stays pinned at the ends
            for (unsigned j = 1; j < 31; ++j) shaken = shaken || frame.paths[reese::kSum].points[j].y != clean.paths[reese::kSum].points[j].y;
            check("Drive shakes the sum", shaken && frame.paths[reese::kSum].points[0].y == clean.paths[reese::kSum].points[0].y);
            check("Drive leaves the sources clean", same_path(reese::kPair) && same_path(reese::kCentreLoop) && same_path(reese::kOuterLoop));
            state = before;
            run({0.68, 0.75, 0.5, 0.35, 0.15, 1, 0, 0}, 1);
            int up = 0, down = 0, back = 0;  // static on both edges, either way
            for (unsigned j = 0; j < 32; ++j) {
                const opxy::i32 d = frame.paths[reese::kSum].points[j].y - clean.paths[reese::kSum].points[j].y;
                up += d < -512; down += d > 512;
                back += frame.paths[reese::kSum].points[63 - j].y != clean.paths[reese::kSum].points[63 - j].y;
            }
            check("Noise fizzes both of the sum's edges", up > 2 && down > 2 && back > 16);
            check("ends stay closed", frame.paths[reese::kSum].points[0].y == clean.paths[reese::kSum].points[0].y);
            check("Noise leaves the sources clean", same_path(reese::kPair) && same_path(reese::kCentreLoop) && same_path(reese::kOuterLoop));
            bool dots = true;
            for (unsigned k = 0; k < 32; ++k) dots = dots && frame.nodes[reese::kSub + k].y == clean.nodes[reese::kSub + k].y;
            check("Noise leaves the sub still", dots);
            // Fresh static about 32 times a second: within two device frames.
            const reese::Frame first = frame;
            run({0.68, 0.75, 0.5, 0.35, 0.15, 1, 0, 0}, 2);
            bool fresh = false;
            for (unsigned i = 1; i < 31; ++i) fresh = fresh || frame.paths[reese::kSum].points[i].y - frame.paths[reese::kSum].points[i + 1].y != first.paths[reese::kSum].points[i].y - first.paths[reese::kSum].points[i + 1].y;
            check("the static is fresh within two frames", fresh);
        }
        check("every corner valid", run({1, 1, 1, 1, 1, 1, 1, 1}, 40) && run({0, 0, 0, 0, 0, 0, 0, 0}, 40));
        // Releasing every note eases the ribbons down; they wait smaller at rest.
        // Compared at the same point of the beat (the sum swells and shrinks with it).
        auto settled = [&]() {
            input.elapsed = 0;
            state.beat = 0u - 2u * reese::kSpread; state.snap = state.snap_speed = 0;
            run({0.68, 0, 0, 0, 0, 0, 0, 0}, 1);
            input.elapsed = 17;
            return height(reese::kSum);
        };
        run({0.68, 0, 0, 0, 0, 0, 0, 0}, 60);
        const opxy::i32 sounding = settled();
        input.held_notes = 0; input.highest_note = opxy::draw::notes_unavailable;
        run({0.68, 0, 0, 0, 0, 0, 0, 0}, 60);
        check("rest is smaller", state.dirt.loud < 64 && settled() < sounding);
    }
    if (failures) std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
