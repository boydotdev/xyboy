#include "screen.h"

// Wavestack's screen (screen.h) for the table the Table control picks from the
// factory and user banks.
namespace wavestack {
inline void display_reset(DisplayState& state) { reset_screen(state); }

void display(DisplayState& state, const opxy::draw::Input& input, Frame& frame) {
    draw(state, input, table_for(input.slots[0]), nullptr, nullptr, frame);
}
}
