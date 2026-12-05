// Sound checks for Hoover, compiled for the host and run by
//   python <open-xy>/sdk.py test --machine .
#include "../engine.cpp"
#include "../display.cpp"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <initializer_list>

// The voice is stereo since #2757 (Haas): render a block and keep the left
// channel, which with Haas centred is the mono voice (and equals the right).
static void mono_render(hoover::Voice& v, hoover::Shared& s, opxy::u32 owner, opxy::i32* out, const opxy::i32* p, const opxy::u32* pitch) {
    opxy::i32 pair[2 * opxy::block_frames];
    hoover::render(v, s, owner, pair, p, pitch);
    for (unsigned i = 0; i < opxy::block_frames; ++i) out[i] = pair[2 * i];
}


namespace {
int failures = 0;
void check(const char* what, bool ok) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

const unsigned kBlocks = 690;  // one second
const opxy::i32 kHalf = 0x40000000, kFull = 0x7fffffff;

opxy::u32 increment(double hz) { return static_cast<opxy::u32>(hz / 44100.0 * 4294967296.0); }

// Renders one note for a second; the voice keeps sounding from earlier notes
// unless fresh.
void play(hoover::Voice& voice, double hz, const opxy::i32* parameters, opxy::i32* out, bool fresh = true) {
    hoover::Shared shared;
    if (fresh) hoover::initialize(voice, shared, 1);
    hoover::start(voice, shared, 1);
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = increment(hz);
    for (unsigned b = 0; b < kBlocks; ++b)
        mono_render(voice, shared, 1, out + b * opxy::block_frames, parameters, pitch);
}

bool bounded(const opxy::i32* out) {
    for (unsigned i = 0; i < kBlocks * opxy::block_frames; ++i)
        if (out[i] < -1073741824 || out[i] > 1073741824) return false;
    return true;
}

double rms(const opxy::i32* out, unsigned from, unsigned count) {
    double sum = 0;
    for (unsigned i = from; i < from + count; ++i) sum += static_cast<double>(out[i]) * out[i];
    return std::sqrt(sum / count);
}

// Energy at hz over a tenth of a second from `from`.
double tone(const opxy::i32* out, unsigned from, double hz) {
    double re = 0, im = 0;
    for (unsigned i = 0; i < 4410; ++i) {
        const double phase = 6.283185307179586 * hz * i / 44100.0;
        re += out[from + i] * std::cos(phase);
        im += out[from + i] * std::sin(phase);
    }
    return std::sqrt(re * re + im * im) / 4410;
}

// The frequency, between low and high, carrying the most energy around `from`.
double strongest(const opxy::i32* out, unsigned from, double low, double high) {
    double best = 0, found = 0;
    for (double hz = low; hz <= high; hz *= 1.001) {
        const double e = tone(out, from, hz);
        if (e > best) { best = e; found = hz; }
    }
    return found;
}

// The fraction of samples at the clamp: the voice should almost never reach it.
double clipped(const opxy::i32* out) {
    unsigned n = 0;
    for (unsigned i = 0; i < kBlocks * opxy::block_frames; ++i)
        n += out[i] == 1073741824 || out[i] == -1073741824;
    return static_cast<double>(n) / (kBlocks * opxy::block_frames);
}
}

