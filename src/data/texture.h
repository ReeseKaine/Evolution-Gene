// The game's textures (.tex in texture_resident.bin, texture_map.bin, texture_help.bin, image.bin): a
// 52-byte Xbox 360 texture header (D3DBaseTexture: common 3, ref count, fences, flushes; then the
// GPU texture fetch constant, 6 words) and the texels. Every texture of the game is 2D, format 6
// (8_8_8_8), endian 2 (8 in 32), tiled, one level; in memory each texel is the bytes A, R, G, B.
// The sprite sheets ("..._512") are 1152 x 1152: 512 x 2.25, the HD scale the game draws at.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace data {

struct Texture {
    int32_t width = 0, height = 0;
    std::vector<uint32_t> rgba;   // row by row, each texel R | G << 8 | B << 16 | A << 24 (bytes R, G, B, A)
};

// the byte offset of texel (x, y) in a tiled 2D texture of pitch texels (a multiple of 32);
// log2_bpp: 2 for 4-byte texels
uint32_t tiled_offset(uint32_t x, uint32_t y, uint32_t pitch, uint32_t log2_bpp);

// false (and why in err) unless it is the kind of texture the game has
bool decode_texture(const uint8_t* p, size_t n, Texture& out, std::string* err = nullptr);

}  // namespace data
