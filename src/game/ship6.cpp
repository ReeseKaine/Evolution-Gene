// Ship 6: a held beam with an energy gauge (lock-ons words): +0xAE8 the energy (rises while fire is
// held, up to +0xAEC; falls when not), bytes +0xAF4 fire held this frame, +0xAF5 the beam's tick
// (every 0x96 frames, +0xAF0 counting down), +0xAF6 energy at half or less; +0xAE0/+0xAE4 the ship's
// place. 30 entries of 5 words at +0xAF8 (the last a timer) clear when their timer runs out.
#include "game/enemies.h"
#include "core/intmath.h"

namespace game {
using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
uint8_t byte_at(LockOnsGuess& w, uint32_t off) {   // (big-endian, as the original)
    return uint8_t(uint32_t(*w.word(off & ~3u)) >> (8 * (3 - (off & 3))));
}
}  // namespace

void ship6_fire(EnemyContext& c) {   // 0x82161A60
    c.locks->set_byte(0xAF4, 1);
}

void ship6_move(EnemyContext& c) {   // 0x82166708
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *w.word(off); };
    int32_t step = core::div(0x3C00, mul(c.world->frame_rate(), 30));
    int32_t& energy = W(0xAE8);
    if (byte_at(w, 0xAF4) == 0) {
        energy = sub(energy, step);
        if (energy < 0) energy = 0;
    } else {
        energy = add(step, energy);
        if (W(0xAEC) < energy) energy = W(0xAEC);
    }
    w.set_byte(0xAF4, 0);
    w.set_byte(0xAF6, core::div(W(0xAEC), 2) < energy ? 0 : 1);
    W(0xAE0) = p.pos_x_guess;
    W(0xAE4) = p.pos_y_guess;
    if (W(0xAF0) == 0) {
        w.set_byte(0xAF5, 1);
        W(0xAF0) = core::div(mul(c.world->frame_rate(), 0x96), 30);
    } else {
        w.set_byte(0xAF5, 0);
    }
    for (uint32_t i = 0; i < 30; i++) {
        uint32_t e = 0xAF8 + 20 * i;
        int32_t& timer = W(e + 0x10);
        if (timer <= 0) continue;
        timer = sub(timer, 1);
        if (timer < 1)
            for (uint32_t q = 0; q < 5; q++) W(e + 4 * q) = 0;
    }
}
}  // namespace game

// ---- the field's sweep (0x82161EF8) ----
#include "game/hit_tables.h"
#include <algorithm>
#include <cmath>

