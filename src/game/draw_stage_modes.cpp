// Stage::Render 0x82218CC0 and the pictures of the stage's other modes: the classic opening, the
// stage clear and its turning lines.
#include <array>
#include "game/stage_draw.h"
#include "core/intmath.h"

namespace game {

using core::add;
using core::mul;

namespace {
// 0x82034898: sin(deg) x 256, made in single precision ((int)(256.0f * sinf(d * pi / 180.0f))); worked
// out by the compiler, equal to the original's 360 values
constexpr std::array<int16_t, 360> make_sin360() {
    std::array<int16_t, 360> t{};
    const float pi = 3.14159265358979f;
    for (int d = 0; d < 360; d++) t[size_t(d)] = int16_t(int(256.0f * __builtin_sinf(float(d) * pi / 180.0f)));
    return t;
}
constexpr std::array<int16_t, 360> kSin = make_sin360();
// 0x82213178
int32_t sin256(int32_t a) {
    if (a < 0) a = 360 - (a < 0 ? -a : a) % 360;
    return kSin[a % 360];
}
int32_t half(int32_t v) { return v / 2; }   // (srawi + addze: towards zero)
const char* str(const TextSource& tx, const char* name, int32_t i) {
    const char* t = tx.get(name, i);
    return t ? t : "";
}
}  // namespace

void draw_spin(const Stage& s, DrawList& d, int32_t limit, int32_t t) {
    int32_t rate = s.world->frame_rate();
    if (t >= limit) {   // over: black
        d.rect({0, 0, 427, 240, 0x6A00, 0, 0}, 0, 0);
        return;
    }
    int32_t f = t < core::div(mul(rate, 1800), 30) ? add(255, -core::div(mul(t, 255), core::div(mul(rate, 1800), 30))) : 0;
    int32_t col = mul(f & 0xFF, 0x10101);
    for (const std::array<int32_t, 9>& b : s.spin) {   // the three lines' angles: eased steps
        int32_t u = add(t, -b[7]), v;
        int32_t h5 = half(b[5]), h6 = half(b[6]);
        if (u < b[4]) {
            int32_t q = add(b[4], -u);
            v = add(add(b[0], -core::div(mul(mul(b[1], q), q), mul(b[4], b[4]))), b[1]);
        } else if (u < add(h5, b[4])) {
            int32_t q = add(u, -b[4]);
            v = add(add(core::div(mul(mul(half(b[2]), q), q), mul(h5, h5)), b[0]), b[1]);
        } else if (u < add(b[5], b[4])) {
            int32_t q = add(mul(h5, 2), add(-u, b[4]));
            v = add(add(add(b[0], -core::div(mul(mul(half(b[2]), q), q), mul(h5, h5))), b[1]), b[2]);
        } else if (u < add(add(h6, b[5]), b[4])) {
            int32_t q = add(add(u, -b[5]), -b[4]);
            v = add(add(add(core::div(mul(mul(half(b[3]), q), q), mul(h6, h6)), b[0]), b[1]), b[2]);
        } else if (add(add(b[6], b[5]), b[4]) <= u) {
            v = add(add(add(b[0], b[1]), b[2]), b[3]);
        } else {
            int32_t q = add(add(mul(h6, 2), -u), add(b[5], b[4]));
            v = add(add(add(add(b[0], -core::div(mul(mul(half(b[3]), q), q), mul(h6, h6))), b[1]), b[2]), b[3]);
        }
        int32_t a = core::div(mul(v, 30), mul(rate, 30));
        int32_t y = add(120, -(mul(sin256(a), 240) / 256));
        int32_t x = add(mul(sin256(add(a, 90)), 240) / 256, 213);
        d.line(213, 120, x, y, 0x6600, col, 0, 0);
    }
    int32_t r30 = mul(rate, 30);
    {   // a ring every 30 s / 30, from 10 to 18
        int32_t p = core::div(mul(r30, 30), 30), m = add(t, -mul(core::div(t, p), p));
        if (m >= core::div(mul(rate, 300), 30) && m < core::div(mul(rate, 540), 30)) {
            int32_t e = add(m, -core::div(mul(r30, 10), 30));
            int32_t k = core::div(mul(mul(e, e), core::div(mul(r30, 240), 30)), mul(core::div(mul(r30, 8), 30), core::div(mul(r30, 8), 30)));
            d.ring(213, 120, 0x6600, core::div(mul(k, 30), r30), col, 0);
        }
    }
    {   // and every 34, from 24 to 32
        int32_t p = core::div(mul(r30, 34), 30), m = add(t, -mul(core::div(t, p), p));
        if (m >= core::div(mul(rate, 720), 30) && m < core::div(mul(rate, 960), 30)) {
            int32_t e = add(m, -core::div(mul(r30, 24), 30));
            int32_t k = core::div(mul(mul(e, e), core::div(mul(r30, 240), 30)), mul(core::div(mul(r30, 8), 30), core::div(mul(r30, 8), 30)));
            d.ring(213, 120, 0x6600, core::div(mul(k, 30), r30), col, 0);
        }
    }
    // the disc at the end (type 9): growing from 16 to 8 before the limit, then fast
    if (t >= add(limit, -core::div(mul(rate, 480), 30)) && t < add(limit, -core::div(mul(rate, 240), 30))) {
        int32_t k = mul(add(add(core::div(mul(r30, 16), 30), -limit), t), core::div(mul(r30, 8), 30));
        d.push(builder::kB1F40, {213, 120, 0x5200, core::div(mul(k, 30), r30), 0, 0});
    } else if (t >= add(limit, -core::div(mul(rate, 240), 30))) {
        int32_t e = add(add(core::div(mul(r30, 8), 30), -limit), t);
        int32_t k = add(core::div(mul(mul(e, e), core::div(mul(r30, 116), 30)), mul(core::div(mul(r30, 8), 30), core::div(mul(r30, 8), 30))),
                        core::div(mul(r30, 64), 30));
        d.push(builder::kB1F40, {213, 120, 0, core::div(mul(k, 30), r30), 0, 0});
    }
}

void draw_classic(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in, StageRenderHooks& h) {
    int32_t dim = s.tick_08 & 1;
    s.draw_frame(d);
    const PlayerGuess& p = *c.player;
    draw_ship(c, d, 9, p.pos_x_guess >> 8, p.pos_y_guess >> 8, p.speed_x_20, dim, 0);
    draw_shots(c, d, dim);
    h.classic_draw_a(d, dim);
    h.classic_draw_b(d, dim);
    if (s.stage_number == 30) {
        if (s.tick_08 < 30) d.rect({0, 0, 427, 240, 0x200, mul(add(255, -core::div(mul(s.tick_08, 255), 30)), 0x10101), 3}, 0, 0);
        d.rect({0, 0, 0x500, 0x2D0, 0x6E00, 0, 0}, 1, 0);
    }
    s.draw_title(d, tx, in.title_late);
}

void draw_stage_clear(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in, StageRenderHooks& h) {
    int32_t rate = s.world->frame_rate(), tick = s.tick_08;
    int32_t step = core::div(60, mul(rate, 30));
    int32_t a = mul(step, s.frames_938) < 256 ? mul(step, s.frames_938) : 255;
    int32_t hgt = mul(tick, 3) > 240 ? 240 : mul(tick, 3);
    int32_t col = mul(a, 0x10101);
    d.rect({0, 0, 427, hgt, 0x7400, col, 2}, 0, 0);
    if (tick < 180) {
        int32_t b = add(a, -240);
        d.push(builder::kB41C0, {0, hgt, 427, 240, 0x7400, col, mul(b < 0 ? 0 : b, 0x10101), 2, 0, 0});
    }
    if (tick > 180 && tick < 480) {   // the opening's lines
        const char* kName = "STR_OPENING1";
        int32_t n = add(tx.count(kName), -1);
        for (int32_t i = 0, y = 238; i < n; i++, y += 36) draw_text(d, str(tx, kName, i), 640, y, 0, 1, 3, -1, 0x7000);
        draw_text(d, str(tx, kName, n), 628, 462, 0, 0, 3, -1, 0x7000);
    }
    if (tick > 180 && tick < 240) {
        int32_t v = add(core::div(mul(add(core::div(mul(rate, 5400), 30), -s.frames_938), 255), mul(rate, 60)), 255);
        d.rect({0, 0, 427, 240, 0x6C00, mul(v, 0x10101), 2}, 0, 0);
    }
    if (tick > 420 && tick < 480) {
        int32_t v = core::div(mul(add(s.frames_938, -core::div(mul(rate, 12600), 30)), 255), mul(rate, 60));
        d.rect({0, 0, 427, 240, 0x6C00, mul(v, 0x10101), 2}, 0, 0);
    }
    if (tick < 120) {
        draw_classic(s, c, d, tx, in, h);
        draw_end_sparks(c, d, s.end_sparks, tick, 1);
    } else {
        draw_spin(s, d, core::div(mul(rate, 12600), 30), add(s.frames_938, -core::div(mul(rate, 3600), 30)));
    }
    if (tick > 89 && tick < 540) {
        int32_t ship = tick < 300 ? 9 : tick < 390 ? 0x20 : s.ship_46c;
        const PlayerGuess& p = *c.player;
        draw_ship(c, d, ship, p.pos_x_guess >> 8, p.pos_y_guess >> 8, p.speed_x_20, tick & 1, 1);
    }
    if (tick > 540 && tick < 689) {
        int32_t fl = (tick & 1) == 0 ? 1 : 0;
        draw_text(d, str(tx, "STR_OPENING2", 0), 640, 293, 3, 1, fl, -1, 100);
        draw_text(d, str(tx, "STR_OPENING2", 1), 640, 384, 3, 1, fl, -1, 100);
    }
    if (tick == 689) d.line(0, 120, 427, 120, 0, 0xFFFFFF, 0, 0);
}

void render_stage(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in, StageRenderHooks* hp) {
    StageRenderHooks none;
    StageRenderHooks& h = hp ? *hp : none;
    int32_t m = s.mode_04;
    if (m == 1) {
        draw_stage(s, c, d, tx, in);
    } else if (m == 2 || m == 3) {
        draw_classic(s, c, d, tx, in, h);
        d.rect({0, 0, 0x500, 0, 0x6400, 0, 0}, 1, 0);
    } else if (m == 4) {
        draw_stage_clear(s, c, d, tx, in, h);
    } else if (m == 6) {
        int32_t rate = s.world->frame_rate();
        d.rect({0, 0, 427, 240, 0x7000, 0xFFFFFF, 0}, 0, 0);
        draw_spin(s, d, core::div(mul(rate, 5400), 30), s.frames_938);
        const PlayerGuess& p = *c.player;
        draw_ship(c, d, s.ship_46c, p.pos_x_guess >> 8, p.pos_y_guess >> 8, p.speed_x_20, s.tick_08 & 1, 1);
        if (p.mode_04 == 7) draw_ship7_pods(c, d, s.tick_08 & 1, 3);
    } else if (m == 5 || m == 7) {
        draw_stage(s, c, d, tx, in);
        if (m == 7 && (s.tick_08 & 1) != 0) {
            draw_text(d, str(tx, "STR_GAMEOVER", 0), 0xCB, 0x164, 3, 0, 0, 0x54, 100);
            draw_text(d, str(tx, "STR_GAMEOVER", 1), 0x435, 0x164, 3, 2, 0, 0x54, 100);
        }
        screen_fade(d, core::div(mul(s.frames_938, 255), mul(s.world->frame_rate(), 30)), 0, 1);
    }
}

}  // namespace game
