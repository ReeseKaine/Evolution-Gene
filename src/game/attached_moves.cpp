// Per-frame movement of the attached enemy groups: the first pass (0x821D1EB8, by type). Decompiled
// from the Xbox program; verified by bench/tests/enemies.cpp.
#include "game/enemies.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <algorithm>
#include <climits>
#include <cmath>

namespace game {

using core::add;
using core::mul;

namespace {

int32_t step(EnemyContext& c, int32_t speed) { return core::div(mul(speed, 30), mul(c.world->frame_rate(), 30)); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
int32_t neg(int32_t v) { return int32_t(0u - uint32_t(v)); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t absdiff(int32_t a, int32_t b) {   // the game's "sub." idiom (32-bit, wrapping)
    int32_t d = sub(a, b);
    return d < 0 ? sub(b, a) : d;
}

EnemyGroup* parent_of(EnemyContext& c, EnemyGroup& g) {   // main[slots[0]] (the original doesn't check)
    int32_t k = g.slots.empty() ? -1 : g.slots[0];
    return k >= 0 && k < kGroupCount ? &(*c.groups)[size_t(k)] : nullptr;
}
// freed unless the parent (slots[0]) still lists it in its slots from..to
void keep_if_listed(EnemyContext& c, EnemyGroup& g, size_t from, size_t to) {
    if (!g.slots.empty() && g.slots[0] != -1) {
        EnemyGroup* p = parent_of(c, g);
        if (p)
            for (size_t k = from; k <= to && k < p->slots.size(); k++)
                if (g.index_guess == p->slots[k]) return;
    }
    free_enemy_group(c, g);
}

}  // namespace

// 0x821CD168: a snake of 4 (x/y 0..3): state 1 drops (head at most 0x3200 below part 1), then turns
// towards (px, py) along x (state 2) and drops on (state 3); the body then follows at most 0x6400 long
void move_snake(EnemyContext& c, int32_t& st, int32_t* x, int32_t* y, int32_t& sx, int32_t& sy, int32_t px, int32_t py) {
    auto shift = [&] {   // the body moves up one
        for (int k = 3; k >= 1; k--) x[k] = x[k - 1], y[k] = y[k - 1];
    };
    if (st == 1) {
        int32_t lim = add(y[1], 0x3200), ny = add(step(c, sy), y[0]);
        y[0] = ny <= lim ? ny : lim;
        if (sub(y[0], y[1]) == 0x3200) {
            if (py < y[0]) {
                st = 3;
            } else {
                if (x[0] == px) {
                    st = 3;
                } else {
                    if (x[0] < px) sx = neg(sx);
                    st = 2;
                }
                shift();
            }
        }
    } else if (st == 2) {
        x[0] = sub(x[0], step(c, sx));
        if ((sx > 0 && x[0] < px) || (sx < 0 && px < x[0])) {
            x[0] = px;
            st = 3;
            shift();
        }
    } else if (st == 3) {
        y[0] = add(step(c, sy), y[0]);
    }
    int32_t len = 0;
    for (int k = 0; k < 3; k++) len = add(add(absdiff(x[k], x[k + 1]), absdiff(y[k], y[k + 1])), len);
    if (len <= 0x6400) return;
    int32_t rem = sub(len, 0x6400);
    for (int k = 2; k >= 0; k--) {   // the tail pulled in along the body
        if (rem < 1) return;
        if (x[k + 1] == x[k]) {
            if (y[k + 1] != y[k]) {
                if (sub(y[k], y[k + 1]) < rem) {
                    rem = add(sub(y[k + 1], y[k]), rem);
                    y[k + 1] = y[k];
                } else {
                    y[k + 1] = add(y[k + 1], rem);
                    rem = 0;
                }
                for (int j = k + 2; j <= 3; j++) y[j] = y[k + 1];
            }
        } else {
            int32_t d = absdiff(x[k + 1], x[k]);
            if (d < rem) {
                rem = sub(rem, d);
                x[k + 1] = x[k];
            } else {
                x[k + 1] = sub(x[k + 1], x[k + 1] <= x[k] ? neg(rem) : rem);
                rem = 0;
            }
            for (int j = k + 2; j <= 3; j++) x[j] = x[k + 1];
        }
    }
}

// attached type 2: a snake that drops onto the ship; gone off the bottom (or its parent gone)
void move_a02(EnemyContext& c, EnemyGroup& g) {   // 0x821CD7F8
    if (g.x.size() < 4) return;   // (always 4 parts)
    int32_t& st = g.f_cc[0];
    if (st != 0) {
        move_snake(c, st, g.x.data(), g.y.data(), g.speed_x[0], g.speed_y[0], c.player->x_guess, c.player->y_guess);
        if (g.x[3] >= 0 && g.x[3] <= 0x1AB00 && g.y[3] <= 0xF000) return;
        st = 0;
    }
    keep_if_listed(c, g, 1, 4);
}

// attached type 4: drops 0xE00 a second to the bottom, waits, then goes with its parent
void move_a04(EnemyContext& c, EnemyGroup& g) {   // 0x821CDBE8
    int32_t& st = g.f_cc[0];
    if (st == 1) {
        g.f_ec[0] = add(g.f_ec[0], 1);
        if (core::rem(g.f_ec[0], frames(c, 30)) == 0) g.y[0] = add(g.y[0], 0xE00);
        if (g.y[0] > 0xFE00) st = 2;
        return;
    }
    if (st == 2) {
        int32_t v = g.f_ec[0];
        g.f_ec[0] = sub(v, 1);
        if (v != 1) return;
        st = 0;
    } else if (st != 0) {
        return;
    }
    keep_if_listed(c, g, 0, 0);
}

namespace {
// ship 4's lock-ons (two lists of 20, while their state is 5-9) hold enemy k of g?
bool held_by_ship4(EnemyContext& c, const EnemyGroup& g, int32_t k) {
    if (c.player->mode_04 != 4) return false;
    const LockOnsGuess& l = *c.locks;
    for (size_t n = 0; n < 2; n++) {
        if (l.ship4_state[n] <= 4 || l.ship4_state[n] >= 10) continue;
        for (size_t j = 0; j < 20; j++)
            if (l.ship4_group[20 * n + j] == g.index_guess && l.ship4_enemy[20 * n + j] == k) return true;
    }
    return false;
}
// the steps' countdown per frame: 60 / (900 * rate / (30 * rate)), at least 1 each
int32_t tick(EnemyContext& c) {
    int32_t q = core::div(mul(c.world->frame_rate(), 900), mul(c.world->frame_rate(), 30));
    if (q < 1) q = 1;
    int32_t d = core::div(60, q);
    return d < 1 ? 1 : d;
}
// kept while the parent's slots[0] is g
void keep_if_first(EnemyContext& c, EnemyGroup& g) { keep_if_listed(c, g, 0, 0); }
}  // namespace

// attached types 1, 6, 7, 0x1D, 0x30: each part steps down 0x300 every 90 frames (3 poses), gone
// past 0x103FF; the group with all of them gone (and its parent gone)
void move_a01(EnemyContext& c, EnemyGroup& g) {   // 0x821CDFA8
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == -1) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            g.f_ec[i] = sub(g.f_ec[i], tick(c));
            if (g.f_ec[i] >= 0) continue;
            g.y[i] = add(g.y[i], 0x300);
            g.f_cc[i] = core::rem(add(g.f_cc[i], 1), 3);
            g.f_ec[i] = frames(c, 90);
            if (g.y[i] <= 0x103FF) continue;
            g.f_cc[i] = -1;
            g.f_08 = std::min(add(g.f_08, 1), g.count);
            done = g.f_08 == g.count;
        }
        if (done && (g.slots[0] == -1 || !parent_of(c, g) || g.index_guess != parent_of(c, g)->slots[0])) {
            free_enemy_group(c, g);
            return;
        }
    }
}

