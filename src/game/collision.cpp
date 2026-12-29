// 0x8221F2C8: while the ship is in play (+0x30 is 1), its box swept from last frame's place to this
// one against the enemies' shots (the attached groups), the enemies (the main groups) and the bunker
// tiles. The nearest hit along the sweep wins (kind 0 a shot, 1 an enemy, 2 a bunker); a shot that
// could be shielded (+0x1F8 on, the shot's +0xFC > 0) is a near miss instead. 0x8221EE48 then deals
// with the hit.
//
// The original also keeps the point each hit was met at, but only the network call (mode 16) reads it;
// that isn't kept here.
#include <algorithm>

#include "core/intmath.h"
#include "core/trig.h"
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "game/shot_tables.h"

namespace game {

using core::add;
using core::mul;
namespace T = shot_tables;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t word(uint32_t a) { return hit_tables::at(a); }

// params[i], or past the 15 the heap's spare word (0): big groups read past them in the original
int32_t param(const EnemyGroup& g, size_t i) { return i < g.params.size() ? g.params[i] : 0; }

// 0x82035EC8: the ship's box centre from its place, per ship
const int32_t kShipCentre[10][2] = {{0, 0x100}, {0, 0x100}, {0, -0x100}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};

}  // namespace

void near_miss(EnemyContext& c) {   // 0x82243790
    PlayerGuess& pl = *c.player;
    if (pl.near_miss_on_1fc == 0) return;
    ScoreGuess& s = *c.score;
    if (s.near_misses < 99999999) {
        s.near_misses = std::min(add(s.near_misses, 1), 99999999);
        add_score(s, 3000);
    }
    pl.near_miss_2d0 = 0x3C;
}

void shot_hit_ship(EnemyContext& c, EnemyGroup& g, int32_t k) {   // 0x8221D1C0
    size_t j = size_t(k);
    auto spent = [&] {   // one more used up; the group goes once all are and nothing hangs on it
        g.f_08 = std::min(add(g.f_08, 1), g.count);
        if (g.f_08 == g.count && g.slots[0] == -1) free_enemy_group(c, g);
    };
    auto worn = [&] {   // a shot with hp: one off; false while some is left
        g.hp[j] = std::max(sub(g.hp[j], 1), 0);
        return g.hp[j] == 0;
    };
    switch (g.type) {
    case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
        add_big_explosion(c, 0, g.x[j], g.y[j]);
        play_se(*c.world, 0x77);
        g.f_cc[j] = -1;
        g.f_08 = std::min(add(g.f_08, 1), g.count);
        if (g.type == 3 || g.type == 5) return free_enemy_group(c, g);
        if (g.f_08 == g.count && g.slots[0] == -1) free_enemy_group(c, g);
        return;
    case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
    case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
        add_big_explosion(c, 0, g.x[j], g.y[j]);
        play_se(*c.world, 0x77);
        g.f_cc[j] = 0;
        if (g.type == 0x36) {
            g.f_08 = std::min(add(g.f_08, 1), g.count);
            return;
        }
        return spent();
    case 0x14: case 0x15: case 0x1E: case 0x22: case 0x28: case 0x2D: case 0x2E: case 0x32: case 0x35:
        add_big_explosion(c, 0, g.x[j], g.y[j]);
        play_se(*c.world, 0x77);
        g.f_cc[j] = 0;
        return spent();
    case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
        if (!worn()) return;
        add_big_explosion(c, 1, g.x[j], g.y[j]);
        play_se(*c.world, 0x79);
        g.f_cc[j] = 0;
        return spent();
    case 0x24:
        if (!worn()) return;
        add_big_explosion(c, 1, g.x[j], g.y[j]);
        play_se(*c.world, 0x74);
        g.f_cc[j] = 0;
        return spent();
    default:
        return;
    }
}

