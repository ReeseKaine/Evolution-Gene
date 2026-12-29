// Ship 2 (0x8220A858): up to four waves, each a line whose ends spread sideways as it rises. A wave
// w is live while its speed (lock-on words +0x1D4 + 8w, +0x1D8: across, up) is set; its line now is
// +0x154 + 16w (left x, y, right x, y) and last frame +0x194 + 16w. The box it swept this frame,
// (left x, left y now) to (right x, right y last frame), is tested against every attached group and
// then every main group. A hit wears 9 (some types more); the outcome is ship 0's (main_hit). An enemy
// left standing throws a ricochet spark where a ray across the swept box meets the enemy's box: one of
// two ray sets, by type (integer rays 0x821DD6A0, or single-float ones 0x821DD790).
//
// Ship 2 does not hit the small attached types (1, 3, 5, 6, 7, 0x1D, 0x20, 0x30) that ship 1 does.
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include <algorithm>

namespace game {
using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
bool waiting(EnemyContext& c, int32_t cc, int32_t ec) { return cc == 0 && frames(c, 0x5A) <= ec; }

struct Box { int32_t l = 0, t = 0, r = 0, b = 0; };
Box row(uint32_t a, int32_t i) {   // a table row (left, up, right, down)
    uint32_t r = a + 16u * uint32_t(i);
    return {hit_tables::at(r), hit_tables::at(r + 4), hit_tables::at(r + 8), hit_tables::at(r + 12)};
}

// the box one wave swept: (xa, ya) to (xb, yb)
struct Wave {
    int32_t xa, ya, xb, yb;
    bool touches(int32_t ex, int32_t ey, const Box& k) const {
        return core::boxes_overlap(xa, ya, xb, yb, sub(ex, k.l), sub(ey, k.t), add(k.r, ex), add(k.b, ey));
    }
    // the integer rays: the middle upright twice, the bottom, then the odd three of ship 0's box
    bool spark_i(int32_t ex, int32_t ey, const Box& k, int32_t* at) const {
        int32_t l = sub(ex, k.l), t = sub(ey, k.t), r = add(k.r, ex), b = add(k.b, ey), yu = add(k.t, ey);
        int32_t dx = sub(xb, xa), d1 = sub(yb, ya), d2 = sub(ya, yb);
        auto ray = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t py, int32_t dy) {
            return core::ray_hit(x0, y0, x1, y1, xa, py, dx, dy, at) >= 0;
        };
        return ray(ex, t, ex, b, ya, d1) || ray(ex, t, ex, b, yb, d2) || ray(l, b, r, b, ya, d1) ||
               ray(l, yu, add(k.l, ex), b, yb, d2) || ray(sub(ex, k.r), yu, r, b, ya, 0) || ray(l, yu, r, yu, yb, 0);
    }
    // the float rays: the middle upright twice, the bottom, the two sides (flat), the top
    bool spark_f(int32_t ex, int32_t ey, const Box& k, int32_t* at) const {
        int32_t l = sub(ex, k.l), t = sub(ey, k.t), r = add(k.r, ex), b = add(k.b, ey);
        int32_t dx = sub(xb, xa), d1 = sub(yb, ya), d2 = sub(ya, yb);
        auto ray = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t py, int32_t dy) {
            return core::ray_hit_f(x0, y0, x1, y1, xa, py, dx, dy, at) >= 0;
        };
        return ray(ex, t, ex, b, ya, d1) || ray(ex, t, ex, b, yb, d2) || ray(l, b, r, b, ya, d1) ||
               ray(l, t, l, b, ya, 0) || ray(r, t, r, b, ya, 0) || ray(l, t, r, t, ya, d1);
    }
};

void spark(EnemyContext& c, const Wave& s, int32_t ex, int32_t ey, const Box& k, bool f) {
    int32_t at[2] = {0, 0};
    if (f ? s.spark_f(ex, ey, k, at) : s.spark_i(ex, ey, k, at)) ricochet(c, at[0], at[1]);
}
bool gone(const EnemyGroup& g) { return g.type == -1; }

