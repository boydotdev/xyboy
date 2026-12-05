#include "core.h"
#include <opxy/q31.hpp>
namespace compactor {
namespace {
using opxy::i32; using opxy::u32;
const i32 unity=65536;
i32 knob(i32 x) { return x < 0 ? 0 : static_cast<i32>((static_cast<u32>(x)+32768u)>>16); }
inline u32 magnitude(i32 x) { const u32 v=static_cast<u32>(x); return x<0 ? 0u-v : v; }
// Full Q31 input, unsigned split product: no overflow, <= input magnitude.
// 0 <= gain <= unity always holds (targets are in range and recovery never
// overshoots), and at the ends the product is exactly 0 and |x|, INT_MIN included.
inline i32 scale(i32 x,i32 gain) {
    const u32 sign=0u-static_cast<u32>(x<0), g=static_cast<u32>(gain);
    const u32 v=(static_cast<u32>(x)^sign)-sign;
    const u32 y=(v>>16)*g+(((v&65535)*g)>>16);
    return static_cast<i32>((y^sign)-sign);
}
// Exact floor(n/d) for n < 2^31, 2 <= d < 2^16, with reciprocal = floor(2^31/d):
// the Q31 product undershoots n/d by less than one, so one remainder test fixes it.
inline u32 divide(u32 n,u32 d,i32 reciprocal) {
    u32 q=static_cast<u32>(opxy::q31::multiply(static_cast<i32>(n),reciprocal));
    if (n-q*d>=d) ++q;
    return q;
}
// Per-block detector constants. Compress divides a constant by the peak; duck
// divides by the block's threshold and range, so those use reciprocals.
struct Detector {
    u32 threshold, top, shifted; // top = threshold>>16; shifted = top<<16
    i32 range, low;               // low = unity-range
    i32 top_reciprocal, range_reciprocal, range_scale;
    bool below;                   // range < unity
};
// 2^37/(128+i): 2^45 over a normalized divisor's top eight bits.
const u32 reciprocals[129]={
1073741824u, 1065418243u, 1057222719u, 1049152316u, 1041204192u, 1033375590u, 1025663831u, 1018066322u,
1010580540u, 1003204039u, 995934445u, 988769449u, 981706810u, 974744350u, 967879954u, 961111562u,
954437176u, 947854851u, 941362695u, 934958867u, 928641577u, 922409083u, 916259689u, 910191744u,
904203641u, 898293813u, 892460736u, 886702925u, 881018932u, 875407346u, 869866794u, 864395933u,
858993459u, 853658096u, 848388601u, 843183763u, 838042399u, 832963354u, 827945502u, 822987745u,
818089008u, 813248245u, 808464432u, 803736570u, 799063682u, 794444817u, 789879042u, 785365448u,
780903144u, 776491262u, 772128952u, 767815382u, 763549741u, 759331234u, 755159085u, 751032532u,
746950834u, 742913262u, 738919104u, 734967665u, 731058263u, 727190230u, 723362913u, 719575672u,
715827882u, 712118929u, 708448213u, 704815146u, 701219150u, 697659662u, 694136128u, 690648007u,
687194767u, 683775887u, 680390858u, 677039179u, 673720360u, 670433919u, 667179385u, 663956296u,
660764199u, 657602648u, 654471207u, 651369447u, 648296950u, 645253302u, 642238100u, 639250946u,
636291451u, 633359232u, 630453915u, 627575130u, 624722515u, 621895717u, 619094385u, 616318177u,
613566756u, 610839793u, 608136962u, 605457944u, 602802427u, 600170102u, 597560667u, 594973824u,
592409282u, 589866753u, 587345955u, 584846610u, 582368446u, 579911196u, 577474594u, 575058382u,
572662306u, 570286113u, 567929559u, 565592401u, 563274399u, 560975320u, 558694932u, 556433010u,
554189328u, 551963668u, 549755813u, 547565551u, 545392672u, 543236970u, 541098242u, 538976288u,
536870912u
};
// The shift that brings 32 <= x <= 32768 to [2^15, 2^16): its leading zeros
// less 16. __builtin_clrsb (redundant sign bits) is one SIGNBITS on Blackfin.
inline u32 normalize(u32 x) { return static_cast<u32>(__builtin_clrsb(static_cast<i32>(x)))-15u; }
inline i32 compress(u32 peak,const Detector& d) {
    if (peak<=d.threshold) return unity;
    // Downshift both operands to Q15; ratio retains full gain precision.
    // shifted/divisor exactly: an interpolated reciprocal lands within one of
    // the quotient for every top 32..32767 and divisor top..32768 (exhaustively
    // checked), and the remainder fixes that one.
    const u32 divisor=peak>>16, shift=normalize(divisor), n=divisor<<shift;
    const u32 index=(n>>8)-128, fraction=n&255;
    const u32 reciprocal=reciprocals[index]-(((reciprocals[index]-reciprocals[index+1])*fraction)>>8);
    u32 q=static_cast<u32>(opxy::q31::multiply(static_cast<i32>(d.shifted),static_cast<i32>(reciprocal)))>>(14-shift);
    const i32 rest=static_cast<i32>(d.shifted-q*divisor);
    if (rest<0) --q;
    else if (rest>=static_cast<i32>(divisor)) ++q;
    return static_cast<i32>(q);
}
inline i32 duck(u32 peak,const Detector& d) {
    if (peak>=d.threshold) return 0;
    // Range 25..200%; below unity ignores quiet keys, above unity deepens them.
    const i32 level=static_cast<i32>(divide((peak>>16)<<16,d.top,d.top_reciprocal));
    i32 amount;
    if (d.below) {
        const i32 above=level-d.low;
        if(above<=0) return unity;
        // above*65536/range, from half the numerator (keeps it under 2^31).
        const u32 half=static_cast<u32>(above)<<15, r=static_cast<u32>(d.range);
        const u32 q=divide(half,r,d.range_reciprocal);
        amount=static_cast<i32>(2u*q+(2u*(half-q*r)>=r));
    }
    else amount=(level>>8)*d.range_scale;
    return amount<=0 ? unity : amount>=unity ? 0 : unity-amount;
}
// Clip with Range above 100 %: a soft knee. The gain is the mean of the hard
// ceiling at Limit and at a lower ceiling (Limit / Range, down to -6 dB), so
// limiting starts gently below Limit and no sample still passes Limit.
Detector knee;
bool soft=false;
template<bool Duck>
inline i32 detect(u32 peak,const Detector& d) {
    if (Duck) return duck(peak,d);
    if (!soft) return compress(peak,d);
    return (compress(peak,d)+compress(peak,knee)+1)>>1;
}
const i32 silence[64]={};

// One channel's gain computer, delay line and gain, given its block of targets.
template<bool Ahead>
void channel(i32* __restrict out,i32* __restrict line,i32* __restrict gains,
             i32& gain_state,u32& hold_state,u32 write,u32 written,i32 recovery,u32 ahead,u32 hold) {
    // Masks, MIN and MAX instead of branches. hold <= 4474 fits an i32 count.
    i32 gain=gain_state, held=static_cast<i32>(hold_state);
    const i32 rearm=static_cast<i32>(hold);
    for(u32 i=0;i<64;++i) {
        const i32 target=gains[i];
        // Attack: jump down and re-arm hold; else count hold down; else recover
        // by at least one step toward the target, never past it.
        i32 step=opxy::q31::multiply(target-gain,recovery);
        const i32 least=target>gain;
        step=step>least ? step : least;
        const i32 attack=-static_cast<i32>(target<gain);
        const i32 recovered=gain+(step & -static_cast<i32>(held==0));
        const i32 counted=held-1>0 ? held-1 : 0;
        gain=target<recovered ? target : recovered;
        held=(rearm & attack) | (counted & ~attack);
        if(Ahead) { gains[i]=gain; continue; }
        const i32 in=out[i];
        line[write]=in;
        out[i]=scale(in,gain);
        write=(write+1)&127;
    }
    gain_state=gain; hold_state=static_cast<u32>(held);
    if(!Ahead) return;
    // With lookahead, the delay line in two short loops after the gains (fewer
    // live registers). Writing the block first is safe: reads come from
    // write-ahead..write+63-ahead, the writes are write..write+63, ahead <= 64 of 128.
    for(u32 i=0;i<64;++i) line[(write+i)&127]=out[i];
    // Until the line holds ahead samples since initialize, the delayed signal is silence.
    const u32 start=written>=ahead ? 0 : ahead-written; // <= 64
    for(u32 i=0;i<start;++i) out[i]=0;
    const u32 read=write+128-ahead;
    for(u32 i=start;i<64;++i) out[i]=scale(line[(read+i)&127],gains[i]);
}

template<bool Duck>
void run(State& s,opxy::Buffer buffer,const i32* key_left,const i32* key_right,
         opxy::Channel left,opxy::Channel right,const Detector& d,
         i32 recovery,u32 ahead,u32 hold,u32 weight) {
    i32 targets[2][64];
    for(u32 i=0;i<64;++i) {
        u32 peak0=magnitude(Duck ? key_left[i] : left[i]), peak1=magnitude(Duck ? key_right[i] : right[i]);
        const u32 linked=peak0>peak1?peak0:peak1;
        // Link in amplitude, preserving center and avoiding cross-channel audio.
        const u32 delta0=linked-peak0, delta1=linked-peak1;
        peak0=linked-((delta0>>15)*weight+(((delta0&32767)*weight)>>15));
        peak1=linked-((delta1>>15)*weight+(((delta1&32767)*weight)>>15));
        const i32 target0=detect<Duck>(peak0,d);
        targets[0][i]=target0;
        targets[1][i]=peak1==peak0 ? target0 : detect<Duck>(peak1,d);
    }
    const u32 write=s.write, written=s.written;
    if(ahead) {
        channel<true>(left,buffer.words,targets[0],s.gain[0],s.hold[0],write,written,recovery,ahead,hold);
        channel<true>(right,buffer.words+128,targets[1],s.gain[1],s.hold[1],write,written,recovery,ahead,hold);
    } else {
        channel<false>(left,buffer.words,targets[0],s.gain[0],s.hold[0],write,written,recovery,ahead,hold);
        channel<false>(right,buffer.words+128,targets[1],s.gain[1],s.hold[1],write,written,recovery,ahead,hold);
    }
    s.write=(write+64)&127;
    s.written=written+64<128 ? written+64 : 128;
}
}
void initialize(State& s) { s=State(); s.gain[0]=s.gain[1]=unity; }
void process(State& s, opxy::Buffer buffer,const opxy::Sidechain& key,
             opxy::Channel left,opxy::Channel right,opxy::Parameters p) {
    const u32 mode=p[7]<0 ? 0 : static_cast<u32>(p[7])>>29;
    if (mode!=s.mode) { initialize(s); s.mode=mode; }
    if (mode==3) return; // Exact bypass, including INT_MIN, no delay.
    if (mode==2) { for(u32 i=0;i<64;++i) left[i]=right[i]=0; return; }
    if (!buffer.words || buffer.count<256) { for(u32 i=0;i<64;++i) left[i]=right[i]=0; return; }
    const bool ducking=mode==1;
    // Threshold -60..0dB, represented by 1/1024..1 (ten octaves). Continuous
    // piecewise exponential interpolation, exact octave anchors.
    const u32 position=static_cast<u32>(knob(p[0]))*10;
    const u32 octave=position>>15, fraction=position&32767;
    Detector d;
    d.threshold=octave==10 ? 0x7fffffffu : ((65536u+fraction*2u) << (octave+5));
    d.top=d.threshold>>16; d.shifted=d.top<<16;
    d.range=16384+knob(p[1])*7/2; // .25..2
    d.low=unity-d.range; d.below=d.range<unity; d.range_scale=d.range>>8;
    if (ducking) {
        d.top_reciprocal=static_cast<i32>(0x80000000u/d.top);
        d.range_reciprocal=d.below ? static_cast<i32>(0x80000000u/static_cast<u32>(d.range)) : 0;
    }
    else d.top_reciprocal=d.range_reciprocal=0;
    soft=!ducking && d.range>unity && d.threshold!=0x7fffffffu;
    if (soft) {
        // Limit / Range: threshold * 65536 / range, range 65536..131072.
        knee=d;
        const u32 r16=(static_cast<u32>(unity)<<14)/(static_cast<u32>(d.range)>>2); // 65536/range, Q16
        knee.threshold=(d.threshold>>16)*r16+(((d.threshold&65535u)*r16)>>16);
        if (knee.threshold<(32u<<16)) knee.threshold=32u<<16;
        knee.top=knee.threshold>>16; knee.shifted=knee.top<<16;
    }
    const u32 release=static_cast<u32>(knob(p[2]));
    if (s.release!=release+1) { // its divide only when Release moves
        s.release=release+1;
        s.recovery=release ? static_cast<i32>(2147483647u/(1u+release*release/24348u)) : 0x7fffffff; // 0..1s
    }
    const i32 recovery=s.recovery;
    const u32 ahead=static_cast<u32>(knob(p[4]))>>9; // 0..64 samples
    const u32 hold=static_cast<u32>(knob(p[5]))*4410u/32768u+ahead; // 0..100ms
    const u32 weight=static_cast<u32>(knob(p[6]));
    if (ducking) run<true>(s,buffer,key.left?key.left:silence,key.right?key.right:silence,
                           left,right,d,recovery,ahead,hold,weight);
    else run<false>(s,buffer,nullptr,nullptr,left,right,d,recovery,ahead,hold,weight);
}
}
