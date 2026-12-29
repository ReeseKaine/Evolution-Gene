// Ship 4: the black-hole bombs. Two shots (+0x648 state, 1-4 flying; +0x650 x/y, +0x660 last frame's,
// +0x690 size). A flying one is swept as ship 0's shots are (0x821E0540 shares ship 0's boxes, but for a
// few); on a hit (or the 0x1F wall) it bursts: state + 4 (5-8), +0x678 frames(900), +0x690 the size by
// state (0x2000-0x5000). A burst one pulls the attached enemies it reaches into its list of 20
// (+0x7EC group, +0x88C enemy, +0x74C radius, +0x6AC angle): they circle in and die at the centre
// (+0x680 counts them); main enemies in reach lose (that count + 10) each frame.
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <algorithm>
#include <cmath>

namespace game {
using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
}  // namespace

// 0x821DE1D8: a ship-4 shot hit main group g's enemy k at (x, y): ship 0's outcome for 10, but for
// the types written out
void ship4_main_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y) {
    PlayerGuess& pl = *c.player;
    size_t i = size_t(k);
    auto se = [&](int32_t id) { play_se(*c.world, id); };
    auto frames = [&](int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); };
    auto worn = [&](size_t j, int32_t by) {
        int32_t h = sub(g.hp[j], by);
        g.hp[j] = h < 0 ? 0 : h;
        return g.hp[j] == 0;
    };
    auto reward = [&](size_t j) {
        int32_t sc = g.score_guess[j];
        add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, sc), 10), sc)));
        chain_kill(c);
    };
    auto plain_reward = [&](size_t j) {
        add_score(*c.score, int64_t(g.score_guess[j]));
        chain_kill(c);
    };
    auto drops = [&](int n) {
        for (int j = 0; j < n; j++) drop_item(c, g.x[0], g.y[0]);
        pl.f_1d0 = 0;
    };
    // a boss's core: the stage end, or three bursts at enemy 0, n items and the end
    auto boss_down = [&](int32_t st, int n) {
        if (stage_may_end(c)) {
            g.f_cc[0] = st;
            start_stage_end(c, g.x[0], g.y[0]);
            return;
        }
        add_three_bursts(c, g.x[0], g.y[0]);
        if (pl.f_1cc != 0) drops(n);
        free_enemy_group(c, g);
    };
    switch (g.type) {
    case 0x0B:   // two hits' worth
        if (main_hit(c, g, k, true, 20)) ricochet(c, x, y);
        return;
    case 0x23: {
        if (!worn(i, 10)) break;
        reward(i);
        int32_t r = c.world->frame_rate();
        pl.bomb_1e8 = core::div(mul(g.params[2], 30), mul(r, 30));
        pl.bomb_1ec = frames(600);
        pl.f_1f0 = 2;
        add_diamond(c, g.x[0], g.y[0]);
        se(0x7B);
        revenge_shot(c, g.x[i], g.y[i]);
        free_enemy_group(c, g);
        bgm_fade_ms(c, 1000);
        return;
    }
    case 0x37:   // the core at any time; the ring parts wear by 1 and only spark
        if (k != 0) {
            worn(i, 1);
            break;
        }
        if (!worn(0, 10)) break;
        reward(0);
        add_row(c, g.x[0], g.y[0]);
        if (g.f_11c != 0) {
            bool other = false;
            for (int32_t n = 0; n < kGroupCount && !other; n++) {
                const EnemyGroup& e = (*c.groups)[size_t(n)];
                other = g.index_guess != n && e.type != -1 && e.f_11c != 0;
            }
            if (!other) stage_clear(c, g.y[0]);
        }
        se(0x7C);
        revenge_shot(c, g.x[0], g.y[0]);
        free_enemy_group(c, g);
        return;
    case 0x46:
        if (!worn(i, 10)) break;
        plain_reward(i);
        boss_down(9, 5);
        return;
    case 0x47:
        if (k != 0) {
            if (main_hit(c, g, k, true, 10)) ricochet(c, x, y);
            return;
        }
        if (!worn(0, 10)) break;
        plain_reward(0);
        if (stage_may_end(c)) {
            g.f_cc[0] = 0xD;
            g.f_ec[0] = 0;
            start_stage_end(c, g.x[0], g.y[0]);
            return;
        }
        add_three_bursts(c, g.x[0], g.y[0]);
        for (size_t b = 0; b < 4; b++) {
            int32_t& on = pl.f_4c8[4 + 4 * b];
            if (on == 0) continue;
            on = 0;
            add_explosion(c, pl.f_4c8[1 + 4 * b], pl.f_4c8[2 + 4 * b]);
        }
        if (pl.f_1cc != 0) drops(5);
        free_enemy_group(c, g);   // (the groups it made stay)
        return;
    case 0x48:
        if (k != 1) {
            if (main_hit(c, g, k, true, 10)) ricochet(c, x, y);
            return;
        }
        if (!worn(1, 10)) break;
        plain_reward(1);
        boss_down(5, 4);
        return;
    case 0x4B: {
        if (g.count <= k) return;
        int32_t st = g.f_cc[0];
        if (k != 0 && (st == 0x15 || st == 0x16) && g.hp[i] == 0x1000 && add(g.y[i], mul(g.f_ec[1], 0x100)) < 0xD800) return;
        if (!worn(i, 10)) break;
        if (k == 0) {
            g.hp[0] = 1;
            return;
        }
        if (st >= 2 && st <= 9) {
            g.f_08 = sub(g.f_08, 1);
            add_big_explosion(c, 1, g.x[i], g.y[i]);
            se(0x79);
            g.f_cc[i] = 3;
            g.f_ec[i] = 0;
            revenge_shot(c, g.x[i], g.y[i]);
        } else if (st == 0x15 || st == 0x16) {
            g.hp[i] = 1;
        }
        return;
    }
    default:
        if (main_hit(c, g, k, true, 10)) ricochet(c, x, y);
        return;
    }
    ricochet(c, x, y);
}