// the tables ship 2 reads (its own copies): type 2's boxes by state, 0x11's / 0x12's by params[2],
// 0x2C's by part, 0x32's two, 0x47's, 0x49's three
constexpr uint32_t kA2 = 0x82034548, kA11 = 0x820345C8, kA12 = 0x82034618, kA2C = 0x82034668, kA32 = 0x82034718,
                   kA47 = 0x82034740, kA49 = 0x82034780;

void wave_attached(EnemyContext& c, const Wave& s, Box& box) {
    for (int32_t gi = 0; gi < kAttachedCount; gi++) {
        EnemyGroup& g = (*c.attached)[size_t(gi)];
        auto reward = [&](size_t i, int32_t kind) {
            int32_t sc = g.score_guess[i];
            add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
            chain_kill(c);
            add_big_explosion(c, kind, g.x[i], g.y[i]);
        };
        auto one_down = [&] { g.f_08 = std::min(add(g.f_08, 1), g.count); };
        switch (g.type) {
        case 0x14: case 0x15: case 0x28: case 0x2D:
            box = {0x400, 0x400, 0x400, 0x400};
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.f_cc[i] == 0 || !s.touches(g.x[i], g.y[i], box)) continue;
                reward(i, 0);
                play_se(*c.world, 0x77);
                g.f_cc[i] = 0;
                one_down();
                if (g.f_08 == g.count && g.slots[0] == -1) {
                    free_enemy_group(c, g);
                    break;
                }
            }
            break;
        case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
        case 0x24:
            box = g.type == 0x24 ? Box{0x400, 0xF00, 0x400, 0xE00} : Box{0x700, 0x700, 0x600, 0x600};
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.f_cc[i] == 0 || !s.touches(g.x[i], g.y[i], box)) continue;
                int32_t h = sub(g.hp[i], 9);
                g.hp[i] = h < 0 ? 0 : h;
                if (g.hp[i] != 0) {
                    spark(c, s, g.x[i], g.y[i], box, false);
                    continue;
                }
                reward(i, 1);
                play_se(*c.world, g.type == 0x24 ? 0x7A : 0x79);
                if (g.type == 0x24) bgm_fade_ms(c, 100);
                g.f_cc[i] = 0;
                one_down();
                if (g.f_08 == g.count && g.slots[0] == -1) {
                    free_enemy_group(c, g);
                    break;
                }
            }
            break;
        default:
            break;
        }
    }
}

// the one-box kinds that test enemy 0 only: false when this state has no box
bool lone_box(EnemyContext& c, const EnemyGroup& g, Box& box) {
    int32_t cc = g.f_cc[0];
    switch (g.type) {
    case 0x0B:
        if (cc != 1 && cc != 3) return false;
        box = {0xD00, 0x800, 0xD00, 0x800};
        return true;
    case 0x0E: box = {0x800, 0x800, 0x800, 0x800}; return true;
    case 0x0F:
        if (cc == 1) return false;
        box = {0x1800, 0x500, 0x1700, 0x500};
        return true;
    case 0x10: box = {0x400, 0x400, 0x300, 0x300}; return true;
    case 0x11: case 0x12: {
        int32_t n = g.params[2];
        bool flip_x = g.params[0] != 0, flip_y = n >= 5;
        if (flip_y) n -= 5;
        // (0x12 flipped left/right but not up/down reads 0x11's table)
        Box e = row(g.type == 0x11 || (flip_x && !flip_y) ? kA11 : kA12, n);
        box.l = flip_x ? e.r : e.l;
        box.r = flip_x ? e.l : e.r;
        box.t = flip_y ? e.b : e.t;
        box.b = flip_y ? e.t : e.b;
        return true;
    }
    case 0x13:
        box = g.state[0] == 0 ? Box{0x1300, 0x1300, 0x1200, 0x1200} : Box{0x1300, 0x1200, 0x1200, 0x1300};
        return true;
    case 0x14:
        box = g.state[0] == 0 ? Box{0x1200, 0x1300, 0x1100, 0x1200} : Box{0x1300, 0x1100, 0x1200, 0x1200};
        return true;
    case 0x19:
        if (waiting(c, cc, g.f_ec[0])) return false;
        box = {0xE00, 0xD00, 0xD00, 0xD00};
        return true;
    case 0x1C:
        if (cc == 0) return false;
        box = {0x700, 0x800, 0x600, 0x700};
        return true;
    case 0x1D:
        if (cc == 0) return false;
        box = {0x1B00, 0x2F00, 0x1A00, 0x2E00};
        return true;
    case 0x20:
        if (cc == 0) return false;
        box = {0xC00, 0xD00, 0xB00, 0xD00};
        return true;
    case 0x26: box = {0x700, 0x700, 0x600, 0x600}; return true;
    case 0x27: {
        int32_t st = g.state[0];
        box = st == 0 ? Box{0x1500, 0x2500, 0x1300, 0x2500} : st == 1 ? Box{0x2500, 0x1500, 0x2500, 0x1300}
            : st == 2 ? Box{0x1300, 0x2500, 0x1500, 0x2500} : Box{0x2500, 0x1300, 0x2500, 0x1500};
        return true;
    }
    case 0x28: if (cc == 0) return false; box = {0x3800, 0xD00, 0x3700, 0xC00}; return true;
    case 0x29: if (cc == 0) return false; box = {0x1A00, 0x2800, 0x1A00, 0x2800}; return true;
    case 0x2A: if (cc == 0) return false; box = {0x2300, 0x2B00, 0x2300, 0x2B00}; return true;
    default: return true;
    }
}