// attached types 3 and 5: one enemy stepping by its speed every 90 frames (3 poses), across (3) or
// down (5); gone off the side / the bottom. State -1: kept while its parent holds it.
void move_a03(EnemyContext& c, EnemyGroup& g) {   // 0x821CD948 (across), 0x821CDD10 (down: move_a05)
    int32_t& st = g.f_cc[0];
    if (st == -1) return keep_if_first(c, g);
    if (held_by_ship4(c, g, 0)) return;
    g.f_ec[0] = sub(g.f_ec[0], tick(c));
    if (g.f_ec[0] >= 0) return;
    g.x[0] = add(g.speed_x[0], g.x[0]);
    st = core::rem(add(st, 1), 3);
    g.f_ec[0] = frames(c, 90);
    if (g.x[0] > -0x1400 && g.x[0] < 0x1BF00) return;
    free_enemy_group(c, g);
}
void move_a05(EnemyContext& c, EnemyGroup& g) {   // 0x821CDD10
    int32_t& st = g.f_cc[0];
    if (st == -1) return keep_if_first(c, g);
    if (held_by_ship4(c, g, 0)) return;
    g.f_ec[0] = sub(g.f_ec[0], tick(c));
    if (g.f_ec[0] >= 0) return;
    g.y[0] = add(g.speed_y[0], g.y[0]);
    st = core::rem(add(st, 1), 3);
    g.f_ec[0] = frames(c, 90);
    if (g.y[0] < 0x10400) return;
    free_enemy_group(c, g);
}

