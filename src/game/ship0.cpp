// Ship 0 (0x821F5DD0): each of the player's 10 shots is swept from last frame's place to this one
// against every enemy's box, the bunker boxes and the bunker tiles; the nearest hit counts.
//
// The original keeps the box reaches (left, up, right, down) in four variables that live through
// the whole shot: 0x48's parts past 0x3A test with whatever box came last. Kept here as `box`.
#include "game/enemies.h"
#include "game/shot_tables.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <algorithm>
#include <functional>

namespace game {
using core::add;
using core::mul;
namespace T = shot_tables;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }

struct Box { int32_t l = 0, t = 0, r = 0, b = 0; };   // reaches from the enemy's place

struct Sweep {
    // the shot: here (x, y), last frame (px, py), the step (dx, dy) scaled by the frame rate, and the
    // box swept by the shot (sx0, sy0)-(sx1, sy1)
    int32_t x, y, px, py, dx, dy, sx0, sy0, sx1, sy1;
    // the best hit so far: kind (-1 none, 0 attached, 1 main, 2 bunker), group, enemy, point, distance
    int32_t kind = -1, group = -1, enemy = -1, hx = 0, hy = 0, dist = 0;
    bool better(int32_t d) const { return hit_now || kind == -1 || d < dist; }
    void take(int32_t k, int32_t g, int32_t e, int32_t d, const int32_t* at) {
        if (hit_now) {   // ship 7: every touch is a hit, there and then
            hits++;
            hit_now(g, e, at);
            return;
        }
        kind = k, group = g, enemy = e, dist = d, hx = at[0], hy = at[1];
    }
    // ship 7 (0x8216C7A8): it hits all it touches (hit_now); its lone bodies' rays step (dy, dy); its
    // beam rays step the unscaled y - py; no 0x5A/0x5B. Its pods (0x8216FF38) only need to touch
    // (touch_only): the hit is where the shot is.
    std::function<void(int32_t, int32_t, const int32_t*)> hit_now;
    int32_t hits = 0;
    bool ship7 = false, touch_only = false;
    bool no_wall = false;   // ship 9 (0x821EB9B8): no 0x1F wall
    int32_t line_dy() const { return ship7 ? sub(y, py) : dy; }
    // the ray from last frame's place along the step against the line (x0,y0)-(x1,y1)
    int32_t ray(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t* at) const { return core::ray_hit(x0, y0, x1, y1, px, py, dx, dy, at); }
    bool overlaps(int32_t l, int32_t t, int32_t r, int32_t b) const {
        if (!box5) return core::boxes_overlap(sx0, sy0, sx1, sy1, l, t, r, b);
        // ship 5: its box here or last frame, or its path across a side
        const int32_t* k = box5;
        return core::boxes_overlap(sub(x, k[0]), sub(y, k[1]), add(x, k[2]), add(y, k[3]), l, t, r, b) ||
               core::boxes_overlap(sub(px, k[0]), sub(py, k[1]), add(px, k[2]), add(py, k[3]), l, t, r, b) ||
               core::segments_cross(x, y, px, py, l, t, l, b) || core::segments_cross(x, y, px, py, r, t, r, b) ||
               core::segments_cross(x, y, px, py, l, t, r, t) || core::segments_cross(x, y, px, py, l, b, r, b);
    }
    // ship 5 (0x821FC9F8): the shot's reach by its kind (left, up, right, down), tested here and last frame
    const int32_t* box5 = nullptr;
    // type 2's boxes by state from another copy of the table (ships 4 and 5; its row 0 differs)
    uint32_t type2_tab = 0;
    // ship 4 (0x821E0540): the enemies in its bursting shots' lists stay out of the small attached
    // boxes; its 0x24 box is 0x2700 each way; the 0x1F wall bursts the shot (wall4); type 2's boxes are
    // read from its own copy of the table (whose row 0, the words before it, differ)
    const LockOnsGuess* lists4 = nullptr;
    std::function<void()> wall4;
    bool listed(int32_t gi, int32_t k) const {
        if (!lists4) return false;
        for (size_t l = 0; l < 2; l++) {
            if (lists4->ship4_state[l] <= 4) continue;
            for (size_t j = 0; j < 20; j++)
                if (lists4->ship4_group[l * 20 + j] == gi && lists4->ship4_enemy[l * 20 + j] == k) return true;
        }
        return false;
    }
};

// a main group's enemy at (ex, ey) in the box (left/up/right/down reaches): the box's sides in turn
int32_t main_box(const Sweep& s, int32_t l, int32_t t, int32_t r, int32_t b, int32_t* at) {
    if (!s.overlaps(l, t, r, b)) return -1;
    if (s.touch_only) {
        at[0] = s.x, at[1] = s.y;
        return 0;
    }
    int32_t d = s.ray(l, b, r, b, at);
    if (d < 0) d = s.ray(l, t, l, b, at);
    if (d < 0) d = s.ray(r, t, r, b, at);
    if (d < 0) d = s.ray(l, t, r, t, at);
    return d;
}
int32_t main_box(const Sweep& s, int32_t ex, int32_t ey, const Box& k, int32_t* at) {
    return main_box(s, sub(ex, k.l), sub(ey, k.t), add(k.r, ex), add(k.b, ey), at);
}
void try_main(Sweep& s, int32_t gi, int32_t e, int32_t ex, int32_t ey, const Box& k) {
    int32_t at[2];
    int32_t d = main_box(s, ex, ey, k, at);
    if (d >= 0 && s.better(d)) s.take(1, gi, e, d, at);
}
// an attached group's enemy: the original's second and third lines are not the box's sides
// (x - l + ... y + up), kept as they are
void try_attached(Sweep& s, int32_t gi, int32_t e, int32_t ex, int32_t ey, const Box& k) {
    int32_t l = sub(ex, k.l), t = sub(ey, k.t), r = add(k.r, ex), b = add(k.b, ey);
    if (!s.overlaps(l, t, r, b)) return;
    int32_t at[2], yu = add(k.t, ey);
    int32_t d = s.ray(l, b, r, b, at);
    if (d < 0) d = s.ray(l, yu, add(k.l, ex), b, at);
    if (d < 0) d = s.ray(sub(ex, k.r), yu, r, b, at);
    if (d < 0) d = s.ray(l, yu, r, yu, at);
    if (d >= 0 && s.better(d)) s.take(0, gi, e, d, at);
}
// a line (x0,y0)-(x1,y1) of an enemy (a beam or a chain) against the shot's path
void try_line(Sweep& s, int32_t gi, int32_t e, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (s.box5 ? !core::segments_cross(x0, y0, x1, y1, s.x, s.y, s.px, s.py) : !core::segments_cross(x0, y0, x1, y1, s.x, s.sy0, s.px, s.sy1)) return;
    int32_t at[2] = {s.x, s.y};
    if (s.touch_only) return s.take(1, gi, e, 0, at);
    int32_t d = s.ray(x0, y0, x1, y1, at);
    if (d >= 0 && s.better(d)) s.take(1, gi, e, d, at);
}
// the same against the swept box's diagonals too (types 0x36, 0x4B)
void try_line3(Sweep& s, int32_t gi, int32_t e, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (s.box5) {   // ship 5: its path, and two lines across it (from here at y to last frame at py)
        int32_t l = s.box5[0], r = s.box5[2];
        if (!core::segments_cross(x0, y0, x1, y1, s.x, s.y, s.px, s.py) && !core::segments_cross(x0, y0, x1, y1, add(s.x, l), s.y, sub(s.px, r), s.py) &&
            !core::segments_cross(x0, y0, x1, y1, sub(s.x, r), s.y, add(s.px, l), s.py))
            return;
        int32_t at[2];
        int32_t d = core::ray_hit(x0, y0, x1, y1, s.px, s.py, sub(s.x, s.px), s.dy, at);
        if (d < 0) d = core::ray_hit(x0, y0, x1, y1, add(l, s.x), s.py, sub(sub(sub(s.px, l), s.x), r), s.dy, at);
        if (d < 0) d = core::ray_hit(x0, y0, x1, y1, sub(s.x, r), s.py, add(add(sub(r, s.x), s.px), l), s.dy, at);
        if (d >= 0 && s.better(d)) s.take(1, gi, e, d, at);
        return;
    }
    if (!core::segments_cross(x0, y0, x1, y1, s.x, s.sy0, s.px, s.sy1) && !core::segments_cross(x0, y0, x1, y1, s.sx0, s.sy0, s.sx1, s.sy1) &&
        !core::segments_cross(x0, y0, x1, y1, s.sx1, s.sy0, s.sx0, s.sy1))
        return;
    int32_t at[2] = {s.x, s.y};
    if (s.touch_only) return s.take(1, gi, e, 0, at);
    int32_t ldy = s.line_dy();
    int32_t d = core::ray_hit(x0, y0, x1, y1, s.px, s.py, sub(s.x, s.px), ldy, at);
    if (d < 0) d = core::ray_hit(x0, y0, x1, y1, s.sx1, s.py, sub(s.sx0, s.sx1), ldy, at);
    if (d < 0) d = core::ray_hit(x0, y0, x1, y1, s.sx0, s.py, sub(s.sx1, s.sx0), ldy, at);
    if (d >= 0 && s.better(d)) s.take(1, gi, e, d, at);
}

