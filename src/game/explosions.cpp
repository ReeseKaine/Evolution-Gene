// 0x821D8D00: each frame, every explosion's pieces step through their frames (a frame lasts the
// table 0x8202B498's count for the piece's kind, times the frame rate); the timed effects set pieces
// off one by one with a crackle (sound 0x7A) and end with a bang (0x7C / 0x7D); then the diamonds,
// the 30 score labels, the stage-clear banner and the chain popups count on.
//
// Written over the object's words as the original addresses them (ExplosionsGuess::word), since its
// loops walk the lists by word index.
#include "core/intmath.h"
#include "game/enemies.h"
#include "core/trig.h"
#include <algorithm>

namespace game {

using core::add;
using core::mul;

namespace {
// 0x8202B498: frames a piece shows each picture for, by its kind (0 from 11 on: the original traps).
// Kind -1 (a piece that stays) reads the word before: 3000000, with the table before that further back.
const int32_t kFrames[8 + 11] = {1200000, 1400000, 1600000, 1800000, 2000000, 2200000, 2400000, 3000000,
                                 7, 8, 10, 47, 14, 16, 10, 14, 16, 18, 20};

struct Step {
    EnemyContext& c;
    ExplosionsGuess& e;
    int32_t rate;

    int32_t& w(int32_t i) { return *e.word(uint32_t(i) * 4); }
    int32_t r30(int32_t n) const { return core::div(mul(rate, n), 30); }   // n frames at 30 a second
    int32_t shift() const { return r30(30) & 0x3F; }
    // the frames one picture of kind k lasts
    int32_t period(int32_t k) const { return core::div(mul(mul(k >= -8 && k < 11 ? kFrames[k + 8] : 0, rate), 30), 30); }
    // a piece's frame counter on by one; round to 0 is the end (-1, and false)
    bool tick(int32_t& v, int32_t kind) {
        v = core::rem(add(v, 1), period(kind));
        if (v != 0) return true;
        v = -1;
        return false;
    }
    void sound(int32_t id, int32_t x, int32_t y) { play_se_at(*c.world, id, x, y, 0); }

    // single-picture lists: n slots of kinds at k, timers at t
    void simple(int32_t k, int32_t t, int32_t n) {
        for (int32_t s = 0; s < n; s++) {
            int32_t kind = w(k + s);
            if (kind == -1) continue;
            int32_t v = core::rem(add(w(t + s), 1), period(kind));
            w(t + s) = v;
            w(k + s) = v == 0 ? -1 : kind;
        }
    }
    // the bursts and trails: 15 slots of up to 8 pieces; kinds at k, piece states at st + 8s, timers
    // at tm, counts at tm + 15, piece points (pairs of words) from pts + 16s. The timer counts down
    // (pieces << the rate): each step lets the next piece off.
    void falling(int32_t k, int32_t st, int32_t tm, int32_t pts) {
        int32_t r = shift();
        for (int32_t s = 0; s < 15; s++) {
            int32_t kind = w(k + s);
            if (kind == -1) continue;
            int32_t& timer = w(tm + s);
            int32_t lo = timer >> r;
            for (int32_t j = sub(w(tm + 15 + s), 1); lo <= j; j--) {
                int32_t& v = w(st + 8 * s + j);
                if (v >= 0) tick(v, kind);
            }
            if (timer > 0) {
                timer = sub(timer, 1);
                if ((r30(30) & timer) == 0) {
                    int32_t i = add(timer >> r, 8 * s);
                    sound(0x7A, w(pts + 2 * i), w(pts + 2 * i + 1));
                    w(st + i) = 0;
                }
            }
            if (w(st + 8 * s) < 0 && timer == 0) w(k + s) = -1;
        }
    }
    static int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }

    // the timed effects with a bang: n slots of `size` pieces; kinds at k + size*s (one per piece),
    // states at st + size*s, timers at tm + s, the centre at ctr + 2*size*s, the pieces' points from
    // pts + 2*size*s (piece 1 on). Pieces go off while the timer is under `last` frames, the bang at
    // `bang`; after the bang (piece 0 done) the effect ends.
    void timed(int32_t k, int32_t st, int32_t tm, int32_t ctr, int32_t pts, int32_t size, int32_t n, int32_t last, int32_t bang) {
        int32_t r = shift();
        for (int32_t s = 0; s < n; s++) {
            int32_t base = size * s;
            if (w(k + base) == -1) continue;
            for (int32_t j = 0; j < size; j++) {
                int32_t& v = w(st + base + j);
                if (v >= 0) tick(v, w(k + base + j));
            }
            int32_t& timer = w(tm + s);
            timer = add(timer, 1);
            if ((r30(30) & timer) != 0) {
                if (timer < r30(last)) {
                    int32_t i = add(timer >> r, base);
                    sound(0x7A, w(pts + 2 * i), w(pts + 2 * i + 1));
                    w(st + 1 + i) = 0;
                } else if (timer == r30(bang)) {
                    sound(0x7C, w(ctr + 2 * base), w(ctr + 2 * base + 1));
                    w(st + base) = 0;
                }
            }
            if (w(st + base) < 0 && timer >= r30(bang)) w(k + base) = -1;
        }
    }
    // the clouds: like timed, but as many pieces as the count (at tm + 2), and the bang 300 frames
    // after the last piece; the wide ones' pieces (from 1) rise as they go
    void clouds(int32_t k, int32_t st, int32_t tm, int32_t ctr, int32_t pts, int32_t size, bool rise) {
        int32_t r = shift();
        for (int32_t s = 0; s < 2; s++) {
            int32_t base = size * s;
            if (w(k + base) == -1) continue;
            int32_t n = w(tm + 2 + s);
            for (int32_t j = 0; j < n; j++) {
                int32_t& v = w(st + base + j);
                if (v < 0) continue;
                if (tick(v, w(k + base + j)) && rise && j != 0) {
                    int32_t& y = w(ctr + 2 * (base + j) + 1);
                    y = add(core::div(0x1E0, mul(rate, 30)), y);
                }
            }
            int32_t& timer = w(tm + s);
            timer = add(timer, 1);
            int32_t lim = int32_t(uint32_t(sub(n, 1)) << r), end = add(lim, r30(300));
            if ((r30(30) & timer) == 0) {
                if (timer < lim) {
                    int32_t i = add(timer >> r, base);
                    sound(0x7A, w(pts + 2 * i), w(pts + 2 * i + 1));
                    w(st + 1 + i) = 0;
                } else if (timer == end) {
                    sound(0x7D, w(ctr + 2 * base), w(ctr + 2 * base + 1));
                    w(st + base) = 0;
                }
            }
            if (w(st + base) < 0 && timer >= end) w(k + base) = -1;
        }
    }
    // the rows: 5 of 9 pieces; four pairs go off at 300, 360, 420 and 480 frames
    void rows() {
        for (int32_t s = 0; s < 5; s++) {
            int32_t b = 9 * s;
            if (w(0x523 + b) == -1) continue;
            for (int32_t j = 0; j < 9; j++) {
                int32_t& v = w(0x5AA + b + j);
                if (v >= 0) tick(v, w(0x523 + b + j));
            }
            int32_t& timer = w(0x5D7 + s);
            timer = add(timer, 1);
            int32_t pt = 0x552 + 18 * s;   // points 1, 3, 5, 7
            const int32_t at[4] = {300, 0x168, 0x1A4, 0x1E0};
            for (int32_t q = 0; q < 4; q++)
                if (timer == r30(at[q])) {
                    sound(0x7A, w(pt + 4 * q), w(pt + 4 * q + 1));
                    w(0x5AB + b + 2 * q) = 0;
                    w(0x5AC + b + 2 * q) = 0;
                    break;
                }
            if (w(0x5B2 + b) < 0 && timer >= r30(0x1E0)) w(0x523 + b) = -1;
        }
    }
    // the rings: 5 of 8 pieces; each step of the rate sets the next off, the ring ends after 450
    void rings() {
        int32_t r = shift();
        for (int32_t s = 0; s < 5; s++) {
            int32_t b = 8 * s;
            int32_t kind = w(0x5DC + s);
            if (kind == -1) continue;
            for (int32_t j = 0; j < 8; j++) {
                int32_t& v = w(0x631 + b + j);
                if (v >= 0) tick(v, kind);
            }
            int32_t& timer = w(0x659 + s);
            timer = add(timer, 1);
            if ((timer >> r) < 8 && (r30(30) & timer) != 0) {
                int32_t i = add(timer >> r, b);
                sound(0x7A, w(0x5E1 + 2 * i), w(0x5E2 + 2 * i));
                w(0x631 + i) = 0;
            }
            if (w(0x638 + b) < 0 && timer >= r30(0x1C2)) w(0x5DC + s) = -1;
        }
    }
};
}  // namespace