namespace {
// part k is gone: counted, and the group freed once all are (and its parent gone)
bool part_gone(EnemyContext& c, EnemyGroup& g, size_t k) {
    g.f_cc[k] = 0;
    g.f_08 = std::min(add(g.f_08, 1), g.count);
    return g.f_08 == g.count;
}
bool free_if_done(EnemyContext& c, EnemyGroup& g, bool done) {
    if (!done) return false;
    EnemyGroup* p = parent_of(c, g);
    if (g.slots[0] != -1 && p && g.index_guess == p->slots[0]) return false;
    free_enemy_group(c, g);
    return true;
}
}  // namespace

// attached types 8, 0x0A-0x0D, 0x0F-0x13, 0x19, 0x1A, 0x21, 0x23, 0x33: each part flies at its speed
// until it leaves the screen
void move_a08(EnemyContext& c, EnemyGroup& g) {   // 0x821CE2B0
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (g.x[i] >= -0x1000 && g.x[i] <= 0x1BB00 && g.y[i] >= -0x1000 && g.y[i] <= 0x10000) continue;
            done = part_gone(c, g, i);
        }
        if (free_if_done(c, g, done)) return;
    }
}

// attached type 9: each part flies at its speed with a point (params k, k + 6) on a leash of 0x3000
// (dragged along the side its state names: 0 down, 1 left, 2 up, 3 right); gone when the point
// leaves the screen
void move_a09(EnemyContext& c, EnemyGroup& g) {   // 0x821CE4D8
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (i + 6 >= g.params.size()) continue;   // (never: at most 6 parts)
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            int32_t& px = g.params[i];
            int32_t& py = g.params[i + 6];
            int32_t d = add(absdiff(py, g.y[i]), absdiff(px, g.x[i]));
            if (d > 0x3000) {
                int32_t over = sub(d, 0x3000);
                switch (g.state[i]) {
                case 1: px = sub(px, over); break;
                case 3: px = add(px, over); break;
                case 0: py = add(py, over); break;
                case 2: py = sub(py, over); break;
                default: break;
                }
            }
            if (px >= 0 && px <= 0x1AB00 && py >= 0 && py <= 0xF000) continue;
            done = part_gone(c, g, i);
        }
        if (free_if_done(c, g, done)) return;
    }
}

// attached type 0x0E: like type 9, the point (params k, k + 4) only dragged down; gone below 0xF000
void move_a0e(EnemyContext& c, EnemyGroup& g) {   // 0x821CE710
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (i + 4 >= g.params.size()) continue;   // (never: at most 4 parts)
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            int32_t& px = g.params[i];
            int32_t& py = g.params[i + 4];
            int32_t d = add(absdiff(py, g.y[i]), absdiff(px, g.x[i]));
            if (d > 0x3000) py = add(py, sub(d, 0x3000));
            if (py <= 0xF000) continue;
            done = part_gone(c, g, i);
        }
        if (free_if_done(c, g, done)) return;
    }
}

// 0x821CD4E8: one step at (sx, sy); off the wide field: false. While n counts down, the speed turns
// a third of the way towards 0x400 at (px, py) each frame.
bool home_step(EnemyContext& c, int32_t& x, int32_t& y, int32_t& sx, int32_t& sy, int32_t& n, int32_t px, int32_t py) {
    x = add(step(c, sx), x);
    y = add(step(c, sy), y);
    if (x < -0x3C00 || x > 0x1E700 || y < -0x3C00 || y > 0x12C00) return false;
    if (n < 1) return true;
    n = sub(n, 1);
    int32_t dx = absdiff(px, x), dy = absdiff(py, y);
    int32_t ax, ay;
    int32_t across = px <= x ? -0x400 : 0x400, down = py <= y ? -0x400 : 0x400;
    if (dx == dy) {
        ax = across, ay = down;
    } else if (dx == 0) {
        ax = 0, ay = down;
    } else if (dy == 0) {
        ax = across, ay = 0;
    } else if (dy < dx) {
        ax = across;
        ay = core::div(int32_t(uint32_t(py <= y ? neg(dy) : dy) << 10), dx);
    } else {
        ax = core::div(int32_t(uint32_t(px <= x ? neg(dx) : dx) << 10), dy);
        ay = down;
    }
    sx = core::div(add(sx, ax), 3);
    sy = core::div(add(sy, ay), 3);
    return true;
}

// attached types 0x14, 0x15, 0x28, 0x2D: parts homing on the ship (f_ec counts the turns), params 1
// a 120-frame clock; a part off the wide field is gone
void move_a14(EnemyContext& c, EnemyGroup& g) {   // 0x821CE8C8
    g.params[1] = core::rem(add(g.params[1], 1), frames(c, 120));
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            if (home_step(c, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], g.f_ec[i], c.player->x_guess, c.player->y_guess)) continue;
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && g.index_guess == p->slots[0]) continue;
            if (c.player->mode_04 == 3) release_group_locks(c, g);
            free_enemy_group(c, g);
            return;
        }
    }
}

