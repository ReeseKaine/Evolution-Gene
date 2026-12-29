// Per-frame movement of the main enemy groups (picked by type in 0x822434B8). Decompiled from the
// Xbox program; verified by bench/tests/enemies.cpp.
#include "game/enemies.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <algorithm>

namespace game {

using core::add;
using core::mul;

void release_group_locks(EnemyContext& c, EnemyGroup& g) {
    LockOnsGuess& l = *c.locks;
    for (int32_t k = 0; k < g.count; k++) {
        for (int i = 0; i < 8; i++)
            if (l.kind[i] == g.list_guess && l.group[i] == g.index_guess && l.enemy[i] == k) {
                l.f_5dc[i] = 0;
                l.kind[i] = l.group[i] = l.enemy[i] = -1;
                break;
            }
        g.f_98[k] = 0;
    }
}

namespace {

// the playfield with a margin: enemies past it are gone
bool off_x(int32_t x) { return x < -0x7800 || x > 0x22300; }
bool off_y(int32_t y) { return y < -0x7800 || y > 0x16800; }

// a speed given per 30 fps frame, at the current frame rate (the original traps when rate * 30 is 0)
int32_t step(EnemyContext& c, int32_t speed) { return core::div(mul(speed, 30), mul(c.world->frame_rate(), 30)); }

void drop_group(EnemyContext& c, EnemyGroup& g) {   // its lock-ons freed (on the lock-on ship), then freed
    if (c.player->mode_04 == 3) release_group_locks(c, g);
    free_enemy_group(c, g);
}

}  // namespace

void move_0c(EnemyContext& c, EnemyGroup& g) {   // one enemy flying across
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    if (off_x(g.x[0])) drop_group(c, g);
}

void move_26(EnemyContext& c, EnemyGroup& g) {   // drifting with the screen; each leaves on its own
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] <= 0) continue;
        g.x[k] = add(c.player->drift_x_guess, g.x[k]);
        g.y[k] = add(c.player->drift_y_guess, g.y[k]);
        if (off_x(g.x[k]) || off_y(g.y[k])) {
            if (c.player->mode_04 == 3) release_lock(c, 1, g.index_guess, k);
            g.f_08 = int32_t(uint32_t(g.f_08) - 1);
            if (g.f_08 < 1) {   // the last one: the group goes
                unlink_enemy_group(c, g);
                free_enemy_group(c, g);
                return;
            }
        }
    }
}

void move_2c(EnemyContext& c, EnemyGroup& g) {   // all fly on; the group goes when the first leaves
    for (int32_t k = 0; k < g.count; k++) {
        g.x[k] = add(step(c, g.speed_x[k]), g.x[k]);
        g.y[k] = add(step(c, g.speed_y[k]), g.y[k]);
    }
    if (off_x(g.x[0]) || off_y(g.y[0])) {
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        unlink_enemy_group(c, g);
        free_enemy_group(c, g);
    }
}

void move_50(EnemyContext& c, EnemyGroup& g) {   // a row flying across (no frame-rate scaling)
    if (g.f_08 == 0 && g.f_0c != 0) {
        drop_group(c, g);
        return;
    }
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] <= 0) continue;
        g.x[k] = add(g.speed_x[k], g.x[k]);
        if (off_x(g.x[k])) {
            if (c.player->mode_04 == 3) release_lock(c, 1, g.index_guess, k);
            g.hp[k] = 0;
            g.f_08 = int32_t(uint32_t(g.f_08) - 1);
        }
    }
}

namespace {
bool off(int32_t x, int32_t y) { return off_x(x) || off_y(y); }

void drop_linked(EnemyContext& c, EnemyGroup& g) {   // lock-ons, links, then the group
    if (c.player->mode_04 == 3) release_group_locks(c, g);
    unlink_enemy_group(c, g);
    free_enemy_group(c, g);
}

// stop at a target when moving towards it and reaching or passing it
bool reached(int32_t speed, int32_t pos, int32_t target) { return (speed > 0 && pos >= target) || (speed < 0 && pos <= target); }
}  // namespace

void move_08(EnemyContext& c, EnemyGroup& g) {   // to the point (params 2, 3); gone if that is off screen
    if (g.f_cc[0] != 0) return;
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (reached(g.speed_x[0], g.x[0], g.params[2])) g.x[0] = g.params[2];
    if (reached(g.speed_y[0], g.y[0], g.params[3])) g.y[0] = g.params[3];
    if (g.x[0] == g.params[2] && g.y[0] == g.params[3] && off(g.x[0], g.y[0])) drop_linked(c, g);
}

void move_13(EnemyContext& c, EnemyGroup& g) {   // to the point (params 0, 1), stopping there
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (reached(g.speed_x[0], g.x[0], g.params[0])) g.x[0] = g.params[0], g.speed_x[0] = 0;
    if (reached(g.speed_y[0], g.y[0], g.params[1])) g.y[0] = g.params[1], g.speed_y[0] = 0;
    if (g.x[0] == g.params[0] && g.y[0] == g.params[1] && off(g.x[0], g.y[0])) drop_linked(c, g);
}

void move_16(EnemyContext& c, EnemyGroup& g) {   // a launcher drifting with the screen
    g.x[0] = add(c.player->drift_x_guess, g.x[0]);
    g.y[0] = add(c.player->drift_y_guess, g.y[0]);
    int32_t pi = g.slots[0];
    bool parent = pi >= 0 && pi < kGroupCount;   // (always, in the game)
    if (off(g.x[0], g.y[0])) {
        if (parent) (*c.groups)[pi].f_0c = -1;   // tells the parent it is gone
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
        return;
    }
    if (g.y[0] < 0 || g.y[0] > 0xF000) return;
    g.f_14 = int32_t(uint32_t(g.f_14) - 1);
    if (g.f_14 != 0 || !parent) return;
    g.f_14 = g.f_10;   // every f_10 frames: the parent's first dead enemy comes back here
    EnemyGroup& p = (*c.groups)[pi];
    for (int32_t j = 0; j < p.count; j++)
        if (p.hp[j] == 0) {
            p.f_cc[j] = 1;
            p.hp[j] = p.f_78[j];
            p.x[j] = g.x[0];
            p.y[j] = g.y[0];
            p.speed_x[j] = g.params[0] != 0 ? -0x200 : 0x200;
            p.speed_y[j] = 0;
            p.f_ec[j] = 0;
            p.f_08 = std::min(p.f_08 + 1, p.count);
            return;
        }
}

void move_2b(EnemyContext& c, EnemyGroup& g) {
    if (g.f_cc[0] == 0) {   // flying: gone when the first leaves the screen
        for (int32_t k = 0; k < g.count; k++) {
            g.x[k] = add(step(c, g.speed_x[k]), g.x[k]);
            g.y[k] = add(step(c, g.speed_y[k]), g.y[k]);
        }
        if (!off(g.x[0], g.y[0])) return;
    } else {
        if (g.f_cc[0] != 1) return;
        int32_t r = mul(c.world->frame_rate(), 30);   // shrinking: gone at 400 (the original traps at 0)
        g.params[1] = int32_t(uint32_t(g.params[1]) - uint32_t(r ? 600 / r : 0));
        if (g.params[1] > 400) return;
    }
    drop_linked(c, g);
}

void move_3c(EnemyContext& c, EnemyGroup& g) {   // each flies on its own; +0xEC counts down
    if (g.f_08 == 0 && g.f_0c != 0) {
        drop_linked(c, g);
        return;
    }
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] <= 0) continue;
        g.x[k] = add(step(c, g.speed_x[k]), g.x[k]);
        g.y[k] = add(step(c, g.speed_y[k]), g.y[k]);
        if (off(g.x[k], g.y[k])) {
            if (c.player->mode_04 == 3) release_lock(c, 1, g.index_guess, k);
            g.hp[k] = 0;
            g.f_08 = int32_t(uint32_t(g.f_08) - 1);
        }
        if (g.f_ec[k] > 0) g.f_ec[k]--;
    }
}

namespace {
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
int32_t dec(int32_t& v) { int32_t old = v; v = int32_t(uint32_t(v) - 1); return old; }   // v--, the old value
}  // namespace

namespace {
// a ring round (params 0, 1): the turn params 3 (of frames(300)), radius step(params 2)
void place_ring(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    int32_t r30 = mul(c.world->frame_rate(), 30);
    int32_t ang = mul(r30 ? 750 / r30 : 0, p[3]);
    int32_t radius = step(c, p[2]);
    int32_t cx = p[0], cy = p[1];
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] > 0) {
            g.x[k] = add(mul(core::icos(ang), radius), cx);
            g.y[k] = add(mul(core::isin(ang), radius), cy);
        }
        ang = (core::div(256, g.count) + ang) & 255;
    }
}
// the turn goes on by params 4 each frame
void turn_ring(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    int32_t a = frames(c, 300), per = frames(c, 300);   // (the original traps when per is 0)
    p[3] = core::rem(add(add(a, p[3]), p[4]), per);
}
}  // namespace

void move_1a(EnemyContext& c, EnemyGroup& g) {   // a ring turning round (params 0, 1), growing
    if (g.f_cc[0] == 0) {   // waiting
        if (dec(g.f_ec[0]) == 1) g.f_cc[0] = 1;
        return;
    }
    if (g.f_cc[0] != 1) return;
    auto& p = g.params;
    turn_ring(c, g);
    p[2] = add(p[5], p[2]);   // the radius grows by params 5
    if (step(c, p[2]) >= 300) {   // too big: gone
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
        return;
    }
    place_ring(c, g);
}

void move_27(EnemyContext& c, EnemyGroup& g) {   // to the point (params 0, 1); then state 1 (or gone)
    if (g.f_cc[0] != 0) return;
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (reached(g.speed_x[0], g.x[0], g.params[0])) g.x[0] = g.params[0], g.speed_x[0] = 0;
    if (reached(g.speed_y[0], g.y[0], g.params[1])) g.y[0] = g.params[1], g.speed_y[0] = 0;
    if (g.x[0] != g.params[0] || g.y[0] != g.params[1]) return;
    if (off(g.x[0], g.y[0])) drop_linked(c, g);
    else g.f_cc[0] = 1;
}

void move_2e(EnemyContext& c, EnemyGroup& g) {   // dropping onto the boxes and wearing them down
    auto& box = c.player->f_4c8;
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] <= 0) continue;
        int32_t* b = size_t(2 + 4 * k + 2) < box.size() ? &box[size_t(2 + 4 * k)] : nullptr;   // (never past 10)
        switch (g.f_cc[k]) {
        case 0:   // waiting
            if (dec(g.f_ec[k]) == 1) {
                g.f_cc[k] = 1;
                g.f_ec[k] = frames(c, 300);
                g.speed_y[k] = 0xC0;
            }
            break;
        case 1:   // falling
            g.y[k] = add(step(c, g.speed_y[k]), g.y[k]);
            if (b && b[2] > 0 && g.y[k] >= add(b[0], -0x500)) {   // on the box: every 300 frames it shrinks
                g.y[k] = add(b[0], -0x500);
                if (dec(g.f_ec[k]) == 1) {
                    b[0] = add(b[0], 0x200);
                    b[2] = add(b[2], -0x200);
                    g.f_ec[k] = frames(c, 300);
                }
                break;
            }
            if (g.y[k] > 0x10400) {
                if (c.player->mode_04 == 3) release_lock(c, 1, g.index_guess, k);
                g.hp[k] = 0;
            }
            break;
        case 2:
            if (dec(g.f_ec[k]) == 1) {
                if (c.player->mode_04 == 3) release_lock(c, 1, g.index_guess, k);
                g.hp[k] = 0;
            }
            break;
        default: break;
        }
    }
}

void move_1b(EnemyContext& c, EnemyGroup& g) {   // a ring turning and shrinking; it blows up at 0
    if (g.f_cc[0] != 1) return;
    auto& p = g.params;
    turn_ring(c, g);
    p[2] = int32_t(uint32_t(p[2]) - uint32_t(p[5]));
    if (step(c, p[2]) < 1) {
        for (int32_t k = 0; k < g.count; k++)
            if (g.hp[k] > 0) add_explosion(c, g.x[k], g.y[k]);
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
        return;
    }
    place_ring(c, g);
}

void move_05(EnemyContext& c, EnemyGroup& g) {   // in to params 2, wait, wait, back out to params 0
    int32_t& st = g.f_cc[0];
    switch (st) {
    case 0:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (!reached(g.speed_x[0], g.x[0], g.params[2])) return;
        g.x[0] = g.params[2];
        st = 1;
        g.f_ec[0] = frames(c, 150);
        return;
    case 1:
        g.f_ec[0] = int32_t(uint32_t(g.f_ec[0]) - 1);
        if (g.f_ec[0] >= 0) return;
        st = 2;
        g.f_ec[0] = frames(c, 450);
        return;
    case 2:
        g.f_ec[0] = int32_t(uint32_t(g.f_ec[0]) - 1);
        if (g.f_ec[0] >= 0) return;
        st = 3;
        g.speed_x[0] = int32_t(0u - uint32_t(g.speed_x[0]));
        return;
    case 3:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (!reached(g.speed_x[0], g.x[0], g.params[0])) return;
        g.x[0] = g.params[0];
        drop_linked(c, g);
        return;
    default: return;
    }
}

void move_2d(EnemyContext& c, EnemyGroup& g) {   // each to its own point (params k, k + 5), then state 2
    if (g.f_08 == 0 && g.f_0c != 0) {
        drop_linked(c, g);
        return;
    }
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] <= 0) continue;
        if (g.f_cc[k] == 1) {
            if (size_t(k + 5) >= g.params.size()) continue;   // (never past 10)
            int32_t tx = g.params[size_t(k)], ty = g.params[size_t(k + 5)];
            g.x[k] = add(step(c, g.speed_x[k]), g.x[k]);
            g.y[k] = add(step(c, g.speed_y[k]), g.y[k]);
            if (reached(g.speed_x[k], g.x[k], tx)) g.x[k] = tx;
            if (reached(g.speed_y[k], g.y[k], ty)) g.y[k] = ty;
            if (g.x[k] == tx && g.y[k] == ty) g.f_cc[k] = 2;
        } else if (g.f_cc[k] == 3) {
            g.f_ec[k] = int32_t(uint32_t(g.f_ec[k]) - 1);
            if (g.f_ec[k] < 0) g.f_cc[k] = 2;
        }
    }
}

void move_17(EnemyContext& c, EnemyGroup& g) {   // across until level with the player, then up or down
    if (g.f_08 == 0 && g.f_0c != 0) {
        drop_linked(c, g);
        return;
    }
    const PlayerGuess& pl = *c.player;
    for (int32_t k = 0; k < g.count; k++) {
        if (g.hp[k] <= 0) continue;
        if (g.f_cc[k] == 1) {
            g.x[k] = add(step(c, g.speed_x[k]), g.x[k]);
            if (reached(g.speed_x[k], g.x[k], pl.x_guess)) {
                g.speed_x[k] = 0;
                g.speed_y[k] = pl.y_guess < g.y[k] ? -0x200 : 0x200;
                g.f_cc[k] = 2;
            }
        } else if (g.f_cc[k] == 2) {
            g.y[k] = add(step(c, g.speed_y[k]), g.y[k]);
            if (off(g.x[k], g.y[k])) {
                if (c.player->mode_04 == 3) release_lock(c, 1, g.index_guess, k);
                g.hp[k] = 0;
                g.f_08 = int32_t(uint32_t(g.f_08) - 1);
            }
            if (g.f_ec[k] > 0) g.f_ec[k]--;
        }
    }
}

int32_t turret_frame(int32_t upside_down, int32_t a) {
    if (upside_down == 0) {
        if (a > 0x38 && a < 0x81) return 0;
        if (a > 0x28 && a < 0x39) return 1;
        if (a > 0x18 && a < 0x29) return 2;
        if (a < 9) return 4;
        if (a < 0x19) return 3;
        if (a > 0x80 && a < 0xC9) return 5;
        if (a < 0xCA) return 9;   // (0xC9: the original's ranges leave this one to frame 9)
        if (a < 0xD9) return 6;
        if (a < 0xE9) return 7;
        if (a < 0xF9) return 8;
        return 9;
    }
    if (a < 0x49) return 0;
    if (a < 0x59) return 1;
    if (a < 0x69) return 2;
    if (a < 0x79) return 3;
    if (a < 0x81) return 4;
    if (a < 0x89) return 9;
    if (a < 0x99) return 8;
    if (a < 0xA9) return 7;
    if (a < 0xB9) return 6;
    return 5;
}

void move_11(EnemyContext& c, EnemyGroup& g) {   // a turret drifting with the screen, aiming at the player
    g.x[0] = add(c.player->drift_x_guess, g.x[0]);
    g.y[0] = add(c.player->drift_y_guess, g.y[0]);
    if (off(g.x[0], g.y[0])) {
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
        return;
    }
    auto& p = g.params;
    p[1] = core::iatan2(int32_t(uint32_t(c.player->x_guess) - uint32_t(g.x[0])), int32_t(uint32_t(c.player->y_guess) - uint32_t(g.y[0])));
    p[2] = turret_frame(p[0], p[1]);
}

void move_23(EnemyContext& c, EnemyGroup& g) {   // bouncing off the sides, bobbing up and down
    auto& p = g.params;
    int32_t per = frames(c, 720);   // (the original traps at 0)
    p[3] = core::rem(add(p[3], 1), per);
    int32_t r30 = mul(c.world->frame_rate(), 30);
    p[4] = (add(r30 ? 0x1E00 / r30 : 0, p[4])) & 0xFFF;
    g.y[0] = add(c.player->drift_y_guess, g.y[0]);
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    g.speed_y[0] = add(p[0], g.speed_y[0]);   // the bob: speed swings between -params 1 and params 1
    int32_t lim = p[1], nlim = int32_t(0u - uint32_t(p[1]));
    if (g.speed_y[0] >= lim) {
        g.speed_y[0] = lim;
        p[0] = int32_t(0u - uint32_t(p[0]));
    } else if (g.speed_y[0] <= nlim) {
        g.speed_y[0] = nlim;
        p[0] = int32_t(0u - uint32_t(p[0]));
    }
    if (g.speed_x[0] < 0 && g.x[0] <= 0xC00) {   // the side walls
        g.x[0] = 0xC00;
        g.speed_x[0] = int32_t(0u - uint32_t(g.speed_x[0]));
    } else if (g.speed_x[0] > 0 && g.x[0] >= 0x19F00) {
        g.x[0] = 0x19F00;
        g.speed_x[0] = int32_t(0u - uint32_t(g.speed_x[0]));
    }
    if (off(g.x[0], g.y[0])) {
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
    }
}

namespace {
int32_t absdiff(int32_t a, int32_t b) {   // the game's "sub." idiom
    int32_t d = int32_t(uint32_t(a) - uint32_t(b));
    return d < 0 ? int32_t(uint32_t(b) - uint32_t(a)) : d;
}
}  // namespace

void move_5b(EnemyContext& c, EnemyGroup& g) {   // drifting; leans towards the player on one axis
    const PlayerGuess& pl = *c.player;
    g.x[0] = add(pl.drift_x_guess, g.x[0]);
    g.y[0] = add(pl.drift_y_guess, g.y[0]);
    bool gone = off_x(g.x[0]) || (g.y[0] < -0x7800 && pl.drift_y_guess < 0) || (g.y[0] > 0x16800 && pl.drift_y_guess > 0);
    if (gone) {
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
        return;
    }
    auto& p = g.params;
    int32_t n = p[3];   // the reach (distance for the full lean p[4])
    if (n < 1) return;
    bool vertical = p[5] == 0 || p[5] == 1;
    int32_t d = vertical ? absdiff(pl.pos_y_guess, g.y[0]) : absdiff(pl.pos_x_guess, g.x[0]);
    if (d >= n) d = n;
    int32_t lean = core::div(mul(p[4], d), n);
    if (lean >= p[4]) lean = p[4];
    if (vertical) p[1] = add(int32_t(uint32_t(p[6]) - uint32_t(p[4])), lean);
    else p[2] = add(int32_t(uint32_t(p[7]) - uint32_t(p[4])), lean);
}

namespace {
int32_t neg(int32_t v) { return int32_t(0u - uint32_t(v)); }
bool dec_below0(int32_t& v) { v = int32_t(uint32_t(v) - 1); return v < 0; }
}  // namespace

void move_07(EnemyContext& c, EnemyGroup& g) {   // in to (params 2, 3), wait, wait, turn back vertically, out
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    switch (st) {
    case 0:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (reached(g.speed_x[0], g.x[0], p[2])) g.x[0] = p[2];
        if (reached(g.speed_y[0], g.y[0], p[3])) g.y[0] = p[3];
        if (g.x[0] != p[2] || g.y[0] != p[3]) return;
        st = 1;
        g.f_ec[0] = frames(c, 90);
        return;
    case 1:
        if (!dec_below0(g.f_ec[0])) return;
        st = 2;
        g.f_ec[0] = frames(c, 30);
        return;
    case 2:
        if (!dec_below0(g.f_ec[0])) return;
        st = 3;
        g.speed_y[0] = neg(g.speed_y[0]);
        return;
    case 3:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (off(g.x[0], g.y[0])) drop_linked(c, g);
        return;
    default: return;
    }
}

namespace {
// speeds towards (tx, ty) from (x, y): "sp" on the longer axis, in proportion on the other
void aim_at(int32_t tx, int32_t ty, int32_t x, int32_t y, int32_t sp, int32_t& sx, int32_t& sy) {
    int32_t dx = absdiff(tx, x), dy = absdiff(ty, y);
    int32_t across = tx <= x ? neg(sp) : sp, down = ty <= y ? neg(sp) : sp;
    if (dx == dy) {
        sx = across, sy = down;
    } else if (dx == 0) {
        sx = 0, sy = down;
    } else if (dy == 0) {
        sx = across, sy = 0;
    } else if (dy < dx) {
        int32_t q = core::div(mul(sp, dy), dx);
        sx = across, sy = y < ty ? q : neg(q);
    } else {
        int32_t q = core::div(mul(sp, dx), dy);
        sx = x < tx ? q : neg(q), sy = down;
    }
}
}  // namespace

