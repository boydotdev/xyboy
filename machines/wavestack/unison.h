#pragma once
#include "bank.h"

// Unison, shared by the sound and the screen. Copy 0 is always in tune; copy k
// fades in over the k-th third of the knob, and the spread widens with it.
namespace wavestack {
// Each copy's detune as a share of the spread (Q10): uneven, so the copies'
// beats never line up into one pulse.
const i32 kDetuneShape[4] = {0, 1024, -880, 430};

// Unison (Q15 0..1) as copy k's gain, Q15.
inline i32 unison_gain(i32 unison, u32 copy) {
    if (copy == 0) return 32767;
    const i32 g = unison * 3 - static_cast<i32>(copy - 1) * 32767;
    return g < 0 ? 0 : g > 32767 ? 32767 : g;
}
// The spread, Q8 cents: 5 cents as the second copy appears, up to 22 at full.
inline i32 unison_cents(i32 unison) { return 1280 + (unison * 4352 >> 15); }
}