namespace {
// parts flying at their speed (stepped for the frame rate, or raw), gone off the screen; the group freed
// when all are gone unless its parent's slots[pslot] still holds it
void fly_out(EnemyContext& c, EnemyGroup& g, bool ship4, bool raw, size_t pslot, int32_t wide = 0) {
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (ship4 && held_by_ship4(c, g, k)) continue;
            g.x[i] = add(raw ? g.speed_x[i] : step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(raw ? g.speed_y[i] : step(c, g.speed_y[i]), g.y[i]);
            if (g.x[i] >= -0x1000 - wide && g.x[i] <= 0x1BB00 + wide && g.y[i] >= -0x1000 - wide && g.y[i] <= 0x10000 + wide) continue;
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && pslot < p->slots.size() && g.index_guess == p->slots[pslot]) continue;
            free_enemy_group(c, g);
            return;
        }
    }
}
// fsqrts then fctiwz: the square root rounded to single precision, truncated (NaN: 0x80000000)
int32_t sqrt_single(int32_t v) {
    if (v < 0) return INT32_MIN;
    return int32_t(float(std::sqrt(double(v))));
}
}  // namespace

void move_a16(EnemyContext& c, EnemyGroup& g) { fly_out(c, g, false, false, 0); }   // 0x821CEAD0 (types 0x16, 0x18)
void move_a1b(EnemyContext& c, EnemyGroup& g) { fly_out(c, g, false, false, 1); }   // 0x821CEFB8 (types 0x1B, 0x29, 0x31, 0x34)
void move_a1c(EnemyContext& c, EnemyGroup& g) { fly_out(c, g, true, true, 0); }     // 0x821CF140

// attached type 0x17: like type 9, but the point (params k, k + 6) on a leash of 0x2000 is pulled
// towards the part by sqrt(over^2 / 2) on the longer axis (in proportion on the other)
void move_a17(EnemyContext& c, EnemyGroup& g) {   // 0x821CEC58
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (i + 6 >= g.params.size()) continue;   // (never: at most 6 parts)
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            int32_t x = g.x[i], y = g.y[i];
            int32_t& px = g.params[i];
            int32_t& py = g.params[i + 6];
            int32_t dx = absdiff(px, x), dy = absdiff(py, y);
            if (add(dy, dx) > 0x2000) {
                int32_t o = sub(add(dy, dx), 0x2000);
                int32_t r = sqrt_single(core::div(mul(o, o), 2));
                auto toward = [&](int32_t from, int32_t p) { return from <= p ? neg(r) : r; };
                if (dx == dy) {
                    px = add(px, toward(x, px));
                    py = add(toward(y, py), py);
                } else if (dx == 0) {
                    py = add(toward(y, py), py);
                } else if (dy == 0) {
                    px = add(toward(x, px), px);
                } else if (dx <= dy) {
                    int32_t q = core::div(mul(r, dx), dy);
                    px = add(px < x ? q : neg(q), px);
                    py = add(toward(y, py), py);
                } else {
                    px = add(toward(x, px), px);
                    int32_t q = core::div(mul(r, dy), dx);
                    py = add(py < y ? q : neg(q), py);
                }
            }
            if (px >= 0 && px <= 0x1AB00 && py >= 0 && py <= 0xF000) continue;
            done = part_gone(c, g, i);
        }
        if (free_if_done(c, g, done)) return;
    }
}

// attached type 0x1E: like type 8 on a wider field (-0x2000..0x1CB00, -0x2000..0x11000)
void move_a1e(EnemyContext& c, EnemyGroup& g) { fly_out(c, g, true, false, 0, 0x1000); }   // 0x821CF308

// speeds 0x200 on the longer axis from (x, y) towards (tx, ty), in proportion on the other
// an aim at (tx, ty) from (x, y) at "speed": square on or diagonal at full speed in each; else full
// speed along the longer way and its share along the shorter (dx * speed / dy, products wrapping)
void aim_speed(int32_t tx, int32_t ty, int32_t x, int32_t y, int32_t& sx, int32_t& sy, int32_t speed) {
    int32_t dx = absdiff(tx, x), dy = absdiff(ty, y);
    int32_t across = tx <= x ? neg(speed) : speed, down = y < ty ? speed : neg(speed);
    if (dx == dy) sx = across, sy = down;
    else if (dx == 0) sx = 0, sy = down;
    else if (dy == 0) sx = across, sy = 0;
    else if (dx <= dy) sx = core::div(mul(tx <= x ? neg(dx) : dx, speed), dy), sy = down;
    else sx = across, sy = core::div(mul(ty <= y ? neg(dy) : dy, speed), dx);
}
void aim_200(int32_t tx, int32_t ty, int32_t x, int32_t y, int32_t& sx, int32_t& sy) { aim_speed(tx, ty, x, y, sx, sy, 0x200); }