void move_0a(EnemyContext& c, EnemyGroup& g) {   // waits, then aims at the player (speed_x = the speed)
    int32_t& st = g.f_cc[0];
    if (st == 0) {
        if (dec(g.f_ec[0]) != 1) return;
        st = 1;
        g.f_ec[0] = core::div(mul(mul(c.world->frame_rate(), g.params[0]), 30), 30);
        const PlayerGuess& pl = *c.player;
        int32_t px = pl.x_guess, py = pl.y_guess, x = g.x[0], y = g.y[0];
        int32_t dx = absdiff(px, x), dy = absdiff(py, y), sp = g.speed_x[0];
        int32_t sx, sy;
        if (dx == dy) {
            sx = px <= x ? neg(sp) : sp;
            sy = y < py ? sp : neg(sp);
        } else if (dx == 0) {
            sx = 0;
            sy = y < py ? sp : neg(sp);
        } else if (dy == 0) {
            sx = px <= x ? neg(sp) : sp;
            sy = 0;
        } else if (dx <= dy) {   // full speed down, across in proportion
            int32_t q = core::div(mul(sp, dx), dy);
            sx = x < px ? q : neg(q);
            sy = y < py ? sp : neg(sp);
        } else {
            int32_t q = core::div(mul(sp, dy), dx);
            sx = px <= x ? neg(sp) : sp;
            sy = y < py ? q : neg(q);
        }
        g.speed_x[0] = sx;
        g.speed_y[0] = sy;
        return;
    }
    if (st == 1) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (dec(g.f_ec[0]) != 1) return;
        st = 2;
        g.f_ec[0] = frames(c, 90);
        return;
    }
    if (st == 2 && dec(g.f_ec[0]) == 1) drop_linked(c, g);
}

void move_10(EnemyContext& c, EnemyGroup& g) {   // a snake bouncing in a box; params 0-5 / 6-11 = its trail
    auto& p = g.params;
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    bool bounced = false;
    if (g.speed_x[0] < 1) {
        if (g.x[0] <= 0x400) g.x[0] = 0x400, bounced = true, g.speed_x[0] = neg(g.speed_x[0]);
    } else if (g.x[0] >= 0x1A800) {
        g.x[0] = 0x1A800, bounced = true, g.speed_x[0] = neg(g.speed_x[0]);
    }
    if (g.speed_y[0] < 1) {
        if (g.y[0] <= 0x400) g.y[0] = 0x400, bounced = true, g.speed_y[0] = neg(g.speed_y[0]);
    } else if (g.y[0] >= 0xED00) {
        g.y[0] = 0xED00, bounced = true, g.speed_y[0] = neg(g.speed_y[0]);
    }
    p[0] = g.x[0];
    p[6] = g.y[0];
    if (bounced)   // a new corner: the trail moves along
        for (int i = 5; i >= 1; i--) p[i] = p[i - 1], p[6 + i] = p[6 + i - 1];
    int64_t len = 0;
    for (int i = 0; i < 5; i++) len += core::distance(p[i], p[6 + i], p[i + 1], p[7 + i]);
    if (len <= 0x11800) return;
    int64_t excess = len - 0x11800;   // too long: cut the tail back
    for (int i = 5; i >= 1; i--) {
        if (excess < 1) return;
        if (p[i] == p[i - 1] && p[6 + i] == p[5 + i]) continue;
        int64_t d = core::distance(p[i], p[6 + i], p[i - 1], p[5 + i]);
        if (d < excess) {
            p[i] = p[i - 1];
            excess -= d;
            p[6 + i] = p[5 + i];
        } else {
            int64_t ex = p[i] <= p[i - 1] ? -excess : excess;
            p[i] = int32_t(uint32_t(p[i]) - uint32_t(ex));
            int64_t ey = p[6 + i] <= p[5 + i] ? -excess : excess;
            p[6 + i] = int32_t(uint32_t(p[6 + i]) - uint32_t(ey));
            excess = 0;
        }
        for (int j = i + 1; j <= 5; j++) p[j] = p[i], p[6 + j] = p[6 + i];
    }
}

void move_0b(EnemyContext& c, EnemyGroup& g) {   // a beam: charge, fire (sweeping params 0-8), wait, move
    int32_t& st = g.f_cc[0];
    int32_t& t = g.f_ec[0];
    auto& p = g.params;
    auto tick = [&] { t = int32_t(uint32_t(t) - 1); return t == 0; };
    switch (st) {
    case 0:
        if (!tick()) return;
        t = frames(c, 900);
        st = 1;
        return;
    case 1:
        if (!tick()) return;
        t = frames(c, 30);
        st = 2;
        play_se(*c.world, 0x75);
        return;
    case 2:
        for (int i = 0; i < 9; i++)
            if (p[size_t(i)] > 0) p[size_t(i)]--;
        if (tick()) {
            t = frames(c, 30);
            for (int i = 0; i < 9; i++)   // the next piece lights up
                if (p[size_t(i)] < 0) {
                    p[size_t(i)] = 5;
                    break;
                }
        }
        if (p[8] == 0) {   // the last piece has gone out: to the other side
            t = frames(c, 900);
            st = 3;
            g.x[0] = p[9];
            p[9] = int32_t(0x1AA00u - uint32_t(g.x[0]));
        }
        return;
    case 3:
        if (!tick()) return;
        t = frames(c, 600);
        st = 4;
        return;
    case 4: {
        if (!tick()) return;
        t = frames(c, 600);
        st = 0;
        for (int i = 0; i < 9; i++) p[size_t(i)] = -1;
        int32_t m = c.game_mode_guess == 16 ? 0x32 : 0x14;   // a random place on the side away from the player
        int32_t u = c.player->x_guess <= 0xD500 ? rand_below(*c.world, 0xD7 - 2 * m) + m + 0xD5
                                                : rand_below(*c.world, 2 * (0x6B - m)) + m;
        g.x[0] = int32_t(uint32_t(u) << 8);
        g.y[0] = c.player->y_guess;
        p[9] = int32_t(0x1AA00u - uint32_t(g.x[0]));
        p[10] = absdiff(p[9], g.x[0]) >> 8;
        return;
    }
    default: return;
    }
}

void move_19(EnemyContext& c, EnemyGroup& g) {   // waits, aims at the player, flies 0x32 pixels, again
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    switch (st) {
    case 0:
        if (dec(g.f_ec[0]) == 1) st = 1;
        return;
    case 1:
        p[3] = core::rem(add(p[3], 1), frames(c, 240));   // (the original traps at 0)
        if (p[3] == 0) {
            st = 2;
            g.f_ec[0] = frames(c, 30);
        }
        return;
    case 2: {
        if (!dec_below0(g.f_ec[0])) return;
        st = 3;
        aim_at(c.player->x_guess, c.player->y_guess, g.x[0], g.y[0], p[2], g.speed_x[0], g.speed_y[0]);
        p[0] = g.x[0];   // where this run starts
        p[1] = g.y[0];
        return;
    }
    case 3:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (core::distance(p[0], p[1], g.x[0], g.y[0]) >= 0x3200) st = 1;
        return;
    default: return;
    }
}

void move_5a(EnemyContext& c, EnemyGroup& g) {   // a piston drifting with the screen: out, wait, in, wait
    const PlayerGuess& pl = *c.player;
    g.x[0] = add(pl.drift_x_guess, g.x[0]);
    g.y[0] = add(pl.drift_y_guess, g.y[0]);
    if (off_x(g.x[0]) || (g.y[0] < -0x7800 && pl.drift_y_guess < 0) || (g.y[0] > 0x16800 && pl.drift_y_guess > 0)) {
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
        return;
    }
    int32_t& t = g.f_ec[0];
    if (t != 0) {
        if (t < 1) return;
        t--;
        if (t != 0) return;
    }
    auto& p = g.params;
    bool vertical = p[6] == 0 || p[6] == 1;
    int32_t& pos = vertical ? p[1] : p[2];
    int32_t out = vertical ? p[7] : p[8];
    if (g.f_cc[0] == 0) {   // going out to "out"
        pos = add(step(c, p[0]), pos);
        if (pos < out) return;
        pos = out;
        t = core::div(mul(mul(c.world->frame_rate(), p[3]), 30), 30);
        g.f_cc[0] = 1;
        return;
    }
    pos = int32_t(uint32_t(pos) - uint32_t(step(c, p[0])));   // back in to out - params 5
    int32_t in = int32_t(uint32_t(out) - uint32_t(p[5]));
    if (in < pos) return;
    pos = in;
    t = vertical ? core::div(mul(mul(c.world->frame_rate(), p[4]), 30), 30) : p[4];   // (not scaled across)
    g.f_cc[0] = 0;
}

namespace {
void stop_on(int32_t& speed, int32_t& pos, int32_t target) {
    if (reached(speed, pos, target)) pos = target, speed = 0;
}
}  // namespace

namespace {
void fly_in_then_off(EnemyContext& c, EnemyGroup& g) {   // in to (params 0, 1), then off in a direction (params 5)
    auto& p = g.params;
    if (g.f_cc[0] == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[4] = add(core::div(mul(d, 3000), p[2]), 1000);   // size by distance (the original traps on params 2 == 0)
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        if (off(g.x[0], g.y[0])) {
            drop_linked(c, g);
            return;
        }
        g.f_cc[0] = 1;
        p[4] = 1000;
        switch (p[5]) {
        case 0: g.speed_x[0] = 0, g.speed_y[0] = p[3]; break;
        case 1: g.speed_x[0] = neg(p[3]), g.speed_y[0] = 0; break;
        case 2: g.speed_x[0] = 0, g.speed_y[0] = neg(p[3]); break;
        default: g.speed_x[0] = p[3], g.speed_y[0] = 0; break;
        }
        return;
    }
    if (g.f_cc[0] != 1) return;
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (off(g.x[0], g.y[0])) drop_linked(c, g);
}
}  // namespace

void move_1d(EnemyContext& c, EnemyGroup& g) {
    g.f_ec[0] = int32_t((uint32_t(g.f_ec[0]) + 1) & 15);   // animation
    fly_in_then_off(c, g);
}

void move_1c(EnemyContext& c, EnemyGroup& g) {
    g.f_ec[0] = core::rem(add(g.f_ec[0], 1), frames(c, 480));   // animation (the original traps at 0)
    fly_in_then_off(c, g);
}

void move_1e(EnemyContext& c, EnemyGroup& g) {   // in to (params 0, 1), then bursts into 4 flying apart
    g.f_ec[0] = core::rem(add(g.f_ec[0], 1), frames(c, 480));
    auto& p = g.params;
    if (g.f_cc[0] == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[5] = p[2] < d ? add(core::div(mul(int32_t(uint32_t(d) - uint32_t(p[2])), 3000), int32_t(uint32_t(p[3]) - uint32_t(p[2]))), 1000)
                        : 1000;   // size: grows from distance params 2 to params 3 (the original traps when they are equal)
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        if (off(g.x[0], g.y[0])) {
            drop_linked(c, g);
            return;
        }
        g.f_cc[0] = 1;
        p[5] = 1000;
        g.f_08 = g.count;
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            g.x[i] = g.x[0], g.y[i] = g.y[0], g.hp[i] = g.hp[0], g.score_guess[i] = g.score_guess[0];
        }
        int32_t v = p[4], a = mul(v, 2), b = neg(a), h = a >> 1, nh = neg(h);
        const int32_t sx[4] = {b, a, nh, h}, sy[4] = {nh, nh, b, b};   // the four diagonals
        for (size_t i = 0; i < 4; i++) {   // (the original writes all four whatever the size)
            if (i < g.speed_x.size()) g.speed_x[i] = sx[i];
            if (i < g.speed_y.size()) g.speed_y[i] = sy[i];
        }
        return;
    }
    if (g.f_cc[0] != 1) return;
    int32_t left = g.count;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.hp[i] < 1) {
            left--;
            continue;
        }
        g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
        g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
        if (off(g.x[i], g.y[i])) left--;
    }
    if (left == 0) drop_linked(c, g);
}

void move_22(EnemyContext& c, EnemyGroup& g) {   // in to (params 0, 1), then a spinning wheel of the rest
    auto& p = g.params;
    if (g.f_cc[0] == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        p[2] = core::div(mul(add(int32_t(uint32_t(p[1]) - uint32_t(g.y[0])), 0x3200), 1000), 0x3200);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] == p[0] && g.y[0] == p[1]) {
            if (off(g.x[0], g.y[0])) {
                drop_linked(c, g);
                return;
            }
            g.f_cc[0] = 1;
            p[2] = 1000;
        }
    }
    int32_t r30 = mul(c.world->frame_rate(), 30);   // (the original traps at 0)
    if (g.f_14 == 0 || (g.f_14 > 0 && --g.f_14 == 0)) {   // params 3 counts down, then waits 900
        int32_t v = int32_t(uint32_t(p[3]) - uint32_t(core::div(0x1E00, r30)));
        p[3] = v < 0 ? 0 : v;
        if (p[3] == 0) {
            g.f_14 = frames(c, 900);
            p[3] = 0x1000;
        }
    }
    p[4] = int32_t((uint32_t(p[4]) - uint32_t(core::div(0xF0, r30))) & 0xFF);
    uint32_t ang = uint32_t(p[4]) + 0x40;
    for (int32_t k = 1; k < g.count; k++) {
        ang &= 0xFF;
        int32_t r = core::div(mul(p[2], 0x28), 1000);
        g.x[size_t(k)] = add(mul(core::icos(int32_t(ang)), r), g.x[0]);
        g.y[size_t(k)] = add(mul(core::isin(int32_t(ang)), r), g.y[0]);
        ang += uint32_t(core::div(0x100, g.count - 1));
    }
}

// in to (params 0, 1), then sits there. params 2 is a heat level that rises by params 3
// every params 5 seconds (after the start wait +0x14): while above 0 it eats the hp (f_78 is
// the most); below 0 it gives hp back. params 6 = 250..1000 by the hp (its size?)
void move_21(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    if (g.f_cc[0] == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] == p[0] && g.y[0] == p[1]) {
            if (off(g.x[0], g.y[0])) {
                drop_linked(c, g);
                return;
            }
            g.f_cc[0] = 1;
        }
    }
    if (g.f_14 == 0 || (g.f_14 > 0 && --g.f_14 == 0)) {
        if (g.f_0c == 0 || (g.f_0c > 0 && --g.f_0c == 0)) {
            g.f_0c = core::div(mul(mul(c.world->frame_rate(), p[5]), 30), 30);
            p[2] = int32_t(uint32_t(p[2]) - uint32_t(p[3]));
            if (g.hp[0] == g.f_78[0] && p[2] < 0) p[2] = 0;
        }
    }
    int32_t v = p[2];
    if (v > 0) {
        int32_t hi = std::max(p[3], v), eight = int32_t(uint32_t(p[3]) << 3);
        int32_t burn = eight < hi ? eight : hi;
        int32_t rest = int32_t(uint32_t(v) - uint32_t(burn));
        p[2] = rest < 0 ? 0 : rest;
        int32_t n = core::div(mul(g.f_78[0], burn), 0x5000);
        if (n < 1) n = 1;
        int32_t hp = int32_t(uint32_t(g.hp[0]) - uint32_t(n));
        g.hp[0] = hp < 0 ? 0 : hp;
        p[4] = add(p[4], burn);
        if (g.hp[0] == 0) {   // burnt out: the kill rewards
            const PlayerGuess& pl = *c.player;
            add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, 500), 10), 500)));
            if (pl.chain_on_1f4 != 0) chain_kill(c);
            add_burst(c, 1, g.x[0], g.y[0], 8);
            play_se(*c.world, 0x7A);
            g.f_08--;
            revenge_shot(c, g.x[0], g.y[0]);
            if (g.f_08 == 0) {
                if (c.player->mode_04 == 3) release_group_locks(c, g);
                free_enemy_group(c, g);
                return;
            }
        }
    } else if (v < 0) {
        int32_t u = add(p[3], v);
        p[2] = u > 0 ? 0 : u;
        int32_t n = core::div(mul(p[3], g.f_78[0]), 0x5000);
        if (n < 1) n = 1;
        int32_t hp = add(n, g.hp[0]);
        g.hp[0] = hp <= g.f_78[0] ? hp : g.f_78[0];
        p[4] = add(int32_t(uint32_t(p[4]) - uint32_t(p[3])), 0x1000);
    }
    p[6] = add(core::div(mul(g.hp[0], 750), g.f_78[0]), 250);   // (the original traps when f_78 is 0)
}

// a row sliding in one by one to x = params 1, waiting, then (once its attached group is
// done) following the player across; when one is shot the rest scatter sideways and leave.
// params 0 is the state here.
void move_06(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    int32_t& st = p[0];
    int32_t r30 = mul(c.world->frame_rate(), 30);   // (the original traps at 0)
    auto wait_150 = [&] { st = 1, g.f_ec[0] = frames(c, 150); };
    switch (st) {
    case 0: {
        int32_t moving = g.count;
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] == 0) {   // waiting its turn
                int32_t& e = g.f_ec[i];
                if (e == 0 || (e > 0 && --e == 0)) g.f_cc[i] = 1;
            } else if (g.f_cc[i] == 1) {
                g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
                if (reached(g.speed_x[i], g.x[i], p[1])) g.x[i] = p[1], g.f_cc[i] = 2, moving--;
            } else {
                moving--;
            }
        }
        if (moving == 0) wait_150();
        break;
    }
    case 1:
        if (dec_below0(g.f_ec[0])) st = 2;
        break;
    case 2:
        if (g.slots[0] != -1) {   // its attached group still busy?
            const EnemyGroup& a = (*c.attached)[size_t(g.slots[0])];
            if (g.index_guess != a.slots[0] || a.f_cc[0] != 0 || a.f_ec[0] != 0) break;
        }
        st = 3;
        g.f_ec[0] = frames(c, 450);
        break;
    case 3: {
        if (g.count != g.f_08) break;
        if (dec_below0(g.f_ec[0])) {
            wait_150();
            break;
        }
        int32_t px = c.player->x_guess;
        int32_t& x = g.x[0];
        if (x < px) {
            x = add(core::div(0xB400, r30), x);
            if (px <= x) x = px;
        } else if (px < x) {
            x = int32_t(uint32_t(x) - uint32_t(core::div(0xB400, r30)));
            if (x <= px) x = px;
        } else {
            break;
        }
        for (int32_t k = 1; k < g.count; k++) g.x[size_t(k)] = x;
        break;
    }
    case 5: {
        g.f_ec[0] = core::rem(add(g.f_ec[0], 1), frames(c, 120));
        int32_t left = g.f_08;
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.hp[i] <= 0) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            if (off_x(g.x[i])) left--;
        }
        if (left == 0) drop_linked(c, g);
        return;
    }
    default: break;
    }
    if (g.f_08 < g.count) {   // one of them is gone: scatter, alternately left and right
        int32_t sign = 1;
        st = 5;
        g.f_ec[0] = 0;
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.hp[i] <= 0) continue;
            g.speed_x[i] = mul(core::div(0x3C00, r30), sign);
            sign = neg(sign);
        }
    }
}

void move_28(EnemyContext& c, EnemyGroup& g) {   // in to (params 0, 1), then to (params 2, 3) and blows up
    auto& p = g.params;
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (g.f_cc[0] != 0) {
        stop_on(g.speed_x[0], g.x[0], p[2]);
        stop_on(g.speed_y[0], g.y[0], p[3]);
        if (g.x[0] != p[2] || g.y[0] != p[3]) return;
        add_explosion(c, g.x[0], g.y[0]);
        drop_linked(c, g);
        return;
    }
    int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
    p[5] = int32_t(1000u - uint32_t(core::div(mul(d, 500), p[4])));   // size by distance (the original traps on params 4 == 0)
    stop_on(g.speed_x[0], g.x[0], p[0]);
    stop_on(g.speed_y[0], g.y[0], p[1]);
    if (g.x[0] != p[0] || g.y[0] != p[1]) return;
    if (off(g.x[0], g.y[0])) {
        drop_linked(c, g);
        return;
    }
    g.f_cc[0] = 1;
    p[5] = 1000;
    aim_at(p[2], p[3], g.x[0], g.y[0], p[6], g.speed_x[0], g.speed_y[0]);
}

void move_18(EnemyContext& c, EnemyGroup& g) {   // a carrier: in, launches the rest, which come back
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    switch (st) {
    case 0:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        if (off(g.x[0], g.y[0])) break;
        st = 1;
        g.hp[0] = g.f_78[0];
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            g.f_cc[i] = 0, g.x[i] = g.x[0], g.y[i] = g.y[0];
        }
        return;
    case 1: {   // the others fly out; done when all have left the screen sideways
        bool all = true;
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (g.x[i] < 1 || g.x[i] > 0x1AAFF) g.f_cc[i] = 1;
            else all = false;
        }
        if (all) st = 2;
        return;
    }
    case 2: {   // drifting with the screen until all are off
        bool all = true;
        const PlayerGuess& pl = *c.player;
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            g.x[i] = add(pl.drift_x_guess, g.x[i]);
            g.y[i] = add(pl.drift_y_guess, g.y[i]);
            all = all && off(g.x[i], g.y[i]);
        }
        if (!all) return;
        break;
    }
    case 3: {   // the others fly back in; when all are home, it goes off
        bool all = true;
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (reached(g.speed_x[i], g.x[i], g.x[0]) || reached(g.speed_y[i], g.y[i], g.y[0])) {
                g.x[i] = g.x[0], g.y[i] = g.y[0], g.f_cc[i] = 1;
            } else {
                all = false;
            }
        }
        if (!all) return;
        add_ring(c, 1, g.x[0], g.y[0]);
        play_se(*c.world, 0x7B);
        break;
    }
    default: return;
    }
    drop_group(c, g);
}

namespace {
int32_t clamp_sym(int32_t v, int32_t m) { return v >= m ? m : v <= -m ? -m : v; }
}  // namespace

// swoops about (position params 0, 1; speed 5, 6; pull 7, 8: towards the player across, between
// two heights), then stops, waits 240 and shoots off at the player (speed params 4)
void move_0f(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    if (st == 0) {
        int32_t& e = g.f_ec[0];
        if (e < 1 || --e != 0) {
            p[0] = add(step(c, p[5]), p[0]);
            p[1] = add(step(c, p[6]), p[1]);
            p[2] = p[0];
            p[7] = add(p[7], p[0] < c.player->x_guess ? 0x100 : -0x100);
            if (p[1] <= 0x3C00) p[8] = 0x100;
            else if (p[1] >= 0xAA00) p[8] = -0x100;
            p[5] = add(p[5], p[7] > 0 ? 0x100 : -0x100);
            p[6] = add(p[8], p[6]);
            p[5] = clamp_sym(p[5], 0x200);
            p[6] = clamp_sym(p[6], 0x500);
            p[7] = clamp_sym(p[7], 0x1400);
            p[8] = clamp_sym(p[8], 0x800);
            return;
        }
        st = 1;
        e = frames(c, 240);
        g.hp[0] = g.f_78[0];
        g.x[0] = p[0];
        g.y[0] = p[1];
        return;
    }
    if (st == 1) {
        int32_t& e = g.f_ec[0];
        if (e < 1 || --e != 0) return;
        st = 2;
        aim_at(c.player->x_guess, c.player->y_guess, g.x[0], g.y[0], p[4], g.speed_x[0], g.speed_y[0]);
        return;
    }
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (off(g.x[0], g.y[0])) drop_group(c, g);
}