bool waiting(EnemyContext& c, int32_t cc, int32_t ec) { return cc == 0 && frames(c, 0x5A) <= ec; }   // (just made: not hit yet)

// the attached groups (kind 0). False: the shot is gone (type 0x1F's wall took it).
bool sweep_attached(EnemyContext& c, Sweep& s, Box& box, int32_t& shot) {
    PlayerGuess& p = *c.player;
    for (int32_t gi = 0; gi < kAttachedCount; gi++) {
        EnemyGroup& g = (*c.attached)[size_t(gi)];
        switch (g.type) {
        case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
            box = g.type == 3 ? Box{0x300, 0x100, 0x300, 0x100} : Box{0x100, 0x300, 0x100, 0x300};
            for (int32_t k = 0; k < g.count; k++)
                if (g.f_cc[size_t(k)] != -1 && !s.listed(gi, k)) try_attached(s, gi, k, g.x[size_t(k)], g.y[size_t(k)], box);
            break;
        case 0x14: case 0x15: case 0x28: case 0x2D:
            box = {0x400, 0x400, 0x400, 0x400};
            for (int32_t k = 0; k < g.count; k++)
                if (g.f_cc[size_t(k)] != 0 && !s.listed(gi, k)) try_attached(s, gi, k, g.x[size_t(k)], g.y[size_t(k)], box);
            break;
        case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
            box = {0x700, 0x700, 0x600, 0x600};
            for (int32_t k = 0; k < g.count; k++)
                if (g.f_cc[size_t(k)] != 0) try_attached(s, gi, k, g.x[size_t(k)], g.y[size_t(k)], box);
            break;
        case 0x1F:   // a wall from 0x9000 above down to 0xF000: it takes the shot, no hit
            if (g.f_cc[0] > 1 && !s.no_wall) {
                int32_t x0 = g.x[0], y0 = g.y[0];
                box = {mul(g.params[0], 0x100) >> 1, 0x9000, mul(add(g.params[0], 1), 0x100) >> 1, sub(0xF000, y0)};
                if (s.overlaps(sub(x0, box.l), sub(y0, 0x9000), add(box.r, x0), add(box.b, y0))) {
                    if (s.wall4) {
                        s.wall4();
                        return false;
                    }
                    shot = 0;
                    int32_t cap = T::kCap[0][size_t(p.f_28)];
                    c.locks->shots_spent_f0 = std::min(add(c.locks->shots_spent_f0, 1), cap);
                }
            }
            break;
        case 0x24:
            box = s.lists4 ? Box{0x2700, 0x2700, 0x2700, 0x2700} : Box{0x400, 0xF00, 0x400, 0xE00};
            for (int32_t k = 0; k < g.count; k++)
                if (g.f_cc[size_t(k)] != 0) try_attached(s, gi, k, g.x[size_t(k)], g.y[size_t(k)], box);
            break;
        default:
            break;
        }
        if (shot == 0) return false;
    }
    return true;
}

// the one-box kinds that test only enemy 0 (0x0B .. 0x46): false when this state has no box
bool lone_box(EnemyContext& c, const EnemyGroup& g, Box& box) {
    auto row = [](const int32_t (*tab)[4], int32_t i) { return tab[i]; };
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
        const int32_t* e = row(g.type == 0x11 || (flip_x && !flip_y) ? T::kType11 : T::kType12, n);
        box.l = flip_x ? e[2] : e[0];
        box.r = flip_x ? e[0] : e[2];
        box.t = flip_y ? e[3] : e[1];
        box.b = flip_y ? e[1] : e[3];
        return true;
    }
    case 0x13:
        box = g.state[0] == 0 ? Box{0x1300, 0x1300, 0x1200, 0x1200} : Box{0x1300, 0x1200, 0x1200, 0x1300};
        return true;
    case 0x14:
        box = g.state[0] == 0 ? Box{0x1200, 0x1300, 0x1100, 0x1200} : Box{0x1300, 0x1100, 0x1200, 0x1200};
        return true;
    case 0x19:
        if (cc == 0 && frames(c, 0x5A) <= g.f_ec[0]) return false;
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
    case 0x21: {
        int32_t s = g.params[6];
        int32_t a = core::div(mul(s, 0x1B00), 1000), b = core::div(mul(s, 0x1A00), 1000);
        box = {a, a, b, b};
        return true;
    }
    case 0x23: box = {0xC00, 0x800, 0xB00, 0x700}; return true;
    case 0x26: box = {0x700, 0x700, 0x600, 0x600}; return true;
    case 0x27: {
        int32_t s = g.state[0];
        box = s == 0 ? Box{0x1500, 0x2500, 0x1300, 0x2500} : s == 1 ? Box{0x2500, 0x1500, 0x2500, 0x1300}
            : s == 2 ? Box{0x1300, 0x2500, 0x1500, 0x2500} : Box{0x2500, 0x1300, 0x2500, 0x1500};
        return true;
    }
    case 0x28: if (cc == 0) return false; box = {0x3800, 0xD00, 0x3700, 0xC00}; return true;
    case 0x29: if (cc == 0) return false; box = {0x1A00, 0x2800, 0x1A00, 0x2800}; return true;
    case 0x2A: if (cc == 0) return false; box = {0x2300, 0x2B00, 0x2300, 0x2B00}; return true;
    case 0x33: if (cc == 0) return false; box = {0x2900, 0x1E00, 0x2900, 0x1E00}; return true;
    case 0x34: if (cc == 0) return false; box = {0xE00, 0x3700, 0xE00, 0x3500}; return true;
    case 0x35: box = {0x1000, 0x700, 0xF00, 0x600}; return true;
    case 0x46: box = {0x2700, 0x2700, 0x2700, 0x2700}; return true;
    default: return true;
    }
}

