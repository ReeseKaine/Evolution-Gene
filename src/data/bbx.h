// BBX archives: the game's data files (script.bin, generator.bin, textures...), read in place.
// Decompiled from the Xbox program (addresses in each comment); verified against it by
// bench/tests/bbx.cpp.
//
// Layout (all big endian):
//   +0x00  magic 01 'B' 'B' 'X'
//   +0x04  count          number of entries
//   +0x08  mode           0, 1: a sorted (hash, index) table follows the entries (binary search)
//                         2, 3: no table (entries are searched in order); 4+: nothing is found
//   +0x0C  seed           mixed into every name hash
//   +0x20  entries        count x 16 bytes: offset (from the start of the archive), size,
//                         name offset, name hash
//   +0x20 + count*16      modes 0 and 1: count x 8 bytes: hash, entry index (sorted by hash)
#pragma once
#include <cstdint>

namespace data {

inline uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

// 0x824739D0: the hash of an entry name
uint32_t bbx_hash(const char* name, uint32_t seed);

// 0x82472470: the index of the entry with this hash, or 0xFFFFFFFF
uint32_t bbx_find(const uint8_t* bbx, uint32_t hash);

// 0x82472678: the data of the named entry, or null
const uint8_t* bbx_data(const uint8_t* bbx, const char* name);

// 0x824726F0: the size of the named entry, or 0
uint32_t bbx_size(const uint8_t* bbx, const char* name);

}  // namespace data