// in to (params 0, 1); along a curve to (params 2, 3) bending towards (4, 5) over params 11
// seconds; then to (6, 7) at speed params 9, where it blows up. params 10 = its size
void move_20(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    auto len = [&] { return core::div(mul(mul(c.world->frame_rate(), p[11]), 30), 30); };
    if (st == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[10] = add(core::div(mul(d, 2000), p[8]), 1000);   // (the original traps on params 8 == 0)
        if (reached(g.speed_x[0], g.x[0], p[0])) g.x[0] = p[0];
        if (reached(g.speed_y[0], g.y[0], p[1])) g.y[0] = p[1];
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        if (off(g.x[0], g.y[0])) {
            drop_linked(c, g);
            return;
        }
        st = 1;
        p[10] = 1000;
        g.f_ec[0] = len();
        return;
    }
    if (st == 1) {
        int32_t& e = g.f_ec[0];
        e = int32_t(uint32_t(e) - 1);
        int32_t t = core::div(int32_t(uint32_t(int32_t(uint32_t(len()) - uint32_t(e))) << 8), len());   // 0..256 along
        int32_t nx = core::curve(p[0], p[2], p[4], t), ny = core::curve(p[1], p[3], p[5], t);
        g.speed_x[0] = int32_t(uint32_t(nx) - uint32_t(g.x[0]));
        g.speed_y[0] = int32_t(uint32_t(ny) - uint32_t(g.y[0]));
        g.x[0] = nx;
        g.y[0] = ny;
        if (e != 0) return;
        st = 2;
        g.x[0] = p[2];
        g.y[0] = p[3];
        aim_at(p[6], p[7], g.x[0], g.y[0], p[9], g.speed_x[0], g.speed_y[0]);
        return;
    }
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    stop_on(g.speed_x[0], g.x[0], p[6]);
    stop_on(g.speed_y[0], g.y[0], p[7]);
    if (g.x[0] != p[6] || g.y[0] != p[7]) return;
    add_explosion(c, g.x[0], g.y[0]);
    drop_linked(c, g);
}

namespace {
void boss_gone(EnemyContext& c, EnemyGroup& g);
// a boss's death throes, run each frame with "left" (a params entry) counting down: sparks
// light up one by one while it is above 0, a big explosion at -240 frames, gone at -300
// (and the stage is cleared if no other boss, +0x11C, is left)
template <size_t N>
void boss_dying(EnemyContext& c, EnemyGroup& g, int32_t& left, int32_t slot, std::array<int32_t, 5 * N>& state,
                const std::array<int32_t, 5>& owner, int32_t se_big, void (*spark)(EnemyContext&, EnemyGroup&, size_t, int32_t)) {
    left = int32_t(uint32_t(left) - 1);
    int32_t u = slot >= 0 && slot < 5 && owner[size_t(slot)] == g.index_guess ? slot : -1;   // (the original reads past 0-4)
    if (u != -1)
        for (size_t j = 0; j < N; j++) {   // the lit sparks count round 1..7, then go out
            int32_t& v = state[size_t(u) * N + j];
            if (v < 0) continue;
            v = core::rem(add(v, 1), 8);
            if (v == 0) v = -1;
        }
    int32_t rate = c.world->frame_rate();
    if (left > 0) {
        if ((frames(c, 30) & left) == 0 || u == -1) return;
        int32_t k = core::div(mul(left, 30), mul(rate, 30)) >> 1;   // (the original traps when rate * 30 is 0)
        size_t i = size_t(u) * N + size_t(k);
        if (i < state.size()) state[i] = 0;   // (the original runs on past its own sparks)
        spark(c, g, i, k);
        return;
    }
    if (left == core::div(mul(rate, -240), 30)) {
        if (u != -1 && state[size_t(u) * N + N - 1] == -1) {
            add_big_explosion(c, 2, g.x[0], g.y[0]);
            play_se(*c.world, se_big);
        }
        return;
    }
    if (left != core::div(mul(rate, -300), 30)) return;
    boss_gone(c, g);
}

void boss_gone(EnemyContext& c, EnemyGroup& g) {   // the stage is cleared if no other boss (+0x11C) is left
    if (g.f_11c != 0) {
        bool other = false;
        for (int32_t i = 0; i < kGroupCount; i++) {
            const EnemyGroup& o = (*c.groups)[size_t(i)];
            if (i != g.index_guess && o.type != -1 && o.f_11c != 0) {
                other = true;
                break;
            }
        }
        if (!other) stage_clear(c, g.y[0]);
    }
    drop_group(c, g);
}

void spark8(EnemyContext& c, EnemyGroup& g, size_t i, int32_t k) {   // round the boss, radius 42
    ExplosionsGuess& e = *c.explosions;
    int32_t a = int32_t(uint32_t(k + 6) << 5);
    int32_t px = add(mul(core::icos(a), 42), g.x[0]) >> 8;
    int32_t py = add(mul(core::isin(a), 42), g.y[0]);
    if (i < e.spark8_x.size()) e.spark8_x[i] = px, e.spark8_y[i] = py >> 8;
    play_se_at(*c.world, 0x7A, px >> 8, py >> 16, 0);
}

void spark16(EnemyContext& c, EnemyGroup& g, size_t i, int32_t) {   // anywhere on the boss: 41 x 145 pixels
    ExplosionsGuess& e = *c.explosions;
    int32_t px = add(rand_below(*c.world, 0x29), (g.x[0] >> 8) - 0x14);
    int32_t py = add(rand_below(*c.world, 0x91), (g.y[0] >> 8) - 0x48);
    if (i < e.spark16_x.size()) e.spark16_x[i] = px, e.spark16_y[i] = py;
    play_se_at(*c.world, 0x7A, px >> 8, py >> 8, 0);
}
}  // namespace

// a boss: in to (params 0, 1) growing (params 2: size, by distance over params 3), then
// bobbing within 0x500 of its height and following the player across (kept in the middle
// unless networked). State 2 (set when it is beaten) = dying: params 4 counts, slot params 5
void move_33(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    if (st == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[2] = int32_t(1000u - uint32_t(core::div(mul(d, 500), p[3])));   // (the original traps on params 3 == 0)
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] == p[0] && g.y[0] == p[1]) {
            st = 1;
            p[2] = 1000;
            g.speed_y[0] = rand_below(*c.world, 2) != 0 ? -0x40 : 0x40;
        }
        return;
    }
    if (st == 1) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (c.game_mode_guess != 16) g.x[0] = std::clamp(g.x[0], 0x7B00, 0x13000);
        int32_t lo = int32_t(uint32_t(p[1]) - 0x500), hi = add(p[1], 0x500);
        if (g.y[0] < lo) g.y[0] = lo, g.speed_y[0] = 0x40;
        else if (g.y[0] > hi) g.y[0] = hi, g.speed_y[0] = -0x40;
        int32_t px = c.player->x_guess, x = g.x[0];
        if (((uint32_t(px) ^ uint32_t(x)) & 0xFFFFFF00u) == 0) g.speed_x[0] = 0;
        else g.speed_x[0] = px < x ? -0x80 : 0x80;
        return;
    }
    if (st == 2) boss_dying<8>(c, g, p[4], p[5], c.explosions->spark8_state, c.explosions->spark8_owner, 0x7D, spark8);
}

// a boss on the ground (params 0, 1), with an attached group (its turret?) riding on it.
// State 2 creeps after the player across, state 3 follows (stopping while the turret is
// busy), state 4 (beaten) sinks while dying: params 2 counts, slot params 3
void move_34(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    auto turret = [&]() -> EnemyGroup* {   // (the original reads before the array for -1)
        return g.slots[0] >= 0 && g.slots[0] < kAttachedCount ? &(*c.attached)[size_t(g.slots[0])] : nullptr;
    };
    switch (st) {
    case 1:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] == p[0] && g.y[0] == p[1]) st = 2;
        return;
    case 2: {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        int32_t x = g.x[0], px = c.player->x_guess, sp = g.speed_x[0];
        bool stop = false;
        if (x < 0x1400) g.x[0] = 0x1400, stop = true;
        else if (x > 0x19700) g.x[0] = 0x19700, stop = true;
        else if (((uint32_t(px) ^ uint32_t(x)) & 0xFFFFFF00u) == 0) stop = true;
        else if ((sp > 0 && x > px) || (sp < 0 && px > x)) stop = true;   // past the player
        if (!stop) {
            g.speed_x[0] = px < x ? -0x100 : 0x100;
            return;
        }
        g.speed_x[0] = 0;
        if (EnemyGroup* t = turret(); t && t->f_cc[0] == 0) t->f_14 = 0;
        return;
    }
    case 3: {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.x[0] = std::clamp(g.x[0], 0x1400, 0x19700);
        int32_t px = c.player->x_guess, x = g.x[0];
        if (((uint32_t(px) ^ uint32_t(x)) & 0xFFFFFF00u) == 0) g.speed_x[0] = 0;
        else g.speed_x[0] = px < x ? -0x100 : 0x100;
        if (EnemyGroup* t = turret()) {
            if (t->f_cc[0] == 2 || t->f_cc[0] == 1) g.speed_x[0] = 0;
            t->x[0] = g.x[0];
        }
        return;
    }
    case 4:
        g.y[0] = add(core::div(0x1E00, mul(c.world->frame_rate(), 30)), g.y[0]);
        boss_dying<16>(c, g, p[2], p[3], c.explosions->spark16_state, c.explosions->spark16_owner, 0x7C, spark16);
        return;
    default: return;
    }
}

// a wide boss in three parts (x 0x4A00 either side): in to (params 0, 1), then wandering
// slowly after the player within its limits. State 2 (beaten): params 2 shrinks by 10 a frame
// to 500 (a big explosion at 510, gone at 500) while sparks (slot params 4) rise off it
void move_38(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    auto set_x = [&](int32_t x) {   // (the original writes parts 1 and 2 whatever the size)
        g.x[0] = x;
        if (g.x.size() > 2) g.x[1] = int32_t(uint32_t(x) - 0x4A00), g.x[2] = add(x, 0x4A00);
    };
    auto set_y = [&](int32_t y) {
        g.y[0] = y;
        if (g.y.size() > 2) g.y[1] = g.y[2] = y;
    };
    auto move_all = [&] {
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            g.x[i] = add(step(c, g.speed_x[0]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[0]), g.y[i]);
        }
    };
    if (st == 0) {
        move_all();
        if (reached(g.speed_x[0], g.x[0], p[0])) set_x(p[0]), g.speed_x[0] = 0;
        if (reached(g.speed_y[0], g.y[0], p[1])) set_y(p[1]), g.speed_y[0] = 0;
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        st = 1;
        g.speed_x[0] = rand_below(*c.world, 2) != 0 ? -0x20 : 0x20;
        g.speed_y[0] = rand_below(*c.world, 2) != 0 ? -0x20 : 0x20;
        return;
    }
    if (st == 1) {
        move_all();
        if (g.x[0] < 0x7500) set_x(0x7500);
        else if (g.x[0] > 0x13700) set_x(0x13700);
        int32_t px = c.player->x_guess, x = g.x[0];
        if (((uint32_t(px) ^ uint32_t(x)) & 0xFFFFFF00u) == 0) g.speed_x[0] = 0;
        else if (px < x) g.speed_x[0] = -0x20;
        else if (x < px) g.speed_x[0] = 0x20;
        int32_t lo = int32_t(uint32_t(p[1]) - 0x500), hi = add(p[1], 0x500);
        if (g.y[0] < lo) set_y(lo), g.speed_y[0] = 0x20;
        else if (g.y[0] > hi) set_y(hi), g.speed_y[0] = -0x20;
        return;
    }
    if (st != 2) return;
    ExplosionsGuess& e = *c.explosions;
    int32_t slot = p[4];
    int32_t u = slot >= 0 && slot < 5 && e.spark10_owner[size_t(slot)] == g.index_guess ? slot : -1;   // (the original reads past 0-4)
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    int32_t sz = int32_t(uint32_t(p[2]) - 10);
    p[2] = sz < 501 ? 500 : sz;
    if (p[2] == 510) {
        if (u != -1)
            for (size_t j = 0; j < 10; j++) e.spark10_state[size_t(u) * 10 + j] = -1;
        add_big_explosion(c, 2, g.x[0], g.y[0]);
        play_se(*c.world, 0x7D);
        return;
    }
    if (p[2] == 500) {
        boss_gone(c, g);
        return;
    }
    p[3] ^= 1;
    if (u == -1) return;
    for (size_t j = 0; j < 10; j++) {   // lit sparks count round 1..7 rising, then go out
        size_t i = size_t(u) * 10 + j;
        int32_t& v = e.spark10_state[i];
        if (v < 0) continue;
        v = core::rem(add(v, 1), 8);
        if (v == 0) v = -1;
        else e.spark10_y[i] = add(e.spark10_y[i], 0x10);
    }
    if (p[3] != 0) return;
    for (size_t j = 0; j < 10; j++) {   // every other frame a new one, anywhere on it
        size_t i = size_t(u) * 10 + j;
        if (e.spark10_state[i] != -1) continue;
        e.spark10_state[i] = 0;
        int32_t px = add(rand_below(*c.world, 0x56B), (g.x[0] >> 8) - 0x2B5);
        int32_t py = add(rand_below(*c.world, 0x91), (g.y[0] >> 8) - 0x48);
        e.spark10_x[i] = px;
        e.spark10_y[i] = py;
        play_se_at(*c.world, 0x7A, px >> 8, py >> 8, 0);
        return;
    }
}

// slides across to x = params 0; then every params 1 (600 frames) launches one enemy into its
// linked main group (slots[0], type 0x2D movers) from one of 8 places round the edge, aimed near
// itself, while fewer than 30 are alive. params 2/3 = timers (3 starts at -360)
void move_0d(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    if (g.x[0] != p[0]) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (!reached(g.speed_x[0], g.x[0], p[0])) return;
        g.x[0] = p[0];
        p[1] = 0;
        p[2] = 0;
        p[3] = core::div(mul(c.world->frame_rate(), -360), 30);
        return;
    }
    if (p[1] < 1) {
        p[2] = add(p[2], 1);
        p[3] = add(p[3], 1);
        if (p[3] <= frames(c, 750)) return;
        p[1] = frames(c, 600);
        p[2] = 0;
        p[3] = core::div(mul(c.world->frame_rate(), -360), 30);
        return;
    }
    p[1] = int32_t(uint32_t(p[1]) - 1);
    if (p[1] != 0) return;
    p[2] = 0;
    p[3] = core::div(mul(c.world->frame_rate(), -360), 30);
    int32_t alive = 0;
    for (const EnemyGroup& o : *c.groups)
        if (o.type == 0x2D)
            for (int32_t k = 0; k < o.count; k++)
                if (o.hp[size_t(k)] > 0) alive++;
    if (alive > 29) return;
    if (g.slots[0] < 0 || g.slots[0] >= kGroupCount) return;   // (the original reads outside the array)
    EnemyGroup& m = (*c.groups)[size_t(g.slots[0])];
    if (m.count < 1) return;
    int32_t k = 0;
    while (m.hp[size_t(k)] != 0)
        if (++k >= m.count) return;
    size_t i = size_t(k);
    m.f_cc[i] = 1;
    int32_t X = g.x[0] >> 8, Y = g.y[0] >> 8;
    m.state[i] = rand_below(*c.world, 6);
    m.hp[i] = m.state[i] < 0 || m.state[i] > 2 ? 3 : 1;
    m.f_08 = std::min(add(m.f_08, 1), m.count);
    m.score_guess[i] = m.state[i] < 3 ? 30 : 60;
    // where from (the edges, in 1/256 pixels) and where to (near the launcher, pixels)
    auto r = [&](int32_t n) { return rand_below(*c.world, n); };
    int32_t dx = 0, dy = 0;
    switch (r(8)) {
    case 0: m.x[i] = -0x1000, m.y[i] = int32_t(uint32_t(r(0x51) + 0x78) << 8), dx = -0x28, dy = 0x14; break;
    case 1: m.x[i] = -0x1000, m.y[i] = int32_t(uint32_t(r(0x79)) << 8), dx = -0x3C, dy = 0; break;
    case 2: m.x[i] = -0x1000, m.y[i] = -0x1000, dx = -0x3C, dy = -0x28; break;
    case 3: m.x[i] = int32_t(uint32_t(r(0xD6)) << 8), m.y[i] = -0x1000, dx = -0x28, dy = -0x3C; break;
    case 4: m.x[i] = int32_t(uint32_t(r(0xD7) + 0xD5) << 8), m.y[i] = -0x1000, dx = 0, dy = -0x3C; break;
    case 5: m.x[i] = 0x1BB00, m.y[i] = -0x1000, dx = 0x14, dy = -0x28; break;
    case 6: m.x[i] = 0x1BB00, m.y[i] = int32_t(uint32_t(r(0x79)) << 8), dx = 0x14, dy = 0; break;
    default: m.x[i] = 0x1BB00, m.y[i] = int32_t(uint32_t(r(0x51) + 0x78) << 8), dx = 0, dy = 0x14; break;
    }
    auto& mp = m.params;   // (the original uses params k and k + 5 whatever the size)
    int32_t tx = int32_t(uint32_t(add(add(r(0x29), X), dx)) << 8);
    int32_t ty = int32_t(uint32_t(add(add(r(0x29), Y), dy)) << 8);
    tx = std::clamp(tx, 0xA00, 0x1A100);
    ty = std::clamp(ty, 0xA00, 0xC800);
    if (i < mp.size()) mp[i] = tx;
    if (i + 5 < mp.size()) mp[i + 5] = ty;
    aim_at(tx, ty, m.x[i], m.y[i], 0x500, m.speed_x[i], m.speed_y[i]);
}

// in to (params 2, 3), easing (state[0] 1: slowing across by params 7 to 0x100 while speeding
// up down by params 6; otherwise the other way round); then weaves: across at params 4 for 300
// frames at a time (turning back off the sides), bobbing up and down. params 8 = a 120-frame clock
void move_0e(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    p[8] = core::rem(add(p[8], 1), frames(c, 120));   // (the original traps at 0)
    if (g.f_cc[0] != 0) {
        int32_t& e = g.f_ec[0];
        if (e == 0 || (e > 0 && --e == 0)) {
            e = frames(c, 300);
            int32_t x = g.x[0];
            bool right = x < 0x19700 && (x <= 0x1400 || rand_below(*c.world, 2) == 0);
            g.speed_x[0] = right ? p[4] : neg(p[4]);
        } else {
            g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
            g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
            g.speed_y[0] = neg(g.speed_y[0]);
        }
        return;
    }
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    int32_t& sx = g.speed_x[0];
    int32_t& sy = g.speed_y[0];
    auto slow = [&](int32_t& s) {   // towards +-0x100 by params 7
        if (s > 0) {
            int32_t v = int32_t(uint32_t(s) - uint32_t(step(c, p[7])));
            s = v < 0x101 ? 0x100 : v;
        } else if (s < 0) {
            int32_t v = add(step(c, p[7]), s);
            s = v < -0x100 ? v : -0x100;
        }
    };
    auto fast = [&](int32_t& s) {   // away from 0 by params 6
        if (s > 0) s = add(step(c, p[6]), s);
        else if (s < 0) s = int32_t(uint32_t(s) - uint32_t(step(c, p[6])));
    };
    auto land = [&](bool fwd, int32_t& s, int32_t& pos, int32_t target) {   // stop on the target (by the old direction)
        if ((fwd && !(pos < target)) || (!fwd && !(target < pos))) pos = target, s = 0;
    };
    auto ease = [&](int32_t& s, int32_t& pos, int32_t target, bool slowing) {
        if (s == 0) return;
        bool fwd = s > 0;
        if (slowing) slow(s);
        else fast(s);
        land(fwd, s, pos, target);
    };
    if (g.state[0] == 0) {
        if (reached(sx, g.x[0], p[2])) g.x[0] = p[2];
        if (reached(sy, g.y[0], p[3])) g.y[0] = p[3];
    } else if (g.state[0] == 1) {
        ease(sx, g.x[0], p[2], true);
        ease(sy, g.y[0], p[3], false);
    } else {
        ease(sx, g.x[0], p[2], false);
        ease(sy, g.y[0], p[3], true);
    }
    if (g.x[0] != p[2] || g.y[0] != p[3]) return;
    if (off(g.x[0], g.y[0])) {
        drop_linked(c, g);
        return;
    }
    g.f_cc[0] = 1;
    g.f_ec[0] = 0;
    g.speed_y[0] = rand_below(*c.world, 2) != 0 ? neg(p[4]) : p[4];
}

// in to (params 0, 1) growing (params 7: size by distance over params 6), to (2, 3), then to
// (4, 5) at speed params 8 where it blows up
void move_29(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
    g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    if (st == 0) {
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[7] = add(core::div(mul(d, 2000), p[6]), 1000);   // (the original traps on params 6 == 0)
    }
    int32_t tx = st == 0 ? p[0] : st == 1 ? p[2] : p[4], ty = st == 0 ? p[1] : st == 1 ? p[3] : p[5];
    stop_on(g.speed_x[0], g.x[0], tx);
    stop_on(g.speed_y[0], g.y[0], ty);
    if (g.x[0] != tx || g.y[0] != ty) return;
    if (st != 0 && st != 1) {
        add_explosion(c, g.x[0], g.y[0]);
        drop_linked(c, g);
        return;
    }
    if (off(g.x[0], g.y[0])) {
        drop_linked(c, g);
        return;
    }
    if (st == 0) {
        st = 1;
        p[7] = 1000;
        aim_at(p[2], p[3], g.x[0], g.y[0], p[8], g.speed_x[0], g.speed_y[0]);
    } else {
        st = 2;
        aim_at(p[4], p[5], g.x[0], g.y[0], p[8], g.speed_x[0], g.speed_y[0]);
    }
}

namespace {
// boss 0x32 launches its minions into its linked main group (slots[0]): the first free one
// (hp 0) gets full hp, a random kind 0-2 (score 10/20/30) and drops out below it
void launch_minion(EnemyContext& c, EnemyGroup& g) {
    g.f_14 = int32_t(uint32_t(g.f_14) - 1);
    if (g.f_14 != 0) return;
    g.f_14 = g.f_10;
    if (g.slots[0] < 0 || g.slots[0] >= kGroupCount) return;   // (the original reads outside the array)
    EnemyGroup& m = (*c.groups)[size_t(g.slots[0])];
    if (m.count < 1) return;
    int32_t k = 0;
    while (m.hp[size_t(k)] != 0)
        if (++k >= m.count) return;
    size_t i = size_t(k);
    m.f_cc[i] = 1;
    m.hp[i] = m.f_78[i];
    m.state[i] = rand_below(*c.world, 3);
    m.x[i] = g.x[0];
    m.y[i] = add(g.y[0], 0x1000);
    m.speed_x[i] = rand_below(*c.world, 0x781) - 0x3C0;
    m.speed_y[i] = 0x300;
    m.f_ec[i] = 0;
    m.score_guess[i] = m.state[i] == 0 ? 10 : m.state[i] == 1 ? 20 : 30;
    m.f_08 = std::min(add(m.f_08, 1), m.count);
}
void unlink_minions(EnemyContext& c, EnemyGroup& g) {   // its minion group's +0x0C = -1
    if (g.slots[0] >= 0 && g.slots[0] < kGroupCount) (*c.groups)[size_t(g.slots[0])].f_0c = -1;
}
}  // namespace