// the main groups (kind 1)
void sweep_main(EnemyContext& c, Sweep& s, Box& box) {
    for (int32_t gi = 0; gi < kGroupCount; gi++) {
        EnemyGroup& g = (*c.groups)[size_t(gi)];
        // (ship 7 reads on past a kill, as the original reads the freed arrays: a gone group's type is -1,
        // so its later hits do nothing)
        auto pick = [](const std::vector<int32_t>& v, int32_t k) { return size_t(k) < v.size() ? v[size_t(k)] : 0; };
        auto X = [&](int32_t k) { return pick(g.x, k); };
        auto Y = [&](int32_t k) { return pick(g.y, k); };
        auto hp = [&](int32_t k) { return pick(g.hp, k); };
        auto cc = [&](int32_t k) { return pick(g.f_cc, k); };
        auto ec = [&](int32_t k) { return pick(g.f_ec, k); };
        switch (g.type) {
        case 2: case 5: case 6: case 7: case 8: case 0x0A: case 0x17: case 0x2D: case 0x2E: case 0x3C:
            for (int32_t k = 0; k < g.count; k++) {
                if (hp(k) <= 0) continue;
                if (g.type == 0x0A || g.type == 0x2E) {
                    int32_t st = cc(k);
                    if (waiting(c, st, ec(k)) || st == 2) continue;
                }
                int32_t i = g.type == 2 ? core::rem(sub(g.state[size_t(k)], 1), 6) : g.state[size_t(k)];
                if (s.type2_tab) {
                    uint32_t a = s.type2_tab + 16 * uint32_t(i + 1);
                    box = {hit_tables::at(a), hit_tables::at(a + 4), hit_tables::at(a + 8), hit_tables::at(a + 12)};
                } else {
                    const int32_t* e = T::kType2[size_t(i + 1)];
                    box = {e[0], e[1], e[2], e[3]};
                }
                try_main(s, gi, k, X(k), Y(k), box);
            }
            break;
        case 0x0B: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1C:
        case 0x20: case 0x21: case 0x23: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x33: case 0x34:
        case 0x35: case 0x46:
            if (hp(0) > 0 && lone_box(c, g, box)) {
                int32_t dx = s.dx;
                if (s.ship7) s.dx = s.dy;   // (ship 7: (dy, dy))
                try_main(s, gi, 0, X(0), Y(0), box);
                s.dx = dx;
            }
            break;
        case 0x0C: case 0x0D: case 0x16: case 0x50:
            box = g.type == 0x16 ? Box{0xC00, 0xF00, 0xC00, 0xE00} : Box{0x800, 0x400, 0x700, 0x300};
            for (int32_t k = 0; k < g.count; k++)
                if (hp(k) > 0) try_main(s, gi, k, X(k), Y(k), box);
            break;
        case 0x18:   // a head and a chain behind it
            if (hp(0) <= 0) break;
            box = {0x900, 0x900, 0x800, 0x800};
            try_main(s, gi, 0, X(0), Y(0), box);
            for (int32_t k = 1; k < g.count; k++) try_line(s, gi, k, X(0), Y(0), X(k), Y(k));
            break;
        case 0x1A: case 0x1B: case 0x1E: case 0x1F: case 0x24: case 0x25: case 0x2B: case 0x38:
            if (g.type == 0x24) box = {0x700, 0x700, 0x600, 0x600};
            else if (g.type == 0x25) box = {0xB00, 0xB00, 0xA00, 0xA00};
            if (g.type == 0x1A || g.type == 0x1B) {
                if (waiting(c, cc(0), ec(0))) break;
                box = {0x800, 0x800, 0x700, 0x700};
            } else if (g.type == 0x1E || g.type == 0x1F) {
                if (g.params[5] > 1000) break;
                box = {0x900, 0xB00, 0x900, 0xA00};
            } else if (g.type == 0x2B) {
                box = {0xC00, 0x300, 0xB00, 0x200};
            }
            for (int32_t k = 0; k < g.count; k++) {
                if (hp(k) <= 0) continue;
                if (g.type == 0x38) box = k == 0 ? Box{0x7500, 0xB00, 0x7400, 0xA00} : Box{0x700, 0x1700, 0x600, 0x1600};
                try_main(s, gi, k, X(k), Y(k), box);
            }
            break;
        case 0x1D: case 0x32: {
            if (hp(0) <= 0 || cc(0) == 0) break;
            const int32_t (*tab)[4] = g.type == 0x1D ? T::kType1D : T::kType32;
            int n = g.type == 0x1D ? 3 : 2;
            for (int j = 0; j < n; j++) {
                box = {tab[j][0], tab[j][1], tab[j][2], tab[j][3]};
                try_main(s, gi, 0, X(0), Y(0), box);
            }
            break;
        }
        case 0x22:
            if (cc(0) == 0) break;
            for (int32_t k = 0; k < g.count; k++) {
                int32_t r = k == 0 ? 0xD00 : 0x600;
                box = {r, r, r, r};
                try_main(s, gi, k, X(k), Y(k), box);
            }
            break;
        case 0x2C:
            for (int32_t k = 0; k < g.count; k++) {
                if (hp(k) <= 0) continue;
                const int32_t* e = T::kType2C[size_t(k)];
                box = {e[0], e[1], e[2], e[3]};
                try_main(s, gi, k, X(k), Y(k), box);
            }
            break;
        case 0x36: {   // a core and six beams to its parts (longer while f_cc > 1)
            if (hp(0) <= 0 || cc(0) == 0) break;
            box = {0x1400, 0x1400, 0x1300, 0x1300};
            try_main(s, gi, 0, X(0), Y(0), box);
            for (int32_t k = 1; k <= 6; k++) {
                try_line3(s, gi, k, X(0), Y(0), X(k), Y(k));
                if (cc(0) > 1) {
                    int32_t n = k % 6 + 1, f = frames(c, 900);
                    int32_t ex = add(core::div(mul(sub(X(n), X(k)), ec(k)), f), X(k));
                    int32_t ey = add(core::div(mul(sub(Y(n), Y(k)), ec(k)), f), Y(k));
                    try_line3(s, gi, k, X(k), Y(k), ex, ey);
                }
            }
            break;
        }
        case 0x37:
            if (cc(0) == 3) {
                if (hp(10) > 0) {
                    box = {0x500, 0x500, 0x500, 0x500};
                    try_main(s, gi, 10, X(10), Y(10), box);
                }
            } else if (cc(0) == 4 && hp(0) > 0) {
                int32_t w = g.params[2] >> 1;
                box = {w, 0x600, w, 0x600};
                try_main(s, gi, 0, X(0), Y(0), box);
            }
            break;
        case 0x47: {
            if (hp(0) <= 0) break;
            int32_t st = cc(0);
            if (st == 0 || st == 1) break;
            int rings = (st == 9 || st == 10 || st == 11) ? 3 : 1;
            for (int j = 0; j < rings; j++) {
                int n = 1;
                if (j == 0) box = {0x1600, 0xF00, 0x1600, 0xF00}, n = 2;
                else if (j == 1) box = {0x500, 0xF00, 0x500, 0xF00};
                else box = {add(g.params[11] >> 1, 0xF00), 0x500, add(g.params[11] >> 1, 0x1000), 0x500};
                for (int i = 0; i < n; i++) {
                    if (i != 0) {
                        const int32_t* e = T::kType47[size_t(j * 2 + i)];
                        box = {e[0], e[1], e[2], e[3]};
                    }
                    try_main(s, gi, 0, X(0), Y(0), box);
                }
            }
            for (int32_t k = 1; k < g.count; k++) {
                if (hp(k) <= 0) continue;
                box = {0x700, 0x700, 0x700, 0x700};
                try_main(s, gi, k, X(k), Y(k), box);
            }
            break;
        }
        case 0x48:
            if (cc(0) > 0) {
                for (auto& e : T::kType48) {
                    box = {e[0], e[1], e[2], e[3]};
                    int32_t at[2];
                    int32_t d = main_box(s, add(e[0], X(0)), add(e[1], Y(0)), add(e[2], X(0)), add(e[3], Y(0)), at);
                    if (d >= 0 && s.better(d)) s.take(1, gi, 0, d, at);
                }
            }
            for (int32_t k = 1; k < g.count; k++) {
                if (hp(k) <= 0) continue;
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
                else if (k == 0x3A) box = {0x2400, 0xA00, 0x2300, 0xA00};
                try_main(s, gi, k, X(k), Y(k), box);   // (past 0x3A: the last box)
            }
            break;
        case 0x49:
            if (hp(0) <= 0) break;
            for (auto& e : T::kType49) {
                box = {e[0], e[1], e[2], e[3]};
                try_main(s, gi, 0, X(0), Y(0), box);
            }
            for (int32_t k = 1; k < g.count; k++) try_line(s, gi, k, X(0), Y(0), X(k), Y(k));
            break;
        case 0x4A:   // always 60 parts
            for (int32_t k = 0; k < 60; k++) {
                if (hp(k) <= 0) continue;
                if (k < 0x14) box = {0x900, 0x900, 0x800, 0x800};
                else if (k < 0x1C) box = {0xE00, 0xE00, 0xD00, 0xD00};
                else box = {0x500, 0x400, 0x400, 0x500};
                int32_t h = s.hits;
                try_main(s, gi, k, X(k), Y(k), box);
                if (s.hits != h && g.f_08 == 0) break;   // (ship 7: the group went)
            }
            break;
        case 0x4B: {
            int32_t st = cc(0);
            if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17) break;
            box = {0x2000, 0x2000, 0x1F00, 0x1F00};
            try_main(s, gi, 0, X(0), Y(0), box);
            // (ship 5 tests the beams with its plain line test)
            auto beam = [&](int32_t ax, int32_t ay, int32_t bx, int32_t by) {
                if (s.box5) try_line(s, gi, g.count, ax, ay, bx, by);
                else try_line3(s, gi, g.count, ax, ay, bx, by);
            };
            if (st >= 2 && st <= 9) {   // the parts and their beam paths (hits count as enemy `count`)
                for (int32_t k = 1; k < g.count; k++) {
                    if (cc(k) == 0) continue;
                    if (hp(k) > 0) {
                        box = {0x800, 0x800, 0x700, 0x700};
                        try_main(s, gi, k, X(k), Y(k), box);
                    }
                    int32_t i = add(mul((st - 2) >> 1, 10), k);
                    const int32_t* path = T::kType4BPath[size_t(i)];
                    int32_t lx = X(0), ly = Y(0);
                    for (int32_t j = 0; j < g.params[size_t(k - 1)]; j++) {
                        beam(lx, ly, path[2 * j], path[2 * j + 1]);
                        lx = path[2 * j], ly = path[2 * j + 1];
                    }
                    if (g.params[size_t(k - 1)] < T::kType4BLen[0][size_t(i)]) beam(lx, ly, X(k), Y(k));
                }
            } else if (st == 0x15 || st == 0x16) {   // a ring: the shot's distance from enemy 1
                int32_t d = int32_t(core::distance(s.x, s.y, X(1), Y(1)));
                if (d <= (core::div(mul(ec(1), 30), mul(c.world->frame_rate(), 30)) << 8) && s.better(d)) {
                    int32_t at[2] = {s.x, s.y};
                    s.take(1, gi, 1, d, at);
                }
            }
            break;
        }
        case 0x5A: case 0x5B: {   // a box from the params, on one side of the enemy
            if (s.ship7) break;
            const auto& P = g.params;
            bool a = g.type == 0x5A;
            int32_t side = a ? P[6] : P[5], w = a ? P[7] : P[6], h = a ? P[8] : P[7];
            int32_t hw, hh, cx, cy;
            if (side == 0 || side == 1) {
                hw = P[1] >> 1, hh = h >> 1, cy = Y(0);
                cx = side == 0 ? add(hw, sub(X(0), w >> 1)) : sub(add(w >> 1, X(0)), hw);
            } else {
                hh = P[2] >> 1, hw = w >> 1, cx = X(0);
                cy = side == 2 ? add(hh, sub(Y(0), h >> 1)) : sub(add(h >> 1, Y(0)), hh);
            }
            box = {hw, hh, hw, hh};
            int32_t at[2];
            int32_t d = main_box(s, sub(cx, hw), sub(cy, hh), add(cx, hw), add(cy, hh), at);
            if (d >= 0 && s.better(d)) s.take(1, gi, 0, d, at);
            break;
        }
        default:
            break;
        }
    }
}

