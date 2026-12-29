// The ship dispatcher (0x821DE040) and the bomb (0x821D4320): the bomb carrier's kill (type 0x23) arms
// the player's bomb (+0x1E8 its power, +0x1EC frames); each of those frames the bomb wears down every enemy
// on the screen by the power and kills what it brings to 0, with the score, the chain and the explosions
// a shot kill would give.
#include "core/intmath.h"
#include "game/enemies.h"

#include <algorithm>

namespace game {

using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }

struct Bomb {
    EnemyContext& c;
    PlayerGuess& pl;
    ExplosionsGuess& ex;
    int32_t power;

    void se(int32_t id) { play_se(*c.world, id); }
    void reward(EnemyGroup& g, size_t j) {   // the score with the chain bonus, and the chain
        int32_t sc = g.score_guess[j];
        add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, sc), 10), sc)));
        chain_kill(c);
    }
    void plain_reward(EnemyGroup& g, size_t j) {
        add_score(*c.score, int64_t(g.score_guess[j]));
        chain_kill(c);
    }
    static bool worn(int32_t& hp, int32_t by) {   // hp - by, not below 0: true when gone
        int32_t h = sub(hp, by);
        hp = h < 0 ? 0 : h;
        return hp == 0;
    }
    static bool on_screen(const EnemyGroup& g, size_t j) {
        return g.x[j] >= 0 && g.x[j] <= 0x1AB00 && g.y[j] >= 0 && g.y[j] <= 0xF000;
    }
    static bool in_play(const EnemyGroup& g, size_t j) { return g.hp[j] > 0 && on_screen(g, j); }
    void release(int32_t kind, int32_t gi, int32_t j) {   // the lock-on ship lets go of it
        if (pl.mode_04 == 3) release_lock(c, kind, gi, j);
    }
    void last_boss(EnemyGroup& g, int32_t at_y) {   // as in shot_hit_main: no other marked group left
        if (g.f_11c == 0) return;
        for (int32_t n = 0; n < kGroupCount; n++) {
            const EnemyGroup& o = (*c.groups)[size_t(n)];
            if (g.index_guess != n && o.type != -1 && o.f_11c != 0) return;
        }
        stage_clear(c, at_y);
    }
    // a boss's death in the bomb: three bursts at its first enemy, the items, and it goes
    void boss_gone(EnemyGroup& g) {
        add_three_bursts(c, g.x[0], g.y[0]);
        if (pl.f_1cc != 0) {
            for (int n = 0; n < 5; n++) drop_item(c, g.x[0], g.y[0]);
            pl.f_1d0 = 0;
        }
        free_enemy_group(c, g);
    }
    template <class A, class B>
    void sparks(EnemyGroup& g, A& owner, B& state, int32_t& next, int n, int32_t& slot_param) {
        owner[size_t(next)] = g.index_guess;
        slot_param = next;
        for (int j = 0; j < n; j++) state[size_t(next * n + j)] = -1;
        next = core::rem(add(next, 1), 5);
    }

    void attached(EnemyGroup& g, int32_t gi);
    void main_group(EnemyGroup& g, int32_t gi);
    bool main_many(EnemyGroup& g, int32_t gi, size_t j);   // the formation-like types: true when g went
    void main_one(EnemyGroup& g, int32_t gi);              // the single-enemy types
};