// a boss: in to (params 0, 1) growing (params 2 by distance over 3), down to y = params 6 at
// speed 7, then bobbing there and following the player, launching minions every +0x10 frames.
// State 3 (beaten): params 2 shrinks to 500 while sparks (slot params 5) flash on it
void move_32(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    switch (st) {
    case 0: {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[2] = int32_t(1000u - uint32_t(core::div(mul(d, 500), p[3])));   // (the original traps on params 3 == 0)
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] == p[0] && g.y[0] == p[1]) {
            st = 1;
            p[2] = 1000;
            g.speed_y[0] = p[6] <= g.y[0] ? neg(p[7]) : p[7];
        }
        return;
    }
    case 1:
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_y[0], g.y[0], p[6]);
        if (g.y[0] == p[6]) {
            st = 2;
            g.speed_y[0] = rand_below(*c.world, 2) != 0 ? -0x40 : 0x40;
            if (off_y(g.y[0])) {
                unlink_minions(c, g);
                drop_group(c, g);
                return;
            }
        }
        launch_minion(c, g);
        return;
    case 2: {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        g.x[0] = std::clamp(g.x[0], 0x6900, 0x14200);
        int32_t lo = int32_t(uint32_t(p[6]) - 0x500), hi = add(p[6], 0x500);
        if (g.y[0] < lo) g.y[0] = lo, g.speed_y[0] = 0x40;
        else if (g.y[0] > hi) g.y[0] = hi, g.speed_y[0] = -0x40;
        int32_t px = c.player->x_guess, x = g.x[0];
        if (((uint32_t(px) ^ uint32_t(x)) & 0xFFFFFF00u) == 0) g.speed_x[0] = 0;
        else g.speed_x[0] = px < x ? -0x80 : 0x80;
        launch_minion(c, g);
        return;
    }
    case 3: {
        ExplosionsGuess& e = *c.explosions;
        int32_t slot = p[5];
        int32_t u = slot >= 0 && slot < 5 && e.spark10b_owner[size_t(slot)] == g.index_guess ? slot : -1;   // (the original reads past 0-4)
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t sz = int32_t(uint32_t(p[2]) - 10);
        p[2] = sz < 501 ? 500 : sz;
        if (p[2] == 510) {
            if (u != -1)
                for (size_t j = 0; j < 10; j++) e.spark10b_state[size_t(u) * 10 + j] = -1;
            add_big_explosion(c, 2, g.x[0], g.y[0]);
            play_se(*c.world, 0x7D);
            return;
        }
        if (p[2] == 500) {
            unlink_minions(c, g);
            boss_gone(c, g);
            return;
        }
        p[4] ^= 1;
        if (u == -1) return;
        for (size_t j = 0; j < 10; j++) {
            int32_t& v = e.spark10b_state[size_t(u) * 10 + j];
            if (v < 0) continue;
            v = core::rem(add(v, 1), 8);
            if (v == 0) v = -1;
        }
        if (p[4] != 0) return;
        for (size_t j = 0; j < 10; j++) {
            size_t i = size_t(u) * 10 + j;
            if (e.spark10b_state[i] != -1) continue;
            e.spark10b_state[i] = 0;
            e.spark10b_x[i] = add(rand_below(*c.world, 0x277), (g.x[0] >> 8) - 0x13B);
            e.spark10b_y[i] = add(rand_below(*c.world, 199), (g.y[0] >> 8) - 99);
            play_se(*c.world, 0x7A);
            return;
        }
        return;
    }
    default: return;
    }
}


static void spark16b(EnemyContext& c, EnemyGroup& g, size_t i, int32_t) {   // anywhere on the boss: 193 x 49 pixels
    ExplosionsGuess& e = *c.explosions;
    int32_t px = add(rand_below(*c.world, 0xC1), (g.x[0] >> 8) - 0x60);
    int32_t py = add(rand_below(*c.world, 0x31), (g.y[0] >> 8) - 0x18);
    if (i < e.spark16b_x.size()) e.spark16b_x[i] = px, e.spark16b_y[i] = py;
    play_se_at(*c.world, 0x7A, px >> 8, py >> 8, 0);
}

// a boss: in to (params 0, 1), then sweeping side to side (0x2600-0x18500) for a random
// 1500-3000 frames (+0xEC), then waits. State 3 (beaten): sinks while it bursts (params 2, slot 3)
void move_35(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    switch (st) {
    case 0: {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        st = 1;
        g.speed_x[0] = rand_below(*c.world, 2) != 0 ? -0x500 : 0x500;
        int32_t hi = frames(c, 3000), lo = frames(c, 1500);
        g.f_ec[0] = add(rand_below(*c.world, add(int32_t(uint32_t(hi) - uint32_t(lo)), 1)), lo);
        return;
    }
    case 1:
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (g.x[0] < 0x2600) g.x[0] = 0x2600, g.speed_x[0] = neg(g.speed_x[0]);
        else if (g.x[0] > 0x18500) g.x[0] = 0x18500, g.speed_x[0] = neg(g.speed_x[0]);
        g.f_ec[0] = int32_t(uint32_t(g.f_ec[0]) - 1);
        if (g.f_ec[0] == 0) st = 2;
        return;
    case 3:
        g.y[0] = add(core::div(0x1E00, mul(c.world->frame_rate(), 30)), g.y[0]);   // (the original traps at rate 0)
        boss_dying<16>(c, g, p[2], p[3], c.explosions->spark16b_state, c.explosions->spark16b_owner, 0x7C, spark16b);
        return;
    default: return;
    }
}

// a boss with six satellites (parts 1-6): in to (params 0, 1) growing (params 2 by distance over
// 3); the satellites spread out to radius +0x0C (up to 0x64 pixels) round it, light up one by one
// (+0xEC timers), then it bounces round the screen with them circling. State 4 (beaten): params 2
// shrinks to 0xB4 while sparks (slot params 5) drift down off it
void move_36(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    auto put = [&](size_t i, int32_t a, int32_t r) {   // (the original writes parts past its own)
        if (i >= g.x.size()) return;
        g.x[i] = add(mul(core::icos(a), r), g.x[0]);
        g.y[i] = add(mul(core::isin(a), r), g.y[0]);
    };
    auto signed_speed = [&] {
        bool plus = rand_below(*c.world, 2) != 0;
        int32_t v = add(rand_below(*c.world, 0x61), 0x60);
        return plus ? v : neg(v);
    };
    switch (st) {
    case 0: {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t d = int32_t(core::distance(g.x[0], g.y[0], p[0], p[1]));
        p[2] = add(core::div(mul(d, 3000), p[3]), 0x168);   // (the original traps on params 3 == 0)
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        st = 1;
        p[2] = 0x168;
        for (int32_t k = 1; k < g.count; k++) g.x[size_t(k)] = g.x[0], g.y[size_t(k)] = g.y[0];
        return;
    }
    case 1: {
        int32_t r = add(core::div(0x12C00, mul(c.world->frame_rate(), 30)), g.f_0c);   // (the original traps at rate 0)
        g.f_0c = r < 0x6400 ? r : 0x6400;
        if (g.f_0c == 0x6400) {
            st = 2;
            if (g.f_ec.size() > 3) g.f_ec[3] = 1;
        }
        for (int32_t k = 1; k < g.count; k++)
            put(size_t(k), (((k - 1) * 256) / 6 + g.f_ec[0]) & 0xFF, g.f_0c >> 8);
        return;
    }
    case 2: {
        int32_t full = frames(c, 900);
        for (int32_t k = 1; k < g.count; k++) {
            int32_t& v = g.f_ec[size_t(k)];
            if (v <= 0) continue;
            v = add(v, 1) < full ? add(v, 1) : full;
            if (k == 2) {
                if (v == full) {
                    st = 3;
                    g.speed_x[0] = signed_speed();
                    g.speed_y[0] = signed_speed();
                }
            } else if (v == frames(c, 300)) {
                size_t n = size_t(k % 6 + 1);
                if (n < g.f_ec.size()) g.f_ec[n] = 1;   // the next one lights up
            }
        }
        return;
    }
    case 3: {
        g.f_ec[0] = core::rem(add(g.f_ec[0], 1), frames(c, 0x1E00));   // (the original traps at 0)
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (g.x[0] < 0x3C01) {
            g.x[0] = 0x3C00;
            g.speed_x[0] = add(rand_below(*c.world, 0x61), 0x60);
            g.speed_y[0] = signed_speed();
        } else if (g.x[0] > 0x16EFF) {
            g.x[0] = 0x16F00;
            g.speed_x[0] = int32_t(uint32_t(-0x60) - uint32_t(rand_below(*c.world, 0x61)));
            g.speed_y[0] = signed_speed();
        }
        if (g.y[0] < 0x3C01) {
            g.y[0] = 0x3C00;
            g.speed_x[0] = signed_speed();
            g.speed_y[0] = add(rand_below(*c.world, 0x61), 0x60);
        } else if (g.y[0] >= 0xB400) {
            g.y[0] = 0xB400;
            g.speed_x[0] = signed_speed();
            g.speed_y[0] = int32_t(uint32_t(-0x60) - uint32_t(rand_below(*c.world, 0x61)));
        }
        int32_t t = step(c, g.f_ec[0]);
        for (int32_t k = 0; k < 6; k++) put(size_t(k + 1), (t + (k * 256) / 6) & 0xFF, 100);
        return;
    }
    case 4: {
        ExplosionsGuess& e = *c.explosions;
        int32_t slot = p[5];
        int32_t u = slot >= 0 && slot < 5 && e.spark10c_owner[size_t(slot)] == g.index_guess ? slot : -1;   // (the original reads past 0-4)
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        int32_t sz = int32_t(uint32_t(p[2]) - 5);
        p[2] = sz < 0xB5 ? 0xB4 : sz;
        if (p[2] == 0xB9) {
            if (u != -1)
                for (size_t j = 0; j < 10; j++) e.spark10c_state[size_t(u) * 10 + j] = -1;
            add_big_explosion(c, 2, g.x[0], g.y[0]);
            play_se(*c.world, 0x7D);
            return;
        }
        if (p[2] == 0xB4) {
            boss_gone(c, g);
            return;
        }
        p[4] ^= 1;
        if (u == -1) return;
        for (size_t j = 0; j < 10; j++) {
            size_t i = size_t(u) * 10 + j;
            int32_t& v = e.spark10c_state[i];
            if (v < 0) continue;
            v = core::rem(add(v, 1), 8);
            if (v == 0) v = -1;
            else e.spark10c_y[i] = add(e.spark10c_y[i], 0x10);
        }
        if (p[4] != 0) return;
        for (size_t j = 0; j < 10; j++) {
            size_t i = size_t(u) * 10 + j;
            if (e.spark10c_state[i] != -1) continue;
            e.spark10c_state[i] = 0;
            int32_t px = add(rand_below(*c.world, 0xB5), (g.x[0] >> 8) - 0x5A);
            int32_t py = add(rand_below(*c.world, 0xB5), (g.y[0] >> 8) - 0x5A);
            e.spark10c_x[i] = px;
            e.spark10c_y[i] = py;
            play_se_at(*c.world, 0x7A, px >> 8, py >> 8, 0);
            return;
        }
        return;
    }
    default: return;
    }
}


// a snake of 11 parts: in to (params 0, 1), grows (params 2 up to 3), then the head (part 10)
// runs along a grid, turning at random every 0x2800 or at the walls (never straight back) while
// the body follows; params 4 = its length, 5 = the length it keeps. Once stretched out (state 3)
// its head's hp says how long it is: when that drops the tail is pulled in, 0x100 a step.
// Pulled in completely, it waits 2700 frames (+0xEC) and goes again. hp[10] = length >> 8,
// f_cc[10] = the head's direction (0 down, 1 up, 2 left, 3 right)
void move_37(EnemyContext& c, EnemyGroup& g) {
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    if (st == 0) {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        st = 1;
        for (int32_t k = 1; k < g.count; k++) g.x[size_t(k)] = g.x[0], g.y[size_t(k)] = g.y[0];
        return;
    }
    if (st >= 1 && st <= 3 && (g.x.size() < 11 || g.f_cc.size() < 11 || g.hp.size() < 11)) return;   // (the original uses 11 parts whatever its size)
    auto& x = g.x;
    auto& y = g.y;
    int32_t& dir = g.f_cc[10];
    auto absd = [](int32_t a, int32_t b) {   // b - a made positive (by the sign of the 32-bit difference)
        int32_t d = int32_t(uint32_t(b) - uint32_t(a));
        return d < 0 ? int32_t(uint32_t(a) - uint32_t(b)) : d;
    };
    auto length = [&] {
        uint32_t n = 0;
        for (size_t i = 0; i < 10; i++) n += uint32_t(absd(y[i], y[i + 1])) + uint32_t(absd(x[i], x[i + 1]));
        return int32_t(n);
    };
    auto size = [&] {   // 0x1500 when stretched to 0x19000, params 3 when pulled in
        int32_t span = int32_t(uint32_t(p[3]) - 0x1500) >> 9;
        return int32_t((uint32_t(mul(int32_t(0x19000u - uint32_t(p[4])), span) / 0x19000) << 9) + 0x1500);
    };
    int32_t v = core::div(0x3C00, mul(c.world->frame_rate(), 30));   // (the original traps at rate 0)
    switch (st) {
    case 1:
        p[2] = add(v, p[2]);
        if (p[2] < p[3]) return;
        p[2] = p[3];
        st = 2;
        dir = 0;
        return;
    case 2: {
        bool turn;
        if (dir == 0) {
            y[10] = add(y[10], v);
            turn = int32_t(uint32_t(y[10]) - uint32_t(y[9])) > 0x27FF || y[10] > 0xB3FF;
            if (turn) y[10] = std::min(y[10], 0xB400);
        } else if (dir == 1) {
            y[10] = int32_t(uint32_t(y[10]) - uint32_t(v));
            turn = int32_t(uint32_t(y[9]) - uint32_t(y[10])) > 0x27FF || y[10] < 0x2301;
            if (turn) y[10] = std::max(y[10], 0x2300);
        } else if (dir == 2) {
            x[10] = int32_t(uint32_t(x[10]) - uint32_t(v));
            turn = int32_t(uint32_t(x[9]) - uint32_t(x[10])) > 0x27FF || x[10] < 0x4601;
            if (turn) x[10] = std::max(x[10], 0x4600);
        } else {
            x[10] = add(x[10], v);
            turn = int32_t(uint32_t(x[10]) - uint32_t(x[9])) > 0x27FF || x[10] > 0x163FF;
            if (turn) x[10] = std::min(x[10], 0x16400);
        }
        if (turn) {
            static constexpr int32_t kBack[4] = {1, 0, 3, 2};
            auto ok = [&](int32_t d) {
                if (dir >= 0 && dir < 4 && d == kBack[dir]) return false;
                return !((x[10] <= 0x4600 && d == 2) || (x[10] >= 0x16400 && d == 3) ||
                         (y[10] <= 0x2300 && d == 1) || (y[10] >= 0xB400 && d == 0));
            };
            if (ok(0) || ok(1) || ok(2) || ok(3)) {   // (the original picks forever when boxed in)
                int32_t d;
                do d = rand_below(*c.world, 4);
                while (!ok(d));
                dir = d;
                for (size_t i = 1; i < 10; i++) x[i] = x[i + 1], y[i] = y[i + 1];
            }
        }
        p[4] = length();
        p[2] = size();
        if (x[0] != x[1] || y[0] != y[1]) {   // stretched out
            st = 3;
            g.hp[10] = p[4] >> 8;
            p[5] = p[4];
        }
        return;
    }
    case 3: {
        if (p[4] == 0) {
            for (int32_t k = 1; k < g.count; k++) x[size_t(k)] = x[0], y[size_t(k)] = y[0];
        } else {
            p[5] = int32_t(uint32_t(g.hp[10]) << 8);
            for (int n = 0; n < 5; n++) {
                if (!(p[5] < p[4])) continue;
                int32_t budget = 0x100;   // pull the tail end in by this much
                for (size_t i = 10; i >= 1; i--) {
                    if (budget < 1) break;
                    auto pull = [&](auto& a) {
                        int32_t dist = absd(a[i - 1], a[i]);
                        if (dist < budget) {
                            a[i] = a[i - 1];
                            budget = int32_t(uint32_t(budget) - uint32_t(step(c, dist)));
                        } else {
                            if (a[i] <= a[i - 1]) budget = neg(budget);
                            a[i] = int32_t(uint32_t(a[i]) - uint32_t(step(c, budget)));
                            budget = 0;
                        }
                        for (size_t j = i + 1; j < 10; j++) a[j] = a[i];
                    };
                    if (x[i] != x[i - 1]) pull(x);
                    else if (y[i] != y[i - 1]) pull(y);
                }
                p[4] = length();
            }
        }
        p[4] = length();
        p[5] = p[4];
        p[2] = size();
        if (p[4] == 0) {
            st = 4;
            g.f_ec[0] = frames(c, 2700);
        }
        return;
    }
    case 4:
        g.f_ec[0] = int32_t(uint32_t(g.f_ec[0]) - 1);
        if (g.f_ec[0] != 0) return;
        st = 2;
        dir = 0;
        p[4] = 0;
        p[5] = 0;
        return;
    default: return;
    }
}


namespace {
// the formation's kinds (state, per pair of columns): which way a row comes in and its width
bool kinds_1(int32_t k) { return (k >= 1 && k <= 3) || (k >= 13 && k <= 15) || (k >= 19 && k <= 21); }
bool kinds_2(int32_t k) { return (k >= 4 && k <= 6) || (k >= 16 && k <= 18) || (k >= 22 && k <= 24); }
bool march_1(int32_t k) { return kinds_1(k) || (k >= 7 && k <= 9); }   // the wide rows
bool march_2(int32_t k) { return kinds_2(k) || (k >= 10 && k <= 12); }   // the narrow rows
}  // namespace

// the classic formation: up to 5 rows (params 3-7 their heights, params 8/9 the formation's
// offset). Every +0x10 frames while +0x0C lasts, the next row with gaps is filled in from off the
// sides (or, kinds 7-12, along the bottom and up the middle) and walks in to its places (params
// 0 = 5 while they do). Then it marches: every 600 frames (params 10) 0x200 across until a part
// reaches the side, 0x300 down, back the other way (params 0 = 1 right, 2 down, 3 left, 4
// down; params 1 the last; params 2 flips: the animation frame). +0xEC: each part's own timer
// (2700 frames until it is in, then 3600 again and again)
void move_02(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    if (g.f_0c > 0) g.f_0c--;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] == 0) g.f_ec[i] = frames(c, 2700);
        else if (g.f_ec[i] > 0 && --g.f_ec[i] == 0) g.f_ec[i] = frames(c, 3600);
    }
    int32_t px = p[8], py = p[9];
    size_t n = g.hp.size();   // (the original reads past its parts if its rows say so)
    if (p[0] == 0 || p[0] == 5) {   // walking in
        int32_t v = core::div(0x1E000, mul(c.world->frame_rate(), 30));   // (the original traps at rate 0)
        auto up = [&](int32_t& a, int32_t to) { a = add(v, a) < to ? add(v, a) : to; };
        auto down = [&](int32_t& a, int32_t to) {
            int32_t b = int32_t(uint32_t(a) - uint32_t(v));
            a = to < b ? b : to;
        };
        auto live = [&](size_t i) { return i < n && g.hp[i] > 0; };
        size_t idx = 0;
        bool moved = false;
        for (int r = 0; r < 5; r++) {
            if (moved) return;
            int32_t row = add(p[size_t(3 + r)], py);
            int32_t kind = idx < n ? g.state[idx] : 0;
            if (kind == 0) {
                idx += 2;
            } else if (kinds_1(kind) || kinds_2(kind)) {   // in from the sides along its row
                bool wide = kinds_1(kind);
                int32_t step_x = wide ? 0x1000 : 0x2000;
                int32_t ta = add(px, wide ? 0xCD00 : 0xC500), tb = add(px, wide ? 0xDD00 : 0xE500);
                for (size_t j = 0; j < (wide ? 6u : 3u); j++, ta -= step_x, tb += step_x) {
                    size_t a = idx + 2 * j, b = a + 1;
                    if (live(a)) {
                        if (g.x[a] == ta) g.f_cc[a] = 1;
                        else up(g.x[a], ta), moved = true;
                    }
                    if (live(b)) {
                        if (g.x[b] == tb) g.f_cc[b] = 1;
                        else down(g.x[b], tb), moved = true;
                    }
                }
                idx += wide ? 12 : 6;
            } else if (kind >= 7 && kind <= 12) {   // along the bottom, up the middle, out along its row
                bool wide = kind <= 9;
                int32_t col_a = add(px, wide ? 0xCD00 : 0xC500), col_b = add(px, wide ? 0xDD00 : 0xE500);
                int32_t at_a = add(px, wide ? 0x7D00 : 0x8500), at_b = add(px, wide ? 0x12D00 : 0x12500);
                int32_t to_a = at_a;
                for (size_t j = 0; j < (wide ? 6u : 3u); j++) {
                    size_t a = idx + 2 * j, b = a + 1;
                    if (live(a)) {
                        int32_t& x = g.x[a];
                        int32_t& y = g.y[a];
                        if (x == at_a && y == row) g.f_cc[a] = 1;
                        else if (y == 0xBC00 && x < col_a) up(x, col_a), moved = true;
                        else if (x == col_a && row < y) down(y, row), moved = true;
                        else if (y == row && to_a < x) down(x, to_a), moved = true;
                    }
                    if (live(b)) {
                        int32_t& x = g.x[b];
                        int32_t& y = g.y[b];
                        // (the narrow rows' right half checks its row and end by the other offset)
                        int32_t row_b = wide ? row : add(p[size_t(3 + r)], px);
                        int32_t end_b = wide ? at_b : add(int32_t(uint32_t(py) - uint32_t(px)), at_b);
                        if (x == at_b && y == row) g.f_cc[b] = 1;
                        else if (y == 0xBC00 && col_b < x) down(x, col_b), moved = true;
                        else if (x == col_b && row < y) down(y, row), moved = true;
                        else if (y == row_b && x < end_b) up(x, at_b), moved = true;
                    }
                    at_a += 0x1000;
                    to_a += wide ? 0x1000 : 0x2000;
                    at_b -= wide ? 0x1000 : 0x2000;
                }
                idx += wide ? 12 : 6;
            }
            if (r == 4 && !moved) p[0] = p[0] != 0 ? p[1] : 1;   // all in
        }
        return;
    }
    if (g.f_0c > 0) {   // filling in the gaps
        bool go = g.f_14 == 0 || (g.f_14 > 0 && --g.f_14 == 0);
        if (go && g.f_08 < g.count) {
            size_t idx = 0;
            for (int r = 0; r < 5; r++) {
                int32_t kind = idx < n ? g.state[idx] : 0;
                if (kind == 0) {
                    idx += 2;
                    continue;
                }
                bool narrow = (((kind - 1) / 3) & 1) != 0;
                size_t width = narrow ? 6 : 12;
                int32_t spacing = narrow ? 0x2000 : 0x1000, half = spacing >> 1;
                bool side = kind < 7 || kind > 12;
                bool moved = false;
                int32_t off = 0;
                for (size_t j = 0; j < width / 2; j++, off += spacing)
                    for (size_t s = 0; s < 2; s++) {
                        size_t i = idx + 2 * j + s;
                        if (i >= n || g.hp[i] != 0) continue;
                        int32_t base = side ? 0 : px;
                        g.x[i] = s == 0 ? int32_t(uint32_t(base) - uint32_t(half) - uint32_t(off))
                                        : add(add(add(half, off), base), 0x1AB00);
                        g.y[i] = side ? add(p[size_t(3 + r)], py) : 0xBC00;
                        g.hp[i] = g.f_78[i];
                        g.f_cc[i] = 0;
                        g.f_08 = std::min(add(g.f_08, 1), g.count);
                        moved = true;
                    }
                if (moved) {
                    p[0] = 5;
                    g.f_14 = g.f_10;
                    return;
                }
                idx += width;
            }
        }
    }
    int32_t& t = p[10];   // marching
    if (t < 1) return;
    if (--t != 0) return;
    t = frames(c, 600);
    p[2] = int32_t(uint32_t(p[2]) - 1) & 1;
    auto live = [&](size_t k) { return g.state[k] != 0 && g.hp[k] > 0; };
    switch (p[0]) {
    case 1:
        for (size_t k = 0; k < size_t(std::max(g.count, 0)); k++) {
            if (!live(k)) continue;
            g.x[k] = add(g.x[k], 0x200);
            int32_t kind = g.state[k], lim = march_1(kind) ? 0x19900 : march_2(kind) ? 0x19100 : 0;
            if (lim != 0 && g.x[k] >= lim) p[0] = 2;
        }
        p[8] = add(p[8], 0x200);
        break;
    case 3:
        for (size_t k = 0; k < size_t(std::max(g.count, 0)); k++) {
            if (!live(k)) continue;
            g.x[k] = int32_t(uint32_t(g.x[k]) - 0x200);
            int32_t kind = g.state[k], lim = march_1(kind) ? 0x1200 : march_2(kind) ? 0x1A00 : 0;
            if (lim != 0 && g.x[k] <= lim) p[0] = 4;
        }
        p[8] = int32_t(uint32_t(p[8]) - 0x200);
        break;
    case 2:
    case 4:
        for (size_t k = 0; k < size_t(std::max(g.count, 0)); k++)
            if (live(k)) g.y[k] = add(g.y[k], 0x300);
        p[0] = p[0] == 2 ? 3 : 1;
        p[9] = add(p[9], 0x300);
        break;
    default: break;
    }
    p[1] = p[0];
}


