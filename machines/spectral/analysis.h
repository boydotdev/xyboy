#pragma once
#include "bank.h"
#include <opxy/dsp_kernels.hpp>
namespace spectral {
// All scratch belongs to the loader, never a voice or display. Two FFT passes:
// select consistent spectral lanes, then measure their time-varying peaks.
struct Preparation {
    opxy::SampleView sample;
    u32 *storage;
    u32 count, frame, loaded, pass, largest_sum;
    i32 rate_log, sum;
    u32 valid;
    u32 bins[kPartials];
    u32 needed[9][kPartials * 5], needed_count[9];
    i32 re[kFFT], im[kFFT], peaks[kBins], mag[kBins];
};
static __attribute__((noinline)) void fft(Preparation &j) {
    // The input is real. Fuse spans 2 and 4, keeping both stages' shifts
    // and the Q31 "unity" multiplies (2147483647 is not exactly one).
    for (u32 base = 0; base < kFFT; base += 4) {
        const i32 a = j.re[base], b = opxy::q31::multiply(j.re[base + 1], 2147483647);
        const i32 c = j.re[base + 2], d = opxy::q31::multiply(j.re[base + 3], 2147483647);
        const i32 lo = (a + b) >> 1, side = (a - b) >> 1;
        const i32 hi = opxy::q31::multiply((c + d) >> 1, 2147483647);
        const i32 imag = opxy::q31::multiply((c - d) >> 1, -2147483647);
        j.re[base] = (lo + hi) >> 1;
        j.re[base + 2] = (lo - hi) >> 1;
        j.re[base + 1] = j.re[base + 3] = side >> 1;
        j.im[base] = j.im[base + 2] = 0;
        j.im[base + 1] = imag >> 1;
        j.im[base + 3] = (-imag) >> 1;
    }
    // Later stages: SDK butterfly lines (opxy/dsp_kernels.hpp, the same arithmetic).
    // kCos[at + 512] equals -kCos[(at - 512) & 2047] for every at < 1024, so the sine
    // runs 512 words after the cosine. Long lines: one twiddle per line down the
    // groups; once groups < half, along each group with a stepping twiddle.
    for (u32 stage = 0; stage < 8; ++stage) {
        const u32 half = 4u << stage, span = half << 1, groups = 256u >> stage, shift = 8 - stage;
        if (j.pass) {
            for (u32 i = 0, count = j.needed_count[stage]; i < count; ++i) {
                const u32 n = j.needed[stage][i];
                opxy::dsp::butterflies(j.re + n, j.im + n, half, groups, span, kCos + (n << shift),
                                       kCos + 512 + (n << shift), 0);
            }
        } else if (groups >= half) {
            for (u32 n = 0; n < half; ++n)
                opxy::dsp::butterflies(j.re + n, j.im + n, half, groups, span, kCos + (n << shift),
                                       kCos + 512 + (n << shift), 0);
        } else {
            for (u32 base = 0; base < kFFT; base += span)
                opxy::dsp::butterflies(j.re + base, j.im + base, half, half, 1, kCos, kCos + 512, 1u << shift);
        }
    }
    const u32 count = j.pass ? j.needed_count[8] : kBins;
    for (u32 i = 0; i < count; ++i) {
        const u32 n = j.pass ? j.needed[8][i] : i;
        // Only the positive-frequency half is consumed. Fold the last FFT
        // stage into magnitude measurement, without storing unused FFT words.
        const i32 c = kCos[n], s = -kCos[(n - 512) & 2047];
        const i32 r = opxy::q31::multiply(j.re[n + kBins], c) - opxy::q31::multiply(j.im[n + kBins], s);
        const i32 m = opxy::q31::multiply(j.re[n + kBins], s) + opxy::q31::multiply(j.im[n + kBins], c);
        const i32 a = abs32((j.re[n] + r) >> 1), b = abs32((j.im[n] + m) >> 1);
        j.mag[n] = a > b ? a + (b * 3 >> 3) : b + (a * 3 >> 3);
    }
    j.mag[0] = 0;
}
inline void choose_bins(Preparation &j) {
    // Local maxima only; a 3-bin exclusion prevents Hann lobes becoming voices.
    for (u32 p = 0; p < kPartials; ++p) {
        i32 best = 0;
        u32 at = 0;
        for (u32 n = 2; n + 2 < kBins; ++n) {
            if (j.peaks[n] <= best || j.peaks[n] < j.peaks[n - 1] || j.peaks[n] < j.peaks[n + 1])
                continue;
            bool near = false;
            for (u32 k = 0; k < p; ++k)
                if (abs32(static_cast<i32>(n) - static_cast<i32>(j.bins[k])) < 4)
                    near = true;
            if (!near) {
                at = n;
                best = j.peaks[n];
            }
        }
        j.bins[p] = at;
    }
    // Stable low-to-high order makes the picture and spectral processing agree.
    for (u32 p = 1; p < kPartials; ++p)
        for (u32 k = p; k && j.bins[k] < j.bins[k - 1]; --k) {
            u32 t = j.bins[k];
            j.bins[k] = j.bins[k - 1];
            j.bins[k - 1] = t;
        }
    // Pass 1 only reads +/-2 around the selected bins. At each stage, their
    // dependencies are the same offsets modulo half in every FFT group.
    // Compute both butterfly outputs so every later dependency is retained.
    for (u32 half = 4, stage = 0; half < kFFT; half <<= 1, ++stage) {
        u32 mask[kBins / 32] = {};
        for (u32 p = 0; p < kPartials; ++p)
            if (j.bins[p])
                for (u32 bin = j.bins[p] - 2; bin <= j.bins[p] + 2; ++bin) {
                    const u32 n = bin & (half - 1);
                    mask[n >> 5] |= 1u << (n & 31);
                }
        u32 count = 0;
        for (u32 n = 0; n < half; ++n)
            if (mask[n >> 5] & (1u << (n & 31)))
                j.needed[stage][count++] = n;
        j.needed_count[stage] = count;
    }
}
inline void save_frame(Preparation &j) {
    i32 *out = reinterpret_cast<i32 *>(j.storage + kHeader + j.frame * kPartials * 2);
    u32 sum = 0;
    for (u32 p = 0; p < kPartials; ++p) {
        u32 bin = j.bins[p];
        if (!bin) {
            out[2 * p] = out[2 * p + 1] = 0;
            continue;
        }
        const u32 centre = bin;
        for (u32 n = centre - 1; n <= centre + 1; ++n)
            if (j.mag[n] > j.mag[bin])
                bin = n;
        const i32 a = j.mag[bin - 1], b = j.mag[bin], c = j.mag[bin + 1];
        const i32 denom = 2 * b - a - c;
        const i32 delta = denom > 0 ? clamp((c - a) * 128 / denom, -128, 128) : 0;
        const u32 bin_q8 = bin * 256 + delta;
        // C4 = 261.6255653 Hz, log2(C4) = 8.0313597 octaves.
        out[2 * p] = log2q16(bin_q8 << 8) + j.rate_log - 11 * 65536 - 526343;
        // Remove numerical FFT residue; no normalization of DC/silent files.
        out[2 * p + 1] = b > 32 ? b : 0;
        sum += static_cast<u32>(out[2 * p + 1]);
    }
    if (sum > j.largest_sum)
        j.largest_sum = sum;
}
u32 analysis_words(const opxy::SampleView &s) {
    return s.data && s.frames && s.frames <= 882000 && (s.channels == 1 || s.channels == 2) && s.rate >= 8000 &&
                   s.rate <= 192000
               ? word_count(frame_count(s.frames))
               : 0;
}
bool prepare_begin(Preparation &j, const opxy::SampleView &s, u32 *storage, u32 words) {
    if (!storage || !analysis_words(s) || words < analysis_words(s))
        return false;
    j.sum = 0;
    j.valid = 0;
    j.sample = s;
    j.storage = storage;
    j.count = frame_count(s.frames);
    j.frame = j.loaded = j.pass = j.largest_sum = 0;
    j.rate_log = log2q16(s.rate << 8) + 8 * 65536;
    for (u32 n = 0; n < kBins; ++n)
        j.peaks[n] = 0;
    return true;
}
opxy::PrepareStatus prepare_step(Preparation &j, u32 frames, u32 &cursor) {
    if (j.pass >= 2)
        return opxy::prepare_done;
    // Centre windows on positions from zero through EOF. Short sources are
    // zero-padded, never rejected for not having a wavetable-compatible length.
    const u32 center =
        j.frame * (j.sample.frames / (j.count - 1)) + j.frame * (j.sample.frames % (j.count - 1)) / (j.count - 1);
    const u32 take = frames < kFFT - j.loaded ? frames : kFFT - j.loaded;
    const u32 first = center < 1024 ? 1024 - center : 0;
    const u32 last = j.sample.frames - center < 1024 ? j.sample.frames - center + 1024 : kFFT;
    const u32 begin = j.loaded > first ? j.loaded : first;
    const u32 end = j.loaded + take < last ? j.loaded + take : last;
    if (begin < end) {
        i32 sum = j.sum;
        const i16 *in = j.sample.data + (center + begin - 1024) * j.sample.channels;
        if (j.sample.channels == 2) {
            for (u32 at = begin; at < end; ++at, in += 2) {
                const i32 value = (static_cast<i32>(in[0]) + in[1]) / 2;
                j.im[at] = value;
                sum += value;
            }
        } else {
            for (u32 at = begin; at < end; ++at) {
                const i32 value = *in++;
                j.im[at] = value;
                sum += value;
            }
        }
        j.sum = sum;
        j.valid += end - begin;
    }
    j.loaded += take;
    if (j.loaded < kFFT)
        return opxy::prepare_running;
    // Remove each window's valid-source mean before the Hann window. DC files
    // remain silent even at zero-padded file boundaries.
    const i32 mean = j.valid ? j.sum / static_cast<i32>(j.valid) : 0;
    // Fill padding with the mean so subtraction makes exact zero, and the
    // window loop needs no per-sample bounds tests.
    for (u32 at = 0; at < first; ++at)
        j.im[at] = mean;
    for (u32 at = last; at < kFFT; ++at)
        j.im[at] = mean;
    for (u32 at = 0; at < kFFT; ++at) {
        const i32 value = j.im[at] - mean;
        const i32 window = 0x3fffffff - (kCos[at] >> 1);
        // Scatter straight into FFT order; im is the raw loader scratch until
        // fft's real-input stages overwrite it with imaginary results.
        j.re[kReverse[at]] = opxy::q31::multiply(value * 256, window);
    }
    j.sum = 0;
    j.valid = 0;
    fft(j);
    if (!j.pass)
        for (u32 n = 0; n < kBins; ++n) {
            if (j.mag[n] > j.peaks[n])
                j.peaks[n] = j.mag[n];
        }
    else
        save_frame(j);
    j.loaded = 0;
    if (++j.frame == j.count) {
        if (!j.pass) {
            choose_bins(j);
            j.pass = 1;
            j.frame = 0;
        } else {
            // Gain <=1: FFT units /256 exceed the intended Q15 peak except
            // for quiet sources; cap gain at 64x so near-silence stays quiet.
            const u32 scale = j.largest_sum > 12000 ? j.largest_sum : 12000;
            for (u32 f = 0; f < j.count; ++f)
                for (u32 p = 0; p < kPartials; ++p) {
                    u32 &amp = j.storage[kHeader + (f * kPartials + p) * 2 + 1];
                    // Ratio in Q15 via long division, avoiding amp*12000 overflow.
                    u32 rem = amp, q = 0;
                    for (u32 b = 0; b < 15; ++b) {
                        rem <<= 1;
                        q <<= 1;
                        if (rem >= scale) {
                            rem -= scale;
                            q |= 1;
                        }
                    }
                    amp = q * 12000 >> 15;
                }
            j.pass = 2;
        }
    }
    const u32 done = j.pass >= 2 ? 2 * j.count : j.pass * j.count + j.frame;
    cursor = (j.sample.frames / (2 * j.count)) * done;
    if (j.pass >= 2)
        cursor = j.sample.frames;
    return j.pass >= 2 ? opxy::prepare_done : opxy::prepare_running;
}
bool prepared(const Preparation &j, opxy::SampleAnalysis &out) {
    if (j.pass != 2)
        return false;
    j.storage[0] = kMagic;
    j.storage[1] = j.count;
    j.storage[2] = kPartials;
    j.storage[3] = j.sample.frames;
    j.storage[4] = j.sample.rate;
    for (u32 n = 5; n < kHeader; ++n)
        j.storage[n] = 0;
    out.sample = j.sample;
    out.words = j.storage;
    out.word_count = word_count(j.count);
    out.info = 1;
    return true;
}
} // namespace spectral
