// testsaw — the SDK's proof machine (task 2625): one PolyBLEP saw -> one-pole lowpass ->
// exponential decay. Same source builds the Blackfin object and the browser preview;
// integer/q31 arithmetic only, so both renders are bit-identical.
#include <opxy/synth.h>

namespace testsaw {
using namespace opxy;

struct Voice {
  uint32_t phase;
  int32_t lowpass;
  int32_t envelope;  // q31, set by start(), multiplied down once per block
};
struct Shared {};

void initialize(Voice& v, Shared&, uint32_t) { v.phase = 0; v.lowpass = 0; v.envelope = 0; }
void start(Voice& v, Shared&, uint32_t) { v.envelope = 0x7fffffff; }
void destroy(Voice& v, Shared&, uint32_t) { v.envelope = 0; }

// Half-scale PolyBLEP residual for a phase within one increment of the wrap.
static inline int32_t blep_half(uint32_t phase, uint32_t dt) {
  uint32_t step = dt >> 15;
  if (step == 0) return 0;  // < 0.7 Hz: aliasing is moot
  if (phase < dt) {
    uint32_t x15 = phase / step;
    int32_t x = (int32_t)((x15 > 32767 ? 32767 : x15) << 16);
    return x - (mul_q31(x, x) >> 1) - 0x40000000;  // (2x - x^2 - 1) / 2
  }
  uint32_t before = 0u - phase;
  if (before < dt) {
    uint32_t u15 = before / step;
    int32_t u = (int32_t)((u15 > 32767 ? 32767 : u15) << 16);
    int32_t rest = 0x7fffffff - u;
    return mul_q31(rest, rest) >> 1;  // (1 - u)^2 / 2
  }
  return 0;
}

void render(Voice& v, Shared&, uint32_t, int32_t* out, const int32_t* params, const uint32_t* increments) {
  const int32_t level = param(params, 0);
  const int32_t detune = mul_q31(param(params, 1), 0x07ae147b);  // up to +6% (~1 semitone)
  const int32_t cutoff = param(params, 2);
  const int32_t k = max_i32(mul_q31(cutoff, cutoff), 0x00100000);
  // Decay: per-block multiplier 0.984 (~60 ms half-life) .. 0.99998 (~50 s).
  const int32_t decay = 0x7df3b645 + mul_q31(param(params, 3), 0x020c49ba);
  uint32_t phase = v.phase;
  int32_t lowpass = v.lowpass;
  const int32_t envelope = v.envelope;
  for (uint32_t i = 0; i < kBlockFrames; ++i) {
    uint32_t dt = increments[i];
    dt += (uint32_t)mul_q31((int32_t)(dt >> 1), detune) << 1;
    int32_t saw = ((int32_t)(phase + 0x80000000u) >> 1) - blep_half(phase, dt);  // +-2^30
    lowpass += mul_q31((saw >> 1) - lowpass, k);                               // +-2^29
    out[i] = mul_q31(mul_q31(lowpass, envelope), level) >> 1;                 // <= 2^28
    phase += dt;
  }
  v.phase = phase;
  v.lowpass = lowpass;
  v.envelope = mul_q31(envelope, decay);
}

}  // namespace testsaw

OPXY_SYNTH(testsaw, testsaw, opxy::kOsVoices, 1 << 28)