// a boss with up to 4 after-images (parts 1-4, each shown for its +0xEC frames): it fades in
// (+0xEC of part 0 counting up to 7860 frames, 3 at a time), then dashes between random places
// (params 0, 1), charging up (params 3 counts round 300) between dashes; params 4 dashes later
// (8, then down 1 a dash) it swoops at the player, sinks back to y = 0x3C00 and hovers, then
// sweeps off one side and back in from the other 4 times. Weak (hp at most a fifth of +0x78)
// it dashes twice as fast and charges quicker. Player +0x1F0 = 2 when it has faded in
void move_46(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    for (int32_t k = 1; k < g.count; k++) {
        int32_t& v = g.f_ec[size_t(k)];
        v = v < 1 ? 0 : v - 1;
    }
    int32_t& st = g.f_cc[0];
    bool weak = g.hp[0] <= g.f_78[0] / 5;
    auto after_image = [&](int32_t n) {   // part params 2 + 1 copies it for n frames
        int32_t k = add(p[2], 1);
        if (k >= 0 && size_t(k) < g.x.size()) {   // (the original writes past its parts)
            g.f_ec[size_t(k)] = frames(c, n);
            g.x[size_t(k)] = g.x[0];
            g.y[size_t(k)] = g.y[0];
        }
        p[2] = core::rem(add(p[2], 1), 4);
    };
    auto dash = [&](int32_t speed) {   // to a random place
        st = 1;
        p[0] = int32_t(uint32_t(add(rand_below(*c.world, 0x15C), 0x28)) << 8);
        p[1] = int32_t(uint32_t(add(rand_below(*c.world, 0x51), 0x28)) << 8);
        aim_at(p[0], p[1], g.x[0], g.y[0], speed, g.speed_x[0], g.speed_y[0]);
    };
    auto charge = [&] {   // params 3: 0 = start (2 when weak, else 1), then round 1..300
        if (p[3] == 0) {
            p[3] = weak ? 2 : 1;
            return;
        }
        if (p[3] < 1) return;
        p[3] = frames(c, 300) == p[3] ? 1 : add(p[3], 1);
    };
    auto count_down = [](int32_t& v) { v = v < 1 ? 0 : v - 1; };
    auto move = [&] {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    };
    switch (st) {
    case 0: {
        int32_t full = frames(c, 0x1EB4);
        int32_t& v = g.f_ec[0];
        if (v < full) {
            v = add(v, 3);
            if (v >= full) v = full;
        } else {
            v = add(v, 1);
        }
        if (v == full) {
            c.player->f_1f0 = 2;
            g.hp[0] = g.f_78[0];
            play_se(*c.world, 0x80);
            bgm_fade_ms(c, 100);
            return;
        }
        if (v != frames(c, 0x1FE0)) return;
        after_image(900);
        dash(0x1400);
        return;
    }
    case 1:
        move();
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        if (weak) g.f_14 = frames(c, 60), st = 3;
        else st = 2;
        return;
    case 2: {
        if (p[3] == 0) {
            p[3] = weak ? 2 : 1;
            return;
        }
        if (p[3] < 1) return;
        int32_t v = weak ? add(add(p[3] & 1, p[3]), 2) : add(p[3], 1);
        p[3] = core::rem(v, frames(c, 300));   // (the original traps at 0)
        if (p[3] == 0) g.f_14 = frames(c, 60), st = 3;
        return;
    }
    case 3: {
        g.f_14 = int32_t(uint32_t(g.f_14) - 1);
        if (g.f_14 != 0) return;
        after_image(900);
        count_down(p[4]);
        if (!weak && p[4] < 1) {   // at the player
            st = 4;
            p[0] = c.player->x_guess;
            p[1] = std::max(int32_t(uint32_t(c.player->y_guess) - 0x5000), 0x2800);
            g.f_0c = frames(c, 60);
            aim_at(p[0], p[1], g.x[0], g.y[0], 0x500, g.speed_x[0], g.speed_y[0]);
            return;
        }
        dash(weak ? 0x2800 : 0x1400);
        return;
    }
    case 4:
        g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
        if (g.f_0c < 1) g.f_0c = frames(c, 150), after_image(450);
        move();
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        g.speed_x[0] = 0;
        g.speed_y[0] = -0x300;
        p[1] = 0x3C00;
        p[4] = frames(c, 1800);
        st = 5;
        return;
    case 5:
        if (g.y[0] < p[1]) p[1] = g.y[0], g.speed_y[0] = 0;
        else g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        count_down(p[4]);
        if (p[4] == 0 && g.y[0] == p[1]) p[4] = frames(c, 900), st = 6;
        charge();
        return;
    case 6:
        p[3] = frames(c, 300) == p[3] ? 1 : add(p[3], 1);
        count_down(p[4]);
        if (p[4] != 0) return;
        if (core::rem(p[3], frames(c, 300)) != 0) return;   // (the original traps at 0)
        p[3] = 0;
        p[4] = frames(c, 900);
        st = 7;
        return;
    case 7:
        count_down(p[4]);
        if (p[4] != 0) return;
        g.f_0c = frames(c, 150);
        after_image(450);
        g.speed_x[0] = rand_below(*c.world, 2) != 0 ? -0xA00 : 0xA00;
        p[3] = 1;
        p[4] = 4;
        st = 8;
        return;
    case 8: {
        p[3] = frames(c, 300) == p[3] ? 1 : add(p[3], 1);
        g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
        if (g.f_0c < 1) g.f_0c = frames(c, 150), after_image(450);
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        int32_t sx = g.speed_x[0];
        if ((sx > 0 && g.x[0] > 0x216FF) || (sx < 0 && g.x[0] < -0x6BFF)) {   // round to the other side
            g.x[0] = sx > 0 ? -0x6C00 : 0x21700;
            p[4] = int32_t(uint32_t(p[4]) - 1);
            return;
        }
        if (p[4] > 0) return;
        if (!((sx > 0 && g.x[0] >= 0xD500) || (sx < 0 && g.x[0] <= 0xD500))) return;
        g.x[0] = 0xD500;
        after_image(900);
        p[4] = 8;
        dash(weak ? 0x2800 : 0x1400);
        return;
    }
    default: return;
    }
}


// a boss with 8 pods (parts 1-8) circling it (+0x10 the angle, turning by params 10; each pod's
// radius its +0xEC); player boxes 0-3 (+0x4CC..) are the walls it brings down. It comes down
// (the walls grow), the pods fly in, then it patrols left and right dropping the pods (f_cc 2:
// left where it was, params 1+k), returns to the middle, launches its linked group (slots[3])
// from the walls, gathers the pods again, spins up (params 10, 11) and down, then patrols again
// (or, weak - hp at most 3/10 - bounces fast side to side). +0x0C: an angle turning by 0x1680
void move_47(EnemyContext& c, EnemyGroup& g) {
    auto& p = g.params;
    auto& pl = c.player->f_4c8;
    int32_t& st = g.f_cc[0];
    g.f_0c = (core::div(0x1680, mul(c.world->frame_rate(), 30)) + g.f_0c) & 0xFFF;   // (the original traps at rate 0)
    auto tick = [&] { g.f_ec[0] = core::rem(add(g.f_ec[0], 1), frames(c, 120)); };   // (the original traps at 0)
    size_t n = g.x.size();
    auto pod_at = [&](size_t k, int32_t ox, int32_t oy) {   // pod k on its circle round (ox, oy)
        int32_t a = int32_t((uint32_t(g.f_10) + 0x20u * uint32_t(k) - 0x20u) & 0xFF);
        int32_t r = step(c, g.f_ec[k]);
        g.x[k] = add(mul(core::icos(a), r), ox);
        g.y[k] = add(mul(core::isin(a), r), oy);
    };
    auto pods_in = [&] {   // the pods' radii shrink from 0x2904 to 0x438 frames' worth, one more every 300
        int32_t lo = frames(c, 0x438), hi = frames(c, 0x2904);
        for (size_t k = 1; k < size_t(std::max(g.count, 0)); k++) {
            int32_t& r = g.f_ec[k];
            if (!(lo < r && r < hi)) continue;
            r = int32_t(uint32_t(r) - 10);
            if (r < lo) r = lo;
            pod_at(k, 0xD500, 0x2000);
        }
        g.f_14 = int32_t(uint32_t(g.f_14) - 1);
        if (g.f_14 != 0) return;
        g.f_14 = frames(c, 300);
        for (size_t k = 1; k < size_t(std::max(g.count, 0)); k++) {
            if (g.f_ec[k] != hi) continue;
            g.f_ec[k] = int32_t(uint32_t(g.f_ec[k]) - 10);
            pod_at(k, 0xD500, 0x2000);
            break;
        }
    };
    auto drop_pod = [&](int32_t d) {   // every 20 pixels a pod is left behind
        d >>= 8;
        if (d % 20 != 0) return;
        size_t k = size_t(d / 20 + 1);
        if (d / 20 + 1 < 0 || k >= n || k + 1 >= p.size()) return;   // (the original writes outside its parts)
        if (g.hp[k] >= 1) g.f_cc[k] = 2;
        p[k + 1] = g.x[0];
    };
    switch (st) {
    case 0: {
        tick();
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (g.y[0] < 0x2000) g.y[0] = 0x2000, g.speed_y[0] = 0;
        if (pl[4] > 0x17FF) {   // the walls are up
            if (g.y[0] == 0x2000) st = 1, g.f_14 = frames(c, 300);
            return;
        }
        int32_t v = core::div(0x3C00, mul(c.world->frame_rate(), 30));
        pl[2] = int32_t(uint32_t(pl[2]) - uint32_t(v));
        pl[4] = add(v, pl[4]);
        for (size_t k = 1; k < 4; k++) pl[2 + 4 * k] = pl[2], pl[4 + 4 * k] = pl[4];
        return;
    }
    case 1:
        tick();
        pods_in();
        if (n <= 8 || g.f_ec[8] != frames(c, 0x438)) return;   // (the original reads pod 8 whatever its size)
        c.player->f_1f0 = 2;
        for (int32_t k = 0; k < g.count; k++) g.hp[size_t(k)] = g.f_78[size_t(k)];
        g.f_08 = g.count;
        g.speed_x[0] = rand_below(*c.world, 2) != 0 ? 0x200 : -0x200;
        st = 2;
        play_se(*c.world, 0x80);
        bgm_fade_ms(c, 100);
        return;
    case 0xD:
        return;
    case 2:
        tick();
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (g.speed_x[0] < 0 && g.x[0] < 0x3800) {
            g.x[0] = 0x3800, g.speed_x[0] = 0x200, st = 4;
        } else if (g.speed_x[0] > 0 && g.x[0] > 0x17300) {
            g.x[0] = 0x17300, g.speed_x[0] = -0x200, st = 5;
        } else {
            break;
        }
        p[2] = g.x[0];
        if (n > 1 && g.hp[1] >= 1) g.f_cc[1] = 2;
        break;
    case 4:
        tick();
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (g.x[0] > 0xC400) {
            g.x[0] = 0xC400, st = 6;
            break;
        }
        drop_pod(int32_t(uint32_t(g.x[0]) - 0x3800));
        break;
    case 5:
        tick();
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (g.x[0] < 0xE700) {
            g.x[0] = 0xE700, st = 6;
            break;
        }
        drop_pod(int32_t(0x17300u - uint32_t(g.x[0])));
        break;
    case 6:
        tick();
        for (int32_t k = 1; k < g.count; k++) {   // all the pods back?
            if (g.f_cc[size_t(k)] != 0) break;
            if (k == g.count - 1) {
                st = 7;
                g.speed_x[0] = g.x[0] > 0xD4FF ? -0x200 : 0x200;
            }
        }
        break;
    case 7: {
        tick();
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (!((g.speed_x[0] < 0 && g.x[0] < 0xD500) || (g.speed_x[0] > 0 && g.x[0] > 0xD500))) break;
        st = 8;
        g.x[0] = 0xD500;
        int32_t li = g.slots[3];
        if (li >= 0 && li < kGroupCount) {   // (the original reads outside the array)
            EnemyGroup& m = (*c.groups)[size_t(li)];
            for (int32_t k = 0; k < m.count && k < 10; k++) {   // one from each wall (box k)
                size_t i = size_t(k);
                if (m.hp[i] != 0) continue;
                m.f_cc[i] = 0;
                m.hp[i] = 5;
                m.x[i] = add(pl[3 + 4 * i] >> 1, pl[1 + 4 * i]);
                m.y[i] = 0x5000;
                m.speed_y[i] = 0;
                m.f_ec[i] = frames(c, 180);
                m.f_08 = std::min(add(m.f_08, 1), m.count);
            }
        }
        int8_t a = -0x30;
        for (int32_t k = 1; k < g.count; k++, a = int8_t(a + 0x20)) {   // the pods out round it again
            size_t i = size_t(k);
            g.f_cc[i] = 1;
            g.hp[i] = 0;
            g.x[i] = add(mul(core::icos(a), 0x15E), g.x[0]);
            g.y[i] = add(mul(core::isin(a), 0x15E), g.y[0]);
            g.f_ec[i] = frames(c, 0x2904);
        }
        g.f_08 = 1;
        g.f_10 = 0xD0;
        g.f_14 = frames(c, 300);
        p[10] = 0;
        break;
    }
    case 8:
        tick();
        pods_in();
        if (n > 8 && g.f_ec[8] == frames(c, 0x438) && g.f_ec[0] == 0) {
            st = 9;
            p[11] = 0;
            for (int32_t k = 1; k < g.count; k++) g.hp[size_t(k)] = g.f_78[size_t(k)];
            g.f_08 = g.count;
        }
        break;
    case 9: {
        int32_t top = frames(c, 540);
        p[10] = add(p[10], 1) < top ? add(p[10], 1) : top;
        p[11] = std::min(add(p[11], 0x600), 0x16900);
        if (p[11] == 0x16900) {
            st = 10;
            g.f_ec[0] = frames(c, 1800);
            play_se(*c.world, 0x75);
            bgm_fade_ms(c, 1000);
        }
        break;
    }
    case 10:
        g.f_ec[0] = int32_t(uint32_t(g.f_ec[0]) - 1);
        if (g.f_ec[0] == 0) st = 11;
        break;
    case 11: {
        p[10] = std::max(int32_t(uint32_t(p[10]) - 1), 6);
        int32_t v = int32_t(uint32_t(p[11]) - 0x600);
        p[11] = v > 0 ? v : 0;
        if (p[11] != 0) break;
        if (g.hp[0] > (g.f_78[0] / 10) * 3) {
            g.speed_x[0] = rand_below(*c.world, 2) != 0 ? 0x200 : -0x200;
            st = 2;
        } else {
            g.speed_x[0] = rand_below(*c.world, 2) != 0 ? -0x500 : 0x500;
            st = 12;
        }
        g.f_ec[0] = 0;
        break;
    }
    case 12:
        tick();
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        if (g.speed_x[0] < 0 && g.x[0] < 0x2C00) g.x[0] = 0x2C00, g.speed_x[0] = neg(g.speed_x[0]);
        else if (g.speed_x[0] > 0 && g.x[0] > 0x17F00) g.x[0] = 0x17F00, g.speed_x[0] = neg(g.speed_x[0]);
        break;
    default: break;
    }
    // the pods round it (or round where they were left)
    g.f_10 = (step(c, p[10]) + g.f_10) & 0xFF;
    for (int32_t k = 1; k < g.count; k++) {
        size_t i = size_t(k);
        int32_t a = int32_t((uint32_t(g.f_10) + 0x20u * uint32_t(k) - 0x20u) & 0xFF);
        int32_t r = step(c, g.f_ec[i]);
        if (g.f_cc[i] == 1) g.x[i] = add(mul(core::icos(a), r), g.x[0]);
        else if (g.f_cc[i] == 2 && i + 1 < p.size()) g.x[i] = add(mul(core::icos(a), r), p[i + 1]);
        g.y[i] = add(mul(core::isin(a), r), g.y[0]);
    }
}

namespace {
int64_t mul64(int64_t a, int64_t b) { return int64_t(uint64_t(a) * uint64_t(b)); }
}  // namespace

// 0x821DD6A0: where the ray from (px, py) along (vx, vy) * t / 256 (t 0..256) crosses the line through
// a and b; the distance to it (out = the point), or -1 (out unchanged) when it doesn't
int32_t ray_hit(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t px, int32_t py, int32_t vx, int32_t vy, int32_t* out) {
    int64_t ex = int32_t(uint32_t(bx) - uint32_t(ax)), ey = int32_t(uint32_t(by) - uint32_t(ay));
    int64_t den = int64_t(uint64_t(mul64(vx, ey)) - uint64_t(mul64(vy, ex))) >> 8;
    if (den == 0) return -1;
    int64_t num = int64_t(uint64_t(mul64(int64_t(py) - ay, ex)) - uint64_t(mul64(int64_t(px) - ax, ey)));
    if (den == -1 && num == INT64_MIN) return -1;   // (the original traps)
    int64_t t = num / den;
    if (t < 0 || t > 256) return -1;
    int64_t hx = (mul64(t, vx) >> 8) + px, hy = (mul64(t, vy) >> 8) + py;
    if (out) out[0] = int32_t(hx), out[1] = int32_t(hy);
    hx -= px, hy -= py;
    return int32_t(core::isqrt(int64_t(uint64_t(mul64(hx, hx)) + uint64_t(mul64(hy, hy)))));
}

// 0x821B05C0: put the head at (x, y) and send it at sp towards (tx, ty) (params 0, 1)
void head_for(EnemyGroup& g, int32_t x, int32_t y, int32_t tx, int32_t ty, int32_t sp) {
    g.x[0] = x, g.y[0] = y;
    g.params[0] = tx, g.params[1] = ty;
    aim_at(tx, ty, x, y, sp, g.speed_x[0], g.speed_y[0]);
}