// the bunkers (kind 2): command 0x47's four boxes, then the tiles
void sweep_bunkers(EnemyContext& c, Sweep& s) {
    PlayerGuess& p = *c.player;
    for (size_t j = 0; j < 4; j++) {
        size_t b = 4 * j + 1;
        int32_t h = p.f_4c8[b + 3];
        if (h <= 0) continue;
        int32_t hw = p.f_4c8[b + 2] >> 1, hh = h >> 1;
        int32_t l = p.f_4c8[b], t = p.f_4c8[b + 1], r = add(add(l, hw), hw), bt = add(add(t, hh), hh);
        if (!s.overlaps(l, t, r, bt)) continue;
        int32_t at[2], d = -1;
        if (s.lists4 || s.box5 || s.no_wall) {   // ships 4, 5 and 9 try the four sides: bottom, left, right, top
            d = s.ray(l, bt, r, bt, at);
            if (d < 0) d = s.ray(l, t, l, bt, at);
            if (d < 0) d = s.ray(r, t, r, bt, at);
            if (d < 0) d = s.ray(l, t, r, t, at);
        } else {
            for (int n = 0; n < 4 && d < 0; n++) d = s.ray(l, bt, r, bt, at);   // (the same side four times)
        }
        if (d >= 0 && s.better(d)) s.take(2, -1, -1, d, at);
    }
    for (int u = 0; u < 2; u++) {
        const int32_t* half = &p.fx_tab[size_t(27 * u)];
        if (half[4] == 0) continue;
        int32_t bx = half[10] >> 8, by = half[13] >> 8;
        for (int32_t row = half[22]; row <= half[25]; row++) {
            for (int32_t col = half[16]; col <= half[19]; col++) {
                uint8_t v = p.bunker_tiles[size_t(u)][size_t(int64_t(mul(half[4], row)) + col)];
                if ((v & 0x3F) == 0) continue;
                int shape = (v & 0x3F) - 1;
                if (shape >= 28 || T::kTiles[shape * 4][0] == -1) continue;
                bool fx = v & 0x40, fy = v & 0x80;
                int32_t ox = int32_t(((uint32_t(bx) - (fx ? uint32_t(-15) : 16u) + uint32_t(mul(col, 30)) + 0xF) & 0xFFFFFF) << 8);
                int32_t oy = int32_t(((uint32_t(by) - (fy ? uint32_t(-15) : 16u) + uint32_t(mul(row, 30)) + 0xF) & 0xFFFFFF) << 8);
                for (int k = 0; k < 4; k++) {
                    const int32_t* e = T::kTiles[shape * 4 + k];
                    if (e[0] == -1) break;
                    int32_t x0 = add(ox, fx ? -e[0] : e[0]), x1 = add(ox, fx ? -e[2] : e[2]), x2 = add(ox, fx ? -e[4] : e[4]);
                    int32_t y0 = add(oy, fy ? -e[1] : e[1]), y1 = add(oy, fy ? -e[3] : e[3]), y2 = add(oy, fy ? -e[5] : e[5]);
                    bool near = core::segments_cross(x0, y0, x1, y1, s.px, s.py, s.x, s.y) || core::segments_cross(x1, y1, x2, y2, s.px, s.py, s.x, s.y) ||
                                core::segments_cross(x2, y2, x0, y0, s.px, s.py, s.x, s.y) || core::point_in_triangle(x0, y0, x1, y1, x2, y2, s.x, s.y);
                    if (!near) continue;
                    int32_t at[2];
                    int32_t d = s.ray(x0, y0, x1, y1, at);
                    if (d < 0) d = s.ray(x1, y1, x2, y2, at);
                    if (d < 0) d = s.ray(x2, y2, x0, y0, at);
                    if (d >= 0 && s.better(d)) s.take(2, -1, -1, d, at);
                }
            }
        }
    }
}
}  // namespace