void wave_main(EnemyContext& c, const Wave& s, Box& box) {
    for (int32_t gi = 0; gi < kGroupCount; gi++) {
        EnemyGroup& g = (*c.groups)[size_t(gi)];
        auto X = [&](int32_t k) { return g.x[size_t(k)]; };
        auto Y = [&](int32_t k) { return g.y[size_t(k)]; };
        auto hp = [&](int32_t k) { return g.hp[size_t(k)]; };
        // enemy k: the hit (dmg), and a spark (float rays or not) when it stands
        auto one = [&](int32_t k, bool f, int32_t dmg = 9) {
            if (!s.touches(X(k), Y(k), box)) return;
            int32_t ex = X(k), ey = Y(k);
            if (main_hit(c, g, k, true, dmg)) spark(c, s, ex, ey, box, f);
        };
        // the boxes in turn on enemy 0: the first one touched takes the hit
        auto first_of = [&](uint32_t a, int n, int32_t dmg) {
            for (int j = 0; j < n; j++) {
                box = row(a, j);
                if (s.touches(X(0), Y(0), box)) {
                    int32_t ex = X(0), ey = Y(0);
                    if (main_hit(c, g, 0, true, dmg)) spark(c, s, ex, ey, box, true);
                    return;
                }
            }
        };
        switch (g.type) {
        case 2: case 5: case 6: case 7: case 8: case 0x0A: case 0x17: case 0x2D: case 0x2E: case 0x3C:
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                if (g.type == 0x0A || g.type == 0x2E) {
                    int32_t cc = g.f_cc[size_t(k)];
                    if (waiting(c, cc, g.f_ec[size_t(k)]) || cc == 2) continue;
                }
                int32_t i = g.type == 2 ? core::rem(sub(g.state[size_t(k)], 1), 6) : g.type == 0x3C ? 0 : g.state[size_t(k)];   // (0x3C: row 0)
                box = row(kA2, i);
                one(k, false);
            }
            break;
        case 0x0B: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1C:
        case 0x1D: case 0x20: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A:
            if (hp(0) > 0 && lone_box(c, g, box)) one(0, true, g.type == 0x0B ? 27 : g.type == 0x28 ? 18 : 9);
            break;
        case 0x0C: case 0x0D: case 0x16: case 0x50:
            box = g.type == 0x16 ? Box{0xC00, 0xF00, 0xC00, 0xE00} : Box{0x800, 0x400, 0x700, 0x300};
            for (int32_t k = 0; k < g.count && !gone(g); k++)
                if (hp(k) > 0) one(k, false);
            break;
        case 0x18:   // the head only
            if (hp(0) <= 0) break;
            box = {0x900, 0x900, 0x800, 0x800};
            one(0, false);
            break;
        case 0x1A: case 0x1B: case 0x1E: case 0x1F: case 0x24: case 0x25:
            if (g.type == 0x24) box = {0x700, 0x700, 0x600, 0x600};
            else if (g.type == 0x25) box = {0xB00, 0xB00, 0xA00, 0xA00};
            else if (g.type == 0x1A || g.type == 0x1B) {
                if (waiting(c, g.f_cc[0], g.f_ec[0])) break;
                box = {0x800, 0x800, 0x700, 0x700};
            } else {
                if (g.params[5] > 1000) break;
                box = {0x900, 0xB00, 0x900, 0xA00};
            }
            for (int32_t k = 0; k < g.count && !gone(g); k++)
                if (hp(k) > 0) one(k, false);
            break;
        case 0x21:
            if (hp(0) <= 0) break;
            box = {0x1B00, 0x1B00, 0x1A00, 0x1A00};
            one(0, true);
            break;
        case 0x22:   // (only the head's box counts)
            if (g.f_cc[0] == 0) break;
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                int32_t r = k == 0 ? 0xD00 : 0x600;
                box = {r, r, r, r};
                if (k == 0) one(0, false);
            }
            break;
        case 0x23: if (hp(0) > 0) box = {0xC00, 0x800, 0xB00, 0x700}, one(0, false); break;
        case 0x2B:
            box = {0xC00, 0x300, 0xB00, 0x200};
            for (int32_t k = 0; k < g.count && !gone(g); k++)
                if (hp(k) > 0) one(k, false);
            break;
        case 0x2C:
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                box = row(kA2C, k);
                one(k, true);
            }
            break;
        case 0x32: if (hp(0) > 0 && g.f_cc[0] != 0) first_of(kA32, 2, 13); break;
        case 0x33: if (hp(0) > 0 && g.f_cc[0] != 0) box = {0x2900, 0x1E00, 0x2900, 0x1E00}, one(0, true, 27); break;
        case 0x34: if (hp(0) > 0 && g.f_cc[0] != 0) box = {0xE00, 0x3700, 0xE00, 0x3500}, one(0, false); break;
        case 0x35: if (hp(0) > 0) box = {0x1000, 0x700, 0xF00, 0x600}, one(0, false, 18); break;
        case 0x36: if (hp(0) > 0 && g.f_cc[0] != 0) box = {0x1400, 0x1400, 0x1300, 0x1300}, one(0, true); break;
        case 0x37:
            if (g.f_cc[0] == 3) {
                if (hp(10) > 0) box = {0x500, 0x500, 0x500, 0x500}, one(10, false);
            } else if (g.f_cc[0] == 4 && hp(0) > 0) {
                int32_t w = g.params[2] >> 1;
                box = {w, 0x600, w, 0x600};
                one(0, false);
            }
            break;
        case 0x38:
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                box = k == 0 ? Box{0x7500, 0xB00, 0x7400, 0xA00} : Box{0x700, 0x1700, 0x600, 0x1600};
                one(k, true, 18);
            }
            break;
        case 0x46: if (hp(0) > 0) box = {0x400, 0xF00, 0x400, 0xE00}, one(0, false); break;
        case 0x47: {
            int32_t st = g.f_cc[0];
            if (hp(0) <= 0 || st == 0 || st == 1) break;
            int rings = (st == 9 || st == 10 || st == 11) ? 3 : 1;
            // (the rings are tested where the last standing part is: the original reuses its x, y)
            int32_t ex = X(0), ey = Y(0);
            for (int32_t k = 1; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                ex = X(k), ey = Y(k);
                box = {0x700, 0x700, 0x700, 0x700};
                if (s.touches(ex, ey, box) && main_hit(c, g, k, true, 9)) spark(c, s, ex, ey, box, true);
            }
            if (gone(g)) break;
            bool found = false;
            for (int j = 0; j < rings && !found; j++) {
                int n = 1;
                if (j == 0) box = {0x1600, 0xF00, 0x1600, 0xF00}, n = 2;
                else if (j == 1) box = {0x500, 0xF00, 0x500, 0xF00};
                else box = {add(g.params[11] >> 1, 0xF00), 0x500, add(g.params[11] >> 1, 0x1000), 0x500};
                for (int i = 0; i < n; i++) {
                    if (i != 0) box = row(kA47, j * 2 + i);
                    if (!s.touches(ex, ey, box)) continue;
                    found = true;
                    bool stands = main_hit(c, g, 0, true, 9);
                    if (gone(g) || g.hp[0] == 0) break;
                    if (stands) spark(c, s, ex, ey, box, true);
                }
            }
            break;
        }
        case 0x48:
            for (int32_t k = 1; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                if (k == 0x3A) continue;
                if (k == 1) box = {0x1E00, 0x400, 0x1E00, 0x400};
                else if (k <= 8) box = {0x700, 0x900, 0xA00, 0x800};
                else if (k <= 15) box = {0xA00, 0x900, 0x700, 0x800};
                else if (k <= 0x11) box = {0x3800, 0x300, 0x3800, 0x200};
                else if (k <= 0x25) box = {0x500, 0x700, 0x500, 0x600};
                else if (k <= 0x2D) box = {0x1600, 0x1200, 0x1500, 0x1100};
                else if (k <= 0x31) box = {0x3700, 0x1600, 0x3700, 0x1600};
                else if (k <= 0x33) box = {0x700, 0x800, 0xA00, 0x900};
                else if (k <= 0x35) box = {0xA00, 0x800, 0x700, 0x900};
                else if (k <= 0x37) box = {0x500, 0xA00, 0x400, 0x900};
                else if (k <= 0x39) box = {0x300, 0x400, 0x200, 0x300};
                if (k == 1) {   // the core: its own end here (the bursts and items at enemy 0, four items)
                    if (!s.touches(X(1), Y(1), box)) continue;
                    int32_t h = sub(g.hp[1], 9);
                    g.hp[1] = h < 0 ? 0 : h;
                    if (g.hp[1] != 0) {
                        spark(c, s, X(1), Y(1), box, false);
                        continue;
                    }
                    add_score(*c.score, int64_t(g.score_guess[1]));
                    chain_kill(c);
                    if (stage_may_end(c)) {
                        g.f_cc[0] = 5;
                        start_stage_end(c, X(0), Y(0));
                        continue;
                    }
                    add_three_bursts(c, X(0), Y(0));
                    if (c.player->f_1cc != 0) {
                        for (int n = 0; n < 4; n++) drop_item(c, X(0), Y(0));
                        c.player->f_1d0 = 0;
                    }
                    free_enemy_group(c, g);
                    break;
                }
                one(k, false);   // (past 0x3A: the last box)
            }
            break;
        case 0x49:
            if (hp(0) > 0) first_of(kA49, 3, 9);
            break;
        case 0x4A:   // always 60 parts; +0x78 wears on its own
            for (int32_t k = 0; k < 60 && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                if (k < 0x14) box = {0x900, 0x900, 0x800, 0x800};
                else if (k < 0x1C) box = {0xE00, 0xE00, 0xD00, 0xD00};
                else if (k < 0x3C) box = {0x500, 0x400, 0x400, 0x500};
                if (!s.touches(X(k), Y(k), box)) continue;
                size_t i = size_t(k);
                int32_t ex = X(k), ey = Y(k), f78 = sub(g.f_78[i], 9);
                bool stands = main_hit(c, g, k, true, 9);
                if (!gone(g)) g.f_78[i] = f78 < 0 ? 0 : f78;
                if (stands) spark(c, s, ex, ey, box, false);
            }
            break;
        case 0x4B: {   // its own rules: the body wears to 1 at least, the parts score nothing
            int32_t st = g.f_cc[0];
            if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17) break;
            box = {0x2000, 0x2000, 0x1F00, 0x1F00};
            auto wear1 = [&](size_t j) {
                int32_t h = add(g.hp[j], -9);
                g.hp[j] = h < 2 ? 1 : h;
            };
            if (s.touches(X(0), Y(0), box)) {
                wear1(0);
                spark(c, s, X(0), Y(0), box, true);
            }
            if (st >= 2 && st <= 9) {
                for (int32_t k = 1; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.f_cc[i] == 0 || hp(k) <= 0) continue;
                    box = {0x800, 0x800, 0x700, 0x700};
                    if (!s.touches(X(k), Y(k), box)) continue;
                    int32_t h = sub(g.hp[i], 9);
                    g.hp[i] = h < 0 ? 0 : h;
                    if (g.hp[i] == 0) {
                        g.f_08 = sub(g.f_08, 1);
                        add_big_explosion(c, 1, X(k), Y(k));
                        play_se(*c.world, 0x79);
                        g.f_cc[i] = 3;
                        g.f_ec[i] = 0;
                        revenge_shot(c, X(k), Y(k));
                    } else {
                        spark(c, s, X(k), Y(k), box, true);
                    }
                }
            } else if (st == 0x16) {   // a ring around enemy 1: a corner of the swept box inside it
                int32_t r30 = mul(c.world->frame_rate(), 30);
                int32_t rad = core::div(mul(g.f_ec[1], 30), r30);
                if (g.hp[1] == 0x1000 && add(mul(rad, 0x100), g.y[1]) < 0xD800) break;
                int64_t lim = int64_t(int32_t(uint32_t(rad) << 8));
                if (core::distance(s.xa, s.ya, X(1), Y(1)) > lim && core::distance(s.xb, s.yb, X(1), Y(1)) > lim) break;
                wear1(1);
            }
            break;
        }
        default:
            break;
        }
    }
}
}  // namespace