// attached type 0x1F: its parent's beam. Waits (f_ec), fires (sound 0x72 at the parent), grows
// (params 0 up to 0x1C), holds, shrinks; then the parent (in state 0, after params 1 such beams)
// heads for its params 0/1 at 0x200. The parent in state 4 ends it at once.
void move_a1f(EnemyContext& c, EnemyGroup& g) {   // 0x821CF538
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    if (st == 0) {
        if (g.f_08 != g.count) return;
        return keep_if_first(c, g);
    }
    if (g.slots[0] == -1) return;
    EnemyGroup* pp = parent_of(c, g);
    if (!pp || pp->slots.empty() || g.index_guess != pp->slots[0]) return;
    EnemyGroup& P = *pp;
    if (P.f_cc[0] == 4) {
        st = 0;
        g.f_08 = g.count;
        return;
    }
    int32_t r30 = mul(c.world->frame_rate(), 30);
    if (st == 1) {
        g.f_ec[0] = sub(g.f_ec[0], 1);
        if (g.f_ec[0] != 0) return;
        st = 2;
        g.f_fc[0] = c.player->f_1f8 == 0 ? 0 : frames(c, 300);
        play_se_at(*c.world, 0x72, P.x[0] >> 8, P.y[0] >> 8, 0);
        return;
    }
    if (st == 2) {
        p[0] = add(core::div(0x3C, r30), p[0]);
        if (p[0] > 0x1B) {
            p[0] = 0x1C;
            g.f_ec[0] = core::div(mul(c.world->frame_rate(), P.f_cc[0] == 0 ? 450 : 1200), 30);
            st = 3;
        }
    } else if (st == 3) {
        g.f_ec[0] = sub(g.f_ec[0], 1);
        if (g.f_ec[0] == 0) st = 4;
    } else if (st == 4) {
        p[0] = sub(p[0], core::div(0x3C, r30));
        if (p[0] > 0) return bgm_fade_ms(c, 100);
        p[0] = 0;
        st = 0;
        g.f_08 = g.count;
        if (P.f_cc[0] == 0) {
            p[1] = sub(p[1], 1);
            if (p[1] == 0) {   // the parent moves on
                aim_200(P.params[0], P.params[1], P.x[0], P.y[0], P.speed_x[0], P.speed_y[0]);
                P.f_cc[0] = 1;
                P.hp[0] = P.f_78[0];
            } else {
                g.f_14 = frames(c, 300);
            }
        } else if (P.f_cc[0] == 3) {
            P.f_cc[0] = 2;
        }
        return keep_if_first(c, g);
    } else {
        return;
    }
    bgm_fade_ms(c, 500);
}

// attached type 0x20: parts hopping by their speed each tick of 90 frames (f_cc the 3-step animation,
// -1 gone below 0x103FF); like type 3's parts, but each one held by a ship-4 lock
void move_a20(EnemyContext& c, EnemyGroup& g) {   // 0x821CF9A0
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == -1) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            g.f_ec[i] = sub(g.f_ec[i], tick(c));
            if (g.f_ec[i] >= 0) continue;
            g.x[i] = add(g.speed_x[i], g.x[i]);
            g.y[i] = add(g.speed_y[i], g.y[i]);
            g.f_cc[i] = core::rem(add(g.f_cc[i], 1), 3);
            g.f_ec[i] = frames(c, 90);
            if (g.y[i] <= 0x103FF) continue;
            g.f_cc[i] = -1;
            g.f_08 = std::min(add(g.f_08, 1), g.count);
            done = g.f_08 == g.count;
        }
        if (free_if_done(c, g, done)) return;
    }
}

// 0x821CD6E8: a part flies (stepped for the frame rate); false when off the wide field. Else its
// countdown n (when > 0) ticks, and on reaching 0 the speeds drop to a third.
bool slow_step(EnemyContext& c, int32_t& x, int32_t& y, int32_t& sx, int32_t& sy, int32_t& n) {
    x = add(step(c, sx), x);
    y = add(step(c, sy), y);
    if (x < -0x2000 || x > 0x1CB00 || y < -0x2000 || y > 0x11000) return false;
    if (n > 0) {
        n = sub(n, 1);
        if (n == 0) sx = core::div(sx, 3), sy = core::div(sy, 3);
    }
    return true;
}