// boss 0x49: a body with four arms (parts 1-4). It drops in, throws the arms out to the walls one at a
// time and hauls itself along them, then pulls them in, sinks, and roams with them circling it.
void move_49(EnemyContext& c, EnemyGroup& g) {   // 0x8223E4A0
    auto& p = g.params;
    if (g.x.size() < 5) return;   // (always 5 parts: the original sets parts 1-4 regardless)
    int32_t& st = g.f_cc[0];
    PlayerGuess& pl = *c.player;
    if (st > 4 && st < 0x12) {   // hanging on: it drifts with the screen
        for (int32_t k = 0; k < g.count; k++) {
            g.x[size_t(k)] = add(pl.drift_x_guess, g.x[size_t(k)]);
            g.y[size_t(k)] = add(pl.drift_y_guess, g.y[size_t(k)]);
        }
        p[0] = add(pl.drift_x_guess, p[0]);
        p[1] = add(pl.drift_y_guess, p[1]);
    }
    int32_t rate30 = mul(c.world->frame_rate(), 30);
    auto arm_at = [&](size_t k, int32_t a, int32_t r) {
        g.x[k] = add(mul(core::icos(a), r), g.x[0]);
        g.y[k] = add(mul(core::isin(a), r), g.y[0]);
    };
    auto pull = [&](size_t k, int32_t n) {   // a part's distance less 1/n, >> 8
        int64_t d = core::distance(g.x[0], g.y[0], g.x[k], g.y[k]);
        return int32_t((d - d / n) >> 8);
    };
    // states 5 8 11 14: arm k drawn in (at angle ap); in, it aims along ar at the wall at params li << 8
    auto draw_in = [&](size_t k, int32_t ap, int32_t ar, int32_t li, int32_t next) {
        int32_t n = frames(c, 300);
        if (n == 0) return;   // (the original traps)
        int32_t r = pull(k, n);
        if (r <= 40) {
            r = 40;
            st = next;
            int32_t wall = int32_t(uint32_t(p[size_t(li)]) << 8), hit[2] = {0, 0};
            ray_hit(wall, 0x1E000, wall, -0xF000, g.x[0], g.y[0], mul(core::icos(ar), 3000), mul(core::isin(ar), 3000), hit);
            g.f_ec[k] = int32_t(core::distance(g.x[0], g.y[0], wall, hit[1]) >> 8);
        }
        arm_at(k, ap, r);
    };
    // states 6 9 12 15: arm k thrown out along a to its wall, then the body goes (tx, -0xA00) from it
    auto throw_out = [&](size_t k, int32_t a, int32_t tx, int32_t next) {
        int32_t r = add(int32_t(core::distance(g.x[0], g.y[0], g.x[k], g.y[k]) >> 8), core::div(300, rate30));
        int32_t lim = g.f_ec[k];
        if (lim <= r) {
            st = next;
            head_for(g, g.x[0], g.y[0], add(g.x[0], tx), add(g.y[0], -0xA00), 0x400);
            bgm_fade_ms(c, 100);
            r = lim;
        }
        arm_at(k, a, r);
    };
    auto count_up = [&](int32_t at) {   // f_ec[0]: 0 starts it, then up to at (true there)
        int32_t& v = g.f_ec[0];
        if (v == 0) {
            v = 1;
            return false;
        }
        if (v < 1) return false;
        v = add(v, 1);
        return v == at;
    };
    auto random_speeds = [&] {
        g.speed_x[0] = rand_below(*c.world, 2) != 0 ? -0x80 : 0x80;
        g.speed_y[0] = rand_below(*c.world, 2) != 0 ? -0x80 : 0x80;
    };
    auto roam = [&] {   // states 0x16 0x19: bounce round a box, the arms swinging round it
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (g.speed_x[0] < 0 && g.x[0] < 0xC101) g.speed_x[0] = 0x80;
        else if (g.speed_x[0] > 0 && g.x[0] > 0xE8FF) g.speed_x[0] = -0x80;
        if (g.speed_y[0] < 0 && g.y[0] < 0x5001) g.speed_y[0] = 0x80;
        else if (g.speed_y[0] > 0 && g.y[0] > 0x63FF) g.speed_y[0] = -0x80;
        for (size_t j = 0; j < 4; j++) {
            int32_t& q = p[6 + j];
            q = add(p[2 + j], q);
            if (frames(c, -240) < q) {
                if (frames(c, 240) <= q) q = frames(c, 240), p[2 + j] = -1;
            } else {
                q = frames(c, -240), p[2 + j] = 1;
            }
            arm_at(j + 1, add(step(c, q), g.f_ec[j + 1]), 100);
        }
    };
    auto healthy = [&] { return g.f_78[0] / 5 < g.hp[0]; };
    static const int32_t kArm[5] = {0, 0xED, 0x13, 0x6D, 0x93};   // the arms' rest angles
    switch (st) {
    case 0:   // dropping in
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (g.y[0] < p[1]) return;
        bgm_fade_ms(c, 100);
        g.y[0] = p[1];
        g.speed_y[0] = -0x800;
        st = 1;
        p[0] = 0xD500, p[1] = 0x3C00;
        return;
    case 1:   // bouncing up
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (p[1] < g.y[0]) return;
        g.y[0] = p[1];
        g.speed_y[0] = 0;
        st = 2;
        p[0] = 0xD500, p[1] = 0x3C00;
        for (int32_t k = 1; k < g.count; k++) g.x[size_t(k)] = g.x[0], g.y[size_t(k)] = g.y[0];
        for (size_t k = 1; k < 5; k++) g.speed_x[k] = mul(core::icos(kArm[k]), 10), g.speed_y[k] = mul(core::isin(kArm[k]), 10);
        return;
    case 2: {   // the arms out to the side walls
        int32_t lo = int32_t(uint32_t(p[11]) << 8), hi = int32_t(uint32_t(p[12]) << 8);
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            if (g.x[i] <= lo) g.x[i] = lo, g.speed_x[i] = g.speed_y[i] = 0;
            else if (hi <= g.x[i]) g.x[i] = hi, g.speed_x[i] = g.speed_y[i] = 0;
        }
        if (g.speed_x[4] != 0) return;
        if (!count_up(frames(c, 240))) return;
        st = 3;
        pl.f_1f0 = 2;
        bgm_fade_ms(c, 100);
        play_se(*c.world, 0x80);
        return;
    }
    case 3:
    case 4:
        st = add(st, 1);
        if (st == 5) g.hp[0] = g.f_78[0];
        return;
    case 5: draw_in(4, 0x93, 0x9B, 11, 6); return;
    case 6: throw_out(4, 0x9B, -0x1E00, 7); return;
    case 8: draw_in(1, 0xED, 0xE5, 12, 9); return;
    case 9: throw_out(1, 0xE5, 0x1E00, 10); return;
    case 11: draw_in(3, 0x6D, 0x75, 11, 12); return;
    case 12: throw_out(3, 0x75, 0x1E00, 13); return;
    case 14: draw_in(2, 0x13, 0x0B, 12, 15); return;
    case 15: throw_out(2, 0x0B, -0x1E00, 16); return;
    case 7:
    case 10:
    case 13:
    case 16:   // hauling itself up
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        if (g.x[0] != p[0] || g.y[0] != p[1]) return;
        st = st == 16 ? 5 : add(st, 1);
        if (core::div(mul(g.f_78[0], 3), 5) < g.hp[0]) {
            if (g.y[0] < 0xA200) return;
            st = 0x12;
        } else {
            st = 0x11;
        }
        return;
    case 0x11:
        if (g.y[0] < 0xA200) return;
        g.y[0] = 0xA200;
        st = 0x12;
        return;
    case 0x12: {   // a wait, then it lets go (no longer hittable)
        int32_t& v = g.f_ec[0];
        if (v == frames(c, 240)) {
            v = int32_t(uint32_t(v) - 1);
            return;
        }
        if (frames(c, 240) <= v) return;
        v = int32_t(uint32_t(v) - 1);
        if (v != 0) return;
        st = 0x13;
        if (pl.mode_04 == 3) release_lock(c, 1, g.index_guess, 0);
        p[10] = g.hp[0];
        g.hp[0] = 0;
        return;
    }
    case 0x13: {   // the arms pulled back in
        int32_t n = frames(c, 150);
        if (n == 0) return;   // (the original traps)
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            int32_t r = pull(i, n);
            if (r == 0) {
                g.x[i] = g.x[0], g.y[i] = g.y[0];
            } else {
                int32_t a = core::iatan2(int32_t(uint32_t(g.x[i]) - uint32_t(g.x[0])), int32_t(uint32_t(g.y[i]) - uint32_t(g.y[0])));
                arm_at(i, a, r);
            }
        }
        for (int32_t k = 1; k < g.count; k++) {
            if (g.x[size_t(k)] != g.x[0] || g.y[size_t(k)] != g.y[0]) return;
            if (k == g.count - 1) {
                st = 0x14;
                head_for(g, g.x[0], g.y[0], g.x[0], 0x5A00, 0x100);
                play_se(*c.world, 0x82);
            }
        }
        return;
    }
    case 0x14: {   // sinking, the screen shaking more and more, until it lands
        auto grow = [](int32_t& v) { v = std::min(add(v / 10, v), 0x7FFF); };
        if (c.game_mode_guess != 16) grow(pl.drift_y_guess), grow(pl.fx_ec), grow(pl.fx_f0);
        int32_t best = 0x100;   // the highest thing in the way (two halves of three)
        int32_t u = pl.fx_f4;
        for (int h = 0; h < 2; h++) {
            u ^= 1;
            for (int32_t k = 2; k >= 0; k--) {
                auto at = [&](int32_t o) {
                    int64_t i = int64_t(k) + int64_t(u) * 27 + o;
                    return i >= 0 && i < int64_t(pl.fx_tab.size()) ? pl.fx_tab[size_t(i)] : 0;
                };
                if (at(4) == 0) continue;
                int32_t v = add(add(mul(at(0x16), 30), at(0xD) >> 8), 15);
                if (v < best) best = v;
            }
        }
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
        if (g.y[0] <= p[1]) {
            g.y[0] = p[1];
            for (int32_t k = 1; k < g.count; k++) g.f_ec[size_t(k)] = 0;
            if (best > 0xFF) {
                if (c.game_mode_guess != 16) pl.drift_y_guess = pl.fx_ec = pl.fx_f0 = 0;
                st = 0x15;
                c.world->se_stop_guess(0x82);
                bgm_fade_ms(c, 1000);
                play_se(*c.world, 0x80);
            }
        }
        for (int32_t k = 1; k < g.count; k++) g.y[size_t(k)] = g.y[0];
        return;
    }
    case 0x15:   // the arms out again round it
        for (int32_t k = 1; k < g.count; k++) {
            int32_t v = add(core::div(300, rate30), g.f_ec[size_t(k)]);
            g.f_ec[size_t(k)] = v < 0x65 ? v : 100;
        }
        for (size_t k = 1; k < 5; k++) arm_at(k, kArm[k], g.f_ec[k]);
        if (g.f_ec[1] != 100) return;
        if (!count_up(frames(c, 240))) return;
        st = 0x16;
        random_speeds();
        for (size_t k = 1; k < 5; k++) g.f_ec[k] = kArm[k];
        g.hp[0] = p[10];
        for (size_t j = 0; j < 4; j++) p[2 + j] = (j & 1) ? 1 : -1;
        g.f_0c = 180;
        return;
    case 0x16:
        roam();
        g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
        if (g.f_0c != 0) return;
        if (healthy()) {
            st = 0x17;
            g.f_0c = frames(c, 900);
            return;
        }
        st = 0x19;
        random_speeds();
        return;
    case 0x17:   // still
        g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
        if (g.f_0c != 0) return;
        if (healthy()) {
            st = 0x18;
            g.f_0c = frames(c, 0x708);
            return;
        }
        st = 0x19;
        random_speeds();
        return;
    case 0x18:
        g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
        if (g.f_0c != 0) return;
        if (healthy()) {
            st = 0x16;
            g.f_0c = frames(c, 0x1518);
        } else {
            st = 0x19;
        }
        random_speeds();
        return;
    case 0x19: roam(); return;   // weak: roams for good
    default: return;
    }
}

// 0x821DD448: (px, py) inside the triangle a b c (cross products with the low 8 bits dropped)
bool in_triangle(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t cx, int32_t cy, int32_t px, int32_t py) {
    auto cross = [](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t qx, int32_t qy) {
        int64_t ex = int32_t(uint32_t(x1) - uint32_t(x0)), ey = int32_t(uint32_t(y1) - uint32_t(y0));
        int64_t fx = int32_t(uint32_t(qx) - uint32_t(x0)), fy = int32_t(uint32_t(qy) - uint32_t(y0));
        return int64_t(uint64_t(mul64(ex, fy)) - uint64_t(mul64(ey, fx))) & ~int64_t(0xFF);
    };
    int64_t a = cross(ax, ay, bx, by, px, py), b = cross(bx, by, cx, cy, px, py);
    if (a < 0) return b < 0 && cross(cx, cy, ax, ay, px, py) < 0;
    return b >= 0 && cross(cx, cy, ax, ay, px, py) >= 0;
}

// 0x821D8138: a trail of n pieces from (x, y) out in a random direction (15 slots at +0xE38)
void add_trail(EnemyContext& c, int32_t kind, int32_t x, int32_t y, int32_t n) {
    auto& w = c.explosions->trail_raw;
    auto at = [&](int64_t off) -> int32_t* {   // (the original's pieces run on into the next slot)
        int64_t i = (off - 0xE38) / 4;
        return i >= 0 && i < int64_t(w.size()) ? &w[size_t(i)] : nullptr;
    };
    auto put = [&](int64_t off, int32_t v) { if (int32_t* p = at(off)) *p = v; };
    auto get = [&](int64_t off) { int32_t* p = at(off); return p ? *p : 0; };
    for (int64_t s = 0; s < 15; s++) {
        if (get(0xE38 + 4 * s) != -1) continue;
        put(0xE38 + 4 * s, kind);
        int32_t size = kind == 1 ? 30 : kind == 2 ? 100 : 15;
        int64_t head = s * 8 + n;
        put(0xE6C + 8 * head, x >> 8);
        put(0xE70 + 8 * head, y >> 8);
        put(0x1230 + 4 * head, -1);
        int32_t a = rand_below(*c.world, 0x100);
        int32_t cs = core::icos(a), sn = core::isin(a);
        for (int64_t j = int64_t(n) - 2; j >= 0; j--) {   // each one a step on from the one after it
            int64_t m = s * 8 + j + 1;
            int32_t nx = get(0xE6C + 8 * (m + 1));
            put(0xE70 + 8 * m, add(get(0xE70 + 8 * (m + 1)), mul(sn, size) >> 8));
            put(0xE6C + 8 * m, add(nx, mul(cs, size) >> 8));
            put(0x1230 + 4 * m, -1);
        }
        put(0x1450 + 4 * s, n);
        int32_t sh = frames(c, 30) & 63;
        put(0x1414 + 4 * s, sh < 32 ? int32_t(uint32_t(n) << sh) : 0);
        return;
    }
}

// 0x821D82A0: a row of 9 pieces 25 pixels apart, centred on (x, y) (5 slots at +0x148C)
void add_row(EnemyContext& c, int32_t x, int32_t y) {
    auto& w = c.explosions->row_raw;
    auto at = [&](uint32_t off) -> int32_t& { return w[(off - 0x148C) / 4]; };
    static const int32_t kDx[9] = {0, 25, -25, 50, -50, 75, -75, 100, -100};
    for (uint32_t s = 0; s < 5; s++) {
        if (at(0x148C + 0x24 * s) != -1) continue;
        at(0x148C + 0x24 * s) = 2;
        at(0x1540 + 0x48 * s) = x >> 8;
        at(0x1544 + 0x48 * s) = y >> 8;
        at(0x16A8 + 0x24 * s) = 0;
        for (uint32_t m = 1; m < 9; m++) {
            at(0x148C + 0x24 * s + 4 * m) = 1;
            at(0x1544 + 0x48 * s + 8 * m) = at(0x1544 + 0x48 * s);
            at(0x16A8 + 0x24 * s + 4 * m) = -1;
        }
        for (uint32_t m = 1; m < 9; m++) at(0x1540 + 0x48 * s + 8 * m) = add(at(0x1540 + 0x48 * s), kDx[m]);
        at(0x175C + 4 * s) = 0;
        return;
    }
}

// 0x821B0100: put the head at a and aim it (speed 256) at b (params 0, 1)
void head_between(EnemyGroup& g, const int32_t* a, const int32_t* b) {
    g.x[0] = a[0], g.y[0] = a[1];
    g.params[0] = b[0], g.params[1] = b[1];
    int32_t ang = core::iatan2(int32_t(uint32_t(b[0]) - uint32_t(a[0])) >> 8, int32_t(uint32_t(b[1]) - uint32_t(a[1])) >> 8);
    g.speed_x[0] = core::icos(ang);
    g.speed_y[0] = core::isin(ang);
}

namespace {
// boss 0x48's tables (0x82037DF0, 0x82037E68, 0x82037EF0, 0x820383D0)
const int32_t k48In[3][2] = {{0x36E00, 0x15400}, {-0x10B00, -0xCA00}, {0x5D00, -0xA200}};   // [2] = 0x82037E70
const int32_t k48Tour[18][2] = {{0, 0}, {0x5D00, -0xA200}, {0xDF00, -0x2C00}, {0x29200, -0x1800}, {0x2CD00, 0xEA00},
                                {0x1D100, 0xF400}, {0xD500, 0x15900}, {0xD500, 0x12C00}, {0xD500, 0x15900}, {0xD500, 0x12C00},
                                {0xD500, 0x15900}, {-0x6700, 0x6100}, {-0x10200, 0x9A00}, {-0x15700, 0x10800}, {-0x1B400, 0x4B00},
                                {-0x6800, 0x6900}, {0xD500, -0x3700}, {0xD500, -0x3700}};
const int32_t k48Hover[3][2] = {{0xD500, -0x3700}, {0xD500, -0x4100}, {0xD500, -0x2D00}};
const int32_t k48Part[59][2] = {
    {0, 0}, {0, 0x6400}, {-0x1CF00, -0x3000}, {-0x19300, -0x3000}, {-0x12A00, -0x3000}, {-0x11100, -0x3000}, {-0xF900, -0x3000},
    {-0x9700, -0x4E00}, {-0x7900, -0x6100}, {0x1CF00, -0x3000}, {0x19300, -0x3000}, {0x12A00, -0x3000}, {0x11100, -0x3000},
    {0xF900, -0x3000}, {0x9700, -0x4E00}, {0x7900, -0x6100}, {-0x1FF00, 0xC00}, {0x1FF00, 0xC00}, {-0x1F500, 0x3A00},
    {-0x1D300, 0x3A00}, {-0x1B100, 0x3A00}, {-0x19500, 0x3A00}, {-0x17E00, 0x3A00}, {-0x16700, 0x3A00}, {-0x15000, 0x3A00},
    {-0x13000, 0x3A00}, {-0x10E00, 0x3A00}, {-0xC600, 0x3A00}, {0x1F500, 0x3A00}, {0x1D300, 0x3A00}, {0x1B100, 0x3A00},
    {0x19500, 0x3A00}, {0x17E00, 0x3A00}, {0x16700, 0x3A00}, {0x15000, 0x3A00}, {0x13000, 0x3A00}, {0x10E00, 0x3A00},
    {0xC600, 0x3A00}, {-0x1C500, 0x4D00}, {-0x16000, 0x4D00}, {-0xFB00, 0x4D00}, {-0x9600, 0x4D00}, {0x1C500, 0x4D00},
    {0x16000, 0x4D00}, {0xFB00, 0x4D00}, {0x9600, 0x4D00}, {-0x17300, 0x4000}, {0x17300, 0x4000}, {-0xF100, 0x5400},
    {0xF100, 0x5400}, {-0xD700, 0x4400}, {-0xBE00, 0x4400}, {0xD700, 0x4400}, {0xBE00, 0x4400}, {-0x6900, 0x7800},
    {0x6900, 0x7800}, {-0x3900, 0x7D00}, {0x3900, 0x7D00}, {0x200, 0x6B00}};
}  // namespace

