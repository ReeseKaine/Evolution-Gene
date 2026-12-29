// The save: see save_data.h.
#include "game/save_data.h"
#include <cstring>

namespace game {

namespace {
void put32(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 24), p[1] = uint8_t(v >> 16), p[2] = uint8_t(v >> 8), p[3] = uint8_t(v); }
uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t byte_sum(const uint8_t* p) {
    uint32_t s = 0;
    for (uint32_t i = 0; i < kSaveLen; i++) s += p[i];
    return s;
}
}  // namespace

std::vector<uint8_t> make_save(const GameObj& g) {
    std::vector<uint8_t> b(kSaveSize, 0);
    std::memcpy(b.data() + 16, g.m + kSaveFrom, kSaveLen);
    put32(b.data(), kSaveMagic);
    put32(b.data() + 4, kSaveSize);
    put32(b.data() + 8, byte_sum(b.data() + 16));
    return b;
}

bool save_valid(const uint8_t* p, size_t n) {
    if (n < kSaveSize || get32(p) != kSaveMagic || get32(p + 4) != kSaveSize) return false;
    return get32(p + 8) == byte_sum(p + 16);
}

bool load_save(GameObj& g, const uint8_t* p, size_t n) {
    if (!save_valid(p, n)) return false;
    std::memcpy(g.m + kSaveFrom, p + 16, kSaveLen);
    return true;
}

}  // namespace game
