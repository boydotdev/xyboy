#include "../fx.cpp"
#include <cstdio>
#include <cmath>
#include <climits>
#define CHECK(x) do {if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while(0)
double response(double amplitude,int up,int down,int sensitivity=0) {
    ott::State state;ott::initialize(state);
    opxy::i32 p[8]={INT_MAX,0,1431655765,0,up,down,1073741824,sensitivity},l[64],r[64];
    double energy=0;
    for(int b=0;b<350;++b){for(int i=0;i<64;++i)l[i]=r[i]=static_cast<int>(amplitude*2147483647*std::sin((64*b+i)*2*3.141592653589793*800/44100));ott::process(state,l,r,p);if(b>=150)for(int i=0;i<64;++i)energy+=double(l[i])/2147483647*double(l[i])/2147483647;}
    return std::sqrt(energy/(200*64));
}
int main() {
    const double quiet=response(.001,0,0), lifted=response(.001,INT_MAX,0);
    const double loud=response(.6,0,0), reduced=response(.6,0,INT_MAX);
    CHECK(lifted>quiet*3.5 && lifted<quiet*4.1);
    CHECK(reduced<loud*.8 && reduced>0);
    CHECK(response(.0003,0,INT_MAX,INT_MAX)<response(.0003,0,0,INT_MAX)*.8);

    ott::State s; ott::initialize(s);
    opxy::i32 p[8]={0,1073741824,1431655765,0,2147483647,2147483647,1073741824,1073741824};
    opxy::i32 l[64],r[64],original[64];
    unsigned seed=7;
    for(int b=0;b<64;++b){
        for(int i=0;i<64;++i){seed=seed*1664525u+1013904223u;l[i]=original[i]=static_cast<int>(seed);r[i]=-12345678;}
        ott::process(s,l,r,p);
        for(int i=0;i<64;++i){CHECK(l[i]==original[i]);CHECK(r[i]==-12345678);}
    }
    // The crossover's three outputs reconstruct every sample exactly.
    ott_dsp::Split split{};
    for(int i=0;i<10000;++i){seed=seed*1664525u+1013904223u;int x=static_cast<int>(seed)>>8,v[3];ott_dsp::split(split,x,v);CHECK(v[0]+v[1]+v[2]==x);}
    // Measure each split at its corner: -3 dB, not merely a summed bypass.
    for(int corner=0;corner<2;++corner){
        ott_dsp::Split state{};double energy=0,reference=0;
        const double frequency=corner?2500:150;
        for(int i=0;i<44100;++i){int bands[3];const int x=static_cast<int>(2000000*std::sin(i*2*3.141592653589793*frequency/44100));ott_dsp::split(state,x,bands);
            if(i>22050){energy+=double(bands[corner])*bands[corner];const int input=corner?x-bands[0]:x;reference+=double(input)*input;}}
        const double ratio=std::sqrt(energy/reference);CHECK(ratio>.69&&ratio<.72);
    }
    // Silence and stereo anti-phase retain symmetry under strong compression.
    p[0]=INT_MAX;ott::initialize(s);
    for(int i=0;i<64;++i)l[i]=r[i]=0;
    for(int b=0;b<64;++b)ott::process(s,l,r,p);
    for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    for(int b=0;b<256;++b){for(int i=0;i<64;++i){l[i]=static_cast<int>(100000000*std::sin((64*b+i)*.031));r[i]=-l[i];}ott::process(s,l,r,p);for(int i=0;i<64;++i)CHECK(std::abs(static_cast<long long>(l[i])+r[i])<65536);}
    // All control corners, near full scale, INT_MIN, asymmetric stereo.
    for(unsigned bits=0;bits<256;++bits){for(unsigned k=0;k<8;++k)p[k]=(bits&(1u<<k))?INT_MAX:0;ott::initialize(s);for(int b=0;b<4;++b){for(int i=0;i<64;++i){l[i]=i&1?INT_MIN:INT_MAX;r[i]=i&2?INT_MIN:0;}ott::process(s,l,r,p);}}
    // No DC residue after silence has allowed crossover states to settle.
    for(int b=0;b<4000;++b){for(int i=0;i<64;++i)l[i]=r[i]=0;ott::process(s,l,r,p);}
    for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    // The block gain computer is ott_dsp's per-sample one (task 2694; log2 and
    // exp2 were checked over their whole domains).
    {const opxy::i32 v[]={0,1,2,3,4,1000,32768,65535,8388607,INT_MAX};
     for(unsigned t=0;t<10;++t)for(unsigned u=0;u<10;++u)for(unsigned w=0;w<10;++w){
      const ott_dsp::Coefficients c=ott_dsp::coefficients({v[t],v[u],v[w],v[(t+u)%10]});
      for(opxy::i32 sense=0;sense<=3072;sense+=1536)for(unsigned bit=0;bit<31;++bit){const opxy::i32 es[3]={(1<<bit)-1,1<<bit,(1<<bit)+(1<<bit)/3};for(opxy::i32 e:es){
       const opxy::i32 level=ott_dsp::log2(e)+sense;
       const opxy::i32 lift=ott_dsp::clamp(-1536-level,0,512)*c.up/32768,cut=ott_dsp::clamp(level+768,0,2048)*3/4*c.down/32768;
       CHECK(ott::compute(e,c,sense)==ott_dsp::exp2((lift-cut)*c.depth/32768));}}}}
    std::puts("OTT: exact bypass/reconstruction, silence, stereo, 256 corners, gain computer pass");return 0;
}