namespace game {
namespace {
int32_t T6(uint32_t a) { return hit_tables::at(a); }
struct Box6 { int32_t l = 0, t = 0, r = 0, b = 0; };
Box6 row6(uint32_t a) { return {T6(a), T6(a + 4), T6(a + 8), T6(a + 12)}; }

// hp - by, not below 0 (sub. and a signed compare)
int32_t wear6(int32_t hp, int32_t by) {
    int32_t v = sub(hp, by);
    return v > 0 ? v : 0;
}

// 0x82161CC0: the field (cx, cy, rad) touches the box around (ex, ey): where (the enemy itself when
// inside, else the mean of the points where the circle crosses the box)
bool touch6(int32_t cx, int32_t cy, int32_t rad, int32_t ex, int32_t ey, const Box6& b, int32_t& ox, int32_t& oy) {
    if (core::circle_has(cx, cy, rad, ex, ey)) {
        ox = ex, oy = ey;
        return true;
    }
    int32_t at[16];
    int32_t n = core::circle_box(cx, cy, rad, sub(ex, b.l), sub(ey, b.t), add(ex, b.r), add(ey, b.b), at);
    if (n < 1) return false;
    int64_t sx = 0, sy = 0;
    for (int32_t j = 0; j < n; j++) sx += at[2 * j], sy += at[2 * j + 1];
    ox = int32_t(sx / n), oy = int32_t(sy / n);
    return true;
}

// 0x82161A70: a beam from the ship to (tx, ty), cut at the field's edge, into the first free entry
void beam6(LockOnsGuess& w, int32_t x, int32_t y, int32_t tx, int32_t ty) {
    int32_t e = *w.word(0xAE8);
    if (e == 0) return;
    for (uint32_t i = 0; i < 30; i++) {
        uint32_t o = 0xAF8 + 20 * i;
        if (*w.word(o + 0x10) > 0) continue;
        int32_t dx = sub(tx, x), dy = sub(ty, y);
        int64_t d2 = int64_t(uint64_t(int64_t(dx) * dx) + uint64_t(int64_t(dy) * dy));
        if (int64_t(mul(e, e)) < d2) {
            float f = float(std::sqrt(double(d2)));   // (fsqrts: single precision)
            int32_t len = int32_t(int64_t(f));
            tx = add(core::div(mul(dx, e), len), x);
            ty = add(core::div(mul(dy, e), len), y);
        }
        *w.word(o) = x, *w.word(o + 4) = y, *w.word(o + 8) = tx, *w.word(o + 12) = ty, *w.word(o + 0x10) = 4;
        return;
    }
}
}  // namespace

void ship6_hits(EnemyContext& c) {   // 0x82161EF8: every enemy in the field takes the beam's tick
    PlayerGuess& pl = *c.player;
    LockOnsGuess& lk = *c.locks;
    if (byte_at(lk, 0xAF5) == 0) return;
    const int32_t rad = *lk.word(0xAE8), cx = *lk.word(0xAE0), cy = *lk.word(0xAE4);
    if (rad < 1) return;
    // the tick's damage, read at each use (a stage end resets the weapons mid-sweep)
    auto dmg = [&] { return byte_at(lk, 0xAF6) != 0 ? 0x50 : 0x1E; };
    auto frames = [&](int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); };
    auto reward = [&](EnemyGroup& g, size_t j) {
        int32_t sc = g.score_guess[j];
        add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, sc), 10), sc)));
        chain_kill(c);
    };
    auto plain_reward = [&](EnemyGroup& g, size_t j) {
        add_score(*c.score, int64_t(g.score_guess[j]));
        chain_kill(c);
    };
    auto drops = [&](int n, int32_t x, int32_t y) {
        for (int j = 0; j < n; j++) drop_item(c, x, y);
        pl.f_1d0 = 0;
    };
    Box6 bx;   // (kept from one use to the next, as the original's registers)
    int32_t ox = 0, oy = 0;
    auto touch = [&](int32_t ex, int32_t ey) { return touch6(cx, cy, rad, ex, ey, bx, ox, oy); };
    auto beam = [&](int32_t tx, int32_t ty) { beam6(lk, cx, cy, tx, ty); };
    auto spark = [&] { ricochet(c, ox, oy); };

    // the attached groups
    for (int32_t gi = 0; gi < kAttachedCount; gi++) {
        EnemyGroup& g = (*c.attached)[size_t(gi)];
        int32_t ty = g.type;
        bool armour = ty == 0x16 || ty == 0x18 || ty == 0x1B || ty == 0x27 || ty == 0x29 || ty == 0x31 || ty == 0x34;
        bool bare = ty == 0x14 || ty == 0x15 || ty == 0x28 || ty == 0x2D;
        if (!armour && !bare && ty != 0x24) continue;
        bx = ty == 0x24 ? Box6{0x400, 0xF00, 0x400, 0xE00} : bare ? Box6{0x400, 0x400, 0x400, 0x400} : Box6{0x700, 0x700, 0x600, 0x600};
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] == 0) continue;
            int32_t ex = g.x[i], ey = g.y[i];
            if (!touch(ex, ey)) continue;
            beam(ox, oy);
            if (!bare) {
                g.hp[i] = wear6(g.hp[i], dmg());
                if (g.hp[i] != 0) {
                    spark();
                    continue;
                }
            }
            reward(g, i);
            add_big_explosion(c, bare ? 0 : 1, ex, ey);
            play_se(*c.world, bare ? 0x77 : ty == 0x24 ? 0x7A : 0x79);
            if (ty == 0x24) bgm_fade_ms(c, 100);
            g.f_cc[i] = 0;
            g.f_08 = std::min(add(g.f_08, 1), g.count);
            if (g.f_08 == g.count && g.slots[0] == -1) {
                free_enemy_group(c, g);
                break;
            }
        }
    }

    // the main groups
    for (int32_t gi = 0; gi < kGroupCount; gi++) {
        EnemyGroup& g = (*c.groups)[size_t(gi)];
        const int32_t ty = g.type;
        if (g.hp.empty()) continue;
        // one body (enemy 0): its box, then ship 0's outcome for the tick (times mult)
        auto body = [&](int32_t mult) {
            if (!touch(g.x[0], g.y[0])) return;
            beam(ox, oy);
            if (main_hit(c, g, 0, true, mul(dmg(), mult))) spark();
        };
        switch (ty) {
        case 2: case 5: case 6: case 7: case 8: case 10: case 0x17: case 0x2D: case 0x2E: case 0x3C:
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.hp[i] < 1) continue;
                if ((ty == 10 || ty == 0x2E) && ((g.f_cc[i] == 0 && frames(0x5A) <= g.f_ec[i]) || g.f_cc[i] == 2)) continue;
                int32_t r = 0;
                if (ty == 2) r = core::rem(sub(g.state[i], 1), 6);
                else if (ty != 0x3C) r = g.state[i];
                bx = row6(uint32_t(0x82022408 + 16 * r));
                if (!touch(g.x[i], g.y[i])) continue;
                int32_t st = g.state[i];
                if (ty == 2 && st > 0x12 && st < 0x16 && g.f_ec[i] <= frames(0xA8C)) continue;
                beam(ox, oy);
                if (main_hit(c, g, k, true, dmg())) spark();
            }
            break;
        case 0x0B: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19:
        case 0x1C: case 0x1D: case 0x20: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: {
            if (g.hp[0] < 1) break;
            int32_t cc0 = g.f_cc[0];
            bool on = true;
            switch (ty) {
            case 0x0B: on = cc0 == 1 || cc0 == 3, bx = {0xD00, 0x800, 0xD00, 0x800}; break;
            case 0x0E: bx = {0x800, 0x800, 0x800, 0x800}; break;
            case 0x0F: on = cc0 != 1, bx = {0x1800, 0x500, 0x1700, 0x500}; break;
            case 0x10: bx = {0x400, 0x400, 0x300, 0x300}; break;
            case 0x11: case 0x12: {   // by the shape (params[2]: 5 on, upside down) and facing (params[0])
                int32_t p0 = g.params[0], p2 = g.params[2];
                uint32_t tab = ty == 0x12 && !(p0 != 0 && p2 < 5) ? 0x820224D8u : 0x82022488u;
                bool flip = p2 >= 5;
                Box6 w = row6(tab + 16 * uint32_t(flip ? sub(p2, 5) : p2));
                if (flip) std::swap(w.t, w.b);
                if (p0 != 0) std::swap(w.l, w.r);
                bx = w;
                break;
            }
            case 0x13: bx = g.state[0] == 0 ? Box6{0x1300, 0x1300, 0x1200, 0x1200} : Box6{0x1300, 0x1200, 0x1200, 0x1300}; break;
            case 0x14: bx = g.state[0] == 0 ? Box6{0x1200, 0x1300, 0x1100, 0x1200} : Box6{0x1300, 0x1100, 0x1200, 0x1200}; break;
            case 0x19: on = cc0 != 0 || g.f_ec[0] < frames(0x5A), bx = {0xE00, 0xD00, 0xD00, 0xD00}; break;
            case 0x1C: on = cc0 != 0, bx = {0x700, 0x800, 0x600, 0x700}; break;
            case 0x1D: on = cc0 != 0, bx = {0x1B00, 0x2F00, 0x1A00, 0x2E00}; break;
            case 0x20: on = cc0 != 0, bx = {0xC00, 0xD00, 0xB00, 0xD00}; break;
            case 0x26: bx = {0x700, 0x700, 0x600, 0x600}; break;
            case 0x27:
                switch (g.state[0]) {
                case 0: bx = {0x1500, 0x2500, 0x1300, 0x2500}; break;
                case 1: bx = {0x2500, 0x1500, 0x2500, 0x1300}; break;
                case 2: bx = {0x1300, 0x2500, 0x1500, 0x2500}; break;
                default: bx = {0x2500, 0x1300, 0x2500, 0x1500}; break;
                }
                break;
            case 0x28: on = cc0 != 0, bx = {0x3800, 0xD00, 0x3700, 0xC00}; break;
            case 0x29: on = cc0 != 0, bx = {0x1A00, 0x2800, 0x1A00, 0x2800}; break;
            case 0x2A: on = cc0 != 0, bx = {0x2300, 0x2B00, 0x2300, 0x2B00}; break;
            default: break;
            }
            if (on) body(ty == 0x28 ? 2 : ty == 0x0B ? 3 : 1);
            break;
        }
        case 0x0C: case 0x0D: case 0x16: case 0x50:
        case 0x1A: case 0x1B: case 0x1E: case 0x1F: case 0x24: case 0x25:
        case 0x2B: case 0x2C: {
            bool four = ty == 0x0C || ty == 0x0D || ty == 0x16 || ty == 0x50;
            if (ty == 0x16) bx = {0xC00, 0xF00, 0xC00, 0xE00};
            else if (four) bx = {0x800, 0x400, 0x700, 0x300};
            else if (ty == 0x24) bx = {0x700, 0x700, 0x600, 0x600};
            else if (ty == 0x25) bx = {0xB00, 0xB00, 0xA00, 0xA00};
            else if (ty == 0x1A || ty == 0x1B) {
                if (!(g.f_cc[0] != 0 || g.f_ec[0] < frames(0x5A))) break;
                bx = {0x800, 0x800, 0x700, 0x700};
            } else if (ty == 0x1E || ty == 0x1F) {
                if (!(g.params[5] < 0x3E9)) break;
                bx = {0x900, 0xB00, 0x900, 0xA00};
            } else if (ty == 0x2B) bx = {0xC00, 0x300, 0xB00, 0x200};
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.hp[i] < 1) continue;
                if (ty == 0x2C) bx = row6(0x82022528 + 16 * uint32_t(k));
                if (!touch(g.x[i], g.y[i])) continue;
                beam(ox, oy);
                if (main_hit(c, g, k, true, dmg())) spark();
                else if (four && g.f_08 == 0) break;   // (the last one: the group is done even if it stays)
            }
            break;
        }
        case 0x18:
            if (g.hp[0] < 1) break;
            bx = {0x900, 0x900, 0x800, 0x800};
            body(1);
            break;
        case 0x21:
            if (g.hp[0] < 1) break;
            bx = {0x1B00, 0x1B00, 0x1A00, 0x1A00};
            body(1);
            break;
        case 0x22:   // only the head counts (and no hp check)
            if (g.f_cc[0] == 0 || g.count <= 0) break;
            bx = {0xD00, 0xD00, 0xD00, 0xD00};
            if (!touch(g.x[0], g.y[0])) {
                if (g.count > 1) bx = {0x600, 0x600, 0x600, 0x600};
                break;
            }
            beam(ox, oy);
            g.hp[0] = wear6(g.hp[0], dmg());
            if (g.hp[0] != 0) {
                spark();
                if (g.count > 1) bx = {0x600, 0x600, 0x600, 0x600};
                break;
            }
            g.hp[0] = 1;   // (main_hit wears it again, to 0)
            main_hit(c, g, 0, true, dmg());
            break;
        case 0x23:
            if (g.hp[0] < 1) break;
            bx = {0xC00, 0x800, 0xB00, 0x700};
            body(1);
            break;
        case 0x32:
            if (g.hp[0] < 1 || g.f_cc[0] == 0) break;
            for (uint32_t a = 0x820225D8; a < 0x820225F8; a += 16) {
                bx = row6(a);
                if (!touch(g.x[0], g.y[0])) continue;
                beam(ox, oy);
                if (main_hit(c, g, 0, true, add(dmg(), 4))) spark();
                break;
            }
            break;
        case 0x33:
            if (g.hp[0] < 1 || g.f_cc[0] == 0) break;
            bx = {0x2900, 0x1E00, 0x2900, 0x1E00};
            body(3);
            break;
        case 0x34:
            if (g.hp[0] < 1 || g.f_cc[0] == 0) break;
            bx = {0xE00, 0x3700, 0xE00, 0x3500};
            body(1);
            break;
        case 0x35:
            if (g.hp[0] < 1) break;
            bx = {0x1000, 0x700, 0xF00, 0x600};
            body(2);
            break;
        case 0x36:
            if (g.hp[0] < 1 || g.f_cc[0] == 0) break;
            bx = {0x1400, 0x1400, 0x1300, 0x1300};
            body(1);
            break;
        case 0x37:
            if (g.f_cc[0] == 3) {   // the ring's part 10 only wears
                if (g.hp.size() <= 10 || g.hp[10] < 1) break;
                bx = {0x500, 0x500, 0x500, 0x500};
                if (!touch(g.x[10], g.y[10])) break;
                beam(ox, oy);
                g.hp[10] = wear6(g.hp[10], core::div(dmg(), 10));
                spark();
                break;
            }
            if (g.f_cc[0] != 4 || g.hp[0] < 1) break;
            {
                int32_t h = g.params[2] >> 1;
                bx = {h, 0x600, h, 0x600};
            }
            if (!touch(g.x[0], g.y[0])) break;
            beam(ox, oy);
            g.hp[0] = wear6(g.hp[0], dmg());
            if (g.hp[0] != 0) {
                spark();
                break;
            }
            g.hp[0] = 1;
            main_hit(c, g, 0, true, 1);
            break;
        case 0x38:
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.hp[i] < 1) continue;
                bx = k == 0 ? Box6{0x7500, 0xB00, 0x7400, 0xA00} : Box6{0x700, 0x1700, 0x600, 0x1600};
                if (!touch(g.x[i], g.y[i])) continue;
                beam(ox, oy);
                if (main_hit(c, g, k, true, mul(dmg(), 2))) spark();
            }
            break;
        case 0x46:
            if (g.hp[0] < 1) break;
            bx = {0x2700, 0x2700, 0x2700, 0x2700};
            body(1);
            break;
        case 0x47: {
            if (g.hp[0] < 1 || g.f_cc[0] == 0 || g.f_cc[0] == 1) break;
            int32_t st = g.f_cc[0];
            int32_t nb = st == 9 || st == 10 || st == 11 ? 3 : 1;
            int32_t px = g.x[0], py = g.y[0];   // (the core's boxes sit at the last live part's place)
            for (int32_t k = 1; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.hp[i] < 1) continue;
                px = g.x[i], py = g.y[i];
                bx = {0x700, 0x700, 0x700, 0x700};
                if (!touch(px, py)) continue;
                beam(ox, oy);
                g.hp[i] = wear6(g.hp[i], dmg());
                if (g.hp[i] != 0) {
                    spark();
                    continue;
                }
                reward(g, i);
                add_trail(c, 1, px, py, 5);
                play_se(*c.world, 0x79);
                g.f_cc[i] = 0;
                g.f_08 = sub(g.f_08, 1);
                revenge_shot(c, px, py);
            }
            bool hit = false;
            for (int32_t b = 0; b < nb && !hit; b++) {
                int32_t n = 1;
                if (b == 0) bx = {0x1600, 0xF00, 0x1600, 0xF00}, n = 2;
                else if (b == 1) bx = {0x500, 0xF00, 0x500, 0xF00};
                else {
                    int32_t h = g.params[11] >> 1;
                    bx = {add(h, 0xF00), 0x500, add(h, 0x1000), 0x500};
                }
                for (int32_t j = 0; j < n; j++) {
                    if (j != 0) bx = row6(uint32_t(0x82022600 + 16 * (b * 2 + j)));
                    if (!touch(px, py)) continue;
                    beam(ox, oy);
                    hit = true;
                    g.hp[0] = wear6(g.hp[0], dmg());
                    if (g.hp[0] != 0) {
                        spark();
                        continue;
                    }
                    g.hp[0] = 1;
                    main_hit(c, g, 0, true, 1);
                    break;
                }
            }
            break;
        }
        case 0x48:
            for (int32_t k = 1; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.hp[i] < 1) continue;
                if (k == 0x3A) continue;
                if (k == 1) bx = {0x1E00, 0x400, 0x1E00, 0x400};
                else if (k >= 2 && k <= 8) bx = {0x700, 0x900, 0xA00, 0x800};
                else if (k >= 9 && k <= 0xF) bx = {0xA00, 0x900, 0x700, 0x800};
                else if (k == 0x10 || k == 0x11) bx = {0x3800, 0x300, 0x3800, 0x200};
                else if (k >= 0x12 && k <= 0x25) bx = {0x500, 0x700, 0x500, 0x600};
                else if (k >= 0x26 && k <= 0x2D) bx = {0x1600, 0x1200, 0x1500, 0x1100};
                else if (k >= 0x2E && k <= 0x31) bx = {0x3700, 0x1600, 0x3700, 0x1600};
                else if (k == 0x32 || k == 0x33) bx = {0x700, 0x800, 0xA00, 0x900};
                else if (k == 0x34 || k == 0x35) bx = {0xA00, 0x800, 0x700, 0x900};
                else if (k == 0x36 || k == 0x37) bx = {0x500, 0xA00, 0x400, 0x900};
                else if (k == 0x38 || k == 0x39) bx = {0x300, 0x400, 0x200, 0x300};
                if (!touch(g.x[i], g.y[i])) continue;
                beam(g.x[i], g.y[i]);
                g.hp[i] = wear6(g.hp[i], dmg());
                if (g.hp[i] != 0) {
                    spark();
                    continue;
                }
                if (k == 1) {   // the core: the stage end, or three bursts (at enemy 0), the items, the end
                    plain_reward(g, 1);
                    if (stage_may_end(c)) {
                        g.f_cc[0] = 5;
                        start_stage_end(c, g.x[0], g.y[0]);
                        continue;
                    }
                    add_three_bursts(c, g.x[0], g.y[0]);
                    if (pl.f_1cc != 0) drops(4, g.x[0], g.y[0]);   // (four: it joins 0x46's code one late)
                    free_enemy_group(c, g);
                    break;
                }
                g.hp[i] = 1;
                main_hit(c, g, k, true, 1);
            }
            break;
        case 0x49:
            if (g.hp[0] < 1) break;
            for (uint32_t a = 0x82022640; a < 0x82022670; a += 16) {
                bx = row6(a);
                if (!touch(g.x[0], g.y[0])) continue;
                beam(g.x[0], g.y[0]);
                g.hp[0] = wear6(g.hp[0], dmg());
                if (g.hp[0] != 0) {
                    spark();
                    break;
                }
                g.hp[0] = 1;
                main_hit(c, g, 0, true, 1);
                break;
            }
            break;
        case 0x4A:
            for (int32_t k = 0; k < 0x3C && size_t(k) < g.hp.size(); k++) {
                size_t i = size_t(k);
                if (g.hp[i] < 1) continue;
                if (k <= 0x13) bx = {0x900, 0x900, 0x800, 0x800};
                else if (k <= 0x1B) bx = {0xE00, 0xE00, 0xD00, 0xD00};
                else bx = {0x500, 0x400, 0x400, 0x500};
                if (!touch(g.x[i], g.y[i])) continue;
                beam(g.x[i], g.y[i]);
                g.hp[i] = wear6(g.hp[i], dmg());
                g.f_78[i] = wear6(g.f_78[i], dmg());
                if (g.hp[i] != 0) {
                    spark();
                    continue;
                }
                int32_t f78 = g.f_78[i];
                g.hp[i] = 1;
                main_hit(c, g, k, true, 1);
                if (g.type == -1) break;
                g.f_78[i] = f78;
            }
            break;
        case 0x4B: {
            int32_t st = g.f_cc[0];
            if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17) break;
            auto core_wear = [&](size_t j) {
                int32_t h = sub(g.hp[j], dmg());
                g.hp[j] = h < 2 ? 1 : h;
            };
            bx = {0x2000, 0x2000, 0x1F00, 0x1F00};
            if (touch(g.x[0], g.y[0])) {
                beam(g.x[0], g.y[0]);
                core_wear(0);
                spark();
            }
            st = g.f_cc[0];
            if (st >= 2 && st <= 9) {
                for (int32_t k = 1; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.f_cc[i] == 0 || g.hp[i] < 1) continue;
                    bx = {0x800, 0x800, 0x700, 0x700};
                    int32_t ex = g.x[i], ey = g.y[i];
                    if (!touch(ex, ey)) continue;
                    beam(ex, ey);
                    g.hp[i] = wear6(g.hp[i], dmg());
                    if (g.hp[i] != 0) {
                        spark();
                        continue;
                    }
                    g.f_08 = sub(g.f_08, 1);
                    add_big_explosion(c, 1, g.x[i], g.y[i]);
                    play_se(*c.world, 0x79);
                    g.f_cc[i] = 3;
                    g.f_ec[i] = 0;
                    revenge_shot(c, g.x[i], g.y[i]);
                }
            } else if (st == 0x16 && g.count > 1) {   // the laser: from enemy 1, as long as it has grown
                int32_t x1 = g.x[1], y1 = g.y[1];
                int32_t len = core::div(mul(g.f_ec[1], 30), mul(c.world->frame_rate(), 30));
                if (g.hp[1] == 0x1000 && add(mul(len, 0x100), y1) < 0xD800) break;
                if (core::circle_has(cx, cy, add(rad, int32_t(uint32_t(len) << 8)), x1, y1)) {
                    beam(x1, y1);
                    core_wear(1);
                }
            }
            break;
        }
        default:
            break;
        }
    }
}
}  // namespace game