int main() {
    {   // Haas (#2757), slot 5: centred, left == right; 25 % puts the left channel
        // 30 samples (0.68 ms) behind the right, 75 % the right behind the left.
        for (double at : {0.0, 0.25, 0.75}) {
            hoover::Voice v = {}; hoover::Shared s; hoover::initialize(v, s, 1); hoover::start(v, s, 1);
            const double H = at, knobs[8] = {0.62, 0.72, 0.74, 0.55, 0, H, 0, 0};
            opxy::i32 p[8]; for (int j = 0; j < 8; ++j) p[j] = static_cast<opxy::i32>(knobs[j] * 2147483647.0);
            opxy::u32 pitch[opxy::block_frames]; for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = increment(110);
            static opxy::i32 L[40 * 64], R[40 * 64]; opxy::i32 pair[128]; bool same = true;
            for (unsigned b = 0; b < 40; ++b) {
                hoover::render(v, s, 1, pair, p, pitch);
                for (unsigned i = 0; i < 64; ++i) { L[b * 64 + i] = pair[2 * i]; R[b * 64 + i] = pair[2 * i + 1]; same = same && pair[2 * i] == pair[2 * i + 1]; }
            }
            int best = 0; double top = -1e300;  // L[n] ~ R[n - lag]
            for (int lag = -40; lag <= 40; ++lag) { double c = 0; for (int n = 640; n < 2500; ++n) c += double(L[n]) * R[n - lag]; if (c > top) { top = c; best = lag; } }
            if (at == 0) check("Haas centred: left == right", same);
            else check(at < 0.5 ? "Haas 25 %: left 30 samples late" : "Haas 75 %: right 30 samples late", best == (at < 0.5 ? 30 : -30));
        }
    }
    // Screen checks are independent of the audio checks below.
    {
        hoover::DisplayState state = {};
        hoover::Frame frame = {};
        opxy::draw::Input input = {};
        bool valid = true, resting_geometry = true, greys = true;
        for (unsigned corner = 0; corner < 128; ++corner) for (unsigned note : {12u,36u,72u,127u}) {
            hoover::display_reset(state);
            input = {}; input.highest_note = note;
            for (unsigned k = 0; k < 7; ++k) input.slots[k] = corner & (1u<<k) ? kFull : 0;
            for (unsigned k = 0; k < 4; ++k) { input.parameters[k] = input.slots[k]; input.shown[k] = k; }
            for (unsigned f = 0; f < 75; ++f) {
                input.elapsed = 17; input.held_notes = f<2 || f>50 ? 0 : f>35 ? 8 : 1;
                input.note_serial = f<2 ? 0 : 1; input.reduced_motion = f>70;
                hoover::display(state,input,frame);
                valid = opxy::draw::valid(frame) && valid;
                for (unsigned n=0;n<128;++n) {
                    const auto& cell=frame.nodes[n];
                    if (!input.slots[6]) resting_geometry = resting_geometry && cell.x==0 && cell.y==0 && cell.scale==1024 && cell.cos==1024 && cell.sin==0;
                    greys = greys && cell.shade<7;
                }
            }
        }
        check("all knob corners / notes / states have valid frames",valid);
        check("zero Drive preserves the original field geometry",resting_geometry);
        check("every cell stays grey at every Drive setting",greys);
        // Measure adjacent front-row edges, rather than the implementation's
        // zoom/inset coefficients: Drive should widen both the field and seam.
        double previous_left=1e9, previous_gap=-1;
        for (opxy::i32 drive : {0,kFull/4,kHalf,kFull/4*3,kFull}) {
            hoover::display_reset(state); frame={}; input={};
            input.slots[2]=kHalf; input.slots[6]=drive; input.reduced_motion=1;
            hoover::display(state,input,frame);
            auto x = [&](unsigned node,double px) {
                return (frame.nodes[node].x+px*frame.nodes[node].scale)/1024.0;
            };
            const double left=x(112,16);
            const double gap=x(120,240)-x(119,239.5);
            check("Drive zoom grows continuously",left<previous_left);
            check("Drive grid seams thicken continuously",gap>previous_gap);
            check("grid seams remain subtle",gap>=0.49 && gap<2.1);
            previous_left=left; previous_gap=gap;
        }
        auto run = [&](opxy::i32 morph,opxy::i32 stack,opxy::i32 ensemble) {
            hoover::display_reset(state); frame={}; input={};
            input.slots[0]=morph; input.slots[1]=stack; input.slots[2]=kHalf; input.slots[3]=ensemble;
            input.highest_note=36; input.held_notes=1; input.reduced_motion=1;
            hoover::display(state,input,frame);
            hoover::display(state,input,frame);
        };
        run(0,0,0);
        hoover::Spectrum spectrum;
        hoover::Knobs knobs = {};
        hoover::sample(spectrum,state,knobs,1,0,32);
        unsigned present=0; for (auto h : spectrum.h) present += h>0;
        check("plain saw has 16 partials",present==16);
        knobs.stack=65535; hoover::sample(spectrum,state,knobs,1,0,32);
        present=0; for (auto h : spectrum.h) present += h>0;
        check("full Stack has 32 partials",present==32);
        knobs.stack=0; knobs.morph=65535; hoover::sample(spectrum,state,knobs,1,0,32);
        check("square notches are deep but present",spectrum.h[3]>0 && spectrum.h[1]-spectrum.h[3]>55*16 && spectrum.h[5]-spectrum.h[3]>50*16);
        const auto before=frame; hoover::display(state,input,frame);
        check("reduced motion frame stable",std::memcmp(&before,&frame,sizeof(frame))==0);
        std::printf("Hoover display state %zu bytes, frame %zu bytes\n",sizeof(state),sizeof(frame));
    }
    static hoover::Voice voice;
    static opxy::i32 out[kBlocks * opxy::block_frames];
    // Morph, Stack, Dive, Ensemble.
    // Plain: a single saw, no dive, dry, is in tune and loud.
    for (double hz : {55.0, 220.0, 880.0}) {
        const opxy::i32 plain[8] = {0, 0, kHalf, 0};
        play(voice, hz, plain, out);
        const double f = strongest(out, 22050, hz * 0.97, hz * 1.03);
        check("a plain saw is in tune", f > hz * 0.995 && f < hz * 1.005);
        check("a plain saw is heard", rms(out, 22050, 4410) > 0.1 * 1073741824);
    }
    // Every corner of the four knobs stays within the declared peak and
    // practically never reaches the clamp.
    for (opxy::i32 morph : {0, kHalf, kFull})
        for (opxy::i32 stack : {0, kHalf, kFull})
            for (opxy::i32 dive : {0, kHalf, kFull})
                for (opxy::i32 ensemble : {0, kHalf, kFull})
                    for (double hz : {40.0, 440.0, 2000.0}) {
                        const opxy::i32 p[8] = {morph, stack, dive, ensemble};
                        play(voice, hz, p, out);
                        check("within the declared peak", bounded(out));
                        check("rarely clamped", clipped(out) < 0.002);
                        check("never silent", rms(out, 22050, 4410) > 0.02 * 1073741824);
                    }
    // Stack: a third of the way adds the sub octave; full adds the octave and fifth.
    {
        const opxy::i32 one[8] = {0, 0, kHalf, 0}, full[8] = {0, kFull, kHalf, 0};
        play(voice, 220.0, one, out);
        const double sub_alone = tone(out, 22050, 110.0), fifth_alone = tone(out, 22050, 330.0);
        play(voice, 220.0, full, out);
        check("Stack adds the sub octave", tone(out, 22050, 110.0) > 10 * sub_alone + 1e6);
        check("Stack adds the fifth", tone(out, 22050, 330.0) > 10 * fifth_alone + 1e6);
    }
    // Dive: hard right starts well above the note and lands on it; hard left
    // starts below. Centre has no swoop at all.
    {
        const opxy::i32 down[8] = {0, 0, kFull, 0}, up[8] = {0, 0, 0, 0};
        play(voice, 220.0, down, out);
        const double early = strongest(out, 0, 100.0, 1000.0);
        check("Dive starts above the note", early > 300.0);
        check("Dive lands on the note", std::fabs(strongest(out, 39690, 200.0, 240.0) - 220.0) < 1.5);
        play(voice, 220.0, up, out);
        check("Scoop starts below the note", strongest(out, 0, 40.0, 400.0) < 160.0);
        check("Scoop lands on the note", std::fabs(strongest(out, 39690, 200.0, 240.0) - 220.0) < 1.5);
    }
    // Ensemble 0 leaves the stack dry: two runs from the same state match
    // whether or not the delay line holds anything.
    {
        const opxy::i32 dry[8] = {kHalf, kHalf, kHalf, 0}, wet[8] = {kHalf, kHalf, kHalf, kFull};
        play(voice, 220.0, dry, out);
        const double a = rms(out, 22050, 4410);
        play(voice, 220.0, wet, out);
        const double b = rms(out, 22050, 4410);
        check("Ensemble keeps the level", b > 0.5 * a && b < 1.5 * a);
    }
    // The dirt stage: every knob is heard from its first detent and none jumps
    // on (task 2656): a touch of each changes the voice, by a little.
    {
        static opxy::i32 dry[kBlocks * opxy::block_frames];
        const opxy::i32 base[8] = {kHalf, kHalf, kHalf, kHalf};
        play(voice, 110.0, base, dry);
        const double level = rms(dry, 22050, 4410);
        const opxy::i32 touch = kFull / 50;  // 2 %
        for (unsigned knob = 4; knob < 7; ++knob) {
            opxy::i32 p[8] = {kHalf, kHalf, kHalf, kHalf};
            p[knob] = touch;
            play(voice, 110.0, p, out);
            double diff = 0;
            for (unsigned i = 22050; i < 22050 + 4410; ++i) diff += std::fabs(static_cast<double>(out[i]) - dry[i]);
            check("a touch of dirt is heard", diff / 4410 > 1e-4 * level);
            const double ratio = rms(out, 22050, 4410) / level;
            check("a touch of dirt does not jump", ratio > 0.94 && ratio < 1.06);
        }
    }
    if (failures) std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
