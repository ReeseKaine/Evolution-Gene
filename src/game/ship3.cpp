// Ship 3: lock-on lasers. While fire is held, up to n targets (n = 0x82037890[level]) are kept in
// the lock-on slots (+0x4FC kind: 0 attached group, 1 main group; +0x53C group; +0x55C enemy; +0x5DC
// state: 0 free, 2 just locked, 1 fired at), the nearest in reach across and above the ship. Each
// locked target is fired at by a homing laser, a "web" (up to n, +0x5BC set while one flies): ten
// points (+0x1FC + 80w, x/y pairs) whose head steers to the target and whose tail follows.
//
// 0x8222B0C0's ship 3 part (fire held), 0x82229C48's (the webs fly, every frame_rate frames), and
// 0x821EFF18 (a web's head within 0x400 of its target hits it for 0x1E).
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include <algorithm>

namespace game {
using core::add;
using core::mul;

namespace {
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t wd(uint32_t base, int32_t i) { return hit_tables::at(base + 4 * uint32_t(i)); }
int32_t quarter(int32_t v) { return core::div(v, 4); }   // (v >> 2, toward zero)

// the group of a lock-on's kind (0 attached, 1 main); none past the arrays (network groups)
EnemyGroup* group_of(EnemyContext& c, int32_t kind, int32_t gi) {
    if (kind == 0) return gi >= 0 && gi < kAttachedCount ? &(*c.attached)[size_t(gi)] : nullptr;
    if (kind == 1) return gi >= 0 && gi < kGroupCount ? &(*c.groups)[size_t(gi)] : nullptr;
    return nullptr;
}
// 0x82149B68: the per-type byte (types 0x37..0x52, 13 columns) of what ship (column) may do
bool type_flag(int32_t col, int32_t type) {
    if (type < 0x37 || type > 0x52) return false;
    return hit_tables::byte_at(0x8200C7D8u + uint32_t((type - 0x37) * 13 + col)) != 0;
}
}  // namespace

// 0x822299F8: may ship 3 lock on to main group g's enemy k
bool ship3_lockable(const EnemyGroup& g, int32_t k) {
    size_t i = size_t(k);
    int32_t t = g.type;
    auto cc0 = [&] { return g.f_cc[i] == 0; };
    if (t == 0x0F && g.f_cc[i] == 1) return false;
    if ((t == 0x19 || t == 0x1A || t == 0x1B) && cc0() && g.f_ec[i] > 2) return false;
    if ((t == 0x1C || t == 0x1D) && cc0()) return false;
    if ((t == 0x1E || t == 0x1F) && g.params[5] > 1000) return false;
    if ((t == 0x20 || t == 0x28 || t == 0x29 || t == 0x2A || t == 0x22 || t == 0x32 || t == 0x33 || t == 0x34 || t == 0x36) && cc0())
        return false;
    if (t == 0x48 && k == 0x3A) return false;
    return true;   // (a network group, index 200 on, asks its object: not ported)
}

void ship3_fire(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *w.word(off); };
    if (W(0x644) != 0) return;
    int32_t n = wd(0x82037890, p.f_28);
    int32_t r30 = mul(c.world->frame_rate(), 30);
    for (int32_t i = 0; i < n; i++) {   // the locked ones spin; their wait runs down
        uint32_t o = 4 * uint32_t(i);
        if (W(0x53C + o) == -1) continue;
        W(0x61C + o) = add(core::div(0xF0, r30), W(0x61C + o)) & 0xFF;
        if (W(0x5FC + o) > 0) W(0x5FC + o) = W(0x5FC + o) - 1;
    }
    // the candidates: n + 1 (the last one falls out), nearest first (unsigned distances)
    struct Cand { int32_t kind = -1, group = -1, k = -1; uint32_t d = 0xFFFFFFFFu; };
    Cand cd[16];
    int32_t m = n + 1;
    auto sort = [&] {   // selection sort of positions 0..n-1 over all m
        for (int32_t q = 0; q < n; q++) {
            int32_t mn = q;
            for (int32_t r = q + 1; r < m; r++)
                if (cd[r].d < cd[mn].d) mn = r;
            std::swap(cd[q], cd[mn]);
        }
    };
    auto dist = [&](const EnemyGroup& g, int32_t k) {
        return uint32_t(int32_t(core::distance(p.pos_x_guess, p.pos_y_guess, g.x[size_t(k)], g.y[size_t(k)])));
    };
    for (int32_t i = 0; i < n; i++) {   // the ones locked now, while they stand
        uint32_t o = 4 * uint32_t(i);
        int32_t gi = W(0x53C + o), kind = W(0x4FC + o), k = W(0x55C + o);
        if (gi < 0) continue;
        EnemyGroup* g = group_of(c, kind, gi);
        if (!g || g->type == -1 || k < 0 || k >= int32_t(g->hp.size()) || g->hp[size_t(k)] <= 0) continue;
        cd[i] = {kind, gi, k, dist(*g, k)};
    }
    // every enemy in reach not locked yet goes in as the last, then the sort
    auto offer = [&](int32_t kind, int32_t count, int32_t gi, int32_t k, const EnemyGroup& g) {
        for (int32_t j = 0; j < n; j++) {
            uint32_t o = 4 * uint32_t(j);
            if (W(0x4FC + o) == kind && W(0x53C + o) == gi && W(0x55C + o) == k) return;
            if (j != n - 1) continue;
            cd[n] = {kind, gi, k, dist(g, k)};
            sort();
            // the one that fell out (looked up in this kind's array, whatever its own kind)
            if (cd[n].group >= 0 && cd[n].group < count) {
                EnemyGroup& e = kind == 0 ? (*c.attached)[size_t(cd[n].group)] : (*c.groups)[size_t(cd[n].group)];
                if (cd[n].k >= 0 && cd[n].k < e.count) e.f_98[size_t(cd[n].k)] = 0;
            }
        }
    };
    auto in_reach = [&](const EnemyGroup& g, size_t i) {
        return add(p.pos_x_guess, -0x1E00) <= g.x[i] && g.x[i] <= add(p.pos_x_guess, 0x1E00) && g.y[i] >= 0 && g.y[i] < 0xF001;
    };
    for (int32_t gi = 0; gi < kAttachedCount; gi++) {
        const EnemyGroup& g = (*c.attached)[size_t(gi)];
        for (int32_t k = 0; k < g.count; k++) {
            int32_t t = g.type;
            bool ok = (t >= 0x37 && type_flag(3, t)) || t == 0x14 || t == 0x15 || t == 0x28 || t == 0x2D;
            if (!ok || g.hp[size_t(k)] <= 0 || !in_reach(g, size_t(k)) || n <= 0) continue;
            offer(0, kAttachedCount, gi, k, g);
        }
    }
    for (int32_t gi = 0; gi < kGroupCount; gi++) {
        const EnemyGroup& g = (*c.groups)[size_t(gi)];
        for (int32_t k = 0; k < g.count; k++) {
            if (g.type == -1 || g.hp[size_t(k)] <= 0 || !ship3_lockable(g, k) || !in_reach(g, size_t(k)) || n <= 0) continue;
            offer(1, kGroupCount, gi, k, g);
        }
    }
    for (int32_t i = 0; i < n; i++) {   // the ones locked already leave the list
        uint32_t o = 4 * uint32_t(i);
        for (int32_t j = 0; j < m; j++) {
            if (W(0x4FC + o) == cd[j].kind && W(0x53C + o) == cd[j].group && W(0x55C + o) == cd[j].k) {
                cd[j] = Cand{};
                break;
            }
        }
    }
    if (n > 0) sort();
    auto lock = [&](int32_t s, const Cand& e) {
        uint32_t o = 4 * uint32_t(s);
        W(0x4FC + o) = e.kind, W(0x53C + o) = e.group, W(0x55C + o) = e.k;
        W(0x5DC + o) = 2, W(0x5FC + o) = 2, W(0x61C + o) = 0;
    };
    for (int32_t j = 0; j < m; j++) {   // each new one: a free slot (from the top), else the farthest fired-at one past it
        if (int32_t(cd[j].d) == -1) break;
        int32_t best = -1, bestd = 0, d = 0;
        bool placed = false;
        for (int32_t s = n - 1; s >= 0; s--) {
            uint32_t o = 4 * uint32_t(s);
            if (W(0x5DC + o) == 0) {
                lock(s, cd[j]);
                placed = true;
                break;
            }
            if (W(0x5DC + o) != 1) continue;
            if (EnemyGroup* g = group_of(c, W(0x4FC + o), W(0x53C + o)); g && W(0x4FC + o) >= 0) {
                int32_t k = W(0x55C + o);
                if (k >= 0 && k < int32_t(g->x.size())) d = int32_t(core::distance(p.pos_x_guess, p.pos_y_guess, g->x[size_t(k)], g->y[size_t(k)]));
            }
            if (int32_t(cd[j].d) <= d && (best == -1 || bestd < d)) best = s, bestd = d;
        }
        if (placed || best < 0) continue;
        uint32_t o = 4 * uint32_t(best);
        int32_t kind = W(0x4FC + o), gi = W(0x53C + o), k = W(0x55C + o);
        if (EnemyGroup* g = (kind == 0 || kind == 1) ? group_of(c, kind, gi) : nullptr)
            if (k >= 0 && k < g->count) g->f_98[size_t(k)] = 0;   // the one let go
        lock(best, cd[j]);
    }
    // fire: from slot +0x63C round, each locked one (waited out, not yet sure to die) gets a web
    for (int32_t i = 0; W(0x640) > 0 && i < n; i++) {
        bool fired = false;
        for (int32_t j = 0; j < n && !fired; j++) {
            int32_t s = core::rem(add(j, W(0x63C)), n);
            uint32_t o = 4 * uint32_t(s);
            int32_t gi = W(0x53C + o), k = W(0x55C + o), kind = W(0x4FC + o);
            if (W(0x5DC + o) == 0 || W(0x5FC + o) != 0) continue;
            EnemyGroup* g = group_of(c, kind, gi);
            if (!g || g->type == -1 || k < 0 || k >= int32_t(g->hp.size())) continue;
            if (g->hp[size_t(k)] <= 0 || g->hp[size_t(k)] <= g->f_98[size_t(k)]) continue;
            int32_t web = -1;
            for (int32_t v = 0; v < n; v++)
                if (W(0x5BC + 4 * uint32_t(v)) == 0) { web = v; break; }
            if (web < 0) return;
            uint32_t v4 = 4 * uint32_t(web), v12 = 12 * uint32_t(web);
            W(0x480 + v12) = mul(add(web >> 1, 6), 0x400);
            W(0x47C + v12) = int32_t((uint32_t(web) << 13) & 0x2000) - 0x1000;
            bool fast = p.speed_x_20 == 0 && p.speed_y_24 == 0 && p.f_20c != 0;
            W(0x484 + v12) = fast ? 5 : 2;
            for (uint32_t q = 0; q < 10; q++) {
                W(0x1FC + 80 * uint32_t(web) + 8 * q) = p.pos_x_guess;
                W(0x200 + 80 * uint32_t(web) + 8 * q) = p.pos_y_guess;
            }
            W(0x5BC + v4) = 1;
            W(0x5DC + o) = 1;
            W(0x4DC + v4) = 0;
            W(0x59C + v4) = k;
            W(0x57C + v4) = gi;
            W(0x51C + v4) = kind;
            W(0x640) = std::max(sub(W(0x640), 1), 0);
            w.fired_11bc = int32_t(uint32_t(add(w.fired_11bc, 1)) & 0x3FFFFFFF);
            W(0x644) = core::div(mul(mul(wd(0x820378AC, p.f_28), c.world->frame_rate()), 30), 30);
            int32_t& r = g->f_98[size_t(k)];   // what it will take: held to the enemy's hp
            r = g->hp[size_t(k)] < add(r, 0x1E) ? g->hp[size_t(k)] : add(r, 0x1E);
            W(0x63C) = core::rem(add(s, 1), n);
            fired = true;
        }
        if (!fired) return;
    }
}