// boss 0x48: the mothership. 59 parts on a fixed layout (k48Part): flies a tour (states 0, 1), sheds its
// outer parts in a burst, then hovers (states 2-4) with a core (part 58) that opens and fires a beam
// pushing the player down, launching ships from linked groups (slots 2-7).
void move_48(EnemyContext& c, EnemyGroup& g) {   // 0x8223C440
    auto& p = g.params;
    if (g.x.size() < 59) return;   // (always 59 parts: the original uses them all)
    int32_t& st = g.f_cc[0];
    PlayerGuess& pl = *c.player;
    auto& att = *c.attached;
    auto& mains = *c.groups;
    auto mv = [&] {
        g.x[0] = add(step(c, g.speed_x[0]), g.x[0]);
        g.y[0] = add(step(c, g.speed_y[0]), g.y[0]);
    };
    auto arrive = [&] {
        stop_on(g.speed_x[0], g.x[0], p[0]);
        stop_on(g.speed_y[0], g.y[0], p[1]);
        return g.x[0] == p[0] && g.y[0] == p[1];
    };
    auto place = [&](size_t i) {
        g.x[i] = add(k48Part[i][0], g.x[0]);
        g.y[i] = add(k48Part[i][1], g.y[0]);
    };
    auto release = [&](int32_t k) { if (pl.mode_04 == 3) release_lock(c, 1, g.index_guess, k); };
    auto count_down = [&](size_t i) {   // a part's respawn time, while it is on screen
        if (g.f_ec[i] > 0) {
            g.f_ec[i] = int32_t(uint32_t(g.f_ec[i]) - 1);
            if (g.f_ec[i] == 0) g.hp[i] = g.f_78[i];
        }
    };
    auto group_at = [&](int32_t slot) -> EnemyGroup* {   // a linked main group (the original doesn't check)
        int32_t k = g.slots[size_t(slot)];
        return k >= 0 && k < int32_t(mains.size()) ? &mains[size_t(k)] : nullptr;
    };
    auto due = [&](EnemyGroup& m, bool fast = false) {   // the group's launch timer (fast: half the wait)
        m.f_14 = int32_t(uint32_t(m.f_14) - 1);
        if (m.f_14 != 0) return false;
        m.f_14 = fast ? m.f_10 / 2 : m.f_10;
        return true;
    };
    auto free_one = [&](EnemyGroup& m) {
        for (int32_t k = 0; k < m.count; k++)
            if (m.hp[size_t(k)] == 0) return k;
        return -1;
    };
    auto one_more = [&](EnemyGroup& m) { m.f_08 = std::min(add(m.f_08, 1), m.count); };
    auto tied = [&](int32_t slot) -> EnemyGroup* {   // an attached group hanging off this one
        int32_t k = g.slots[size_t(slot)];
        if (k == -1 || k < 0 || k >= int32_t(att.size())) return nullptr;
        EnemyGroup& a = att[size_t(k)];
        return !a.slots.empty() && g.index_guess == a.slots[0] ? &a : nullptr;
    };
    auto hang = [&](size_t i, bool st3) {   // parts 0x36-0x39 carry attached groups (slots 3, 4)
        bool lo = i < 0x38;
        EnemyGroup* a = tied(lo ? 3 : 4);
        if (!a) return;
        size_t j = i - (lo ? 0x36 : 0x38);
        if (j < a->f_ec.size() && a->f_ec[j] > 0) {
            a->x[j] = g.x[i];
            a->y[j] = add(g.y[i], lo ? 0xA00 : 0x400);
        }
        if (st3 && st == 2) a->f_14 = 0;
    };
    auto launch6 = [&](bool fast) {   // a ship out of the core (slot 6)
        EnemyGroup* m = group_at(6);
        if (!m || !due(*m, fast)) return;
        int32_t k = free_one(*m);
        if (k < 0) return;
        size_t i = size_t(k);
        m->f_cc[i] = 1;
        m->hp[i] = m->f_78[i];
        m->state[i] = rand_below(*c.world, 3);
        m->x[i] = g.x[58];
        m->y[i] = add(g.y[58], 0x1000);
        m->speed_x[i] = add(rand_below(*c.world, 0x781), -0x3C0);
        m->speed_y[i] = 0x300;
        m->f_ec[i] = 0;
        m->score_guess[i] = m->state[i] == 0 ? 10 : m->state[i] == 1 ? 20 : 30;
        one_more(*m);
    };
    auto beam = [&] {   // params 3/4 the beam's far and near ends, params 5 on
        if (frames(c, 900) < g.f_ec[58] && p[5] == 0) {
            p[5] = 1;
            p[3] = p[4] = add(g.y[0], 0x7800);
            play_se(*c.world, 0x75);
            return;
        }
        if (p[5] != 1) return;
        p[3] = std::min(add(p[3], 0x1E00), 0x10E00);
        if (frames(c, 900) < g.f_ec[58]) {
            p[4] = add(g.y[0], 0x7800);
        } else {
            p[4] = std::min(add(p[4], 0x1E00), 0x10E00);
            if (p[4] == 0x10E00) p[5] = 0;
        }
        if (p[5] != 1) return;
        bgm_fade_ms(c, 100);
        if (pl.f_30 != 1) return;
        int32_t x0 = g.x[0], l = add(x0, -0x5000), r = add(x0, 0x5000), top = add(p[4], -0x1E00), bot = add(p[3], 0x1E00);
        if (in_triangle(l, top, r, top, l, bot, pl.pos_x_guess, pl.pos_y_guess) ||
            in_triangle(r, top, r, bot, l, bot, pl.pos_x_guess, pl.pos_y_guess))
            pl.pos_y_guess = add(pl.pos_y_guess, -399);
    };
    auto core = [&](int variant) {   // part 58: open (hp) and shut in turns
        int32_t& e = g.f_ec[58];
        int32_t d = int32_t(uint32_t(e) - 1);
        e = d < 0 ? 0 : d;
        if (e == 0) {
            if (g.hp[58] == 0) {   // it opens; part 1 (the shield) goes
                release(1);
                p[6] = g.hp[1];
                g.hp[1] = 0;
                g.hp[58] = g.f_78[58];
                e = frames(c, variant == 4 ? 0xFD2 : 0x1FA4);
                if (variant == 2) st = 3;
            } else {
                release(0x3A);
                g.hp[58] = 0;
                g.hp[1] = p[6];
                if (variant == 2) e = frames(c, 0x1518);
                else if (variant == 4) e = frames(c, 0xA8C);
                else if (g.f_78[1] / 3 < g.hp[1]) e = frames(c, 0x1518), st = 2;
                else e = frames(c, 0xA8C), st = 4;
            }
        }
        if (variant == 3) {
            if (g.hp[58] > 0 && e <= frames(c, 0x1950)) beam();
            return;
        }
        if (g.hp[58] == 0 && e <= frames(c, variant == 2 ? 0x12FC : 0x97E)) {
            launch6(variant == 4);
            beam();
        }
    };
    auto hover = [&] {   // states 2-4: between three points, part 1 below
        mv();
        if (arrive()) {
            int32_t q = p[2];
            p[2] = core::rem(add(q, 1), 3);
            if (q >= 0 && q < 3 && p[2] >= 0 && p[2] < 3) head_between(g, k48Hover[q], k48Hover[p[2]]);
        }
        g.x[1] = g.x[0];
        g.y[1] = add(g.y[0], 0x6400);
    };

    if (st == 0) {   // flying in
        if (g.f_0c > 0) {
            g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
            bgm_fade_ms(c, 100);
        }
        mv();
        if (arrive()) {
            p[2] = add(p[2], 1);
            if (p[2] < 2) {
                if (p[2] >= 1) head_between(g, k48In[p[2] - 1], k48In[p[2]]);
            } else {
                st = 1;
                p[2] = 0;
                head_between(g, k48In[1], k48In[2]);
                for (int32_t k = 1; k < g.count; k++) {
                    size_t i = size_t(k);
                    if ((k >= 0x26 && k <= 0x31) || (k >= 0x36 && k <= 0x39)) {
                        g.hp[i] = g.f_78[i];
                    } else if (k == 0x3A) {
                        g.hp[i] = g.f_78[i];
                        g.f_ec[i] = frames(c, 0x708);
                    }
                }
                play_se(*c.world, 0x80);
                if (pl.f_1cc == 0) {
                    c.world->se_stop_guess(0x7F);
                    if (c.flag_8256f604_guess == 0) play_se(*c.world, 8);
                }
            }
        }
        for (int32_t k = 1; k < g.count; k++) place(size_t(k));
    } else if (st == 1) {   // the tour
        mv();
        while (pl.f_1e0 > 0) {   // catching up
            mv();
            pl.f_1e0 = int32_t(uint32_t(pl.f_1e0) - 1);
        }
        if (arrive()) {
            p[2] = add(p[2], 1);
            if (p[2] < 16) {
                if (p[2] >= 0) head_between(g, k48Tour[p[2]], k48Tour[p[2] + 1]);
            } else {   // the outer parts burst off
                p[2] = 0;
                st = 2;
                for (int32_t k = 2; k < 0x36; k++) {
                    size_t i = size_t(k);
                    release(k);
                    int32_t x = g.x[i], y = g.y[i];
                    if (g.hp[i] > 0 && x > -0x7800 && x < 0x22300 && y > -0x7800 && y < 0x16800) {
                        int32_t se = -1;
                        if (k >= 0x26 && k <= 0x2D) add_burst(c, 1, x, y, 8), se = 0x7C;
                        else if (k >= 0x2E && k <= 0x31) add_row(c, x, y), se = 0x7C;
                        else if (k >= 0x32 && k <= 0x35) add_ring(c, 1, x, y), se = 0x7A;
                        else if (k >= 0x12 && k <= 0x25) add_trail(c, 1, x, y, 8), se = 0x79;
                        if (se != -1) play_se(*c.world, se);
                    }
                    g.hp[i] = 0;
                    g.f_cc[i] = 1;
                }
            }
        }
        for (int32_t k = 1; k < g.count; k++) {
            size_t i = size_t(k);
            if (k < 0x2E || k > 0x31 || g.f_78[i] / 3 < g.hp[i]) {
                place(i);
            } else {   // a broken one falls
                g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
                g.speed_y[i] = std::min(add(g.speed_y[i], 0x80), 0x500);
            }
            auto on_screen = [&](int32_t x0, int32_t x1) { return g.x[i] >= x0 && g.x[i] <= x1 && g.y[i] >= 0 && g.y[i] <= 0xF000; };
            if ((k >= 2 && k <= 0xF) || (k >= 0x12 && k <= 0x25) || (k >= 0x32 && k <= 0x35)) {
                if (on_screen(0, 0x1AB00)) count_down(i);
            } else if (k == 0x10 || k == 0x11) {
                if (!on_screen(-0x3800, 0x1E300)) continue;
                count_down(i);
                if (g.hp[i] > 0 && k == 0x10 && pl.hold_1bc == 0) {   // the left gun launches (slot 5)
                    EnemyGroup* m = group_at(5);
                    if (!m || !due(*m)) continue;
                    int32_t f = free_one(*m);
                    if (f < 0) continue;
                    size_t j = size_t(f);
                    m->f_cc[j] = 1;
                    m->hp[j] = m->f_78[j];
                    m->x[j] = add(g.x[0x10], -0x3800);
                    m->y[j] = g.y[0x10];
                    m->speed_x[j] = -0x200;
                    m->speed_y[j] = 0;
                    m->f_ec[j] = 0;
                    one_more(*m);
                }
            } else if (k >= 0x26 && k <= 0x2D) {   // the side guns carry an attached group (slot 2)
                EnemyGroup* a = tied(2);
                if (!a) continue;
                int32_t x0 = g.x[0];
                size_t j = size_t((k - 2) & 3);
                if (((x0 > 0xD500 && k < 0x2A) || (x0 < 0xD500 && k > 0x29)) && j < a->f_ec.size() && a->f_ec[j] > 0) {
                    a->x[j] = g.x[i];
                    a->y[j] = add(g.y[i], 0x1000);
                }
            }
        }
    } else if (pl.hold_1bc == 0 && (st == 2 || st == 3 || st == 4)) {
        int variant = st;
        hover();
        if (variant == 3) {
            for (size_t i = 0x3A; i >= 0x36; i--) {
                place(i);
                if (i == 0x3A) core(3);
                else hang(i, true);
            }
        } else {
            for (size_t i = 0x36; i <= 0x3A; i++) {
                place(i);
                if (i == 0x3A) core(variant);
                else if (variant == 4) hang(i, false);
            }
        }
    }
    if (st == 2 || st == 3 || st == 4) {   // all four carriers down: the last stand
        for (size_t i = 0x36; i < 0x3A; i++) {
            if (g.f_cc[i] == 0) break;
            if (i == 0x39) st = 4;
        }
        EnemyGroup* m = group_at(7);   // ships from the sides (slot 7)
        if (!m || !due(*m)) return;
        int32_t k = free_one(*m);
        if (k < 0) return;
        size_t i = size_t(k);
        int32_t r = rand_below(*c.world, 2);
        m->hp[i] = m->f_78[i];
        m->x[i] = r == 0 ? -0x1000 : 0x1BB00;
        m->y[i] = int32_t(uint32_t(add(rand_below(*c.world, 0x79), 0x28)) << 8);
        m->speed_x[i] = r != 0 ? -0x100 : 0x100;
        one_more(*m);
        play_se(*c.world, 0x6D);
    }
}

// 0x8222D7D0: step, but never 0 for a moving speed (the speed itself then)
int32_t step_min1(EnemyContext& c, int32_t speed) {
    int32_t r = step(c, speed);
    return r == 0 && speed != 0 ? speed : r;
}

// 0x821D86B8: a cloud of 9-17 pieces within 40 pixels of (x, y) (2 slots at +0x1CC8, 17 words each)
void add_cloud(EnemyContext& c, int32_t x, int32_t y) {
    auto& w = c.explosions->cloud_raw;
    auto at = [&](uint32_t off) -> int32_t& { return w[(off - 0x1CC8) / 4]; };
    for (uint32_t s = 0; s < 2; s++) {
        if (at(0x1CC8 + 0x44 * s) != -1) continue;
        at(0x1D50 + 0x88 * s) = x >> 8;
        at(0x1D54 + 0x88 * s) = y >> 8;
        at(0x1CC8 + 0x44 * s) = 2;
        at(0x1E60 + 0x44 * s) = -1;
        int32_t n = add(rand_below(*c.world, 9), 9);
        at(0x1EF0 + 4 * s) = n;
        for (int32_t m = 1; m < n; m++) {
            uint32_t i = 17 * s + uint32_t(m);
            at(0x1D50 + 8 * i) = add(add(rand_below(*c.world, 0x51), x >> 8), -0x28);
            at(0x1D54 + 8 * i) = add(add(rand_below(*c.world, 0x51), y >> 8), -0x28);
            at(0x1CC8 + 4 * i) = 1;
            at(0x1E60 + 4 * i) = -1;
        }
        at(0x1EE8 + 4 * s) = 0;
        return;
    }
}

// 0x821D87D8: a wide cloud of 21-41 pieces, 40 pixels across and 20 down (2 slots at +0x1EF8, 41 words)
void add_wide_cloud(EnemyContext& c, int32_t x, int32_t y) {
    auto& w = c.explosions->wide_raw;
    auto at = [&](uint32_t off) -> int32_t& { return w[(off - 0x1EF8) / 4]; };
    for (uint32_t s = 0; s < 2; s++) {
        if (at(0x1EF8 + 0xA4 * s) != -1) continue;
        at(0x2040 + 0x148 * s) = x >> 8;
        at(0x2044 + 0x148 * s) = y >> 8;
        at(0x1EF8 + 0xA4 * s) = 2;
        at(0x22D0 + 0xA4 * s) = -1;
        int32_t n = add(rand_below(*c.world, 0x15), 0x15);
        at(0x2420 + 4 * s) = n;
        for (int32_t m = 1; m < n; m++) {
            uint32_t i = 41 * s + uint32_t(m);
            at(0x2040 + 8 * i) = add(add(rand_below(*c.world, 0x51), x >> 8), -0x28);
            at(0x2044 + 8 * i) = add(add(rand_below(*c.world, 0x29), y >> 8), -0x14);
            at(0x1EF8 + 4 * i) = 1;
            at(0x22D0 + 4 * i) = -1;
        }
        at(0x2418 + 4 * s) = 0;
        return;
    }
}

// 0x8221B7E8: an item drops from (x, y) (6 slots in the player object, when +0x200 is set)
void drop_item(EnemyContext& c, int32_t x, int32_t y) {
    PlayerGuess& pl = *c.player;
    if (pl.items_on_200 == 0) return;
    auto at = [&](uint32_t off) -> int32_t& { return pl.items_raw[(off - 0x124) / 4]; };
    for (uint32_t i = 0; i < 6; i++) {
        if (at(0x124 + 4 * i) != 0) continue;
        at(0x124 + 4 * i) = 1;
        at(0x13C + 8 * i) = x;
        at(0x140 + 8 * i) = y;
        int32_t r = rand_below(*c.world, 2);
        at(0x170 + 8 * i) = 0x100;
        at(0x16C + 8 * i) = r != 0 ? -0x100 : 0x100;
        at(0x19C + 4 * i) = int32_t(uint32_t(rand_below(*c.world, add(frames(c, 90), 1))) << 1);
        return;
    }
}

// 0x82213608: does the stage end here? (not with +0x1CC set; in mode 16, only with at most one other player)
bool stage_may_end(EnemyContext& c) {
    if (c.player->f_1cc != 0) return false;
    return c.game_mode_guess != 16 || c.world->net_few_players_guess();
}

// 0x821D8AF0: the boss is beaten: the stage-end sequence starts at (x, y)
void start_stage_end(EnemyContext& c, int32_t x, int32_t y) {
    ExplosionsGuess& ex = *c.explosions;
    PlayerGuess& pl = *c.player;
    pl.f_1c8 = 1;
    ex.end_raw[0] = 0;
    for (size_t k = 1; k <= 50; k++) ex.end_raw[k] = -1;
    ex.end_raw[51] = x;   // +0x37D8
    ex.end_raw[52] = y;   // +0x37DC
    ex.end_raw[1] = 2;    // +0x3710
    ex.end_3968 = 0;
    ex.end_3c28 = 0;
    pl.f_1f0 = frames(c, 60);
    play_se_at(*c.world, 0x81, x >> 8, y >> 8, 0);
    bgm_fade_ms(c, 100);
    weapons_reset(c);
    for (size_t k = 0; k < 6; k++) pl.items_raw[k] = 0;   // +0x124..+0x138
}

namespace {
// boss 0x4B's tables: path lengths (0x82037F70) and points (0x82038010) per phase (4) and part (10)
const int32_t k4bLen[40] = {3, 3, 3, 3, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2, 0, 0,
                            3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 0, 0, 0};
const int32_t k4bPath[40][3][2] = {
    {{0xD500, 0x6800}, {0x10D00, 0x6800}, {0x10D00, 0x8000}}, {{0xD500, 0x7800}, {0x9D00, 0x7800}, {0x9D00, 0x9000}},
    {{0xD500, 0x9800}, {0xF100, 0x9800}, {0xF100, 0xB000}}, {{0xD500, 0xB800}, {0xB900, 0xB800}, {0xB900, 0xD000}},
    {}, {}, {}, {}, {}, {},
    {{0xD500, 0x6800}, {0x8000, 0x6800}}, {{0xD500, 0x6800}, {0x12A00, 0x6800}}, {{0xD500, 0x8800}, {0x8000, 0x8800}},
    {{0xD500, 0x8800}, {0x12A00, 0x8800}}, {{0xD500, 0xA800}, {0x8000, 0xA800}}, {{0xD500, 0xA800}, {0x12A00, 0xA800}},
    {{0xD500, 0xC800}, {0x8000, 0xC800}}, {{0xD500, 0xC800}, {0x12A00, 0xC800}}, {}, {},
    {{0xE00, 0x3000}, {0xE00, 0x5000}, {0x3900, 0x5000}}, {{0x19C00, 0x3000}, {0x19C00, 0x5000}, {0x17100, 0x5000}},
    {{0xE00, 0x3000}, {0xE00, 0x7000}, {0x3900, 0x7000}}, {{0x19C00, 0x3000}, {0x19C00, 0x7000}, {0x17100, 0x7000}},
    {{0xE00, 0x3000}, {0xE00, 0x9000}, {0x3900, 0x9000}}, {{0x19C00, 0x3000}, {0x19C00, 0x9000}, {0x17100, 0x9000}},
    {{0xE00, 0x3000}, {0xE00, 0xB000}, {0x3900, 0xB000}}, {{0x19C00, 0x3000}, {0x19C00, 0xB000}, {0x17100, 0xB000}},
    {{0xE00, 0x3000}, {0xE00, 0xD000}, {0x3900, 0xD000}}, {{0x19C00, 0x3000}, {0x19C00, 0xD000}, {0x17100, 0xD000}},
    {{0xD500, 0x6000}, {0x17100, 0x6000}, {0x17100, 0x7800}}, {{0xD500, 0x6800}, {0x3900, 0x6800}, {0x3900, 0x8000}},
    {{0xD500, 0x7000}, {0x13800, 0x7000}, {0x13800, 0x8800}}, {{0xD500, 0x7800}, {0x7200, 0x7800}, {0x7200, 0x9000}},
    {{0xD500, 0x8000}, {0xFF00, 0x8000}, {0xFF00, 0x9800}}, {{0xD500, 0x8800}, {0xAB00, 0x8800}, {0xAB00, 0xA000}},
    {{0xD500, 0xC000}}, {}, {}, {}};
// point k of row r (the original reads on past a row's end into the next, and past the table: 0 there)
const int32_t* p4b(int32_t r, int32_t k) {
    static const int32_t kZero[2] = {0, 0};
    int64_t i = int64_t(r) * 3 + k;
    return i >= 0 && i < 120 ? k4bPath[i / 3][i % 3] : kZero;
}
int32_t toward(int32_t from, int32_t to) { return from == to ? 0 : from < to ? 0x400 : -0x400; }
// speeds 0xA00 on the longer axis towards (tx, ty), in proportion on the other
void aim_a00(int32_t tx, int32_t ty, int32_t x, int32_t y, int32_t& sx, int32_t& sy) {
    int32_t dx = absdiff(tx, x), dy = absdiff(ty, y);
    int32_t across = x < tx ? 0xA00 : -0xA00, down = y < ty ? 0xA00 : -0xA00;
    if (dx == dy) sx = across, sy = down;
    else if (dx == 0) sx = 0, sy = down;
    else if (dy == 0) sx = across, sy = 0;
    else if (dy < dx) sx = across, sy = core::div(mul(dy, y < ty ? 0xA00 : -0xA00), dx);
    else sx = core::div(mul(dx, x < tx ? 0xA00 : -0xA00), dy), sy = down;
}
// passed (tx, ty) on the axis it's moving along? then stop there (x first, then y)
void stop_at(int32_t& x, int32_t& y, int32_t& sx, int32_t& sy, int32_t tx, int32_t ty) {
    if ((sx > 0 && x >= tx) || (sx < 0 && x <= tx)) x = tx, sx = 0;
    else if ((sy > 0 && y >= ty) || (sy < 0 && y <= ty)) y = ty, sy = 0;
}
}  // namespace