void ship0_shots(EnemyContext& c) {   // 0x821F5DD0
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    for (int i = 0; i < 10; i++) {
        int32_t& shot = w.shot[size_t(i)];
        if (shot == 0) {
            if (p.f_1c8 != 0) return;
            continue;
        }
        Sweep s;
        s.x = w.shot_xy[size_t(2 * i)], s.y = w.shot_xy[size_t(2 * i + 1)];
        s.px = w.shot_prev[size_t(2 * i)], s.py = w.shot_prev[size_t(2 * i + 1)];
        int32_t rate = c.world->frame_rate();
        s.dx = core::div(mul(mul(rate, sub(s.x, s.px)), 30), 30);
        s.dy = core::div(mul(mul(sub(s.y, s.py), rate), 30), 30);
        const int32_t* k = T::kShotBox[size_t(shot)];
        s.sx0 = sub(s.x, k[0]), s.sy0 = sub(s.y, k[1]), s.sx1 = add(k[2], s.px), s.sy1 = add(k[3], s.py);
        Box box;
        if (!sweep_attached(c, s, box, shot)) continue;
        sweep_main(c, s, box);
        sweep_bunkers(c, s);
        if (c.game_mode_guess == 16 && c.world->net_shot_taken_guess(i, s.kind, s.dist)) s.kind = -1;
        if (s.kind != -1) {
            if (s.kind == 0) shot_hit_attached(c, (*c.attached)[size_t(s.group)], s.enemy, s.hx, s.hy);
            else if (s.kind == 1) shot_hit_main(c, (*c.groups)[size_t(s.group)], s.enemy, s.hx, s.hy);
            shot = 0;
            w.shots_spent_f0 = std::min(add(w.shots_spent_f0, 1), T::kCap[0][size_t(p.f_28)]);
        }
        if (p.f_1c8 != 0) return;
    }
}

// ship 4's flying shot n (+0x650 here, +0x660 last frame, +0x690 its size): swept as ship 0's are, with
// ship 4's differences (Sweep::lists4). False: the 0x1F wall burst it (wall), else the nearest hit.
bool ship4_sweep(EnemyContext& c, int n, const std::function<void()>& wall, Ship4Hit& hit) {
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) { return *w.word(off); };
    Sweep s;
    uint32_t o8 = 8 * uint32_t(n);
    s.x = W(0x650 + o8), s.y = W(0x654 + o8), s.px = W(0x660 + o8), s.py = W(0x664 + o8);
    s.dx = sub(s.x, s.px), s.dy = sub(s.y, s.py);
    int32_t hw = W(0x690 + 4 * uint32_t(n)) >> 1;
    s.sx0 = sub(s.x, hw), s.sy0 = sub(s.y, hw), s.sx1 = add(hw, s.px), s.sy1 = add(hw, s.py);
    s.lists4 = &w;
    s.wall4 = wall;
    s.type2_tab = 0x8202BAE8;
    Box box;
    int32_t shot = 1;
    if (!sweep_attached(c, s, box, shot)) return false;
    sweep_main(c, s, box);
    sweep_bunkers(c, s);
    hit = {s.kind, s.group, s.enemy, s.hx, s.hy, s.dist};
    return true;
}

namespace {
// ship 5's attached groups: the unarmoured kinds die where the shot touches them (and the shot goes
// on); the armoured ones (0x16's kind, 0x24) are the nearest hit's candidates. False: the 0x1F
// wall took the shot.
bool sweep_attached5(EnemyContext& c, Sweep& s) {
    for (int32_t gi = 0; gi < kAttachedCount; gi++) {
        EnemyGroup& g = (*c.attached)[size_t(gi)];
        int32_t ty = g.type;
        // a touch kills: true when the group went with it
        auto kill = [&](size_t i, int32_t dead_cc, bool free_any, bool may_free = true) {
            int32_t sc = g.score_guess[i];
            add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
            chain_kill(c);
            add_big_explosion(c, 0, g.x[i], g.y[i]);
            play_se(*c.world, 0x77);
            g.f_cc[i] = dead_cc;
            g.f_08 = std::min(add(g.f_08, 1), g.count);
            if (free_any || (may_free && g.f_08 == g.count && g.slots[0] == -1)) {
                free_enemy_group(c, g);
                return true;
            }
            return false;
        };
        auto touch = [&](size_t i, const Box& k) {
            int32_t ex = g.x[i], ey = g.y[i];
            return s.overlaps(sub(ex, k.l), sub(ey, k.t), add(k.r, ex), add(k.b, ey));
        };
        auto nearest = [&](int32_t k, const Box& b) {
            int32_t at[2];
            int32_t d = main_box(s, g.x[size_t(k)], g.y[size_t(k)], b, at);
            if (d >= 0 && s.better(d)) s.take(0, gi, k, d, at);
        };
        switch (ty) {
        case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30: {
            Box b = ty == 3 ? Box{0x300, 0x100, 0x300, 0x100} : Box{0x100, 0x300, 0x100, 0x300};
            for (int32_t k = 0; k < g.count; k++)
                if (g.f_cc[size_t(k)] != -1 && touch(size_t(k), b) && kill(size_t(k), -1, ty == 3 || ty == 5)) break;
            break;
        }
        case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
        case 0x14: case 0x15: case 0x28: case 0x2D:
        case 0x1E: case 0x32:
        case 0x22: case 0x2E: case 0x35: {
            bool b8 = !(ty == 0x14 || ty == 0x15 || ty == 0x28 || ty == 0x2D || ty == 0x1E || ty == 0x32 || ty == 0x22 || ty == 0x2E || ty == 0x35);
            Box b = b8 ? Box{0x400, 0x400, 0x300, 0x300}
                  : (ty == 0x1E || ty == 0x32) ? Box{0x700, 0x700, 0x600, 0x600} : Box{0x400, 0x400, 0x400, 0x400};
            for (int32_t k = 0; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.f_cc[i] == 0 || !touch(i, b)) continue;
                if (kill(i, 0, false, ty != 0x36)) break;   // (0x36's group stays)
            }
            break;
        }
        case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
            for (int32_t k = 0; k < g.count; k++)
                if (g.hp[size_t(k)] > 0) nearest(k, Box{0x700, 0x700, 0x600, 0x600});
            break;
        case 0x24:
            for (int32_t k = 0; k < g.count; k++)
                if (g.f_cc[size_t(k)] != 0) nearest(k, Box{0x400, 0xF00, 0x400, 0xE00});
            break;
        case 0x1F:   // a wall from 0x9000 above down to 0xF000: it takes the shot
            if (g.f_cc[0] > 1) {
                int32_t x0 = g.x[0], y0 = g.y[0];
                int32_t l = int32_t(uint32_t(g.params[0]) << 8) >> 1, r = mul(add(g.params[0], 1), 0x100) >> 1;
                if (s.overlaps(sub(x0, l), sub(y0, 0x9000), add(x0, r), add(sub(0xF000, y0), y0))) return false;
            }
            break;
        default:
            break;
        }
    }
    return true;
}
}  // namespace

// ship 5's shot m (group grp's j): ship 5's attached sweep, then ship 0's main and bunker sweeps with
// ship 5's touch test (Sweep::box5). False: the 0x1F wall took it.
bool ship5_sweep(EnemyContext& c, int grp, int j, Ship4Hit& hit) {
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) { return *w.word(off); };
    uint32_t m = 4 * uint32_t(grp) + uint32_t(j);
    Sweep s;
    s.x = W(0x95C + 8 * m), s.y = W(0x960 + 8 * m), s.px = W(0x9BC + 8 * m), s.py = W(0x9C0 + 8 * m);
    s.dx = sub(s.x, s.px), s.dy = sub(s.y, s.py);
    uint32_t a = 0x82033EC0u + 16 * uint32_t(W(0x92C + 4 * m));
    int32_t k5[4] = {hit_tables::at(a), hit_tables::at(a + 4), hit_tables::at(a + 8), hit_tables::at(a + 12)};
    s.box5 = k5;
    s.type2_tab = 0x820320F0;
    if (!sweep_attached5(c, s)) return false;
    Box box;
    sweep_main(c, s, box);
    sweep_bunkers(c, s);
    hit = {s.kind, s.group, s.enemy, s.hx, s.hy, s.dist};
    return true;
}

