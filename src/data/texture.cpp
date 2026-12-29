#include "texture.h"
#include "bbx.h"

namespace data {

uint32_t tiled_offset(uint32_t x, uint32_t y, uint32_t pitch, uint32_t lb) {
    uint32_t macro = ((y >> 5) * (pitch >> 5)) << (lb + 7);
    uint32_t micro = ((y & 6) << 2) << lb;
    uint32_t base = macro + ((micro & ~0xFu) << 1) + (micro & 0xF) + ((y & 8) << (3 + lb)) + ((y & 1) << 4);
    macro = (x >> 5) << (lb + 7);
    micro = (x & 7) << lb;
    uint32_t off = base + macro + ((micro & ~0xFu) << 1) + (micro & 0xF);
    return ((off & ~0x1FFu) << 3) + ((off & 0x1C0) << 2) + (off & 0x3F) + ((y & 16) << 7) + ((((y & 8) >> 2) + (x >> 3)) & 3) * 64;
}

bool decode_texture(const uint8_t* p, size_t n, Texture& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (n < 52) return fail("too short for a texture header");
    if (be32(p) != 3) return fail("not a texture (common type)");
    const uint8_t* fc = p + 28;
    uint32_t w0 = be32(fc), w1 = be32(fc + 4), w2 = be32(fc + 8), w5 = be32(fc + 20);
    if ((w1 & 0x3F) != 6) return fail("not an 8_8_8_8 texture");
    if (((w1 >> 6) & 3) != 2) return fail("not 8-in-32 endian");
    if (!(w0 >> 31)) return fail("not tiled");
    if (((w5 >> 9) & 3) != 1) return fail("not 2D");
    uint32_t w = (w2 & 0x1FFF) + 1, h = ((w2 >> 13) & 0x1FFF) + 1, pitch = ((w0 >> 22) & 0x1FF) * 32;
    if (pitch < w || pitch % 32) return fail("bad pitch");
    uint32_t hp = (h + 31) & ~31u;
    if (size_t(52) + size_t(pitch) * hp * 4 > n) return fail("the texels run past the data");
    const uint8_t* px = p + 52;
    out.width = int32_t(w);
    out.height = int32_t(h);
    out.rgba.assign(size_t(w) * h, 0);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            const uint8_t* q = px + tiled_offset(x, y, pitch, 2);
            out.rgba[size_t(y) * w + x] = uint32_t(q[1]) | uint32_t(q[2]) << 8 | uint32_t(q[3]) << 16 | uint32_t(q[0]) << 24;
        }
    return true;
}

}  // namespace data