namespace {
// parts slowing (slow_step), held by ship-4 locks; kept while the parent's slots[pslot] is g
void slow_parts(EnemyContext& c, EnemyGroup& g, size_t pslot) {
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            if (slow_step(c, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], g.f_ec[i])) continue;
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && p->slots.size() > pslot && g.index_guess == p->slots[pslot]) continue;
            free_enemy_group(c, g);
            return;
        }
    }
}
}  // namespace
void move_a22(EnemyContext& c, EnemyGroup& g) { slow_parts(c, g, 1); }   // 0x821D1B40
void move_a35(EnemyContext& c, EnemyGroup& g) { slow_parts(c, g, 2); }   // 0x821D18C0

// attached type 0x24: parts falling at 0x9600 per second (f_ec a 120-frame clock), gone below 0xFFFF
void move_a24(EnemyContext& c, EnemyGroup& g) {   // 0x821CFCC8
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            g.f_ec[i] = core::rem(add(g.f_ec[i], 1), frames(c, 120));
            g.y[i] = add(core::div(0x9600, mul(c.world->frame_rate(), 30)), g.y[i]);
            if (g.y[i] <= 0xFFFF) continue;
            done = part_gone(c, g, i);
        }
        if (free_if_done(c, g, done)) return;
    }
}

// attached type 0x25: type 0x1E without the ship-4 locks
void move_a25(EnemyContext& c, EnemyGroup& g) { fly_out(c, g, false, false, 0, 0x1000); }   // 0x821CFEC0

// attached type 0x26: parts falling; parts 1, 5, 9, 13 (of each 15) wear box (k % 15) / 4 (from
// command 0x47) from its top by 0x200 when they reach it. Kept while the parent's slots[1] is g.
void move_a26(EnemyContext& c, EnemyGroup& g) {   // 0x821D0050
    auto& box = c.player->f_4c8;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (g.y[i] <= 0x11000) {
                int32_t m = core::rem(k, 15);
                if (m != 1 && m != 5 && m != 9 && m != 13) continue;
                size_t j = size_t(4 * (m / 4));
                int32_t& size = box[j + 4];
                int32_t& top = box[j + 2];
                if (size <= 0 || top > g.y[i]) continue;
                top = add(top, 0x200);
                size = sub(size, 0x200);
            }
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && p->slots.size() > 1 && g.index_guess == p->slots[1]) continue;
            free_enemy_group(c, g);
            return;
        }
    }
}

// attached type 0x27: parts flying; a part whose path since last frame (or its box, -0x700..+0x600,
// at either end) meets one of command 0x47's boxes wears the nearest such box from its top by 0x200
// and is gone. Nearest: the distance to the first of the box's bottom, left, right and top edges the
// ray towards its centre meets. Kept while the parent's slots[2] is g.
void move_a27(EnemyContext& c, EnemyGroup& g) {   // 0x821D01E8
    auto& box = c.player->f_4c8;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            int32_t ox = g.x[i], oy = g.y[i];
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            int32_t x = g.x[i], y = g.y[i];
            if (x >= -0x1000 && x <= 0x1BB00 && y >= -0x1000 && y <= 0x10000) {
                int best = -1;
                int32_t bd = 0;
                for (int j = 0; j < 4; j++) {
                    size_t b = size_t(4 * j);
                    if (box[b + 4] <= 0) continue;
                    int32_t hw = box[b + 3] >> 1, hh = box[b + 4] >> 1;
                    int32_t cx = add(box[b + 1], hw), cy = add(box[b + 2], hh);
                    int32_t l = sub(cx, hw), r = add(cx, hw), t = sub(cy, hh), bt = add(cy, hh);
                    bool hit = core::boxes_overlap(sub(x, 0x700), sub(y, 0x700), add(x, 0x600), add(y, 0x600), l, t, r, bt) ||
                               core::boxes_overlap(sub(ox, 0x700), sub(oy, 0x700), add(ox, 0x600), add(oy, 0x600), l, t, r, bt) ||
                               core::segments_cross(x, y, ox, oy, l, t, l, bt) || core::segments_cross(x, y, ox, oy, r, t, r, bt) ||
                               core::segments_cross(x, y, ox, oy, l, t, r, t) || core::segments_cross(x, y, ox, oy, l, bt, r, bt);
                    if (!hit) continue;
                    int32_t dx = sub(cx, ox), dy = sub(cy, oy);
                    int32_t d = core::ray_hit(l, bt, r, bt, ox, oy, dx, dy);
                    if (d < 0) d = core::ray_hit(l, t, l, bt, ox, oy, dx, dy);
                    if (d < 0) d = core::ray_hit(r, t, r, bt, ox, oy, dx, dy);
                    if (d < 0) d = core::ray_hit(l, t, r, t, ox, oy, dx, dy);
                    if (d >= 0 && (best == -1 || d < bd)) best = j, bd = d;
                }
                if (best != -1) {
                    size_t b = size_t(4 * best);
                    box[b + 4] = sub(box[b + 4], 0x200);
                    box[b + 2] = add(box[b + 2], 0x200);
                    g.f_cc[i] = 0;
                    g.f_08 = std::min(add(g.f_08, 1), g.count);
                }
                continue;
            }
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && p->slots.size() > 2 && g.index_guess == p->slots[2]) continue;
            free_enemy_group(c, g);
            return;
        }
    }
}