void update_explosions(EnemyContext& c) {   // 0x821D8D00
    Step st{c, *c.explosions, c.world->frame_rate()};
    st.simple(0x00, 0x1E, 10);     // the big ones
    st.simple(0x28, 0xCD, 15);     // the shards
    st.simple(0xEB, 0x1EA, 15);    // the rays
    st.falling(0x1F9, 0x2F8, 0x370, 0x208);   // the bursts
    st.falling(0x38E, 0x48D, 0x505, 0x39D);   // the trails (their pieces from 1)
    st.rows();
    st.rings();
    st.timed(0x65E, 0x694, 0x6A6, 0x670, 0x672, 9, 2, 0x1E0, 0x32A);    // the stars
    st.timed(0x6A8, 0x70E, 0x730, 0x6CA, 0x6CC, 17, 2, 0x3C0, 0x50A);   // the 17-piece ones
    st.clouds(0x732, 0x798, 0x7BA, 0x754, 0x756, 17, false);
    st.clouds(0x7BE, 0x8B4, 0x906, 0x810, 0x812, 41, true);
    ExplosionsGuess& e = *c.explosions;
    for (size_t i = 0; i < 3; i++) {   // the diamonds' clocks (to 1170 frames)
        int32_t& v = e.diamond_raw[size_t(0x925 - 0x90A) + i];
        if (v >= 0) v = v == st.r30(0x492) ? -1 : add(v, 1);
    }
    for (auto& t : e.timer) t = t < 1 ? 0 : t - 1;
    switch (e.clear_on) {   // the stage-clear banner: 240 frames in, 480 up, 1920 out
    case 1:
        e.clear_f2610 = add(e.clear_f2610, 1);
        if (e.clear_f2610 == st.r30(0xF0)) e.clear_f2610 = 0, e.clear_on = 2;
        break;
    case 2:
        e.clear_f2610 = add(e.clear_f2610, 1);
        if (e.clear_f2610 == st.r30(0x1E0)) e.clear_on = 3, e.clear_f2610 = st.r30(0x780);
        break;
    case 3:
        e.clear_f2610 = Step::sub(e.clear_f2610, 1);
        if (e.clear_f2610 == 0) e.clear_on = 0;
        break;
    default:
        break;
    }
    for (auto& t : e.chain_timer) t = t < 1 ? 0 : t - 1;
}

}  // namespace game

namespace game {

// ---- the stage end ----

void end_blast(ExplosionsGuess& e, EnemyWorld& w, int32_t kind, int32_t x, int32_t y) {   // 0x821D8BB8
    for (size_t i = 1; i < 50; i++) {   // the first free of blasts 1-49 (none free: nothing)
        if (e.end_raw[1 + i] != -1) continue;
        e.end_raw[1 + i] = kind;
        e.end_raw[51 + 2 * i] = x >> 8;
        e.end_raw[52 + 2 * i] = y >> 8;
        play_se_at(w, 0x7A, x >> 8, y >> 8, 0);
        return;
    }
}

namespace {
// 0x82213EB0: the 16 sparks start (four rand()s each)
void sparks_start(EnemyWorld& w, std::array<int32_t, 160>& s) {
    for (size_t k = 0; k < 16; k++) {
        int32_t* e = &s[10 * k];
        e[0] = int32_t(uint32_t(w.rand()) % 0x28);
        e[1] = 0;
        uint32_t r = uint32_t(w.rand());
        e[2] = int32_t(r % 0x1AB);
        e[3] = 0;
        e[4] = int32_t(r % 0x1AB);
        e[5] = int32_t(uint32_t(w.rand()) % 0xA0 + 0x14);
        int32_t u = int32_t(uint32_t(w.rand()) % 0x78) - 0x3C;
        e[6] = add(e[4], u);
        e[8] = add(e[4], u);
        e[7] = add(u < 0 ? -u : u, e[5]);
        e[9] = 0xF0;
    }
}

// the attached group's enemy k blown up: after it, is the group freed? (by whether its parent main
// group still holds it in the slot the type keeps it in)
struct EndPick {
    EnemyContext& c;
    ExplosionsGuess& e;
    // the attached group's +0x08 on by one (no more than its count): all gone?
    static bool all_gone(EnemyGroup& g) {
        g.f_08 = std::min(add(g.f_08, 1), g.count);
        return g.f_08 == g.count;
    }
    // still held in its parent's slot n (no parent: not held)
    bool held(const EnemyGroup& g, size_t n) const {
        int32_t p = g.slots[0];
        return p != -1 && g.index_guess == (*c.groups)[size_t(p)].slots[n];
    }
    void blast(int32_t kind, const EnemyGroup& g, size_t k) { end_blast(e, *c.world, kind, g.x[k], g.y[k]); }