// 0x821E0298: the same for attached group g (ship 0's 0x821F5B20, for 10; the 0x16 kinds spark)
void ship4_attached_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y) {
    size_t i = size_t(k);
    auto reward = [&](int32_t kind) {
        int32_t sc = g.score_guess[i];
        add_score(*c.score, int64_t(add(core::div(mul(c.player->chain_1c4, sc), 10), sc)));
        chain_kill(c);
        add_big_explosion(c, kind, g.x[i], g.y[i]);
    };
    auto one_down = [&] { g.f_08 = std::min(add(g.f_08, 1), g.count); };
    auto worn = [&] {
        int32_t h = sub(g.hp[i], 10);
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
        if (!worn()) { ricochet(c, x, y); return; }
        reward(1);
        play_se(*c.world, 0x79);
        break;
    case 0x24:
        if (!worn()) { ricochet(c, x, y); return; }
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
// the original's branchless clamp on 64-bit registers (sub, addc 0x80000000, subfe, and): v is kept
// only when 0 < v <= 0x80000000, else 0
int32_t clamp64(int64_t v) { return v > 0 && v <= 0x80000000LL ? int32_t(uint32_t(v)) : 0; }
// hp - by - 10 with the words zero-extended, so clamped
int32_t wear_u(int32_t h, int32_t by, int32_t extra = 10) {
    return clamp64(int64_t(uint32_t(h)) - int64_t(uint32_t(by)) - extra);
}
// the same, clamped as a signed word
int32_t wear_s(int32_t h, int32_t by) {
    int32_t v = int32_t(uint32_t(h) - uint32_t(by) - 10u);
    return v < 0 ? 0 : v;
}
int32_t dist(int32_t ax, int32_t ay, int32_t bx, int32_t by) { return int32_t(core::distance(ax, ay, bx, by)); }
int32_t T(uint32_t a) { return hit_tables::at(a); }
}  // namespace

void ship4_hits(EnemyContext& c) {   // 0x821E0540
    PlayerGuess& pl = *c.player;
    LockOnsGuess& lk = *c.locks;
    ExplosionsGuess& ex = *c.explosions;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    auto se = [&](int32_t id) { play_se(*c.world, id); };
    auto frames = [&](int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); };
    for (int n = 0; n < 2; n++) {
        uint32_t o4 = 4 * uint32_t(n), o8 = 8 * uint32_t(n), oL = 80 * uint32_t(n);
        int32_t& state = W(0x648 + o4);
        if (state == 0) continue;
        auto burst = [&] {   // a hit (or the wall): the shot bursts
            state = add(state, 4);
            W(0x678 + o4) = frames(900);
            se(0x6F);
            W(0x690 + o4) = state == 5 ? 0x2000 : state == 6 ? 0x3000 : state == 7 ? 0x4000 : 0x5000;
        };
        if (state < 5) {
            Ship4Hit h;
            if (!ship4_sweep(c, n, burst, h)) continue;
            if (c.game_mode_guess == 16 && c.world->net_shot_taken_guess(n, h.kind, h.dist)) h.kind = -1;
            if (h.kind == 0) ship4_attached_hit(c, (*c.attached)[size_t(h.group)], h.enemy, h.x, h.y);
            else if (h.kind == 1) ship4_main_hit(c, (*c.groups)[size_t(h.group)], h.enemy, h.x, h.y);
            if (h.kind != -1) burst();
            continue;
        }
        if (state >= 10) continue;

        // the burst: everything near (X, Y) within the size
        int32_t X = W(0x650 + o8), Y = W(0x654 + o8);
        int32_t size = W(0x690 + o4);
        int32_t half = size >> 1;
        auto C = [&] { return W(0x680 + o4); };
        auto G = [&](int j) -> int32_t& { return W(0x7EC + oL + 4 * uint32_t(j)); };
        auto E = [&](int j) -> int32_t& { return W(0x88C + oL + 4 * uint32_t(j)); };
        auto R = [&](int j) -> int32_t& { return W(0x74C + oL + 4 * uint32_t(j)); };
        auto A = [&](int j) -> int32_t& { return W(0x6AC + oL + 4 * uint32_t(j)); };
        auto rate30 = [&] { return mul(c.world->frame_rate(), 30); };
        // an attached enemy in reach: its place in this shot's list (taken in when it is near enough
        // and in no other burst's list; it starts circling the next frame), else -1
        auto capture = [&](int32_t gi, int32_t k, int32_t ex_, int32_t ey_) {
            if (dist(X, Y, ex_, ey_) > int32_t(uint32_t(size) << 2)) return -1;
            for (int j = 0; j < 20; j++) {
                if (G(j) == gi && E(j) == k) return j;
                if (j != 19 || dist(X, Y, ex_, ey_) > int32_t(uint32_t(size) << 1)) continue;
                for (int m = 0; m < 2; m++) {
                    if (m == n || lk.ship4_state[size_t(m)] <= 4) continue;
                    for (int q = 0; q < 20; q++)
                        if (W(0x7EC + 80 * uint32_t(m) + 4 * uint32_t(q)) == gi && W(0x88C + 80 * uint32_t(m) + 4 * uint32_t(q)) == k) return -1;
                }
                for (int s = 0; s < 20; s++) {
                    if (G(s) != -1) continue;
                    G(s) = gi, E(s) = k;
                    R(s) = dist(ex_, ey_, X, Y);
                    A(s) = core::iatan2(sub(ex_, X), sub(ey_, Y));
                    break;
                }
            }
            return -1;
        };
        // it circles in: true when it reaches the centre
        auto pull = [&](EnemyGroup& g, size_t k, int j, bool fast) {
            g.x[k] = add(mul(core::icos(A(j)), R(j)) >> 8, X);
            g.y[k] = add(mul(core::isin(A(j)), R(j)) >> 8, Y);
            if (fast) {
                int32_t q = core::div(0x9600, rate30());
                R(j) = int64_t(uint32_t(R(j))) - int64_t(q) < 0 ? 0 : sub(R(j), q);
                A(j) = add(core::div(0x1DC4, rate30()), A(j)) & 0xFF;
            } else {
                R(j) = clamp64(int64_t(uint32_t(R(j))) - 0x500);
                A(j) = sub(A(j), 2) & 0xFF;
            }
            return R(j) == 0;
        };
        auto reward = [&](EnemyGroup& g, size_t j) {
            int32_t sc = g.score_guess[j];
            add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, sc), 10), sc)));
            chain_kill(c);
        };
        auto plain_reward = [&](EnemyGroup& g, size_t j) {
            add_score(*c.score, int64_t(g.score_guess[j]));
            chain_kill(c);
        };
        auto one_more = [&](EnemyGroup& g) { g.f_08 = std::min(add(g.f_08, 1), g.count); };

        for (int32_t gi = 0; gi < kAttachedCount; gi++) {
            EnemyGroup& g = (*c.attached)[size_t(gi)];
            int32_t t = g.type;
            switch (t) {
            case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
            case 8: case 10: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
            case 0x14: case 0x15: case 0x19: case 0x1A: case 0x1C: case 0x1E: case 0x21: case 0x22: case 0x23: case 0x28:
            case 0x2D: case 0x2E: case 0x32: case 0x33: case 0x35: case 0x36: case 0x24: {
                bool a = t == 1 || t == 3 || t == 5 || t == 6 || t == 7 || t == 0x1D || t == 0x20 || t == 0x30;
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.f_cc[i] == (a ? -1 : 0)) continue;
                    int32_t ox = g.x[i], oy = g.y[i];
                    int j = capture(gi, k, ox, oy);
                    if (j < 0 || !pull(g, i, j, a)) continue;
                    reward(g, i);
                    W(0x680 + o4) = add(W(0x680 + o4), 1);
                    if (t == 0x24) {
                        add_big_explosion(c, 1, ox, oy);
                        se(0x7A);
                        bgm_fade_ms(c, 100);
                    } else {
                        add_big_explosion(c, 0, ox, oy);
                        se(0x77);
                    }
                    g.f_cc[i] = a ? -1 : 0;
                    one_more(g);
                    G(j) = E(j) = -1;
                    bool full = g.f_08 == g.count && g.slots[0] == -1;
                    if (a ? (t == 3 || t == 5 || full) : (t != 0x36 && full)) free_enemy_group(c, g);
                }
                break;
            }
            case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.f_cc[i] == 0) continue;
                    int32_t ox = g.x[i], oy = g.y[i];
                    if (dist(X, Y, ox, oy) > add(half, 0x700)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    add_big_explosion(c, 1, ox, oy);
                    se(0x77);
                    g.f_cc[i] = 0;
                    one_more(g);
                    if (g.f_08 == g.count && g.slots[0] == -1) free_enemy_group(c, g);
                }
                break;
            default:
                break;
            }
        }

        // the main groups: in reach, they lose (count + 10) a frame
        for (int32_t gi = 0; gi < kGroupCount; gi++) {
            EnemyGroup& g = (*c.groups)[size_t(gi)];
            int32_t t = g.type;
            auto near = [&](int32_t x, int32_t y, int32_t r) { return dist(X, Y, x, y) <= add(half, r); };
            auto down = [&] {   // one fewer; the group goes with the last
                g.f_08 = sub(g.f_08, 1);
                if (g.f_08 == 0) free_enemy_group(c, g);
            };
            auto sparks = [&](auto& owner, auto& st, int32_t& next, int cnt, int32_t& slot) {
                owner[size_t(next)] = g.index_guess;
                slot = next;
                for (int j = 0; j < cnt; j++) st[size_t(next * cnt + j)] = -1;
                next = core::rem(add(next, 1), 5);
            };
            auto boss_bursts = [&](int32_t x0, int32_t y0, int drops) {
                add_three_bursts(c, x0, y0);
                if (pl.f_1cc != 0) {
                    for (int q = 0; q < drops; q++) drop_item(c, x0, y0);
                    pl.f_1d0 = 0;
                }
            };
            auto last_boss = [&](int32_t at_y) {
                if (g.f_11c == 0) return;
                for (int32_t q = 0; q < kGroupCount; q++) {
                    const EnemyGroup& e = (*c.groups)[size_t(q)];
                    if (g.index_guess != q && e.type != -1 && e.f_11c != 0) return;
                }
                stage_clear(c, at_y);
            };
            switch (t) {
            case 2: case 5: case 6: case 7: case 8: case 10: case 0x17: case 0x2D: case 0x2E: case 0x3C:
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] < 1) continue;
                    int32_t cc = g.f_cc[i];
                    if ((t == 10 || t == 0x2E) && ((cc == 0 && g.f_ec[i] > 2) || cc == 2)) continue;
                    int32_t row = t == 2 ? core::rem(sub(g.state[i], 1), 6) : g.state[i];
                    int32_t reach = T(0x8202BAFCu + 16 * uint32_t(row));
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    bool immune2 = t == 2 && g.state[i] > 0x12 && g.state[i] < 0x16 && g.f_ec[i] <= frames(0xA8C);
                    if ((t != 2 || immune2) && t != 5 && t != 6 && t != 7 && t != 8 && t != 10) {
                        if (t != 0x2D && t != 0x17 && t != 0x3C && t != 0x2E) continue;
                        if (!near(ex_, ey_, reach)) continue;
                        g.hp[i] = wear_u(g.hp[i], C());
                        if (g.hp[i] != 0) continue;
                        if (t == 0x2E) add_burst(c, 1, ex_, ey_, 4);
                        else add_big_explosion(c, 1, ex_, ey_);
                        se(0x6C);
                        g.f_08 = sub(g.f_08, 1);
                        if (g.f_08 == 0 && g.f_0c != 0) free_enemy_group(c, g);
                        continue;
                    }
                    if (!near(ex_, ey_, reach)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    int32_t st = g.state[i];
                    if (t == 2) {
                        switch (st) {
                        case 1: case 2: case 3: add_big_explosion(c, 1, ex_, ey_), se(0x6C); break;
                        case 4: case 5: case 6: add_rays(c, 0, ex_, ey_), se(0x7B); break;
                        case 7: case 8: case 9: add_trail(c, 0, ex_, ey_, 4), se(0x6C); break;
                        case 10: case 11: case 12: add_trail(c, 1, ex_, ey_, 4), se(0x7B); break;
                        case 13: case 14: case 15: add_burst(c, 0, ex_, ey_, 3), se(0x7B); break;
                        case 16: case 17: case 18: add_burst(c, 1, ex_, ey_, 3), se(0x7B); break;
                        case 19: case 20: case 21: case 22: case 23: case 24: add_ring(c, 0, ex_, ey_), se(0x79); break;
                        default: break;
                        }
                    } else if (t == 5) {
                        if (st > 2) add_shards(c, 0, ex_, ey_, 5);
                        else add_big_explosion(c, 1, ex_, ey_);
                        se(0x6C);
                    } else if (t == 6) {
                        if (st < 3) add_burst(c, 0, ex_, ey_, 4), se(0x6C);
                        else add_burst(c, 1, ex_, ey_, 4), se(0x7B);
                    } else if (t == 7 || t == 8) {
                        if (st > 2) add_big_explosion(c, 2, ex_, ey_), se(0x7B);
                        else add_big_explosion(c, 1, ex_, ey_), se(0x6C);
                    } else {   // 10
                        if (st > 2) add_shards(c, 1, ex_, ey_, 3), se(0x7B);
                        else add_big_explosion(c, 1, ex_, ey_), se(0x6C);
                    }
                    down();
                    revenge_shot(c, ex_, ey_);
                }
                break;
            case 0x0B: case 0x0E: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x19: case 0x1C:
            case 0x26: case 0x29: case 0x2A: {
                if (g.hp[0] <= 0) break;
                int32_t x0 = g.x[0], y0 = g.y[0], cc0 = g.f_cc[0], reach = 0;
                switch (t) {
                case 0x0B: reach = (cc0 == 1 || cc0 == 3) ? 0x800 : -1; break;
                case 0x0E: reach = 0x800; break;
                case 0x10: reach = 0x300; break;
                case 0x11: reach = 0x400; break;
                case 0x12: reach = 0x500; break;
                case 0x13: reach = 0x1200; break;
                case 0x14: reach = 0x1100; break;
                case 0x19: if (cc0 == 0 && frames(0x5A) <= g.f_ec[0]) reach = -1; else reach = 0xD00; break;
                case 0x1C: reach = cc0 == 0 ? -1 : 0x600; break;
                case 0x26: reach = 0x700; break;
                case 0x29: reach = cc0 == 0 ? -1 : 0x1A00; break;
                case 0x2A: reach = cc0 == 0 ? -1 : 0x2300; break;
                default: break;
                }
                if (reach == -1) break;
                if (!near(x0, y0, reach)) break;
                g.hp[0] = wear_u(g.hp[0], C(), t == 0x0B ? 20 : 10);
                if (g.hp[0] != 0) break;
                reward(g, 0);
                switch (t) {
                case 0x19: add_ring(c, 1, x0, y0), se(0x7A); break;
                case 0x0B: add_row(c, x0, y0), se(0x7C), last_boss(y0); break;
                case 0x0E: add_big_explosion(c, 1, x0, y0), se(0x79); break;
                case 0x10: add_rays(c, 0, x0, y0), se(0x79); break;
                case 0x11: case 0x12: add_big_explosion(c, 1, x0, y0), se(0x7A); break;
                case 0x13: case 0x14: add_ring(c, 1, x0, y0), se(0x7B); break;
                case 0x1C: add_trail(c, 0, x0, y0, 4), se(0x7A); break;
                case 0x26: add_big_explosion(c, 1, x0, y0), se(0x78); break;
                case 0x29: add_big_explosion(c, 2, x0, y0), se(0x7D); break;
                case 0x2A: add_row(c, x0, y0), se(0x7C); break;
                default: break;
                }
                down();
                revenge_shot(c, x0, y0);
                break;
            }
            case 0x0C: case 0x0D: case 0x16: case 0x50:
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    if (!near(ex_, ey_, t == 0x16 ? 0xF00 : 0x400)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    if (t == 0x16) {
                        add_trail(c, 1, ex_, ey_, 5);
                        se(0x7B);
                    } else {
                        add_big_explosion(c, 2, ex_, ey_);
                        se(0x6C);
                        drop_item(c, ex_, ey_);
                    }
                    g.f_08 = sub(g.f_08, 1);
                    revenge_shot(c, ex_, ey_);
                    if (g.f_08 != 0) continue;
                    int32_t s = g.slots[0];
                    if ((t == 0x0D || t == 0x16) && s != -1 && s >= 0 && s < kGroupCount && (*c.groups)[size_t(s)].index_guess == s) {
                        (*c.groups)[size_t(s)].f_0c = -1;
                    } else if (t == 0x50 && g.f_0c == 0) {
                        break;
                    }
                    free_enemy_group(c, g);
                }
                break;
            case 0x0F: case 0x1D: case 0x20: case 0x27: case 0x28: {   // a few circles about enemy 0
                if (g.hp[0] <= 0) break;
                int32_t x0 = g.x[0], y0 = g.y[0], cc0 = g.f_cc[0], m = 0;
                uint32_t tab = 0;
                if (t == 0x0F) { if (cc0 == 1) break; m = 6, tab = 0x8202BB78; }
                else if (t == 0x1D) { if (cc0 == 0) break; m = 12, tab = 0x8202BC68; }
                else if (t == 0x20) { if (cc0 == 0) break; m = 3; }
                else if (t == 0x27) { m = 2, tab = 0x8202BBD8; }
                else { if (cc0 == 0) break; m = 6, tab = 0x8202BBF0; }
                for (int q = 0; q < m; q++) {
                    int32_t dx, dy, r;
                    if (t == 0x20) {   // along its heading (the original takes cos/sin of the 0-255 angle in radians)
                        int32_t a = add(core::iatan2(g.speed_x[0], g.speed_y[0]), 64) & 0xFF;
                        int32_t d = T(0x8202BBC0u + 8 * uint32_t(q));
                        dx = mul(int32_t(std::cos(double(a))), d >> 8);
                        dy = mul(int32_t(std::sin(double(a))), d >> 8);
                        r = T(0x8202BBC4u + 8 * uint32_t(q));
                    } else {
                        dx = T(tab + 12 * uint32_t(q)), dy = T(tab + 4 + 12 * uint32_t(q)), r = T(tab + 8 + 12 * uint32_t(q));
                    }
                    if (!near(add(dx, x0), add(dy, y0), r)) continue;
                    g.hp[0] = wear_u(g.hp[0], C());
                    if (g.hp[0] == 0) {
                        reward(g, 0);
                        if (t == 0x0F) add_trail(c, 1, x0, y0, 5), se(0x7A);
                        else if (t == 0x1D || t == 0x27) add_big_explosion(c, 2, x0, y0), se(0x7D);
                        else if (t == 0x20) add_burst(c, 1, x0, y0, 4), se(0x7B);
                        else add_row(c, x0, y0), se(0x7C);
                        down();
                        revenge_shot(c, x0, y0);
                    }
                    break;
                }
                break;
            }
            case 0x18: {
                if (g.hp[0] <= 0) break;
                int32_t x0 = g.x[0], y0 = g.y[0];
                if (!near(x0, y0, 0x900)) break;
                g.hp[0] = wear_u(g.hp[0], C());
                if (g.hp[0] != 0) break;
                reward(g, 0);
                g.f_cc[0] = 3;
                g.f_08 = sub(g.f_08, 1);
                for (int32_t j = 1; j < g.count; j++) {
                    g.f_cc[size_t(j)] = 0;
                    g.speed_x[size_t(j)] = mul(g.speed_x[size_t(j)], -10);
                    g.speed_y[size_t(j)] = mul(g.speed_y[size_t(j)], -10);
                }
                revenge_shot(c, x0, y0);
                break;
            }
            case 0x1A: case 0x1B: case 0x1E: case 0x1F: case 0x24: case 0x25: {
                int32_t reach = 0;
                if (t == 0x24) reach = 0x700;
                else if (t == 0x25) reach = 0xB00;
                else if (t == 0x1A || t == 0x1B) {
                    if (!(g.f_cc[0] != 0 || g.f_ec[0] < frames(0x5A))) break;
                    reach = 0x800;
                } else {
                    if (g.params[5] >= 0x3E9) break;
                    reach = 0xB00;
                }
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    if (!near(ex_, ey_, reach)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    if (t == 0x24 || t == 0x25) add_big_explosion(c, 1, ex_, ey_), se(0x78);
                    else if (t == 0x1A || t == 0x1B) add_big_explosion(c, 1, ex_, ey_), se(0x79);
                    else add_burst(c, 1, ex_, ey_, 4), se(0x7A);
                    down();
                    revenge_shot(c, ex_, ey_);
                }
                break;
            }
            case 0x21:
                if (g.hp[0] > 0 && near(g.x[0], g.y[0], 0x1B00)) {
                    g.params[2] = add(mul(add(C(), 10), g.params[3]), g.params[2]);
                    g.f_14 = g.f_10;
                }
                break;
            case 0x22: {
                if (g.f_cc[0] == 0) break;
                int32_t x0 = g.x[0], y0 = g.y[0];
                if (!near(x0, y0, 0xD00)) break;
                g.hp[0] = wear_u(g.hp[0], C());
                if (g.hp[0] != 0) break;
                reward(g, 0);
                add_ring(c, 1, x0, y0);
                se(0x7B);
                for (int32_t j = 1; j < g.count; j++) add_trail(c, 0, g.x[size_t(j)], g.y[size_t(j)], 5);
                free_enemy_group(c, g);
                revenge_shot(c, x0, y0);
                break;
            }
            case 0x23: {
                int32_t x0 = g.x[0], y0 = g.y[0];
                if (!near(x0, y0, 0x800)) break;
                g.hp[0] = wear_u(g.hp[0], C());
                if (g.hp[0] != 0) break;
                reward(g, 0);
                pl.bomb_1e8 = core::div(mul(g.params[2], 30), rate30());
                pl.bomb_1ec = frames(600);
                pl.f_1f0 = 2;
                add_diamond(c, x0, y0);
                se(0x73);
                free_enemy_group(c, g);
                bgm_fade_ms(c, 1000);
                revenge_shot(c, x0, y0);
                break;
            }
            case 0x2B:
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    if (!near(ex_, ey_, 0xB00)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    add_burst(c, 1, g.x[i], g.y[i], 4);
                    se(0x7B);
                    g.f_08 = sub(g.f_08, 1);
                    if (g.f_08 == 0 && g.f_0c != 0) {
                        add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, g.score_guess[0]), 10), g.score_guess[0])));
                        add_cloud(c, g.x[0], g.y[0]);
                        se(0x7B);
                        g.f_cc[0] = 1;
                    }
                    revenge_shot(c, ex_, ey_);
                }
                break;
            case 0x2C:
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    if (!near(ex_, ey_, T(0x8202BDA0u + 16 * uint32_t(k)))) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    if (k == 0) {
                        add_big_explosion(c, 1, g.x[0], g.y[0]);
                        for (int32_t j = 1; j < g.count; j++) {
                            size_t q = size_t(j);
                            add_big_explosion(c, 1, g.x[q], g.y[q]);
                            if (g.hp[q] <= 0) continue;
                            if (j < 3) add_burst(c, 1, g.x[q], g.y[q], 5);
                            else add_trail(c, 1, g.x[q], g.y[q], 5);
                            g.hp[q] = 0;
                            g.f_08 = sub(g.f_08, 1);
                        }
                        add_row(c, g.x[0], g.y[0]);
                        se(0x7C);
                    } else {
                        if (k < 3) add_burst(c, 1, g.x[i], g.y[i], 5);
                        else add_trail(c, 1, g.x[i], g.y[i], 5);
                        se(0x7B);
                    }
                    down();
                    revenge_shot(c, ex_, ey_);
                }
                break;
            case 0x32: case 0x34: case 0x49: {   // circles about enemy 0 from a table: the first in reach
                if (g.hp[0] <= 0 || (t != 0x49 && g.f_cc[0] == 0)) break;
                int32_t x0 = g.x[0], y0 = g.y[0];
                uint32_t tab = t == 0x32 ? 0x8202BE68 : t == 0x34 ? 0x8202BEA4 : 0x8202C12C;
                int m = t == 0x32 ? 5 : t == 0x34 ? 4 : 3;
                for (int q = 0; q < m; q++) {
                    uint32_t e = tab + 12 * uint32_t(q);
                    if (!near(add(T(e), x0), add(T(e + 4), y0), T(e + 8))) continue;
                    g.hp[0] = wear_u(g.hp[0], C());
                    if (g.hp[0] != 0) break;
                    if (t == 0x49) {
                        plain_reward(g, 0);
                        if (stage_may_end(c)) {
                            g.f_cc[0] = 0x1A;
                            start_stage_end(c, x0, y0);
                            break;
                        }
                        boss_bursts(x0, y0, 5);
                        free_enemy_group(c, g);
                        break;
                    }
                    reward(g, 0);
                    if (t == 0x32) {
                        g.f_cc[0] = 3;
                        g.speed_x[0] >>= 1;
                        g.speed_y[0] >>= 1;
                        sparks(ex.spark10b_owner, ex.spark10b_state, ex.next_10b, 10, g.params[5]);
                    } else {
                        g.f_cc[0] = 4;
                        g.params[2] = frames(0x1E0);
                        sparks(ex.spark16_owner, ex.spark16_state, ex.next_16, 16, g.params[3]);
                    }
                    revenge_shot(c, g.x[0], g.y[0]);
                    break;
                }
                break;
            }
            case 0x33: case 0x35: case 0x36: {
                if (g.hp[0] <= 0 || (t != 0x35 && g.f_cc[0] == 0)) break;
                if (!near(g.x[0], g.y[0], t == 0x33 ? 0x1E00 : t == 0x35 ? 0x800 : 0x1400)) break;
                g.hp[0] = wear_u(g.hp[0], C());
                if (g.hp[0] != 0) break;
                reward(g, 0);
                if (t == 0x33) {
                    g.f_cc[0] = 2;
                    g.params[4] = frames(0x1E0);
                    sparks(ex.spark8_owner, ex.spark8_state, ex.next_8, 8, g.params[5]);
                } else if (t == 0x35) {
                    g.f_cc[0] = 3;
                    g.params[2] = frames(0x1E0);
                    sparks(ex.spark16b_owner, ex.spark16b_state, ex.next_16b, 16, g.params[3]);
                } else {
                    g.f_cc[0] = 4;
                    g.speed_x[0] = 0;
                    g.speed_y[0] = 0xC0;
                    sparks(ex.spark10c_owner, ex.spark10c_state, ex.next_10c, 10, g.params[5]);
                }
                revenge_shot(c, g.x[0], g.y[0]);
                break;
            }
            case 0x37:
                if (g.f_cc[0] == 3) {
                    if (g.hp[10] > 0 && near(g.x[10], g.y[10], 0x500)) {
                        int32_t v = sub(g.hp[10], core::div(add(C(), 10), 10));
                        g.hp[10] = v < 0 ? 0 : v;
                    }
                } else if (g.f_cc[0] == 4 && g.hp[0] > 0) {
                    int32_t w = g.params[2] >> 1;
                    int32_t m = std::max(core::div(w, 0xC00), 1);
                    int32_t lx = sub(g.x[0], w), rx = add(w, g.x[0]), y0 = g.y[0];
                    for (int32_t q = 0; q < m; q++) {
                        if (near(lx, y0, 0x600) || near(rx, y0, 0x600)) {
                            g.hp[0] = wear_s(g.hp[0], C());
                            if (g.hp[0] == 0) {
                                int32_t x0 = g.x[0];
                                reward(g, 0);
                                add_row(c, g.x[0], g.y[0]);
                                last_boss(y0);
                                revenge_shot(c, x0, y0);
                                se(0x7B);
                                free_enemy_group(c, g);
                            }
                            break;
                        }
                        lx = add(lx, 0xC00), rx = sub(rx, 0xC00);
                    }
                }
                break;
            case 0x38:
                for (int32_t k = 0; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    int32_t m = T(0x8202BED4u + 4 * uint32_t(k));
                    for (int32_t q = 0; q < m; q++) {
                        uint32_t e = 0x8202BEE0u + 12 * uint32_t(q + k * 11);
                        if (!near(add(T(e), ex_), add(T(e + 4), ey_), T(e + 8))) continue;
                        g.hp[i] = wear_s(g.hp[i], C());
                        if (g.hp[i] == 0) {
                            reward(g, i);
                            if (k == 0) {
                                add_big_explosion(c, 1, g.x[0], g.y[0]);
                                for (int32_t j = 1; j < g.count; j++) {
                                    size_t p = size_t(j);
                                    if (g.hp[p] <= 0) continue;
                                    add_burst(c, 1, g.x[p], g.y[p], 8);
                                    g.hp[p] = 0;
                                    g.f_08 = sub(g.f_08, 1);
                                }
                                g.f_cc[0] = 2;
                                g.speed_x[0] = 0;
                                g.speed_y[0] = 0x100;
                                sparks(ex.spark10_owner, ex.spark10_state, ex.next_10, 10, g.params[4]);
                            } else {
                                g.f_08 = sub(g.f_08, 1);
                                add_burst(c, 1, g.x[i], g.y[i], 8);
                            }
                            se(0x7C);
                            revenge_shot(c, ex_, ey_);
                        }
                        break;
                    }
                }
                break;
            case 0x46: {
                if (g.hp[0] < 1 || !near(g.x[0], g.y[0], 0x2700)) break;
                g.hp[0] = wear_s(g.hp[0], C());
                if (g.hp[0] != 0) break;
                plain_reward(g, 0);
                if (stage_may_end(c)) {
                    g.f_cc[0] = 9;
                    start_stage_end(c, g.x[0], g.y[0]);
                    break;
                }
                boss_bursts(g.x[0], g.y[0], 5);
                free_enemy_group(c, g);
                break;
            }
            case 0x47: {
                int32_t st = g.f_cc[0];
                if (g.hp[0] <= 0 || st == 0 || st == 1) break;
                int rings = (st == 9 || st == 10 || st == 11) ? 3 : 1;
                int32_t x0 = g.x[0], y0 = g.y[0];
                for (int32_t k = 1; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0 || !near(g.x[i], g.y[i], 0x700)) continue;
                    g.hp[i] = wear_s(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    reward(g, i);
                    add_trail(c, 1, g.x[i], g.y[i], 5);
                    se(0x79);
                    g.f_cc[i] = 0;
                    g.f_08 = sub(g.f_08, 1);
                    revenge_shot(c, g.x[i], g.y[i]);
                }
                bool hit = false;
                // the core's death (from ring r): the stage end, or the boxes go off, the items, and it and its groups go
                auto core_down = [&](int ring) {
                    plain_reward(g, 0);
                    if (stage_may_end(c)) {
                        g.f_cc[0] = 0xD;
                        if (ring == 0) g.f_ec[0] = 0;
                        start_stage_end(c, g.x[0], g.y[0]);
                        return;
                    }
                    add_three_bursts(c, g.x[0], g.y[0]);
                    for (size_t b = 0; b < 4; b++) {
                        int32_t& on = pl.f_4c8[4 + 4 * b];
                        if (on == 0) continue;
                        on = 0;
                        add_explosion(c, pl.f_4c8[1 + 4 * b], pl.f_4c8[2 + 4 * b]);
                    }
                    if (pl.f_1cc != 0) {
                        for (int q = 0; q < 5; q++) drop_item(c, g.x[0], g.y[0]);
                        pl.f_1d0 = 0;
                    }
                    if (int32_t s = g.slots[3]; s >= 0 && s < kGroupCount) free_enemy_group(c, (*c.groups)[size_t(s)]);
                    if (int32_t s = g.slots[1]; s >= 0 && s < kAttachedCount) free_enemy_group(c, (*c.attached)[size_t(s)]);
                    free_enemy_group(c, g);
                };
                auto touch = [&](int32_t x, int32_t y, int32_t r, int ring) {   // true: the core went
                    if (!near(x, y, r)) return false;
                    hit = true;
                    g.hp[0] = wear_s(g.hp[0], C());
                    if (g.hp[0] != 0) return false;
                    core_down(ring);
                    return true;
                };
                for (int ring = 0; ring < rings && !hit; ring++) {
                    if (ring == 0) {
                        touch(add(T(0x8202C0C0), x0), add(T(0x8202C0C4), y0), T(0x8202C0C8), 0);
                    } else if (ring == 1) {
                        for (int32_t u = 0; u < 6; u++) {
                            uint32_t e = 0x8202C0E4u + 12 * uint32_t(u >> 1);
                            int32_t sgn = (u & 1) ? 1 : -1;
                            int32_t x = add(mul(add(add(T(e), g.params[11] >> 1), 0x1200), sgn), x0);
                            if (touch(x, add(T(e + 4), y0), T(e + 8), 1)) break;
                        }
                    } else {
                        int32_t span = add(g.params[11], 0x23);
                        int32_t m = core::div(span, 0xC00);
                        int32_t x = sub(x0, span >> 1);
                        for (int32_t q = 0; q < m; q++, x = add(x, 0xC00))
                            if (touch(x, y0, 0x600, 2)) break;
                    }
                }
                break;
            }
            case 0x48:
                for (int32_t k = 1; k < g.count; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t px = g.x[i], reach = 0;
                    if (k == 1) reach = 0x1E00;
                    else if (k < 9) reach = 0x700;
                    else if (k <= 0xF) reach = 0xA00;
                    else if (k == 0x10) px = sub(px, 0x3800), reach = 0x300;
                    else if (k == 0x11) px = add(px, 0x3800), reach = 0x300;
                    else if (k <= 0x25) reach = 0x700;
                    else if (k <= 0x2D) reach = 0x1200;
                    else if (k <= 0x31) reach = 0x1600;
                    else if (k <= 0x33) reach = 0x700;
                    else if (k <= 0x37) reach = 0xA00;
                    else if (k <= 0x39) reach = 0x400;
                    else if (k == 0x3A) continue;
                    if (!near(px, g.y[i], reach)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    if (g.hp[i] != 0) continue;
                    if (k == 1) {
                        plain_reward(g, 1);
                        if (stage_may_end(c)) {   // (the other parts are still swept)
                            g.f_cc[0] = 5;
                            start_stage_end(c, g.x[0], g.y[0]);
                            continue;
                        }
                        boss_bursts(g.x[0], g.y[0], 4);
                        free_enemy_group(c, g);
                        break;
                    }
                    auto lasting = [&] { g.f_ec[i] = frames(0xE10); };
                    if (k >= 2 && k <= 0xF) {
                        reward(g, i), add_ring(c, 1, g.x[i], g.y[i]), se(0x79), lasting();
                    } else if (k == 0x10 || k == 0x11 || (k > 0x2D && k < 0x32)) {
                        reward(g, i), g.f_cc[i] = 1, add_row(c, g.x[i], g.y[i]), se(0x7C);
                    } else if (k > 0x11 && k < 0x26) {
                        reward(g, i), add_trail(c, 1, g.x[i], g.y[i], 8), se(0x79), lasting();
                    } else if (k > 0x25 && k < 0x2E) {
                        reward(g, i), g.f_cc[i] = 1, add_burst(c, 1, g.x[i], g.y[i], 8), se(0x7C);
                    } else if (k > 0x31 && k < 0x36) {
                        reward(g, i), add_ring(c, 1, g.x[i], g.y[i]), se(0x7A), lasting();
                    } else if (k >= 0x36 && k <= 0x39) {
                        reward(g, i), g.f_cc[i] = 1, add_burst(c, 1, g.x[i], g.y[i], 8), se(0x7A);
                    } else {
                        continue;
                    }
                    revenge_shot(c, g.x[i], g.y[i]);
                }
                break;
            case 0x4A:
                for (int32_t k = 0; k < 60; k++) {
                    size_t i = size_t(k);
                    if (g.hp[i] <= 0) continue;
                    int32_t ex_ = g.x[i], ey_ = g.y[i];
                    int32_t reach = k <= 0x13 ? 0x900 : k <= 0x1B ? 0xE00 : 0x500;
                    if (!near(ex_, ey_, reach)) continue;
                    g.hp[i] = wear_u(g.hp[i], C());
                    g.f_78[i] = wear_u(g.f_78[i], C());
                    if (g.hp[i] != 0) continue;
                    g.f_08 = sub(g.f_08, 1);
                    if (k <= 0x13) {
                        reward(g, i);
                        add_burst(c, 1, ex_, ey_, 4);
                        se(0x79);
                        bool any = false;
                        for (size_t j = 0; j < 20 && !any; j++) any = g.hp[j] > 0;
                        if (!any) bgm_fade_ms(c, 500);
                    } else if (k <= 0x1B) {
                        reward(g, i), add_star(c, ex_, ey_), se(0x7A);
                    } else {
                        reward(g, i), add_big_explosion(c, 2, ex_, ey_), se(0x7C);
                    }
                    if (g.f_08 != 0) {
                        revenge_shot(c, ex_, ey_);
                        continue;
                    }
                    add_score(*c.score, 300000);
                    chain_kill(c);
                    if (stage_may_end(c)) {
                        g.params[0] = 10;
                        start_stage_end(c, 0xD500, 0x7800);
                        continue;
                    }
                    add_three_bursts(c, int32_t(uint32_t(g.params[9]) << 8), add(int32_t(uint32_t(g.params[10]) << 8), g.params[12]));
                    if (pl.f_1cc != 0) {
                        for (int q = 0; q < 5; q++) drop_item(c, 0xD500, 0x7800);
                        pl.f_1d0 = 0;
                    }
                    free_enemy_group(c, g);
                    break;
                }
                break;
            case 0x4B: {
                int32_t st = g.f_cc[0];
                if (st == 0 || st == 10 || st == 0x12 || st == 0x14 || st == 0x17) break;
                auto floor1 = [&](int32_t& h) {
                    int32_t v = sub(sub(h, C()), 10);
                    h = v < 2 ? 1 : v;
                };
                if (near(g.x[0], g.y[0], 0x2000)) floor1(g.hp[0]);
                st = g.f_cc[0];
                if (st >= 2 && st <= 9) {
                    for (int32_t k = 1; k < g.count; k++) {
                        size_t i = size_t(k);
                        if (g.f_cc[i] == 0 || g.hp[i] <= 0 || !near(g.x[i], g.y[i], 0x800)) continue;
                        g.hp[i] = wear_s(g.hp[i], C());
                        if (g.hp[i] != 0) continue;
                        g.f_08 = sub(g.f_08, 1);
                        add_big_explosion(c, 1, g.x[i], g.y[i]);
                        se(0x7A);
                        g.f_cc[i] = 3;
                        g.f_ec[i] = 0;
                        revenge_shot(c, g.x[i], g.y[i]);
                    }
                } else if (st == 0x16) {
                    if ((g.hp[1] < 0x1000 || add(mul(g.f_ec[1], 0x100), g.y[1]) > 0xD7FF) &&
                        dist(X, Y, g.x[1], g.y[1]) <= add(half, mul(g.f_ec[1], 0x100)))
                        floor1(g.hp[1]);
                }
                break;
            }
            default:
                break;
            }
        }
    }
}
}  // namespace game

