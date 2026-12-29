// The visualizer (the music-driven background). Only the parts reached so far.
// Fields carry the original's byte offset; verified by bench/tests/stage.cpp.
#pragma once
#include <cstdint>

namespace game {

struct Random {
    virtual ~Random() = default;
    virtual int32_t rand() = 0;   // 0x82470910: 30 random bits
};

struct Visualizer {
    int32_t f_08 = 0;          // +0x08 (stage commands 200/201 set 1/2)
    int32_t f_0c = 0;          // +0x0C (202/203 set 1/2)
    int32_t f_24 = 0;          // +0x24
    int32_t f_28 = 0;          // +0x28
    int32_t f_2c = 0;          // +0x2C
    uint8_t f_30 = 0;          // +0x30
    int32_t picked = 0;        // +0x34 a random value in [range_lo, range_hi)
    int32_t range_lo = 0;      // +0x38
    int32_t range_hi = 0;      // +0x3C

    // 0x82157CA0: range_lo + rand % (range_hi - range_lo) (range_lo when the range is empty)
    int32_t pick(Random& r) const;
};

}  // namespace game
