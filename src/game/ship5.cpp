// Ship 5: three groups of four shots (lock-ons words): +0x92C + 4m on (m = 4g + j; the kind: 1 for
// group 0's straight shots, 2-4 by level for the side groups), +0x95C/+0x960 x, y (8m apart), +0x9BC/+0x9C0
// last frame's, +0xA50/+0xA54 the speed, +0xA1C a spin counter. Each group has its own shots left
// (+0xAB0 + 4g) and cooldown (+0xABC + 4g); the side groups fly along the ship's heading (+0x1B8).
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
int32_t T(uint32_t base, int32_t i) { return hit_tables::at(base + 4 * uint32_t(i)); }
}  // namespace

void ship5_fire(EnemyContext& c) {   // 0x8222B0C0's ship 5: one shot for each ready group
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    int32_t rate = c.world->frame_rate();
    bool fast = p.speed_x_20 == 0 && p.speed_y_24 == 0 && p.f_20c != 0;
    for (uint32_t g = 0; g < 3; g++) {
        int32_t& cool = W(0xABC + 4 * g);
        int32_t& left = W(0xAB0 + 4 * g);
        if (cool != 0 || left <= 0) continue;
        for (uint32_t j = 0; j < 4; j++) {
            uint32_t m = 4 * g + j;
            if (W(0x92C + 4 * m) != 0) continue;
            if (g == 0) {
                W(0x92C + 4 * m) = 1;
                W(0xA50 + 8 * m) = 0;
                W(0xA54 + 8 * m) = T(0x82037A20, p.f_28 * 2 + (fast ? 1 : 0));
                W(0x95C + 8 * m) = p.pos_x_guess;
                W(0x960 + 8 * m) = add(p.pos_y_guess, -0x1200);
                W(0x9BC + 8 * m) = p.pos_x_guess;
                W(0x9C0 + 8 * m) = p.pos_y_guess;
            } else {
                W(0x92C + 4 * m) = p.f_28 < 4 ? 2 : p.f_28 > 5 ? 4 : 3;
                int32_t speed = T(0x82037A20, (int32_t(g) * 7 + p.f_28) * 2 + (fast ? 1 : 0));
                W(0xA50 + 8 * m) = mul(core::icos(p.angle_1b8), speed);
                W(0xA54 + 8 * m) = mul(core::isin(p.angle_1b8), speed);
                int32_t x = add(p.pos_x_guess, g == 1 ? -0x1000 : 0x1000);
                W(0x95C + 8 * m) = x;
                W(0x960 + 8 * m) = p.pos_y_guess;
                W(0x9BC + 8 * m) = x;
                W(0x9C0 + 8 * m) = p.pos_y_guess;
                W(0xA1C + 4 * m) = core::div(mul(mul(rate, W(0xA4C)), 30), 30);
                W(0xA4C) = add(W(0xA4C), 1) & 7;
            }
            left = std::max(sub(left, 1), 0);
            cool = core::div(mul(mul(T(0x820379C8, int32_t(g) * 7 + p.f_28), rate), 30), 30);
            lk.fired_11bc = int32_t(uint32_t(add(lk.fired_11bc, 1)) & 0x3FFFFFFF);
            break;
        }
    }
}

void ship5_move(EnemyContext& c) {   // 0x82229C48's ship 5: the shots fly until off screen
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    int32_t rate = c.world->frame_rate();
    for (uint32_t g = 0; g < 3; g++) {
        for (uint32_t j = 0; j < 4; j++) {
            uint32_t m = 4 * g + j;
            if (W(0x92C + 4 * m) == 0) continue;
            int32_t& x = W(0x95C + 8 * m);
            int32_t& y = W(0x960 + 8 * m);
            W(0x9BC + 8 * m) = x;
            W(0x9C0 + 8 * m) = y;
            x = sub(x, core::div(mul(W(0xA50 + 8 * m), 30), mul(rate, 30)));
            y = sub(y, core::div(mul(W(0xA54 + 8 * m), 30), mul(rate, 30)));
            int32_t& spin = W(0xA1C + 4 * m);
            spin = core::rem(add(spin, 1), core::div(mul(rate, 0xF0), 30));
            if (x < -0x2400 || x > 0x1CF00 || y < -0x2400 || y > 0x11400) {
                W(0x92C + 4 * m) = 0;
                int32_t& left = W(0xAB0 + 4 * g);
                left = std::min(add(left, 1), T(0x82037970, p.f_28 + 7 * int32_t(g)));
            }
        }
    }
}
}  // namespace game

namespace game {
// 0x821FC828: a ship-5 shot hit attached group g's enemy k at (x, y) (only the armoured kinds come
// here: the others die where the shot touches them)
void ship5_attached_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y) {
    size_t i = size_t(k);
    bool t24 = g.type == 0x24;
    switch (g.type) {
    case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34: case 0x24: break;
    default: return;
    }
    int32_t h = sub(g.hp[i], 0x1E);
    g.hp[i] = h < 0 ? 0 : h;
    if (g.hp[i] != 0) {
        ricochet(c, x, y);
        return;
    }
    int32_t sc = g.score_guess[i];
    add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
    chain_kill(c);
    add_big_explosion(c, 1, g.x[i], g.y[i]);
    play_se(*c.world, t24 ? 0x7A : 0x79);
    if (t24) bgm_fade_ms(c, 100);
    g.f_cc[i] = 0;
    g.f_08 = std::min(add(g.f_08, 1), g.count);
    if (g.f_08 == g.count && g.slots[0] == -1) free_enemy_group(c, g);
}

// 0x821FA568: a ship-5 shot hit main group g's enemy k at (x, y): ship 0's outcome for 0x1E, and a
// spark where it stands
void ship5_main_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y) {
    if (g.type == 0x21) {   // it speeds up; no spark
        g.params[2] = add(mul(g.params[3], 0x1E), g.params[2]);
        g.f_14 = g.f_10;
        return;
    }
    if (g.type == 0x4B && k == 0) {   // the core wears to 1 at least; no spark when it would go
        if (g.count <= 0) return;
        int32_t h = sub(g.hp[0], 0x1E);
        if (h <= 0) {
            g.hp[0] = 1;
            return;
        }
        g.hp[0] = h;
        ricochet(c, x, y);
        return;
    }
    if (main_hit(c, g, k, false, 0x1E, true)) ricochet(c, x, y);
}
}  // namespace game

namespace game {
void ship5_hits(EnemyContext& c) {   // 0x821FC9F8: each of the 12 shots in turn
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    for (int g = 0; g < 3; g++) {
        for (int j = 0; j < 4; j++) {
            uint32_t m = 4 * uint32_t(g) + uint32_t(j);
            int32_t& on = W(0x92C + 4 * m);
            if (on == 0) continue;
            auto spent = [&] {   // the shot ends; its group has one more to fire
                on = 0;
                int32_t& left = W(0xAB0 + 4 * uint32_t(g));
                left = std::min(add(left, 1), T(0x82033E68, p.f_28 + 7 * g));
            };
            Ship4Hit h;
            if (!ship5_sweep(c, g, j, h)) {
                spent();
                continue;
            }
            if (c.game_mode_guess == 16 && c.world->net_shot_taken_guess(int(m), h.kind, h.dist)) h.kind = -1;
            if (h.kind == -1) continue;
            if (h.kind == 0) ship5_attached_hit(c, (*c.attached)[size_t(h.group)], h.enemy, h.x, h.y);
            else if (h.kind == 1) ship5_main_hit(c, (*c.groups)[size_t(h.group)], h.enemy, h.x, h.y);
            spent();
        }
    }
}
}  // namespace game
