// The player's ship each frame: coming in, steering with the pad, the bunkers, dying and coming back.
#include "game/enemies.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <cmath>
#include <algorithm>
#include <limits>

namespace game {
using core::add;
using core::mul;


namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
int32_t step(EnemyContext& c, int32_t speed) { return core::div(mul(speed, 30), mul(c.world->frame_rate(), 30)); }
int32_t half(int32_t v) { return core::div(v, 2); }
// fctiwz: a double to int32 toward zero, saturating (NaN gives the lowest)
int32_t to_int(double v) {
    if (std::isnan(v) || v <= -2147483648.0) return std::numeric_limits<int32_t>::min();
    if (v >= 2147483647.0) return std::numeric_limits<int32_t>::max();
    return int32_t(v);
}
bool classic(const PlayerGuess& p) { return p.rules_21c == 0 || p.rules_21c == 7; }
// the dying pieces move by k / (30 * rate) a frame (in doubles)
void nudge(EnemyContext& c, int32_t& v, double k) { v = to_int(double(v) + k / double(int64_t(mul(c.world->frame_rate(), 30)))); }
// the pad's speed on one axis: held one way speeds up by 0x80 to 0x600 (from 0x100), let go halves it
int32_t pad_axis(int32_t v, bool minus, bool plus) {
    if (minus) return v < 0 ? std::max(sub(v, 0x80), -0x600) : -0x100;
    if (plus) return v < 1 ? 0x100 : std::min(add(v, 0x80), 0x600);
    return half(v);
}
// the stick on one axis: (float)(s * k) held to -1..1, times 1536
double stick_axis(float s, double k) {
    double v = double(float(double(s) * k));
    if (v > 1.0) v = 1.0;   // (NaN stays NaN: the speed becomes 0x80000000)
    else if (v < -1.0) v = -1.0;
    return v;
}
const int32_t kShipOffset[10][2] = {{0, 0x100}, {0, 0x100}, {0, -0x100}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};   // 0x82035EC8
const int32_t kPadHeading[9] = {-1, 128, 0, 192, 160, 224, 64, 96, 32};   // 0x8203766C: (none/up/down) * 3 + (none/left/right)
}  // namespace

void pad_steer(EnemyContext& c) {   // 0x8221D430
    PlayerGuess& p = *c.player;
    if (p.f_1c8 != 0 || (c.game_mode_guess == 16 && c.world->net_hold_ship_guess())) {
        p.speed_x_20 = 0;
        p.speed_y_24 = 0;
        return;
    }
    const PadGuess& pad = *c.pad;
    if (pad.stick_x == 0.0f && pad.stick_y == 0.0f) {
        uint32_t b = pad.buttons;
        p.speed_y_24 = pad_axis(p.speed_y_24, b & 1, b & 2);
        p.speed_x_20 = pad_axis(p.speed_x_20, b & 4, b & 8);
        if (classic(p)) p.speed_x_20 = (b & 8) ? 0x100 : (b & 4) ? -0x100 : 0;
    } else {
        p.speed_y_24 = to_int(stick_axis(pad.stick_y, -1.5) * 1536.0);
        double x = stick_axis(pad.stick_x, 1.5);
        p.speed_x_20 = to_int(x * 1536.0);
        if (classic(p)) {
            if (x > 0.0) p.speed_x_20 = 0x100;
            else if (x < 0.0) p.speed_x_20 = -0x100;
        }
    }
    if (!classic(p) && p.free_move_204 != 0) return;
    p.speed_y_24 = 0;
}

int32_t ship5_aim(EnemyContext& c) {   // 0x8221CA68
    if (c.player->f_1c8 != 0) return -1;
    const PadGuess& pad = *c.pad;
    if (pad.stick_x == 0.0f && pad.stick_y == 0.0f) {
        uint32_t b = pad.buttons;
        int v = (b & 1) ? 1 : (b & 2) ? 2 : 0, h = (b & 4) ? 1 : (b & 8) ? 2 : 0;
        return kPadHeading[v * 3 + h];
    }
    int32_t dy = to_int(double(pad.stick_y) * -256.0);
    return core::iatan2(to_int(double(pad.stick_x) * 256.0), dy);
}

