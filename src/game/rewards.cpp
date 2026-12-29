// What a kill gives: the score, the chain, debris, and (on the harder settings) a shot back.
#include "core/intmath.h"
#include "core/trig.h"
#include "game/enemies.h"
#include <algorithm>

namespace game {

using core::add;
using core::mul;

namespace {
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
}  // namespace

void add_score(ScoreGuess& s, int64_t n) {
    constexpr int64_t kMax = 9999999999;
    s.score += n;
    if (s.score > kMax) s.score = kMax;
    s.score2 += n;
    if (s.score2 > kMax) s.score2 = kMax;
}

void popup_chain(EnemyContext& c) {   // the first free popup
    for (auto& t : c.popups->chain_timer)
        if (t == 0) {
            t = frames(c, 150);
            return;
        }
}

void chain_kill(EnemyContext& c) {   // (the original reads the player from the global 0x8256D840)
    PlayerGuess& pl = *c.player;
    ScoreGuess& s = *c.score;
    if (pl.chain_on_1f4 == 0) return;
    if (s.chain_timer > 0 && s.chain < 9999) {   // still going: one more
        s.chain++;
        if (s.chain > 9999) s.chain = 9999;
        if (s.best_chain < s.chain) s.best_chain = s.chain;
    }
    s.chain_timer = frames(c, 1800);
    pl.chain_1c4 = s.chain;
    if (pl.chain_1c4 % 10 == 0) popup_chain(c);
}

void add_burst(EnemyContext& c, int32_t kind, int32_t x, int32_t y, int32_t pieces) {
    ExplosionsGuess& e = *c.explosions;
    for (int s = 0; s < 15; s++) {
        if (e.burst_kind[size_t(s)] != -1) continue;
        e.burst_kind[size_t(s)] = kind;
        int32_t size = kind == 1 ? 80 : kind == 2 ? 120 : 40;
        for (int32_t k = 0; k < pieces; k++) {   // scattered over a square "size" pixels across
            size_t i = size_t(s * 8 + k);
            int32_t px = add(rand_below(*c.world, size + 1), (x >> 8) - (size >> 1));
            int32_t py = add(rand_below(*c.world, size + 1), (y >> 8) - (size >> 1));
            if (i < e.piece_x.size()) e.piece_x[i] = px, e.piece_y[i] = py, e.piece_state[i] = -1;   // (the original runs on past 8)
        }
        e.burst_count[size_t(s)] = pieces;
        int32_t sh = frames(c, 30) & 63;
        e.burst_timer[size_t(s)] = sh < 32 ? int32_t(uint32_t(pieces) << sh) : 0;
        return;
    }
}

void revenge_shot(EnemyContext& c, int32_t x, int32_t y) {
    const PlayerGuess& pl = *c.player;
    if (pl.difficulty_guess != 3 && pl.difficulty_guess != 4) return;   // 0x822135C8
    EnemyGroup* shots = nullptr;   // the first attached group of type 0x36 (the shots)
    for (auto& g : *c.attached)
        if (g.type == 0x36) {
            shots = &g;
            break;
        }
    if (!shots || x < 0 || x > 0x1AB00 || y < 0 || y > 0xDC00) return;
    EnemyGroup& g = *shots;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;   // a free shot: at the player, speed 3
        int32_t a = core::iatan2(int32_t(uint32_t(pl.x_guess) - uint32_t(x)) >> 8, int32_t(uint32_t(pl.y_guess) - uint32_t(y)) >> 8);
        g.speed_x[i] = core::icos(a) * 3;
        g.speed_y[i] = core::isin(a) * 3;
        g.x[i] = x;
        g.y[i] = y;
        g.f_fc[i] = pl.f_1f8 != 0 ? frames(c, 300) : 0;
        g.f_08--;
        return;
    }
}

void add_ring(EnemyContext& c, int32_t kind, int32_t x, int32_t y) {   // 8 sparks round (x, y)
    ExplosionsGuess& e = *c.explosions;
    for (int s = 0; s < 5; s++) {
        if (e.ring_kind[size_t(s)] != -1) continue;
        e.ring_kind[size_t(s)] = kind;
        int32_t r = kind == 1 ? 42 : kind == 2 ? 70 : 20;
        for (int k = 0; k < 8; k++) {
            int32_t a = 0xC0 + 32 * k;
            size_t i = size_t(s * 8 + k);
            e.ring_x[i] = add(mul(core::icos(a), r), x) >> 8;
            e.ring_y[i] = add(mul(core::isin(a), r), y) >> 8;
            e.ring_state[i] = -1;
        }
        e.ring_timer[size_t(s)] = 0;
        return;
    }
}

void add_big_explosion(EnemyContext& c, int32_t kind, int32_t x, int32_t y) {
    ExplosionsGuess& e = *c.explosions;
    for (size_t i = 0; i < 10; i++) {
        if (e.big_kind[i] != -1) continue;
        e.big_kind[i] = kind;
        e.big_x[i] = x >> 8;
        e.big_y[i] = y >> 8;
        e.big_timer[i] = 0;
        if (kind == 2) bgm_fade_ms(c, 500);
        return;
    }
}