namespace game {
void ship4_fire(EnemyContext& c) {   // 0x8222B0C0's ship 4: a bomb into the first free of two
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    if (lk.f_68c != 0 || W(0x688) <= 0) return;
    int32_t rate = c.world->frame_rate();
    for (uint32_t n = 0; n < 2; n++) {
        if (W(0x648 + 4 * n) != 0) continue;
        W(0x648 + 4 * n) = T(0x82037938u + 4 * uint32_t(p.f_28 * 2 + int32_t(n)));
        bool fast = p.speed_x_20 == 0 && p.speed_y_24 == 0 && p.f_20c != 0;
        W(0x670 + 4 * n) = T(0x82037900u + 4 * uint32_t(p.f_28 * 2 + (fast ? 1 : 0)));
        W(0x650 + 8 * n) = p.pos_x_guess;
        W(0x654 + 8 * n) = add(p.pos_y_guess, -0x400);
        W(0x660 + 8 * n) = p.pos_x_guess;
        W(0x664 + 8 * n) = p.pos_y_guess;
        W(0x680 + 4 * n) = 0;
        W(0x688) = std::max(sub(W(0x688), 1), 0);
        lk.f_68c = core::div(mul(mul(T(0x820378E4u + 4 * uint32_t(p.f_28)), rate), 30), 30);
        W(0x690 + 4 * n) = 0x800;
        W(0x698 + 4 * n) = core::div(mul(mul(rate, W(0x6A0)), 30), 30);
        W(0x6A0) = add(W(0x6A0), 1) & 3;
        W(0x6A4 + 4 * n) = 0;
        for (uint32_t j = 0; j < 20; j++) {
            W(0x74C + 80 * n + 4 * j) = 0;
            W(0x7EC + 80 * n + 4 * j) = -1;
            W(0x88C + 80 * n + 4 * j) = -1;
        }
        lk.fired_11bc = int32_t(uint32_t(add(lk.fired_11bc, 1)) & 0x3FFFFFFF);
        return;
    }
}

void ship4_move(EnemyContext& c) {   // 0x82229C48's ship 4: the bombs fly up, burst, and shrink away
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    int32_t rate = c.world->frame_rate();
    auto spin = [&](int32_t& v, int32_t period) { v = core::rem(add(v, 1), core::div(mul(rate, period), 30)); };
    for (uint32_t n = 0; n < 2; n++) {
        int32_t& state = W(0x648 + 4 * n);
        if (state == 0) continue;
        spin(W(0x698 + 4 * n), 0x78);
        bool gone = false;
        if (state < 5) {
            W(0x660 + 8 * n) = W(0x650 + 8 * n);
            int32_t y = W(0x654 + 8 * n);
            W(0x664 + 8 * n) = y;
            W(0x654 + 8 * n) = sub(y, core::div(mul(W(0x670 + 4 * n), 30), mul(rate, 30)));
            gone = y < -0x800;   // (last frame's place)
        } else if (state < 9) {
            int32_t& timer = W(0x678 + 4 * n);
            spin(W(0x6A4 + 4 * n), 0xB4);
            timer = sub(timer, 1);
            if (timer == 0) state = 9;
        } else {
            spin(W(0x6A4 + 4 * n), 0xB4);
            int32_t& size = W(0x690 + 4 * n);
            size = sub(size, core::div(0x7800, mul(rate, 30)));
            gone = size < 1;   // (sub. : a signed word)
        }
        if (gone) {
            state = 0;
            W(0x688) = std::min(add(W(0x688), 1), T(0x820378C8u + 4 * uint32_t(p.f_28)));
        }
    }
}
}  // namespace game
