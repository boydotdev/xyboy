// The user bank: empty, with room for the records of eight imported tables.
// Imported Serum/Vital/WaveEdit tables replace this object at build time, and
// the builder's browser preview writes their records into this space (see
// README.md, "Importer interface"). With none, the Table knob holds only the
// factory tables. Keep it a single u32 array: header + 8 records of 8 words.
#include "bank.h"

namespace wavestack {
const u32 user_bank[2 + kUserTables * 8] = {kMagic, kVersion};
}
