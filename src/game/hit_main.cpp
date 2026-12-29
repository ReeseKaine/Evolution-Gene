// 0x821F3180: what a ship-0 shot does to an enemy of a main group: the damage, and when the enemy is
// gone the score, the chain, the explosion and sound for its type, a revenge shot, and the group's end.
// A hit that leaves the enemy standing (most types) throws a ricochet spark (0x821DD9F0) instead.
#include "core/intmath.h"
#include "game/enemies.h"

namespace game {

using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
}  // namespace

void shot_hit_main(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y) {   // 0x821F3180
    if (main_hit(c, g, k)) ricochet(c, x, y);
}

// the outcome alone: true when the enemy stands and the shot throws a spark (ships 1-8 inline the
// same code and find the spark's place themselves)
bool main_hit(EnemyContext& c, EnemyGroup& g, int32_t k, bool centred, int32_t dmg, bool at_enemy, bool pods7, int32_t part37, bool kill9) {
    PlayerGuess& pl = *c.player;
    ExplosionsGuess& ex = *c.explosions;
    size_t i = size_t(k);
    // ship 5 plays the common kinds' sounds where the enemy is (the bosses' and a few others' in the middle)
    const bool ship5 = at_enemy;
    switch (g.type) {
    case 2: case 5: case 6: case 7: case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x16: case 0x50:
    case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1A: case 0x1B:
    case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20: case 0x24: case 0x25: case 0x26: case 0x27: case 0x28:
    case 0x29: case 0x2A:
        break;
    default:
        at_enemy = false;
        break;
    }
    auto se = [&](int32_t id) {
        if (at_enemy) play_se_at(*c.world, id, g.x[i] >> 8, g.y[i] >> 8, 0);
        else play_se(*c.world, id);
    };
    auto worn = [&](size_t j, int32_t by) {   // hp - by, not below 0: true when gone
        if (kill9) {   // ship 9 (0x821E9660): one hit kills, and the formation holds a while
            g.hp[j] = 0;
            pl.hold_1bc = frames(c, 0x96);
            return true;
        }
        int32_t h = sub(g.hp[j], by);
        g.hp[j] = h < 0 ? 0 : h;
        return g.hp[j] == 0;
    };
    auto reward = [&](size_t j) {   // the score with the chain bonus, and the chain
        int32_t sc = g.score_guess[j];
        add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, sc), 10), sc)));
        chain_kill(c);
    };
    auto plain_reward = [&](size_t j) {   // the bosses: no chain bonus
        add_score(*c.score, int64_t(g.score_guess[j]));
        chain_kill(c);
    };
    auto revenge = [&](size_t j) { revenge_shot(c, g.x[j], g.y[j]); };
    // one down, the revenge shot, and the group's end when it was the last
    auto last_one = [&](size_t j) {
        g.f_08 = sub(g.f_08, 1);
        revenge(j);
        if (g.f_08 == 0) free_enemy_group(c, g);
    };
    // the same, but the group stays unless +0x0C is set
    auto last_one_0c = [&](size_t j) {
        g.f_08 = sub(g.f_08, 1);
        revenge(j);
        if (g.f_08 == 0 && g.f_0c != 0) free_enemy_group(c, g);
    };
    auto last_boss = [&](int32_t at_y) {   // no other main group marked +0x11C left: the stage is clear
        if (g.f_11c == 0) return;
        for (int32_t n = 0; n < kGroupCount; n++) {
            const EnemyGroup& o = (*c.groups)[size_t(n)];
            if (g.index_guess != n && o.type != -1 && o.f_11c != 0) return;
        }
        stage_clear(c, at_y);
    };
    auto drops = [&](int32_t at_x, int32_t at_y) {   // a boss's five items, when they drop
        for (int n = 0; n < 5; n++) drop_item(c, at_x, at_y);
        pl.f_1d0 = 0;
    };
    // a boss dies: the last stage (stage_may_end) begins the stage end in state st; else three bursts,
    // the items, and the group goes
    auto boss_down = [&](size_t j, int32_t st) {
        if (stage_may_end(c)) {
            g.f_cc[0] = st;
            start_stage_end(c, g.x[0], g.y[0]);
            return;
        }
        add_three_bursts(c, g.x[j], g.y[j]);
        if (pl.f_1cc != 0) drops(g.x[j], g.y[j]);
        free_enemy_group(c, g);
    };
    // a boss part breaks: its spark set (n sparks) gets the next free one of 5
    auto sparks = [&](auto& owner, auto& state, int32_t& next, int n, int32_t& slot_param) {
        owner[size_t(next)] = g.index_guess;
        slot_param = next;
        for (int j = 0; j < n; j++) state[size_t(next * n + j)] = -1;
        next = core::rem(add(next, 1), 5);
    };

    switch (g.type) {
    case 2: {   // the classic formation: the explosion by row
        int32_t st = g.state[i];
        if (st > 0x12 && st < 0x16 && g.f_ec[i] <= frames(c, 0xA8C)) return false;
        if (!worn(i, dmg)) break;
        reward(i);
        switch (st) {
        case 1: case 2: case 3:
            add_big_explosion(c, 1, g.x[i], g.y[i]);
            if (centred) se(0x6C);   // (ships 1-8: in the middle)
            else play_se_at(*c.world, 0x6C, g.x[i] >> 8, g.y[i] >> 8, 0);
            break;
        case 4: case 5: case 6: add_rays(c, 0, g.x[i], g.y[i]), se(0x7B); break;
        case 7: case 8: case 9: add_trail(c, 0, g.x[i], g.y[i], 4), se(0x6C); break;
        case 10: case 11: case 12: add_trail(c, 1, g.x[i], g.y[i], 4), se(0x7B); break;
        case 13: case 14: case 15: add_burst(c, 0, g.x[i], g.y[i], 3), se(0x6C); break;
        case 16: case 17: case 18: add_burst(c, 1, g.x[i], g.y[i], 3), se(0x7B); break;
        case 19: case 20: case 21: case 22: case 23: case 24: add_ring(c, 0, g.x[i], g.y[i]), se(0x79); break;
        default: break;
        }
        last_one(i);
        return false;
    }
    case 5:
        if (!worn(i, dmg)) break;
        reward(i);
        if (g.state[i] < 3) add_big_explosion(c, 1, g.x[i], g.y[i]);
        else add_shards(c, 0, g.x[i], g.y[i], 5);
        se(0x6C);
        last_one(i);
        return false;
    case 6:
        if (!worn(i, dmg)) break;
        reward(i);
        if (g.state[i] > 2) add_burst(c, 1, g.x[i], g.y[i], 4), se(0x7B);
        else add_burst(c, 0, g.x[i], g.y[i], 4), se(0x6C);
        last_one(i);
        return false;
    case 7: case 8:
        if (!worn(i, dmg)) break;
        reward(i);
        if (g.state[i] < 3) add_big_explosion(c, 1, g.x[i], g.y[i]), se(0x6C);
        else add_big_explosion(c, 2, g.x[i], g.y[i]), se(0x7B);
        last_one(i);
        return false;
    case 10:
        if (!worn(i, dmg)) break;
        reward(i);
        if (g.state[i] < 3) add_big_explosion(c, 1, g.x[i], g.y[i]), se(0x6C);
        else add_shards(c, 1, g.x[i], g.y[i], 3), se(0x7B);
        last_one(i);
        return false;
    case 0x0B:
        if (!worn(i, dmg)) break;
        reward(i);
        add_row(c, g.x[i], g.y[i]);
        se(0x7C);
        last_boss(g.y[i]);
        last_one(i);
        return false;
    case 0x0C: case 0x0D: case 0x50:
        if (!worn(i, dmg)) break;
        reward(i);
        add_big_explosion(c, 2, g.x[i], g.y[i]);
        se(0x6E);
        drop_item(c, g.x[i], g.y[i]);
        if (g.type == 0x0C) {
            last_one(i);
        } else if (g.type == 0x50) {
            last_one_0c(i);
        } else {   // 0x0D: and the group it carries forgets it
            g.f_08 = sub(g.f_08, 1);
            revenge(i);
            if (g.f_08 != 0) return false;
            int32_t s = g.slots[0];
            if (s >= 0 && s < kGroupCount && (*c.groups)[size_t(s)].index_guess == s) (*c.groups)[size_t(s)].f_0c = -1;
            free_enemy_group(c, g);
        }
        return false;
    case 0x16:
        if (!worn(i, dmg)) break;
        reward(i);
        add_trail(c, 1, g.x[i], g.y[i], 5);
        se(0x7B);
        g.f_08 = sub(g.f_08, 1);
        revenge(i);
        if (g.f_08 != 0) return false;
        if (int32_t s = g.slots[0]; s >= 0 && s < kGroupCount && (*c.groups)[size_t(s)].index_guess == s) (*c.groups)[size_t(s)].f_0c = -1;
        free_enemy_group(c, g);
        return false;
    case 0x0E: case 0x1A: case 0x1B: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14:
    case 0x19: case 0x1C: case 0x1D: case 0x27: case 0x29: case 0x1E: case 0x1F: case 0x20:
    case 0x24: case 0x25: case 0x26: case 0x28: case 0x2A: {
        if (!worn(i, dmg)) break;
        reward(i);
        int32_t t = g.type, px = g.x[i], py = g.y[i];
        if (t == 0x0E || t == 0x1A || t == 0x1B) add_big_explosion(c, 1, px, py), se(0x79);
        else if (t == 0x0F) add_trail(c, 1, px, py, 5), se(0x7A);
        else if (t == 0x10) add_rays(c, 0, px, py), se(0x79);
        else if (t == 0x11 || t == 0x12) add_big_explosion(c, 1, px, py), se(0x7A);
        else if (t == 0x13 || t == 0x14) add_ring(c, 1, px, py), se(0x7B);
        else if (t == 0x19) add_ring(c, 1, px, py), se(0x7A);
        else if (t == 0x1C) add_trail(c, 0, px, py, 4), se(0x7A);
        else if (t == 0x1D || t == 0x27 || t == 0x29) add_big_explosion(c, 2, px, py), se(0x7D);
        else if (t == 0x1E || t == 0x1F) add_burst(c, 1, px, py, 4), se(0x7A);
        else if (t == 0x20) add_burst(c, 1, px, py, 4), se(0x7B);
        else if (t == 0x28 || t == 0x2A) add_row(c, px, py), se(0x7C);
        else add_big_explosion(c, 1, px, py), se(0x78);   // 0x24-0x26
        last_one(i);
        return false;
    }
    case 0x17: case 0x2D: case 0x3C: case 0x2E:
        if (!worn(i, dmg)) break;
        reward(i);
        if (g.type == 0x2E) add_burst(c, 1, g.x[i], g.y[i], 4);
        else add_big_explosion(c, 1, g.x[i], g.y[i]);
        se(0x6C);
        last_one_0c(i);
        return false;
    case 0x18:   // only the head can be hit; the body scatters
        if (k != 0) return false;
        if (!worn(0, dmg)) break;
        reward(0);
        g.f_cc[0] = 3;
        g.f_08 = sub(g.f_08, 1);
        for (int32_t j = 1; j < g.count; j++) {
            g.f_cc[size_t(j)] = 0;
            g.speed_x[size_t(j)] = mul(g.speed_x[size_t(j)], -10);
            g.speed_y[size_t(j)] = mul(g.speed_y[size_t(j)], -10);
        }
        revenge(0);
        return false;
    case 0x21:   // a hit speeds it up
        if (kill9) {   // ship 9: the speed from +0x78, and no spark
            g.params[2] = mul(g.f_78[0], g.params[3]);
            pl.hold_1bc = frames(c, 0x96);
            g.f_14 = -1;
            return false;
        }
        g.params[2] = add(mul(g.params[3], dmg), g.params[2]);
        g.f_14 = g.f_10;
        break;
    case 0x22:   // only the head: the whole chain goes
        if (k != 0) return false;
        if (!worn(0, dmg)) break;
        reward(0);
        add_ring(c, 1, g.x[0], g.y[0]);
        se(0x7B);
        for (int32_t j = 1; j < g.count; j++) add_trail(c, 0, g.x[size_t(j)], g.y[size_t(j)], 5);
        revenge(0);
        free_enemy_group(c, g);
        return false;
    case 0x23: {   // the bomb carrier: arms the bomb
        if (!worn(i, dmg)) break;
        reward(i);
        int32_t r = c.world->frame_rate();
        pl.bomb_1e8 = core::div(mul(g.params[2], 30), mul(r, 30));
        pl.bomb_1ec = frames(c, 600);
        pl.f_1f0 = 2;
        add_diamond(c, g.x[i], g.y[i]);
        se(0x73);
        revenge(i);
        free_enemy_group(c, g);
        bgm_fade_ms(c, 1000);
        return false;
    }
    case 0x2B:
        if (!worn(i, dmg)) break;
        reward(i);
        add_burst(c, 1, g.x[i], g.y[i], 4);
        se(0x7B);
        g.f_08 = sub(g.f_08, 1);
        revenge(i);
        if (g.f_08 != 0 || g.f_0c == 0) return false;
        add_score(*c.score, int64_t(add(core::div(mul(g.score_guess[0], pl.chain_1c4), 10), g.score_guess[0])));
        add_cloud(c, g.x[0], g.y[0]);
        se(0x7A);
        g.f_cc[0] = 1;
        return false;
    case 0x2C: case 0x38: {   // the core takes the rest with it
        if (!worn(i, dmg)) break;
        reward(i);
        bool b38 = g.type == 0x38;
        auto piece = [&](int32_t j) {
            if (b38 || j < 3) add_burst(c, 1, g.x[size_t(j)], g.y[size_t(j)], b38 ? 8 : 5);
            else add_trail(c, 1, g.x[size_t(j)], g.y[size_t(j)], 5);
        };
        if (k == 0) {
            add_big_explosion(c, 1, g.x[0], g.y[0]);
            for (int32_t j = 1; j < g.count; j++) {
                if (g.hp[size_t(j)] <= 0) continue;
                piece(j);
                g.hp[size_t(j)] = 0;
                g.f_08 = sub(g.f_08, 1);
            }
            if (b38) {
                g.f_cc[0] = 2;
                g.speed_x[0] = 0;
                g.speed_y[0] = 0x100;
                sparks(ex.spark10_owner, ex.spark10_state, ex.next_10, 10, g.params[4]);
                se(0x7A);
            } else {
                add_row(c, g.x[0], g.y[0]);
                se(0x7C);
                g.f_08 = sub(g.f_08, 1);
            }
        } else if (b38) {
            g.f_08 = sub(g.f_08, 1);
            add_burst(c, 1, g.x[i], g.y[i], 8);
            se(0x7C);
        } else {
            piece(k);
            se(k < 3 ? 0x7B : 0x7A);
            g.f_08 = sub(g.f_08, 1);
        }
        revenge(i);
        if (!b38 && g.f_08 == 0) free_enemy_group(c, g);
        return false;
    }
    case 0x32:
        if (!worn(i, dmg)) break;
        reward(i);
        g.f_cc[0] = 3;
        g.speed_x[0] >>= 1;
        g.speed_y[0] >>= 1;
        sparks(ex.spark10b_owner, ex.spark10b_state, ex.next_10b, 10, g.params[5]);
        revenge(i);
        return false;
    case 0x33:
        if (!worn(i, dmg)) break;
        reward(i);
        g.f_cc[0] = 2;
        g.params[4] = frames(c, 0x1E0);
        sparks(ex.spark8_owner, ex.spark8_state, ex.next_8, 8, g.params[5]);
        revenge(i);
        return false;
    case 0x34: case 0x35:
        if (!worn(i, dmg)) break;
        reward(i);
        g.f_cc[0] = g.type == 0x34 ? 4 : 3;
        g.params[2] = frames(c, 0x1E0);
        if (g.type == 0x34) sparks(ex.spark16_owner, ex.spark16_state, ex.next_16, 16, g.params[3]);
        else sparks(ex.spark16b_owner, ex.spark16b_state, ex.next_16b, 16, g.params[3]);
        revenge(i);
        return false;
    case 0x36:
        if (k != 0) return false;
        if (!worn(0, dmg)) break;
        reward(0);
        g.f_cc[0] = 4;
        g.speed_x[0] = 0;
        g.speed_y[0] = 0xC0;
        sparks(ex.spark10c_owner, ex.spark10c_state, ex.next_10c, 10, g.params[5]);
        revenge(0);
        return false;
    case 0x37:
        if (k != 0) {   // the ring parts only wear down
            worn(i, pods7 ? 10 : part37 ? part37 : ship5 ? 3 : 2);
            break;
        }
        if (!worn(0, pods7 ? 10 : dmg)) break;
        reward(0);
        add_row(c, g.x[0], g.y[0]);
        last_boss(g.y[0]);
        se(0x7C);
        revenge(0);
        free_enemy_group(c, g);
        return false;
    case 0x46:
        if (!worn(i, dmg)) break;
        plain_reward(i);
        boss_down(i, 9);
        return false;
    case 0x47:
        if (!worn(i, dmg)) break;
        if (k != 0) {   // a part
            reward(i);
            add_trail(c, 1, g.x[i], g.y[i], 5);
            se(0x79);
            g.f_cc[i] = 0;
            g.f_08 = sub(g.f_08, 1);
            revenge(i);
            return false;
        }
        plain_reward(0);
        if (stage_may_end(c)) {
            g.f_cc[0] = 0xD;
            g.f_ec[0] = 0;
            start_stage_end(c, g.x[0], g.y[0]);
            return false;
        }
        add_three_bursts(c, g.x[0], g.y[0]);
        for (size_t b = 0; b < 4; b++) {   // the boxes it set go off
            int32_t& on = pl.f_4c8[4 + 4 * b];
            if (on == 0) continue;
            on = 0;
            add_explosion(c, pl.f_4c8[1 + 4 * b], pl.f_4c8[2 + 4 * b]);
        }
        if (pl.f_1cc != 0) drops(g.x[0], g.y[0]);
        if (!pods7) {   // (ship 7's pods leave what it holds)
            if (int32_t s = g.slots[3]; s >= 0 && s < kGroupCount) free_enemy_group(c, (*c.groups)[size_t(s)]);
            if (int32_t s = g.slots[1]; s >= 0 && s < kAttachedCount) free_enemy_group(c, (*c.attached)[size_t(s)]);
        }
        free_enemy_group(c, g);
        return false;
    case 0x48: {
        if (k == 0 || k == 0x3A) return false;
        if (!worn(i, dmg)) break;
        if (k == 1) {   // the core
            plain_reward(1);
            boss_down(1, 5);
            return false;
        }
        auto lasting = [&] { g.f_ec[i] = frames(c, 0xE10); };
        if (k >= 2 && k <= 0xF) {
            reward(i), add_ring(c, 1, g.x[i], g.y[i]), se(0x7A), lasting();
        } else if (k == 0x10 || k == 0x11 || (k > 0x2D && k < 0x32)) {
            reward(i), g.f_cc[i] = 1, add_row(c, g.x[i], g.y[i]), se(0x7C);
        } else if (k > 0x11 && k < 0x26) {
            reward(i), add_trail(c, 1, g.x[i], g.y[i], 8), se(0x79), lasting();
        } else if (k > 0x25 && k < 0x2E) {
            reward(i), g.f_cc[i] = 1, add_burst(c, 1, g.x[i], g.y[i], 8), se(0x7C);
        } else if (k > 0x31 && k < 0x36) {
            reward(i), add_ring(c, 1, g.x[i], g.y[i]), se(0x7A), lasting();
        } else if (k >= 0x36 && k <= 0x39) {
            reward(i), g.f_cc[i] = 1, add_burst(c, 1, g.x[i], g.y[i], 8), se(0x7A);
        } else {
            return false;
        }
        revenge(i);
        return false;
    }
    case 0x49:
        if (k != 0) return false;
        if (!worn(0, dmg)) break;
        plain_reward(0);
        boss_down(0, 0x1A);
        return false;
    case 0x4A: {
        bool gone = worn(i, dmg);
        g.f_78[i] = g.hp[i];
        if (!gone) break;
        g.f_08 = sub(g.f_08, 1);
        if (k >= 0 && k <= 0x13) {
            reward(i);
            add_burst(c, 1, g.x[i], g.y[i], 4);
            se(0x79);
            bool any = false;
            for (size_t j = 0; j < 20 && !any; j++) any = g.hp[j] > 0;
            if (!any) bgm_fade_ms(c, 500);
        } else if (k >= 0x14 && k <= 0x1B) {
            reward(i), add_star(c, g.x[i], g.y[i]);
            if (ship5) play_se_at(*c.world, 0x7A, g.x[i] >> 8, g.y[i], 0);   // (y not scaled: as the original)
            else se(0x7A);
        } else if (k >= 0x1C && k <= 0x3B) {
            reward(i), add_big_explosion(c, 2, g.x[i], g.y[i]), se(0x7C);
        }
        if (g.f_08 != 0) {
            revenge(i);
            return false;
        }
        add_score(*c.score, 300000);
        chain_kill(c);
        if (stage_may_end(c)) {
            g.params[0] = 10;
            start_stage_end(c, 0xD500, 0x7800);
            return false;
        }
        add_three_bursts(c, int32_t(uint32_t(g.params[9]) << 8), add(int32_t(uint32_t(g.params[10]) << 8), g.params[12]));
        if (pl.f_1cc != 0) drops(0xD500, 0x7800);
        free_enemy_group(c, g);
        return false;
    }
    case 0x4B: {
        if (g.count <= k) return false;
        int32_t st = g.f_cc[0];
        if (kill9) {   // ship 9: the arms go further down first (0xD800), every part just ends
            if (g.hp[i] <= 0) return false;
            if (k != 0 && (st == 0x15 || st == 0x16) && g.hp[i] == 0x1000) {
                int32_t r = c.world->frame_rate();
                if (add(mul(core::div(mul(g.f_ec[1], 30), mul(r, 30)), 0x100), g.y[i]) < 0xD800) return false;
            }
            worn(i, dmg);
            if (k != 0 && st > 1 && st < 10) {
                g.f_08 = sub(g.f_08, 1);
                add_big_explosion(c, 1, g.x[i], g.y[i]);
                revenge(i);
                se(0x79);
                g.f_cc[i] = 3;
                g.f_ec[i] = 0;
            }
            return false;
        }
        if (k != 0 && (st == 0x15 || st == 0x16) && g.hp[i] == 0x1000) {
            int32_t r = c.world->frame_rate();
            if (add(mul(core::div(mul(g.f_ec[1], 30), mul(r, 30)), 0x100), g.y[i]) < 0xC800) return false;
        }
        if (worn(i, dmg)) {
            if (k == 0) {
                g.hp[0] = 1;
                break;
            }
            if (st >= 2 && st <= 9) {
                g.f_08 = sub(g.f_08, 1);
                add_big_explosion(c, 1, g.x[i], g.y[i]);
                se(0x79);
                g.f_cc[i] = 3;
                g.f_ec[i] = 0;
                revenge(i);
            } else if (st == 0x15 || st == 0x16) {
                g.hp[1] = 1;
            }
            return false;
        }
        if (k != 0 && (st < 2 || st > 9)) return false;
        break;
    }
    default:
        return false;
    }
    return true;
}

}  // namespace game
