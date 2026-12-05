#pragma once
#include <opxy/types.hpp>
#include <opxy/dsp.hpp>

// Wavestack's tables live in two banks of the same format: the factory bank
// (factory.cpp) and the user bank (user.cpp, empty here; the builder links
// imported Serum tables in its place). The format is the SDK importer's,
// tooling/wavetable.py: a header, 32-byte table records, then each table's
// int16 frames, level by level, every level half as long as the one before
// with half the harmonics.
namespace wavestack {
using opxy::i16;
using opxy::i32;
using opxy::u16;
using opxy::u32;
using opxy::u8;

// a x b for 16-bit values: one single-cycle 16 x 16 multiply on the Blackfin. Through
// u16 first: when GCC can prove an operand's range it drops a plain (i16)'s
// sign-extension and widens the product to the three-cycle 32-bit multiply.
inline i32 mul16(i32 a, i32 b) { return opxy::dsp::mul16(a, b); }
inline i32 min32(i32 a, i32 b) { return opxy::dsp::min(a, b); }
inline i32 max32(i32 a, i32 b) { return opxy::dsp::max(a, b); }
// a x b modulo 2^32 in one cycle (GCC's own 32 x 32 multiply takes three).
inline i32 mul32(i32 a, i32 b) { return opxy::dsp::mul32(a, b); }

struct TableRecord {
    char name[16];    // NUL-padded, at most 15 characters
    char label[6];    // NUL-padded, at most 5: the Table knob's header value
    u8 bits;          // log2 of level 0's frame length, 6..11
    u8 levels;        // bits - 2: down to 8-sample frames
    u16 frames;       // 1..256
    u8 warp;          // the table's warp mode (Warp)
    u8 flags;
    u32 offset;       // bytes from the bank start to the samples
};
static_assert(sizeof(TableRecord) == 32, "Table record layout (tooling/wavetable.py)");

// The Warp knob's per-table mode, in the importer's order (WARP_MODES).
enum Warp : u32 { bend, sync, formant, pwm, mirror, asym, flip, quantize, fm, fold, kWarpModes };

const u32 kMagic = 0x4b545357u;  // 'WSTK'
const u32 kVersion = 1;
// The Table knob's travel holds 16 slots; past the last table it wraps round.
const u32 kSlots = 16;
// Imported tables the user bank holds: the slots the eight factory tables leave.
const u32 kUserTables = 8;

extern const u32 factory_bank[];
extern const u32 user_bank[];

inline u32 bank_count(const u32* bank) {
    return bank[0] == kMagic && (bank[1] & 0xffffu) == kVersion ? bank[1] >> 16 : 0;
}
inline const TableRecord* bank_records(const u32* bank) { return reinterpret_cast<const TableRecord*>(bank + 2); }
inline bool usable(const TableRecord& r) {
    return r.bits >= 6 && r.bits <= 11 && r.levels == r.bits - 2 && r.frames >= 1 && r.frames <= 256 &&
           r.warp < kWarpModes && !(r.offset & 3u);
}

struct Table {
    const TableRecord* record;
    const i16* samples;  // level 0, frame 0
    u32 index;           // across both banks: factory first
};

inline u32 table_count() {
    u32 count = bank_count(factory_bank) + bank_count(user_bank);
    return count > kSlots ? kSlots : count;
}

inline Table table_at(u32 index) {
    const u32 factory = bank_count(factory_bank);
    const u32* bank = index < factory ? factory_bank : user_bank;
    const u32 local = index < factory ? index : index - factory;
    const TableRecord* record = bank_records(bank) + local;
    if (!usable(*record)) {  // a damaged user table plays the first factory table
        bank = factory_bank;
        record = bank_records(bank);
        index = 0;
    }
    const Table table = {record, reinterpret_cast<const i16*>(reinterpret_cast<const u8*>(bank) + record->offset),
                         index};
    return table;
}

// The Table control (Q31 0..1) as a table: slot = control * 16, wrapping past the
// last table, so adding user tables never moves a factory table.
inline Table table_for(i32 control) {
    u32 index = control <= 0 ? 0 : static_cast<u32>(control) >> 27;
    const u32 count = table_count();
    while (index >= count) index -= count;
    return table_at(index);
}

// Position (the control, Q31 0..1) as the voice reads it: Q16 frames, 0 .. frames - 1,
// a pair of neighbouring frames and their crossfade.
inline u32 position_of(i32 control, const TableRecord& r) {
    const u32 knob = control < 0 ? 0u : static_cast<u32>(control) >> 15;
    return knob * (r.frames - 1u);
}

// Samples before level `level` of a table: frames * (N + N/2 + ... ) for N = 2^bits.
inline u32 level_start(const TableRecord& r, u32 level) {
    const u32 n = 1u << r.bits;
    return 2u * r.frames * (n - (n >> level));
}
inline const i16* frame_at(const Table& t, u32 level, u32 frame) {
    return t.samples + level_start(*t.record, level) + frame * ((1u << t.record->bits) >> level);
}
}