// attached type 0x2E: like type 0x22, but the countdown (f_ec) ends with the speeds tripled; kept
// while the parent's slots[1] is g
void move_a2e(EnemyContext& c, EnemyGroup& g) {   // 0x821D0638
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (held_by_ship4(c, g, k)) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (g.x[i] >= -0x2000 && g.x[i] <= 0x1CB00 && g.y[i] >= -0x2000 && g.y[i] <= 0x11000) {
                if (g.f_ec[i] > 0) {
                    g.f_ec[i] = sub(g.f_ec[i], 1);
                    if (g.f_ec[i] == 0) g.speed_x[i] = mul(g.speed_x[i], 3), g.speed_y[i] = mul(g.speed_y[i], 3);
                }
                continue;
            }
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && p->slots.size() > 1 && g.index_guess == p->slots[1]) continue;
            free_enemy_group(c, g);
            return;
        }
    }
}

// attached type 0x2F: lines (up to 4): the head flies; the tail (params k, k + 4) follows at the
// same speed while it is more than 0xC800 behind. Gone once head and tail are past the same edge
// (-0x6000 .. 0x20B00, -0x6000 .. 0x15000). Kept while the parent's slots[2] is g.
void move_a2f(EnemyContext& c, EnemyGroup& g) {   // 0x821D08B0
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        bool done;
        if (g.f_cc[i] == 0) {
            done = g.f_08 == g.count;
        } else {
            if (i + 4 >= g.params.size()) continue;   // (never: at most 4 lines)
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            int32_t& tx = g.params[i];
            int32_t& ty = g.params[i + 4];
            // (the original loops for ever when the tail cannot catch up: a still or a leading tail)
            for (int n = 0; core::distance(g.x[i], g.y[i], tx, ty) > 0xC800 && n < 1000000; n++) {
                tx = add(step(c, g.speed_x[i]), tx);
                ty = add(step(c, g.speed_y[i]), ty);
            }
            int32_t x = g.x[i], y = g.y[i];
            if (!((tx < -0x6000 && x < -0x6000) || (tx > 0x20B00 && x > 0x20B00) || (ty < -0x6000 && y < -0x6000) || (ty > 0x15000 && y > 0x15000))) continue;
            done = part_gone(c, g, i);
        }
        if (done) {
            EnemyGroup* p = parent_of(c, g);
            if (g.slots[0] != -1 && p && p->slots.size() > 2 && g.index_guess == p->slots[2]) continue;
            free_enemy_group(c, g);
            return;
        }
    }
}

// attached type 0x32: type 0x1E kept by the parent's slots[2]
void move_a32(EnemyContext& c, EnemyGroup& g) { fly_out(c, g, true, false, 2, 0x1000); }   // 0x821D0B20

