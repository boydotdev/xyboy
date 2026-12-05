#pragma once
#include <opxy/sample_analysis.hpp>
#include "bank.h"

// What Wavefile's voices and screen read: the one-table bank its preparation
// (convert.h) leaves in the sample's analysis, and the Mode control that picks
// the warp mode a file can't carry.
namespace wavefile {
using wavestack::i16;
using wavestack::i32;
using wavestack::u32;
using wavestack::u8;
using wavestack::TableRecord;

const u32 kBits = 8;                         // level 0: 256 samples, 127 harmonics
const u32 kLevels = kBits - 2;               // 256, 128, 64, 32, 16, 8
const u32 kLength = 1u << kBits;
const u32 kHarmonics = kLength / 2 - 1;
const u32 kFrameSamples = 2 * kLength - 8;   // a frame's samples over all levels: 504
const u32 kMaxFrames = 64;                   // the importer's default
const u32 kHeaderWords = 2 + 8;              // the bank header and its one record

// Mode (control 0, an enum of the ten warp modes in the importer's order): the
// label's bucket, floor((word >> 16) x 10 / 32768).
static inline u32 mode_of(i32 control) {
    const u32 knob = control < 0 ? 0u : static_cast<u32>(control) >> 16;
    const u32 mode = knob * wavestack::kWarpModes >> 15;
    return mode < wavestack::kWarpModes ? mode : wavestack::kWarpModes - 1;
}
// Its header: the mode in a word that fits the header slot (<= 54 px), as the
// definition's labels: skew is asym (52.9 px; "asym" 54.2 was cut to "asy"), step is
// quantize (44.1 px; "quant" 58.1 was cut to "quan").
const char* const kModeLabels[wavestack::kWarpModes] = {"bend", "sync", "form", "pwm", "mirr",
                                                        "skew", "flip", "step", "fm", "fold"};

// The prepared table with the warp mode `mode`, or false. `record` receives a
// copy of the bank's record (its label the mode's), which `table` then points to.
static inline bool table_of(const opxy::SampleAnalysis* analysis, u32 mode, wavestack::Table& table, TableRecord& record) {
    if (!analysis || !analysis->words || analysis->word_count < kHeaderWords) return false;
    const u32* words = analysis->words;
    if (wavestack::bank_count(words) != 1) return false;
    const TableRecord& r = *wavestack::bank_records(words);
    if (!wavestack::usable(r) || r.offset != 4 * kHeaderWords) return false;
    const u32 bytes = 2u * r.frames * ((2u << r.bits) - 8u);  // every level, down to 8 samples
    if (analysis->word_count < kHeaderWords + bytes / 4) return false;
    record = r;
    record.warp = static_cast<u8>(mode);
    for (u32 i = 0; i < 6; ++i) record.label[i] = 0;
    for (u32 i = 0; i < 5 && kModeLabels[mode][i]; ++i) record.label[i] = kModeLabels[mode][i];
    table.record = &record;
    table.samples = reinterpret_cast<const i16*>(words + kHeaderWords);
    table.index = 0;
    return true;
}
}