void stage_clear(EnemyContext& c, int32_t y) {   // the last boss is gone: clear the enemies in 100 frames
    ExplosionsGuess& e = *c.explosions;
    if (e.clear_on != 0) return;
    e.clear_y = y >> 8;
    e.clear_f2610 = 0;
    e.clear_on = 1;
    static constexpr uint16_t kA[5] = {0, 0x81, 100, 10, 0x75}, kB[5] = {0, 0x81, 100, 10, 0x71};
    std::copy(kA, kA + 5, e.clear_cmds.begin());
    add_pending(c, &e.clear_cmds[0]);
    std::copy(kB, kB + 5, e.clear_cmds.begin() + 5);
    add_pending(c, &e.clear_cmds[5]);
}

// 0x821D7E30: n shards scattered over a square 40/80/120 pixels across round (x, y) (15 slots at +0xA0)
void add_shards(EnemyContext& c, int32_t kind, int32_t x, int32_t y, int32_t n) {
    auto& w = c.explosions->shards_raw;
    auto put = [&](int64_t off, int32_t v) {   // (the original's shards run on past the slot)
        int64_t i = (off - 0xA0) / 4;
        if (i >= 0 && i < int64_t(w.size())) w[size_t(i)] = v;
    };
    for (int64_t s = 0; s < 15; s++) {
        if (w[size_t(s)] != -1) continue;
        w[size_t(s)] = kind;
        int32_t size = kind == 1 ? 0x50 : kind == 2 ? 0x78 : 0x28;
        for (int64_t j = 0; j < n; j++) {
            put(0xDC + 8 * (5 * s + j), add(rand_below(*c.world, size + 1), sub((x >> 8), size >> 1)));
            put(0xE0 + 8 * (5 * s + j), add(rand_below(*c.world, size + 1), sub((y >> 8), size >> 1)));
        }
        put(0x334 + 4 * s, 0);
        put(0x370 + 4 * s, n);
        return;
    }
}

// 0x821D7F28: 8 points round (x, y), radius 20/42/70 (15 slots at +0x3AC)
void add_rays(EnemyContext& c, int32_t kind, int32_t x, int32_t y) {
    auto& w = c.explosions->rays_raw;
    auto at = [&](uint32_t off) -> int32_t& { return w[(off - 0x3AC) / 4]; };
    for (uint32_t s = 0; s < 15; s++) {
        if (at(0x3AC + 4 * s) != -1) continue;
        at(0x3AC + 4 * s) = kind;
        int32_t r = kind == 1 ? 0x2A : kind == 2 ? 0x46 : 0x14;
        for (uint32_t j = 0; j < 8; j++) {
            int32_t a = int32_t(0x20 * j);
            at(0x3E8 + 64 * s + 8 * j) = add(mul(core::icos(a), r), x) >> 8;
            at(0x3EC + 64 * s + 8 * j) = add(mul(core::isin(a), r), y) >> 8;
        }
        at(0x7A8 + 4 * s) = 0;
        return;
    }
}

// 0x821D84B0: a star: the centre and 8 points at radius 42 (2 slots at +0x1978)
void add_star(EnemyContext& c, int32_t x, int32_t y) {
    auto& w = c.explosions->star_raw;
    auto at = [&](uint32_t off) -> int32_t& { return w[(off - 0x1978) / 4]; };
    for (uint32_t s = 0; s < 2; s++) {
        if (at(0x1978 + 36 * s) != -1) continue;
        at(0x19C0 + 72 * s) = x >> 8;
        at(0x19C4 + 72 * s) = y >> 8;
        at(0x1978 + 36 * s) = 2;
        at(0x1A50 + 36 * s) = -1;
        for (uint32_t j = 1; j <= 8; j++) {
            int32_t a = int32_t(0xC0 + 0x20 * (j - 1));
            at(0x19C0 + 72 * s + 8 * j) = add(mul(core::icos(a), 0x2A), x) >> 8;
            at(0x19C4 + 72 * s + 8 * j) = add(mul(core::isin(a), 0x2A), y) >> 8;
            at(0x1A50 + 36 * s + 4 * j) = -1;
            at(0x1978 + 36 * s + 4 * j) = 1;
        }
        at(0x1A98 + 4 * s) = 0;
        return;
    }
}

// 0x821D88F8: a small diamond at (x, y), turned a random way (3 slots at +0x2428)
void add_diamond(EnemyContext& c, int32_t x, int32_t y) {
    auto& w = c.explosions->diamond_raw;
    auto at = [&](uint32_t off) -> int32_t& { return w[(off - 0x2428) / 4]; };
    x >>= 8, y >>= 8;
    for (uint32_t s = 0; s < 3; s++) {
        if (at(0x2494 + 4 * s) != -1) continue;
        uint32_t q = 0x2428 + 32 * s;
        at(q) = x, at(q + 4) = sub(y, 5), at(q + 8) = add(x, 5), at(q + 12) = y;
        at(q + 16) = x, at(q + 20) = add(y, 5), at(q + 24) = sub(x, 5), at(q + 28) = y;
        at(0x2488 + 4 * s) = add(rand_below(*c.world, 0x40), 0xC0);
        at(0x2494 + 4 * s) = 0;
        return;
    }
}

// 0x821D8C98: debris bursts of kinds 2, 1 and 0 (8 pieces each) at (x, y)
void add_three_bursts(EnemyContext& c, int32_t x, int32_t y) {
    add_burst(c, 2, x, y, 8);
    add_burst(c, 1, x, y, 8);
    add_burst(c, 0, x, y, 8);
}

}  // namespace game
