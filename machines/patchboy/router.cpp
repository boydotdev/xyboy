#include "router.h"

// The router (SDK router service, on the GUI): each key the track receives
// becomes its chord, voiced and led from the one before, placed on tracks by
// Split and rolled by Strum. Holding Shift programs a key Maestro-style: press
// the key, play the chord's notes, release the key. A key released with no
// notes added goes back to the set's chord.
namespace patchboy {
RouterState router_state;

namespace {
// The key's chord voiced (its captured chord, else the set's, led from
// `previous`), ascending; sets `root` to its root's pitch class.
u32 voiced_chord(const Custom& custom, const i32* previous, u32 prev_count, i32 key, const Settings& s, i32* voiced, u32& root) {
    u32 n = 0;
    root = pitch_class(key);
    if (custom.count) {
        for (u32 i = 0; i < custom.count; ++i) {
            const i32 p = key + custom.offsets[i];
            if (p >= 0 && p <= 127) voiced[n++] = p;
        }
        if (n) root = pitch_class(voiced[0]);
    }
    if (!n) n = lead(chord_for(pitch_class(key), s), key, s, previous, prev_count, voiced);
    return n;
}
}

u32 chord_notes(TrackState& t, i32 key, const Settings& s, Placed* out, bool commit) {
    i32 voiced[kTones];
    u32 root;
    const u32 n = voiced_chord(t.custom[pitch_class(key)], t.previous, t.prev_count, key, s, voiced, root);
    if (commit) {
        for (u32 i = 0; i < t.prev_count; ++i) t.before[i] = t.previous[i];
        t.before_count = t.prev_count;
        for (u32 i = 0; i < n; ++i) t.previous[i] = voiced[i];
        t.prev_count = n;
    }
    return place(voiced, n, bass(root, key), s, out);
}

u32 plain_chord_notes(const Custom& custom, i32 key, const Settings& s, Placed* out) {
    i32 voiced[kTones];
    u32 root;
    const u32 n = voiced_chord(custom, nullptr, 0, key, s, voiced, root);
    return place(voiced, n, bass(root, key), s, out);
}

namespace {
TrackState* track_state(u32 track) { return track < kRouterTracks ? &router_state.tracks[track] : nullptr; }
// A held note heard while capturing, on Out.
void audition(const opxy::RouteKey& key, const Settings& s, opxy::RouteChord& chord) {
    chord.notes[0] = opxy::RouteNote{static_cast<u8>(s.out), static_cast<u8>(key.key), 0, 0, 0};
    chord.count = 1;
}
}

void route_press(const opxy::RouteKey& key, opxy::RouteChord& chord) {
    TrackState* t = track_state(key.track);
    if (!t) return;
    const Settings s = settings(key.parameters);
    if (t->capturing) {
        // Every note after the programmed key joins its chord.
        if (t->captured < kTones) {
            const i32 offset = static_cast<i32>(key.key) - static_cast<i32>(t->target);
            if (offset >= -36 && offset <= 48) t->notes[t->captured++] = static_cast<signed char>(offset);
        }
        audition(key, s, chord);
        return;
    }
    if (key.shift && key.live) {
        t->capturing = 1;
        t->target = static_cast<u8>(key.key);
        t->captured = 0;
        audition(key, s, chord);
        return;
    }
    Placed placed[kNotes];
    const u32 count = chord_notes(*t, static_cast<i32>(key.key), s, placed, true);
    Played& last = t->last;
    last.valid = 1;
    last.key = static_cast<u8>(key.key);
    last.custom = t->custom[pitch_class(key.key)].count != 0;
    last.count = 0;
    for (u32 i = 0; i < count && chord.count < opxy::route_notes; ++i) {
        if (placed[i].pitch < 0 || placed[i].pitch > 127 || placed[i].track >= kOuts) continue;
        opxy::RouteNote& r = chord.notes[chord.count++];
        r.track = static_cast<u8>(placed[i].track);
        r.pitch = static_cast<u8>(placed[i].pitch);
        r.velocity = 0;
        r.reserved = 0;
        r.delay_ms = placed[i].order * s.strum_ms;
        last.pitch[last.count] = r.pitch;
        last.track[last.count++] = r.track;
    }
    ++t->serial;
}

void route_release(const opxy::RouteKey& key) {
    TrackState* t = track_state(key.track);
    if (!t || !t->capturing || key.key != t->target) return;
    // The programmed key's chord, lowest first; none added clears it.
    Custom& c = t->custom[key.key % 12];
    i32 notes[kTones];
    for (u32 i = 0; i < t->captured; ++i) notes[i] = t->notes[i];
    sort(notes, t->captured);
    c.count = 0;
    for (u32 i = 0; i < t->captured; ++i) {
        if (i && notes[i] == notes[i - 1]) continue;
        c.offsets[c.count++] = static_cast<signed char>(notes[i]);
    }
    t->capturing = 0;
    t->prev_count = 0;
    ++t->serial;
    ++t->custom_serial;
}
}
