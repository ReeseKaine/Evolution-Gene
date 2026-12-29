// The game's random numbers: the Microsoft C runtime's rand() (0x8247ED20), two of them made into
// 30 bits by 0x82470910.
#pragma once
#include <cstdint>

namespace core {

class Rand {
public:
    explicit Rand(uint32_t seed = 1) : s_(seed) {}
    void seed(uint32_t s) { s_ = s; }                       // srand
    int32_t crt() { s_ = s_ * 0x343FDu + 0x269EC3u; return int32_t((s_ >> 16) & 0x7FFF); }   // 0x8247ED20
    int32_t bits30() { int32_t a = crt(), b = crt(); return (b & 0x7FFF) | (a & 0x7FFF) << 15; }   // 0x82470910
private:
    uint32_t s_;
};

}  // namespace core