void ship3_move(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& w = *c.locks;
    auto W = [&](uint32_t off) -> int32_t& { return *w.word(off); };
    int32_t rate = core::div(mul(c.world->frame_rate(), 30), 30);
    if (core::rem(c.pglobals->g_e138, rate) != 0) return;
    for (int32_t v = 0; v < wd(0x82037890, p.f_28); v++) {
        uint32_t v4 = 4 * uint32_t(v), v12 = 12 * uint32_t(v);
        if (W(0x5BC + v4) != 1) continue;
        int32_t& vx = W(0x47C + v12);
        int32_t& vy = W(0x480 + v12);
        auto X = [&](uint32_t q) -> int32_t& { return W(0x1FC + 80 * uint32_t(v) + 8 * q); };
        auto Y = [&](uint32_t q) -> int32_t& { return W(0x200 + 80 * uint32_t(v) + 8 * q); };
        int32_t& age = W(0x4DC + v4);
        for (int32_t step = 0; step < W(0x484 + v12); step++) {
            age = std::min(add(age, 1), 10);
            for (uint32_t q = 9; q >= 1; q--) X(q) = X(q - 1), Y(q) = Y(q - 1);
            int32_t kind = W(0x51C + v4), gi = W(0x57C + v4), k = W(0x59C + v4);
            EnemyGroup* g = gi != -1 ? group_of(c, kind, gi) : nullptr;
            if (g && (g->type == -1 || k >= g->count)) g = nullptr;
            if (g && k >= 0 && g->hp[size_t(k)] >= 1 && (vx != 0 || vy != 0)) {   // the head steers to it
                X(0) = add(X(0), vx);
                Y(0) = add(Y(0), vy);
                int32_t tx = g->x[size_t(k)], ty = g->y[size_t(k)];
                if (age < 8) {
                    int32_t left = sub(8, age);
                    vx = quarter(add(core::div(sub(tx, X(0)), left), mul(vx, 3)));
                    vy = quarter(add(core::div(sub(ty, Y(0)), left), mul(vy, 3)));
                } else {
                    vx = quarter(add(mul(sub(tx, X(0)), 3), mul(vx, 2)));
                    vy = quarter(add(mul(sub(ty, Y(0)), 3), mul(vy, 2)));
                }
                if (sub(tx, 0x800) <= X(0) && X(0) <= add(tx, 0x800) && sub(ty, 0x800) <= Y(0) && Y(0) <= add(ty, 0x800)) {
                    X(0) = tx, Y(0) = ty;   // there: it waits for the hit
                    break;
                }
            }
            if (X(0) == X(9) && Y(0) == Y(9)) {   // the tail caught up: the web is done
                vx = 0, vy = 0;
                W(0x484 + v12) = 0;
                W(0x57C + v4) = -1;
                W(0x5FC + v4) = 0;
                W(0x51C + v4) = -1;
                W(0x5BC + v4) = 0;
                age = 0;
                W(0x59C + v4) = -1;
                W(0x640) = std::min(add(W(0x640), 1), wd(0x82037890, p.f_28));
                break;
            }
        }
    }
}
}  // namespace game