void Bomb::attached(EnemyGroup& g, int32_t gi) {
    auto up = [&] { g.f_08 = std::min(add(g.f_08, 1), g.count); };
    auto done = [&] { return g.f_08 == g.count && g.slots[0] == -1; };
    int32_t t = g.type;
    switch (t) {
    case 0: case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (g.f_cc[k] == -1) continue;
            reward(g, k);
            add_big_explosion(c, 0, g.x[k], g.y[k]);
            se(0x77);
            g.f_cc[k] = -1;
            up();
            if (t == 3 || t == 5 || done()) return free_enemy_group(c, g);
        }
        return;
    case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
    case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
    case 0x1E: case 0x32: case 0x22: case 0x2E: case 0x35:
    case 0x14: case 0x15: case 0x28: case 0x2D:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (g.f_cc[k] == 0) continue;
            reward(g, k);
            if (t == 0x14 || t == 0x15 || t == 0x28 || t == 0x2D) release(0, gi, j);
            add_big_explosion(c, 0, g.x[k], g.y[k]);
            se(0x77);
            g.f_cc[k] = 0;
            up();
            if (t != 0x36 && done()) return free_enemy_group(c, g);
        }
        return;
    case 9: case 0x0E: case 0x17: case 0x25: case 0x26: case 0x2F: {   // gone without a score
        for (int32_t j = 0; j < g.count; j++)
            if (g.f_cc[size_t(j)] != 0) g.f_cc[size_t(j)] = 0, up();
        if (g.f_08 != g.count) return;
        int32_t s = g.slots[0];
        if (t == 0x26 || t == 0x2F) {
            if (s == -1) free_enemy_group(c, g);
            return;
        }
        // (kept while its main group still holds it)
        if (s != -1 && s >= 0 && s < kGroupCount && (*c.groups)[size_t(s)].slots[0] == g.index_guess) return;
        free_enemy_group(c, g);
        return;
    }
    case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (g.hp[k] <= 0 || !worn(g.hp[k], power)) continue;
            reward(g, k);
            add_big_explosion(c, 1, g.x[k], g.y[k]);
            se(0x77);
            g.f_cc[k] = 0;
            up();
            if (done()) free_enemy_group(c, g);   // (its count is 0 now: the loop ends)
        }
        return;
    case 0x24:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (g.f_cc[k] == 0 || !worn(g.hp[k], power)) continue;
            reward(g, k);
            add_big_explosion(c, 1, g.x[k], g.y[k]);
            se(0x7A);
            bgm_fade_ms(c, 100);
            g.f_cc[k] = 0;
            up();
            if (done()) return free_enemy_group(c, g);
        }
        return;
    case 0x2A: case 0x2B: case 0x2C:
        for (int32_t j = 0; j < g.count; j++) {
            g.f_cc[size_t(j)] = 0;
            up();
            if (done()) free_enemy_group(c, g);
        }
        return;
    default:
        return;
    }
}

// types 2, 5-8, 10, 0x17, 0x2D, 0x2E, 0x3C: enemy j
bool Bomb::main_many(EnemyGroup& g, int32_t gi, size_t j) {
    int32_t t = g.type;
    if (!in_play(g, j)) return false;
    auto resting = [&] { return (g.f_cc[j] == 0 && g.f_ec[j] > 2) || g.f_cc[j] == 2; };
    if ((t == 10 || t == 0x2E) && resting()) return false;
    int32_t st = g.state[j];
    bool scored = (t == 2 && (st < 0x13 || st > 0x15 || frames(c, 0xA8C) < g.f_ec[j])) ||
                  t == 5 || t == 6 || t == 7 || t == 8 || t == 10;
    int32_t x = g.x[j], y = g.y[j];
    if (scored) {
        if (!worn(g.hp[j], power)) return false;
        reward(g, j);
        bool far = st > 2;
        switch (t) {
        case 5: far ? add_shards(c, 0, x, y, 5) : add_big_explosion(c, 1, x, y); se(0x6C); break;
        case 6: far ? (add_burst(c, 1, x, y, 4), se(0x7B)) : (add_burst(c, 0, x, y, 4), se(0x6C)); break;
        case 7: case 8: far ? (add_big_explosion(c, 2, x, y), se(0x7B)) : (add_big_explosion(c, 1, x, y), se(0x6C)); break;
        case 10: far ? (add_shards(c, 1, x, y, 3), se(0x7B)) : (add_big_explosion(c, 1, x, y), se(0x6C)); break;
        default:   // 2: by row
            switch (st) {
            case 1: case 2: case 3: add_big_explosion(c, 1, x, y), se(0x6C); break;
            case 4: case 5: case 6: add_rays(c, 0, x, y), se(0x7B); break;
            case 7: case 8: case 9: add_trail(c, 0, x, y, 4), se(0x6C); break;
            case 10: case 11: case 12: add_trail(c, 1, x, y, 4), se(0x7B); break;
            case 13: case 14: case 15: add_burst(c, 0, x, y, 3), se(0x6C); break;
            case 16: case 17: case 18: add_burst(c, 1, x, y, 3), se(0x7B); break;
            case 19: case 20: case 21: case 22: case 23: case 24: add_ring(c, 0, x, y), se(0x79); break;
            default: break;
            }
        }
        release(1, gi, int32_t(j));
        g.f_08 = sub(g.f_08, 1);
        if (g.f_08 != 0) return false;
        free_enemy_group(c, g);
        return true;
    }
    if (t != 0x2D && t != 0x17 && t != 0x3C && t != 0x2E) return false;
    if (!worn(g.hp[j], power)) return false;   // (no score for these)
    if (t == 0x2E) add_burst(c, 1, x, y, 4);
    else add_big_explosion(c, 1, x, y);
    se(0x6C);
    release(1, gi, int32_t(j));
    g.f_08 = sub(g.f_08, 1);
    if (g.f_08 != 0 || g.f_0c == 0) return false;
    free_enemy_group(c, g);
    return true;
}