void player_hit(EnemyContext& c, int32_t x, int32_t y, int32_t kind, int32_t group, int32_t enemy) {   // 0x8221EE48
    PlayerGuess& pl = *c.player;
    if (pl.f_210 != 0 || pl.wait_2c != 0 || pl.f_1c8 != 0 || pl.f_1c0 != 0 || kind < 0) return;
    if (kind == 0) {
        if (group < kAttachedCount) shot_hit_ship(c, (*c.attached)[size_t(group)], enemy);
        else c.world->net_shot_hit_guess(group, enemy);
    }
    if (pl.mode_04 == 3) {   // the lock-on ship lets go of everything (the network's groups aren't kept here)
        for (int32_t i = 0; i < kAttachedCount; i++) {
            const EnemyGroup& g = (*c.attached)[size_t(i)];
            if (g.type == -1) continue;
            for (int32_t j = 0; j < (*c.attached)[size_t(i)].count; j++) release_lock(c, 0, i, j);
        }
        for (int32_t i = 0; i < kGroupCount; i++) {
            const EnemyGroup& g = (*c.groups)[size_t(i)];
            if (g.type == -1) continue;
            for (int32_t j = 0; j < (*c.groups)[size_t(i)].count; j++) release_lock(c, 1, i, j);
        }
    }
    if (pl.f_208 != 0 && pl.items_on_200 != 0) {   // the power-ups scatter: one fewer than the weapon level, at least 2
        int32_t n = std::max(sub(pl.f_28, 1), 2);
        for (int32_t m = 0; m < n; m++) {
            for (size_t i = 0; i < 6; i++) {
                if (pl.items_raw[i] != 0) continue;
                pl.items_raw[i] = 1;
                pl.items_raw[6 + 2 * i] = x;
                pl.items_raw[7 + 2 * i] = y;
                pl.items_raw[18 + 2 * i] = mul(core::icos(add(rand_below(*c.world, 0x41), 0xA0)), 3);
                pl.items_raw[19 + 2 * i] = -0x200;
                int32_t r = core::div(mul(c.world->frame_rate(), 0x5A), 0x1E);
                pl.items_raw[30 + i] = int32_t(uint32_t(rand_below(*c.world, add(r, 1))) << 1);
                break;
            }
        }
    }
    int32_t se;
    if (pl.mode_04 == 9) {
        pl.f_30 = 2;
        pl.death_120 = core::div(mul(c.world->frame_rate(), 900), 0x1E);
        if (pl.rules_21c == 7) pl.f_1e4 = 0;
        se = 0x65;
    } else {
        pl.f_28 = 0;
        weapons_reset(c);
        pl.f_30 = 2;
        pl.death_120 = 0;
        se = 0x71;
        // the pieces, in pixels (times the float 1.0 at 0x82545208): five rows of four (x, y + dy)
        int32_t px = x >> 8, py = y >> 8;
        const int32_t dy[5] = {0, -2, 2, -4, 4};
        for (size_t r = 0; r < 5; r++)
            for (size_t i = 0; i < 4; i++) {
                pl.shape_80[8 * r + 2 * i] = px;
                pl.shape_80[8 * r + 2 * i + 1] = add(py, dy[r]);
            }
    }
    play_se_at(*c.world, se, pl.pos_x_guess >> 8, pl.pos_y_guess >> 8, 0);
    bgm_fade_ms(c, 100);
    if (pl.lives_00 > 0) bomb(c, 0x14);
}

namespace {
struct Coll {
    EnemyContext& c;
    PlayerGuess& pl;
    int32_t ax = 0, ay = 0, bx = 0, by = 0;   // the box centre now (a) and last frame (b)
    int32_t kind = -1, best = 0, group = -1, enemy = -1;
    // the reaches of the last box (left, up, right, down): kept from case to case, as in the original
    // (type 0x48's parts past 0x3A use whatever was set last)
    int32_t rl = 0, rt = 0, rr = 0, rb = 0;
    int32_t gi = 0;   // the group being looked at

