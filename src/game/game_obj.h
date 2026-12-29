// The game object (0x8256D7D8; 0x8222D7A8 passes it to the scene loop) as its big-endian image: the
// scene (+0), its frames (+4), the menus' cursors, the records and unlocks (+0x9D0..: the save), the
// gene (+0x9A0 level, +0x9A8 points), the results' old bests (+0x1D40..), the mode bytes (+0x1E2C music,
// +0x1E2D challenge). The stage at +0x28 is the port's own game::Stage (its +0x10..+0x33 the score globals).
#pragma once
#include <cstdint>
#include <cstring>

namespace game {

struct GameObj {
    static constexpr uint32_t kBase = 0x8256D7D8, kSize = 0x1E40;
    uint8_t m[kSize] = {};
    int32_t i32(uint32_t o) const { return int32_t(uint32_t(m[o]) << 24 | uint32_t(m[o + 1]) << 16 | uint32_t(m[o + 2]) << 8 | m[o + 3]); }
    uint32_t u32(uint32_t o) const { return uint32_t(i32(o)); }
    int64_t i64(uint32_t o) const { return int64_t(uint64_t(u32(o)) << 32 | u32(o + 4)); }
    uint8_t u8(uint32_t o) const { return m[o]; }
    void set32(uint32_t o, int32_t v) { for (int k = 0; k < 4; k++) m[o + uint32_t(k)] = uint8_t(uint32_t(v) >> (24 - 8 * k)); }
    void set64(uint32_t o, int64_t v) { set32(o, int32_t(uint64_t(v) >> 32)); set32(o + 4, int32_t(uint64_t(v))); }
    void set8(uint32_t o, uint8_t v) { m[o] = v; }
};

}  // namespace game