// types 0x0B, 0x0E-0x14, 0x19, 0x1C, 0x1D, 0x20, 0x26-0x2A: enemy 0 only
void Bomb::main_one(EnemyGroup& g, int32_t gi) {
    int32_t t = g.type, cc = g.f_cc[0];
    if (!in_play(g, 0)) return;
    if (t == 0x0B && cc != 1 && cc != 3) return;
    if (t == 0x0F && cc == 1) return;
    if (t == 0x19 && cc == 0 && frames(c, 0x5A) <= g.f_ec[0]) return;
    if ((t == 0x1C || t == 0x1D || t == 0x20 || t == 0x28 || t == 0x29 || t == 0x2A) && cc == 0) return;
    if (!worn(g.hp[0], power)) return;
    reward(g, 0);
    int32_t x = g.x[0], y = g.y[0];
    switch (t) {
    case 0x0B: add_row(c, x, y), se(0x7C), last_boss(g, y); break;
    case 0x0E: add_big_explosion(c, 1, x, y), se(0x79); break;
    case 0x0F: add_trail(c, 1, x, y, 5), se(0x7A); break;
    case 0x10: add_rays(c, 0, x, y), se(0x79); break;
    case 0x11: case 0x12: add_big_explosion(c, 1, x, y), se(0x7A); break;
    case 0x13: case 0x14: add_ring(c, 1, x, y), se(0x7B); break;
    case 0x19: add_ring(c, 1, x, y), se(0x7A); break;
    case 0x1C: add_trail(c, 0, x, y, 4), se(0x7A); break;
    case 0x1D: case 0x27: case 0x29: add_big_explosion(c, 2, x, y), se(0x7D); break;
    case 0x20: add_burst(c, 1, x, y, 4), se(0x7B); break;
    case 0x26: add_big_explosion(c, 1, x, y), se(0x78); break;
    case 0x28: case 0x2A: add_row(c, x, y), se(0x7C); break;
    default: break;
    }
    release(1, gi, 0);
    g.f_08 = sub(g.f_08, 1);
    if (g.f_08 == 0) free_enemy_group(c, g);
}

