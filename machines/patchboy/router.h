#pragma once
#include <opxy/router.hpp>
#include "harmony.h"

// Patchboy's router state, on the GUI: per track the chord it played last
// (voice leading starts from it, the screen draws it), its per-key captured
// chords, and a capture in progress. Zeroed at startup; captures last until
// power off (docs/patchboy-feasibility.md: persistence).
namespace patchboy {
const u32 kRouterTracks = 8;

// A captured chord: its notes relative to the key that holds it, lowest first.
struct Custom {
    u8 count;
    signed char offsets[kTones];
};
struct Played {
    u8 valid, key, count, custom;
    u8 pitch[kNotes], track[kNotes];
};
struct TrackState {
    i32 previous[kTones];    // the last voiced chord, for leading
    u32 prev_count;
    i32 before[kTones];      // the one before it, for the screen's leading lines
    u32 before_count;
    Played last;             // what the last key played, for the screen
    u32 serial;              // counts keys played, for the screen
    u32 custom_serial;       // counts capture changes, for the screen's key map
    u8 capturing, target, captured;  // Shift held: the key being programmed and notes taken
    signed char notes[kTones];
    Custom custom[kKeys];    // by pitch class; count 0 plays the set's chord
};
struct RouterState { TrackState tracks[kRouterTracks]; };
extern RouterState router_state;

// What a key plays on a track now: the notes placed on their tracks, in strum
// order. Updates the track's leading state when `commit` is set.
u32 chord_notes(TrackState& t, i32 key, const Settings& s, Placed* out, bool commit);
// chord_notes for a track with no chord before and only this key's capture,
// without committing: what the key plays by itself.
u32 plain_chord_notes(const Custom& custom, i32 key, const Settings& s, Placed* out);
}