// ship 7's shot (or pod, touch_only) against the main groups (0x8216C7A8 / 0x8216FF38's main part):
// ship 0's boxes (its copies of the tables are the same, but for type 2's row -1), every touch a hit
void ship7_sweep_main(EnemyContext& c, int32_t x, int32_t y, int32_t px, int32_t py, bool pods,
                      const std::function<void(int32_t, int32_t, const int32_t*)>& hit) {
    int32_t rate = c.world->frame_rate();
    Sweep s;
    s.x = x, s.y = y, s.px = px, s.py = py;
    s.dx = core::div(mul(mul(rate, sub(x, px)), 30), 30);
    s.dy = core::div(mul(mul(rate, sub(y, py)), 30), 30);
    int32_t rx = pods ? 0x400 : 0x300, ry = pods ? 0x700 : 0xD00;
    s.sx0 = sub(x, rx), s.sy0 = sub(y, ry), s.sx1 = add(px, rx), s.sy1 = add(py, ry);
    s.type2_tab = 0x82022768;
    s.ship7 = true, s.touch_only = pods;
    s.hit_now = hit;
    Box box;
    sweep_main(c, s, box);
}

// ship 9's (and up) one shot (+0xAC8: x, y, last x, y, speed (live while >= 1), ready): ship 0's
// sweep with a box (0x100, 0x300, 0x100, 0x200), unscaled steps and no wall; the nearest hit kills
// (0x821EB780 / 0x821E9660) and any hit ends the shot
void ship9_hits(EnemyContext& c) {   // 0x821EB9B8
    LockOnsGuess& w = *c.locks;
    auto& q = w.ship9_shot;
    if (q[4] < 1) return;
    Sweep s;
    s.x = q[0], s.y = q[1], s.px = q[2], s.py = q[3];
    s.dx = sub(s.x, s.px), s.dy = sub(s.y, s.py);
    s.sx0 = sub(s.x, 0x100), s.sy0 = sub(s.y, 0x300), s.sx1 = add(s.px, 0x100), s.sy1 = add(s.py, 0x200);
    s.no_wall = true;
    Box box;
    int32_t on = 1;
    sweep_attached(c, s, box, on);
    sweep_main(c, s, box);
    sweep_bunkers(c, s);
    if (c.game_mode_guess == 16 && c.world->net_shot_taken_guess(0, s.kind, s.dist)) s.kind = -1;   // (the network game: not ported)
    if (s.kind == -1) return;
    if (s.kind == 0) shot_hit_attached(c, (*c.attached)[size_t(s.group)], s.enemy, s.hx, s.hy, true);
    else if (s.kind == 1) main_hit(c, (*c.groups)[size_t(s.group)], s.enemy, true, 0x14, false, false, 0, true);
    q[4] = 0, q[5] = 1;
}

void ricochet(EnemyContext& c, int32_t x, int32_t y) {   // 0x821DD9F0
    PlayerGuess& p = *c.player;
    const int32_t rx = x, ry = y;   // (ship 6's spark reads them unscaled)
    x >>= 8, y >>= 8;
    int32_t& next = p.f_4c8[0];
    auto spark = [&](int32_t k) -> int32_t& { return p.sparks_raw[size_t(int64_t(next) * 4 + k)]; };
    spark(0) = x, spark(1) = y;
    int32_t ang = -1;
    if (p.mode_04 == 0) ang = add(rand_below(*c.world, 0x2D), 0xAA);
    else if (p.mode_04 == 4) ang = rand_below(*c.world, 0x100);
    else if (p.mode_04 == 6) {   // 0x821618D8: a short line across the hit, at -0x20..0xA0
        int32_t a = add(rand_below(*c.world, 0xC1), -0x20);
        spark(0) = add(mul(core::icos(a), 0x21), rx) >> 8;
        spark(1) = add(mul(core::isin(a), 0x21), ry) >> 8;
        spark(2) = add(rx, mul(core::icos(a), -0x21)) >> 8;
        spark(3) = add(ry, mul(core::isin(a), -0x21)) >> 8;
    } else if (p.mode_04 == 7 || p.mode_04 == 8) {   // 0x82172398
        spark(2) = c.world->rand();
    }
    if (ang >= 0) {
        spark(2) = add(mul(core::icos(ang), 10), x);
        spark(3) = add(mul(core::isin(ang), 10), y);
    }
    p.sparks_raw[size_t(100 + int64_t(next))] = frames(c, 0x96);
    next = core::rem(add(next, 1), 0x19);
    play_se_at(*c.world, 0x77, x, y, 0);   // (r4 = 1 is not passed on)
}

void shot_hit_attached(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y, bool one_hit) {   // 0x821F5B20 (one_hit: ship 9's 0x821EB780)
    size_t i = size_t(k);
    auto reward = [&](int32_t kind) {
        int32_t sc = g.score_guess[i];
        add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
        chain_kill(c);
        add_big_explosion(c, kind, g.x[i], g.y[i]);
    };
    auto one_down = [&] { g.f_08 = std::min(add(g.f_08, 1), g.count); };
    auto worn = [&] {   // hp - 20, not below 0: true when gone (ship 9: gone, hp as it was)
        if (one_hit) return true;
        int32_t h = sub(g.hp[i], 0x14);
        g.hp[i] = h < 0 ? 0 : h;
        return g.hp[i] == 0;
    };
    switch (g.type) {
    case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
        reward(0);
        play_se(*c.world, 0x77);
        g.f_cc[i] = -1;
        one_down();
        if (g.type == 3 || g.type == 5 || (g.f_08 == g.count && g.slots[0] == -1)) free_enemy_group(c, g);
        return;
    case 0x14: case 0x15: case 0x28: case 0x2D:
        reward(0);
        play_se(*c.world, 0x77);
        break;
    case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
        if (!worn()) return;
        reward(1);
        play_se(*c.world, 0x79);
        break;
    case 0x24:
        if (!worn()) {
            ricochet(c, x, y);
            return;
        }
        reward(1);
        play_se(*c.world, 0x7A);
        bgm_fade_ms(c, 100);
        break;
    default:
        return;
    }
    g.f_cc[i] = 0;
    one_down();
    if (g.f_08 == g.count && g.slots[0] == -1) free_enemy_group(c, g);
}

}  // namespace game

