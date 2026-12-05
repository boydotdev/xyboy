// fm2op reconstructed from upstream's shipped preview WASM and Blackfin voice.o (task 2625).
// Not a kit machine: the kit keeps upstream's shipped objects. This file exists to prove
// the ABI reading — built through opxy/synth.h it renders bit-identically to upstream's
// kit/preview/fm2op.wasm (tests/reference.test.mjs).
//
// Two sine operators, phase modulation. The modulator feeds back the average of its last
// two outputs (DX7 style); its output is scaled by a per-sample decaying envelope and the
// Amount, then added to the carrier phase. Parameters glide with a one-pole smoother.
#include <opxy/synth.h>
#include "tables.h"

namespace fm2op {
using namespace opxy;

struct Voice {
  uint32_t carrier_phase;
  uint32_t modulator_phase;
  int32_t last;        // modulator sine output, previous frame
  int32_t before_last; // ... and the frame before
  int32_t envelope;    // modulation envelope, q31, decays per frame
  uint32_t primed;     // smoothers seeded from the first block's targets
  int32_t ratio, amount, feedback, decay;  // smoothed control values
};
struct Shared {};

static void reset(Voice& v) {
  v.carrier_phase = v.modulator_phase = 0;
  v.last = v.before_last = 0;
  v.envelope = 0x7fffffff;
  v.primed = 0;
  v.ratio = v.amount = v.feedback = v.decay = 0;
}
void initialize(Voice& v, Shared&, uint32_t) { reset(v); }
void start(Voice& v, Shared&, uint32_t) { reset(v); }
void destroy(Voice&, Shared&, uint32_t) {}

constexpr int32_t kSmooth = 6078353;  // per-frame one-pole coefficient (~0.28%)

static inline int32_t sine(uint32_t phase) { return table_lerp(kSine, phase, 10); }
static inline int32_t glide(int32_t current, int32_t target) { return current + mul_q31(target - current, kSmooth); }

void render(Voice& v, Shared&, uint32_t, int32_t* out, const int32_t* params, const uint32_t* increments) {
  // Ratio: 9 segments across kRatios (0.25:1 .. 8:1 in units of 2^27).
  const int32_t scaled = mul_q31(param(params, 0), 9 << 26);
  const uint32_t segment = (uint32_t)scaled >> 26;
  const int32_t ratio_target = kRatios[segment] +
      mul_q31(kRatios[segment + 1] - kRatios[segment], (scaled << 5) & 0x7fffffe0);
  const int32_t amount_target = mul_q31(mul_q31(param(params, 1), param(params, 1)), 0x28be60dc);
  const int32_t feedback_target = mul_q31(mul_q31(param(params, 2), param(params, 2)), 0x1e8ec8a5);
  const int32_t decay_target = table_lerp(kDecay, (uint32_t)param(params, 3) << 1, 8);
  if (!v.primed) {
    v.primed = 1;
    v.ratio = ratio_target; v.amount = amount_target;
    v.feedback = feedback_target; v.decay = decay_target;
  }
  uint32_t carrier = v.carrier_phase, modulator = v.modulator_phase;
  int32_t last = v.last, before_last = v.before_last, envelope = v.envelope;
  int32_t ratio = v.ratio, amount = v.amount, feedback = v.feedback, decay = v.decay;
  for (uint32_t i = 0; i < kBlockFrames; ++i) {
    feedback = glide(feedback, feedback_target);
    const int32_t fed_back = mul_q31(feedback, (last >> 1) + (before_last >> 1));
    before_last = last;
    last = sine(modulator + ((uint32_t)fed_back << 1));
    const int32_t modulation = mul_q31(last, envelope);
    amount = glide(amount, amount_target);
    const int32_t offset = mul_q31(modulation, amount);
    out[i] = mul_q31(sine(carrier + ((uint32_t)offset << 3)), 0x10000000);  // peak 2^28
    decay = glide(decay, decay_target);
    envelope = mul_q31(decay, envelope);
    const uint32_t increment = increments[i];
    ratio = glide(ratio, ratio_target);
    modulator += (uint32_t)mul_q31((int32_t)(increment >> 1), ratio) << 6;
    carrier += increment;
  }
  v.carrier_phase = carrier; v.modulator_phase = modulator;
  v.last = last; v.before_last = before_last; v.envelope = envelope;
  v.ratio = ratio; v.amount = amount; v.feedback = feedback; v.decay = decay;
}

}  // namespace fm2op

OPXY_SYNTH(fm2op, fm2op, 256, 1 << 28)
