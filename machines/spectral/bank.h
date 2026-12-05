#pragma once
#include <opxy/sample_analysis.hpp>
#include "spectral_math.h"
namespace spectral {
// One immutable pair per partial per frame: log2(frequency / C4) Q16,
// amplitude Q15. A common gain preserves the sample's evolution and silence.
inline u32 frame_count(u32 frames) {
    const u32 n = 1 + (frames + 255) / 256;
    return n < kFrames ? n : kFrames;
}
inline u32 word_count(u32 frames) { return kHeader + frames * kPartials * 2; }
struct Bank {
    const u32 *words;
    u32 frames;
};
inline bool bank_of(const opxy::SampleAnalysis *a, Bank &b) {
    if (!a || !a->words || a->word_count < kHeader || a->words[0] != kMagic || a->words[1] < 2 ||
        a->words[1] > kFrames || a->words[2] != kPartials || a->word_count < word_count(a->words[1]))
        return false;
    b.words = a->words;
    b.frames = a->words[1];
    return true;
}
inline const i32 *pair(const Bank &b, u32 frame, u32 partial) {
    return reinterpret_cast<const i32 *>(b.words + kHeader + (frame * kPartials + partial) * 2);
}
// Interpolate a stable lane across sample time. Smear averages symmetric
// neighbouring times; it broadens transients without inventing random motion.
inline void at(const Bank &b, u32 p, i32 pos, i32 &log, i32 &amp) {
    pos = clamp(pos, 0, 32767);
    const u32 t = pos == 32767 ? (b.frames - 1) * 32768 : static_cast<u32>(pos) * (b.frames - 1);
    const u32 f = t >> 15, next = f + 1 < b.frames ? f + 1 : f, mix = t & 32767;
    const i32 *a = pair(b, f, p), *z = pair(b, next, p);
    log = a[0] + opxy::q31::multiply(z[0] - a[0], static_cast<i32>(mix * 65536));
    amp = a[1] + ((z[1] - a[1]) * static_cast<i32>(mix) >> 15);
}
inline void spectrum_at(const Bank &b, u32 p, i32 pos, i32 smear, i32 &log, i32 &amp) {
    at(b, p, pos, log, amp);
    const i32 radius = smear >> 2;  // proposal: reach +-25 % of the file
    if (radius) {
        i32 l, a, c;
        at(b, p, pos - radius, l, a);
        at(b, p, pos + radius, l, c);
        amp = (2 * amp + a + c) / 4;
    }
}
} // namespace spectral