    void reach(int32_t l, int32_t t, int32_t r, int32_t b) { rl = l, rt = t, rr = r, rb = b; }
    void record(int32_t k, int32_t d, int32_t j) {
        if (kind == -1 || d < best) kind = k, best = d, group = gi, enemy = j;
    }
    bool shielded(const EnemyGroup& g, size_t j) const { return pl.f_1f8 != 0 && g.f_fc[j] >= 1; }
    // a shot's hit: recorded, or a near miss when shielded
    void shot(const EnemyGroup& g, size_t j, int32_t d) {
        if (!shielded(g, j)) record(0, d, int32_t(j));
        else near_miss(c);
    }
    static int32_t ray(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t px, int32_t py, int32_t dx, int32_t dy) {
        return core::ray_hit(x0, y0, x1, y1, px, py, dx, dy);
    }
    // the box (l, t, r, b) touches the sweep (the ship's box at either end, or the sweep's line across an edge)
    bool touches(int32_t l, int32_t t, int32_t r, int32_t b) const {
        using core::boxes_overlap;
        using core::segments_cross;
        return boxes_overlap(ax - 0x100, ay - 0x100, ax + 0x100, ay + 0x100, l, t, r, b) ||
               boxes_overlap(bx - 0x100, by - 0x100, bx + 0x100, by + 0x100, l, t, r, b) ||
               segments_cross(ax, ay, bx, by, l, t, l, b) || segments_cross(ax, ay, bx, by, r, t, r, b) ||
               segments_cross(ax, ay, bx, by, l, t, r, t) || segments_cross(ax, ay, bx, by, l, b, r, b);
    }
    // the edges (bottom, left, right, top) met by the ray from (px, py) along (dx, dy): the first one, or -1
    static int32_t edges(int32_t l, int32_t t, int32_t r, int32_t b, int32_t px, int32_t py, int32_t dx, int32_t dy) {
        int32_t d;
        if ((d = ray(l, b, r, b, px, py, dx, dy)) >= 0) return d;
        if ((d = ray(l, t, l, b, px, py, dx, dy)) >= 0) return d;
        if ((d = ray(r, t, r, b, px, py, dx, dy)) >= 0) return d;
        return ray(l, t, r, t, px, py, dx, dy);
    }
    // a box: how far along the sweep it is met, or -1
    int32_t box(int32_t l, int32_t t, int32_t r, int32_t b) const {
        if (!touches(l, t, r, b)) return -1;
        return edges(l, t, r, b, bx, by, sub(ax, bx), sub(ay, by));
    }
    // the box the reaches make round (x, y)
    int32_t reach_box(int32_t x, int32_t y) const { return box(sub(x, rl), sub(y, rt), add(x, rr), add(y, rb)); }
    // type 4's boxes: the edges taken while they hit (the last one tried counts, even a miss)
    int32_t box_odd(int32_t l, int32_t t, int32_t r, int32_t b, bool& hit) const {
        hit = touches(l, t, r, b);
        if (!hit) return -1;
        int32_t dx = sub(ax, bx), dy = sub(ay, by);
        int32_t d = ray(l, b, r, b, bx, by, dx, dy);
        if (d < 0) return d;
        if ((d = ray(l, t, l, b, bx, by, dx, dy)) < 0) return d;
        if ((d = ray(r, t, r, b, bx, by, dx, dy)) < 0) return d;
        return ray(l, t, r, t, bx, by, dx, dy);
    }
    // a line from (x0, y0) to (x1, y1) against the ship: the sweep and the box edges it crosses, then
    // how far along the line (from its end) it meets them, or -1
    int32_t line(int32_t x0, int32_t y0, int32_t x1, int32_t y1) const {
        using core::segments_cross;
        int32_t l = ax - 0x100, r = ax + 0x100, t = ay - 0x100, b = ay + 0x100;
        if (!segments_cross(x0, y0, x1, y1, bx, by, ax, ay) && !segments_cross(x0, y0, x1, y1, l, t, l, b) &&
            !segments_cross(x0, y0, x1, y1, r, t, r, b) && !segments_cross(x0, y0, x1, y1, l, t, r, t) &&
            !segments_cross(x0, y0, x1, y1, l, b, r, b))
            return -1;
        int32_t dx = sub(x0, x1), dy = sub(y0, y1), d;
        if ((d = ray(ax, ay, bx, by, x1, y1, dx, dy)) >= 0) return d;
        return edges(l, t, r, b, x1, y1, dx, dy);
    }
    // an enemy's line from (x0, y0) to (x1, y1) when the ends differ
    void body_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t j) {
        if (x0 == x1 && y0 == y1) return;
        int32_t d = line(x0, y0, x1, y1);
        if (d >= 0) record(1, d, j);
    }
    // an enemy's box (by the reaches) round (x, y)
    void body(int32_t x, int32_t y, int32_t j) {
        int32_t d = reach_box(x, y);
        if (d >= 0) record(1, d, j);
    }
    // ship 4's lock-ons (two lists of 20, while their state is 5-9) hold enemy k of g: it can't hurt
    bool held(const EnemyGroup& g, int32_t k) const {
        if (pl.mode_04 != 4) return false;
        const LockOnsGuess& l = *c.locks;
        for (size_t n = 0; n < 2; n++) {
            if (l.ship4_state[n] <= 4 || l.ship4_state[n] >= 10) continue;
            for (size_t j = 0; j < 20; j++)
                if (l.ship4_group[20 * n + j] == g.index_guess && l.ship4_enemy[20 * n + j] == k) return true;
        }
        return false;
    }
    // shots with a box round them: those with live (gate) set, past ship 4's lock-ons when asked
    template <class Gate>
    void boxes(const EnemyGroup& g, int32_t l, int32_t t, int32_t r, int32_t b, bool lockable, Gate live) {
        reach(l, t, r, b);
        for (int32_t k = 0; k < g.count; k++) {
            size_t j = size_t(k);
            if (!live(j) || (lockable && held(g, k))) continue;
            int32_t d = reach_box(g.x[j], g.y[j]);
            if (d >= 0) shot(g, j, d);
        }
    }
    // line shots in state 1 from their place to the end (ex, ey)
    template <class End>
    void lines(const EnemyGroup& g, End end) {
        for (int32_t k = 0; k < g.count; k++) {
            size_t j = size_t(k);
            if (g.f_cc[j] != 1) continue;
            int32_t ex = 0, ey = 0;
            end(j, ex, ey);
            if (g.x[j] == ex && g.y[j] == ey) continue;
            int32_t d = line(g.x[j], g.y[j], ex, ey);
            if (d >= 0) shot(g, j, d);
        }
    }
    // a box from a table row at address a: reaches (left, up, right, down)
    void reach_at(uint32_t a) { reach(word(a), word(a + 4), word(a + 8), word(a + 12)); }

    void attached(const EnemyGroup& g);
    void main_group(const EnemyGroup& g);
    void type_0b(const EnemyGroup& g);
    void type_36(const EnemyGroup& g);
    void type_4b(const EnemyGroup& g);
    void bunkers();
};

