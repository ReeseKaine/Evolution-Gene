// Ship 7: two piercing shots, and pods trailing the ship that fire their own (lock-ons words).
// +0xD50 a trail of 70 points (x, y) the pods follow, the newest first; +0xF80 / +0xF84 how far the
// ship went (by its speed, and by its place) since the last point. Shots of 7 words: byte on, x, y,
// last frame's x, y, speed: the ship's two at +0xF88 (+0x1084 how many are left before both are back),
// the pods' seven at +0xFC0 (+0x1088 a word each: ready). The pods themselves at +0x10A8 (the same
// form; +0x116C how many), +0x10A4 the time to the next pair.
#include "game/enemies.h"
#include "core/intmath.h"

#include <algorithm>
#include <cmath>

namespace game {
using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
uint8_t byte_at(LockOnsGuess& w, uint32_t off) {   // (big-endian, as the original)
    return uint8_t(uint32_t(*w.word(off & ~3u)) >> (8 * (3 - (off & 3))));
}
// a word of the lock-ons (past their end, as a wild pod count reaches: a scratch word)
int32_t& word7(LockOnsGuess& w, uint32_t off) {
    static int32_t scratch;
    int32_t* p = w.word(off);
    return p ? *p : (scratch = 0);
}
// fsqrts of the 32-bit sum, then fctiwz
int32_t root(int32_t v) {
    float f = float(std::sqrt(double(v)));
    if (!(f == f) || f >= 2147483648.0f) return INT32_MIN;
    return int32_t(f);
}
// the shots' speed: faster while the ship stands (and may)
int32_t speed7(const PlayerGuess& p) {
    return (p.speed_x_20 != 0 || p.speed_y_24 != 0 || p.f_20c == 0) ? 0x800 : 0xE00;
}
// hp - by, not below 0 (signed)
int32_t wear7(int32_t hp, int32_t by) {
    int32_t v = sub(hp, by);
    return v > 0 ? v : 0;
}
}  // namespace

void ship7_fire(EnemyContext& c) {   // 0x82166C98
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return word7(w, off); };
    if (W(0x10A4) >= 1) return;
    if (W(0x1084) == 2) {   // the ship's pair not out: the ready pods fire
        for (int32_t i = 0; i < W(0x116C); i++) {
            uint32_t r = 0x1088 + 4 * uint32_t(i), pod = 0x10AC + 28 * uint32_t(i), s = 0xFC0 + 28 * uint32_t(i);
            if (W(r) != 1 || byte_at(w, s) != 0) continue;
            w.set_byte(s, 1);
            W(s + 4) = W(pod), W(s + 8) = W(pod + 4);
            W(s + 0xC) = W(pod), W(s + 0x10) = W(pod + 4);
            W(s + 0x14) = speed7(p);
            W(r) = 0;
        }
    }
    if (W(0x1084) <= 0) return;
    for (uint32_t i = 0; i < 2; i++) {   // the ship's next shot, from the ship
        uint32_t s = 0xF88 + 28 * i;
        if (byte_at(w, s) != 0) continue;
        w.set_byte(s, 1);
        W(s + 4) = p.pos_x_guess, W(s + 8) = p.pos_y_guess;
        W(s + 0xC) = p.pos_x_guess, W(s + 0x10) = p.pos_y_guess;
        W(s + 0x14) = speed7(p);
        W(0x1084) = sub(W(0x1084), 1);
        W(0x10A4) = core::div(mul(c.world->frame_rate(), 0x96), 30);
        return;
    }
}