namespace game {

namespace {
// 0x820376D0 the shots a level may have out; the weapons' tables by level (player +0x28), read as the original does (past their ends too):
// 0x820376EC frames between ship 0's shots (3 3 2 2 1 1 1), 0x82037708 ship 0's shot speeds by
// (level, fast), 0x82037890 ship 3's lock-ons (2..8), 0x82037AC8 ship 9's shot speed by fast
int32_t word(uint32_t base, int32_t i) { return hit_tables::at(base + 4 * uint32_t(i)); }
}  // namespace

void move_shots(EnemyContext& c) {   // 0x82229C48
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    int32_t r30 = core::mul(c.world->frame_rate(), 30);
    if (p.mode_04 == 0) {   // straight up; off the top (0x24 above it) frees a shot for the cap
        for (size_t i = 0; i < 10; i++) {
            if (w.shot[i] == 0) continue;
            int32_t& y = w.shot_xy[2 * i + 1];
            w.shot_prev[2 * i] = w.shot_xy[2 * i];
            w.shot_prev[2 * i + 1] = y;
            y = core::add(y, -core::div(core::mul(w.shot_speed[i], 30), r30));
            if (y < -0x2400) {
                w.shot[i] = 0;
                int32_t cap = word(0x820376D0, p.f_28);
                w.shots_spent_f0 = std::min(core::add(w.shots_spent_f0, 1), cap);
            }
        }
        return;
    }
    if (p.mode_04 == 1) return ship1_move(c);
    if (p.mode_04 == 2) return ship2_move(c);
    if (p.mode_04 == 3) return ship3_move(c);
    if (p.mode_04 == 4) return ship4_move(c);
    if (p.mode_04 == 5) return ship5_move(c);
    if (p.mode_04 == 6) return ship6_move(c);
    if (p.mode_04 == 7) return ship7_move(c);
    if (p.mode_04 == 8) return ship8_move(c);
    auto& s = w.ship9_shot;   // ship 9 (and up): its one shot
    if (s[4] <= 0) return;
    s[2] = s[0], s[3] = s[1];
    s[1] = core::add(s[1], -core::div(core::mul(s[4], 30), r30));
    if (s[1] < -0x1800) s[4] = 0, s[5] = 1;
}
}  // namespace game

namespace game {
namespace {
// the faster shots: still, and +0x20C set
bool fast(const PlayerGuess& p) { return p.speed_x_20 == 0 && p.speed_y_24 == 0 && p.f_20c != 0; }
void down(int32_t& v) { if (v > 0) v--; }
}  // namespace

bool fire_held(EnemyContext& c) {   // 0x82229790
    if (c.game_mode_guess == 16 && c.world->net_hold_ship_guess()) return false;
    bool alt = c.player->mode_04 == 6 || c.player->mode_04 == 8;
    if (c.pad->buttons & (alt ? 0xAF0u : 0xA30u)) return true;
    return (c.pad->buttons_18 & (alt ? 0u : 0xC0u)) != 0;
}

void fire_shots(EnemyContext& c) {   // 0x8222B0C0
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    if (p.f_1c8 != 0) return;
    for (int32_t* v : {&w.cooldown_f8, &w.f_150, &w.f_1f8, &w.f_644, &w.f_68c}) down(*v);
    for (auto& v : w.f_abc) down(v);
    if (w.f_af0 > 0) {   // twice as fast while the ship is still
        int32_t v = w.f_af0 - 1;
        w.f_af0 = v;
        if (p.speed_x_20 == 0 && p.speed_y_24 == 0 && v > 0) w.f_af0 = v - 1;
    }
    down(w.f_10a4);
    int32_t rate = c.world->frame_rate();
    if (p.f_30 == 1 && (p.toggle_224 != 0 || fire_held(c))) {
        if (p.mode_04 == 0) {   // one shot a time (two from level 4), each into the first free slot
            if (w.cooldown_f8 != 0) return;
            int32_t n = p.f_28 < 4 ? 1 : 2;
            for (int32_t m = 0; m < n; m++) {
                if (w.shots_spent_f0 <= 0) continue;
                for (size_t i = 0; i < 10; i++) {
                    if (w.shot[i] != 0) continue;
                    if (p.f_28 < 2) w.shot[i] = 1;
                    else if (p.f_28 < 4) w.shot[i] = 2;
                    else {
                        int32_t a = w.twin_f4;
                        w.shot[i] = add(m != 0 ? a ^ 1 : a, 3);
                        w.twin_f4 = m == 0 ? a ^ 1 : a;
                    }
                    w.shot_speed[i] = word(0x82037708, p.f_28 * 2 + (fast(p) ? 1 : 0));
                    w.shot_xy[2 * i] = p.pos_x_guess;
                    w.shot_xy[2 * i + 1] = add(sub(p.pos_y_guess, mul(m, w.shot_speed[i])), -0x1200);
                    w.shot_prev[2 * i] = p.pos_x_guess;
                    w.shot_prev[2 * i + 1] = p.pos_y_guess;
                    w.shots_spent_f0 = std::max(sub(w.shots_spent_f0, 1), 0);
                    w.fired_11bc = int32_t(uint32_t(add(w.fired_11bc, 1)) & 0x3FFFFFFF);
                    w.cooldown_f8 = core::div(mul(mul(word(0x820376EC, p.f_28), rate), 30), 30);
                    break;
                }
            }
            return;
        }
        if (p.mode_04 == 1) return ship1_fire(c);
        if (p.mode_04 == 2) return ship2_fire(c);
        if (p.mode_04 == 3) return ship3_fire(c);
        if (p.mode_04 == 4) return ship4_fire(c);
        if (p.mode_04 == 5) return ship5_fire(c);
        if (p.mode_04 == 6) return ship6_fire(c);
        if (p.mode_04 == 7) return ship7_fire(c);
        if (p.mode_04 == 8) return ship8_fire(c);
        auto& s = w.ship9_shot;   // ship 9 (and up): one shot when it's ready
        if (s[5] <= 0) return;
        s[4] = (p.rules_21c == 0 || p.rules_21c == 7) ? 0x800 : word(0x82037AC8, fast(p) ? 1 : 0);
        if (p.f_22c == 0) play_se_at(*c.world, 100, p.pos_x_guess >> 8, p.pos_y_guess >> 8, 0);
        s[0] = p.pos_x_guess;
        s[1] = add(p.pos_y_guess, -0xC00);
        s[2] = p.pos_x_guess;
        s[5] = 0;
        w.fired_11bc = int32_t(uint32_t(add(w.fired_11bc, 1)) & 0x3FFFFFFF);
        s[3] = p.pos_y_guess;
        return;
    }
    int32_t locks = word(0x82037890, p.f_28);
    if (p.mode_04 == 3 && w.f_644 == 0 && locks > 0) {   // ship 3 not firing: its lock-ons spin down
        for (size_t i = 0; i < size_t(std::min(locks, 8)); i++) {
            if (w.group[i] == -1) continue;
            w.ship3_61c[i] = (add(core::div(0xF0, mul(rate, 30)), w.ship3_61c[i])) & 0xFF;
            down(w.ship3_5fc[i]);
        }
    }
}
}  // namespace game