    void attached(EnemyGroup& g, int32_t gi, size_t k) {
        switch (g.type) {
        case 0: case 1: case 3: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
            blast(0, g, k);
            g.f_cc[k] = -1;
            if (!all_gone(g) || held(g, 0)) return;
            break;
        case 2:
            blast(0, g, 0);
            g.f_cc[0] = 0;
            if (g.slots[0] != -1) {   // held in any of its parent's slots 1-7
                for (size_t n = 1; n < 8; n++)
                    if (held(g, n)) return;
            }
            break;
        case 4:
            blast(0, g, 0);
            g.f_cc[0] = 0;
            if (held(g, 0)) return;
            break;
        case 8: case 10: case 0xB: case 0xC: case 0xD: case 0xF: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36: {
            blast(0, g, k);
            g.f_cc[k] = 0;
            bool gone = all_gone(g);
            if (g.type == 0x36 || !gone || held(g, 0)) return;
            break;
        }
        case 9: case 0xE: case 0x17: case 0x25: case 0x24:
            blast(g.type == 0x24 ? 1 : 0, g, k);
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, 0)) return;
            break;
        case 0x14: case 0x15: case 0x28: case 0x2D:
            blast(0, g, k);
            if (c.player->mode_04 == 3) release_lock(c, 0, gi, int32_t(k));
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, 0)) return;
            break;
        case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34: {
            blast(1, g, k);
            g.f_cc[k] = 0;
            size_t n = g.type == 0x27 ? 2 : (g.type == 0x16 || g.type == 0x18) ? 0 : 1;
            if (!all_gone(g) || held(g, n)) return;
            break;
        }
        case 0x1E: case 0x32:
            blast(0, g, k);
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, g.type == 0x1E ? 0 : 2)) return;
            break;
        case 0x1F:
            blast(0, g, k);
            g.f_cc[0] = 0;
            if (!all_gone(g) || held(g, 0)) return;
            break;
        case 0x22: case 0x35:
            blast(0, g, k);
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, g.type == 0x22 ? 1 : 2)) return;
            break;
        case 0x26: case 0x2E:
            blast(0, g, k);
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, 1)) return;
            break;
        case 0x2A: case 0x2B: case 0x2C: {   // out along its arm: params[k] long at the angle params[k + 4]
            int32_t len = g.params[k], a = g.params[k + 4];
            int32_t ox = mul(core::icos(a), len), oy = mul(core::isin(a), len);
            end_blast(e, *c.world, 0, add(g.x[k], ox / 2), add(g.y[k], oy / 2));
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, size_t(g.type - 0x2A + 2))) return;
            break;
        }
        case 0x2F:
            blast(0, g, k);
            g.f_cc[k] = 0;
            if (!all_gone(g) || held(g, 2)) return;
            break;
        default:
            return;
        }
        free_enemy_group(c, g);
    }
};
}  // namespace

void start_end_sparks(EnemyWorld& w, std::array<int32_t, 160>& s) { sparks_start(w, s); }

