#include "voice.h"

// Wavestack: the voice (voice.h) playing the factory and user banks (bank.h).
namespace wavestack {
inline void initialize(Voice& voice, Shared&, u32 owner) { reset_voice(voice, owner * 2654435761u | 1u); }
inline void start(Voice& voice, Shared&, u32) { start_voice(voice); }
inline void destroy(Voice&, Shared&, u32) {}

// Controls: Table, Position, Warp, Unison; alternates Mode, Rate, Depth, Start (lfo.h).
void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters, opxy::Pitch pitch) {
    render_table(voice, table_for(parameters[0]), output, parameters, pitch);
}
}