namespace game {
void weapons_reset(EnemyContext& c) {   // 0x82228508 (with ship 6's 0x82161DF8, 7's 0x82166928, 8's 0x82172428)
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    int32_t rate = c.world->frame_rate();
    int32_t lv = p.f_28;
    auto at = [&](uint32_t table, int32_t i = 0) { return word(table, add(lv, i)); };
    auto r30 = [&](int32_t n) { return core::div(mul(mul(n, rate), 30), 30); };
    auto set = [&](uint32_t off, int32_t v) { *w.word(off) = v; };
    auto zero = [&](uint32_t lo, uint32_t hi) { for (uint32_t o = lo; o < hi; o += 4) set(o, 0); };
    zero(0x00, 0x28);   // ship 0: no shots out, the cap and the wait by level
    set(0xF4, 0);
    set(0xF0, at(0x820376D0));
    set(0xF8, r30(at(0x820376EC)));
    zero(0x13C, 0x14C);
    set(0x14C, at(0x82037740));
    set(0x150, r30(at(0x8203775C)));
    zero(0x1D4, 0x1F4);
    set(0x1F4, at(0x820377E8));
    set(0x1F8, r30(at(0x82037804)));
    zero(0x47C, 0x4FC);
    for (uint32_t o = 0x4FC; o < 0x5BC; o += 4) set(o, -1);   // the lock-ons: none
    zero(0x5BC, 0x640);
    set(0x640, at(0x82037890));
    set(0x644, r30(at(0x820378AC)));
    set(0x648, 0), set(0x64C, 0);
    set(0x688, at(0x820378C8));
    set(0x6A0, 0);
    set(0x68C, r30(at(0x820378E4)));
    for (uint32_t m = 0; m < 3; m++) {
        zero(0xA1C + 16 * m, 0xA2C + 16 * m);
        zero(0x92C + 16 * m, 0x93C + 16 * m);
        set(0xAB0 + 4 * m, at(0x82037970, int32_t(7 * m)));
        set(0xABC + 4 * m, r30(at(0x820379C8, int32_t(7 * m))));
    }
    set(0xA4C, 0);
    p.angle_1b8 = 0x40;
    set(0xAD8, 0), set(0xADC, 1);
    // ship 6 (0x82161DF8)
    set(0xAE8, 0);
    set(0xAEC, at(0x82022680));
    set(0xAE0, 0), set(0xAE4, 0), set(0xAF0, 0);
    w.set_byte(0xAF4, 0), w.set_byte(0xAF5, 0), w.set_byte(0xAF6, 0);
    zero(0xAF8, 0xD50);
    // ship 7 (0x82166928): +0xD50 70 points (0xD500, 0xD800), +0x116C pieces (level + 1) and their flags
    set(0x10A4, 0);
    if (p.f_1c8 == 0 || p.mode_04 != 7) {
        for (uint32_t i = 0; i < 70; i++) set(0xD50 + 8 * i, 0xD500), set(0xD54 + 8 * i, 0xD800);
        for (int32_t i = 0; i < *w.word(0x116C); i++) {   // (as many as it had: read before it's set again)
            uint32_t r = 0x1094 + 28 * uint32_t(i);
            if (!w.word(r + 36)) break;
            set(r + 32, 0xD500), set(r + 36, 0xD800), set(r + 24, 0xD500), set(r + 28, 0xD800);
        }
        set(0xF80, 0), set(0xF84, 0);
        set(0x116C, add(lv, 1));
        for (uint32_t i = 0; i < 7; i++) {
            uint32_t q = 0xFC8 + 28 * i;
            set(q - 4, 0), set(q, 0);
            w.set_byte(q - 8, 0);
            set(q + 12, 0);
            set(q + 16, 2);
            set(q + 228, 0), set(q + 232, 0);
            w.set_byte(q + 224, 0);
            set(q + 244, 0);
            set(0x10DC, 1);
            if (int32_t(i) < *w.word(0x116C)) w.set_byte(q + 224, 1);
        }
    }
    for (uint32_t o = 0x1088; o < 0x10A4; o += 4) set(o, 1);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t q = 0xF90 + 28 * i;
        set(q - 4, 0), set(q, 0);
        w.set_byte(q - 8, 0);
        set(q + 12, 0), set(q + 16, 0);
    }
    set(0x1084, 2);
    // ship 8 (0x82172428)
    w.set_byte(0x1170, 0);
    set(0x1178, at(0x82023704));
    set(0x1174, 0);
    zero(0x117C, 0x11BC);
    set(0x11BC, 0);
}
}  // namespace game

namespace game {
void sparks_tick(EnemyContext& c) {   // 0x821DDB38
    for (size_t k = 100; k < 125; k++) {
        int32_t& v = c.player->sparks_raw[k];
        v = v < 1 ? 0 : v - 1;
    }
}
}  // namespace game

namespace game {
void level_up(EnemyContext& c) {   // 0x8221B8C0
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    if (p.f_28 >= 6 || p.mode_04 == 9) return add_score(*c.score, 1000);
    p.f_28 = std::min(add(p.f_28, 1), 6);
    int32_t lv = p.f_28;
    // the ship's shot count goes up by the step between this level's and the last one's (to the new top)
    auto grow = [&](uint32_t off, uint32_t table, int32_t i) {
        int32_t top = word(table + 4, i), n = add(sub(top, word(table, i)), *w.word(off));
        *w.word(off) = std::min(n, top);
    };
    switch (p.mode_04) {
    case 0: grow(0xF0, 0x82037414, lv); break;
    case 1: grow(0x14C, 0x82037430, lv); break;
    case 2: grow(0x1F4, 0x8203744C, lv); break;
    case 3: grow(0x640, 0x82037468, lv); break;
    case 4: grow(0x688, 0x82037484, lv); break;
    case 5:
        for (int32_t m = 0; m < 3; m++) grow(0xAB0 + 4 * uint32_t(m), 0x820374A4, add(mul(m, 7), lv));
        break;
    case 6: *w.word(0xAEC) = word(0x82022680, lv); break;
    case 7:
        if (*w.word(0x116C) < 7) {
            w.set_byte(uint32_t(mul(*w.word(0x116C), 0x1C)) + 0x10A8, 1);
            *w.word(0x116C) = add(*w.word(0x116C), 1);
        }
        break;
    case 8: *w.word(0x1178) = word(0x82023704, lv); break;
    default: break;
    }
    for (size_t i = 0; i < 6; i++) {   // the "level up" mark at the ship
        if (p.timers_68[i] != 0) continue;
        p.marks_38[2 * i] = p.pos_x_guess >> 8;
        p.marks_38[2 * i + 1] = p.pos_y_guess >> 8;
        p.timers_68[i] = core::div(mul(c.world->frame_rate(), 0x1C2), 30);
        break;
    }
    play_se(*c.world, 0x70);
    bgm_fade_ms(c, 100);
}

void items_update(EnemyContext& c) {   // 0x8221CE50
    PlayerGuess& p = *c.player;
    int32_t rate = c.world->frame_rate();
    int32_t sx = p.pos_x_guess, sy = p.pos_y_guess;
    auto step = [&](int32_t v) { return core::div(mul(v, 30), mul(rate, 30)); };
    for (size_t i = 0; i < 6; i++) {
        int32_t& state = p.items_raw[i];
        if (state != 1) continue;
        int32_t& x = p.items_raw[6 + 2 * i];
        int32_t& y = p.items_raw[7 + 2 * i];
        int32_t& vx = p.items_raw[18 + 2 * i];
        int32_t& vy = p.items_raw[19 + 2 * i];
        int32_t& clock = p.items_raw[30 + i];
        clock = core::rem(add(clock, 1), core::div(mul(rate, 0xF0), 30));   // (its flashing)
        int32_t ix = x, iy = y;
        if (c.game_mode_guess == 16 && c.world->net_item_owner_guess(int32_t(i)) >= 0) continue;   // someone else's
        int32_t d = p.f_30 == 1 ? int32_t(core::distance(sx, sy, ix, iy) >> 8) : 100;   // (in pixels)
        if (d < 11) {   // picked up
            state = 0;
            level_up(c);
        } else if (d < 0x3D) {   // close: straight at the ship, 0x300 a frame on the longer axis
            int32_t dx = sub(sx, ix), dy = sub(sy, iy);
            dx = dx < 0 ? -dx : dx, dy = dy < 0 ? -dy : dy;
            int32_t ux = sx <= ix ? -0x300 : 0x300, uy = sy <= iy ? -0x300 : 0x300;
            if (dx == dy) vx = ux, vy = uy;
            else if (dx == 0) vx = 0, vy = uy;
            else if (dy == 0) vx = ux, vy = 0;
            else if (dx <= dy) vx = core::div(ix < sx ? mul(dx, 0x300) : mul(dx, -0x300), dy), vy = uy;
            else vx = ux, vy = core::div(iy < sy ? mul(dy, 0x300) : mul(dy, -0x300), dx);
            x = add(step(vx), x);
            y = add(step(vy), y);
        } else {   // drifting: off the sides and the top it bounces; past the bottom it is gone
            x = add(step(vx), x);
            y = add(step(vy), y);
            if (x < 0x801) x = 0x800, vx = -vx;
            else if (x > 0x1A2FF) x = 0x1A300, vx = -vx;
            if (y < 0x801) y = 0x800, vy = -vy;
            if (y > 0xF7FF) state = 0;
        }
    }
}
}  // namespace game