void ship2_waves(EnemyContext& c) {   // 0x8220A858
    LockOnsGuess& w = *c.locks;
    for (uint32_t n = 0; n < 4; n++) {
        if (*w.word(0x1D4 + 8 * n) <= 0) continue;
        uint32_t o = 0x154 + 16 * n, p = 0x194 + 16 * n;
        if (*w.word(o) == *w.word(o + 8) || *w.word(p) == *w.word(p + 8)) continue;
        Wave s{*w.word(o), *w.word(o + 4), *w.word(o + 8), *w.word(p + 12)};
        Box box;
        wave_attached(c, s, box);
        wave_main(c, s, box);
    }
}

namespace {
int32_t wd(uint32_t base, int32_t i) { return hit_tables::at(base + 4 * uint32_t(i)); }
}

// 0x82229C48, ship 2: each wave rises and spreads; it ends past the top (one more wave to fire)
void ship2_move(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    int32_t r30 = mul(c.world->frame_rate(), 30);
    for (uint32_t n = 0; n < 4; n++) {
        int32_t& vx = *w.word(0x1D4 + 8 * n);
        int32_t& vy = *w.word(0x1D8 + 8 * n);
        if (vx <= 0) continue;
        auto cur = [&](uint32_t j) -> int32_t& { return *w.word(0x154 + 16 * n + 4 * j); };
        for (uint32_t j = 0; j < 4; j++) *w.word(0x194 + 16 * n + 4 * j) = cur(j);
        cur(0) = sub(cur(0), core::div(mul(vx, 30), r30));
        cur(1) = sub(cur(1), core::div(mul(vy, 30), r30));
        cur(2) = add(core::div(mul(vx, 30), r30), cur(2));
        cur(3) = sub(cur(3), core::div(mul(vy, 30), r30));
        if (cur(1) < -0x3200) {
            vx = 0, vy = 0;
            int32_t& left = *w.word(0x1F4);
            left = std::min(add(left, 1), wd(0x820377E8, p.f_28));
        }
    }
}