void ship7_move(EnemyContext& c) {   // 0x82166E78
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return word7(w, off); };
    int32_t rate = c.world->frame_rate();
    W(0xF80) = add(root(add(mul(p.speed_x_20, p.speed_x_20), mul(p.speed_y_24, p.speed_y_24))), W(0xF80));
    int32_t dx = sub(p.pos_x_guess, p.prev_x_10), dy = sub(p.pos_y_guess, p.prev_y_14);
    W(0xF84) = add(root(add(mul(dx, dx), mul(dy, dy))), W(0xF84));
    if (p.f_30 == 1 && (0x200 < W(0xF80) || 0x200 < W(0xF84))) {   // a new point: the trail moves down
        for (uint32_t i = 69; i >= 1; i--) W(0xD50 + 8 * i) = W(0xD48 + 8 * i), W(0xD54 + 8 * i) = W(0xD4C + 8 * i);
        W(0xD50) = p.pos_x_guess, W(0xD54) = p.pos_y_guess;
        W(0xF80) = 0, W(0xF84) = 0;
    }
    if (0 < W(0x116C)) {   // each pod a stretch further back along the trail
        int32_t step = core::div(mul(rate, 300), 60);
        for (int32_t i = 1;; i++) {
            uint32_t pod = 0x10AC + 28 * uint32_t(i - 1);
            W(pod + 8) = W(pod), W(pod + 0xC) = W(pod + 4);
            int32_t n = add(mul(mul(step, i), 2), -2);
            W(pod) = W(0xD50 + 4 * uint32_t(n));
            W(pod + 4) = W(0xD50 + 4 * uint32_t(add(n, 1)));
            if (!(i < W(0x116C))) break;
        }
    }
    auto up = [&](uint32_t s) {   // a shot on its way up; gone 0x2400 above the top
        if (byte_at(w, s) != 1) return;
        W(s + 0xC) = W(s + 4), W(s + 0x10) = W(s + 8);
        int32_t y = sub(W(s + 8), core::div(mul(W(s + 0x14), 30), mul(rate, 30)));
        W(s + 8) = y;
        if (y < -0x2400) w.set_byte(s, 0);
    };
    for (uint32_t i = 0; i < 2; i++) up(0xF88 + 28 * i);
    for (uint32_t i = 0; i < 7; i++) up(0xFC0 + 28 * i);
    bool out = false;
    for (uint32_t i = 0; i < 2; i++) out |= byte_at(w, 0xF88 + 28 * i) == 1;
    for (uint32_t i = 0; i < 7; i++) out |= byte_at(w, 0xFC0 + 28 * i) == 1;
    if (!out) {   // all back: ready again
        W(0x1084) = 2;
        for (uint32_t i = 0; i < 7; i++) W(0x1088 + 4 * i) = 1;
    }
}

