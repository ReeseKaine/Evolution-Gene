#include "data/bbx.h"

namespace data {

uint32_t bbx_hash(const char* name, uint32_t seed) {
    // per character c (signed): sum += c; n = sum & 31;
    //   h += rotl(seed, c & 31) + ((c << n) | sign_byte(c >> (32 - n)))
    // (the original shifts right by 32 when n is 0, which leaves only the sign)
    uint32_t h = 0, sum = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(name); *p; p++) {
        int32_t c = int8_t(*p);
        sum += uint32_t(c);
        unsigned n = sum & 31;
        unsigned r = *p & 31;
        uint32_t rot = r ? (seed << r) | (seed >> (32 - r)) : seed;
        uint32_t left = uint32_t(c) << n;
        int32_t right = n ? (c >> (32 - n)) : (c < 0 ? -1 : 0);
        right = int8_t(right);
        h = rot + ((uint32_t(right) | left) + h);
    }
    return h;
}

uint32_t bbx_find(const uint8_t* bbx, uint32_t hash) {
    uint32_t count = be32(bbx + 4), mode = be32(bbx + 8);
    if (mode >= 2) {
        if (mode >= 4) return 0xFFFFFFFF;
        for (uint32_t i = 0; i < count; i++)
            if (be32(bbx + 0x20 + i * 16 + 12) == hash) return i;
        return 0xFFFFFFFF;
    }
    // binary search of the (hash, index) table; the bounds move the way the original moves them
    // (lo jumps to hi when it cannot move, ending the search). count 0 reads the first slot.
    const uint8_t* table = bbx + (count + 2) * 16;
    int32_t lo = 0, hi = int32_t(count) - 1;
    int32_t mid = hi / 2;
    for (;;) {
        uint32_t h = be32(table + mid * 8);
        if (h == hash) return be32(table + mid * 8 + 4);
        if (lo == hi) return 0xFFFFFFFF;
        if (h > hash) hi = mid;
        else lo = lo == mid ? hi : mid;
        mid = (hi + lo) / 2;
    }
}

const uint8_t* bbx_data(const uint8_t* bbx, const char* name) {
    uint32_t i = bbx_find(bbx, bbx_hash(name, be32(bbx + 12)));
    if (i >= be32(bbx + 4)) return nullptr;
    return bbx + be32(bbx + (i + 2) * 16);
}

uint32_t bbx_size(const uint8_t* bbx, const char* name) {
    uint32_t i = bbx_find(bbx, bbx_hash(name, be32(bbx + 12)));
    if (i >= be32(bbx + 4)) return 0;
    return be32(bbx + (i + 2) * 16 + 4);
}

}  // namespace data
