#include "display.h"
#include "tables.h"
#include "voice.h"
#include "shape.h"
#include <opxy/haas.hpp>
#include <opxy/q31.hpp>
#include <opxy/dsp.hpp>

// Transfer: a recent piece of the note, X = the sine under the body envelope,
// Y = the voice: Ring's pulse-ringed mix, under the envelope, through Clip's
// soft clipper, against its ceiling (#2757): a clean note is a diagonal of
// slope 0.75, a clipped one flattens at the ceiling and leans back as it
// decays; Punch's drop speeds the start. This is a slowed,
// parameter-derived illustration, not sampled audio. The onset click, DC
// blocker and track ADSR are deliberately not represented.
namespace lab808 {
namespace {
using namespace opxy::draw;
using opxy::i32;
using opxy::u32;
namespace dsp = opxy::dsp;
// 2^(-k/8), Q10: the decay curve in eighth-half-lives (one extra zero so
// k = 96 interpolates to 0 without a branch).
const i32 kHalves[98] = {
    1024, 939, 861, 790, 724, 664, 609, 558, 512, 470, 431, 395, 362, 332, 304, 279, 256, 235, 215, 197,
    181,  166, 152, 140, 128, 117, 108, 99,  91,  83,  76,  70,  64,  59,  54,  49,  45,  41,  38,  35,
    32,   29,  27,  25,  23,  21,  19,  17,  16,  15,  13,  12,  11,  10,  10,  9,   8,   7,   7,   6,
    6,    5,   5,   4,   4,   4,   3,   3,   3,   3,   2,   2,   2,   2,   2,   2,   1,   1,   1,   1,
    1,    1,   1,   1,   1,   1,   1,   1,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0};
// Length's body time constant in ms (the engine's 60 ms to 2.2 s), 17 points.
const i32 kTau[17] = {60, 75, 94, 118, 148, 185, 232, 290, 363, 455, 570, 714, 894, 1120, 1402, 1757, 2200};
// Division without the divide helpers, exactly as C++ divides: r =
// floor((2^31 - 1) / d) estimates x / d at most one low for 0 <= x < 2^30
// (every dividend here is below 2^29), and one step corrects it. A divisor
// used for many points is set up once.
struct Divisor { i32 d, r; };
// The original drawing's helpers below (divisor, sine, transfer) are kept as
// tests/sound.cpp's reference for the fast trace.
__attribute__((unused)) Divisor divisor(i32 d) { const Divisor c = {d, static_cast<i32>(2147483647u / static_cast<u32>(d))}; return c; }
i32 quotient(i32 x, const Divisor& c) {  // x / d, x >= 0
    i32 q = opxy::q31::multiply(x, c.r);
    if ((q + 1) * c.d <= x) ++q;  // low by at most one for x < 2^30
    return q;
}
i32 quotient_signed(i32 x, const Divisor& c) {  // x / d, rounded toward zero
    const i32 sign = x >> 31;
    return (quotient((x ^ sign) - sign, c) ^ sign) - sign;
}
const Divisor k3600 = {3600, 596523};  // divisor(3600), without a divide at startup

// sin of a tenth-degree angle, Q15, from the engine's 256-step Q15 table
// (32-bit entries: the display uses no 16-bit tables).
inline __attribute__((always_inline)) i32 sine15(i32 tenths) {
    // tenths % 3600 (rounded toward zero), then made non-negative.
    if (static_cast<u32>(tenths) >= 3600u) {
        tenths -= quotient_signed(tenths, k3600) * 3600;
        if (tenths < 0) tenths += 3600;
    }
    // at = tenths * 256 = 3600 i + part; with x = 16 tenths, i = x / 225 and
    // part = 16 (x % 225), so step * part / 3600 = step * (x % 225) / 225.
    // Both quotients are reciprocal multiplies, exact over these ranges
    // (x <= 57584; |step * r| <= 804 * 224).
    const u32 x = static_cast<u32>(tenths) * 16;
    const u32 i = x * 74566u >> 24;
    const i32 y = (sines[i + 1] - sines[i]) * static_cast<i32>(x - 225 * i);
    const i32 sign = y >> 31;
    const i32 fraction = opxy::q31::multiply((y ^ sign) - sign, 9544372);
    return sines[i] + ((fraction ^ sign) - sign);
}
__attribute__((unused)) i32 sine(i32 tenths) { return sine15(tenths) >> 5; }  // tests
// exp(-ms / tau), Q10, with tau100 = divisor(tau * 100).
inline __attribute__((always_inline)) i32 decay(i32 ms, const Divisor& tau100) {
    if (ms <= 0) return 1024;
    const i32 sixteenths = quotient(ms * 18464, tau100);  // 16 x 8 x ms / (tau ln 2)
    const i32 k = sixteenths >> 4, part = sixteenths & 15;
    if (k >= 96) return 0;
    return kHalves[k] - ((kHalves[k] - kHalves[k + 1]) * part >> 4);
}
i32 tau_of(i32 control) {
    const i32 at = control < 0 ? 0 : control >> 15;  // 0..65535
    const i32 i = at >> 12, part = at & 4095;
    return i >= 16 ? kTau[16] : kTau[i] + ((kTau[i + 1] - kTau[i]) * part >> 12);
}
i32 q10(i32 control) { return control < 0 ? 0 : control >> 21; }  // 0..1023

const Divisor k1000 = {1000, 2147483}, kRelease = {35000, 61356};
// Visual rate: C2 = 1.25 Hz, keytracking over C0..C4 (0.3125..5 Hz).
const i32 kSemitone[12] = {4500,4768,5051,5351,5670,6007,6364,6742,7143,7568,8018,8495};
i32 rate(u32 note) {
    const i32 n = clamp(static_cast<i32>(note), 12, 60) - 12;
    return (kSemitone[n % 12] << (n / 12)) >> 2;
}
struct Shape { i32 dry, wet, gain; };
Shape shape(const Input& in) {
    const Shape out = {interpolate(kRingDry, in.slots[3]), interpolate(kRingWet, in.slots[3]),
                       interpolate(kClipGain, in.slots[2])};
    return out;
}
// The bass ring table (48 harmonics) of a tenth-degree angle, as sine15.
inline __attribute__((always_inline)) i32 ring15(i32 tenths) {
    if (static_cast<u32>(tenths) >= 3600u) {
        tenths -= quotient_signed(tenths, k3600) * 3600;
        if (tenths < 0) tenths += 3600;
    }
    const u32 x = static_cast<u32>(tenths) * 16;
    const u32 i = x * 74566u >> 24;
    const i32 y = (kRing0[i + 1] - kRing0[i]) * static_cast<i32>(x - 225 * i);
    const i32 sign = y >> 31;
    const i32 fraction = opxy::q31::multiply((y ^ sign) - sign, 9544372);
    return kRing0[i] + ((fraction ^ sign) - sign);
}
// The voice at a Q15 mix w under the Q10 envelope env, as engine.cpp's second
// pass computes it before its trim (without the click and DC servo), in Q10 of
// the clipper's ceiling: a clean note reaches 0.75 of it, Clip flattens it at 1.
inline __attribute__((always_inline)) i32 voiced(i32 w, i32 env, const Shape& p) {
    const i32 body = env >= 1024 ? 2147483647 : env * 2097152;
    return soft_clip(opxy::q31::multiply(w * 65536, opxy::q31::multiply(body, p.gain))) >> 16;
}
// engine.cpp's equation, with the sine and ring sampled at drawing resolution.
// Tests compare it with the audio implementation.
__attribute__((unused)) i32 transfer(i32 phase, i32 env, const Shape& p) {  // tests
    const i32 w = (dsp::mul16(sine15(phase), p.dry) + dsp::mul16(ring15(phase), p.wet) * 2) >> 15;
    return voiced(w, env, p);
}
void percent(char* out, i32 control) {
    const u32 p = ((static_cast<u32>(control < 0 ? 0 : control) >> 16)*100u+16384u) >> 15;
    // p <= 100: tens = p / 10 as (p 205) >> 11, exact below 1029.
    const u32 tens = (p*205u) >> 11, ones = p - tens*10;
    u32 n=0;
    if (p >= 100) out[n++]='1';
    if (p >= 10) out[n++]=static_cast<char>('0'+(p >= 100 ? 0 : tens));
    out[n++]=static_cast<char>('0'+ones); out[n++]='%'; out[n]=0;
}
// Length's header: the body time constant (kTau, the engine's 60 ms to
// 2.2 s) as "60ms" .. "99ms", ".10s" .. ".99s", "1.0s" .. "2.2s", the style
// Maul and Rupture use. Divides are multiply-shifts, exact over 0 .. 2250.
void duration(char* out, i32 ms) {
    char text[5] = {0, 0, 0, 0, 0};
    const u32 m = static_cast<u32>(ms < 0 ? 0 : ms);
    if (m < 100) {
        const u32 tens = (m*205u) >> 11;
        text[0] = static_cast<char>('0'+tens); text[1] = static_cast<char>('0'+m-tens*10);
        text[2] = 'm'; text[3] = 's';
    } else if (m < 995) {
        const u32 h = ((m+5)*205u) >> 11, tens = (h*205u) >> 11;  // hundredths, 10 .. 99
        text[0] = '.'; text[1] = static_cast<char>('0'+tens); text[2] = static_cast<char>('0'+h-tens*10);
        text[3] = 's';
    } else {
        const u32 t = ((m+50)*5243u) >> 19, ones = (t*205u) >> 11;  // tenths of a second
        text[0] = static_cast<char>('0'+ones); text[1] = '.'; text[2] = static_cast<char>('0'+t-ones*10);
        text[3] = 's';
    }
    copy(out, header_capacity, text);
}
// "Nst"/"NNst" or "Ndb"/"NNdb": a 0..24 control (Punch's semitones, Clip's
// drive in dB), rounded as the knob's 24 steps.
void steps24(char* out, i32 control, char a, char b) {
    const u32 n = ((static_cast<u32>(control < 0 ? 0 : control) >> 16)*24u + 16384u) >> 15;
    const u32 tens = (n*205u) >> 11;
    char text[5] = {0, 0, 0, 0, 0};
    u32 k = 0;
    if (tens) text[k++] = static_cast<char>('0'+tens);
    text[k++] = static_cast<char>('0'+n-tens*10); text[k++] = a; text[k] = b;
    copy(out, header_capacity, text);
}
// Ring's header: `off`, else its percentage.
void ring_header(char* out, i32 control) {
    if ((((static_cast<u32>(control < 0 ? 0 : control) >> 16)*100u+16384u) >> 15) == 0) copy(out, header_capacity, "off");
    else percent(out, control);
}
struct Trace { Point point; i32 env; };
// The drawing's hot path (#2745, #2757): the same values as sine15/ring15/decay/
// transfer above, computed for 125 points a frame. Exactly equal because
// - dsp::divide is exact floor division for every u32 (quotient() was exact
//   below 2^30; every dividend here is below 2^30 and non-negative);
// - phase >= 0, so phase % 3600 is reduced once;
// - decay's k >= 96 branch is kHalves' padded zero via min(k, 96), and ms == 0
//   already gives kHalves[0] = 1024;
// - mul16 only where both factors fit 16 bits, mul32 is the same wrapping product.
const dsp::Reciprocal kR1000 = {4294967u, 1000u}, kR3600 = {1193046u, 3600u},
                      kRRelease = {122713u, 35000u};
// sine15 and ring15 of 0 <= t < 3600.
inline __attribute__((always_inline)) i32 sine_reduced(u32 t) {
    const u32 x = t * 16;
    const u32 i = static_cast<u32>(dsp::mul32(static_cast<i32>(x), 74566)) >> 24;
    const i32 y = dsp::mul16(sines[i + 1] - sines[i], static_cast<i32>(x - 225 * i));
    const i32 sign = y >> 31;
    const i32 fraction = opxy::q31::multiply((y ^ sign) - sign, 9544372);
    return sines[i] + ((fraction ^ sign) - sign);
}
inline __attribute__((always_inline)) i32 ring_reduced(u32 t) {
    const u32 x = t * 16;
    const u32 i = static_cast<u32>(dsp::mul32(static_cast<i32>(x), 74566)) >> 24;
    const i32 y = dsp::mul32(kRing0[i + 1] - kRing0[i], static_cast<i32>(x - 225 * i));
    const i32 sign = y >> 31;
    const i32 fraction = opxy::q31::multiply((y ^ sign) - sign, 9544372);
    return kRing0[i] + ((fraction ^ sign) - sign);
}
inline __attribute__((always_inline)) u32 reduce(u32 t) {
    return t - static_cast<u32>(dsp::mul32(static_cast<i32>(dsp::divide(t, kR3600)), 3600));
}
inline __attribute__((always_inline)) i32 fast_decay(i32 ms, dsp::Reciprocal tau100) {  // ms >= 0
    const i32 sixteenths = static_cast<i32>(dsp::divide(static_cast<u32>(dsp::mul32(ms, 18464)), tau100));
    const i32 k = dsp::min(sixteenths >> 4, 96), part = sixteenths & 15;
    return kHalves[k] - (dsp::mul16(kHalves[k] - kHalves[k + 1], part) >> 4);
}
struct Drawing {
    dsp::Reciprocal body, drop;
    i32 release, speed, dropMs, depth;  // depth: Punch's drop depth, Q10 (0 .. 3 octaves' 2^n - 1)
    Shape p;
};
inline __attribute__((always_inline)) Trace trace(i32 ms, const Drawing& d) {
    if (ms < 0) { const Trace out={{0,0},0}; return out; }
    i32 env = fast_decay(ms, d.body);
    if (d.release >= 0 && ms > d.release) env = dsp::mul32(env, fast_decay(ms-d.release, kRRelease)) >> 10;
    // The drop's extra phase, depth x tau (1 - e^(-t/tau)), in ms of the note.
    const i32 punch = dsp::mul32(dsp::mul32(d.dropMs, 1024-fast_decay(ms, d.drop)), d.depth) >> 20;
    const u32 r1 = reduce(dsp::divide(static_cast<u32>(dsp::mul32(d.speed, ms+punch)), kR1000));
    const i32 s1 = sine_reduced(r1);
    // transfer(phase, env, p), term by term.
    const i32 w = (dsp::mul16(s1, d.p.dry) + dsp::mul16(ring_reduced(r1), d.p.wet) * 2) >> 15;
    const Trace out={{dsp::mul32(dsp::mul32(s1 >> 5, env) >> 10, 44), -dsp::mul32(voiced(w, env, d.p), 44)},env};
    return out;
}
// ago of point (path 31 + j), (path 31 + j) 900 / 124, for the 125 distinct
// positions: path k's last point is path k + 1's first.
const i32 kAgo[125] = {0,7,14,21,29,36,43,50,58,65,72,79,87,94,101,108,116,123,130,137,145,152,159,166,174,181,188,195,203,210,217,225,232,239,246,254,261,268,275,283,290,297,304,312,319,326,333,341,348,355,362,370,377,384,391,399,406,413,420,428,435,442,450,457,464,471,479,486,493,500,508,515,522,529,537,544,551,558,566,573,580,587,595,602,609,616,624,631,638,645,653,660,667,675,682,689,696,704,711,718,725,733,740,747,754,762,769,776,783,791,798,805,812,820,827,834,841,849,856,863,870,878,885,892,900};
}

void display_reset(DisplayState& s) {
    s.serial=s.track=s.initialized=0; s.key=1; s.age=16384;
    s.release=-1; s.pitch=36; s.notes.reset();
}

void display(DisplayState& s, const Input& in, Frame& f) {
    const bool fresh = !s.initialized || s.track != in.track;
    const bool hit = !fresh && s.serial != in.note_serial;
    const NoteEvents gates = s.notes.update(in);
    if (fresh) { s.age=16384; s.release=-1; s.pitch=36; }
    else if (hit) { s.age=0; s.release=-1; }
    if ((hit || gates.hold_started) && in.highest_note <= 127) s.pitch=in.highest_note;
    if (gates.hold_ended) s.release=s.age;
    s.serial=in.note_serial; s.track=in.track; s.initialized=1;
    const i32 elapsed=clamp(in.elapsed,0,205);
    // Start on the impact frame; subsequent frames follow elapsed time.
    if (!hit) s.age=clamp(s.age+elapsed,0,16384);
    const bool live = s.age < 16384 && (!in.reduced_motion || s.release < 0);
    const i32 ms = in.reduced_motion ? 450 : s.age*1000 >> 10;
    const i32 rel = s.release < 0 ? -1 : s.release*1000 >> 10;
    const i32 tau=tau_of(in.slots[0]);
    const i32 drop=8+(q10(in.slots[0])*37 >> 10);
    Drawing d={};
    d.release=rel; d.speed=rate(s.pitch); d.dropMs=drop; d.p=shape(in);
    d.depth=interpolate(kPunch,in.slots[1]) >> 19;
    s.key=s.key%0x7ffffffeu+1;
    // 125 distinct points, newest first: path k's point 31 is path k + 1's point 0.
    i32 visible[4]={0,0,0,0};
    Trace head={{0,0},0};
    if (live) {
        d.body=dsp::reciprocal(static_cast<u32>(tau*100)); d.drop=dsp::reciprocal(static_cast<u32>(drop*100));
        // The tail spans at most 2.25 cycles (900 ms up to C3's 2.5 cycles/s, then
        // shorter): above C3 a 900 ms tail is up to 4.5 tight loops, too many
        // segments for the stock rasterizer to draw within a frame (M1).
        const i32 window = d.speed <= 9000 ? 65536 : static_cast<i32>(589824000u / static_cast<u32>(d.speed));
        for (u32 path=0;path<4;++path) {
            for (u32 j=path ? 1 : 0;j<32;++j) {
                const Trace a=trace(ms-(kAgo[path*31+j]*window >> 16),d);
                if (a.env > 3) visible[path]=1;
                f.paths[path].points[j]=a.point;
                f.paths[path].points[63-j].x=a.point.x;
                f.paths[path].points[63-j].y=a.point.y+64;
                if (j==0) head=a;
                if (j==31 && path<3) {
                    if (a.env > 3) visible[path+1]=1;
                    f.paths[path+1].points[0]=a.point;
                    f.paths[path+1].points[63].x=a.point.x;
                    f.paths[path+1].points[63].y=a.point.y+64;
                }
            }
        }
    } else {
        for (u32 path=0;path<4;++path) for (u32 j=0;j<32;++j) {
            f.paths[path].points[j].x=f.paths[path].points[j].y=0;
            f.paths[path].points[63-j].x=0; f.paths[path].points[63-j].y=64;
        }
    }
    for (u32 path=0;path<4;++path) {
        f.paths[path].key=s.key;
        if (visible[path]) place(f,path,240*unit,121*unit,2*unit,
                          path==0 ? (d.p.wet>819 ? 1 : 0) : path+1,stroke);
        else hide(f,path);
    }
    if (head.env>3) place(f,4,240*unit+2*head.point.x,121*unit+2*head.point.y,
        unit+(s.age<61 ? (61-s.age)*unit/61 : 0),0,fill_and_stroke);
    else hide(f,4);
    duration(f.header[0],tau);
    steps24(f.header[1],in.slots[1],'s','t');
    steps24(f.header[2],in.slots[2],'d','b');
    // Position 4 shows Ring or, pressed, its alternate Haas (parameter 4).
    if (in.shown[3] == 4) opxy::haas::header(f.header[3],in.slots[4]);
    else ring_header(f.header[3],in.slots[3]);
}
}