// 0x821EFF18: each flying web (one of 0x8202FFD0[level]) whose head comes within 0x400 of its target
// stops there and hits it: the target's lock wears off (+0x98 - 0x1E), and attached types 0x14/15/28/2D
// or the main types (with their own conditions) lose 0x1E. A target gone already lets its lock go
// (0x8222CF38). One left standing throws a spark at the head; one destroyed frees every lock-on on it.
// The outcomes are ship 0's (main_hit), but for the cases written out below.
namespace game {
namespace {
// 0x82149190: the types ship 3 never hits (network objects)
bool ship3_skips(int32_t t) { return (t >= 0x96 && t <= 0x9E) || (t >= 0xA0 && t <= 0xAB); }
}  // namespace

void ship3_hits(EnemyContext& c) {
    PlayerGuess& pl = *c.player;
    LockOnsGuess& lk = *c.locks;
    ExplosionsGuess& ex = *c.explosions;
    auto W = [&](uint32_t off) -> int32_t& { return *lk.word(off); };
    auto se = [&](int32_t id) { play_se(*c.world, id); };
    auto frames = [&](int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); };
    int32_t webs = hit_tables::at(0x8202FFD0u + 4 * uint32_t(pl.f_28));
    for (int32_t w = 0; w < webs; w++) {
        uint32_t o = 4 * uint32_t(w), o12 = 12 * uint32_t(w), o80 = 80 * uint32_t(w);
        int32_t gi = W(0x57C + o);
        if (gi < 0 || (W(0x47C + o12) == 0 && W(0x480 + o12) == 0)) continue;
        int32_t kind = W(0x51C + o), k = W(0x59C + o);
        if (kind != 0 && kind != 1) continue;
        EnemyGroup* gp = group_of(c, kind, gi);
        if (!gp) continue;   // (a network group: not ported)
        EnemyGroup& g = *gp;
        if (kind == 0 ? (g.type >= 0x37 && g.type <= 0x52) : ship3_skips(g.type)) continue;
        if (g.type == -1 || g.count <= k || g.hp[size_t(k)] < 1) {
            release_lock(c, kind, gi, k);
            continue;
        }
        size_t i = size_t(k);
        int32_t hx = W(0x1FC + o80), hy = W(0x200 + o80);
        auto near = [](int32_t a, int32_t b) { return sub(sub(a, b), 0x400) < 0 && sub(sub(b, a), 0x400) < 0; };
        if (!near(hx, g.x[i]) || !near(hy, g.y[i])) continue;
        W(0x47C + o12) = 0;
        W(0x480 + o12) = 0;
        {   // the original's branchless clamp on 64-bit registers: kept only when 0 < v <= 0x80000000
            int64_t v = int64_t(uint32_t(g.f_98[i])) - 0x1E;
            g.f_98[i] = v > 0 && v <= 0x80000000LL ? int32_t(uint32_t(v)) : 0;
        }
        auto worn = [&](size_t j, int32_t by) {
            int32_t h = sub(g.hp[j], by);
            g.hp[j] = h < 0 ? 0 : h;
            return g.hp[j] == 0;
        };
        auto clear_locks = [&] {   // every lock-on slot on this web's target
            for (int32_t s = 0; s < webs; s++) {
                uint32_t q = 4 * uint32_t(s);
                if (W(0x4FC + q) == kind && W(0x51C + o) == kind && W(0x57C + o) == W(0x53C + q) && W(0x59C + o) == W(0x55C + q)) {
                    W(0x5DC + q) = 0;
                    W(0x4FC + q) = W(0x53C + q) = W(0x55C + q) = -1;
                }
            }
        };
        auto spark = [&] { ricochet(c, hx, hy); };
        auto reward = [&](size_t j) {
            int32_t sc = g.score_guess[j];
            add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, sc), 10), sc)));
            chain_kill(c);
        };
        auto plain_reward = [&](size_t j) {
            add_score(*c.score, int64_t(g.score_guess[j]));
            chain_kill(c);
        };
        auto revenge = [&](size_t j) { revenge_shot(c, g.x[j], g.y[j]); };
        auto drops5 = [&](int32_t x, int32_t y) {
            for (int n = 0; n < 5; n++) drop_item(c, x, y);
            pl.f_1d0 = 0;
        };
        auto boss_down = [&](int32_t st) {   // at enemy 0: the stage end, or three bursts, the items and the end
            if (stage_may_end(c)) {
                g.f_cc[0] = st;
                start_stage_end(c, g.x[0], g.y[0]);
                return;
            }
            add_three_bursts(c, g.x[0], g.y[0]);
            if (pl.f_1cc != 0) drops5(g.x[0], g.y[0]);
            free_enemy_group(c, g);
        };
        auto last_boss = [&](int32_t at_y) {
            if (g.f_11c == 0) return;
            for (int32_t n = 0; n < kGroupCount; n++) {
                const EnemyGroup& e = (*c.groups)[size_t(n)];
                if (g.index_guess != n && e.type != -1 && e.f_11c != 0) return;
            }
            stage_clear(c, at_y);
        };

        if (kind == 0) {   // attached: only 0x14/15/28/2D
            int32_t t = g.type;
            if (t != 0x14 && t != 0x15 && t != 0x28 && t != 0x2D) continue;
            if (!worn(i, 0x1E)) { spark(); continue; }
            clear_locks();
            reward(i);
            add_big_explosion(c, 0, g.x[i], g.y[i]);
            se(0x77);
            g.f_cc[i] = 0;
            g.f_08 = std::min(add(g.f_08, 1), g.count);
            if (g.f_08 == g.count && g.slots[0] == -1) free_enemy_group(c, g);
            continue;
        }

        int32_t t = g.type, cc0 = g.f_cc[0];
        // the states that take no hit (no spark either)
        bool immune = false;
        switch (t) {
        case 2: immune = g.state[i] > 0x12 && g.state[i] < 0x16 && g.f_ec[i] <= frames(0xA8C); break;
        case 10: immune = !(g.f_cc[i] == 1 || (g.f_cc[i] == 0 && g.f_ec[i] < frames(0x5A))); break;
        case 0x0B: immune = cc0 != 1 && cc0 != 3; break;
        case 0x0F: immune = cc0 == 1; break;
        case 0x19: case 0x1A: case 0x1B: immune = cc0 == 0 && frames(0x5A) <= g.f_ec[0]; break;
        case 0x1C: case 0x1D: case 0x20: case 0x28: case 0x29: case 0x2A:
        case 0x32: case 0x33: case 0x34: case 0x36: immune = cc0 == 0; break;
        case 0x1E: case 0x1F: immune = g.params[5] > 1000; break;
        case 0x22: immune = g.f_cc[i] == 0; break;
        case 0x2E: immune = !((g.f_cc[i] != 0 || g.f_ec[i] < frames(0x5A)) && g.f_cc[i] != 2); break;
        case 0x48: immune = k == 0x3A; break;
        default: break;
        }
        if (immune) continue;

        switch (t) {
        case 2: case 5: case 6: case 7: case 8: case 10: case 0x0B: case 0x0E: case 0x0F: case 0x10: case 0x11:
        case 0x12: case 0x13: case 0x14: case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F:
        case 0x20: case 0x24: case 0x25: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A:
        case 0x0C: case 0x0D: case 0x16: case 0x50: case 0x17: case 0x2D: case 0x3C: case 0x2E:
        case 0x32: case 0x33: case 0x34: case 0x35: {   // ship 0's outcome
            bool dies = sub(g.hp[i], 0x1E) <= 0;
            if (dies) clear_locks();
            if (main_hit(c, g, k, true, 0x1E)) spark();
            break;
        }
        case 0x2C: case 0x38: {   // the core takes the rest, letting their locks go
            bool dies = sub(g.hp[i], 0x1E) <= 0;
            if (dies) {
                clear_locks();
                if (k == 0)
                    for (int32_t j = 1; j < g.count; j++)
                        if (g.hp[size_t(j)] > 0) release_lock(c, 1, gi, j);
            }
            if (main_hit(c, g, k, true, 0x1E)) spark();
            break;
        }
        case 0x18:   // any part: the body scatters
            if (!worn(i, 0x1E)) { spark(); break; }
            reward(i);
            clear_locks();
            g.f_cc[i] = 3;
            g.f_08 = sub(g.f_08, 1);
            for (int32_t j = 1; j < g.count; j++) {
                g.f_cc[size_t(j)] = 0;
                g.speed_x[size_t(j)] = mul(g.speed_x[size_t(j)], -10);
                g.speed_y[size_t(j)] = mul(g.speed_y[size_t(j)], -10);
            }
            revenge(i);
            break;
        case 0x21: {   // a hit speeds it up; it stands while hp > the new speed
            g.params[2] = add(mul(g.params[3], 0x1E), g.params[2]);
            g.f_14 = g.f_10;
            int32_t q = g.params[3] == 0 ? 0 : core::div(g.params[2], g.params[3]);   // (the original traps on 0)
            if (int64_t(uint32_t(g.hp[i])) - int64_t(q) > 0) { spark(); break; }
            clear_locks();
            break;
        }
        case 0x22:   // the whole chain goes
            if (!worn(i, 0x1E)) { spark(); break; }
            reward(i);
            clear_locks();
            add_ring(c, 1, g.x[0], g.y[0]);
            se(0x7B);
            for (int32_t j = 1; j < g.count; j++) add_trail(c, 0, g.x[size_t(j)], g.y[size_t(j)], 5);
            revenge(i);
            free_enemy_group(c, g);
            break;
        case 0x23: {   // the bomb carrier
            if (!worn(i, 0x1E)) { spark(); break; }
            reward(i);
            clear_locks();
            int32_t r = c.world->frame_rate();
            pl.bomb_1e8 = core::div(mul(g.params[2], 30), mul(r, 30));
            pl.f_1f0 = 2;
            pl.bomb_1ec = frames(600);
            add_diamond(c, g.x[0], g.y[0]);
            se(0x73);
            revenge(i);
            free_enemy_group(c, g);
            bgm_fade_ms(c, 1000);
            break;
        }
        case 0x2B:
            if (!worn(i, 0x1E)) { spark(); break; }
            reward(i);
            clear_locks();
            add_burst(c, 1, g.x[i], g.y[i], 4);
            se(0x7B);
            g.f_08 = sub(g.f_08, 1);
            if (g.f_08 == 0 && g.f_0c != 0) {
                add_score(*c.score, int64_t(add(core::div(mul(pl.chain_1c4, g.score_guess[0]), 10), g.score_guess[0])));
                add_cloud(c, g.x[0], g.y[0]);
                se(0x7A);
                g.f_cc[0] = 1;
            }
            revenge(i);
            break;
        case 0x36: {   // any part: the core stops and falls
            if (!worn(i, 0x1E)) { spark(); break; }
            reward(i);
            clear_locks();
            g.f_cc[0] = 4;
            g.speed_x[0] = 0;
            g.speed_y[0] = 0xC0;
            int32_t& nx = ex.next_10c;
            ex.spark10c_owner[size_t(nx)] = g.index_guess;
            g.params[5] = nx;
            for (int j = 0; j < 10; j++) ex.spark10c_state[size_t(nx * 10 + j)] = -1;
            nx = core::rem(add(nx, 1), 5);
            revenge(i);
            break;
        }
        case 0x37: {   // the core only in state 4, the ring parts (by 3) only in state 3
            if (k == 0 ? cc0 != 4 : cc0 != 3) { spark(); break; }
            if (!worn(i, k == 0 ? 0x1E : 3)) break;
            reward(i);
            clear_locks();
            if (k != 0) break;
            add_row(c, g.x[0], g.y[0]);
            last_boss(g.y[0]);
            revenge(0);
            se(0x7C);
            free_enemy_group(c, g);
            break;
        }
        case 0x46:
            if (!worn(i, 0x1E)) { spark(); break; }
            plain_reward(i);
            clear_locks();
            boss_down(9);
            break;
        case 0x47:
            if (!worn(i, 0x1E)) { spark(); break; }
            clear_locks();
            if (k != 0) {
                reward(i);
                add_trail(c, 1, g.x[i], g.y[i], 5);
                se(0x79);
                g.f_cc[i] = 0;
                g.f_08 = sub(g.f_08, 1);
                revenge(i);
                break;
            }
            plain_reward(0);
            if (stage_may_end(c)) {
                g.f_cc[0] = 0xD;
                g.f_ec[0] = 0;
                start_stage_end(c, g.x[0], g.y[0]);
                break;
            }
            add_three_bursts(c, g.x[0], g.y[0]);
            for (size_t b = 0; b < 4; b++) {
                int32_t& on = pl.f_4c8[4 + 4 * b];
                if (on == 0) continue;
                on = 0;
                add_explosion(c, pl.f_4c8[1 + 4 * b], pl.f_4c8[2 + 4 * b]);
            }
            if (pl.f_1cc != 0) drops5(g.x[0], g.y[0]);
            if (int32_t s = g.slots[3]; s >= 0 && s < kGroupCount) {
                release_group_locks(c, (*c.groups)[size_t(s)]);
                free_enemy_group(c, (*c.groups)[size_t(s)]);
            }
            if (int32_t s = g.slots[1]; s >= 0 && s < kAttachedCount) free_enemy_group(c, (*c.attached)[size_t(s)]);
            free_enemy_group(c, g);
            break;
        case 0x48: {
            if (!worn(i, 0x1E)) { spark(); break; }
            clear_locks();
            if (k == 1) {   // the core
                plain_reward(1);
                boss_down(5);
                break;
            }
            auto lasting = [&] { g.f_ec[i] = frames(0xE10); };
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
                break;
            }
            revenge(i);
            break;
        }
        case 0x49:
            if (!worn(i, 0x1E)) { spark(); break; }
            plain_reward(i);
            clear_locks();
            boss_down(0x1A);
            break;
        case 0x4A: {   // hp and +0x78 wear apart
            bool gone = worn(i, 0x1E);
            int32_t h = sub(g.f_78[i], 0x1E);
            g.f_78[i] = h < 0 ? 0 : h;
            if (!gone) { spark(); break; }
            clear_locks();
            g.f_08 = sub(g.f_08, 1);
            if (k >= 0 && k <= 0x13) {
                reward(i);
                add_burst(c, 1, g.x[i], g.y[i], 4);
                se(0x79);
                bool any = false;
                for (size_t j = 0; j < 20 && !any; j++) any = g.hp[j] > 0;
                if (!any) bgm_fade_ms(c, 500);
            } else if (k >= 0x14 && k <= 0x1B) {
                reward(i), add_star(c, g.x[i], g.y[i]), se(0x7A);
            } else if (k >= 0x1C && k <= 0x3B) {
                reward(i), add_big_explosion(c, 2, g.x[i], g.y[i]), se(0x7C);
            }
            if (g.f_08 != 0) {
                revenge(i);
                break;
            }
            add_score(*c.score, 300000);
            chain_kill(c);
            if (stage_may_end(c)) {
                g.params[0] = 10;
                start_stage_end(c, 0xD500, 0x7800);
                break;
            }
            add_three_bursts(c, int32_t(uint32_t(g.params[9]) << 8), add(int32_t(uint32_t(g.params[10]) << 8), g.params[12]));
            if (pl.f_1cc != 0) drops5(0xD500, 0x7800);
            free_enemy_group(c, g);
            break;
        }
        case 0x4B: {
            if (k != 0 && (cc0 == 0x15 || cc0 == 0x16) && g.hp[i] == 0x1000) {
                int32_t r = c.world->frame_rate();
                if (add(mul(core::div(mul(g.f_ec[1], 30), mul(r, 30)), 0x100), g.y[i]) < 0xD800) break;
            }
            if (!worn(i, 0x1E)) { spark(); break; }
            clear_locks();
            if (k == 0) break;
            if (cc0 >= 2 && cc0 <= 9) {
                g.f_08 = sub(g.f_08, 1);
                add_big_explosion(c, 1, g.x[i], g.y[i]);
                se(0x79);
                g.f_cc[i] = 3;
                g.f_ec[i] = 0;
                revenge(i);
            } else if (cc0 == 0x15 || cc0 == 0x16) {
                g.hp[1] = 1;
            }
            break;
        }
        default:
            break;
        }
    }
}
}  // namespace game