void Bomb::main_group(EnemyGroup& g, int32_t gi) {
    int32_t t = g.type;
    switch (t) {
    case 2: case 5: case 6: case 7: case 8: case 10: case 0x17: case 0x2D: case 0x2E: case 0x3C:
        for (int32_t j = 0; j < g.count; j++)
            if (main_many(g, gi, size_t(j))) return;
        return;
    case 0x0B: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1C:
    case 0x1D: case 0x20: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A:
        return main_one(g, gi);
    case 0x0C: case 0x0D: case 0x16: case 0x50:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            reward(g, k);
            if (t == 0x16) {
                add_trail(c, 1, g.x[k], g.y[k], 5), se(0x7B);
            } else {
                add_big_explosion(c, 2, g.x[k], g.y[k]);
                se(0x6E);
                drop_item(c, g.x[k], g.y[k]);
            }
            release(1, gi, j);
            g.f_08 = sub(g.f_08, 1);
            if (g.f_08 != 0) continue;
            int32_t s = g.slots[0];
            if ((t == 0x0D || t == 0x16) && s >= 0 && s < kGroupCount && (*c.groups)[size_t(s)].index_guess == s) {
                (*c.groups)[size_t(s)].f_0c = -1;
                free_enemy_group(c, g);
            } else if (t != 0x50 || g.f_0c != 0) {
                free_enemy_group(c, g);
            }
            return;
        }
        return;
    case 0x18:   // the head: no score; the body scatters
        if (!in_play(g, 0) || !worn(g.hp[0], power)) return;
        release(1, gi, 0);
        g.f_cc[0] = 3;
        g.f_08 = sub(g.f_08, 1);
        for (int32_t j = 1; j < g.count; j++) {
            g.f_cc[size_t(j)] = 0;
            g.speed_x[size_t(j)] = mul(g.speed_x[size_t(j)], -10);
            g.speed_y[size_t(j)] = mul(g.speed_y[size_t(j)], -10);
        }
        return;
    case 0x1A: case 0x1B: case 0x1E: case 0x1F: case 0x24: case 0x25: {
        if (t == 0x1A || t == 0x1B) {
            if (g.f_cc[0] == 0 && g.f_ec[0] >= frames(c, 0x5A)) return;
        } else if ((t == 0x1E || t == 0x1F) && g.params[5] >= 0x3E9) {
            return;
        }
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            reward(g, 0);   // (enemy 0's score for each)
            if (t == 0x24 || t == 0x25) add_big_explosion(c, 1, g.x[k], g.y[k]), se(0x78);
            else if (t == 0x1A || t == 0x1B) add_big_explosion(c, 1, g.x[k], g.y[k]), se(0x79);
            else add_burst(c, 1, g.x[k], g.y[k], 4), se(0x7A);
            release(1, gi, j);
            g.f_08 = sub(g.f_08, 1);
            if (g.f_08 == 0) return free_enemy_group(c, g);
        }
        return;
    }
    case 0x21:   // speeds up by the power
        if (!in_play(g, 0)) return;
        g.params[2] = add(mul(g.params[3], power), g.params[2]);
        g.f_14 = g.f_10;
        return;
    case 0x22:   // (the original's screen test can never fail: only +0xCC matters)
        if (g.f_cc[0] == 0) return;
        if (!worn(g.hp[0], power)) return;
        reward(g, 0);
        add_ring(c, 1, g.x[0], g.y[0]);
        se(0x7B);
        release(1, gi, 0);
        for (int32_t j = 1; j < g.count; j++) add_trail(c, 0, g.x[size_t(j)], g.y[size_t(j)], 5);
        free_enemy_group(c, g);
        return;
    case 0x23:   // the bomb carrier itself: arms the bomb again
        if (!in_play(g, 0) || !worn(g.hp[0], power)) return;
        reward(g, 0);
        release(1, gi, 0);
        pl.bomb_1e8 = core::div(mul(g.params[2], 30), mul(c.world->frame_rate(), 30));
        pl.f_1f0 = 2;
        pl.bomb_1ec = frames(c, 600);
        add_diamond(c, g.x[0], g.y[0]);
        se(0x73);
        free_enemy_group(c, g);
        bgm_fade_ms(c, 1000);
        return;
    case 0x2B:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            reward(g, k);
            add_burst(c, 1, g.x[k], g.y[k], 4);
            se(0x7B);
            release(1, gi, j);
            g.f_08 = sub(g.f_08, 1);
            if (g.f_08 == 0 && g.f_0c != 0) {
                add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, g.score_guess[0]), 10), g.score_guess[0])));
                add_cloud(c, g.x[0], g.y[0]);
                se(0x7A);
                g.f_cc[0] = 1;
            }
        }
        return;
    case 0x2C:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            reward(g, k);
            release(1, gi, j);
            auto piece = [&](int32_t m) {
                if (m < 3) add_burst(c, 1, g.x[size_t(m)], g.y[size_t(m)], 5);
                else add_trail(c, 1, g.x[size_t(m)], g.y[size_t(m)], 5);
            };
            if (j == 0) {   // the core takes the rest
                add_big_explosion(c, 1, g.x[0], g.y[0]);
                for (int32_t m = 1; m < g.count; m++) {
                    if (g.hp[size_t(m)] <= 0) continue;
                    piece(m);
                    release(1, gi, m);
                    g.hp[size_t(m)] = 0;
                    g.f_08 = sub(g.f_08, 1);
                }
                add_row(c, g.x[0], g.y[0]);
                se(0x7C);
            } else {
                piece(j);
                se(j < 3 ? 0x7B : 0x7A);
            }
            g.f_08 = sub(g.f_08, 1);
            if (g.f_08 == 0) free_enemy_group(c, g);   // (its count is 0 now: the loop ends)
        }
        return;
    case 0x32: case 0x33: case 0x34: case 0x35: case 0x36:
        if (!in_play(g, 0) || (t != 0x35 && g.f_cc[0] == 0) || !worn(g.hp[0], power)) return;
        reward(g, 0);
        release(1, gi, 0);
        if (t == 0x32) {
            g.f_cc[0] = 3;
            g.speed_x[0] >>= 1;
            g.speed_y[0] >>= 1;
            sparks(g, ex.spark10b_owner, ex.spark10b_state, ex.next_10b, 10, g.params[5]);
        } else if (t == 0x33) {
            g.f_cc[0] = 2;
            g.params[4] = frames(c, 0x1E0);
            sparks(g, ex.spark8_owner, ex.spark8_state, ex.next_8, 8, g.params[5]);
        } else if (t == 0x34 || t == 0x35) {
            g.f_cc[0] = t == 0x34 ? 4 : 3;
            g.params[2] = frames(c, 0x1E0);
            if (t == 0x34) sparks(g, ex.spark16_owner, ex.spark16_state, ex.next_16, 16, g.params[3]);
            else sparks(g, ex.spark16b_owner, ex.spark16b_state, ex.next_16b, 16, g.params[3]);
        } else {
            g.f_cc[0] = 4;
            g.speed_x[0] = 0;
            g.speed_y[0] = 0xC0;
            sparks(g, ex.spark10c_owner, ex.spark10c_state, ex.next_10c, 10, g.params[5]);
        }
        return;
    case 0x37:
        if (g.f_cc[0] == 3) {   // the ring (enemy 10) wears a tenth as fast
            if (!in_play(g, 10)) return;
            int32_t by = std::max(power / 10, 1);
            g.hp[10] = g.hp[10] <= by ? 0 : g.hp[10] - by;
            if (g.hp[10] == 0) release(1, gi, 10);
        } else if (g.f_cc[0] == 4) {
            if (!in_play(g, 0) || !worn(g.hp[0], power)) return;
            reward(g, 0);
            release(1, gi, 0);
            add_row(c, g.x[0], g.y[0]);
            last_boss(g, g.y[0]);
            se(0x7C);
            free_enemy_group(c, g);
        }
        return;
    case 0x38:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            reward(g, k);
            release(1, gi, j);
            if (j == 0) {
                add_big_explosion(c, 1, g.x[0], g.y[0]);
                for (int32_t m = 1; m < g.count; m++) {
                    if (g.hp[size_t(m)] <= 0) continue;
                    release(1, gi, m);
                    add_burst(c, 1, g.x[size_t(m)], g.y[size_t(m)], 8);
                    g.hp[size_t(m)] = 0;
                    g.f_08 = sub(g.f_08, 1);
                }
                g.f_cc[0] = 2;
                g.speed_x[0] = 0;
                g.speed_y[0] = 0x100;
                sparks(g, ex.spark10_owner, ex.spark10_state, ex.next_10, 10, g.params[4]);
                se(0x7A);
            } else {
                g.f_08 = sub(g.f_08, 1);
                add_burst(c, 1, g.x[k], g.y[k], 8);
                se(0x7C);
            }
        }
        return;
    case 0x46: case 0x49:
        if (!in_play(g, 0) || !worn(g.hp[0], power)) return;
        plain_reward(g, 0);
        release(1, gi, 0);
        if (stage_may_end(c)) {
            g.f_cc[0] = t == 0x46 ? 9 : 0x1A;
            start_stage_end(c, g.x[0], g.y[0]);
            return;
        }
        return boss_gone(g);
    case 0x47:
        for (int32_t j = 0; j < g.count; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            release(1, gi, j);
            if (j != 0) {   // a part
                reward(g, k);
                add_trail(c, 1, g.x[k], g.y[k], 5);
                se(0x79);
                g.f_cc[k] = 0;
                g.f_08 = sub(g.f_08, 1);
                continue;
            }
            plain_reward(g, 0);
            if (stage_may_end(c)) {
                g.f_cc[0] = 0xD;
                g.f_ec[0] = 0;
                start_stage_end(c, g.x[0], g.y[0]);
                continue;
            }
            add_three_bursts(c, g.x[0], g.y[0]);
            for (size_t b = 0; b < 4; b++) {   // the boxes it set go off
                int32_t& on = pl.f_4c8[4 + 4 * b];
                if (on <= 0) continue;
                on = 0;
                add_explosion(c, pl.f_4c8[1 + 4 * b], pl.f_4c8[2 + 4 * b]);
            }
            if (pl.f_1cc != 0) {
                for (int n = 0; n < 5; n++) drop_item(c, g.x[0], g.y[0]);
                pl.f_1d0 = 0;
            }
            if (int32_t s = g.slots[3]; s >= 0 && s < kGroupCount) {
                if (pl.mode_04 == 3) release_group_locks(c, (*c.groups)[size_t(s)]);
                free_enemy_group(c, (*c.groups)[size_t(s)]);
            }
            if (int32_t s = g.slots[1]; s >= 0 && s < kAttachedCount) free_enemy_group(c, (*c.attached)[size_t(s)]);
            return free_enemy_group(c, g);
        }
        return;
    case 0x48:   // the parts 1-57
        for (int32_t j = 1; j < 0x3A; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k) || !worn(g.hp[k], power)) continue;
            release(1, gi, j);
            auto lasting = [&] { g.f_ec[k] = frames(c, 0xE10); };
            if (j == 1) {   // the core
                plain_reward(g, 1);
                if (!stage_may_end(c)) return boss_gone(g);
                g.f_cc[0] = 5;
                start_stage_end(c, g.x[0], g.y[0]);
            } else if ((j >= 2 && j <= 0xF) || (j > 0x31 && j < 0x36)) {
                reward(g, k), add_ring(c, 1, g.x[k], g.y[k]), se(0x7A), lasting();
            } else if (j == 0x10 || j == 0x11 || (j > 0x2D && j < 0x32)) {
                reward(g, k), g.f_cc[k] = 1, add_row(c, g.x[k], g.y[k]), se(0x7C);
            } else if (j > 0x11 && j < 0x26) {
                reward(g, k), add_trail(c, 1, g.x[k], g.y[k], 8), se(0x79), lasting();
            } else if (j > 0x25 && j < 0x2E) {
                reward(g, k), g.f_cc[k] = 1, add_burst(c, 1, g.x[k], g.y[k], 8), se(0x7C);
            } else {   // 0x36-0x39
                reward(g, k), g.f_cc[k] = 1, add_burst(c, 1, g.x[k], g.y[k], 8), se(0x7A);
            }
        }
        return;
    case 0x4A:   // the 60 parts
        for (int32_t j = 0; j < 60; j++) {
            size_t k = size_t(j);
            if (!in_play(g, k)) continue;
            worn(g.hp[k], power);
            worn(g.f_78[k], power);
            if (g.hp[k] != 0) continue;
            release(1, gi, j);
            g.f_08 = sub(g.f_08, 1);
            if (j <= 0x13) {
                reward(g, k);
                add_burst(c, 1, g.x[k], g.y[k], 4);
                se(0x79);
                bool any = false;
                for (size_t m = 0; m < 20 && !any; m++) any = g.hp[m] > 0;
                if (!any) bgm_fade_ms(c, 500);
            } else if (j <= 0x1B) {
                reward(g, k), add_star(c, g.x[k], g.y[k]), se(0x7A);
            } else {
                reward(g, k), add_big_explosion(c, 2, g.x[k], g.y[k]), se(0x7C);
            }
            if (g.f_08 != 0) continue;
            add_score(*c.score, 300000);
            chain_kill(c);
            if (stage_may_end(c)) {
                g.params[0] = 10;
                start_stage_end(c, 0xD500, 0x7800);
                continue;
            }
            add_three_bursts(c, int32_t(uint32_t(g.params[9]) << 8), add(int32_t(uint32_t(g.params[10]) << 8), g.params[12]));
            if (pl.f_1cc != 0) {
                for (int n = 0; n < 5; n++) drop_item(c, 0xD500, 0x7800);
                pl.f_1d0 = 0;
            }
            return free_enemy_group(c, g);
        }
        return;
    case 0x4B: {
        int32_t st = g.f_cc[0];
        if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17 || !on_screen(g, 0)) return;
        if (pl.mode_04 == 3) {   // (the lock-on ship's bomb can take the core to 0)
            worn(g.hp[0], power);
            release_lock(c, 1, gi, 0);
        } else {
            g.hp[0] = std::max(sub(g.hp[0], power), 1);
        }
        st = g.f_cc[0];
        if (st == 0x16) {
            g.hp[1] = std::max(sub(g.hp[1], power), 1);
        } else if (st >= 2 && st <= 9) {
            for (int32_t m = 1; m < g.count; m++) {
                size_t k = size_t(m);
                if (g.f_cc[k] == 0 || g.hp[k] <= 0 || !worn(g.hp[k], power)) continue;
                release(1, gi, m);
                g.f_08 = sub(g.f_08, 1);
                add_big_explosion(c, 1, g.x[k], g.y[k]);
                play_se_at(*c.world, 0x7C, g.x[k] >> 8, g.y[k] >> 8, 0);
                g.f_cc[k] = 3;
                g.f_ec[k] = 0;
            }
        }
        return;
    }
    default:
        return;
    }
}
}  // namespace

