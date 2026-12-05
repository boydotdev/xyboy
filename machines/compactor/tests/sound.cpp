#include "../fx.cpp"
#include <cstdio>
#include <climits>
#define CHECK(x) do {if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while(0)
int main(){
    compactor::State s;compactor::initialize(s);
    opxy::i32 buffer[256]={},l[64],r[64],key[64]={};
    opxy::i32 p[8]={0,920350135,0,0,0,0,0,0}; // threshold1/1024, range1
    for(int b=0;b<4;++b){for(int i=0;i<64;++i){l[i]=i&1?INT_MIN:INT_MAX;r[i]=l[i]/3;}
      compactor::process(s,{buffer,256},{nullptr,nullptr},l,r,p);
      for(int i=0;i<64;++i){CHECK(l[i]<=2097152&&l[i]>=-2097152);CHECK((l[i]<0)==bool(i&1));CHECK(r[i]<=699100&&r[i]>=-699100);}}
    // Exact bypass and independent silent-channel handling.
    p[7]=INT_MAX;
    for(int i=0;i<64;++i){l[i]=INT_MIN;r[i]=INT_MAX;}
    compactor::process(s,{buffer,256},{key,key},l,r,p);
    for(int i=0;i<64;++i)CHECK(l[i]==INT_MIN&&r[i]==INT_MAX);
    // Duck reaches silence at threshold; no key = exact unity at reset.
    p[7]=805306368;compactor::initialize(s);
    for(int i=0;i<64;++i){l[i]=123456789;r[i]=-123456789;}
    compactor::process(s,{buffer,256},{nullptr,nullptr},l,r,p);
    for(int i=0;i<64;++i)CHECK(l[i]==123456789&&r[i]==-123456789);
    for(int i=0;i<64;++i){key[i]=67108864;l[i]=r[i]=INT_MAX;}
    compactor::process(s,{buffer,256},{key,key},l,r,p);
    for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    // Range below unity ignores quiet keys; high Range strengthens them.
    p[0]=INT_MAX;p[1]=0;compactor::initialize(s);
    for(int i=0;i<64;++i){key[i]=INT_MAX/2;l[i]=r[i]=123456789;}
    compactor::process(s,{buffer,256},{key,key},l,r,p);for(int i=0;i<64;++i)CHECK(l[i]==123456789);
    p[1]=INT_MAX;compactor::initialize(s);
    for(int i=0;i<64;++i)l[i]=r[i]=123456789;
    compactor::process(s,{buffer,256},{key,key},l,r,p);for(int i=0;i<64;++i)CHECK(l[i]<1000000);
    // Independent detectors preserve an unkeyed right channel.
    p[6]=INT_MAX;compactor::initialize(s);
    opxy::i32 silent[64]={};for(int i=0;i<64;++i){key[i]=INT_MAX;l[i]=r[i]=123456789;}
    compactor::process(s,{buffer,256},{key,silent},l,r,p);for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==123456789);
    // Lookahead delays exactly 64 samples; it does not expose dirty memory.
    p[0]=INT_MAX;p[2]=p[5]=p[6]=p[7]=0;p[4]=INT_MAX;
    compactor::initialize(s);for(int i=0;i<256;++i)buffer[i]=INT_MAX;
    for(int i=0;i<64;++i)l[i]=r[i]=i==0?123456789:0;
    compactor::process(s,{buffer,256},{nullptr,nullptr},l,r,p);
    for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    compactor::process(s,{buffer,256},{nullptr,nullptr},l,r,p);
    CHECK(l[0]==123456789&&r[0]==123456789);
    for(int i=1;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    // A delayed full-scale transient still respects the limiter threshold.
    p[0]=0;compactor::initialize(s);
    for(int i=0;i<64;++i)l[i]=r[i]=i==0?INT_MAX:0;
    compactor::process(s,{buffer,256},{nullptr,nullptr},l,r,p);
    compactor::process(s,{buffer,256},{nullptr,nullptr},l,r,p);
    CHECK(l[0]>0&&l[0]<=2097152);
    // All control corners, dirty scratch and every full-scale sign.
    for(unsigned bits=0;bits<256;++bits){for(unsigned k=0;k<8;++k)p[k]=(bits&(1u<<k))?INT_MAX:0;compactor::initialize(s);for(int i=0;i<256;++i)buffer[i]=INT_MAX;for(int b=0;b<4;++b){for(int i=0;i<64;++i){l[i]=i&1?INT_MIN:INT_MAX;r[i]=i&2?INT_MIN:0;key[i]=i&4?INT_MIN:INT_MAX;}compactor::process(s,{buffer,256},{key,key},l,r,p);}}
    compactor::initialize(s);for(int i=0;i<64;++i)l[i]=r[i]=key[i]=0;
    compactor::process(s,{buffer,256},{key,key},l,r,p);for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    // A mode change invalidates old delay contents, even with dirty scratch.
    p[7]=0;p[4]=INT_MAX;compactor::initialize(s);
    for(int i=0;i<64;++i)l[i]=r[i]=INT_MAX;
    compactor::process(s,{buffer,256},{key,key},l,r,p);
    p[7]=1342177280;compactor::process(s,{buffer,256},{key,key},l,r,p);
    p[7]=0;for(int i=0;i<64;++i)l[i]=r[i]=0;
    compactor::process(s,{buffer,256},{key,key},l,r,p);
    for(int i=0;i<64;++i)CHECK(l[i]==0&&r[i]==0);
    // The fast detectors divide exactly (task 2694; the full grids were checked
    // exhaustively): compress for every threshold top and a spread of peaks,
    // duck's reciprocal divides for every top and range.
    {using namespace compactor;Detector d{};
     for(opxy::u32 top=32;top<=32767;++top){d.threshold=(top<<16)|65535u;d.top=top;d.shifted=top<<16;
      for(opxy::u32 k=0;k<48;++k){const opxy::u32 peak=k<16?((top+k)<<16)+k:k<32?((32768u-(k-16)*(32768u-top)/16u)<<16)-k:(top+((k*2654435761u)%(32769u-top)))<<16;
       if(peak<=d.threshold||peak>0x80000000u)continue;CHECK(static_cast<opxy::u32>(compress(peak,d))==d.shifted/(peak>>16));}
      const opxy::i32 r=static_cast<opxy::i32>(0x80000000u/top);for(opxy::u32 q=0;q<=top;q+=1+top/97)CHECK(divide(q<<16,top,r)==(q<<16)/top);}
     for(opxy::u32 range=16384;range<65536;++range){const opxy::i32 r=static_cast<opxy::i32>(0x80000000u/range);
      for(opxy::u32 above=1;above<=range;above+=1+range/61){const opxy::u32 half=above<<15,q=divide(half,range,r);
       CHECK(2u*q+(2u*(half-q*range)>=range)==above*65536u/range);}}}
    std::puts("Compactor: peak bound, sign, bypass, independent key, silence, 256 corners, exact divides pass");return 0;
}
