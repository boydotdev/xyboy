// Wavefile: Wavestack's voice and screen for a wavetable chosen on the OP-XY.
// The track's sample (Shift + [Sample], as on a sampler) is a Serum, Vital,
// WaveEdit or Surge .wav; the SDK's file worker turns it into a one-table
// Wavestack bank on each chip (convert.h), and every voice plays that bank with
// Wavestack's own voice code (voice.h): Position, Warp, Unison, the filter LFO
// and the sub, exactly as Wavestack plays a factory table. Mode (control 0)
// picks the warp mode, which a file can't carry. Until the table is ready, or
// if the file is not a table, the voices are silent.
#include <opxy/sample.hpp>
#include <opxy/sample_analysis.hpp>
#include <opxy/sample_engine.hpp>
#include "voice.h"
#include "convert.h"

namespace wavefile {
struct Voice {
    wavestack::Voice voice;
    const u32* words;  // the analysis last played, to start afresh on another
};

// Unison's random start phases: a fresh sequence for every note a pool voice takes.
static u32 seeds;

void initialize(Voice& voice, const opxy::SampleView&) {
    seeds = seeds * 2654435761u + 0x9e3779b9u;
    wavestack::reset_voice(voice.voice, seeds | 1u);
    voice.words = nullptr;
}
void start(Voice& voice) { wavestack::start_voice(voice.voice); }

// Controls: Mode, Position, Warp, Unison; alternates LFO, Rate, Depth, Start (Wavestack's).
void render_sample(Voice& voice, const opxy::SampleBlock& block) {
    wavestack::Table table;
    TableRecord record;
    if (!table_of(block.analysis, mode_of(block.parameters[0]), table, record)) {
        for (unsigned i = 0; i < opxy::block_frames; ++i) block.output[i] = 0;
        voice.words = nullptr;
        voice.voice.mixed_frames = 0xffffffffu;
        return;
    }
    if (block.analysis->words != voice.words) {
        voice.words = block.analysis->words;
        voice.voice.mixed_frames = 0xffffffffu;  // another table: mix its frames afresh
    }
    wavestack::render_table(voice.voice, table, block.output, block.parameters, block.pitch);
}
}
