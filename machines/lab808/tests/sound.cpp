#include "../engine.cpp"
#include "../display.cpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <cassert>
// Renders one voice; returns the left channel (with Haas 0 the voice is mono, L == R).
// right: if given, receives the right channel. haas(t): Haas at time t (seconds).
static std::vector<float> render(double length,double punch,double clip,double ring,double hz,int seconds,bool slide=false,
                                 std::vector<float>* right=nullptr,double (*haas)(double)=nullptr) {
    lab808::Voice v={}; lab808::Shared s;
    lab808::initialize(v,s,1);
    opxy::i32 p[8]={},out[128]; opxy::u32 pitch[64];
    const double knobs[]={length,punch,clip,ring};
    for(int j=0;j<4;++j)p[j]=static_cast<opxy::i32>(knobs[j]*2147483647.0);
    std::vector<float> result;
    for(int block=0;block<seconds*44100/64;++block){
        const double notes[]={0,0,7,12,10,7,3,0};
        if(slide && block%(44100/64)==0)lab808::start(v,s,1);
        if(haas)p[4]=static_cast<opxy::i32>(haas(block*64/44100.0)*2147483647.0);
        for(int i=0;i<64;++i){
            const double t=(block*64+i)/44100.0;
            double note=0;
            if(slide){int step=static_cast<int>(t*2)%8;double f=t*2-std::floor(t*2);double amount=std::min(1.0,f/.28); note=notes[(step+7)%8]+(notes[step]-notes[(step+7)%8])*amount;}
            pitch[i]=static_cast<opxy::u32>(hz*std::pow(2.0,note/12)*4294967296.0/44100);
        }
        lab808::render(v,s,1,out,p,pitch);
        for(int i=0;i<64;++i){
            assert(out[2*i]>=-1073741824 && out[2*i]<=1073741824 && out[2*i+1]>=-1073741824 && out[2*i+1]<=1073741824);
            if(!haas)assert(out[2*i]==out[2*i+1]);
            result.push_back(out[2*i]/2147483648.0f);
            if(right)right->push_back(out[2*i+1]/2147483648.0f);
        }
    }
    return result;
}
// The lag (samples, -40..40) at which b best matches a: b[n] ~ a[n - lag].
static int lag_of(const std::vector<float>& a,const std::vector<float>& b,int begin,int end){
    int best=0; double top=-1e300;
    for(int lag=-40;lag<=40;++lag){double c=0;for(int n=begin;n<end;++n)c+=double(b[n])*a[n-lag];if(c>top){top=c;best=lag;}}
    return best;
}
static double rms(const std::vector<float>& a,double begin,double end){double total=0;int n=0;for(int i=int(begin*44100);i<int(end*44100);++i){total+=a[i]*a[i];++n;}return std::sqrt(total/n);}
// Harmonics 1..n of f0 (Hann-windowed DFT over [begin, end) s), in dB re the fundamental.
static std::vector<double> harmonics(const std::vector<float>& a,double f0,double begin,double end,int n){
    std::vector<double> out; double first=0;
    for(int k=1;k<=n;++k){double re=0,im=0;const int b=int(begin*44100),e=int(end*44100);
        for(int i=b;i<e;++i){const double w=.5-.5*std::cos(2*M_PI*(i-b)/(e-b)),t=(i-b)/44100.0;
            re+=a[i]*w*std::cos(2*M_PI*k*f0*t);im+=a[i]*w*std::sin(2*M_PI*k*f0*t);}
        const double m=std::sqrt(re*re+im*im); if(k==1)first=m; out.push_back(20*std::log10(m/first+1e-12));}
    return out;
}
static void save(const std::string& path,const std::vector<float>& a){FILE*f=std::fopen(path.c_str(),"wb");assert(f);std::fwrite(a.data(),sizeof(float),a.size(),f);std::fclose(f);}
int main(int argc,char**argv){
    // The clipper: linear to the knee, continuous and rising through it (to one unit of
    // truncation), flat at the ceiling.
    for (opxy::i32 x=0;x<=lab808::kKnee;x+=4099) assert(lab808::soft_clip(x)==x && lab808::soft_clip(-x)==-x);
    for (opxy::i32 x=lab808::kKnee,last=x;x<=lab808::kKnee+lab808::kSpan;x+=977){const opxy::i32 y=lab808::soft_clip(x);assert(y>=last-1&&y<=67108864);last=y;}
    for (opxy::i32 x=lab808::kKnee+lab808::kSpan;x<700000000;x+=1000003) assert(std::abs(lab808::soft_clip(x)-67108864)<=1);
    for (int x=-32768*44;x<=32768*44;++x) assert(lab808::click_level(x)==x/704);
    {   // The display's divide-free sine and quotient against plain C++ division.
        auto reference=[](opxy::i32 t){t%=3600;if(t<0)t+=3600;const opxy::i32 at=t*256,i=at/3600,part=at%3600;
            return (lab808::sines[i]+(lab808::sines[i+1]-lab808::sines[i])*part/3600)>>5;};
        for (opxy::i32 t=-200000;t<=200000;++t) assert(lab808::sine(t)==reference(t));
        unsigned long long r=1;
        for (int k=0;k<2000000;++k){r^=r<<13;r^=r>>7;r^=r<<17;
            const opxy::i32 t=static_cast<opxy::i32>(r%(1u<<29))-(1<<28); assert(lab808::sine(t)==reference(t));
            const opxy::i32 d=1+static_cast<opxy::i32>((r>>32)%200000), x=static_cast<opxy::i32>((r>>7)%(1u<<30));
            const lab808::Divisor c=lab808::divisor(d); assert(lab808::quotient(x,c)==x/d && lab808::quotient_signed(-x,c)==-x/d);}
    }
    for (int i=0;i<256;++i) assert(lab808::kSteps[i]==lab808::sines[i+1]-lab808::sines[i]);
    for (opxy::u32 n=0;n<44;++n) assert(lab808::kClick[n]==lab808::click_level(lab808::sine(n*389566195u)*static_cast<opxy::i32>(44-n)));
    auto shortnote=render(0,0,0,0,55,3),longnote=render(1,0,0,0,55,3);
    assert(rms(longnote,1,2)>rms(shortnote,1,2)*100);
    // After the pitch drop settles, keyboard tracking reaches 110 Hz, at no punch and at the most.
    for(double punch:{0.0,1.0}){auto tuning=render(1,punch,0,0,110,3);int crossings=0;
        for(int i=44100;i<88200;++i)if(tuning[i-1]<=0&&tuning[i]>0)++crossings;
        assert(crossings>=109&&crossings<=111);}
    // Punch: the drop starts up to two octaves high; 0 starts on the note.
    {auto flat=render(1,0,0,0,55,1),deep=render(1,1,0,0,55,1);int a=0,b=0;
        for(int i=1;i<441;++i){if(flat[i-1]<=0&&flat[i]>0)++a;if(deep[i-1]<=0&&deep[i]>0)++b;}
        assert(a<=1&&b>=2);}
    // Ring and Clip at most: no offset after the DC rejector.
    {auto ringed=render(1,0,1,1,55,3); double mean=0;
        for(int i=44100;i<88200;++i)mean+=ringed[i];
        assert(std::abs(mean/44100)<.002);}
    // CTM Ring 808 (#2757): the measured CTM 808 (Tone2 Nemesis "Broken808", C2):
    // every harmonic under the boom, h2..h12 within 6 dB, the same through the decay.
    {const double ctm[]={-27,-24,-31,-32,-30,-36,-36,-34,-40,-39,-37};
        auto a=render(.585,0,.1,.41,65.406,3);
        auto early=harmonics(a,65.406,.3,.7,12),late=harmonics(a,65.406,1.5,1.9,12);
        for(int k=1;k<12;++k){assert(std::abs(early[k]-ctm[k-1])<6);assert(std::abs(early[k]-late[k])<1.5);}}
    // Deep Clip 808: holds near the ceiling, square at the hit, a clean sine in the tail.
    {auto a=render(.7,.5,.75,0,55,4);
        assert(std::abs(20*std::log10(rms(a,.1,.2)/rms(a,.5,.6)))<1.5);
        assert(harmonics(a,55,.2,.6,3)[2]>-20 && harmonics(a,55,3.0,3.4,3)[2]<-40);}
    // Clip 0 and Ring 0: a clean sine once the drop settles.
    {auto a=render(.6,.5,0,0,55,2);const auto h=harmonics(a,55,.5,.9,6);for(int k=1;k<6;++k)assert(h[k]<-60);}
    // Haas (#2757): 25 % delays the left channel 30 samples (0.68 ms, the right leads),
    // 75 % the right; a sweep through it never steps (no sample-to-sample jump bigger
    // than the voice's own), and centred it is the mono voice exactly (render asserts).
    {   static double q;
        for(double at:{.25,.75}){q=at;std::vector<float> r;
            auto l=render(.6,0,.3,.41,110,1,false,&r,[](double){return q;});
            const int lag=lag_of(r,l,4410,40000);
            assert(at<.5 ? lag==30 : lag==-30);}
        std::vector<float> r0,r1;
        auto l0=render(.9,0,.3,.41,110,2,false,&r0,[](double){return 0.0;});
        auto l1=render(.9,0,.3,.41,110,2,false,&r1,[](double t){return t/2;});
        double step0=0,step1=0;
        for(size_t n=1;n<l0.size();++n){step0=std::max(step0,double(std::abs(l0[n]-l0[n-1])));step0=std::max(step0,double(std::abs(r0[n]-r0[n-1])));
                                        step1=std::max(step1,double(std::abs(l1[n]-l1[n-1])));step1=std::max(step1,double(std::abs(r1[n]-r1[n-1])));}
        assert(step1<step0*1.05);
    }
    for(int bits=0;bits<16;++bits)render(bits&1?1:0,bits&2?1:0,bits&4?1:0,bits&8?1:0,220,1);
    lab808::DisplayState state={};lab808::Frame frame={};opxy::draw::Input input={};lab808::display_reset(state);
    lab808::display(state,input,frame);assert(opxy::draw::valid(frame));
    input.note_serial=1;input.parameters[1]=input.parameters[2]=input.parameters[3]=2147483647;
    for(int i=0;i<300;++i){input.elapsed=34;lab808::display(state,input,frame);assert(opxy::draw::valid(frame));}
    // Transfer display: never a parked waveform, even with Ring at maximum.
    {
        using namespace opxy::draw;
        lab808::DisplayState st={}; lab808::Frame fr={}; Input in={};
        in.elapsed=17; in.highest_note=36;
        in.slots[0]=2147483647; in.slots[1]=1288490188; in.slots[2]=1825361100;
        in.slots[3]=1546188225;
        auto hidden=[&](){for(unsigned n=0;n<5;++n) assert(fr.nodes[n].x==hidden_x*unit);};
        lab808::display_reset(st);
        lab808::display(st,in,fr); hidden(); assert(valid(fr));
        in.reduced_motion=1; lab808::display(st,in,fr); hidden();
        in.reduced_motion=0; in.held_notes=1; ++in.note_serial;
        for(int j=0;j<40;++j){lab808::display(st,in,fr);assert(valid(fr));}
        assert(fr.nodes[0].x==240*unit && fr.nodes[0].shade==1);
        const auto key=fr.paths[0].key;
        lab808::display(st,in,fr);assert(fr.paths[0].key!=key);
        in.slots[3]=0;lab808::display(st,in,fr);assert(fr.nodes[0].shade==0);
        // Reduced motion is a stable note-only pose, and release removes it.
        in.reduced_motion=1;lab808::display(st,in,fr);auto pose=fr.paths[0];
        lab808::display(st,in,fr);
        for(unsigned j=0;j<64;++j) assert(pose.points[j].x==fr.paths[0].points[j].x && pose.points[j].y==fr.paths[0].points[j].y);
        in.held_notes=0;++in.note_off_serial;lab808::display(st,in,fr);hidden();
        in.reduced_motion=0;
        for(int j=0;j<600;++j)lab808::display(st,in,fr);
        hidden();
        in.held_notes=1;++in.note_serial;lab808::display(st,in,fr);
        ++in.track;lab808::display(st,in,fr);hidden();
        in.note_serial=0xffffffffu;lab808::display(st,in,fr);
        in.note_serial=0;lab808::display(st,in,fr);assert(st.age==0);
    }
    {   // Position 4's header: Ring, or Haas when its alternate is shown.
        lab808::DisplayState st={}; lab808::Frame fr={}; opxy::draw::Input in={};
        lab808::display_reset(st); in.shown[3]=3; in.slots[3]=0; lab808::display(st,in,fr);
        assert(std::string(fr.header[3])=="off");
        in.shown[3]=4;
        const struct { double haas; const char* text; } heads[]={{0,"mid"},{.25,"R.68ms"},{.5,"mid"},{.75,"L.68ms"},{.125,"R.48ms"},{1,"mid"}};
        for(const auto& h:heads){in.slots[4]=static_cast<opxy::i32>(h.haas*2147483647.0);lab808::display(st,in,fr);
            if(std::string(fr.header[3])!=h.text){std::fprintf(stderr,"haas header %g: %s\n",h.haas,fr.header[3]);std::abort();}}
    }
    // Drawn transfer vs the engine's equation (#2757): the ringed mix under the
    // envelope through the clipper, before the onset, DC and trim stages. Tolerance
    // < one pixel at the 88px screen radius.
    for(int c=0;c<=4;++c)for(int r=0;r<=4;++r)for(int e=0;e<=4;++e){
        opxy::draw::Input in={};
        in.slots[2]=static_cast<opxy::i32>(c*(2147483647ll/4));
        in.slots[3]=static_cast<opxy::i32>(r*(2147483647ll/4));
        const auto sp=lab808::shape(in);
        const opxy::i32 env=e==0?1024:e*200,body=env>=1024?2147483647:env*2097152;
        for(int angle=0;angle<3600;angle+=13){
            const unsigned ph=static_cast<unsigned>(angle*4294967296ull/3600);
            const int w=(lab808::sine(ph)*sp.dry+lab808::ring(lab808::kRing0,ph)*sp.wet*2)>>15;
            const int ref=lab808::soft_clip(opxy::q31::multiply(w*65536,opxy::q31::multiply(body,sp.gain)))>>16;
            const int delta=std::abs(lab808::transfer(angle,env,sp)-ref);
            if(delta>10){std::fprintf(stderr,"transfer mismatch c%d r%d e%d a%d delta%d\n",c,r,e,angle,delta);std::abort();}
        }
    }
    {   // #2745: the drawing's fast trace equals the original trace (decay/quotient/transfer).
        auto reference=[](opxy::i32 ms,opxy::i32 release,opxy::i32 speed,opxy::i32 drop,opxy::i32 depth,const lab808::Divisor& bodyD,
                          const lab808::Divisor& dropD,const lab808::Shape& p){
            lab808::Trace out={{0,0},0}; if(ms<0) return out;
            opxy::i32 env=lab808::decay(ms,bodyD);
            if(release>=0&&ms>release) env=env*lab808::decay(ms-release,lab808::kRelease)>>10;
            const opxy::i32 punch=drop*(1024-lab808::decay(ms,dropD))*depth>>20;
            const opxy::i32 phase=lab808::quotient(speed*(ms+punch),lab808::k1000);
            out.point.x=(lab808::sine(phase)*env>>10)*44; out.point.y=-lab808::transfer(phase,env,p)*44; out.env=env;
            return out;};
        unsigned long long r=88;
        for(int k=0;k<400000;++k){r^=r<<13;r^=r>>7;r^=r<<17;
            opxy::draw::Input in={};
            for(int j=0;j<4;++j) in.slots[j]=static_cast<opxy::i32>((r>>(j*13))%2147483648ull);
            if(k%7==0) in.slots[k%4]=k%2 ? 2147483647 : 0;
            const opxy::i32 tau=lab808::tau_of(in.slots[0]),drop=8+(lab808::q10(in.slots[0])*37>>10);
            lab808::Drawing d={};
            d.body=opxy::dsp::reciprocal(tau*100); d.drop=opxy::dsp::reciprocal(drop*100);
            d.speed=lab808::rate(static_cast<opxy::u32>(r>>40)%128); d.dropMs=drop; d.p=lab808::shape(in);
            d.depth=lab808::interpolate(lab808::kPunch,in.slots[1])>>19;
            const opxy::i32 ms=static_cast<opxy::i32>((r>>20)%16200)-100;
            d.release=(r>>50)%3 ? -1 : static_cast<opxy::i32>((r>>33)%16001);
            const lab808::Trace a=lab808::trace(ms,d),
                b=reference(ms,d.release,d.speed,drop,d.depth,lab808::divisor(tau*100),lab808::divisor(drop*100),d.p);
            if(a.point.x!=b.point.x||a.point.y!=b.point.y||a.env!=b.env){std::fprintf(stderr,"trace mismatch k%d ms%d\n",k,ms);std::abort();}
        }
    }
    if(argc>1){std::string dir=argv[1];
        save(dir+"/ctm-ring-808.f32",render(.585,0,.1,.41,65.406,3));save(dir+"/deep-clip-808.f32",render(.7,.5,.75,0,55,5));
        save(dir+"/clipped-ring.f32",render(.65,.25,.55,.5,55,4));save(dir+"/clean-808.f32",render(.6,.5,0,0,55,4));
        save(dir+"/808-kick.f32",render(.12,.75,.35,0,55,2));save(dir+"/sliding-ctm-bassline.f32",render(.585,0,.1,.41,49,8,true));
        save(dir+"/sliding-deep-clip-bassline.f32",render(.7,.5,.75,0,49,8,true));}
    std::puts("PASS decay separation, tuning, punch, CTM ring profile, deep clip hold, Haas lag and sweep, knob corners, peak bounds and animated display bounds");
}
