// Ship 1 (0x822038A0): two beams (on while lock-on words +0x144 / +0x148 are set), each three
// segments between four points at +0xFC + 0x20 b (x, y pairs). Every segment is tested against every
// attached group, then every main group: an enemy whose box a segment crosses takes the hit at once
// (no nearest-first as ship 0's shots). What a hit does to a main group's enemy is ship 0's 0x821F3180
// (inlined here by the compiler; main_hit); an enemy left standing throws a ricochet spark where the
// segment, run back from its end, meets the box (the same odd box lines as ship 0's attached test).
//
// The box reaches live through a whole segment, as the original's four variables do (0x48's parts
// past 0x3A and 0x4A's past 0x3B test with the last box).
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include "core/trig.h"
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

// one beam segment (x0, y0)-(x1, y1)
struct Seg {
    int32_t x0, y0, x1, y1;
    // ship 8 (0x82172620) runs the same sweep: it wears 5 (0x37's parts 1), reads its own copies of
    // the tables (0x10D08 lower) and works 0x4B's ring in 64 bits
    int32_t dmg = 0x14, part37 = 0;
    uint32_t tab = 0;
    bool wide = false;
    uint32_t at(uint32_t a) const { return a - tab; }
    bool cross(int32_t ax, int32_t ay, int32_t bx, int32_t by) const { return core::segments_cross(x0, y0, x1, y1, ax, ay, bx, by); }
    int32_t ray(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t* at) const {
        return core::ray_hit(ax, ay, bx, by, x1, y1, sub(x0, x1), sub(y0, y1), at);
    }
    // the box's bottom, top, left and right sides
    bool touches(int32_t ex, int32_t ey, const Box& k) const {
        int32_t l = sub(ex, k.l), t = sub(ey, k.t), r = add(k.r, ex), b = add(k.b, ey);
        return cross(l, b, r, b) || cross(l, t, r, t) || cross(l, t, l, b) || cross(r, t, r, b);
    }
    // where the spark goes: the bottom, then the original's three odd lines
    bool spark_at(int32_t ex, int32_t ey, const Box& k, int32_t* at) const {
        int32_t l = sub(ex, k.l), r = add(k.r, ex), b = add(k.b, ey), yu = add(k.t, ey);
        return ray(l, b, r, b, at) >= 0 || ray(l, yu, add(k.l, ex), b, at) >= 0 || ray(sub(ex, k.r), yu, r, b, at) >= 0 ||
               ray(l, yu, r, yu, at) >= 0;
    }
};

void spark(EnemyContext& c, const Seg& s, int32_t ex, int32_t ey, const Box& k) {
    int32_t at[2];
    if (s.spark_at(ex, ey, k, at)) ricochet(c, at[0], at[1]);
}
// a main group's enemy k at (ex, ey): the hit, and a spark when it stands
void hit_main(EnemyContext& c, const Seg& s, EnemyGroup& g, int32_t k, int32_t ex, int32_t ey, const Box& box) {
    if (!s.touches(ex, ey, box)) return;
    if (main_hit(c, g, k, true, s.dmg, false, false, s.part37)) spark(c, s, ex, ey, box);
}
bool gone(const EnemyGroup& g) { return g.type == -1; }

// the tables ship 1 reads (its own copies): type 2's boxes by state (row 0 = state 0; type 2 reads
// row -1 too), 0x1D's three, 0x11's / 0x12's by params[2], 0x2C's by part, 0x32's two, 0x47's, 0x49's three
constexpr uint32_t kA2 = 0x82034150, kA1D = 0x820341D0, kA11 = 0x82034200, kA12 = 0x82034250, kA2C = 0x820342A0,
                   kA32 = 0x82034350, kA47 = 0x82034378, kA49 = 0x820343B8;