void stage_end(EnemyContext& c) {   // 0x821DB908
    ExplosionsGuess& e = *c.explosions;
    PlayerGuess& pl = *c.player;
    int32_t rate = c.world->frame_rate();
    auto r30 = [&](int32_t n) { return core::div(mul(rate, n), 30); };
    int32_t& state = e.end_raw[0];
    int32_t& timer = e.end_3968;
    switch (state) {
    case 0:   // a wait: at 10 seconds the fanfare (sound 0x81), at 14 on to state 1
        timer = add(timer, 1);
        if (timer == r30(300)) {
            pl.f_1f0 = r30(60);
            play_se(*c.world, 0x81);
        } else if (timer == r30(0x1A4)) {
            timer = 0;
            state = 1;
        }
        return;
    case 1:
        break;
    case 2:   // the sparks fly
        timer = add(timer, -1);
        if (timer == 0) {
            pl.f_1f0 = r30(60);
            state = 3;
            timer = r30(0x78);
            return;
        }
        for (size_t k = 0; k < 16; k++) e.end_sparks[10 * k + 1] = add(e.end_sparks[10 * k + 1], 1);
        return;
    case 3:   // then every group goes, the music stops and the last two sounds
        timer = add(timer, -1);
        if (timer != 0) return;
        for (EnemyGroup& g : *c.groups) free_enemy_group(c, g);
        for (EnemyGroup& g : *c.attached) free_enemy_group(c, g);
        state = 4;
        e.end_raw[51] >>= 8;
        e.end_raw[52] >>= 8;
        c.world->bgm_stop_guess();
        if (e.end_3c28 == 0) play_se(*c.world, 0x83), play_se(*c.world, 0x84);
        bgm_fade_ms(c, 5000);
        return;
    case 4:   // the blasts play out
        timer = add(timer, 1);
        for (size_t i = 0; i < 50; i++) {
            int32_t& k = e.end_raw[1 + i];
            if (k == -1) continue;
            int32_t p = core::div(mul(mul(k >= -8 && k < 11 ? kFrames[k + 8] : 0, rate), 30), 30);
            if (core::rem(timer, p) == 0) k = -1;
        }
        return;
    default:   // (ship 9 for rules 6)
        if (pl.f_214 == 0 && pl.f_218 == 2 && pl.rules_21c == 6) {
            weapons_reset(c);
            pl.mode_04 = 9;
            weapons_reset(c);
        }
        return;
    }
    // state 1: every other tick (the timer flips between 0 and the rate), blow up the enemy farthest
    // from the point; none left: the sparks, and state 2
    timer = r30(30) ^ timer;
    if (timer != 0) return;
    int32_t px = e.end_raw[51], py = e.end_raw[52];
    int32_t found = -1, best = 0, gi = -1;
    size_t at = size_t(-1);
    auto consider = [&](int32_t list, int32_t g, size_t k, int32_t x, int32_t y) {
        int32_t d = int32_t(core::distance(px, py, x, y));
        if (found == -1 || best < d) found = list, at = k, gi = g, best = d;
    };
    for (int32_t a = 0; a < kAttachedCount; a++) {
        EnemyGroup& g = (*c.attached)[size_t(a)];
        int32_t t = g.type;
        if (t < 0 || t > 0x36) continue;
        if (t == 2 || t == 4 || t == 0x1F) {
            if (g.f_cc[0] != 0) consider(0, a, 0, g.x[0], g.y[0]);
            continue;
        }
        bool any = t == 0 || t == 1 || t == 3 || t == 5 || t == 6 || t == 7 || t == 0x1D || t == 0x20 || t == 0x30;
        for (int32_t k = 0; k < g.count; k++) {
            size_t j = size_t(k);
            if (any ? g.f_cc[j] == -1 : g.f_cc[j] == 0) continue;
            if (t >= 0x2A && t <= 0x2C) {
                int32_t len = g.params[j], ang = g.params[j + 4];
                consider(0, a, j, add(g.x[j], mul(core::icos(ang), len) / 2), add(g.y[j], mul(core::isin(ang), len) / 2));
            } else {
                consider(0, a, j, g.x[j], g.y[j]);
            }
        }
    }
    for (int32_t m = 0; m < kGroupCount; m++) {
        EnemyGroup& g = (*c.groups)[size_t(m)];
        int32_t t = g.type;
        if (t == -1 || t == 0x49 || t == 0x4A) continue;
        // 0x48: its parts 2-0x3A (whatever its count); 0x46, 0x47, 0x4B: all but the body
        size_t lo = t == 0x48 ? 2 : (t == 0x46 || t == 0x47 || t == 0x4B) ? 1 : 0;
        size_t hi = t == 0x48 ? 0x3B : size_t(std::max(g.count, 0));
        for (size_t k = lo; k < hi && k < g.hp.size(); k++)
            if (g.hp[k] > 0) consider(1, m, k, g.x[k], g.y[k]);
    }
    if (c.game_mode_guess == 16 && c.world->net_end_pick_guess(found, px, py, best)) found = 2;
    if (found == 2) return;
    if (found == -1) {
        timer = r30(0xA8C);
        sparks_start(*c.world, e.end_sparks);
        state = 2;
        if (pl.f_214 == 0 && pl.f_218 == 2 && pl.rules_21c == 6) return;
        if (e.end_3c28 != 0) return;
        play_se(*c.world, 0x82);
        return;
    }
    if (found == 1) {
        EnemyGroup& g = (*c.groups)[size_t(gi)];
        int32_t t = g.type;
        bool plain = (t >= 0 && t <= 0x2E) || t == 0x3C || t == 0x50 || (t >= 0x32 && t <= 0x38);
        if (!plain) {
            if (t < 0x46 || t > 0x4B) return;
            if (t == 0x47) g.f_cc[at] = 0;
        }
        end_blast(e, *c.world, 1, g.x[at], g.y[at]);
        if (pl.mode_04 == 3) release_lock(c, 1, gi, int32_t(at));
        g.hp[at] = 0;
        return;
    }
    EndPick{c, e}.attached((*c.attached)[size_t(gi)], gi, at);
}

}  // namespace game