void ship8_tilt(EnemyContext& c) {   // 0x82172480
    PlayerGuess& p = *c.player;
    int32_t v = 0;
    if (p.f_1c8 == 0) {
        const PadGuess& pad = *c.pad;
        if (pad.stick_y == 0.0f) v = (pad.buttons & 1) ? 0x80 : (pad.buttons & 2) ? -0x80 : 0;
        else v = to_int(double(pad.stick_y) * 128.0);
    }
    int32_t& t = p.f_4c8[(0x50C - 0x4C8) / 4];
    t = add(step(c, v), t);
    if (t < -0x200) t = -0x200;
    else if (t > 0x200) t = 0x200;
}

namespace {
// a new ship comes in from the top right (or, the last one gone, the game-over wait starts)
void next_ship(EnemyContext& c, PlayerGuess& p) {
    if (p.lives_00 < 1) {
        if (p.f_1d8 == 0) p.f_1d8 = core::div(mul(c.world->frame_rate(), 1350), 30);
        return;
    }
    p.speed_y_24 = 0;
    p.f_28 = 0;
    p.lives_00 = sub(p.lives_00, 1);
    p.wait_2c = 0;
    p.pos_y_guess = 0x4D00;
    p.pos_x_guess = 0x11800;
    p.speed_x_20 = -0x2800;
    p.f_30 = 0;
    p.death_120 = -1;
    p.timer_34 = core::div(mul(c.world->frame_rate(), 600), 30);
}
// the ship is in: state 1, and (outside the classic rules) a wait from the globals
void arrived(EnemyContext& c, PlayerGuess& p, bool wait) {
    if (wait) {
        auto& g = *c.pglobals;
        int32_t n = g.g_d808 < g.g_e12c ? add(sub(g.g_e12c, g.g_d808), 0x32) : 0x5A;
        p.wait_2c = core::div(mul(mul(c.world->frame_rate(), n), 30), 30);
    }
    p.f_30 = 1;
}
// the ship's state 0/3 countdown ran out: it is in (classic: at 0x2200 on its row)
bool come_in(EnemyContext& c, PlayerGuess& p) {
    if (p.timer_34 != 0) return false;
    p.speed_x_20 = 0;
    if (classic(p)) {
        p.wait_2c = 0;
        p.pos_x_guess = 0x2200;
        p.pos_y_guess = 0xD400;
        arrived(c, p, false);
    } else {
        p.pos_x_guess = 0xD500;
        p.pos_y_guess = 0xD800;
        arrived(c, p, true);
    }
    return true;
}
// the dying pieces: word i of the player (+4i, 0x20..0x46) moves by -k / (30 * rate) or +k / (30 * rate)
int32_t& piece(PlayerGuess& p, int i) { return p.shape_80[size_t(i - 0x20)]; }
void out(EnemyContext& c, PlayerGuess& p, int i, double k) { nudge(c, piece(p, i), -k); }
void in_(EnemyContext& c, PlayerGuess& p, int i, double k) { nudge(c, piece(p, i), k); }
constexpr double kFast = 1890.0, kFastIn = 1800.0, kSlow = 1170.0;
// one pair of pieces: still close (under 120 apart) they part fast; else slowly, and the next pair goes
bool part(EnemyContext& c, PlayerGuess& p, int lo, int hi, int lo2, int hi2) {
    int32_t gap = lo2 ? sub(piece(p, hi2), piece(p, lo2)) : sub(piece(p, hi), piece(p, lo));
    if (double(gap) < 120.0) {
        out(c, p, lo, kFast), in_(c, p, hi, kFastIn);
        if (lo2) out(c, p, lo2, kFast), in_(c, p, hi2, kFastIn);
        return false;
    }
    out(c, p, lo, kSlow), in_(c, p, hi, kSlow);
    if (lo2) out(c, p, lo2, kSlow), in_(c, p, hi2, kSlow);
    return true;
}
}  // namespace