void Coll::attached(const EnemyGroup& g) {
    auto on = [&](size_t j) { return g.f_cc[j] != 0; };
    switch (g.type) {
    case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30: {
        bool wide = g.type == 3;
        boxes(g, wide ? 0x300 : 0x100, wide ? 0x100 : 0x300, wide ? 0x300 : 0x100, wide ? 0x100 : 0x300, true,
              [&](size_t j) { return g.f_cc[j] != -1; });
        return;
    }
    case 2:   // the snake: segments between its first four points
        if (g.f_cc[0] == 0) return;
        for (size_t k = 0; k < 3; k++) {
            if (g.x[k] == g.x[k + 1] && g.y[k] == g.y[k + 1]) continue;
            int32_t d = line(g.x[k], g.y[k], g.x[k + 1], g.y[k + 1]);
            if (d < 0) continue;
            if (shielded(g, 0)) return near_miss(c);
            record(0, d, 0);
        }
        return;
    case 4: {   // a column of boxes rising from it, as many as +0xEC frames / the rate
        if (g.f_cc[0] == 0) return;
        reach(0x700, 0x700, 0x600, 0x600);
        int32_t r30 = mul(c.world->frame_rate(), 30);
        int32_t x = g.x[0], top = sub(g.y[0], 0x700);
        for (int32_t n = 0; n < core::div(mul(g.f_ec[0], 30), r30); n++, top = sub(top, 0xE00)) {
            bool hit = false;
            int32_t d = box_odd(sub(x, 0x700), top, add(x, 0x600), add(top, 0xD00), hit);
            if (!hit) continue;
            if (shielded(g, 0)) return near_miss(c);
            record(0, d, 0);
        }
        return;
    }
    case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
    case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
        return boxes(g, 0x400, 0x400, 0x300, 0x300, true, on);
    case 9: case 0x17:   // line shots to (params[k], params[k + 6])
        // (a group of 10 is made (enemy 0x16's slot 5): the original reads shot 9's end one word past
        // the 15 params, the heap's spare word, 0 here)
        return lines(g, [&](size_t j, int32_t& ex, int32_t& ey) {
            ex = g.params[j], ey = param(g, j + 6);
        });
    case 0x0E: case 0x2F:   // to (params[k], params[k + 4])
        return lines(g, [&](size_t j, int32_t& ex, int32_t& ey) { ex = g.params[j], ey = param(g, j + 4); });
    case 0x14: case 0x15: case 0x28: case 0x2D: case 0x22: case 0x2E: case 0x35:
        return boxes(g, 0x400, 0x400, 0x400, 0x400, true, on);
    case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
        return boxes(g, 0x700, 0x700, 0x600, 0x600, false, [&](size_t j) { return g.hp[j] > 0; });
    case 0x1E: case 0x32:
        return boxes(g, 0x700, 0x700, 0x600, 0x600, true, on);
    case 0x1F: {   // the beam: params[0] pixels wide, from 0x90 above it to the bottom
        if (g.f_cc[0] <= 1) return;
        int32_t w = g.params[0];
        reach(int32_t(uint32_t(w) << 8) >> 1, 0x9000, int32_t(uint32_t(add(w, 1)) << 8) >> 1, sub(0xF000, g.y[0]));
        int32_t d = box(sub(g.x[0], rl), sub(g.y[0], 0x9000), add(g.x[0], rr), 0xF000);
        if (d >= 0) shot(g, 0, d);
        return;
    }
    case 0x24:
        return boxes(g, 0x400, 0xF00, 0x400, 0xE00, true, on);
    case 0x25:   // a trail behind it: its speed * 0x3200 / 0x800
        return lines(g, [&](size_t j, int32_t& ex, int32_t& ey) {
            ex = sub(g.x[j], core::div(mul(g.speed_x[j], 0x3200), 0x800));
            ey = sub(g.y[j], core::div(mul(g.speed_y[j], 0x3200), 0x800));
        });
    case 0x26: {   // rows of 15 flat lines (the ends of a row wider); one near miss a row
        bool spare = true;
        for (int32_t k = 0; k < g.count; k++) {
            size_t j = size_t(k);
            int32_t m = core::rem(k, 15);
            if (m == 0) spare = true;
            if (g.f_cc[j] != 1) continue;
            int32_t half = (m == 0 || m == 14 ? 0x3600 : 0x1800) >> 1;
            int32_t l = sub(g.x[j], half), r = add(g.x[j], half);
            if (l == r) continue;
            int32_t d = line(l, g.y[j], r, g.y[j]);
            if (d < 0) continue;
            if (!shielded(g, j) || !spare) {
                record(0, d, k);
            } else {
                near_miss(c);
                spare = false;
            }
        }
        return;
    }
    case 0x2A: case 0x2B: case 0x2C:   // spokes: params[k] long at angle params[k + 4]
        return lines(g, [&](size_t j, int32_t& ex, int32_t& ey) {
            ex = add(mul(core::icos(param(g, j + 4)), g.params[j]), g.x[j]);
            ey = add(mul(core::isin(param(g, j + 4)), g.params[j]), g.y[j]);
        });
    default:
        return;
    }
}

// boss 0x0B: one box, or (state 2) up to nine beams, each met along the way to its middle
void Coll::type_0b(const EnemyGroup& g) {
    if (g.hp[0] <= 0) return;
    int32_t st = g.f_cc[0], x0 = g.x[0];
    if (st == 1 || st == 3) {
        reach(0xD00, 0x800, 0xD00, 0x800);
        return body(x0, g.y[0], 0);
    }
    if (st != 2) return;
    const auto& p = g.params;
    int32_t bot = sub(g.y[0], 0x980);
    for (size_t i = 0; i < 9; i++, bot = add(bot, 0x200)) {
        int32_t v = p[i];
        if (v < 1) {
            if (v == -1) break;
            continue;
        }
        int32_t w = p[10], half, mid;
        auto third = [](int32_t n) { return core::div(n, 3) >> 1; };
        if (x0 < 0xD501) {   // the beams go right
            if (v == 5) half = third(int32_t(uint32_t(w) << 8)), mid = sub(add(half, x0), 0x1180);
            else if (v == 4) half = third(int32_t(uint32_t(w) << 9)), mid = sub(add(half, x0), 0x1180);
            else if (v == 3) half = int32_t(uint32_t(w) << 8) >> 1, mid = sub(add(half, x0), 0x1180);
            else half = third(int32_t(uint32_t(w) << (v == 2 ? 9 : 8))), mid = add(sub(p[9], half), 0x1180);
        } else {   // left
            if (v == 5) half = third(int32_t(uint32_t(w) << 8)), mid = add(sub(x0, half), 0x1180);
            else if (v == 4) half = third(int32_t(uint32_t(w) << 9)), mid = add(sub(x0, half), 0x1180);
            else if (v == 3) half = int32_t(uint32_t(w) << 8) >> 1, mid = add(sub(x0, half), 0x1180);
            else half = third(int32_t(uint32_t(w) << (v == 2 ? 9 : 8))), mid = sub(add(half, p[9]), 0x1180);
        }
        reach(half, 0x100, half, 0x100);
        int32_t l = sub(mid, half), r = add(mid, half), t = sub(bot, 0x200);
        if (!touches(l, t, r, bot)) continue;
        int32_t d = edges(l, t, r, bot, bx, by, sub(mid, bx), sub(sub(bot, 0x100), by));
        if (d >= 0) record(1, d, 0);
    }
}