// 0x8222B0C0, ship 2: a new wave from the ship into the first free one
void ship2_fire(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    int32_t& wait = *w.word(0x1F8);
    int32_t& left = *w.word(0x1F4);
    if (wait != 0 || left <= 0) return;
    for (uint32_t n = 0; n < 4; n++) {
        if (*w.word(0x1D4 + 8 * n) != 0) continue;
        bool fast = p.speed_x_20 == 0 && p.speed_y_24 == 0 && p.f_20c != 0;
        int32_t i = p.f_28 * 2 + (fast ? 1 : 0);
        *w.word(0x1D4 + 8 * n) = hit_tables::at(0x82037820 + 8 * uint32_t(i));
        *w.word(0x1D8 + 8 * n) = hit_tables::at(0x82037824 + 8 * uint32_t(i));
        for (uint32_t base : {0x154u, 0x194u})
            for (uint32_t j = 0; j < 2; j++)
                *w.word(base + 16 * n + 8 * j) = p.pos_x_guess, *w.word(base + 16 * n + 8 * j + 4) = p.pos_y_guess;
        int32_t l = sub(left, 1);
        left = l < 0 ? 0 : l;
        w.fired_11bc = int32_t(uint32_t(add(w.fired_11bc, 1)) & 0x3FFFFFFF);
        wait = core::div(mul(mul(wd(0x82037804, p.f_28), c.world->frame_rate()), 30), 30);
        return;
    }
}
}  // namespace game