// boss 0x4B: the last boss. A core (part 0) with 10 parts: in phases (states 2-9) the parts fly
// out along paths and back; at 3/5 of its health it shuts (state 10) and throws parts in turn
// (states 11-17), circles (17, 19), then a last part (state 21-22) sinks and must be pushed up.
void move_4b(EnemyContext& c, EnemyGroup& g) {   // 0x82240DD0
    if (g.x.size() < 11) return;   // (always 11 parts)
    int32_t& st = g.f_cc[0];
    auto& p = g.params;
    PlayerGuess& pl = *c.player;
    auto release = [&](int32_t k) { if (pl.mode_04 == 3) release_lock(c, 1, g.index_guess, k); };
    auto r30 = [&] { return mul(c.world->frame_rate(), 30); };
    auto home = [&](int32_t from, int32_t to) {   // parts back on the core
        for (int32_t i = from; i <= to; i++) {
            size_t k = size_t(i);
            g.x[k] = g.x[0], g.y[k] = g.y[0];
            g.f_ec[k] = 0;
            p[k - 1] = 0;
        }
    };
    auto scatter = [&] {   // parts 1-4 somewhere on the right and the left
        g.x[1] = add(rand_below(*c.world, 0x7001), 0x11C00);
        g.y[1] = add(rand_below(*c.world, 0x2F01), 0x5000);
        g.x[2] = add(rand_below(*c.world, 0x7101), 0x1C00);
        g.y[2] = add(rand_below(*c.world, 0x2F01), 0x6000);
        g.x[3] = add(rand_below(*c.world, 0x7001), 0x11C00);
        g.y[3] = add(rand_below(*c.world, 0x2F01), 0x9000);
        g.x[4] = add(rand_below(*c.world, 0x7101), 0x1C00);
        g.y[4] = add(rand_below(*c.world, 0x2F01), 0xA000);
    };
    auto shut = [&](int32_t next) {   // the core closes
        g.hp[0] = 0;
        st = next;
        add_cloud(c, g.x[0], g.y[0]);
        play_se(*c.world, 0x7A);
    };
    auto last_one = [&](int32_t q, int32_t j) { return (q == 0 && j == 3) || (q == 1 && j == 7) || (q == 2 && j == 9) || (q == 3 && j == 6); };
    auto circle = [&](int32_t d) {   // around (0xD500, 0x7800), radius 0x48
        g.f_14 = int32_t(uint32_t(add(g.f_14, d)) & 0xFF);
        g.x[0] = add(mul(core::icos(add(g.f_14, 0xC0)), 0x48), 0xD500);
        g.y[0] = add(mul(core::isin(add(g.f_14, 0xC0)), 0x48), 0x7800);
    };
    auto aim10 = [&] {   // part 10 heads for part params[4]
        size_t t = size_t(p[4]);
        if (t < g.x.size()) aim_a00(g.x[t], g.y[t], g.x[10], g.y[10], g.speed_x[10], g.speed_y[10]);
    };
    auto shield_wait = [&] { return pl.f_1f8 == 0 ? 0 : frames(c, 300); };
    auto fin = [&] {   // in the phases, at 3/5 of its health: the parts go and the core shuts
        if (st < 2 || st > 9 || g.hp[0] > core::div(mul(g.f_78[0], 3), 5)) return;
        for (int32_t k = 1; k <= 10; k++) {
            size_t i = size_t(k);
            release(k);
            g.f_cc[i] = 0;
            g.hp[i] = 0;
            g.x[i] = g.x[0], g.y[i] = g.y[0];
            g.f_ec[i] = 0;
            p[i - 1] = 0;
        }
        release(0);
        g.f_ec[0] = frames(c, 30000);
        g.f_14 = frames(c, -450);
        p[10] = core::div(mul(g.f_78[0], 3), 5);
        shut(10);
    };

    if (st != 0 && st != 0x17) g.f_0c = core::rem(add(g.f_0c, 1), frames(c, 360));
    if (st == 0) {   // waiting
        int32_t d = add(g.f_0c, -6);
        g.f_0c = d < 0 ? 0 : d;
        if (g.f_0c == 0) {
            st = 1;
            pl.f_1f0 = 2;
            bgm_fade_ms(c, 100);
            play_se(*c.world, 0x80);
        }
    } else if (st == 1) {   // coming down
        g.y[0] = int32_t(uint32_t(g.y[0]) - uint32_t(core::div(0x3C00, r30())));
        if (g.y[0] <= 0x3000) {
            g.hp[0] = g.f_78[0];
            g.y[0] = 0x3000;
            st = 2;
            g.f_08 = 5;
            for (size_t i = 1; i <= 4; i++) {
                g.f_cc[i] = 1;
                g.x[i] = g.x[0], g.y[i] = g.y[0];
                g.f_ec[i] = 0;
                p[i - 1] = 0;
                g.speed_x[i] = toward(g.x[i], k4bPath[i - 1][0][0]);
                g.speed_y[i] = toward(g.y[i], k4bPath[i - 1][0][1]);
            }
        }
    } else if (st == 2 || st == 4 || st == 6 || st == 8) {   // the parts fly out along their paths
        int32_t q = (st - 2) >> 1;
        for (int32_t j = 0; j < 10; j++) {
            size_t i = size_t(j + 1);
            if (g.f_cc[i] != 1) continue;
            int32_t row = q * 10 + j, n = k4bLen[row];
            if (p[size_t(j)] >= n) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            const int32_t* t = p4b(row, p[size_t(j)]);
            int32_t sx = g.speed_x[i], sy = g.speed_y[i];
            if ((sx > 0 && g.x[i] >= t[0]) || (sx < 0 && g.x[i] <= t[0])) g.x[i] = t[0];
            else if ((sy > 0 && g.y[i] >= t[1]) || (sy < 0 && g.y[i] <= t[1])) g.y[i] = t[1];
            else continue;
            p[size_t(j)] = add(p[size_t(j)], 1);   // the next point
            if (p[size_t(j)] < n) {
                const int32_t* u = p4b(row, p[size_t(j)]);
                g.speed_x[i] = toward(g.x[i], u[0]);
                if (g.y[i] != u[1]) {
                    g.speed_y[i] = toward(g.y[i], u[1]);
                    continue;
                }
            } else {
                g.speed_x[i] = 0;
            }
            g.speed_y[i] = 0;
        }
        for (int32_t j = 0; j < 10; j++) {   // all there: they wait 240, then come back
            size_t i = size_t(j + 1);
            if (g.f_cc[i] != 1) continue;
            if (p[size_t(j)] < k4bLen[q * 10 + j]) break;
            if (!last_one(q, j)) continue;
            int32_t k = j + 1;
            for (int32_t m = 1; m <= k; m++) g.f_ec[size_t(m)] = add(g.f_ec[size_t(m)], 1);
            if (g.f_ec[1] == frames(c, 240)) {
                st = add(st, 1);
                for (int32_t m = 1; m <= k; m++) g.hp[size_t(m)] = g.f_78[size_t(m)];
            }
        }
    } else if (st == 3 || st == 5 || st == 7 || st == 9) {   // back along the paths to the core
        int32_t q = (st - 2) >> 1;
        auto back_to = [&](int32_t j, int32_t& tx, int32_t& ty) {
            int32_t s = add(p[size_t(j)], -1);
            if (s >= 0) {
                const int32_t* t = p4b(q * 10 + j, s);
                tx = t[0], ty = t[1];
            } else {
                tx = g.x[0], ty = g.y[0];
            }
        };
        for (int32_t j = 0; j < 10; j++) {
            size_t i = size_t(j + 1);
            if (g.f_cc[i] != 3) continue;
            if (g.x[0] == g.x[i] && g.y[0] == g.y[i]) continue;
            g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
            g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            int32_t tx, ty;
            back_to(j, tx, ty);
            stop_at(g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], tx, ty);
            if (g.speed_x[i] == 0 && g.speed_y[i] == 0) {
                int32_t d = add(p[size_t(j)], -1);
                p[size_t(j)] = d < 0 ? 0 : d;
                back_to(j, tx, ty);
                g.speed_x[i] = toward(g.x[i], tx);
                g.speed_y[i] = toward(g.y[i], ty);
            }
            if (g.x[0] == g.x[i] && g.y[0] == g.y[i]) g.f_cc[i] = 0;
        }
        for (int32_t j = 0; j < 10; j++) {   // all home: the next phase
            if (g.f_cc[size_t(j + 1)] != 0) break;
            int32_t n;
            if (q == 0 && j == 3) n = 9, st = 4;
            else if (q == 1 && j == 7) n = 11, st = 6;
            else if (q == 2 && j == 9) n = 8, st = 8;
            else if (q == 3 && j == 6) n = 5, st = 2;
            else continue;
            g.f_08 = n;
            q = (q + 1) & 3;
            for (int32_t m = 1; m < g.f_08; m++) {
                size_t i = size_t(m);
                g.f_cc[i] = 1;
                g.x[i] = g.x[0], g.y[i] = g.y[0];
                g.f_ec[i] = 0;
                p[i - 1] = 0;
                const int32_t* t = p4b(q * 10 + m - 1, 0);
                g.speed_x[i] = toward(g.x[i], t[0]);
                g.speed_y[i] = toward(g.y[i], t[1]);
            }
        }
    } else if (st == 10 || st == 0x12 || st == 0x14) {   // shut: f_14 a frame onto f_ec[0]
        g.f_ec[0] = add(g.f_ec[0], g.f_14);
        if (g.f_ec[0] <= frames(c, 15000)) {
            g.f_ec[0] = frames(c, 15000);
            g.f_14 = frames(c, 750);
        } else if (g.f_ec[0] >= frames(c, 30000)) {   // open again
            g.f_ec[0] = frames(c, 30000);
            g.hp[0] = p[10];
            if (st == 10) {
                st = 11;
                scatter();
                for (size_t i = 1; i <= 4; i++) g.f_ec[i] = 0, p[i - 1] = 0;
            } else if (st != 0x12) {
                st = 0x15;
                g.x[1] = g.x[0], g.y[1] = g.y[0];
                g.speed_x[1] = g.speed_y[1] = 0;
                g.f_ec[1] = 0;
                g.f_fc[1] = shield_wait();
                play_se(*c.world, 0x76);
            } else {
                st = 0x13;
                g.f_14 = 0;
            }
        }
    } else if (st == 11 || st == 14) {   // parts 1-4 appear in turn, then the chain (5-9) fires
        for (int32_t i = 1; i < 5; i++) {
            size_t k = size_t(i);
            if (g.f_ec[k] < frames(c, 300)) {
                g.f_ec[k] = add(g.f_ec[k], 1);
                break;
            }
            if (i != 4) continue;
            st = add(st, 1);
            for (int32_t m = 5; m < g.count; m++) g.x[size_t(m)] = g.x[0], g.y[size_t(m)] = g.y[0];
            g.f_fc[5] = shield_wait();
            p[4] = 10;
            p[5] = 1;
            aim_a00(g.x[1], g.y[1], g.x[5], g.y[5], g.speed_x[5], g.speed_y[5]);
        }
        for (size_t k = 0; k < 4; k++) p[k] = int32_t(uint32_t(add(core::div(0x1E0, r30()), p[k])) & 0xFF);
    } else if (st == 12 || st == 15) {   // the chain's head (part 5) hits parts 1-4 in turn, then the ship
        g.x[5] = add(step_min1(c, g.speed_x[5]), g.x[5]);
        g.y[5] = add(step_min1(c, g.speed_y[5]), g.y[5]);
        for (size_t k = 0; k < 4; k++) {   // parts 1-4 spin (faster once hit)
            if (g.f_ec[k + 1] <= 0) continue;
            if (g.f_ec[k + 1] < frames(c, 300)) {
                p[k] = int32_t(uint32_t(add(core::div(0x1C20, r30()), p[k])) & 0xFF);
                g.f_ec[k + 1] = add(g.f_ec[k + 1], -1);
            } else {
                p[k] = int32_t(uint32_t(add(core::div(0x1E0, r30()), p[k])) & 0xFF);
            }
        }
        int32_t t = p[5];
        if (t < 5) {
            size_t tt = size_t(t < 0 ? 0 : t);   // (the original reads before the arrays for t < 0)
            stop_at(g.x[5], g.y[5], g.speed_x[5], g.speed_y[5], g.x[tt], g.y[tt]);
            for (int32_t k = 6; k < p[4]; k++) g.x[size_t(k)] = g.x[5], g.y[size_t(k)] = g.y[5];
            if (g.speed_x[5] != 0 || g.speed_y[5] != 0) return fin();
            g.f_ec[tt] = add(g.f_ec[tt], -1);
            p[4] = add(p[4], -1);
            p[5] = add(p[5], 1);
            int32_t tx = pl.x_guess, ty = pl.y_guess;
            if (p[5] < 5) {
                size_t u = size_t(p[5] < 0 ? 0 : p[5]);
                tx = g.x[u], ty = g.y[u];
            }
            aim_a00(tx, ty, g.x[5], g.y[5], g.speed_x[5], g.speed_y[5]);
        } else {
            int32_t x5 = g.x[5], y5 = g.y[5];
            if (x5 >= 0 && x5 <= 0x1AB00 && y5 >= 0 && y5 <= 0xF000) return fin();
            for (size_t k = 1; k <= 4; k++) g.f_ec[k] = 0;   // gone: the tail (part 10) comes after
            st = add(st, 1);
            p[4] = 9;
            aim10();
        }
    } else if (st == 13 || st == 16) {   // the tail (part 10) picks the chain up again
        g.x[10] = add(step_min1(c, g.speed_x[10]), g.x[10]);
        g.y[10] = add(step_min1(c, g.speed_y[10]), g.y[10]);
        size_t t = size_t(p[4] < 0 ? 0 : p[4]);
        if (t < g.x.size()) stop_at(g.x[10], g.y[10], g.speed_x[10], g.speed_y[10], g.x[t], g.y[t]);
        for (int32_t k = 9; k > p[4]; k--) g.x[size_t(k)] = g.x[10], g.y[size_t(k)] = g.y[10];
        if (g.speed_x[10] != 0 || g.speed_y[10] != 0) return fin();
        p[4] = add(p[4], -1);
        if (p[4] != 4) {
            aim10();
        } else if (st != 13) {
            st = 0x11;
            g.f_14 = 0;
        } else {
            st = 14;
            home(1, 10);
            scatter();
        }
    } else if (st == 0x11) {   // circling (clockwise)
        circle(core::div(0x78, r30()));
        if (g.f_14 == 0) {
            int32_t lim = core::div(mul(g.f_78[0], 2), 5);
            if (g.hp[0] <= lim) {
                release(0);
                g.f_ec[0] = frames(c, 30000);
                g.f_14 = -15;
                p[10] = lim;
                shut(0x12);
            } else {
                st = 11;
                home(1, 10);
                scatter();
            }
        }
    } else if (st == 0x13) {   // circling back
        circle(-core::div(0x3C, r30()));
        if (g.f_14 == 0 && g.hp[0] <= 1) {
            release(0);
            g.f_ec[0] = frames(c, 30000);
            g.f_14 = -15;
            p[10] = 0;
            shut(0x14);
        }
    } else if (st == 0x15) {   // the last part waits
        g.f_ec[1] = add(g.f_ec[1], 1);
        if (g.f_ec[1] == frames(c, 0x780)) {
            st = 0x16;
            g.hp[1] = 0x1000;
            g.f_78[1] = 0x1000;
            g.f_ec[2] = frames(c, 900);
            g.f_ec[3] = frames(c, -300);
        }
        bgm_fade_ms(c, 100);
    } else if (st == 0x16) {   // it sinks while its health is low; push it up past the core to win
        if (g.f_ec[1] < frames(c, 0x18D8)) g.f_ec[1] = add(g.f_ec[1], 1);
        int32_t v = std::clamp(core::div(add(g.hp[1], -0x800), 10), -0x80, 0x80);
        g.y[1] = add(step(c, v), g.y[1]);
        g.f_ec[2] = add(g.f_ec[2], -1);
        if (g.f_ec[2] == 0) {   // it heals
            g.f_ec[2] = frames(c, 900);
            g.hp[1] = std::min(add(g.hp[1], 2), g.f_78[1]);
        }
        g.f_ec[3] = add(g.f_ec[3], 1);
        if (core::rem(g.f_ec[3], frames(c, 0xA8C)) == 0) play_se(*c.world, 0x75);
        int32_t up = step(c, g.f_ec[1]);
        if (v < 0 && g.y[1] < int32_t(uint32_t(g.y[0]) - (uint32_t(core::div(up, 2)) << 8))) {
            for (int32_t k = 0; k < g.count; k++) {   // beaten
                g.hp[size_t(k)] = 0;
                release(k);
            }
            g.f_08 = 0;
            c.world->se_stop_guess(0x75);
            add_score(*c.score, 500000);
            if (!stage_may_end(c)) {
                add_wide_cloud(c, g.x[0], g.y[0]);
                if (pl.f_1cc != 0) {
                    for (int k = 0; k < 5; k++) drop_item(c, g.x[0], g.y[0]);
                    pl.f_1d0 = 0;
                }
                free_enemy_group(c, g);
                return;
            }
            st = 0x17;
            start_stage_end(c, g.x[0], g.y[0]);
            bgm_fade_ms(c, 100);
            return fin();
        }
        if (mul(add(up, 0xF0), 0x100) <= g.y[1]) {   // sunk: it waits again
            st = 0x15;
            g.x[1] = g.x[0], g.y[1] = g.y[0];
            g.speed_x[1] = g.speed_y[1] = 0;
            g.f_ec[1] = 0;
            g.f_fc[1] = shield_wait();
            c.world->se_stop_guess(0x75);
            play_se(*c.world, 0x76);
        }
        bgm_fade_ms(c, 100);
    }
    fin();
}

// boss 0x4A: a big ring of 72 parts that grows in, then opens its inner shells (states 7-9 move it)
void move_4a(EnemyContext& c, EnemyGroup& g) {   // 0x82240190
    auto& p = g.params;
    if (g.x.size() < 72) return;   // (always 72 parts; the original writes them all regardless)
    int32_t& st = p[0];
    int32_t cx = p[9], cy = add(p[12] >> 8, p[10]);   // the centre, before this frame's drift
    if (st > 6 && st < 10) {
        p[12] = add(p[11], p[12]);
        p[1] = core::rem(add(p[1], 1), frames(c, 210));
        p[2] = (step(c, add(p[3], 0x100)) + p[2]) & 0xFF;
        int32_t bx = int32_t(uint32_t(cx) << 8), by = int32_t(uint32_t(cy) << 8);
        for (int32_t i = 0; i < 20; i++) {   // the outer ring, every other one turning the other way
            int32_t a = ((i * 0x100) / 20 + ((i & 1) ? -p[2] : p[2]) - 0x40) & 0xFF;
            g.x[size_t(i)] = add(mul(core::icos(a), 0x6D), bx);
            g.y[size_t(i)] = add(mul(core::isin(a), 0x6D), by);
        }
        for (int32_t k = 0; k < 8; k++) {   // the middle ring; every other one also marks 64..67
            int32_t a = int32_t(uint32_t(k * 0x20 - p[2] - 0x40) & 0xFFu);
            size_t i = size_t(20 + k);
            g.x[i] = add(mul(core::icos(a), 0x45), bx);
            g.y[i] = add(mul(core::isin(a), 0x45), by);
            if ((k & 1) == 0) g.x[size_t(64 + k / 2)] = g.x[i] >> 8, g.y[size_t(64 + k / 2)] = g.y[i] >> 8;
        }
        static const int32_t kShell[4] = {0x1C0, 0x100, 0x140, 0x180};
        for (int32_t s = 0; s < 4; s++) {   // four small rings, each round its own point
            int32_t sx = add(mul(core::icos(add(p[2], kShell[s]) & 0xFF), 0x14), bx);
            int32_t sy = add(mul(core::isin(add(p[2], kShell[s]) & 0xFF), 0x14), by);
            for (int32_t k = 0; k < 8; k++) {
                int32_t a = int32_t(uint32_t(k * 0x20 - p[2] - 0x40) & 0xFFu);
                size_t i = size_t(28 + 8 * s + k);
                g.x[i] = add(mul(core::icos(a), 0x14), sx);
                g.y[i] = add(mul(core::isin(a), 0x14), sy);
            }
            g.x[size_t(68 + s)] = sx >> 8;
            g.y[size_t(68 + s)] = sy >> 8;
        }
        if (p[5] == 0) {
            p[4] = (core::div(0x1E00, mul(c.world->frame_rate(), 30)) + p[4]) & 0xFFF;
            if (p[4] == 0) p[5] = 150;
        } else {
            p[5] = int32_t(uint32_t(p[5]) - 1);
        }
        for (size_t i = 60; i < 64; i++) g.x[i] = cx, g.y[i] = cy;
        int32_t y = int32_t(uint32_t(cy) << 8);
        if (y > 0x1E000 || y < -0xF000) {
            drop_linked(c, g);
            return;
        }
    }
    auto& e = g.f_ec;
    auto grow = [&](size_t i, int32_t by, int32_t lim) { e[i] = std::min(add(e[i], by), frames(c, lim)); };
    auto fill = [&](size_t i, int32_t by, int32_t lim, int32_t next) {
        e[i] = add(e[i], by);
        if (e[i] < frames(c, lim)) return;
        e[i] = frames(c, lim);
        st = next;
    };
    switch (st) {
    case 0: fill(60, 2, 600, 1); return;
    case 1: grow(60, 2, 1200); fill(61, 3, 0x348, 2); return;
    case 2: grow(60, 2, 1200); grow(61, 3, 0x690); fill(62, 4, 0x4CE, 3); return;
    case 3: grow(60, 2, 1200); grow(61, 3, 0x690); grow(62, 4, 0x99C); fill(63, 5, 0xCC6, 4); return;
    case 4:
        for (size_t i = 68; i < 72; i++) e[i] = add(e[i], 1);
        if (e[68] == frames(c, 600)) st = 5;
        return;
    case 5: {
        for (size_t i = 64; i < 68; i++) e[i] = add(e[i], 1);
        if (e[64] != frames(c, 0x366)) return;
        st = 6;
        g.f_0c = frames(c, 60);
        int32_t x0 = g.x[0], y0 = g.y[0];
        if (x0 < -0x77FF || x0 > 0x222FF || y0 < -0x77FF || y0 >= 0x16800) return;
        c.player->f_1f0 = 2;   // on screen: the warning
        play_se(*c.world, 0x80);
        return;
    }
    case 6:
        g.f_0c = int32_t(uint32_t(g.f_0c) - 1);
        if (g.f_0c != 0) return;
        st = 7;
        p[3] = 2;
        for (size_t i = 0; i < 28; i++) g.hp[i] = g.f_78[i];
        return;
    case 7:
        for (size_t i = 0; i < 20; i++)
            if (g.hp[i] > 0) return;
        for (size_t i = 28; i < 60; i++) g.hp[i] = g.f_78[i];   // the outer ring gone: the shells open
        st = 8;
        p[7] = 0;
        p[8] = 2;
        return;
    case 8:
    case 9: {
        p[6] = (step(c, add(p[7], 0x1000)) + p[6]) & 0xFFF;
        p[7] = add(p[8], p[7]);
        if (p[7] >= 0x300) {
            p[7] = 0x300;
            if (st == 8) p[8] = -2;
        } else if (p[7] < -0x2FF) {
            p[7] = -0x300;
            if (st == 8) p[8] = 2;
        }
        if (st == 9) return;
        int32_t gone = 0;
        for (size_t i = 28; i < 60; i++) gone += g.hp[i] == 0;
        if (gone > 20) st = 9;
        return;
    }
    default: return;
    }
}

// while player +0x1BC counts down (the formation is held still) most types don't move; these do
bool held_still(const PlayerGuess& pl, int32_t t) {   // 0x8222D830
    if (pl.hold_1bc <= 0) return false;
    if (t < 0x5C) {
        if (t > 0x59) return false;   // 0x5A 0x5B
        if (t > 0x21) {
            if (t < 0x23) return true;    // 0x22
            if (t < 0x27) return false;   // 0x23-0x26
            if (t < 0x48) return true;    // 0x27-0x47
            if (t < 0x4A) return false;   // 0x48 0x49
            return true;                  // 0x4A-0x59
        }
        if (t == 0x21) return false;
        if (t < 0x11) return true;
        if (t < 0x13) return false;   // 0x11 0x12
        if (t == 0x16) return false;
        return t != 0x18;
    }
    if (t < 0x97) return true;
    if (t < 0x99) return false;   // 0x97 0x98
    return t != 0x9D && t != 0xA3 && t != 0xA6 && t != 0xA8;
}

void move_group(EnemyContext& c, EnemyGroup& g) {   // 0x822434B8: the mover for its type
    switch (g.type) {
    case 0x02: move_02(c, g); return;
    case 0x05: move_05(c, g); return;
    case 0x06: move_06(c, g); return;
    case 0x07: move_07(c, g); return;
    case 0x08: move_08(c, g); return;
    case 0x0A: move_0a(c, g); return;
    case 0x0B: move_0b(c, g); return;
    case 0x0C: move_0c(c, g); return;
    case 0x0D: move_0d(c, g); return;
    case 0x0E: move_0e(c, g); return;
    case 0x0F: move_0f(c, g); return;
    case 0x10: move_10(c, g); return;
    case 0x11: case 0x12: move_11(c, g); return;
    case 0x13: case 0x14: move_13(c, g); return;
    case 0x16: move_16(c, g); return;
    case 0x17: move_17(c, g); return;
    case 0x18: move_18(c, g); return;
    case 0x19: move_19(c, g); return;
    case 0x1A: move_1a(c, g); return;
    case 0x1B: move_1b(c, g); return;
    case 0x1C: move_1c(c, g); return;
    case 0x1D: move_1d(c, g); return;
    case 0x1E: case 0x1F: move_1e(c, g); return;
    case 0x20: move_20(c, g); return;
    case 0x21: move_21(c, g); return;
    case 0x22: move_22(c, g); return;
    case 0x23: move_23(c, g); return;
    case 0x24: case 0x25: case 0x26: move_26(c, g); return;
    case 0x27: move_27(c, g); return;
    case 0x28: move_28(c, g); return;
    case 0x29: case 0x2A: move_29(c, g); return;
    case 0x2B: move_2b(c, g); return;
    case 0x2C: move_2c(c, g); return;
    case 0x2D: move_2d(c, g); return;
    case 0x2E: move_2e(c, g); return;
    case 0x32: move_32(c, g); return;
    case 0x33: move_33(c, g); return;
    case 0x34: move_34(c, g); return;
    case 0x35: move_35(c, g); return;
    case 0x36: move_36(c, g); return;
    case 0x37: move_37(c, g); return;
    case 0x38: move_38(c, g); return;
    case 0x3C: move_3c(c, g); return;
    case 0x46: move_46(c, g); return;
    case 0x47: move_47(c, g); return;
    case 0x4B: move_4b(c, g); return;
    case 0x48: move_48(c, g); return;
    case 0x49: move_49(c, g); return;
    case 0x4A: move_4a(c, g); return;
    case 0x50: move_50(c, g); return;
    case 0x5A: move_5a(c, g); return;
    case 0x5B: move_5b(c, g); return;
    default: return;   // 0x03 0x04 0x09 0x15 0x2F-0x31 0x39-0x3B 0x3D-0x45 0x4C-0x4F 0x51-0x59: no mover
    }
}

void move_main_groups(EnemyContext& c) {   // 0x822435C8 (the stage end 0x821DB908 instead, while player +0x1C8 is set)
    PlayerGuess& pl = *c.player;
    if (pl.f_1c8 != 0) return stage_end(c);
    pl.hold_1bc = pl.hold_1bc < 1 ? 0 : pl.hold_1bc - 1;
    for (EnemyGroup& g : *c.groups)
        if (!held_still(pl, g.type)) move_group(c, g);
}

}  // namespace game
