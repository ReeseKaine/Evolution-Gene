#include <array>
#include <cstddef>
#include <cstdint>
#include "core/trig.h"

namespace core {

// (int)(256 * sin(2 pi i / 256)), truncated toward zero: worked out by the compiler (GCC folds
// __builtin_sin at full precision, the same on every system); equal to the original table at
// 0x8202B878 (checked: all 256, and by bench/tests/stage.cpp)
constexpr std::array<int16_t, 256> make_sin() {
    std::array<int16_t, 256> t{};
    for (int i = 0; i < 256; i++) t[size_t(i)] = int16_t(256.0 * __builtin_sin(2.0 * 3.14159265358979323846 * i / 256.0));
    return t;
}
constexpr std::array<int16_t, 256> kSinValues = make_sin();
const int16_t* const kSinTable = kSinValues.data();


// 0x8202BA78: 256 * tan(i * pi / 128), rounded down (the original's 45 degrees, i = 32, is 255: its
// tan came out a hair under 1). Worked out by the compiler; equal to the original's 64 values.
constexpr std::array<int16_t, 64> make_tan() {
    std::array<int16_t, 64> t{};
    for (int i = 1; i < 64; i++) t[size_t(i)] = int16_t(__builtin_floor(256.0 * __builtin_tan(i * 3.14159265358979323846 / 128.0) - 1e-6));
    return t;
}
constexpr std::array<int16_t, 64> kTanTable = make_tan();

int32_t iatan2(int32_t dx, int32_t dy) {
    int32_t t = 20856;
    if (dx != 0) {   // (the original traps when (dy << 8) / dx overflows)
        int32_t n = int32_t(uint32_t(dy) << 8);
        int32_t q = (dx == -1 && n == INT32_MIN) ? 0 : n / dx;
        t = q < 0 ? int32_t(0u - uint32_t(q)) : q;
    }
    int32_t i = 0;
    while (i < 64 && t > kTanTable[i]) i++;
    if (dx < 0) i = 128 - i;
    if (dy < 0) i = 256 - i;
    return i & 255;
}

}  // namespace core
