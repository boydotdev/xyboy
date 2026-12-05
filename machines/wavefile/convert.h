#pragma once
#include <opxy/dsp.hpp>
#include <opxy/q31.hpp>
#include <opxy/sample.hpp>
#include <opxy/sample_analysis.hpp>
#include "table.h"
#include "tables.h"

// Wavefile's preparation: the file the track holds, turned into a one-table
// Wavestack bank (bank.h) on the stock file worker of each chip, so the voice
// (voice.h) and the screen (screen.h) read it exactly as they read a factory or
// imported table. The rules are the SDK importer's (open-xy tooling/wavetable.py,
// builder/wavetable.mjs) at its defaults, in integers:
//
// - Frame size from the length (the device's loader keeps no clm /srge chunk):
//   16384 samples is either WaveEdit's 64 x 256 or a Serum table of 8 x 2048,
//   told apart by the content (serum_eight); otherwise the first of 2048, 1024,
//   512, 256, 128, 4096 that divides the length into at most 256 frames. Other
//   lengths are declined (analysis_words 0: the screen says so, the voices are silent).
// - Channels averaged; at most 64 frames, evenly thinned, keeping the first and last.
// - Each frame resampled to 256 samples by its spectrum: DC and Nyquist dropped,
//   every harmonic below the new length's limit kept; five more mip levels down
//   to 8 samples, each with half the harmonics, the top quarter tapered by a
//   raised cosine (tables.h holds the importer's taper).
// - The whole table normalized together to a 32000 peak, rounded half up.
//
// Two passes over the kept frames: a radix-2 FFT measures each frame and its
// tapered mip peaks, saving 16-bit spectral mantissas with a per-frame exponent
// in its level-0 slot. Then inverse FFTs synthesize every mip at one joint gain.
// At most the requested number of source samples is read per step. Synthesis
// reads no PCM. No allocation, floating point or compiler 64-bit helpers.
namespace wavefile {
const i32 kPeak = 32000;
const u32 kWaveEditFrames = 64 * 256;
const u32 kSourceSizes[6] = {2048, 1024, 512, 256, 128, 4096};

// Words of the prepared bank for `kept` frames.
static inline u32 bank_words(u32 kept) { return kHeaderWords + kept * kFrameSamples / 2; }

// The mono sample at `index` of the source.
static inline i32 mono_at(const opxy::SampleView& s, u32 index) {
    if (s.channels == 2) return (static_cast<i32>(opxy::sample_at(s, index, 0)) + opxy::sample_at(s, index, 1)) >> 1;
    return opxy::sample_at(s, index, 0);
}

// Whether a 16384-sample table is Serum's 8 x 2048 rather than WaveEdit's 64 x 256.
// Every 256 samples of a WaveEdit table are one whole cycle, so each 256-sample
// sum is that cycle's DC: the eight sums inside any 2048 samples barely differ.
// A 2048-sample cycle with a fundamental (or any of its lowest harmonics) swings
// them through it. Measured as the mean distance of those sums from their block's
// mean against the mean distance of the samples themselves (ratio ~0.6-1.0 for a
// fundamental, 0 for WaveEdit), Serum above 0.15. On the 288 Serum 2 factory
// tables and synthetic WaveEdit banks, even with 5 % DC offsets per frame, every
// real eight-frame Serum table reads as Serum and no WaveEdit bank as Serum
// (tools/wavefile/eight.py). Integer-only, 16384 reads.
static inline bool serum_eight(const opxy::SampleView& s) {
    u32 low = 0, total = 0;  // each below 2^30 for 16-bit samples
    for (u32 block = 0; block < 8; ++block) {
        i32 sums[8], sum = 0;
        for (u32 j = 0; j < 8; ++j) {
            i32 part = 0;
            for (u32 n = 0; n < 256; ++n) part += mono_at(s, block * 2048 + j * 256 + n);
            sums[j] = part;
            sum += part;
        }
        const i32 eighth = sum / 8, mean = sum / 2048;
        for (u32 j = 0; j < 8; ++j) low += static_cast<u32>(sums[j] < eighth ? eighth - sums[j] : sums[j] - eighth);
        for (u32 n = 0; n < 2048; ++n) {
            const i32 v = mono_at(s, block * 2048 + n);
            total += static_cast<u32>(v < mean ? mean - v : v - mean);
        }
    }
    // low / total is the ratio above in these units: Serum when it exceeds 0.15.
    return low > total / 20 * 3;
}

// The source frame size of a sample, or 0 if it is no table.
static inline u32 cycle_of(const opxy::SampleView& s) {
    const u32 frames = s.frames;
    if (frames == kWaveEditFrames) return s.data && serum_eight(s) ? 2048 : 256;
    for (u32 i = 0; i < 6; ++i) {
        const u32 size = kSourceSizes[i];
        if (frames >= size && frames % size == 0 && frames / size <= 256) return size;
    }
    return 0;
}
static inline u32 kept_of(u32 frames, u32 cycle) {
    const u32 count = cycle ? frames / cycle : 0;
    return count < kMaxFrames ? count : kMaxFrames;
}
// The source frame the k-th kept frame comes from: floor(k (count - 1) / (kept - 1) + 0.5).
static inline u32 source_of(u32 k, u32 count, u32 kept) {
    if (kept <= 1) return 0;
    return (2 * k * (count - 1) + (kept - 1)) / (2 * (kept - 1));
}

struct Preparation {
    opxy::SampleView sample;
    u32* storage;
    u32 cycle, count, kept;
    u32 loaded;             // source samples loaded into the current FFT
    u32 harmonics;           // kept from the source: min(127, cycle / 2 - 1)
    u32 pass, done;          // pass 0 spectra, 1 synthesis; frames done in this pass
    u32 unit;                // progress cursor per unit: frames / (3 kept)
    u32 bits;                // log2 cycle
    i32 exponent[kMaxFrames];
    i32 peak[kMaxFrames];    // each frame's largest |level sample|, in its own units
    i32 top, gain, shift;    // pass 1: the largest exponent, the gain (Q31) and its shift
    i32 fft[2 * 4096];  // one in-place complex FFT (real, then imaginary parts), reused for each mip
    i32 wave[kLength];
    i16 mantissa[2 * kHarmonics];
};

static inline i16* frame_slot(const Preparation& job, u32 frame) {
    return reinterpret_cast<i16*>(job.storage + kHeaderWords) + frame * kLength;
}
static inline i32 clamp16(i32 v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }

// Bit reversal of a byte, for the FFT's input permutation.
const u8 kReversed[256] = {
    0, 128, 64, 192, 32, 160, 96, 224, 16, 144, 80, 208, 48, 176, 112, 240,
    8, 136, 72, 200, 40, 168, 104, 232, 24, 152, 88, 216, 56, 184, 120, 248,
    4, 132, 68, 196, 36, 164, 100, 228, 20, 148, 84, 212, 52, 180, 116, 244,
    12, 140, 76, 204, 44, 172, 108, 236, 28, 156, 92, 220, 60, 188, 124, 252,
    2, 130, 66, 194, 34, 162, 98, 226, 18, 146, 82, 210, 50, 178, 114, 242,
    10, 138, 74, 202, 42, 170, 106, 234, 26, 154, 90, 218, 58, 186, 122, 250,
    6, 134, 70, 198, 38, 166, 102, 230, 22, 150, 86, 214, 54, 182, 118, 246,
    14, 142, 78, 206, 46, 174, 110, 238, 30, 158, 94, 222, 62, 190, 126, 254,
    1, 129, 65, 193, 33, 161, 97, 225, 17, 145, 81, 209, 49, 177, 113, 241,
    9, 137, 73, 201, 41, 169, 105, 233, 25, 153, 89, 217, 57, 185, 121, 249,
    5, 133, 69, 197, 37, 165, 101, 229, 21, 149, 85, 213, 53, 181, 117, 245,
    13, 141, 77, 205, 45, 173, 109, 237, 29, 157, 93, 221, 61, 189, 125, 253,
    3, 131, 67, 195, 35, 163, 99, 227, 19, 147, 83, 211, 51, 179, 115, 243,
    11, 139, 75, 203, 43, 171, 107, 235, 27, 155, 91, 219, 59, 187, 123, 251,
    7, 135, 71, 199, 39, 167, 103, 231, 23, 151, 87, 215, 55, 183, 119, 247,
    15, 143, 79, 207, 47, 175, 111, 239, 31, 159, 95, 223, 63, 191, 127, 255,
};
// i's lowest `bits` bits reversed (bits <= 16).
static inline u32 reversed(u32 i, u32 bits) {
    return ((static_cast<u32>(kReversed[i & 255]) << 8) | kReversed[(i >> 8) & 255]) >> (16 - bits);
}

// A radix-2 decimation-in-time FFT with one bit of headroom consumed per stage.
// Input samples carry 12 fractional bits; Q31 twiddles keep quiet harmonics
// accurate. Both signs divide by length, so every intermediate stays bounded in
// 32 bits. Inputs are placed in bit-reversed order as they are written (the
// source as it loads, a spectrum as it is synthesized), so no permutation pass.
//
// Every butterfly is x1 *= w; (x0, x1) <- ((x0 + x1) / 2, (x0 - x1) / 2), each
// half floored, w = c + i s from kCos. A stage's butterflies are independent, so
// stages with many groups run twiddle by twiddle (each twiddle read once), all
// the butterflies sharing it in one loop; stages with few groups sweep each
// group's twiddles in one loop instead.
//
// Only harmonics 1..H of a spectrum are read, so a forward stage whose half
// exceeds H computes only the lower outputs 1..H of each group: all that a later
// stage reads of it. Every kept value is the same integer as the full transform's.
const u32 kFft = 4096;  // job.fft: real parts, then imaginary parts kFft words on
const i32 kOne = 2147483647;  // kCos[0]
const u32 kSweep = 4;     // fewest groups for a twiddle-outer stage
// w: any; 1 (c = kCos[0], s = kCos[3072] = 0); +-i (c = kCos[1024] = 0); and
// either of the last two on inputs whose imaginary parts are 0. (The inverse
// keeps `any` for 1 and +-i: measured slower with the extra loop variants.)
enum Twiddle { any, one, quarter, real_one, real_quarter };
enum Part { whole, lower, real };    // outputs kept: all; x0 only; real parts only

template <bool Inverse>
static inline i32 sine_twiddle(u32 at) { return Inverse ? kCos[(at - 1024) & 4095] : -kCos[(at - 1024) & 4095]; }

// The butterflies of one stage at one twiddle (c, s): `count` of them, `span` apart,
// from p and p + half.
template <Twiddle Kind, Part Out>
static inline void butterflies(i32* p, u32 half, u32 span, u32 count, i32 c, i32 s) {
    i32* q = p + half;
    for (u32 k = 0; k < count; ++k, p += span, q += span) {
        const i32 ar = p[0], xr = q[0];
        if (Kind == real_one) {
            // Imaginary parts in and out are 0 ((0 + 0) >> 1), already in place.
            const i32 re = opxy::q31::multiply(xr, c);
            p[0] = (ar + re) >> 1;
            if (Out != lower) q[0] = (ar - re) >> 1;
            continue;
        }
        if (Kind == real_quarter) {
            // re = -(0 x s) = 0; im = xr s + 0 x c.
            const i32 im = opxy::q31::multiply(xr, s);
            p[0] = ar >> 1;
            p[kFft] = im >> 1;
            if (Out != lower) { q[0] = ar >> 1; q[kFft] = (-im) >> 1; }
            continue;
        }
        const i32 xi = q[kFft];
        const i32 re = Kind == one ? opxy::q31::multiply(xr, c)
                       : Kind == quarter ? -opxy::q31::multiply(xi, s)
                                         : opxy::q31::multiply(xr, c) - opxy::q31::multiply(xi, s);
        p[0] = (ar + re) >> 1;
        if (Out != lower) q[0] = (ar - re) >> 1;
        if (Out == real) continue;
        const i32 im = Kind == one ? opxy::q31::multiply(xi, c)
                       : Kind == quarter ? opxy::q31::multiply(xr, s)
                                         : opxy::q31::multiply(xr, s) + opxy::q31::multiply(xi, c);
        const i32 ai = p[kFft];
        p[kFft] = (ai + im) >> 1;
        if (Out != lower) q[kFft] = (ai - im) >> 1;
    }
}
// One group's butterflies j = 0..n - 1 from p and p + half, twiddle by twiddle:
// cosines from c, sines from s, both `step` apart (the sine's index wraps at
// 4096, so a caller splits the range there).
template <bool Inverse, Part Out>
static inline void sweep(i32* p, u32 half, u32 n, const i32* c, const i32* s, u32 step) {
    i32* q = p + half;
    for (u32 j = 0; j < n; ++j, ++p, ++q, c += step, s += step) {
        const i32 wc = *c, ws = Inverse ? *s : -*s;
        const i32 xr = q[0], xi = q[kFft];
        const i32 re = opxy::q31::multiply(xr, wc) - opxy::q31::multiply(xi, ws);
        const i32 ar = p[0];
        p[0] = (ar + re) >> 1;
        if (Out != lower) q[0] = (ar - re) >> 1;
        if (Out == real) continue;
        const i32 im = opxy::q31::multiply(xr, ws) + opxy::q31::multiply(xi, wc);
        const i32 ai = p[kFft];
        p[kFft] = (ai + im) >> 1;
        if (Out != lower) q[kFft] = (ai - im) >> 1;
    }
}
// Stage `stage` (span 2^stage) at twiddles first..last - 1. With many groups the
// twiddle is the outer loop; with few, each group sweeps its twiddles.
template <bool Inverse, Part Out>
static void stage_of(i32* x, u32 stage, u32 length, u32 first, u32 last) {
    const u32 half = 1u << (stage - 1), span = half << 1, step = 4096u >> stage, count = length >> stage;
    const u32 middle = (half + 1) >> 1;  // at = 1024: w = -i forward, i inverse
    if (count >= kSweep) {
        // In the forward transform the inputs of twiddles 0 and middle are real:
        // each group's DC and Nyquist outputs of the stage before (and the real
        // first-two-stage pass's), whose imaginary parts stay 0.
        for (u32 j = first, at = first * step; j < last; ++j, at += step) {
            if (!Inverse && j == 0) butterflies<real_one, Out>(x, half, span, count, kOne, 0);
            else if (!Inverse && j == middle) butterflies<real_quarter, Out>(x + j, half, span, count, 0, sine_twiddle<Inverse>(at));
            else butterflies<any, Out>(x + j, half, span, count, kCos[at], sine_twiddle<Inverse>(at));
        }
        return;
    }
    // sine(at) = +-kCos[(at - 1024) & 4095]: kCos + 3072 + at below at = 1024, kCos + at - 1024 from it.
    const u32 a = first < middle ? first : middle, b = last < middle ? last : middle;
    const u32 c = first > middle ? first : middle;
    for (u32 g = 0; g < length; g += span) {
        if (b > a) sweep<Inverse, Out>(x + g + a, half, b - a, kCos + a * step, kCos + 3072 + a * step, step);
        if (last > c) sweep<Inverse, Out>(x + g + c, half, last - c, kCos + c * step, kCos + c * step - 1024, step);
    }
}
// The forward FFT of job.cycle real samples (in bit-reversed order), harmonics
// 1..job.harmonics only.
static void forward(Preparation& job) {
    i32* x = job.fft;
    i32* y = x + kFft;
    const u32 length = job.cycle, top = job.harmonics;
    // Stages 1 and 2 of a real input in one pass. Their twiddles are 1 (kCos[0],
    // sine kCos[3072] = 0) and then 1 and -i (kCos[1024] = 0, sine -kCos[0]); with
    // every imaginary input 0, each product by an imaginary part or by 0 is 0 and
    // the imaginary parts stay (0 + 0) >> 1 = 0 until -i makes one.
    for (u32 i = 0; i < length; i += 4) {
        const i32 r1 = opxy::q31::multiply(x[i + 1], kOne), r3 = opxy::q31::multiply(x[i + 3], kOne);
        const i32 y0 = (x[i] + r1) >> 1, y1 = (x[i] - r1) >> 1, y2 = (x[i + 2] + r3) >> 1, y3 = (x[i + 2] - r3) >> 1;
        const i32 t = opxy::q31::multiply(y2, kOne), m = opxy::q31::multiply(y3, -kOne);
        x[i] = (y0 + t) >> 1; y[i] = 0;
        x[i + 1] = y1 >> 1; y[i + 1] = m >> 1;
        x[i + 2] = (y0 - t) >> 1; y[i + 2] = 0;
        x[i + 3] = y1 >> 1; y[i + 3] = (-m) >> 1;
    }
    for (u32 stage = 3; (1u << stage) <= length; ++stage) {
        const u32 half = 1u << (stage - 1);
        if (half > top) stage_of<false, lower>(x, stage, length, 1, top + 1);
        else stage_of<false, whole>(x, stage, length, 0, half);
    }
}
// The inverse FFT of 2^bits points (in bit-reversed order). Only the real parts
// of a level are read: the last stage computes no imaginary part.
static void inverse(Preparation& job, u32 bits) {
    i32* x = job.fft;
    const u32 length = 1u << bits;
    for (u32 stage = 1; stage < bits; ++stage) stage_of<true, whole>(x, stage, length, 0, 1u << (stage - 1));
    stage_of<true, real>(x, bits, length, 0, length >> 1);
}
// Spectrum of one source cycle. DC and the source's Nyquist are discarded.
static inline void spectrum(Preparation& job) {
    forward(job);
    // The real Fourier series uses -Im for its sine coefficient.
    for (u32 h = 1; h <= job.harmonics; ++h) job.fft[kFft + h] = -job.fft[kFft + h];
}

// Reconstruct one tapered level from the saved spectrum. Keep a common
// amplitude unit (mantissa * 128) across all mip lengths for joint normalization.
static inline void synthesize(Preparation& job, u32 level) {
    const u32 bits = kBits - level, length = 1u << bits, limit = length / 2 - 1;
    const u32 used = job.harmonics < limit ? job.harmonics : limit;
    const i16* taper = kTaper + kTaperAt[level];
    i32* x = job.fft;
    i32* y = x + kFft;
    for (u32 n = 0; n < length; ++n) x[n] = y[n] = 0;
    for (u32 h = 1; h <= used; ++h) {
        const i32 re = (job.mantissa[2 * h - 2] * taper[h - 1] + 16384) >> 15;
        const i32 im = (job.mantissa[2 * h - 1] * taper[h - 1] + 16384) >> 15;
        // Bins h and length - h, bit-reversed (length <= 256: one byte).
        const u32 i = kReversed[h] >> level, k = kReversed[length - h] >> level;
        x[i] = x[k] = re * 4096;
        y[i] = -im * 4096;
        y[k] = im * 4096;
    }
    inverse(job, bits);
    // FFT yields 2/length times the real series. Times length/2 and 128,
    // divided by the input's 4096 fractional scale: shift by bits - 6.
    const i32 shift = static_cast<i32>(bits) - 6;
    if (shift >= 0) {
        for (u32 n = 0; n < length; ++n) job.wave[n] = x[n] * (1 << shift);
    } else {
        for (u32 n = 0; n < length; ++n) job.wave[n] = x[n] >> -shift;
    }
}

// floor(numerator * 2^31 / denominator) for 0 <= numerator < denominator < 2^31, by long division.
static inline i32 ratio_q31(u32 numerator, u32 denominator) {
    u32 quotient = 0, remainder = numerator;
    for (u32 bit = 0; bit < 31; ++bit) {
        remainder <<= 1;
        quotient <<= 1;
        if (remainder >= denominator) {
            remainder -= denominator;
            quotient |= 1;
        }
    }
    return static_cast<i32>(quotient);
}

u32 analysis_words(const opxy::SampleView& sample) {
    const u32 kept = sample.data ? kept_of(sample.frames, cycle_of(sample)) : 0;
    return kept ? bank_words(kept) : 0;
}

bool prepare_begin(Preparation& job, const opxy::SampleView& sample, u32* storage, u32 words) {
    job.sample = sample;
    job.storage = storage;
    job.cycle = sample.data ? cycle_of(sample) : 0;
    job.count = job.cycle ? sample.frames / job.cycle : 0;
    job.kept = kept_of(sample.frames, job.cycle);
    job.loaded = 0;
    job.harmonics = job.cycle / 2 - 1 < kHarmonics ? job.cycle / 2 - 1 : kHarmonics;
    job.pass = job.done = 0;
    job.bits = 0;
    while ((1u << job.bits) < job.cycle) ++job.bits;
    job.unit = job.kept ? sample.frames / (3 * job.kept) : 0;
    return storage && job.kept && job.cycle <= 4096 && (sample.channels == 1 || sample.channels == 2) &&
           words >= bank_words(job.kept);
}

// Pass 0, one frame: its spectrum, stored as 16-bit mantissas with an exponent
// in its level-0 slot, and the largest sample any of its levels will have.
static inline void spectrum_step(Preparation& job) {
    const u32 f = job.done;
    spectrum(job);
    i32 largest = 0;
    for (u32 h = 1; h <= job.harmonics; ++h) {
        const i32 a = job.fft[h] < 0 ? -job.fft[h] : job.fft[h], b = job.fft[kFft + h] < 0 ? -job.fft[kFft + h] : job.fft[kFft + h];
        if (a > largest) largest = a;
        if (b > largest) largest = b;
    }
    // The exponent that puts the largest coefficient in 16384..32767.
    i32 e = 0;
    if (largest) {
        u32 magnitude = static_cast<u32>(largest);
        while (magnitude > 32767) { magnitude >>= 1; ++e; }
        while (e > -16 && magnitude <= 16383) { magnitude <<= 1; --e; }
    }
    job.exponent[f] = e;
    i16* slot = frame_slot(job, f);
    for (u32 h = 1; h <= job.harmonics; ++h) {
        i32 a = job.fft[h], b = job.fft[kFft + h];
        if (e > 0) {
            a = (a + (1 << (e - 1))) >> e;
            b = (b + (1 << (e - 1))) >> e;
        } else {
            a *= 1 << -e;
            b *= 1 << -e;
        }
        slot[2 * h - 2] = job.mantissa[2 * h - 2] = static_cast<i16>(clamp16(a));
        slot[2 * h - 1] = job.mantissa[2 * h - 1] = static_cast<i16>(clamp16(b));
    }
    i32 peak = 0;
    for (u32 level = 0; level < kLevels; ++level) {
        synthesize(job, level);
        for (u32 n = 0; n < (kLength >> level); ++n) {
            const i32 v = job.wave[n] < 0 ? -job.wave[n] : job.wave[n];
            if (v > peak) peak = v;
        }
    }
    job.peak[f] = peak;
}

// Between the passes: the table's peak in the units of its largest exponent,
// and the gain that takes it to kPeak.
static inline void normalize(Preparation& job) {
    i32 top = -64;
    for (u32 f = 0; f < job.kept; ++f)
        if (job.peak[f] && job.exponent[f] > top) top = job.exponent[f];
    u32 peak = 0;
    for (u32 f = 0; f < job.kept; ++f) {
        if (!job.peak[f]) continue;
        const i32 d = top - job.exponent[f];
        const u32 v = d >= 31 ? 0u : static_cast<u32>(job.peak[f]) >> d;
        if (v > peak) peak = v;
    }
    job.top = top;
    job.gain = job.shift = 0;
    if (!peak) return;  // silence stays silent
    // gain = kPeak 2^shift / peak (Q31, below 1); output = round(sample x gain / 2^(shift + d)).
    i32 shift = 0;
    while (shift < 15 && (static_cast<u32>(kPeak) << (shift + 1)) < peak) ++shift;
    const u32 numerator = static_cast<u32>(kPeak) << shift;
    job.gain = numerator < peak ? ratio_q31(numerator, peak) : 0x7fffffff;
    job.shift = shift;
}

// Pass 1, one frame: every level at the table's gain, into its place.
static inline void synthesis_step(Preparation& job) {
    const u32 f = job.done;
    i16* slot = frame_slot(job, f);
    for (u32 i = 0; i < 2 * job.harmonics; ++i) job.mantissa[i] = slot[i];
    const i32 d = job.top - job.exponent[f];
    const i32 s = job.shift + d;  // >= 0
    const i32 gain = job.gain && s < 31 ? job.gain : 0, round = s > 0 ? 1 << (s - 1) : 0;
    i16* samples = reinterpret_cast<i16*>(job.storage + kHeaderWords);
    u32 at = 0;  // the level's first sample
    for (u32 level = 0; level < kLevels; ++level) {
        const u32 length = kLength >> level;
        i16* out = samples + at + f * length;
        if (!gain) {
            for (u32 n = 0; n < length; ++n) out[n] = 0;  // silent: nothing to synthesize
        } else {
            synthesize(job, level);
            for (u32 n = 0; n < length; ++n) {
                const i32 v = (opxy::q31::multiply(job.wave[n], gain) + round) >> s;
                out[n] = static_cast<i16>(opxy::dsp::clamp(v, -32767, 32767));
            }
        }
        at += job.kept * length;
    }
}

// The next `take` samples of the cycle at `source` (always inside the sample), as
// mono_at reads them, into their bit-reversed slots: within a run of 256 the
// reversed index is one kReversed byte above the run's own.
static inline void load(Preparation& job, u32 source, u32 take) {
    const u32 down = 16 - job.bits, channels = job.sample.channels;
    const i16* in = job.sample.data + (source + job.loaded) * channels;
    i32* x = job.fft;
    u32 at = job.loaded;
    job.loaded += take;
    while (take) {
        const u32 low = at & 255, run = take < 256 - low ? take : 256 - low;
        const u32 high = kReversed[(at >> 8) & 255];
        const u8* reverse = kReversed + low;
        if (channels == 2) {
            for (u32 i = 0; i < run; ++i, in += 2)
                x[((static_cast<u32>(reverse[i]) << 8) | high) >> down] = ((static_cast<i32>(in[0]) + in[1]) >> 1) * 4096;
        } else {
            for (u32 i = 0; i < run; ++i, ++in) x[((static_cast<u32>(reverse[i]) << 8) | high) >> down] = in[0] * 4096;
        }
        at += run;
        take -= run;
    }
}

opxy::PrepareStatus prepare_step(Preparation& job, u32 frames, u32& cursor) {
    if (job.pass == 0) {
        const u32 source = source_of(job.done, job.count, job.kept) * job.cycle;
        const u32 remaining = job.cycle - job.loaded, take = frames < remaining ? frames : remaining;
        load(job, source, take);
        if (job.loaded < job.cycle) return opxy::prepare_running;
        spectrum_step(job);
        job.loaded = 0;
        if (++job.done == job.kept) {
            normalize(job);
            job.pass = 1;
            job.done = 0;
        }
    } else if (job.done < job.kept) {
        // Synthesis reads no source frames; two frames a step keep each step short.
        for (u32 k = 0; k < 2 && job.done < job.kept; ++k) {
            synthesis_step(job);
            ++job.done;
        }
    }
    // Progress over both passes (spectra cost about twice as much), in source frames.
    const u32 units = job.pass == 0 ? 2 * job.done : 2 * job.kept + job.done;
    cursor = units * job.unit;
    return job.pass == 1 && job.done == job.kept ? opxy::prepare_done : opxy::prepare_running;
}

bool prepared(const Preparation& job, opxy::SampleAnalysis& out) {
    if (job.pass != 1 || job.done != job.kept) return false;
    u32* words = job.storage;
    words[0] = wavestack::kMagic;
    words[1] = wavestack::kVersion | (1u << 16);
    TableRecord& record = *reinterpret_cast<TableRecord*>(words + 2);
    for (u32 i = 0; i < 16; ++i) record.name[i] = 0;
    for (u32 i = 0; i < 6; ++i) record.label[i] = 0;
    const char name[] = "Table";
    for (u32 i = 0; i < 5; ++i) record.name[i] = record.label[i] = name[i];
    record.bits = kBits;
    record.levels = kLevels;
    record.frames = static_cast<wavestack::u16>(job.kept);
    record.warp = wavestack::sync;
    record.flags = 0;
    record.offset = 4 * kHeaderWords;
    out.sample = job.sample;
    out.words = words;
    out.word_count = bank_words(job.kept);
    out.info = job.cycle | (job.count << 16);  // source frame size and frames
    return true;
}

}
