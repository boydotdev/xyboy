#include "display.h"
#include "screen.h"
#include "table.h"

// Wavefile's screen: Wavestack's flipbook (screen.h) drawn from the table the
// GUI chip prepared from the track's file, the same bank the voices read, named
// by the file. Before there is one it says why, over a flat cycle (what the
// voices play then: silence).
namespace wavefile {
namespace {
// A table of one silent 64-sample frame (bits 6, four levels), for the states with
// no prepared table: the flipbook draws a flat cycle on its floor.
struct Silent {
    TableRecord record;
    i16 samples[64 + 32 + 16 + 8];
};
const Silent kSilent = {{{'T', 'a', 'b', 'l', 'e'}, {0}, 6, 4, 1, wavestack::sync, 0, 0}, {0}};

void name_of(char* out, const char* name, const char* otherwise) {
    u32 n = 0;
    for (const char* text = name && name[0] ? name : otherwise; n < 23 && text[n]; ++n) out[n] = text[n];
    out[n] = 0;
}
}

inline void display_reset(DisplayState& state) { wavestack::reset_screen(state); }

void display(DisplayState& state, const opxy::draw::Input& input, const opxy::draw::SampleInput& sample,
             Frame& frame) {
    const u32 mode = mode_of(input.slots[0]);
    wavestack::Table table;
    TableRecord record;
    char name[24];
    const char* detail = nullptr;
    if (sample.status == opxy::draw::sample_ready && table_of(&sample.analysis, mode, table, record)) {
        table.index = sample.serial;  // a newly loaded table riffles in
        name_of(name, sample.name, "TABLE");
    } else {
        record = kSilent.record;
        record.warp = static_cast<u8>(mode);
        for (u32 i = 0; i < 5 && kModeLabels[mode][i]; ++i) record.label[i] = kModeLabels[mode][i];
        table.record = &record;
        table.samples = kSilent.samples;
        table.index = 0xfffffff0u | sample.status;
        if (sample.status == opxy::draw::sample_none) {
            name_of(name, nullptr, "NO TABLE");
            detail = "SHIFT+SAMPLE LOADS ONE";
        } else if (sample.status == opxy::draw::sample_pending) {
            name_of(name, sample.name, "TABLE");
            detail = "LOADING";
        } else {
            // Declined (not whole 2048/256-sample frames), over the shared memory, or a failed load.
            name_of(name, sample.name, "THIS FILE");
            detail = "NOT A TABLE / NO ROOM";
        }
    }
    if (table.samples != kSilent.samples) {
        wavestack::draw(state, input, table, name, detail, frame);
        return;
    }
    // No table: the voices are silent, so the flat cycle holds still through notes (no
    // strike, nothing held). The note count is still followed, so a table that loads
    // later doesn't take the notes played meanwhile for a new one.
    opxy::draw::Input quiet = input;
    quiet.held_notes = 0;
    quiet.note_serial = state.serial;
    wavestack::draw(state, quiet, table, name, detail, frame);
    state.serial = input.note_serial;
}
}