// boss 0x36: its box, six arms from its middle, and (state 2 on) arms growing from each arm's end
// towards the next. The arms are met by three lines along the sweep, not the ship's box.
void Coll::type_36(const EnemyGroup& g) {
    if (g.hp[0] <= 0 || g.f_cc[0] == 0) return;
    reach(0x1400, 0x1400, 0x1300, 0x1300);
    body(g.x[0], g.y[0], 0);
    auto arm = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t j) {
        using core::segments_cross;
        if (!segments_cross(x0, y0, x1, y1, ax, ay, bx, by) &&
            !segments_cross(x0, y0, x1, y1, add(ax, 0x100), ay, sub(bx, 0x100), by) &&
            !segments_cross(x0, y0, x1, y1, sub(ax, 0x100), ay, add(bx, 0x100), by))
            return;
        int32_t dy = sub(ay, by), d = ray(x0, y0, x1, y1, bx, by, sub(ax, bx), dy);
        if (d < 0) d = ray(x0, y0, x1, y1, add(ax, 0x100), by, sub(sub(bx, ax), 0x200), dy);
        if (d < 0) d = ray(x0, y0, x1, y1, sub(ax, 0x100), by, add(sub(bx, ax), 0x200), dy);
        if (d >= 0) record(1, d, j);
    };
    for (int32_t k = 1; k <= 6; k++) {
        size_t j = size_t(k);
        int32_t x1 = g.x[j], y1 = g.y[j];
        arm(g.x[0], g.y[0], x1, y1, k);
        if (g.f_cc[0] <= 1) continue;
        size_t n = size_t(core::rem(k, 6) + 1);
        int32_t div = core::div(mul(c.world->frame_rate(), 900), 0x1E);
        int32_t ex = add(core::div(mul(sub(g.x[n], x1), g.f_ec[j]), div), x1);
        int32_t ey = add(core::div(mul(sub(g.y[n], y1), g.f_ec[j]), div), y1);
        arm(x1, y1, ex, ey, k);
    }
}

// boss 0x4B: its box, then by state its parts and their paths, a row of lines, or a ring
void Coll::type_4b(const EnemyGroup& g) {
    int32_t st = g.f_cc[0];
    if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17) return;
    reach(0x2000, 0x2000, 0x1F00, 0x1F00);
    body(g.x[0], g.y[0], 0);
    if (st >= 2 && st <= 9) {
        for (int32_t k = 1; k < g.count; k++) {
            size_t j = size_t(k);
            if (g.f_cc[j] == 0) continue;
            if (g.hp[j] > 0) {
                reach(0x800, 0x800, 0x700, 0x700);
                body(g.x[j], g.y[j], k);
            }
            // the path to the part: up to three points (0x82035AF0), then the part itself while
            // fewer than the path's count (0x82035A64) are out (these record the group's count as
            // the enemy too, as the original)
            int32_t idx = add(mul(sub(st, 2) >> 1, 10), k);
            uint32_t pts = 0x82035AF0u + uint32_t(mul(idx, 0x18));
            int32_t px = g.x[0], py = g.y[0];
            int32_t n = g.params[j - 1];
            for (int32_t i = 0; i < n; i++) {
                int32_t qx = word(pts + 8 * uint32_t(i)), qy = word(pts + 8 * uint32_t(i) + 4);
                body_line(px, py, qx, qy, g.count);
                px = qx, py = qy;
                n = g.params[j - 1];
            }
            if (n < word(0x82035A64u + 4 * uint32_t(idx))) body_line(px, py, g.x[j], g.y[j], g.count);
        }
    } else if (st >= 0x0B && st <= 0x10) {
        for (size_t k = 5; k < 10; k++) {
            if (g.x[k] == g.x[k + 1] && g.y[k] == g.y[k + 1]) continue;
            int32_t d = line(g.x[k], g.y[k], g.x[k + 1], g.y[k + 1]);
            if (d < 0) continue;
            if (pl.f_1f8 != 0 && g.f_fc[5] > 0) return near_miss(c);
            record(1, d, int32_t(k));
        }
    } else if (st == 0x15 || st == 0x16) {   // the ring: inside +0xEC frames' worth of pixels of part 1
        int32_t d = int32_t(core::distance(ax, ay, g.x[1], g.y[1]));
        int32_t r = core::div(mul(g.f_ec[1], 0x1E), mul(c.world->frame_rate(), 0x1E));
        if (d > int32_t(uint32_t(r) << 8)) return;
        if (pl.f_1f8 != 0 && g.f_fc[1] >= 1) return near_miss(c);
        record(1, d, 1);
    }
}