namespace {
// 0x8216C478: an attached enemy the shot touches
void hit_att7(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t ex, int32_t ey) {
    size_t i = size_t(k);
    auto score = [&] {
        int32_t sc = g.score_guess[i];
        add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
        chain_kill(c);
    };
    auto counted = [&] {   // one more down: true when all are and nothing hangs on the group
        g.f_08 = std::min(add(g.f_08, 1), g.count);
        return g.f_08 == g.count && g.slots[0] == -1;
    };
    switch (g.type) {
    case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
        score();
        add_big_explosion(c, 0, ex, ey);
        play_se(*c.world, 0x77);
        g.f_cc[i] = -1;
        if (counted() || g.type == 3 || g.type == 5) free_enemy_group(c, g);
        return;
    case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
    case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
        score();
        add_big_explosion(c, 0, ex, ey);
        play_se(*c.world, 0x77);
        g.f_cc[i] = 0;
        if (counted() && g.type != 0x36) free_enemy_group(c, g);   // (0x36's group stays)
        return;
    case 0x14: case 0x15: case 0x1E: case 0x22: case 0x28: case 0x2D: case 0x2E: case 0x32: case 0x35:
        score();
        add_big_explosion(c, 0, ex, ey);
        play_se(*c.world, 0x77);
        break;
    case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
        g.hp[i] = wear7(g.hp[i], 0x14);
        if (g.hp[i] != 0) return;
        score();
        add_big_explosion(c, 1, ex, ey);
        play_se(*c.world, 0x79);
        break;
    case 0x24:
        g.hp[i] = wear7(g.hp[i], 0x14);
        if (g.hp[i] != 0) return ricochet(c, ex, ey);
        score();
        add_big_explosion(c, 1, ex, ey);
        play_se(*c.world, 0x7A);
        bgm_fade_ms(c, 100);
        break;
    default:
        return;
    }
    g.f_cc[i] = 0;
    if (counted()) free_enemy_group(c, g);
}

struct Reach { int32_t l, t, r, b; };

// 0x8216C7A8 (shots: the ship's pair, or a pod's one; a wall counts up `state`) and 0x8216FF38 (pods: the
// pods themselves, touching only; more attached kinds die by them, and no wall).
void sweep7(EnemyContext& c, uint32_t shots, int32_t n, uint32_t state, bool pods) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return word7(w, off); };
    int32_t rx = pods ? 0x400 : 0x300, ry = pods ? 0x700 : 0xD00;
    for (int32_t j = 0; j < n; j++) {
        uint32_t s = shots + 28 * uint32_t(j);
        bool on = byte_at(w, s) == 1;
        if (on) {
            int32_t x = W(s + 4), y = W(s + 8), px = W(s + 0xC), py = W(s + 0x10);
            int32_t x0 = sub(x, rx), y0 = sub(y, ry), x1 = add(px, rx), y1 = add(py, ry);
            auto touches = [&](int32_t ex, int32_t ey, const Reach& k) {
                return core::boxes_overlap(x0, y0, x1, y1, sub(ex, k.l), sub(ey, k.t), add(k.r, ex), add(k.b, ey));
            };
            for (int32_t gi = 0; gi < kAttachedCount; gi++) {
                EnemyGroup& g = (*c.attached)[size_t(gi)];
                int32_t ty = g.type;
                Reach k{};
                int32_t skip = 0;   // the f_cc that keeps an enemy out
                bool any = true;
                switch (ty) {
                case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
                    k = ty == 3 ? Reach{0x300, 0x100, 0x300, 0x100} : Reach{0x100, 0x300, 0x100, 0x300};
                    skip = -1;
                    break;
                case 0x14: case 0x15: case 0x28: case 0x2D: k = {0x400, 0x400, 0x400, 0x400}; break;
                case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34: k = {0x700, 0x700, 0x600, 0x600}; break;
                case 0x24: k = {0x400, 0xF00, 0x400, 0xE00}; break;
                case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
                case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
                    any = pods, k = {0x400, 0x400, 0x300, 0x300};
                    break;
                case 0x1E: case 0x32: any = pods, k = {0x700, 0x700, 0x600, 0x600}; break;
                case 0x22: case 0x2E: case 0x35: any = pods, k = {0x400, 0x400, 0x400, 0x400}; break;
                case 0x1F:   // a wall from 0x9000 above down to 0xF000: it takes the shot
                    any = false;
                    if (pods || g.f_cc[0] <= 1) break;
                    {
                        int32_t ex = g.x[0], ey = g.y[0];
                        int32_t l = int32_t(uint32_t(g.params[0]) << 8) >> 1, r = mul(add(g.params[0], 1), 0x100) >> 1;
                        if (core::boxes_overlap(x0, y0, x1, y1, sub(ex, l), sub(ey, 0x9000), add(r, ex), add(sub(0xF000, ey), ey))) {
                            w.set_byte(s, 0);
                            W(state) = std::min(add(W(state), 1), n);
                        }
                    }
                    break;
                default:
                    any = false;
                    break;
                }
                if (any)
                    for (int32_t e = 0; e < g.count; e++) {
                        if (g.f_cc[size_t(e)] == skip) continue;
                        int32_t ex = g.x[size_t(e)], ey = g.y[size_t(e)];
                        if (touches(ex, ey, k)) hit_att7(c, g, e, ex, ey);
                    }
                if (byte_at(w, s) == 0) break;
            }
            if (byte_at(w, s) == 0) continue;   // (the wall took it)
            ship7_sweep_main(c, x, y, px, py, pods, [&](int32_t gi, int32_t e, const int32_t* at) {
                EnemyGroup& g = (*c.groups)[size_t(gi)];
                // 0x82167170 (ship 0's outcome) for the shots; 0x82169B10 for the pods: 1 a touch, 10 on 0x37
                bool stands = pods ? main_hit(c, g, e, false, 1, false, true) : main_hit(c, g, e);
                if (stands) ricochet(c, at[0], at[1]);
            });
        }
        if (p.f_1c8 != 0) return;
    }
}
}  // namespace

void ship7_hits(EnemyContext& c) {   // 0x821722F0
    LockOnsGuess& w = *c.locks;
    sweep7(c, 0xF88, 2, 0x1084, false);   // (each sweep stops by itself once the ship's out of play)
    if (c.player->f_30 == 1) sweep7(c, 0x10A8, word7(w, 0x116C), 0, true);
    for (uint32_t i = 0; i < 7; i++) sweep7(c, 0xFC0 + 28 * i, 1, 0x1088 + 4 * i, false);
}
}  // namespace game
