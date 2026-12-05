#include "core.h"
namespace ott {
namespace {
using opxy::i32; using opxy::u32;
// Selects as masks: Blackfin GCC branches on ?: in these loops.
// keep(c) is all ones unless c, so x & keep(c) is "c ? 0 : x".
inline i32 keep(bool c) { return static_cast<i32>(c)-1; }
inline u32 size(i32 x) { return static_cast<u32>(ott_dsp::abs(x)); }
// ott_dsp::split with each silence snap as one compare: "x == 0 && |low| < 256"
// is "(|x| << 8 | |low|) < 256" (x is Q23 so the shift stays in 32 bits); the
// rest can exceed Q23, so its zero test is (rest != 0) << 8.
inline void split(i32& low, i32& upper, i32 x, i32& lo, i32& mid, i32& high) {
    const u32 moving=size(x)<<8;
    low&=keep((moving|size(low))<256u);
    lo=low+opxy::q31::multiply(x-low,22705680); // tan(pi*150/fs)/(1+tan)
    low=2*lo-low;
    const i32 rest=x-lo;
    const u32 rested=static_cast<u32>(rest!=0)<<8;
    upper&=keep((rested|size(upper))<256u);
    mid=upper+opxy::q31::multiply(rest-upper,327999072); // 2500Hz
    upper=2*mid-upper;
    low&=keep((moving|size(low))<4u);
    upper&=keep((rested|size(upper))<4u);
    high=rest-mid;
}
// The Q16 band gain times the band colour, as ott_dsp::mul's Q31 factor.
// gain and colour are exp2 results, never below 256, so /256 is >>8.
inline i32 factor(i32 gain,i32 colour) { return ott_dsp::clamp((gain>>8)*(colour>>8),0,1048575)*2048; }
inline i32 scaled(i32 x,i32 factor) { return opxy::q31::multiply(x,factor)*16; }
// floor(log2(v)) of 0 < v < 2^31, the exponent ott_dsp::log2's search finds.
// __builtin_clrsb (redundant sign bits) is one SIGNBITS on Blackfin.
inline i32 octave(u32 v) { return 30-__builtin_clrsb(static_cast<i32>(v)); }
// The gain computer, envelope -> Q16 band gain: ott_dsp's log2, control law
// and exp2 with the same integers. Non-negative quotients are shifts; exp2's
// floor division and remainder by 256 are an arithmetic shift and a mask.
inline i32 compute(i32 env,const ott_dsp::Coefficients& c,i32 sensitivity) {
    i32 level=-24*256;
    if (env>0) {
        const u32 v=static_cast<u32>(env);
        const i32 exponent=octave(v);
        level=(exponent-23)*256+static_cast<i32>(((v-(1u<<exponent))<<8)>>exponent);
    }
    level+=sensitivity;
    // -36dB up threshold; -18dB down. 12dB max lift, 4:1 down.
    const i32 lift=(ott_dsp::clamp(-1536-level,0,512)*c.up)>>15;
    const i32 cut=((ott_dsp::clamp(level+768,0,2048)*3>>2)*c.down)>>15;
    const i32 x=ott_dsp::clamp((lift-cut)*c.depth/32768,-2048,1792);
    const i32 whole=x>>8, part=x&255;
    const i32 fraction=65536+177*part+((part*part*79)>>8);
    return whole>=0 ? fraction<<whole : fraction>>-whole;
}
// env and peak are never negative, so "env < 4 && peak == 0" is (env | 4 peak) < 4.
inline i32 follow(i32 env,i32 x,i32 y,i32 attack,i32 release) {
    const i32 peak=ott_dsp::abs(x)>ott_dsp::abs(y) ? ott_dsp::abs(x) : ott_dsp::abs(y);
    const i32 rise=-static_cast<i32>(peak>env);
    env+=opxy::q31::multiply(peak-env,release+((attack-release)&rise));
    return env & keep((env|peak*4)<4);
}
// Frames per pass (the whole 64-frame block; its worst-case audio stack is 1,840
// bytes, under the 2,576-2,704 that Wavestack, Wavefile and Reese already use on
// the device in Build 8.5, #2746), and the gain segments in one: the stream's every eighth
// sample starts a segment, whose first sample's envelope sets its gain.
const u32 frames=64, segments=frames/8+1;
// One band's envelope over a pass; factors[j] is segment j's gain * colour.
// One flat loop follows the envelope (keeping every sample's, so it stays a
// hardware loop); the gain computer then reads each segment start's envelope.
void band(i32& env_state,i32& gain_state,u32 first,const i32* __restrict a,const i32* __restrict b,
          i32* __restrict factors,const ott_dsp::Coefficients& c,i32 sensitivity,i32 colour) {
    i32 envelope[frames];
    i32 env=env_state, gain=gain_state;
    const i32 attack=c.attack, release=c.release;
    for (u32 i=0;i<frames;++i) envelope[i]=env=follow(env,a[i],b[i],attack,release);
    env_state=env;
    u32 j=0;
    if (first) factors[j++]=factor(gain,colour);
    for (u32 i=first;i<frames;i+=8) {
        gain=compute(envelope[i],c,sensitivity);
        factors[j++]=factor(gain,colour);
    }
    gain_state=gain;
}
inline void cross(i32& low,i32& upper,const i32* __restrict in,i32* __restrict lo,i32* __restrict mid,i32* __restrict high) {
    i32 l=low, u=upper;
    for (u32 i=0;i<frames;++i) split(l,u,in[i]>>8,lo[i],mid[i],high[i]);
    low=l; upper=u;
}
// ott_dsp::process over a block, frames at a time: the crossover, then each
// band's detector (it only sees its own band), then the sum of the same three
// band products per sample, so the output is the same integer.
template<bool Through>
void block(ott_dsp::State& s,const ott_dsp::Coefficients& c,opxy::Channel left,opxy::Channel right,
           i32 low,i32 sensitivity,i32 gain) {
    const i32 output=ott_dsp::clamp(gain,0,1048575)*2048;
    const bool level=gain!=65536;
    for (u32 o=0;o<opxy::block_frames;o+=frames) {
        i32 a[3][frames], b[3][frames], factors[3][segments];
        cross(s.channels[0].low,s.channels[0].upper,left+o,a[0],a[1],a[2]);
        cross(s.channels[1].low,s.channels[1].upper,right+o,b[0],b[1],b[2]);
        const u32 first=(8-(s.sample&7))&7;
        band(s.envelope[0],s.gain[0],first,a[0],b[0],factors[0],c,sensitivity,low);
        band(s.envelope[1],s.gain[1],first,a[1],b[1],factors[1],c,sensitivity,65536);
        band(s.envelope[2],s.gain[2],first,a[2],b[2],factors[2],c,sensitivity,65536);
        s.sample+=frames;
        u32 i=0, j=0, end=first ? first : (frames<8 ? frames : 8);
        while (i<frames) {
            const i32 f0=factors[0][j], f1=factors[1][j], f2=factors[2][j];
            for (;i<end;++i) {
                // A zero Depth is an exact route-through; filter history stays warm.
                i32 l=left[o+i], r=right[o+i];
                if (!Through) {
                    l=ott_dsp::out(scaled(a[0][i],f0)+scaled(a[1][i],f1)+scaled(a[2][i],f2));
                    r=ott_dsp::out(scaled(b[0][i],f0)+scaled(b[1][i],f1)+scaled(b[2][i],f2));
                }
                if (level) { l=ott_dsp::out(scaled(l>>8,output)); r=ott_dsp::out(scaled(r>>8,output)); }
                left[o+i]=l; right[o+i]=r;
            }
            ++j; end=end+8<frames ? end+8 : frames;
        }
    }
}
}
const opxy::i32 kGainAnchors[7]={0,8192,16384,32768,65536,92406,131072};
void initialize(State& s) { ott_dsp::reset(s.dsp); s.time=-1; s.attack=s.release=0; }
void process(State& s, opxy::Channel left, opxy::Channel right, opxy::Parameters p) {
    // ott_dsp::coefficients, with attack and release recomputed only when Time moves.
    const opxy::i32 time=ott_dsp::control(p[1]);
    if (time!=s.time) {
        const auto t=ott_dsp::coefficients({0,0,0,p[1]});
        s.time=time; s.attack=t.attack; s.release=t.release;
    }
    const ott_dsp::Coefficients c={ott_dsp::control(p[0]),ott_dsp::control(p[4]),ott_dsp::control(p[5]),s.attack,s.release};
    const opxy::i32 low=ott_dsp::exp2((ott_dsp::control(p[6])-16384)/64);
    const opxy::i32 sensitivity=ott_dsp::control(p[7])*3072/32768; // 0..12 octaves detector gain
    // Gain anchors off, -18, -12, -6, 0, +3, +6 dB at seven even positions
    // (definition.json), linear between them; unity at 2/3 of the travel.
    const opxy::i32 at=ott_dsp::control(p[2])*6, segment=at>>15, part=at&32767;
    opxy::i32 gain=segment>=6 ? 131072 : kGainAnchors[segment]+(((kGainAnchors[segment+1]-kGainAnchors[segment])*part)>>15);
    if (gain>65536-16 && gain<65536+16) gain=65536;  // the unity detent: exact bypass at 1x
    // ott_dsp::process clamps sensitivity itself; it is already 0..3072 here.
    if (c.depth==0 && low==65536) block<true>(s.dsp,c,left,right,low,sensitivity,gain);
    else block<false>(s.dsp,c,left,right,low,sensitivity,gain);
}
}