void bomb(EnemyContext& c, int32_t power) {   // 0x821D4320
    Bomb b{c, *c.player, *c.explosions, power};
    for (int32_t gi = 0; gi < kAttachedCount; gi++) b.attached((*c.attached)[size_t(gi)], gi);
    if (c.game_mode_guess == 16) c.world->net_bomb_guess(0, power);
    for (int32_t gi = 0; gi < kGroupCount; gi++) b.main_group((*c.groups)[size_t(gi)], gi);
    if (c.game_mode_guess == 16) c.world->net_bomb_guess(1, power);
}

void dispatch_ships(EnemyContext& c) {   // 0x821DE040
    PlayerGuess& pl = *c.player;
    if (pl.f_1c8 != 0) return;
    if (pl.bomb_1ec > 0 && pl.bomb_1e8 > 0) {
        pl.bomb_1ec = sub(pl.bomb_1ec, 1);
        bomb(c, pl.bomb_1e8);
    }
    if (pl.mode_04 == 0) ship0_shots(c);
    else if (pl.mode_04 == 1) ship1_beams(c); else if (pl.mode_04 == 2) ship2_waves(c);
    else if (pl.mode_04 == 3) ship3_hits(c);
    else if (pl.mode_04 == 4) ship4_hits(c);
    else if (pl.mode_04 == 5) ship5_hits(c);
    else if (pl.mode_04 == 6) ship6_hits(c);
    else if (pl.mode_04 == 7) ship7_hits(c);
    else if (pl.mode_04 == 8) ship8_beams(c);
    else ship9_hits(c);   // (9 and up)
}

}  // namespace game