// ---- groups whose time is up (0x821D78D0) ----

namespace game {
namespace {
bool in(int32_t t, std::initializer_list<int32_t> l) {
    for (int32_t v : l)
        if (v == t) return true;
    return false;
}

void attached_expire(EnemyContext& c) {   // 0x821D36E0
    for (int32_t a = 0; a < kAttachedCount; a++) {
        EnemyGroup& g = (*c.attached)[size_t(a)];
        int32_t t = g.type;
        if (t == -1 || t == 0x36) continue;
        g.timer = add(g.timer, -1);   // (32-bit mode: CR0 from the low word, so below 1 runs out)
        if (g.timer >= 1) continue;
        auto each = [&](auto live, auto at) {
            for (int32_t k = 0; k < g.count; k++)
                if (live(size_t(k))) at(size_t(k));
        };
        auto blast = [&](size_t k) { add_explosion(c, g.x[k], g.y[k]); };
        if (in(t, {0, 1, 3, 5, 6, 7, 0x1D, 0x20, 0x30})) {
            each([&](size_t k) { return g.f_cc[k] != -1; }, blast);
        } else if (t == 2 || t == 4) {
            if (g.f_cc[0] != 0) blast(0);
        } else if (in(t, {0x14, 0x15, 0x28, 0x2D})) {
            each([&](size_t k) { return g.f_cc[k] != 0; }, [&](size_t k) {
                if (c.player->mode_04 == 3) release_lock(c, 0, a, int32_t(k));
                blast(k);
            });
        } else if (t >= 0x2A && t <= 0x2C) {   // at the arm's end
            each([&](size_t k) { return g.f_cc[k] != 0; }, [&](size_t k) {
                int32_t len = g.params[k], ang = g.params[k + 4];
                add_explosion(c, add(g.x[k], mul(core::icos(ang), len) / 2), add(g.y[k], mul(core::isin(ang), len) / 2));
            });
        } else if (t != 0x1F && t != 0x22 && t >= 0 && t <= 0x35) {
            each([&](size_t k) { return g.f_cc[k] != 0; }, blast);
        }
        if (c.player->mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
    }
}

void main_expire(EnemyContext& c) {   // 0x821D3C30
    PlayerGuess& pl = *c.player;
    for (int32_t m = 0; m < kGroupCount; m++) {
        EnemyGroup& g = (*c.groups)[size_t(m)];
        int32_t t = g.type;
        if (t == -1) continue;
        g.timer = add(g.timer, -1);   // (32-bit mode: CR0 from the low word, so below 1 runs out)
        if (g.timer >= 1) continue;
        // enemy k: let go of its lock-on (ship 3), and a blast
        auto go = [&](size_t k) {
            if (pl.mode_04 == 3) release_lock(c, 1, m, int32_t(k));
            add_explosion(c, g.x[k], g.y[k]);
        };
        auto alive_from = [&](size_t lo, size_t hi) {
            for (size_t k = lo; k < hi; k++)
                if (g.hp[k] > 0) go(k);
        };
        size_t n = size_t(std::max(g.count, 0));
        if (in(t, {2, 5, 6, 7, 8, 0xA, 0xC, 0xD, 0x16, 0x17, 0x1A, 0x1B, 0x1E, 0x1F, 0x24, 0x25, 0x2B, 0x2C, 0x2D, 0x2E,
                   0x38, 0x3C, 0x50})) {
            alive_from(0, n);
        } else if (in(t, {0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x18, 0x19, 0x1C, 0x1D, 0x20, 0x21, 0x23, 0x26, 0x27,
                          0x28, 0x29, 0x2A})) {
            if (g.hp[0] > 0) go(0);
        } else if (t == 0x22) {
            for (size_t k = 0; k < n; k++) go(k);
        } else if (t == 0x37) {
            go(0);
            if (g.f_cc[0] == 3 && g.hp[10] >= 1) go(10);
        } else if (in(t, {0xB, 0x32, 0x33, 0x34, 0x35, 0x36})) {
            go(0);
        } else if (t == 0x46) {
            pl.f_1d0 = 0;
            go(0);
        } else if (t == 0x47) {
            pl.f_1d0 = 0;
            go(0);
            alive_from(1, n);
        } else if (t == 0x48) {
            pl.f_1d0 = 0;
            alive_from(1, n);
        } else if (t == 0x49) {
            pl.f_1d0 = 0;
            alive_from(0, n);
        } else if (t == 0x4A) {   // its 60 parts, whatever its count
            pl.f_1d0 = 0;
            alive_from(0, std::min<size_t>(60, g.hp.size()));
        } else if (t == 0x4B) {
            pl.f_1d0 = 0;
            go(0);
            int32_t s = g.f_cc[0];
            if (s >= 2 && s <= 9) {
                for (size_t k = 1; k < n; k++)
                    if (g.f_cc[k] != 0 && g.hp[k] > 0) go(k);
            } else if (s == 0x15 || s == 0x16) {
                go(1);
            }
        }
        if (pl.mode_04 == 3) release_group_locks(c, g);
        free_enemy_group(c, g);
    }
}
}  // namespace

void groups_expire(EnemyContext& c) {   // 0x821D78D0
    if (c.player->f_1c8 != 0) return;
    attached_expire(c);
    main_expire(c);
}
}  // namespace game

namespace game {
// 0x821D7950: the lists' "in use" words to -1 and their counters to 0 (as runs of words: offset, count, value)
void explosions_reset(ExplosionsGuess& e) {
    struct Run { uint32_t off, n; int32_t v; };
    static const Run kRuns[] = {
        {0x0, 10, -1},
        {0x78, 10, 0},
        {0xA0, 15, -1},
        {0x334, 15, 0},
        {0x3AC, 15, -1},
        {0x7A8, 15, 0},
        {0x7E4, 15, -1},
        {0xBE0, 135, 0},
        {0xE38, 15, -1},
        {0x1234, 135, 0},
        {0x148C, 45, -1},
        {0x16A8, 50, 0},
        {0x1770, 5, -1},
        {0x18C4, 45, 0},
        {0x1978, 18, -1},
        {0x1A50, 20, 0},
        {0x1AA0, 34, -1},
        {0x1C38, 36, 0},
        {0x1CC8, 34, -1},
        {0x1E60, 36, 0},
        {0x1EF8, 82, -1},
        {0x22D0, 84, 0},
        {0x2494, 3, -1},
        {0x2590, 31, 0},
        {0x27A4, 55, -1},
        {0x2880, 1, 0},
        {0x29C4, 45, -1},
        {0x2A78, 1, 0},
        {0x2CFC, 85, -1},
        {0x2E50, 1, 0},
        {0x30D4, 85, -1},
        {0x3228, 1, 0},
        {0x33BC, 55, -1},
        {0x3498, 1, 0},
        {0x362C, 55, -1},
        {0x3708, 1, 0},
        {0x3710, 50, -1},
        {0x3C00, 11, 0}
    };
    for (const Run& r : kRuns)
        for (uint32_t k = 0; k < r.n; k++)
            if (int32_t* p = e.word(r.off + 4 * k)) *p = r.v;
}
}  // namespace game
