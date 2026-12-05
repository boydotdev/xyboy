#include "../fx.cpp"
#include <cstdio>
#include <cmath>
#include <climits>
#include <cstdlib>
#include <initializer_list>
#define CHECK(x) do {if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while(0)
// A 110 Hz tone on both channels with a different click on each, so a lag is unambiguous.
static opxy::i32 source(int n, int channel) {
    return static_cast<opxy::i32>(0.4 * 2147483647 * std::sin(n * 2 * 3.141592653589793 * 110 / 44100)) + (n % 397 == channel * 50 ? 300000000 : 0);
}
static int lag_of(const opxy::i32* a, const opxy::i32* b, int count) {  // b[n] ~ a[n - lag]
    int best = 0; double top = -1e300;
    for (int lag = -40; lag <= 40; ++lag) { double c = 0; for (int n = 64; n < count; ++n) c += double(b[n]) * a[n - lag]; if (c > top) { top = c; best = lag; } }
    return best;
}
int main() {
    static opxy::i32 L[64 * 64], R[64 * 64], inL[64 * 64], inR[64 * 64];
    for (double at : {0.0, 0.25, 0.75, 1.0}) {
        haasfx::State s; haasfx::initialize(s);
        opxy::i32 p[8] = {static_cast<opxy::i32>(at * 2147483647.0), 0};
        for (int b = 0; b < 64; ++b) {
            for (int i = 0; i < 64; ++i) { L[b * 64 + i] = inL[b * 64 + i] = source(b * 64 + i, 0); R[b * 64 + i] = inR[b * 64 + i] = source(b * 64 + i, 1); }
            haasfx::process(s, L + b * 64, R + b * 64, p);
        }
        if (at == 0 || at == 1) {  // centred: both channels untouched, exactly
            for (int n = 0; n < 64 * 64; ++n) { CHECK(L[n] == inL[n]); CHECK(R[n] == inR[n]); }
        } else if (at < 0.5) {     // 25 %: the left 30 samples late, the right untouched
            CHECK(lag_of(inL, L, 64 * 64) == 30);
            for (int n = 0; n < 64 * 64; ++n) CHECK(R[n] == inR[n]);
            // After the first block's glide in: the left is the input 30 samples back (to
            // 1/65536 of a sample: a knob at 25 % reads just under it).
            for (int n = 64; n < 64 * 64; ++n) CHECK(std::abs(L[n] - inL[n - 30]) <= (1 << 18));
        } else {                   // 75 %: the right 30 samples late
            CHECK(lag_of(inR, R, 64 * 64) == 30);
            for (int n = 0; n < 64 * 64; ++n) CHECK(L[n] == inL[n]);
        }
    }
    {   // A sweep through a whole turn glides: no step bigger than the tone's own.
        haasfx::State s; haasfx::initialize(s);
        double steepest = 0, own = 0;
        opxy::i32 last = 0;
        for (int b = 0; b < 690; ++b) {
            opxy::i32 l[64], r[64], p[8] = {static_cast<opxy::i32>(b / 690.0 * 2147483647.0), 0};
            for (int i = 0; i < 64; ++i) l[i] = r[i] = static_cast<opxy::i32>(0.4 * 2147483647 * std::sin((b * 64 + i) * 2 * 3.141592653589793 * 110 / 44100));
            haasfx::process(s, l, r, p);
            for (int i = 0; i < 64; ++i) { if (b || i) steepest = std::fmax(steepest, std::fabs(double(l[i]) - last)); last = l[i]; }
        }
        own = 0.4 * 2147483647 * 2 * 3.141592653589793 * 110 / 44100;
        CHECK(steepest < own * 1.01);
    }
    CHECK(sizeof(haasfx::State) <= opxy::effect_state_bytes);
    std::puts("PASS centred passthrough, 30-sample lead either side, glide through a sweep");
    return 0;
}