namespace {
// up to 4 parts held by the parent (a main group whose slots[pslot] is g). Each grows
// (params k up to 0x14A at 150 a second), then swings its angle (params k + 4, 0x34..0x4C, direction
// params k + 8) one step a second while its countdown (f_ec) runs; at 0 it is thrown at 5 * the
// angle's (cos, sin). The parent's hp[right + k] at 0 lets it go at once (sided: hp[right + k] right
// of 0xD500, hp[left + k] left of it). Thrown parts fly till off the wide field.
void held_parts(EnemyContext& c, EnemyGroup& g, size_t pslot, bool sided, size_t right, size_t left) {
    auto& p = g.params;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] == 0) {
            if (g.f_08 != g.count) continue;
            EnemyGroup* pp = parent_of(c, g);
            if (g.slots[0] != -1 && pp && pp->slots.size() > pslot && g.index_guess == pp->slots[pslot]) continue;
            free_enemy_group(c, g);
            return;
        }
        if (g.slots[0] == -1) continue;
        EnemyGroup* pp = parent_of(c, g);
        if (!pp || pp->slots.size() <= pslot || pp->x.empty() || g.index_guess != pp->slots[pslot]) continue;
        if (i + 8 >= p.size()) continue;   // (never: at most 4 parts)
        EnemyGroup& P = *pp;
        auto hp_at = [&](size_t n) { return n < P.hp.size() ? P.hp[n] : 1; };   // (the parent has them)
        auto throw_it = [&] {
            g.speed_x[i] = mul(core::icos(p[i + 4]), 5);
            g.speed_y[i] = mul(core::isin(p[i + 4]), 5);
        };
        bool let_go = sided ? (P.x[0] > 0xD500 && hp_at(i + right) == 0) || (P.x[0] < 0xD500 && hp_at(i + left) == 0) : hp_at(i + right) == 0;
        if (let_go) {
            g.f_ec[i] = 0;
            throw_it();
        }
        if (g.f_ec[i] == 0) {
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (g.x[i] >= -0x2000 && g.x[i] <= 0x1CB00 && g.y[i] >= -0x2000 && g.y[i] <= 0x11000) continue;
            if (!part_gone(c, g, i)) continue;
            if (g.slots[0] != -1 && pp && g.index_guess == pp->slots[pslot]) continue;
            free_enemy_group(c, g);
            return;
        }
        if (p[i] < 0x14A) {
            int32_t r30 = mul(c.world->frame_rate(), 30);
            int32_t n = add(core::div(0x96, r30), p[i]);
            p[i] = n < 0x14A ? n : 0x14A;
            if (p[i] == 0x14A) p[i + 8] = p[i + 4] > 0x3F ? 1 : -1;
        } else if (g.f_ec[i] > 0) {
            g.f_ec[i] = sub(g.f_ec[i], 1);
            int32_t sec = core::div(mul(c.world->frame_rate(), 30), 30);
            int32_t& a = p[i + 4];
            int32_t& dir = p[i + 8];
            a = add(a, core::rem(g.f_ec[i], sec) == 0 ? dir : 0);
            if (dir < 0 && a < 0x35) a = 0x34, dir = 1;
            else if (dir > 0 && a > 0x4B) a = 0x4C, dir = -1;
            if (g.f_ec[i] == 0) throw_it();
        }
    }
}
}  // namespace
void move_a2a(EnemyContext& c, EnemyGroup& g) { held_parts(c, g, 2, true, 38, 42); }   // 0x821D0D50
void move_a2b(EnemyContext& c, EnemyGroup& g) { held_parts(c, g, 3, false, 54, 0); }   // 0x821D1150
void move_a2c(EnemyContext& c, EnemyGroup& g) { held_parts(c, g, 4, false, 56, 0); }   // 0x821D1508

// attached type 0x36: parts flying (held by ship-4 locks), counted as they leave the screen; the
// group is never freed here
void move_a36(EnemyContext& c, EnemyGroup& g) {   // 0x821D1CE0
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] == 0 || held_by_ship4(c, g, k)) continue;
        g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
        g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
        if (g.x[i] >= -0x1000 && g.x[i] <= 0x1BB00 && g.y[i] >= -0x1000 && g.y[i] <= 0x10000) continue;
        part_gone(c, g, i);
    }
}

// 0x821D1EB8: attached pass 1, once a frame: every attached group's mover by its type (nothing while
// the stage is ending, player +0x1C8)
void move_attached_groups(EnemyContext& c) {
    if (c.player->f_1c8 != 0) return;
    for (EnemyGroup& g : *c.attached) {
        switch (g.type) {
        case 1: case 6: case 7: case 0x1D: case 0x30: move_a01(c, g); break;
        case 2: move_a02(c, g); break;
        case 3: move_a03(c, g); break;
        case 4: move_a04(c, g); break;
        case 5: move_a05(c, g); break;
        case 8: case 0xA: case 0xB: case 0xC: case 0xD: case 0xF: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x19: case 0x1A: case 0x21: case 0x23: case 0x33: move_a08(c, g); break;
        case 9: move_a09(c, g); break;
        case 0xE: move_a0e(c, g); break;
        case 0x14: case 0x15: case 0x28: case 0x2D: move_a14(c, g); break;
        case 0x16: case 0x18: move_a16(c, g); break;
        case 0x17: move_a17(c, g); break;
        case 0x1B: case 0x29: case 0x31: case 0x34: move_a1b(c, g); break;
        case 0x1C: move_a1c(c, g); break;
        case 0x1E: move_a1e(c, g); break;
        case 0x1F: move_a1f(c, g); break;
        case 0x20: move_a20(c, g); break;
        case 0x22: move_a22(c, g); break;
        case 0x24: move_a24(c, g); break;
        case 0x25: move_a25(c, g); break;
        case 0x26: move_a26(c, g); break;
        case 0x27: move_a27(c, g); break;
        case 0x2A: move_a2a(c, g); break;
        case 0x2B: move_a2b(c, g); break;
        case 0x2C: move_a2c(c, g); break;
        case 0x2E: move_a2e(c, g); break;
        case 0x2F: move_a2f(c, g); break;
        case 0x32: move_a32(c, g); break;
        case 0x35: move_a35(c, g); break;
        case 0x36: move_a36(c, g); break;
        default: break;
        }
    }
}

}  // namespace game