// the attached groups. False: this group went (the next group follows).
void beam_attached(EnemyContext& c, const Seg& s, Box& box) {
    for (int32_t gi = 0; gi < kAttachedCount; gi++) {
        EnemyGroup& g = (*c.attached)[size_t(gi)];
        auto reward = [&](size_t i, int32_t kind) {
            int32_t sc = g.score_guess[i];
            add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
            chain_kill(c);
            add_big_explosion(c, kind, g.x[i], g.y[i]);
        };
        auto one_down = [&] { g.f_08 = std::min(add(g.f_08, 1), g.count); };
        auto worn = [&](size_t i) {
            int32_t h = sub(g.hp[i], s.dmg);
            g.hp[i] = h < 0 ? 0 : h;
            return g.hp[i] == 0;
        };
        switch (g.type) {
        case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
            box = g.type == 3 ? Box{0x300, 0x100, 0x300, 0x100} : Box{0x100, 0x300, 0x100, 0x300};
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.f_cc[i] == -1 || !s.touches(g.x[i], g.y[i], box)) continue;
                reward(i, 0);
                play_se(*c.world, 0x77);
                g.f_cc[i] = -1;
                one_down();
                if (g.type == 3 || g.type == 5 || (g.f_08 == g.count && g.slots[0] == -1)) {
                    free_enemy_group(c, g);
                    break;
                }
            }
            break;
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
                if (!worn(i)) {
                    spark(c, s, g.x[i], g.y[i], box);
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
bool lone_box(EnemyContext& c, const Seg& s, const EnemyGroup& g, Box& box) {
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
        Box e = row(s.at(g.type == 0x11 || (flip_x && !flip_y) ? kA11 : kA12), n);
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

// the main groups
void beam_main(EnemyContext& c, const Seg& s, Box& box) {
    for (int32_t gi = 0; gi < kGroupCount; gi++) {
        EnemyGroup& g = (*c.groups)[size_t(gi)];
        auto X = [&](int32_t k) { return g.x[size_t(k)]; };
        auto Y = [&](int32_t k) { return g.y[size_t(k)]; };
        auto hp = [&](int32_t k) { return g.hp[size_t(k)]; };
        auto one = [&](int32_t k) { hit_main(c, s, g, k, X(k), Y(k), box); };
        // the boxes in turn on enemy 0: the first one crossed takes the hit
        auto first_of = [&](uint32_t a, int n) {
            for (int j = 0; j < n; j++) {
                box = row(s.at(a), j);
                if (s.touches(X(0), Y(0), box)) {
                    if (main_hit(c, g, 0, true, s.dmg, false, false, s.part37)) spark(c, s, X(0), Y(0), box);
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
                int32_t i = g.type == 2 ? core::rem(sub(g.state[size_t(k)], 1), 6) : g.state[size_t(k)];
                box = row(s.at(kA2), i);
                one(k);
            }
            break;
        case 0x0B: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1C:
        case 0x20: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A:
            if (hp(0) > 0 && lone_box(c, s, g, box)) one(0);
            break;
        case 0x0C: case 0x0D: case 0x16: case 0x50:
            box = g.type == 0x16 ? Box{0xC00, 0xF00, 0xC00, 0xE00} : Box{0x800, 0x400, 0x700, 0x300};
            for (int32_t k = 0; k < g.count && !gone(g); k++)
                if (hp(k) > 0) one(k);
            break;
        case 0x18:   // the head only
            if (hp(0) <= 0) break;
            box = {0x900, 0x900, 0x800, 0x800};
            one(0);
            break;
        case 0x1A: case 0x1B: case 0x1E: case 0x1F: case 0x24: case 0x25:
            if (g.type == 0x24) box = {0x700, 0x700, 0x600, 0x600};
            else if (g.type == 0x25) box = {0xB00, 0xB00, 0xA00, 0xA00};
            else if (g.type == 0x1A || g.type == 0x1B) {
                if (waiting(c, g.f_cc[0], g.f_ec[0])) break;
                box = {0xE00, 0xD00, 0xD00, 0xD00};
            } else {
                if (g.params[5] > 1000) break;
                box = {0x900, 0xB00, 0x900, 0xA00};
            }
            for (int32_t k = 0; k < g.count && !gone(g); k++)
                if (hp(k) > 0) one(k);
            break;
        case 0x1D:
            if (hp(0) > 0 && g.f_cc[0] != 0) first_of(kA1D, 3);
            break;
        case 0x32:
            if (hp(0) > 0 && g.f_cc[0] != 0) first_of(kA32, 2);
            break;
        case 0x49:
            if (hp(0) > 0) first_of(kA49, 3);
            break;
        case 0x21:
            if (hp(0) <= 0) break;
            box = {0x1B00, 0x1B00, 0x1A00, 0x1A00};
            one(0);
            break;
        case 0x22:
            if (g.f_cc[0] == 0) break;
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                int32_t r = k == 0 ? 0xD00 : 0x600;
                box = {r, r, r, r};
                one(k);
            }
            break;
        case 0x23: if (hp(0) > 0) box = {0xC00, 0x800, 0xB00, 0x700}, one(0); break;
        case 0x33: if (hp(0) > 0 && g.f_cc[0] != 0) box = {0x2900, 0x1E00, 0x2900, 0x1E00}, one(0); break;
        case 0x34: if (hp(0) > 0 && g.f_cc[0] != 0) box = {0xE00, 0x3700, 0xE00, 0x3500}, one(0); break;
        case 0x35: if (hp(0) > 0) box = {0x1000, 0x700, 0xF00, 0x600}, one(0); break;
        case 0x36: if (hp(0) > 0 && g.f_cc[0] != 0) box = {0x1400, 0x1400, 0x1300, 0x1300}, one(0); break;
        case 0x46: if (hp(0) > 0) box = {0x2700, 0x2700, 0x2700, 0x2700}, one(0); break;
        case 0x2B:
            box = {0xC00, 0x300, 0xB00, 0x200};
            for (int32_t k = 0; k < g.count && !gone(g); k++)
                if (hp(k) > 0) one(k);
            break;
        case 0x2C:
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                box = row(s.at(kA2C), k);
                one(k);
            }
            break;
        case 0x37:
            if (g.f_cc[0] == 3) {
                if (hp(10) > 0) box = {0x500, 0x500, 0x500, 0x500}, one(10);
            } else if (g.f_cc[0] == 4 && hp(0) > 0) {
                int32_t w = g.params[2] >> 1;
                box = {w, 0x600, w, 0x600};
                one(0);
            }
            break;
        case 0x38:
            for (int32_t k = 0; k < g.count && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                box = k == 0 ? Box{0x7500, 0xB00, 0x7400, 0xA00} : Box{0x700, 0x1700, 0x600, 0x1600};
                one(k);
            }
            break;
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
                if (s.touches(ex, ey, box) && main_hit(c, g, k, true, s.dmg, false, false, s.part37)) spark(c, s, ex, ey, box);
            }
            if (gone(g)) break;
            bool found = false;
            for (int j = 0; j < rings && !found; j++) {
                int n = 1;
                if (j == 0) box = {0x1600, 0xF00, 0x1600, 0xF00}, n = 2;
                else if (j == 1) box = {0x500, 0xF00, 0x500, 0xF00};
                else box = {add(g.params[11] >> 1, 0xF00), 0x500, add(g.params[11] >> 1, 0x1000), 0x500};
                for (int i = 0; i < n; i++) {
                    if (i != 0) box = row(s.at(kA47), j * 2 + i);
                    if (!s.touches(ex, ey, box)) continue;
                    found = true;
                    bool stands = main_hit(c, g, 0, true, s.dmg, false, false, s.part37);
                    if (gone(g) || g.hp[0] == 0) break;
                    if (stands) spark(c, s, ex, ey, box);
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
                    int32_t h = sub(g.hp[1], s.dmg);
                    g.hp[1] = h < 0 ? 0 : h;
                    if (g.hp[1] != 0) {
                        spark(c, s, X(1), Y(1), box);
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
                one(k);   // (past 0x3A: the last box)
            }
            break;
        case 0x4A:   // always 60 parts
            for (int32_t k = 0; k < 60 && !gone(g); k++) {
                if (hp(k) <= 0) continue;
                if (k < 0x14) box = {0x900, 0x900, 0x800, 0x800};
                else if (k < 0x1C) box = {0xE00, 0xE00, 0xD00, 0xD00};
                else if (k < 0x3C) box = {0x500, 0x400, 0x400, 0x500};
                one(k);
            }
            break;
        case 0x4B: {   // its own rules: the body wears to 1 at least, the parts score nothing
            int32_t st = g.f_cc[0];
            if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17) break;
            box = {0x2000, 0x2000, 0x1F00, 0x1F00};
            auto wear1 = [&](size_t j) {
                int32_t h = sub(g.hp[j], s.dmg);
                g.hp[j] = h < 2 ? 1 : h;
            };
            if (s.touches(X(0), Y(0), box)) {
                wear1(0);
                spark(c, s, X(0), Y(0), box);
            }
            if (st >= 2 && st <= 9) {
                for (int32_t k = 1; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.f_cc[i] == 0 || hp(k) <= 0) continue;
                    box = {0x800, 0x800, 0x700, 0x700};
                    if (!s.touches(X(k), Y(k), box)) continue;
                    int32_t h = sub(g.hp[i], s.dmg);
                    g.hp[i] = h < 0 ? 0 : h;
                    if (g.hp[i] == 0) {
                        g.f_08 = sub(g.f_08, 1);
                        add_big_explosion(c, 1, X(k), Y(k));
                        play_se(*c.world, 0x79);
                        g.f_cc[i] = 3;
                        g.f_ec[i] = 0;
                        revenge_shot(c, X(k), Y(k));
                    } else {
                        spark(c, s, X(k), Y(k), box);
                    }
                }
            } else if (st == 0x16) {   // a ring around enemy 1: an end of the segment inside it
                int32_t r30 = mul(c.world->frame_rate(), 30);
                int32_t rad = core::div(mul(g.f_ec[1], 30), r30);
                if (g.hp[1] == 0x1000 && add(mul(rad, 0x100), g.y[1]) < 0xD800) break;
                int64_t lim = s.wide ? int64_t(uint64_t(int64_t(g.f_ec[1]) * 30 / int64_t(r30)) << 8)
                                     : int64_t(int32_t(uint32_t(rad) << 8));
                if (core::distance(s.x0, s.y0, X(1), Y(1)) > lim && core::distance(s.x1, s.y1, X(1), Y(1)) > lim) break;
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

void ship1_beams(EnemyContext& c) {   // 0x822038A0
    LockOnsGuess& w = *c.locks;
    for (uint32_t b = 0; b < 2; b++) {
        if (*w.word(0x144 + 4 * b) == 0) continue;
        for (uint32_t u = 0; u < 3; u++) {
            uint32_t o = 0xFC + 0x20 * b + 8 * u;
            Seg s{*w.word(o), *w.word(o + 4), *w.word(o + 8), *w.word(o + 12)};
            if (s.x0 == s.x1 && s.y0 == s.y1) continue;
            Box box;
            beam_attached(c, s, box);
            beam_main(c, s, box);
        }
    }
}

void ship8_beams(EnemyContext& c) {   // 0x82172620: four beams, one segment each, while +0x1174 > 0
    LockOnsGuess& w = *c.locks;
    if (*w.word(0x1174) < 1) return;
    for (uint32_t b = 0; b < 4; b++) {
        uint32_t o = 0x117C + 16 * b;
        Seg s{*w.word(o), *w.word(o + 4), *w.word(o + 8), *w.word(o + 12)};
        s.dmg = 5, s.part37 = 1, s.tab = 0x10D08, s.wide = true;
        Box box;
        beam_attached(c, s, box);
        beam_main(c, s, box);
    }
}

}  // namespace game

namespace game {
namespace {
int32_t wd(uint32_t base, int32_t i) { return hit_tables::at(base + 4 * uint32_t(i)); }
int32_t absdiff(int32_t a, int32_t b) {   // |a - b| as the original's sub. / neg (32 bits)
    int32_t d = int32_t(uint32_t(a) - uint32_t(b));
    return d >= 0 ? d : int32_t(uint32_t(b) - uint32_t(a));
}
}  // namespace

// 0x82229C48, ship 1: each beam's head moves by its state (1 up, 2 across to the enemy picked, 3 up
// again), the beam is cut to its length from the tail, and it ends when its tail leaves the field
void ship1_move(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    for (uint32_t b = 0; b < 2; b++) {
        int32_t& state = *w.word(0x144 + 4 * b);
        if (state == 0) continue;
        int32_t& speed = *w.word(0x13C + 4 * b);
        auto X = [&](uint32_t u) -> int32_t& { return *w.word(0xFC + 0x20 * b + 8 * u); };
        auto Y = [&](uint32_t u) -> int32_t& { return *w.word(0x100 + 0x20 * b + 8 * u); };
        auto step = [&] { return core::div(mul(speed, 30), mul(c.world->frame_rate(), 30)); };
        auto turn = [&] {   // a corner: the points move one along (the head stays)
            for (uint32_t u = 3; u >= 1; u--) X(u) = X(u - 1), Y(u) = Y(u - 1);
        };
        if (state == 1) {
            int32_t ny = sub(Y(0), step());
            int32_t lim = add(Y(1), -0x3200);
            if (lim > ny) ny = lim;
            Y(0) = ny;
            if (sub(Y(1), ny) == 0x3200) {   // its full length up: the enemy nearest across, above it
                int32_t bg = -1, be = -1;
                for (int32_t gi = 0; gi < kGroupCount; gi++) {
                    const EnemyGroup& g = (*c.groups)[size_t(gi)];
                    if (g.type == -1) continue;
                    for (int32_t k = 0; k < g.count; k++) {
                        size_t i = size_t(k);
                        if (g.hp[i] <= 0 || g.y[i] > ny || g.y[i] < 0 || g.x[i] < 0 || g.x[i] > 0x1AB00) continue;
                        if (bg != -1 && absdiff(X(0), (*c.groups)[size_t(bg)].x[size_t(be)]) <= absdiff(X(0), g.x[i])) continue;
                        bg = gi, be = k;
                    }
                }
                if (bg == -1) {
                    state = 3;
                } else {
                    int32_t tx = (*c.groups)[size_t(bg)].x[size_t(be)];
                    if (X(0) == tx) {
                        state = 3;
                    } else {
                        if (X(0) < tx) speed = -speed;
                        state = 2;
                    }
                    turn();
                }
            }
        } else if (state == 2) {   // across (speed > 0: to the left) until it passes the enemy
            int32_t bg = -1, be = -1;
            for (int32_t gi = 0; gi < kGroupCount; gi++) {
                const EnemyGroup& g = (*c.groups)[size_t(gi)];
                if (g.type == -1) continue;
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0 || g.y[i] > Y(0)) continue;
                    if (speed < 0 ? g.x[i] < X(0) : (speed <= 0 || g.x[i] > X(0))) continue;
                    if (bg != -1 && absdiff(X(0), (*c.groups)[size_t(bg)].x[size_t(be)]) <= absdiff(X(0), g.x[i])) continue;
                    bg = gi, be = k;
                }
            }
            X(0) = sub(X(0), step());
            if (bg >= 0) {
                int32_t tx = (*c.groups)[size_t(bg)].x[size_t(be)];
                if (speed > 0 ? tx > X(0) : (speed < 0 && tx < X(0))) {
                    X(0) = tx;
                    state = 3;
                    if (speed < 1) speed = -speed;
                    turn();
                }
            }
        } else if (state == 3) {
            Y(0) = sub(Y(0), step());
        }
        // its length (|dx| + |dy| of the three segments) past the level's: cut from the tail
        int32_t len = 0;
        for (uint32_t u = 0; u < 3; u++) len = add(len, add(absdiff(X(u + 1), X(u)), absdiff(Y(u + 1), Y(u))));
        int32_t most = wd(0x820377B0, p.f_28 * 2 + int32_t(b));
        if (most < len) {
            int32_t over = sub(len, most);
            for (uint32_t j = 3; j >= 1 && over >= 1; j--) {
                if (X(j) == X(j - 1)) {
                    if (Y(j) == Y(j - 1)) continue;
                    int32_t ny;
                    if (sub(Y(j), Y(j - 1)) < over) {
                        over = add(sub(Y(j - 1), Y(j)), over);
                        ny = Y(j - 1);
                    } else {
                        ny = sub(Y(j), over);
                        over = 0;
                    }
                    for (uint32_t u = j; u <= 3; u++) Y(u) = ny;
                } else {
                    int32_t d = absdiff(X(j), X(j - 1)), nx;
                    if (d < over) {
                        over = sub(over, d);
                        nx = X(j - 1);
                    } else {
                        nx = sub(X(j), X(j) <= X(j - 1) ? -over : over);
                        over = 0;
                    }
                    for (uint32_t u = j; u <= 3; u++) X(u) = nx;
                }
            }
        }
        if (X(3) < 0 || X(3) > 0x1AB00 || Y(3) < 0) {   // the tail is out: the beam ends
            state = 0;
            int32_t& left = *w.word(0x14C);
            left = std::min(add(left, 1), wd(0x82037740, p.f_28));
        }
    }
}

// 0x8222B0C0, ship 1: a new beam from the ship into the first free one
void ship1_fire(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    int32_t& wait = *w.word(0x150);
    int32_t& left = *w.word(0x14C);
    if (wait != 0 || left <= 0) return;
    for (uint32_t b = 0; b < 2; b++) {
        if (*w.word(0x144 + 4 * b) != 0) continue;
        *w.word(0x144 + 4 * b) = 1;
        bool fast = p.speed_x_20 == 0 && p.speed_y_24 == 0 && p.f_20c != 0;
        *w.word(0x13C + 4 * b) = wd(0x82037778, p.f_28 * 2 + (fast ? 1 : 0));
        for (uint32_t u = 0; u < 4; u++) *w.word(0xFC + 0x20 * b + 8 * u) = p.pos_x_guess, *w.word(0x100 + 0x20 * b + 8 * u) = p.pos_y_guess;
        int32_t l = sub(left, 1);
        left = l < 0 ? 0 : l;
        w.fired_11bc = int32_t(uint32_t(add(w.fired_11bc, 1)) & 0x3FFFFFFF);
        wait = core::div(mul(mul(wd(0x8203775C, p.f_28), c.world->frame_rate()), 30), 30);
        return;
    }
}
}  // namespace game
