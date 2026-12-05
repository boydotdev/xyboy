#pragma once
#include <opxy/draw.hpp>

namespace patchboy {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
// Paths 0..3: the voice-leading lines, from the last chord's voices to this
// one's. Then per key column (12) its chord's dots, bass first (7 each), then
// the twelve keys.
const unsigned kLines = 4, kLinePoints = 8, kDotsPerKey = 7;
const unsigned kFirstDot = kLines, kFirstKey = kFirstDot + 12 * kDotsPerKey, kNodeCount = kFirstKey + 12;
using Frame = opxy::draw::Frame<kLines, kLinePoints, kNodeCount, 4, 10>;
struct DisplayState {
    opxy::u32 key;          // the lines' geometry key
    opxy::u32 track;
    opxy::u32 serial;       // the router's key count when the lines were drawn
    opxy::u32 initialized;
    // The key map, kept between frames: it changes only with the settings
    // that shape a plain chord, the track or its captures (map_tag).
    opxy::u32 map_tag[3];
    opxy::u8 dots[12];                // each column's dot count
    opxy::u8 dot_y[12][kDotsPerKey];  // pixels above the bass row / 3
    opxy::u8 dot_shade[12][kDotsPerKey];
    opxy::u8 dot_order[12][kDotsPerKey];  // its place in the strum
    // The played key's gesture: ms since the key (its column springs open, each
    // dot at its strum time) and since its release (the column eases back).
    opxy::u32 press_ms, release_ms;
    opxy::u32 seen_serial;
    opxy::u8 holding, released, pad[2];
};
}
