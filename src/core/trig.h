// The game's integer sine/cosine: a 256-step circle, values scaled by 256
// (0x821DD5C8 sin, 0x821DD5E0 cos; the table at 0x8202B878, worked out here by its formula).
#pragma once
#include <cstdint>

namespace core {

extern const int16_t* const kSinTable;   // 256 values
inline int32_t isin(int32_t a) { return kSinTable[a & 255]; }
inline int32_t icos(int32_t a) { return kSinTable[(a + 64) & 255]; }

// 0x821DD5F8: the angle (0..255) of (dx, dy): |(dy << 8) / dx| looked up in a tangent table
// (0x8202BA78), then mirrored into the right quadrant. dx == 0 gives the steepest entry.
int32_t iatan2(int32_t dx, int32_t dy);

}  // namespace core