void Coll::main_group(const EnemyGroup& g) {
    const auto& p = g.params;
    if (g.x.empty()) return;   // (a group never used: the original's free groups match no case below)
    int32_t x0 = g.x[0], y0 = g.y[0];
    switch (g.type) {
    case 2: case 5: case 6: case 7: case 8: case 10: case 0x17: case 0x2D: case 0x2E: case 0x3C:
        // the formations: a box by the enemy's state (0x82035710; type 2's state counts from 1, in 6s)
        for (int32_t k = 0; k < g.count; k++) {
            size_t j = size_t(k);
            if (g.hp[j] <= 0) continue;
            if ((g.type == 10 || g.type == 0x2E) && ((g.f_cc[j] == 0 && g.f_ec[j] >= 3) || g.f_cc[j] == 2)) continue;
            int32_t row = g.type == 2 ? core::rem(sub(g.state[j], 1), 6) : g.state[j];
            reach_at(0x82035710u + 16 * uint32_t(row));
            body(g.x[j], g.y[j], k);
        }
        return;
    case 0x0B:
        return type_0b(g);
    case 0x0C: case 0x0D: case 0x16: case 0x50:
        if (g.type == 0x16) reach(0xC00, 0xF00, 0xC00, 0xE00);
        else reach(0x800, 0x400, 0x700, 0x300);
        for (int32_t k = 0; k < g.count; k++)
            if (g.hp[size_t(k)] > 0) body(g.x[size_t(k)], g.y[size_t(k)], k);
        return;
    case 0x0E: case 0x0F: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1C: case 0x20: case 0x21:
    case 0x27: case 0x28: case 0x29: case 0x2A: case 0x33: case 0x34: case 0x35: case 0x46: {
        // one box round the first enemy, by the type (and its state)
        if (g.hp[0] <= 0) return;
        int32_t st = g.state[0], cc = g.f_cc[0];
        switch (g.type) {
        case 0x0E: reach(0x800, 0x800, 0x800, 0x800); break;
        case 0x0F:
            if (cc == 1) return;
            reach(0x1800, 0x500, 0x1700, 0x500);
            break;
        case 0x11: case 0x12: {   // by params[2] (5.. flip it up and down), params[0] set flips it left and right
            // (type 0x12's own table is 0x82035810, but flipped left and right with params[2] < 5 it
            // reads type 0x11's: as the original)
            uint32_t tab = g.type == 0x11 ? 0x820357C0u : 0x82035810u;
            int32_t s = p[2];
            bool up = s >= 5;
            if (up) s = sub(s, 5);
            if (p[0] != 0 && !up) tab = 0x820357C0u;
            uint32_t r = tab + uint32_t(mul(s, 16));
            int32_t e0 = word(r), e1 = word(r + 4), e2 = word(r + 8), e3 = word(r + 12);
            if (up) std::swap(e1, e3);
            if (p[0] != 0) std::swap(e0, e2);
            reach(e0, e1, e2, e3);
            break;
        }
        case 0x13:
            if (st == 0) reach(0x1300, 0x1300, 0x1200, 0x1200);
            else reach(0x1300, 0x1200, 0x1200, 0x1300);
            break;
        case 0x14:
            if (st == 0) reach(0x1200, 0x1300, 0x1100, 0x1200);
            else reach(0x1300, 0x1100, 0x1200, 0x1200);
            break;
        case 0x19:
            if (cc == 0 && g.f_ec[0] > 2) return;
            reach(0xE00, 0xD00, 0xD00, 0xD00);
            break;
        case 0x1C:
            if (cc == 0) return;
            reach(0x700, 0x800, 0x600, 0x700);
            break;
        case 0x20:
            if (cc == 0) return;
            reach(0xC00, 0xD00, 0xB00, 0xD00);
            break;
        case 0x21: {   // grows with params[6] (in 1/1000)
            int32_t a = core::div(mul(p[6], 0x1B00), 1000), b = core::div(mul(p[6], 0x1A00), 1000);
            reach(a, a, b, b);
            break;
        }
        case 0x27:
            if (st == 0) reach(0x1500, 0x2500, 0x1300, 0x2500);
            else if (st == 1) reach(0x2500, 0x1500, 0x2500, 0x1300);
            else if (st == 2) reach(0x1300, 0x2500, 0x1500, 0x2500);
            else reach(0x2500, 0x1300, 0x2500, 0x1500);
            break;
        case 0x28:
            if (cc == 0) return;
            reach(0x3800, 0xD00, 0x3700, 0xC00);
            break;
        case 0x29:
            if (cc == 0) return;
            reach(0x1A00, 0x2800, 0x1A00, 0x2800);
            break;
        case 0x2A:
            if (cc == 0) return;
            reach(0x2300, 0x2B00, 0x2300, 0x2B00);
            break;
        case 0x33:
            if (cc == 0) return;
            reach(0x2900, 0x1E00, 0x2900, 0x1E00);
            break;
        case 0x34:
            if (cc == 0) return;
            reach(0xE00, 0x3700, 0xE00, 0x3500);
            break;
        case 0x35: reach(0x1000, 0x700, 0xF00, 0x600); break;
        case 0x46: reach(0x2700, 0x2700, 0x2700, 0x2700); break;
        default: break;
        }
        return body(x0, y0, 0);
    }
    case 0x10:   // its box, then five lines (params[i], params[i + 6]) to the next
        if (g.hp[0] <= 0) return;
        reach(0x400, 0x400, 0x300, 0x300);
        body(x0, y0, 0);
        for (size_t i = 0; i < 5; i++) body_line(p[i], p[i + 6], p[i + 1], p[i + 7], 0);
        return;
    case 0x18:   // its box, then lines out to each other part
        if (g.hp[0] <= 0) return;
        reach(0x900, 0x900, 0x800, 0x800);
        body(x0, y0, 0);
        for (int32_t k = 1; k < g.count; k++) body_line(x0, y0, g.x[size_t(k)], g.y[size_t(k)], k);
        return;
    case 0x1D: case 0x32: {   // three (two) boxes round the first from 0x82035790 (0x82035860)
        if (g.hp[0] <= 0 || g.f_cc[0] == 0) return;
        bool t1d = g.type == 0x1D;
        for (uint32_t i = 0; i < (t1d ? 3u : 2u); i++) {
            reach_at((t1d ? 0x82035790u : 0x82035860u) + 16 * i);
            body(x0, y0, 0);
        }
        return;
    }
    case 0x1E: case 0x1F: case 0x38:
        if (g.type != 0x38) {
            if (p[5] > 1000) return;
            reach(0x900, 0xB00, 0x900, 0xA00);
        }
        for (int32_t k = 0; k < g.count; k++) {
            size_t j = size_t(k);
            if (g.hp[j] <= 0) continue;
            if (g.type == 0x38) {
                if (k == 0) reach(0x7500, 0xB00, 0x7400, 0xA00);
                else reach(0x700, 0x1700, 0x600, 0x1600);
            }
            body(g.x[j], g.y[j], k);
        }
        return;
    case 0x22:
        if (g.f_cc[0] == 0) return;
        for (int32_t k = 0; k < g.count; k++) {
            if (k == 0) reach(0xD00, 0xD00, 0xD00, 0xD00);
            else reach(0x600, 0x600, 0x600, 0x600);
            body(g.x[size_t(k)], g.y[size_t(k)], k);
        }
        return;
    case 0x36:
        return type_36(g);
    case 0x37:   // state 4: a bar params[2] wide; state 3: part 10
        if (g.f_cc[0] == 4) {
            if (g.hp[0] <= 0) return;
            int32_t h = p[2] >> 1;
            reach(h, 0x600, h, 0x600);
            return body(x0, y0, 0);
        }
        if (g.f_cc[0] != 3 || g.hp[10] < 1) return;
        reach(0x500, 0x500, 0x500, 0x500);
        return body(g.x[10], g.y[10], 10);
    case 0x47: {   // its rings (three in states 9-11), then the parts
        int32_t st = g.f_cc[0];
        if (g.hp[0] <= 0 || st == 0 || st == 1) return;
        int32_t rings = (st == 9 || st == 10 || st == 11) ? 3 : 1;
        for (int32_t k = 0; k < rings; k++) {
            int32_t boxes = 1;
            if (k == 0) reach(0x1600, 0xF00, 0x1600, 0xF00), boxes = 2;
            else if (k == 1) reach(0x500, 0xF00, 0x500, 0xF00);
            else reach(add(p[11] >> 1, 0xF00), 0x500, add(p[11] >> 1, 0x1000), 0x500);
            for (int32_t m = 0; m < boxes; m++) {
                if (m != 0) reach_at(0x82035888u + 16 * uint32_t(k * 2 + m));
                body(x0, y0, 0);
            }
        }
        reach(0x700, 0x700, 0x700, 0x700);
        for (int32_t k = 1; k < g.count; k++)
            if (g.hp[size_t(k)] > 0) body(g.x[size_t(k)], g.y[size_t(k)], k);
        return;
    }
    case 0x48: {   // 23 boxes as offsets from it (0x820358C8) while it's up, then its parts
        if (g.f_cc[0] > 0) {
            for (uint32_t i = 0; i < 23; i++) {
                uint32_t r = 0x820358C8u + 16 * i;
                reach_at(r);
                int32_t d = box(add(rl, x0), add(rt, y0), add(rr, x0), add(rb, y0));
                if (d >= 0) record(1, d, 0);
            }
        }
        for (int32_t k = 1; k < g.count; k++) {
            size_t j = size_t(k);
            if (g.hp[j] <= 0) continue;
            if (k == 1) reach(0x1E00, 0x400, 0x1E00, 0x400);
            else if (k <= 8) reach(0x700, 0x900, 0xA00, 0x800);
            else if (k < 0x10) reach(0xA00, 0x900, 0x700, 0x800);
            else if (k <= 0x11) reach(0x3800, 0x300, 0x3800, 0x200);
            else if (k <= 0x25) reach(0x500, 0x700, 0x500, 0x600);
            else if (k <= 0x2D) reach(0x1600, 0x1200, 0x1500, 0x1100);
            else if (k <= 0x31) reach(0x3700, 0x1600, 0x3700, 0x1600);
            else if (k <= 0x33) reach(0x700, 0x800, 0xA00, 0x900);
            else if (k <= 0x35) reach(0xA00, 0x800, 0x700, 0x900);
            else if (k <= 0x37) reach(0x500, 0xA00, 0x400, 0x900);
            else if (k <= 0x39) reach(0x300, 0x400, 0x200, 0x300);
            else if (k == 0x3A) reach(0x2400, 0xA00, 0x2300, 0xA00);
            body(g.x[j], g.y[j], k);
        }
        return;
    }
    case 0x49:   // three boxes round it (0x82035A38), then lines out to its parts
        if (g.hp[0] <= 0) return;
        for (uint32_t i = 0; i < 3; i++) {
            reach_at(0x82035A38u + 16 * i);
            body(x0, y0, 0);
        }
        for (int32_t k = 1; k < g.count; k++) body_line(x0, y0, g.x[size_t(k)], g.y[size_t(k)], k);
        return;
    case 0x4B:
        return type_4b(g);
    case 0x5A: case 0x5B: {   // a box at one side of it by the side (params[6] / params[5])
        bool a = g.type == 0x5A;
        int32_t side = a ? p[6] : p[5], w = a ? p[7] : p[6], h = a ? p[8] : p[7];
        int32_t cx = x0, cy = y0, hw, hh;
        if (side == 0 || side == 1) {
            hw = p[1] >> 1, hh = (a ? p[8] : p[7]) >> 1;
            cx = side == 0 ? add(sub(x0, w >> 1), hw) : sub(add(x0, w >> 1), hw);
        } else {
            hw = w >> 1, hh = p[2] >> 1;
            cy = side == 2 ? add(sub(y0, h >> 1), hh) : sub(add(y0, h >> 1), hh);
        }
        reach(hw, hh, hw, hh);
        return body(cx, cy, 0);
    }
    default:
        return;
    }
}

