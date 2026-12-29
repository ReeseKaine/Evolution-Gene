// Ship 8: four beams fanned out from the ship (lock-ons words). Byte +0x1170 fire held this frame;
// +0x1174 the beams' length (up 0x200 a frame while held, down 0x400 when not; twice that while the
// ship stands; 0..+0x1178); four segments (x0, y0, x1, y1) at +0x117C, from the ship's place plus
// an offset, turned by the ship's tilt (player +0x50C). The sweep is ship 1's (ship8_beams).
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"

#include <cmath>
#include <cstring>

namespace game {
using core::add;
using core::mul;

namespace {
uint8_t byte_at(LockOnsGuess& w, uint32_t off) {   // (big-endian, as the original)
    return uint8_t(uint32_t(*w.word(off & ~3u)) >> (8 * (3 - (off & 3))));
}
float as_float(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
int32_t fctiwz(float f) {
    if (!(f == f) || f <= -2147483648.0f) return INT32_MIN;
    if (f >= 2147483648.0f) return INT32_MAX;
    return int32_t(f);
}
}  // namespace

void ship8_fire(EnemyContext& c) {   // 0x82172408
    c.locks->set_byte(0x1170, 1);
}

void ship8_move(EnemyContext& c) {   // 0x821796C0
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *w.word(off); };
    int32_t step = byte_at(w, 0x1170) != 0 ? 0x200 : -0x400;
    if (p.speed_x_20 == 0 && p.speed_y_24 == 0)   // 0x82228950: standing (x 2.0f at 0x82023700)
        step = fctiwz(float(step) * as_float(uint32_t(hit_tables::at(0x82023700))));
    int32_t& len = W(0x1174);
    len = add(core::div(mul(step, 30), mul(c.world->frame_rate(), 30)), len);
    w.set_byte(0x1170, 0);
    if (W(0x1178) < len) len = W(0x1178);
    else if (len < 0) len = 0;
    if (len <= 0) return;
    const float k1 = as_float(0x3AC90FDBu), k2 = as_float(0x3FC90FDBu);   // 2 pi / 4096, pi / 2
    int32_t tilt = p.f_4c8[(0x50C - 0x4C8) / 4];
    for (uint32_t i = 0; i < 4; i++) {   // rows (x, y offsets in pixels, the turn per tilt) at 0x82023730
        uint32_t row = 0x82023730 + 12 * i, e = 0x117C + 16 * i;
        int32_t x0 = add(int32_t(uint32_t(hit_tables::at(row)) << 8), p.pos_x_guess);
        int32_t y0 = add(int32_t(uint32_t(hit_tables::at(row + 4)) << 8), p.pos_y_guess);
        W(e) = x0, W(e + 4) = y0;
        float a = float(mul(tilt, hit_tables::at(row + 8)) >> 8);
        float v = std::fmaf(a, k1, -k2);   // (fmsubs)
        float fl = float(len);
        W(e + 8) = add(fctiwz(fl * float(std::cos(double(v)))), x0);
        W(e + 12) = add(fctiwz(fl * float(std::sin(double(v)))), y0);
    }
}

}  // namespace game