void update_player(EnemyContext& c) {   // 0x8221D730
    PlayerGuess& p = *c.player;
    InputGuess& in = *c.input;
    if (p.f_1c8 != 0) in.f_d0 = 0, in.f_d4 = 0;
    p.wait_2c = p.wait_2c < 1 ? 0 : p.wait_2c - 1;
    int32_t st = p.f_30;
    bool keep_prev = true;   // most paths end with prev = pos
    if (st == 3) {
        p.timer_34 = sub(p.timer_34, 1);
        come_in(c, p);
    } else if (st == 0) {
        p.timer_34 = sub(p.timer_34, 1);
        if (classic(p) || p.timer_34 == 0) {
            come_in(c, p);
        } else {   // flying in
            p.pos_x_guess = add(step(c, p.speed_x_20), p.pos_x_guess);
            int32_t f300 = frames(c, 300);
            if (p.timer_34 < f300) {
                if (p.speed_x_20 < 0x200) p.speed_x_20 = 0x200;
                p.pos_y_guess = sub(0xD800, core::div(mul(p.timer_34, 0x4500), f300));
                int32_t k = mul(step(c, sub(frames(c, 300), p.timer_34)), 0x1E00);
                p.speed_x_20 = add(core::div(k, mul(c.world->frame_rate(), 30)), p.speed_x_20);
                if (p.pos_x_guess > 0xD4FF) p.pos_x_guess = 0xD500;
            } else {
                p.pos_y_guess = add(core::div(mul(sub(frames(c, 300), p.timer_34), 0x4600), f300), 0x9300);
                int32_t k = mul(core::div(mul(step(c, sub(frames(c, 600), p.timer_34)), 0x4B00), 100), 30);
                p.speed_x_20 = add(core::div(k, mul(c.world->frame_rate(), 30)), p.speed_x_20);
                if (p.speed_x_20 > -0x100) p.speed_x_20 = -0x100;
            }
        }
    } else if (st == 1) {
        keep_prev = false;
        p.prev_x_10 = p.pos_x_guess;
        p.prev_y_14 = p.pos_y_guess;
        pad_steer(c);
        auto& g = *c.pglobals;
        if (g.toggle_wait_f5d4 > 0) g.toggle_wait_f5d4 -= 1;
        if (in.pressed_c8 & 4) {
            p.toggle_224 ^= 1;
            g.mirror_dc78 = p.toggle_224;
            g.toggle_wait_f5d4 = 0x5A;
        }
        int32_t dx = step(c, p.speed_x_20), dy = step(c, p.speed_y_24);
        if (c.game_mode_guess == 16 && c.world->net_slow_ship_guess()) dx = core::div(dx, 4), dy = core::div(dy, 4);
        int32_t x = add(p.pos_x_guess, dx), y = add(p.pos_y_guess, dy);
        int32_t x0, x1, y0, y1;
        if (classic(p)) x0 = 0x1800, x1 = 0xD800, y0 = 0xD400, y1 = 0xD400;
        else if (p.mode_04 == 5) x0 = 0x1300, x1 = 0x19700, y0 = 0x500, y1 = 0xE900;
        else x0 = 0x600, x1 = 0x1A400, y0 = 0x500, y1 = 0xE900;
        p.pos_x_guess = std::min(std::max(x, x0), x1);
        p.pos_y_guess = std::min(std::max(y, y0), y1);
        // the bunkers (command 0x47's boxes): the move from last frame's place crossing a side puts it back outside
        size_t ship = size_t(p.mode_04);
        int32_t ox = ship < 10 ? kShipOffset[ship][0] : 0, oy = ship < 10 ? kShipOffset[ship][1] : 0;   // (the original reads past the table)
        int32_t cx = add(p.pos_x_guess, ox), cy = add(p.pos_y_guess, oy);
        int32_t px = add(p.prev_x_10, ox), py = add(p.prev_y_14, oy);
        for (int j = 0; j < 4; j++) {
            size_t b = size_t(4 * j + 1);
            int32_t bh = p.f_4c8[b + 3];
            if (bh <= 0) continue;
            int32_t hw = p.f_4c8[b + 2] >> 1, hh = bh >> 1;
            int32_t mx = add(p.f_4c8[b], hw), my = add(p.f_4c8[b + 1], hh);
            int32_t top = sub(sub(my, hh), 0x800), left = sub(sub(mx, hw), 0x600), right = add(add(mx, hw), 0x600);
            int32_t bottom = add(add(my, hh), 0x800);
            int32_t aox = ox < 0 ? -ox : ox, aoy = oy < 0 ? -oy : oy;
            if (core::segments_cross(cx, cy, px, py, left, top, right, top)) { p.pos_y_guess = sub(sub(sub(my, aoy), hh), 0x880); break; }
            if (core::segments_cross(cx, cy, px, py, left, bottom, right, bottom)) { p.pos_y_guess = add(add(add(aoy, my), hh), 0x880); break; }
            if (core::segments_cross(cx, cy, px, py, left, top, left, bottom)) { p.pos_x_guess = sub(sub(sub(mx, aox), hw), 0x680); break; }
            if (core::segments_cross(cx, cy, px, py, right, top, right, bottom)) { p.pos_x_guess = add(add(add(aox, mx), hw), 0x680); break; }
        }
        p.x_guess = p.pos_x_guess;
        p.y_guess = p.pos_y_guess;
        if (p.mode_04 == 8) ship8_tilt(c);
        if (p.mode_04 == 5) {   // turns towards the pad's heading, 8 a frame round the shorter way
            int32_t a = p.angle_1b8, want = ship5_aim(c);
            if (want < 0) want = a;
            if (a == 0 && want == 0x80) p.angle_1b8 = 8;
            else if (a == 0x80 && want == 0) p.angle_1b8 = 0x78;
            else if (want < a) {
                if (sub(a, want) > 0x7F) {
                    p.angle_1b8 = add(a, 8);
                    if (p.angle_1b8 >= 0x101) { int32_t n = sub(a, 0xF8); p.angle_1b8 = want < n ? want : n; }
                } else {
                    int32_t n = sub(a, 8);
                    p.angle_1b8 = n < want ? want : n;
                }
            } else {
                if (sub(want, a) > 0x80) {
                    p.angle_1b8 = sub(a, 8);
                    if (p.angle_1b8 < 0) { int32_t n = add(a, 0xF8); p.angle_1b8 = n < want ? want : n; }
                } else {
                    int32_t n = add(a, 8);
                    p.angle_1b8 = want < n ? want : n;
                }
            }
        }
    } else {   // dying
        keep_prev = false;
        if (p.mode_04 == 9) {
            p.death_120 = sub(p.death_120, 1);
            if (p.death_120 < 0) {
                if (classic(p)) {
                    p.speed_x_20 = 0, p.speed_y_24 = 0, p.wait_2c = 0, p.f_30 = 0;
                    p.pos_x_guess = -0x8F00, p.pos_y_guess = 0xD400;
                    p.timer_34 = core::div(mul(c.world->frame_rate(), 0x708), 30);
                } else {
                    next_ship(c, p);
                }
            }
        } else {
            p.death_120 = add(p.death_120, 1);
            int32_t t = p.death_120;
            if (t <= frames(c, 30)) {
                out(c, p, 0x20, 4230.0), in_(c, p, 0x26, 4140.0);
                out(c, p, 0x28, kFast), in_(c, p, 0x2E, kFastIn), out(c, p, 0x30, kFast), in_(c, p, 0x36, kFastIn);
            } else if (frames(c, 60) < t) {
                if (piece(p, 0x40) < 0 && 0x500 < piece(p, 0x46)) {
                    if (part(c, p, 0x22, 0x24, 0, 0) && part(c, p, 0x2A, 0x2C, 0x32, 0x34) && part(c, p, 0x3A, 0x3C, 0x42, 0x44) &&
                        piece(p, 0x42) < 0 && 0x1AB < piece(p, 0x44))
                        next_ship(c, p);
                } else {
                    for (int i : {0x20, 0x28, 0x30, 0x38, 0x40}) out(c, p, i, kSlow), in_(c, p, i + 6, kSlow);
                }
            } else {
                for (int i : {0x20, 0x28, 0x30}) out(c, p, i, kSlow), in_(c, p, i + 6, kSlow);
                out(c, p, 0x38, kFast), in_(c, p, 0x3E, kFastIn), out(c, p, 0x40, kFast), in_(c, p, 0x46, kFastIn);
            }
        }
    }
    if (keep_prev) p.prev_x_10 = p.pos_x_guess, p.prev_y_14 = p.pos_y_guess;
    for (auto& v : p.timers_68) v = v < 1 ? 0 : v - 1;
}

}  // namespace game
