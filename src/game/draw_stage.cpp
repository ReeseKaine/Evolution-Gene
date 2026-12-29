// The stage's drawing (Stage::Draw 0x82218B10's calls on the stage itself).
#include "game/draw.h"
#include "game/stage.h"
#include "core/intmath.h"
#include <cmath>

namespace game {

using core::add;
using core::mul;

// 0x82211C40: the backdrop (a two-colour rect when either colour is set) and the frame's lines:
// blue in modes 0-7, red in 8-15 (modes 0/8 and 1/9 draw white). Pieces of the moving rows are
// drawn only off the playfield's middle.
void Stage::draw_frame(DrawList& d) const {
    if (frame_color_a != 0 || frame_color_b != 0)
        d.push(builder::kB41C0, {0, 0, 0x1AB, 0xF0, 0x7C00, frame_color_a, frame_color_b, 0, 0, 0});
    int32_t col = frame_mode < 8 ? 0xFF : 0xFF0000;
    auto line = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t c) { d.line(x0, y0, x1, y1, 0x7A00, c, 0, 0); };
    auto row = [&](const FramePiece* p, const int32_t* speed, int32_t lo, int32_t hi, int32_t c) {
        for (int k = 0; k < 28; k++)
            if (speed[k] != 0 && (p[k].a < lo || p[k].a > hi)) line(p[k].a, p[k].b, p[k].c, p[k].d, c);
    };
    auto all = [&](const FramePiece* p) { for (int k = 0; k < 28; k++) line(p[k].a, p[k].b, p[k].c, p[k].d, col); };
    switch (frame_mode) {
    case 0: case 8: row(frame_a, frame_a_speed, 0x6B, 0x13D, 0xFFFFFF); break;
    case 1: case 9: row(frame_b, frame_b_speed, 0x3D, 0xB3, 0xFFFFFF); break;
    case 2: case 10: row(frame_a, frame_a_speed, 0x6B, 0x13D, col); all(frame_b); break;
    case 3: case 11: case 5: case 13: row(frame_b, frame_b_speed, 0x6B, 0x13D, col); all(frame_a); break;
    case 4: case 12:   // rings out from the middle
        for (int k = 0; k < 28; k++)
            if (frame_b_speed[k] > 0) {
                int32_t r = core::div(mul(frame_b_speed[k], 30), mul(world->frame_rate(), 30));
                d.push(builder::kEllipse, {0xD5, 0x78, 0x7A00, r, r, 0, 0x168, col, 0});
            }
        break;
    case 6: case 14: {   // lines sweeping in
        int32_t f = core::div(mul(frame_timer, 30), mul(world->frame_rate(), 30));
        for (int32_t i = 0; i < 0x3C; i++)
            if ((i & 3) == f) {
                int32_t y = add(-0x28, -(i / 2)), x = core::div(mul(mul(i, i), mul(i, i)), 8000);
                line(0, x, 0x223, y, col);
                line(-0x78, y, 0x1AB, x, col);
            }
        break;
    }
    case 7: case 15:   // a star about the middle
        for (int k = 0; k < 12; k++)
            line(add(frame_b[k].a, 0xD5), add(frame_b[k].b, 0x78), add(frame_b[k].c, 0xD5), add(frame_b[k].d, 0x78), col);
        break;
    default: break;
    }
}

namespace {
int32_t ftoi3(int32_t v) {   // fcfid, frsp, fmuls 3.0f, fctiwz
    float f = float(v) * 3.0f;
    if (f >= 2147483648.0f) return INT32_MAX;
    if (f < -2147483648.0f) return INT32_MIN;
    return int32_t(f);
}
}  // namespace

// 0x822131C0: one 30-pixel tile at (x, y) in 427x240 units: tiles 0-48, then 49 more per flip
void Stage::draw_tile(DrawList& d, int32_t tile, int32_t x, int32_t y, int32_t flips, int32_t flag, int32_t z) const {
    if (tile < 0 || tile >= 49) return;
    if (flips & 1) tile = add(tile, 49);
    if (flips & 2) tile = add(tile, 98);
    int32_t X = ftoi3(x), Y = ftoi3(y);
    if (flips & 1) X = add(X, 2);
    if (flips & 2) Y = add(Y, 2);
    d.push(builder::kB2000, {tileset, tile, X, Y, z, 0xC4, 0, flag});
}

// 0x82213C38: the two map layers (in the order +0x140 picks), each with sub-layers 2, 1, 0
void Stage::draw_tiles(DrawList& d) const {
    for (int n = 0; n < 2; n++) {
        const TileLayer& L = layers[n == 0 ? 1 - layer_order : layer_order];
        for (int u = 2; u >= 0; u--) {
            if (L.width[u] == 0) continue;
            int32_t flag = u != 0 ? 1 : 0;
            for (int32_t r = L.row0[u]; r <= L.row1[u]; r++)
                for (int32_t c = L.col0[u]; c <= L.col1[u]; c++) {
                    int8_t b = L.map[u][add(mul(L.width[u], r), c)];
                    int32_t t = b & 0x3F;
                    if (t == 0) continue;
                    t -= 1;
                    if (tileset == 8) {   // four groups of 9 tiles cycle back and forth
                        flag = 0;
                        int32_t f = tick_08 % 16;
                        static const int32_t kGroup[] = {0x0D, 0x16, 0x1F, 0x28};
                        for (int32_t g0 : kGroup)
                            if (t >= g0 && t <= g0 + 8) {
                                int32_t v = int8_t(add(add(f, t), -g0) % 16);
                                if (v > 8) v = 16 - v;
                                t = int8_t(v + g0);
                                break;
                            }
                    }
                    draw_tile(d, t, add(add(L.scroll_x[u] >> 8, mul(c, 30)), 15), add(add(L.scroll_y[u] >> 8, mul(r, 30)), 15),
                              (b >> 6) & 3, flag, int32_t(uint32_t(u + 0x74) << 8));
                }
        }
    }
}

}  // namespace game