// the bunker tiles (kind 2): the first one met stops everything
void Coll::bunkers() {
    for (int u = 0; u < 2 && kind != 2; u++) {
        const int32_t* half = &pl.fx_tab[size_t(27 * u)];
        if (half[4] == 0) continue;
        int32_t hx = half[10] >> 8, hy = half[13] >> 8;
        for (int32_t row = half[22]; row <= half[25] && kind != 2; row++) {
            for (int32_t col = half[16]; col <= half[19] && kind != 2; col++) {
                uint8_t v = pl.bunker_tiles[size_t(u)][size_t(int64_t(mul(half[4], row)) + col)];
                if ((v & 0x3F) == 0) continue;
                int shape = (v & 0x3F) - 1;
                if (shape >= 28 || T::kTiles[shape * 4][0] == -1) continue;
                bool fx = v & 0x40, fy = v & 0x80;
                int32_t ox = int32_t(((uint32_t(hx) - (fx ? uint32_t(-15) : 16u) + uint32_t(mul(col, 30)) + 0xF) & 0xFFFFFF) << 8);
                int32_t oy = int32_t(((uint32_t(hy) - (fy ? uint32_t(-15) : 16u) + uint32_t(mul(row, 30)) + 0xF) & 0xFFFFFF) << 8);
                for (int k = 0; k < 4; k++) {
                    const int32_t* e = T::kTiles[shape * 4 + k];
                    if (e[0] == -1) break;
                    int32_t x0 = add(ox, fx ? -e[0] : e[0]), x1 = add(ox, fx ? -e[2] : e[2]), x2 = add(ox, fx ? -e[4] : e[4]);
                    int32_t y0 = add(oy, fy ? -e[1] : e[1]), y1 = add(oy, fy ? -e[3] : e[3]), y2 = add(oy, fy ? -e[5] : e[5]);
                    bool near = core::segments_cross(x0, y0, x1, y1, bx, by, ax, ay) || core::segments_cross(x1, y1, x2, y2, bx, by, ax, ay) ||
                                core::segments_cross(x2, y2, x0, y0, bx, by, ax, ay) || core::point_in_triangle(x0, y0, x1, y1, x2, y2, ax, ay);
                    if (!near) continue;
                    int32_t dx = sub(ax, bx), dy = sub(ay, by);
                    int32_t d = ray(x0, y0, x1, y1, bx, by, dx, dy);
                    if (d < 0) d = ray(x1, y1, x2, y2, bx, by, dx, dy);
                    if (d < 0) d = ray(x2, y2, x0, y0, bx, by, dx, dy);
                    if (d >= 0 && (kind == -1 || d < best)) kind = 2, best = d;
                    break;
                }
            }
        }
    }
}

}  // namespace

void collide_player(EnemyContext& c) {   // 0x8221F2C8
    PlayerGuess& pl = *c.player;
    if (pl.f_30 != 1) return;
    Coll k{c, pl};
    const int32_t* off = kShipCentre[size_t(pl.mode_04)];
    k.ax = add(pl.pos_x_guess, off[0]);
    k.bx = add(pl.prev_x_10, off[0]);
    k.ay = add(pl.pos_y_guess, off[1]);
    k.by = add(pl.prev_y_14, off[1]);
    if (k.ax == k.bx) k.ax = sub(k.ax, 0x180), k.bx = add(k.bx, 0x180);
    if (k.ay == k.by) k.ay = sub(k.ay, 0x180), k.by = add(k.by, 0x180);
    for (k.gi = 0; k.gi < kAttachedCount; k.gi++) k.attached((*c.attached)[size_t(k.gi)]);
    for (k.gi = 0; k.gi < kGroupCount; k.gi++) k.main_group((*c.groups)[size_t(k.gi)]);
    k.bunkers();
    if (c.game_mode_guess == 16) c.world->net_collide_guess(k.best, k.kind, k.group, k.enemy);
    player_hit(c, k.ax, k.ay, k.kind, k.group, k.enemy);
}

}  // namespace game
