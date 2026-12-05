#include "core.h"

namespace patchboy {
namespace {
// Phase steps for MIDI notes 120..131 at 44.1 kHz; lower octaves halve them.
const u32 kTopOctave[12] = {815363807u, 863847862u, 915214929u, 969636441u, 1027294024u, 1088380105u,
                            1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};
u32 note_increment(i32 note) {
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    const i32 octave = (note * 43) >> 9;  // note / 12 for 0..127
    return kTopOctave[note - 12 * octave] >> (10 - octave);
}
// The note nearest a phase step, within half a semitone: the highest note
// whose step is at most increment + increment / 34, else 0. Steps rise
// strictly with the note, so that is a binary search.
i32 note_of(u32 increment) {
    const u32 limit = increment + increment / 34;
    i32 low = 0, high = 128;  // notes below `low` qualify, from `high` on none do
    while (low < high) {
        const i32 middle = (low + high) >> 1;
        if (note_increment(middle) <= limit) low = middle + 1;
        else high = middle;
    }
    return low ? low - 1 : 0;
}
const u32 kFadeStep = 4096 / 220;  // a 5 ms fade-in
// triangle * level as a 16 x 16 multiply: the triangle is within 16 bits and
// the level at most 4096 + 17.
i32 product(i32 triangle, u32 level) { return static_cast<opxy::i16>(triangle) * static_cast<opxy::i16>(level); }
// A soft triangle, +-2^15 (times a level of 2^12: 2^27 per note).
i32 triangle(u32 phase) {
    const i32 s = static_cast<i32>(phase);
    return ((s ^ (s >> 31)) - 0x40000000) >> 15;  // +-2^30, then >> 15
}
}

// Adds note i's block to the output: the strum's wait, then the fade-in (the
// level steps after each frame until it reaches 4096), then the held level.
// Counted loops, so each is a hardware loop: the fade runs
// ceil((4096 - level) / 18) frames ((x + 17) * 3641 >> 16, exact to 4096). Not
// inlined into render, whose note loop would otherwise take a loop counter.
__attribute__((noinline)) void add_note(Voice& voice, u32 i, i32* __restrict output) {
    u32 phase = voice.phase[i], level = voice.level[i], wait = voice.wait[i];
    const u32 step = voice.increment[i];
    const u32 skip = wait < opxy::block_frames ? wait : opxy::block_frames;
    wait -= skip;
    i32* out = output + skip;
    u32 left = opxy::block_frames - skip;
    const u32 fading = level < 4096 ? (4096 - level + 17) * 3641 >> 16 : 0;
    const u32 fade = fading < left ? fading : left;
    left -= fade;
    for (u32 n = 0; n < fade; ++n) {
        out[n] += product(triangle(phase), level);
        phase += step;
        level += kFadeStep;
    }
    out += fade;
    for (u32 n = 0; n < left; ++n) {
        out[n] += product(triangle(phase), level);
        phase += step;
    }
    voice.phase[i] = phase;
    voice.level[i] = level > 4096 ? 4096 : level;
    voice.wait[i] = wait;
}

void initialize(Voice& voice, Shared&, opxy::u32) { voice.count = 0; voice.started = 0; }
void start(Voice& voice, Shared&, opxy::u32) { voice.count = 0; voice.started = 0; }
void destroy(Voice&, Shared&, opxy::u32) {}

void render(Voice& voice, Shared& shared, opxy::u32, opxy::Output output, opxy::Parameters parameters,
            opxy::Pitch pitch) {
    if (!voice.started) {
        voice.started = 1;
        const Settings s = settings(parameters);
        Placed placed[kNotes];
        const u32 count = chord_notes(shared.leading, note_of(pitch[0]), s, placed, true);
        for (u32 i = 0; i < count; ++i) {
            voice.phase[i] = 0;
            voice.increment[i] = note_increment(placed[i].pitch);
            // order * strum_ms * 441 / 10 = 44 k + k / 10 for k = order * strum_ms (<= 7 * 90).
            const u32 k = placed[i].order * s.strum_ms;
            voice.wait[i] = k <= 720 ? 44 * k + ((k * 205) >> 11) : k * 441 / 10;
            voice.level[i] = 0;
        }
        voice.count = count;
    }
    for (u32 f = 0; f < opxy::block_frames; ++f) output[f] = 0;
    for (u32 i = 0; i < voice.count; ++i) add_note(voice, i, output);
}
}
