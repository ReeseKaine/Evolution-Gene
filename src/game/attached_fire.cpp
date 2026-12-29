// Attached pass 2 (0x821C2278): the attached groups' firing. Decompiled from the Xbox 360 program
// and verified against it on the PowerPC test bench (bench/tests/enemies.cpp).
#include "game/enemies.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <algorithm>
#include <vector>

namespace game {

using core::add;
using core::mul;

namespace {
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }
int32_t step(EnemyContext& c, int32_t speed) { return core::div(mul(speed, 30), mul(c.world->frame_rate(), 30)); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
EnemyGroup* parent_of(EnemyContext& c, EnemyGroup& g) {   // main[slots[0]] (the original doesn't check)
    int32_t k = g.slots.empty() ? -1 : g.slots[0];
    return k >= 0 && k < kGroupCount ? &(*c.groups)[size_t(k)] : nullptr;
}
}  // namespace


namespace {
// the parent (main[slots[0]]) when its slots[pslot] is g and its params[0] (firing on) is set
EnemyGroup* firing_parent(EnemyContext& c, EnemyGroup& g, size_t pslot) {
    if (g.slots.empty() || g.slots[0] == -1) return nullptr;
    EnemyGroup* p = parent_of(c, g);
    if (!p || p->slots.size() <= pslot || g.index_guess != p->slots[pslot] || p->params.empty() || p->params[0] == 0) return nullptr;
    return p;
}
// the shot timer (params 0): true when it fires this frame (0 already, or counting down to 0)
bool timer_fires(EnemyGroup& g) {
    int32_t& t = g.params[0];
    if (t == 0) return true;
    if (t < 1) return false;
    t = sub(t, 1);
    return t == 0;
}
// the next wait: lo..hi frames' worth at random; halved (at least 1) on difficulty 2 and 4
void next_wait(EnemyContext& c, EnemyGroup& g, int32_t lo, int32_t hi) {
    int32_t& t = g.params[0];
    t = add(rand_below(*c.world, add(sub(frames(c, hi), frames(c, lo)), 1)), frames(c, lo));
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
}
// the parent's parts that can shoot: alive (f_cc 1, hp > 0) on the screen, of the wanted kinds
template <class F> std::vector<int32_t> shooters(EnemyGroup& p, F kind) {
    std::vector<int32_t> v;
    for (int32_t k = 0; k < p.count; k++) {
        size_t i = size_t(k);
        if (p.f_cc[i] == 1 && p.hp[i] > 0 && p.x[i] >= 0 && p.x[i] <= 0x1AB00 && p.y[i] >= 0 && p.y[i] <= 0xDC00 && kind(p.state[i])) v.push_back(k);
    }
    return v;
}
int32_t shield_wait(EnemyContext& c) { return c.player->f_1f8 == 0 ? 0 : frames(c, 300); }
}  // namespace

// type 1: one shot from a random shooter (not kinds 0x0D..0x12) every 10..100 seconds; the shot
// (a free part, f_cc -1) starts 0x1000 below it; f_08 counts the shots left
void fire_a01(EnemyContext& c, EnemyGroup& g) {   // 0x821B9098
    EnemyGroup* p = firing_parent(c, g, 0);
    if (!p || !timer_fires(g) || g.f_08 <= 0) return;
    auto v = shooters(*p, [](int32_t s) { return s < 0xD || s > 0x12; });
    if (v.empty()) return;
    size_t from = size_t(v[size_t(rand_below(*c.world, int32_t(v.size())))]);
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != -1) continue;
        g.x[i] = p->x[from];
        g.y[i] = add(p->y[from], 0x1000);
        g.f_cc[i] = 0;
        g.f_ec[i] = frames(c, 90);
        next_wait(c, g, 300, 3000);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

// type 2: the snake (attached type 2) leaves from a random shooter of kinds 0x0D..0x12 every
// 10..30 seconds when it is not out (f_cc[0] 0); sound 0x72. Parent link: slots[1].
void fire_a02(EnemyContext& c, EnemyGroup& g) {   // 0x821B9368
    EnemyGroup* p = firing_parent(c, g, 1);
    if (!p || !timer_fires(g)) return;
    next_wait(c, g, 300, 900);
    if (g.f_cc[0] != 0) return;
    auto v = shooters(*p, [](int32_t s) { return s > 0xC && s < 0x13; });
    if (v.empty()) return;
    size_t from = size_t(v[size_t(rand_below(*c.world, int32_t(v.size())))]);
    g.f_cc[0] = 1;
    g.speed_x[0] = 0x300;
    g.speed_y[0] = 0x300;
    g.f_fc[0] = shield_wait(c);
    for (size_t k = 0; k < 4 && k < g.x.size(); k++) g.x[k] = p->x[from], g.y[k] = p->y[from];
    play_se_at(*c.world, 0x72, p->x[from] >> 8, p->y[from] >> 8, 0);
}

namespace {
bool on_screen(EnemyGroup& p, size_t k) { return p.x[k] >= 0 && p.x[k] <= 0x1AB00 && p.y[k] >= 0 && p.y[k] <= 0xDC00; }
// the parent (main[slots[0]]) when its slots[0] is g
EnemyGroup* linked_parent(EnemyContext& c, EnemyGroup& g, size_t link = 0) {   // main[slots[0]], linked back by its slots[link]
    if (g.slots.empty() || g.slots[0] == -1) return nullptr;
    EnemyGroup* p = parent_of(c, g);
    if (!p || p->slots.size() <= link || p->x.empty() || g.index_guess != p->slots[link]) return nullptr;
    return p;
}
}  // namespace

// type 3: while the parent (part 0) is in state 1 with its f_ec at 0 on the screen, a shot leaves
// its side towards the middle (0x1800 out, speed 0x300); sound 0x74. (Every such frame.)
void fire_a03(EnemyContext& c, EnemyGroup& g) {   // 0x821B9628
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 1 || p->f_ec[0] != 0 || !on_screen(*p, 0)) return;
    bool left = p->x[0] < 0xD500;
    g.speed_x[0] = left ? 0x300 : -0x300;
    g.x[0] = add(p->x[0], left ? 0x1800 : -0x1800);
    g.y[0] = p->y[0];
    g.f_cc[0] = 0;
    g.f_ec[0] = frames(c, 90);
    g.f_fc[0] = shield_wait(c);
    play_se(*c.world, 0x74);
}

// type 4: while the parent's params[0] is 1 and its f_ec[0] 0 (part 0 on the screen), the shot
// starts at part 2, 0x1000 below it (0x1400 when part 2's state is set); sound 0x72
void fire_a04(EnemyContext& c, EnemyGroup& g) {   // 0x821B9788
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->params.empty() || p->params[0] != 1 || p->f_ec[0] != 0 || !on_screen(*p, 0) || p->x.size() < 3) return;
    g.x[0] = p->x[2];
    g.y[0] = add(add(p->state[2] != 0 ? 0x400 : 0, 0x1000), p->y[2]);
    g.f_cc[0] = 1;
    g.f_ec[0] = 0;
    g.f_fc[0] = shield_wait(c);
    play_se(*c.world, 0x72);
}

// type 5: type 3 downwards (0x1800 below, speed_y 0x300)
void fire_a05(EnemyContext& c, EnemyGroup& g) {   // 0x821B98C8
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 1 || p->f_ec[0] != 0 || !on_screen(*p, 0)) return;
    g.speed_y[0] = 0x300;
    g.x[0] = p->x[0];
    g.y[0] = add(p->y[0], 0x1800);
    g.f_cc[0] = 0;
    g.f_ec[0] = frames(c, 90);
    g.f_fc[0] = shield_wait(c);
    play_se(*c.world, 0x74);
}

// type 6: its own timer (f_14): a free shot (f_cc -1) leaves 0x1800 below part 0 (on the screen);
// the next wait f_10 seconds' worth, or (f_10 -1) up to 30 seconds at random; halved (at least
// 1) on difficulty 2 and 4. f_08 counts the shots left.
void fire_a06(EnemyContext& c, EnemyGroup& g) {   // 0x821B9A00
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    if (!on_screen(*p, 0)) return;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != -1) continue;
        g.x[i] = p->x[0];
        g.y[i] = add(p->y[0], 0x1800);
        g.f_cc[i] = 0;
        g.f_ec[i] = frames(c, 90);
        int32_t rate = c.world->frame_rate();
        t = g.f_10 == -1 ? rand_below(*c.world, add(core::div(mul(rate, 900), 30), 1)) : core::div(mul(mul(rate, g.f_10), 30), 30);
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

// type 7: every 60 seconds (f_14; halved on difficulty 2 and 4) one of the parent's parts in state 2
// (alive, on the screen, its shot free), looked for from a random one of the first 5, goes to state 3
// for 5 seconds; a part whose state-3 wait is over drops its shot (0x1800 below it)
void fire_a07(EnemyContext& c, EnemyGroup& g) {   // 0x821B9BE8
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    size_t n = std::min({size_t(std::max(g.count, 0)), p->x.size(), g.x.size()});
    int32_t& t = g.f_14;
    bool fire = t == 0;
    if (!fire && t > 0) t = sub(t, 1), fire = t == 0;
    if (fire) {
        t = frames(c, 1800);
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
        int32_t k = rand_below(*c.world, 5);
        for (int32_t tries = 0; tries < g.count; tries++) {
            size_t i = size_t(k);
            if (i < n && g.f_cc[i] == -1 && p->hp[i] > 0 && on_screen(*p, i) && p->f_cc[i] == 2) {
                p->f_cc[i] = 3;
                p->f_ec[i] = frames(c, 150);
                break;
            }
            k = core::rem(add(k, 1), g.count);
        }
    }
    for (size_t i = 0; i < n; i++) {
        if (p->f_cc[i] != 3 || p->f_ec[i] != 0) continue;
        g.x[i] = p->x[i];
        g.y[i] = add(p->y[i], 0x1800);
        g.f_cc[i] = 0;
        g.f_ec[i] = frames(c, 90);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
    }
}

namespace {
enum class Wait { k300, own, k300to1350 };          // 10 seconds; f_10 (halved on difficulty 2 and 4); 10 to 45 seconds at random
enum class Needs { state1, moving, nothing, angle };   // the parent's part 0 state: 1; not 0; anything;
                                                       // its angle (params 1) in range for its turn (params 0)
// an aimed shot: when the wait (f_14) runs out while the parent's part 0 is on the screen (and in the
// state it needs), a resting shot (f_cc 0) is aimed at the ship (at "speed") and
// leaves part 0 with one step of it. Timed shots also get params 0 seconds to live (f_ec); hp is set if
// given. (Its angle is checked after the wait is set again.)
void aimed_shot(EnemyContext& c, EnemyGroup& g, Wait wait, Needs needs, int32_t speed = 0x200, bool timed = false,
                int32_t hp = 0) {
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0)) return;
    if (needs == Needs::state1 ? p->f_cc[0] != 1 : needs == Needs::moving && p->f_cc[0] == 0) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    if (wait == Wait::own) {
        t = g.f_10;
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
    } else if (wait == Wait::k300to1350) {
        t = add(rand_below(*c.world, add(sub(frames(c, 1350), frames(c, 300)), 1)), frames(c, 300));
    } else {
        t = frames(c, 300);
    }
    if (needs == Needs::angle) {
        int32_t turn = p->params[0], a = p->params[1];
        if (turn == 0 && a >= 0x41 && a <= 0xBF) return;
        if (turn == 1 && (a < 0x40 || a > 0xC0)) return;
    }
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        if (timed) g.f_ec[i] = core::div(mul(mul(c.world->frame_rate(), g.params[0]), 30), 30);
        aim_speed(c.player->x_guess, c.player->y_guess, p->x[0], p->y[0], g.speed_x[i], g.speed_y[i], speed);
        g.x[i] = add(step(c, g.speed_x[i]), p->x[0]);
        g.y[i] = add(step(c, g.speed_y[i]), p->y[0]);
        if (hp) g.hp[i] = hp;
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}
}  // namespace

// type 8: an aimed shot every 10 seconds
void fire_a08(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::k300, Needs::state1); }        // 0x821B9E40
// type 0x0C: an aimed shot every f_10 frames
void fire_a0c(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::own, Needs::state1); }         // 0x821BA8C0
// type 0x0F: 0x0C with the parent in any state but 0
void fire_a0f(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::own, Needs::moving); }         // 0x821BB168
// type 0x11: an aimed shot every 10 to 45 seconds, whatever the parent is doing
void fire_a11(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::k300to1350, Needs::nothing); } // 0x821BB878
// type 0x14: a fast (0x400) aimed shot every f_10 frames that lives params 0 seconds
void fire_a14(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::own, Needs::state1, 0x400, true, 1); }   // 0x821BC218
// type 0x16: a sturdy (hp 5) aimed shot at 0x300 every f_10 frames, when the parent's angle allows
void fire_a16(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::own, Needs::angle, 0x300, false, 5); }   // 0x821BC810
// type 0x18: 0x16 while the parent isn't in state 0, at any angle
void fire_a18(EnemyContext& c, EnemyGroup& g) { aimed_shot(c, g, Wait::own, Needs::moving, 0x300, false, 5); }   // 0x821BCFC0

namespace {
// types 9 and 10: every f_10 frames (f_14; halved on difficulty 2 and 4) two resting shots (f_cc 0)
// leave part 0 (on the screen) on the side the parent faces (its state[0]: 0 down, 1 left, 2 up,
// else right), one each side (f_0c alternates). Type 9's shots also note where they left (their
// leash: params k, k + 6) and take a step; it plays sound 0x72 when it fired.
void twin_shots(EnemyContext& c, EnemyGroup& g, int32_t apart, int32_t a, int32_t a2, int32_t out, bool leash) {
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0)) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t left = g.f_08;
    for (int n = 0; n < 2; n++) {
        for (int32_t k = 0; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            int32_t side = g.f_0c != 0 ? apart : 0;
            g.f_0c ^= 1;
            g.f_cc[i] = 1;
            int32_t px = p->x[0], py = p->y[0];
            switch (p->state[0]) {
            case 0: g.x[i] = add(sub(side, a), px), g.y[i] = add(py, out); break;
            case 1: g.x[i] = sub(px, out), g.y[i] = add(sub(side, a), py); break;
            case 2: g.x[i] = add(sub(side, a2), px), g.y[i] = sub(py, out); break;
            default: g.x[i] = add(px, out), g.y[i] = add(sub(side, a2), py); break;
            }
            if (leash && i + 6 < g.params.size()) {
                g.params[i] = g.x[i];
                g.params[i + 6] = g.y[i];
                g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
                g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
            }
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            break;
        }
    }
    if (leash && g.f_08 < left) play_se(*c.world, 0x72);
}
}  // namespace

void fire_a09(EnemyContext& c, EnemyGroup& g) { twin_shots(c, g, 0x1700, 0xC00, 0xB00, 0x1400, true); }    // 0x821BA168
void fire_a0a(EnemyContext& c, EnemyGroup& g) { twin_shots(c, g, 0x1900, 0xD00, 0xC00, 0x1600, false); }   // 0x821BA458

// type 0x0B: while the parent (part 0, on the screen) is in state 2 with its f_ec at 0, eight resting
// shots burst from it (each found after the last; speeds from the table)
void fire_a0b(EnemyContext& c, EnemyGroup& g) {   // 0x821BA688
    static const int32_t kBurst[8][2] = {{-0x100, 0x200}, {0x100, 0x200}, {-0x200, 0x100}, {0x200, 0x100},
                                         {-0x200, -0x100}, {0x200, -0x100}, {-0x100, -0x200}, {0x100, -0x200}};
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0) || p->f_cc[0] != 2 || p->f_ec[0] != 0) return;
    int32_t k = 0;
    for (int j = 0; j < 8; j++, k++) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_0c ^= 1;
            g.f_cc[i] = 1;
            g.x[i] = p->x[0];
            g.y[i] = p->y[0];
            g.speed_x[i] = kBurst[j][0];
            g.speed_y[i] = kBurst[j][1];
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            break;
        }
    }
}

// type 0x0D: once (f_14 then -1), while the parent is in state 1: every live part of the parent on
// the screen fires an aimed shot (shot k from part k)
void fire_a0d(EnemyContext& c, EnemyGroup& g) {   // 0x821BAC18
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 1) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = -1;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (i >= p->x.size() || p->hp[i] <= 0 || !on_screen(*p, i)) continue;
        g.f_cc[i] = 1;
        aim_200(c.player->x_guess, c.player->y_guess, p->x[i], p->y[i], g.speed_x[i], g.speed_y[i]);
        g.x[i] = add(step(c, g.speed_x[i]), p->x[i]);
        g.y[i] = add(step(c, g.speed_y[i]), p->y[i]);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
    }
}

// type 0x0E: like 0x0D, but the shots fall (speed 0, 0x400) on a leash from where they left (params
// k, k + 4: at most 4); sound 0x72 when any fired
void fire_a0e(EnemyContext& c, EnemyGroup& g) {   // 0x821BAF30
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 1) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    int32_t left = g.f_08;
    t = -1;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (i >= p->x.size() || p->hp[i] <= 0 || !on_screen(*p, i)) continue;
        g.f_cc[i] = 1;
        g.speed_x[i] = 0;
        g.speed_y[i] = 0x400;
        g.x[i] = p->x[i];
        g.y[i] = p->y[i];
        if (i + 4 < g.params.size()) g.params[i] = g.x[i], g.params[i + 4] = g.y[i];
        g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
        g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
    }
    if (g.f_08 < left) play_se(*c.world, 0x72);
}

namespace {
// bursts with pauses (0x10, 0x12): out of the pause (f_0c) and the shot wait (f_14) runs out; params 1
// counts shots, and when it runs out it refills and a pause of params 0 seconds starts. The wait is
// f_10 (halved, at least 1, on difficulty 2 and 4).
bool burst_ready(EnemyContext& c, EnemyGroup& g, int32_t refill) {
    auto runs_out = [](int32_t& t) {
        if (t == 0) return true;
        if (t < 1) return false;
        t = sub(t, 1);
        return t == 0;
    };
    if (!runs_out(g.f_0c) || !runs_out(g.f_14)) return false;
    auto& pr = g.params;
    pr[1] = sub(pr[1], 1);
    if (pr[1] == 0) {
        pr[1] = refill;
        g.f_0c = core::div(mul(mul(c.world->frame_rate(), pr[0]), 30), 30);
    }
    g.f_14 = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        g.f_14 = core::div(g.f_14, 2);
        if (g.f_14 < 1) g.f_14 = 1;
    }
    return true;
}
}  // namespace

// type 0x10: bursts (count shots, then a pause) at random spots on the screen from the parent's part 0
// (on the screen, state not 0)
void fire_a10(EnemyContext& c, EnemyGroup& g) {   // 0x821BB4C0
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0) || p->f_cc[0] == 0) return;
    if (!burst_ready(c, g, g.count)) return;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        int32_t rx = rand_below(*c.world, 0x1AB01);
        int32_t ry = rand_below(*c.world, 0xF001);
        aim_200(rx, ry, p->x[0], p->y[0], g.speed_x[i], g.speed_y[i]);
        g.x[i] = add(step(c, g.speed_x[i]), p->x[0]);
        g.y[i] = add(step(c, g.speed_y[i]), p->y[0]);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

// type 0x12: three-shot spreads in bursts (count / 3 spreads, then a pause) from the parent's part 0
// (on the screen) the way it faces (its params 2: 0 down, 1 left, 2 up, 3 right); they start 0x800 out
// that way, plus their speed
void fire_a12(EnemyContext& c, EnemyGroup& g) {   // 0x821BBBC8
    static const int32_t kSpread[4][3][2] = {
        {{0, 0x200}, {-0x200, 0x200}, {0x200, 0x200}},       // down
        {{-0x200, 0}, {-0x200, -0x200}, {-0x200, 0x200}},    // left
        {{0, -0x200}, {0x200, -0x200}, {-0x200, -0x200}},    // up
        {{0x200, 0}, {0x200, 0x200}, {0x200, -0x200}}};      // right
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0)) return;
    if (!burst_ready(c, g, core::div(g.count, 3))) return;
    int32_t face = p->params[2];
    int32_t k = 0;
    for (int j = 0; j < 3; j++, k++) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            if (face >= 0 && face < 4) g.speed_x[i] = kSpread[face][j][0], g.speed_y[i] = kSpread[face][j][1];   // (else as they were)
            int32_t ox = face == 1 ? -0x800 : face == 0 || face == 2 ? 0 : 0x800;
            int32_t oy = face == 0 ? 0x800 : face == 2 ? -0x800 : 0;
            g.x[i] = add(add(g.speed_x[i], p->x[0]), ox);
            g.y[i] = add(add(g.speed_y[i], p->y[0]), oy);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            break;
        }
    }
}

// type 0x13: while the parent (part 0, on the screen) is in state 1, bursts (count / 2 of them, then a
// pause) of two falling shots (0x400) from either side of it (0x2800 out, 0xC00 down)
void fire_a13(EnemyContext& c, EnemyGroup& g) {   // 0x821BBFD8
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0) || p->f_cc[0] != 1) return;
    if (!burst_ready(c, g, core::div(g.count, 2))) return;
    int32_t k = 0;
    for (int j = 0; j < 2; j++, k++) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            g.speed_x[i] = 0;
            g.speed_y[i] = 0x400;
            g.x[i] = add(j ? 0x2800 : -0x2800, p->x[0]);
            g.y[i] = add(p->y[0], 0xC00);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            break;
        }
    }
}

// type 0x15: while the parent (part 0, on the screen) isn't in state 0, every f_10 frames (f_14;
// halved on difficulty 2 and 4) a fast shot (0x800 down and out) from either side of it in turn
// (params 3; 0x1900 out, 0xC00 down), living params 0 seconds; after params 5 (params 4 counts) the
// next wait is params 2 frames (halved likewise)
void fire_a15(EnemyContext& c, EnemyGroup& g) {   // 0x821BC590
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0) || p->f_cc[0] == 0) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    auto halve = [&] {
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
    };
    t = g.f_10;
    halve();
    auto& pr = g.params;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        g.f_ec[i] = core::div(mul(mul(c.world->frame_rate(), pr[0]), 30), 30);
        bool left = pr[3] == 0;
        g.speed_x[i] = left ? -0x800 : 0x800;
        g.speed_y[i] = 0x800;
        g.x[i] = add(p->x[0], left ? -0x1900 : 0x1900);
        g.y[i] = add(p->y[0], 0xC00);
        pr[3] ^= 1;
        g.hp[i] = 1;
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        pr[4] = sub(pr[4], 1);
        if (pr[4] != 0) return;
        pr[4] = pr[5];
        t = pr[2];
        halve();
        return;
    }
}

// type 0x17: every f_10 frames (f_14; halved on difficulty 2 and 4), when the parent's (part 0, on
// the screen) angle allows (as 0x16), a fast aimed shot (0x400) on a leash (params k, k + 6) one step
// out from part 0, then a step on from there; sound 0x72. (The leash's y steps by the x speed: so the
// original.)
void fire_a17(EnemyContext& c, EnemyGroup& g) {   // 0x821BCBA0
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0)) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t turn = p->params[0], a = p->params[1];
    if (turn == 0 && a >= 0x41 && a <= 0xBF) return;
    if (turn == 1 && (a < 0x40 || a > 0xC0)) return;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        aim_speed(c.player->x_guess, c.player->y_guess, p->x[0], p->y[0], g.speed_x[i], g.speed_y[i], 0x400);
        auto& pr = g.params;
        pr[i] = add(step(c, g.speed_x[i]), p->x[0]);
        pr[i + 6] = add(step(c, g.speed_x[i]), p->y[0]);
        g.x[i] = add(step(c, g.speed_x[i]), pr[i]);
        g.y[i] = add(step(c, g.speed_y[i]), pr[i + 6]);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        play_se(*c.world, 0x72);
        return;
    }
}

namespace {
bool part_up(EnemyGroup& p, size_t k) { return p.hp[k] > 0 && on_screen(p, k); }   // alive, on the screen
}  // namespace

// type 0x19: while any part of the parent is alive on the screen (and its f_08 is at least 1), every
// f_10 frames (f_14; halved on difficulty 2 and 4) the first resting shot leaves a random such part
// (the next one round from a random start), aimed at the ship (0x200), one step out
void fire_a19(EnemyContext& c, EnemyGroup& g) {   // 0x821BD320
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t n = p->count;
    for (int32_t k = 0; k < n; k++) {
        if (part_up(*p, size_t(k))) break;
        if (k == n - 1) return;
    }
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    if (p->f_08 < 1) return;
    int32_t s = 0;
    for (;; s++) {
        if (s >= g.count) return;
        if (g.f_cc[size_t(s)] == 0) break;
    }
    size_t i = size_t(s);
    int32_t r = rand_below(*c.world, n);
    for (int32_t k = 0; k < n; k++) {
        size_t j = size_t(r);
        if (part_up(*p, j)) {
            g.x[i] = p->x[j];
            g.y[i] = p->y[j];
            break;
        }
        if (k == n - 1) return;
        r = core::rem(add(r, 1), n);
    }
    g.f_cc[i] = 1;
    aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], 0x200);
    g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
    g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
    g.f_fc[i] = shield_wait(c);
    g.f_08 = sub(g.f_08, 1);
}

namespace {
// a shot from a random part (0x1A, 0x1B): the parent (linked by its slots[link]) has a part in lo..hi
// (hi -1: its count) alive on the screen; every f_10 frames (f_14; halved on difficulty 2 and 4) the
// first resting shot (marked, with hp if given) leaves such a part (the next one round from a random
// start), aimed at the ship at "speed", one step out
void from_parts(EnemyContext& c, EnemyGroup& g, size_t link, int32_t lo, int32_t hi, int32_t speed, int32_t hp) {
    EnemyGroup* p = linked_parent(c, g, link);
    if (!p) return;
    if (hi < 0) hi = p->count;
    for (int32_t k = lo; k < hi; k++) {
        if (part_up(*p, size_t(k))) break;
        if (k == hi - 1) return;
    }
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t up = 0;
    for (int32_t k = lo; k < hi; k++) up += part_up(*p, size_t(k));
    if (up < 1) return;
    int32_t s = 0;
    for (;; s++) {
        if (s >= g.count) return;
        if (g.f_cc[size_t(s)] == 0) break;
    }
    size_t i = size_t(s);
    g.f_cc[i] = 1;
    if (hp) g.hp[i] = hp;
    int32_t n = p->count;
    int32_t r = rand_below(*c.world, n);
    for (int32_t k = 0; k < n; k++) {
        if (r >= lo && r < hi && part_up(*p, size_t(r))) {
            g.x[i] = p->x[size_t(r)];
            g.y[i] = p->y[size_t(r)];
            break;
        }
        r = core::rem(add(r, 1), n);
    }
    aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], speed);
    g.x[i] = add(step(c, g.speed_x[i]), g.x[i]);
    g.y[i] = add(step(c, g.speed_y[i]), g.y[i]);
    g.f_fc[i] = shield_wait(c);
    g.f_08 = sub(g.f_08, 1);
}
}  // namespace

// type 0x1A: a shot from the parent's parts 3 on
void fire_a1a(EnemyContext& c, EnemyGroup& g) { from_parts(c, g, 0, 3, -1, 0x200, 0); }   // 0x821BD758
// type 0x1B: a sturdy (hp 5) shot at 0x300 from the parent's parts 1 and 2 (linked by its slots[1])
void fire_a1b(EnemyContext& c, EnemyGroup& g) { from_parts(c, g, 1, 1, 3, 0x300, 5); }    // 0x821BDBE8

// type 0x1C: every f_10 frames (f_14; halved on difficulty 2 and 4), if any of the parent's first
// "count" parts is up, shot r leaves part r (the next round from a random start that is up, in state
// 2, with shot r resting), aimed at the ship (0x200); the part's f_ec becomes 2. Its first step is the
// whole speed.
void fire_a1c(EnemyContext& c, EnemyGroup& g) {   // 0x821BE060
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t up = 0;
    for (int32_t k = 0; k < g.count; k++) up += size_t(k) < p->x.size() && part_up(*p, size_t(k));
    if (up < 1) return;
    int32_t r = rand_below(*c.world, p->count);
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(r);
        if (i < p->x.size() && i < g.x.size() && part_up(*p, i) && p->f_cc[i] == 2 && g.f_cc[i] == 0) {
            g.f_cc[i] = 1;
            g.x[i] = p->x[i];
            g.y[i] = p->y[i];
            p->f_ec[i] = 2;
            aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], 0x200);
            g.x[i] = add(g.speed_x[i], g.x[i]);
            g.y[i] = add(g.speed_y[i], g.y[i]);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            return;
        }
        r = core::rem(add(r, 1), p->count);
    }
}

// type 0x1D: one frame in 20, if any of the parent's first "count" parts is up, free shot r (f_cc -1)
// drops from part r (the next round from a random start that is up), 0x1800 below it: f_cc 0, f_ec 3;
// the part's f_ec becomes 2 seconds
void fire_a1d(EnemyContext& c, EnemyGroup& g) {   // 0x821BE428
    EnemyGroup* p = linked_parent(c, g);
    if (!p || rand_below(*c.world, 20) != 0) return;
    int32_t up = 0;
    for (int32_t k = 0; k < g.count; k++) up += size_t(k) < p->x.size() && part_up(*p, size_t(k));
    if (up < 1) return;
    int32_t r = rand_below(*c.world, p->count);
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(r);
        if (i < p->x.size() && i < g.x.size() && g.f_cc[i] == -1 && part_up(*p, i)) {
            g.x[i] = p->x[i];
            g.y[i] = add(p->y[i], 0x1800);
            g.f_cc[i] = 0;
            g.f_ec[i] = 3;
            p->f_ec[i] = frames(c, 60);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            return;
        }
        r = core::rem(add(r, 1), p->count);
    }
}

// type 0x1E: while the parent (part 0, on the screen) is in state 1, every f_10 frames (f_14; halved
// on difficulty 2 and 4) a resting shot falls (0x200) from 0xC00 below part 0, drifting -0x280..0x280
void fire_a1e(EnemyContext& c, EnemyGroup& g) {   // 0x821BE638
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0) || p->f_cc[0] != 1) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        g.speed_x[i] = sub(rand_below(*c.world, 0x501), 0x280);
        g.speed_y[i] = 0x200;
        g.x[i] = p->x[0];
        g.y[i] = add(p->y[0], 0xC00);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

// type 0x1F: once its wait (f_14) runs out, its beam (part 0, 15 seconds: f_ec) starts: with the parent
// in state 0 at a random x on row 0x1500; in state 2 0x3600 below the parent's part 0 (the parent goes
// to state 3). It waits again (-1) only once it has started.
void fire_a1f(EnemyContext& c, EnemyGroup& g) {   // 0x821BE7E8
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    int32_t st = p->f_cc[0];
    if (st != 0 && st != 2) return;
    t = -1;
    g.f_cc[0] = 1;
    if (st == 0) {
        g.x[0] = mul(add(rand_below(*c.world, 0x198), 10), 0x100);
        g.y[0] = 0x1500;
    } else {
        g.x[0] = p->x[0];
        g.y[0] = add(p->y[0], 0x3600);
    }
    g.params[0] = 0;
    g.f_ec[0] = frames(c, 450);
    g.f_08 = sub(g.f_08, 1);
    if (st == 2) p->f_cc[0] = 3;
}

// type 0x20: while the parent (part 0, on the screen) is in state 2, every f_10 frames (f_14; halved
// on difficulty 2 and 4) a fan of 15 free shots (f_cc -1, each found after the last) leaves 0x800 below
// part 0 (speeds -0x380..0x380 across, 0x800 down; 3 seconds: f_ec). After params 0 fans (params 1
// counts) the parent goes back to state 1, drifting 0x500 one way or the other, for 50 to 100 seconds.
void fire_a20(EnemyContext& c, EnemyGroup& g) {   // 0x821BE960
    EnemyGroup* p = linked_parent(c, g);
    if (!p || !on_screen(*p, 0) || p->f_cc[0] != 2) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t k = 0;
    for (int32_t v = -0x700; v < 0x800; v += 0x100) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != -1) continue;
            g.x[i] = p->x[0];
            g.y[i] = add(p->y[0], 0x800);
            g.speed_x[i] = v >> 1;
            g.speed_y[i] = 0x800;
            g.f_cc[i] = 0;
            g.f_ec[i] = frames(c, 90);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            k++;
            break;
        }
    }
    auto& pr = g.params;
    pr[1] = sub(pr[1], 1);
    if (pr[1] != 0) return;
    pr[1] = pr[0];
    p->f_cc[0] = 1;
    p->speed_x[0] = rand_below(*c.world, 2) ? -0x500 : 0x500;
    p->f_ec[0] = add(rand_below(*c.world, add(sub(frames(c, 3000), frames(c, 1500)), 1)), frames(c, 1500));
}

// type 0x21: while the parent is in state 1, out of its pause (f_0c) with its parts 1 and 2 gone (hp
// 0), every f_10 frames (f_14; halved on difficulty 2 and 4) with part 0 on the screen and 8 shots
// left (f_08), a row of 8 falling shots (0x400) 0x1E00 below it, 0x1C00 apart from 0x6200 left; after
// params 1 rows a pause of params 0 seconds (and 5 rows more)
void fire_a21(EnemyContext& c, EnemyGroup& g) {   // 0x821BEBE8
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 1) return;
    auto runs_out = [](int32_t& t) {
        if (t == 0) return true;
        if (t < 1) return false;
        t = sub(t, 1);
        return t == 0;
    };
    if (!runs_out(g.f_0c) || p->hp.size() < 3 || p->hp[1] != 0 || p->hp[2] != 0) return;
    if (!runs_out(g.f_14) || !on_screen(*p, 0) || g.f_08 <= 7) return;
    int32_t& t = g.f_14;
    t = g.f_10;
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t x = sub(p->x[0], 0x6200), y = p->y[0];
    int32_t k = 0;
    for (int j = 0; j < 8; j++) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            g.x[i] = x;
            x = add(x, 0x1C00);
            g.y[i] = add(y, 0x1E00);
            g.speed_x[i] = 0;
            g.speed_y[i] = 0x400;
            g.f_fc[i] = shield_wait(c);
            k++;
            break;
        }
    }
    g.f_08 = sub(g.f_08, 8);
    auto& pr = g.params;
    pr[1] = sub(pr[1], 1);
    if (pr[1] < 1) {
        g.f_0c = core::div(mul(mul(c.world->frame_rate(), pr[0]), 30), 30);
        pr[1] = 5;
    }
}

// type 0x22: while the parent (linked by its slots[1]) is in state 1, out of its pause (f_0c) with
// part 1 or 2 alive, every f_10 frames (f_14; halved on difficulty 2 and 4) each of its parts 1 on
// that is up fires (while 3 shots are left: f_08) a spread of three 0x1E00 below it: at the ship and
// 0x10 either way round (speeds cos/sin * 6; 15 seconds: f_ec). After params 1 spreads a pause of
// params 0 seconds (and 10 more).
void fire_a22(EnemyContext& c, EnemyGroup& g) {   // 0x821BEE38
    EnemyGroup* p = linked_parent(c, g, 1);
    if (!p || p->f_cc[0] != 1) return;
    auto runs_out = [](int32_t& t) {
        if (t == 0) return true;
        if (t < 1) return false;
        t = sub(t, 1);
        return t == 0;
    };
    if (!runs_out(g.f_0c) || p->hp.size() < 3 || (p->hp[1] <= 0 && p->hp[2] <= 0)) return;
    if (!runs_out(g.f_14)) return;
    for (int32_t j = 1; j < p->count; j++) {
        size_t pj = size_t(j);
        if (!part_up(*p, pj) || g.f_08 <= 2) continue;
        int32_t& t = g.f_14;
        t = g.f_10;
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
        int32_t at = 0, k = 0;
        for (int s = 0; s < 3; s++) {
            for (; k < g.count; k++) {
                size_t i = size_t(k);
                if (g.f_cc[i] != 0) continue;
                g.f_cc[i] = 1;
                g.x[i] = p->x[pj];
                g.y[i] = add(p->y[pj], 0x1E00);
                int32_t a;
                if (s == 0) {
                    a = at = core::iatan2(sub(c.player->x_guess, g.x[i]) >> 8, sub(c.player->y_guess, g.y[i]) >> 8);
                } else {
                    a = s == 1 ? add(at, 0x10) : sub(at, 0x10);
                }
                g.speed_x[i] = mul(core::icos(a), 6);
                g.speed_y[i] = mul(core::isin(a), 6);
                g.f_fc[i] = shield_wait(c);
                g.f_ec[i] = frames(c, 450);
                k++;
                break;
            }
        }
        g.f_08 = sub(g.f_08, 3);
        auto& pr = g.params;
        pr[1] = sub(pr[1], 1);
        if (pr[1] < 1) {
            g.f_0c = core::div(mul(mul(c.world->frame_rate(), pr[0]), 30), 30);
            pr[1] = 10;
        }
    }
}

// type 0x23: while the parent is in state 3 with its part 10 on the screen, every 30 seconds (f_14;
// halved on difficulty 2 and 4) an aimed shot (0x200) leaves part 10 (no first step)
void fire_a23(EnemyContext& c, EnemyGroup& g) {   // 0x821BF170
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->x.size() < 11 || !on_screen(*p, 10) || p->f_cc[0] != 3) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = frames(c, 900);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        g.x[i] = p->x[10];
        g.y[i] = p->y[10];
        aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], 0x200);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

namespace {
// type 0x24's drop: a resting shot (hp 1) 0x3800 below the parent's part 0, out to one side by a
// table entry chosen by the parent's params 3 (a time, in steps)
const int32_t kDropOut[10] = {0x1700, 0x1700, 0x1300, 0xE00, 0xA00, 0, 0xA00, 0xE00, 0x1300, 0x1700};   // 0x8202A2E0
bool drop_shot(EnemyContext& c, EnemyGroup& g, EnemyGroup& p, int32_t& k, bool left, bool flip) {
    for (; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        g.hp[i] = 1;
        int32_t e = core::rem(step(c, p.params[3]), 10);
        if (e < 0) e = 0;   // (the original reads before the table; its params 3 isn't negative)
        g.x[i] = add(mul(kDropOut[e], left ? -1 : 1), p.x[0]);
        g.y[i] = add(p.y[0], 0x3800);
        if (flip) g.params[0] ^= 1;
        g.f_ec[i] = 0;
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return true;
    }
    return false;
}
}  // namespace

// type 0x24: the parent in state 3 drops a pair of shots, one each side, whenever its f_14 is 1; in
// states 5 and 8 one shot every 2 seconds (f_14; halved on difficulty 2 and 4), sides in turn (params 0)
void fire_a24(EnemyContext& c, EnemyGroup& g) {   // 0x821BF468
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t st = p->f_cc[0];
    if (st == 3) {
        if (p->f_14 != 1) return;
        int32_t k = 0;
        drop_shot(c, g, *p, k, false, false);
        drop_shot(c, g, *p, k, true, false);
    } else if (st == 5 || st == 8) {
        int32_t& t = g.f_14;
        if (t != 0) {
            if (t < 1) return;
            t = sub(t, 1);
            if (t != 0) return;
        }
        t = frames(c, 60);
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
        int32_t k = 0;
        drop_shot(c, g, *p, k, g.params[0] != 0, true);
    }
}

// type 0x25 (called with the lock-ons too): while the parent is in state 6, every 2 seconds (f_14,
// counted down without a check) its first part from 1 on in state 2 lets go: the part is gone (state
// and hp 0; its lock-on released in mode 3) and shot j (for part j + 1) leaves where it was, aimed at
// the ship (cos/sin * 8; its first step scaled by 0x3200 / (240 / (30 * rate) << 8)); sound 0x72
void fire_a25(EnemyContext& c, EnemyGroup& g) {   // 0x821BF7B0
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 6) return;
    g.f_14 = sub(g.f_14, 1);
    if (g.f_14 != 0) return;
    g.f_14 = frames(c, 60);
    for (int32_t j = 0; j < p->count; j++) {
        size_t i = size_t(j), q = i + 1;
        if (q >= p->x.size() || p->f_cc[q] != 2) continue;
        if (c.player->mode_04 == 3) release_lock(c, 1, p->index_guess, j + 1);
        p->f_cc[q] = 0;
        p->hp[q] = 0;
        g.f_cc[i] = 1;
        g.x[i] = p->x[q];
        g.y[i] = p->y[q];
        int32_t a = core::iatan2(sub(c.player->x_guess, g.x[i]) >> 8, sub(c.player->y_guess, g.y[i]) >> 8);
        g.speed_x[i] = mul(core::icos(a), 8);
        g.speed_y[i] = mul(core::isin(a), 8);
        int32_t rate = c.world->frame_rate();
        int32_t per = int32_t(uint32_t(core::div(240, mul(rate, 30))) << 8);
        g.x[i] = add(core::div(mul(step(c, g.speed_x[i]), 0x3200), per), g.x[i]);
        g.y[i] = add(core::div(mul(step(c, g.speed_y[i]), 0x3200), per), g.y[i]);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        play_se(*c.world, 0x72);
        return;
    }
}

// type 0x26: while the parent (linked by its slots[1]) is in state 10, every 15 seconds (f_14, counted
// down without a check) a curtain of 15 falling shots (0x300) 0x2000 below its part 0, from 0xB700
// left (0x2700 apart at the ends, else 0x1800), from the block of 15 shots its f_ec picks (in steps / 15)
void fire_a26(EnemyContext& c, EnemyGroup& g) {   // 0x821BFA70
    EnemyGroup* p = linked_parent(c, g, 1);
    if (!p || p->f_cc[0] != 10) return;
    g.f_14 = sub(g.f_14, 1);
    if (g.f_14 != 0) return;
    g.f_14 = frames(c, 450);
    int32_t x = sub(p->x[0], 0xB700);
    int32_t base = mul(core::div(step(c, p->f_ec[0]), 15), 15);
    for (int32_t j = 0; j < 15; j++) {
        int32_t k = add(base, j);
        size_t i = size_t(k);
        if (k >= 0 && i < g.x.size() && g.f_cc[i] == 0) {
            g.f_cc[i] = 1;
            g.x[i] = x;
            g.y[i] = add(p->y[0], 0x2000);
            g.speed_y[i] = 0x300;
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
        }
        x = add(x, j == 0 || j == 13 ? 0x2700 : 0x1800);
    }
}

// type 0x27: while the parent (linked by its slots[2]) is in state 12, every 2 seconds (f_14, counted
// down without a check; halved on difficulty 2 and 4) a sturdy shot (hp 5) from its part 0 in a random
// direction (angle 0..0x180; cos/sin * 3), starting cos/sin * 600 / (30 * rate) out
void fire_a27(EnemyContext& c, EnemyGroup& g) {   // 0x821BFBE8
    EnemyGroup* p = linked_parent(c, g, 2);
    if (!p || p->f_cc[0] != 12) return;
    int32_t& t = g.f_14;
    t = sub(t, 1);
    if (t != 0) return;
    t = frames(c, 60);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        g.hp[i] = 5;
        g.x[i] = p->x[0];
        g.y[i] = p->y[0];
        int32_t a = rand_below(*c.world, 0x181);
        g.speed_x[i] = mul(core::icos(a), 3);
        g.speed_y[i] = mul(core::isin(a), 3);
        int32_t per = mul(c.world->frame_rate(), 30);
        g.x[i] = add(core::div(mul(core::icos(a), 600), per), g.x[i]);
        g.y[i] = add(core::div(mul(core::isin(a), 600), per), g.y[i]);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

namespace {
// a volley from the parent's parts lo..hi-1: each alive on the screen sends a resting shot (each
// found after the last) at (sx, sy) with hp (and "life" frames, f_ec, if not -1)
void part_volley(EnemyContext& c, EnemyGroup& g, EnemyGroup& p, size_t lo, size_t hi, int32_t sx, int32_t sy,
                 int32_t hp, int32_t life) {
    int32_t k = 0;
    for (size_t j = lo; j < hi && j < p.x.size(); j++) {
        if (!on_screen(p, j) || p.hp[j] <= 0) continue;
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            if (life != -1) g.f_ec[i] = life;
            g.hp[i] = hp;
            g.x[i] = p.x[j];
            g.y[i] = p.y[j];
            g.speed_x[i] = sx;
            g.speed_y[i] = sy;
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            k++;
            break;
        }
    }
}
// the wait for 0x28/0x29: runs out, then "n" frames' time (halved, at least 1, on difficulty 2 and 4)
bool volley_wait(EnemyContext& c, EnemyGroup& g, int32_t n) {
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return false;
        t = sub(t, 1);
        if (t != 0) return false;
    }
    t = frames(c, n);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    return true;
}
}  // namespace

// type 0x28: while the parent is in state 1, every 90 seconds (f_14; halved on difficulty 2 and 4)
// each of its parts 18..27 alive on the screen drops a shot (0x300; hp 1; 30 seconds: f_ec)
void fire_a28(EnemyContext& c, EnemyGroup& g) {   // 0x821BFE00
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->f_cc[0] != 1 || !volley_wait(c, g, 2700)) return;
    part_volley(c, g, *p, 18, 28, 0, 0x300, 1, frames(c, 900));
}

// type 0x29: while the parent (linked by its slots[1]) is in state 1, every 30 seconds (halved on
// difficulty 2 and 4) its parts 2..8 fire up-left, 9..15 up-right, 50..51 down-left and 52..53
// down-right (0x300 each way; hp 5)
void fire_a29(EnemyContext& c, EnemyGroup& g) {   // 0x821BFFF8
    EnemyGroup* p = linked_parent(c, g, 1);
    if (!p || p->f_cc[0] != 1 || !volley_wait(c, g, 900)) return;
    part_volley(c, g, *p, 2, 9, -0x300, -0x300, 5, -1);
    part_volley(c, g, *p, 9, 16, 0x300, -0x300, 5, -1);
    part_volley(c, g, *p, 50, 52, -0x300, 0x300, 5, -1);
    part_volley(c, g, *p, 52, 54, 0x300, 0x300, 5, -1);
}

// type 0x2A: while the parent (linked by its slots[2]) is in state 1, every 60 seconds (f_14) each of
// its parts 38..45 alive on the screen launches shot (part - 2) & 3 if it rests: 0x1000 below the part,
// still, for 60 seconds (f_ec), its heading (params m + 4) the ship's angle held to 0x34..0x4C, params
// m and m + 8 cleared; sound 0x72 for each, and once more if any left
void fire_a2a(EnemyContext& c, EnemyGroup& g) {   // 0x821C04F0
    EnemyGroup* p = linked_parent(c, g, 2);
    if (!p || p->f_cc[0] != 1) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    int32_t left = g.f_08;
    t = frames(c, 1800);
    for (size_t j = 38; j < 46 && j < p->x.size(); j++) {
        if (!on_screen(*p, j) || p->hp[j] <= 0) continue;
        size_t m = (j - 2) & 3;
        if (g.f_cc[m] != 0) continue;
        g.f_cc[m] = 1;
        g.f_ec[m] = frames(c, 1800);
        g.speed_x[m] = 0;
        g.speed_y[m] = 0;
        g.x[m] = p->x[j];
        g.y[m] = add(p->y[j], 0x1000);
        auto& pr = g.params;
        pr[m] = 0;
        int32_t a = core::iatan2(sub(c.player->x_guess, g.x[m]) >> 8, sub(c.player->y_guess, g.y[m]) >> 8);
        pr[m + 4] = a < 0x34 ? 0x34 : a < 0x4D ? a : 0x4C;
        pr[m + 8] = 0;
        g.f_fc[m] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        play_se(*c.world, 0x72);
    }
    if (g.f_08 < left) play_se(*c.world, 0x72);
}

namespace {
// 0x2B/0x2C: while the parent (linked by its slots[link]) is in state 3, every 270 seconds (f_14) its
// two parts from "first" alive on the screen launch shots 0 and 1 if they rest: "below" under the
// part, still, for 170 seconds (f_ec), headings h0 and h1 (params m + 4); sound 0x72 if any left
void pair_launch(EnemyContext& c, EnemyGroup& g, size_t link, size_t first, int32_t below, int32_t h0, int32_t h1) {
    EnemyGroup* p = linked_parent(c, g, link);
    if (!p || p->f_cc[0] != 3) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    int32_t left = g.f_08;
    t = frames(c, 8100);
    for (size_t m = 0; m < 2; m++) {
        size_t j = first + m;
        if (j >= p->x.size() || !on_screen(*p, j) || p->hp[j] <= 0 || g.f_cc[m] != 0) continue;
        g.f_cc[m] = 1;
        g.f_ec[m] = frames(c, 5100);
        g.speed_x[m] = 0;
        g.speed_y[m] = 0;
        g.x[m] = p->x[j];
        g.y[m] = add(p->y[j], below);
        g.params[m] = 0;
        g.params[m + 4] = m == 0 ? h0 : h1;
        g.params[m + 8] = 0;
        g.f_fc[m] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
    }
    if (g.f_08 < left) play_se(*c.world, 0x72);
}
}  // namespace

void fire_a2b(EnemyContext& c, EnemyGroup& g) { pair_launch(c, g, 3, 54, 0xA00, 0x4C, 0x34); }   // 0x821C07B8
void fire_a2c(EnemyContext& c, EnemyGroup& g) { pair_launch(c, g, 4, 56, 0x400, 0x34, 0x4C); }   // 0x821C09A8

// type 0x2D: while the parent is in states 5..16 or 0x19 and 4 shots are left (f_08), every 2 seconds
// (half a second in 0x19; f_14; halved on difficulty 2 and 4) four still shots (hp 1; 30 seconds: f_ec)
// sit at its parts 1..4, each found after the last
void fire_a2d(EnemyContext& c, EnemyGroup& g) {   // 0x821C0B98
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t st = p->f_cc[0];
    if (!((st > 4 && st < 0x11) || st == 0x19)) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    if (g.f_08 <= 3) return;
    t = core::div(mul(mul(c.world->frame_rate(), st == 0x19 ? 15 : 60), 30), 30);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t k = 0;
    for (size_t j = 1; j <= 4; j++) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            g.f_ec[i] = frames(c, 900);
            g.speed_x[i] = 0;
            g.speed_y[i] = 0;
            g.x[i] = p->x[j];
            g.y[i] = p->y[j];
            g.hp[i] = 1;
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            k++;
            break;
        }
    }
}

// type 0x2E: while the parent (linked by its slots[1]) is in state 0x16, when its wait (f_14) runs out
// a resting shot leaves its part params 1 aimed at the ship (cos/sin * 2; 30 seconds: f_ec); 4 of them
// 10 seconds apart (params 0 counts), then 15 seconds (halved on difficulty 2 and 4) and another part
// 1..4 (not the same)
void fire_a2e(EnemyContext& c, EnemyGroup& g) {   // 0x821C0D78
    EnemyGroup* p = linked_parent(c, g, 1);
    if (!p || p->f_cc[0] != 0x16) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    auto& pr = g.params;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        int32_t q = pr[1];
        g.f_cc[i] = 1;
        g.x[i] = p->x[size_t(q)];
        g.y[i] = p->y[size_t(q)];
        int32_t a = core::iatan2(sub(c.player->x_guess, g.x[i]) >> 8, sub(c.player->y_guess, g.y[i]) >> 8);
        g.speed_x[i] = mul(core::icos(a), 2);
        g.speed_y[i] = mul(core::isin(a), 2);
        g.f_ec[i] = frames(c, 900);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        pr[0] = sub(pr[0], 1);
        if (pr[0] != 0) {
            t = frames(c, 300);
            return;
        }
        t = frames(c, 450);
        int32_t d = c.player->difficulty_guess;
        if (d == 2 || d == 4) {
            t = core::div(t, 2);
            if (t < 1) t = 1;
        }
        pr[0] = 4;
        do pr[1] = add(rand_below(*c.world, 4), 1);
        while (pr[1] == q);
        return;
    }
}

// type 0x2F: while the parent (linked by its slots[2]) is in state 0x18, every resting shot k leaves
// its part k + 1 aimed at the ship (cos/sin * 6) on a leash (params k, k + 4); sound 0x72 if any left
void fire_a2f(EnemyContext& c, EnemyGroup& g) {   // 0x821C0FB8
    EnemyGroup* p = linked_parent(c, g, 2);
    if (!p || p->f_cc[0] != 0x18) return;
    int32_t left = g.f_08;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0 || i + 1 >= p->x.size()) continue;
        g.f_cc[i] = 1;
        g.x[i] = p->x[i + 1];
        g.y[i] = p->y[i + 1];
        g.params[i] = g.x[i];
        g.params[i + 4] = g.y[i];
        int32_t a = core::iatan2(sub(c.player->x_guess, g.x[i]) >> 8, sub(c.player->y_guess, g.y[i]) >> 8);
        g.speed_x[i] = mul(core::icos(a), 6);
        g.speed_y[i] = mul(core::isin(a), 6);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
    }
    if (g.f_08 < left) play_se(*c.world, 0x72);
}

// type 0x30: while the parent's params 0 is 7, every 60 to 120 seconds at random (f_14; halved on
// difficulty 2 and 4) each of its parts 0..19 alive on the screen sends a free shot (f_cc -1 -> 0; 3
// seconds: f_ec) from where it is, each found after the last
void fire_a30(EnemyContext& c, EnemyGroup& g) {   // 0x821C1148
    EnemyGroup* p = linked_parent(c, g);
    if (!p || p->params[0] != 7) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = add(rand_below(*c.world, add(sub(frames(c, 3600), frames(c, 1800)), 1)), frames(c, 1800));
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t k = 0;
    for (size_t j = 0; j < 20 && j < p->x.size(); j++) {
        if (!on_screen(*p, j) || p->hp[j] <= 0) continue;
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != -1) continue;
            g.f_cc[i] = 0;
            g.f_ec[i] = frames(c, 90);
            g.x[i] = p->x[j];
            g.y[i] = p->y[j];
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            k++;
            break;
        }
    }
}

// type 0x31: while the parent's (linked by its slots[1]) params 0 is 7..9, every 60 to 120 seconds at
// random (f_14; halved on difficulty 2 and 4), if any of its parts 20..27 is alive, a random one of
// them (hp not 0) on the screen fires a sturdy (hp 5) aimed shot (0x300); with two or more alive a
// second follows from another (not checked for the screen)
void fire_a31(EnemyContext& c, EnemyGroup& g) {   // 0x821C1360
    EnemyGroup* p = linked_parent(c, g, 1);
    if (!p || p->params[0] <= 6 || p->params[0] >= 10) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = add(rand_below(*c.world, add(sub(frames(c, 3600), frames(c, 1800)), 1)), frames(c, 1800));
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t n = 0;
    for (size_t j = 20; j < 28; j++)
        if (p->hp[j] > 0 && ++n > 1) n = 2;
    if (n < 1) return;
    auto pick = [&] {
        size_t j;
        do j = size_t(add(rand_below(*c.world, 8), 20));
        while (p->hp[j] == 0);
        return j;
    };
    size_t j = pick();
    if (!on_screen(*p, j)) return;
    int32_t k = 0;
    for (; n > 0; n--) {
        size_t next = j;
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            g.hp[i] = 5;
            g.x[i] = p->x[j];
            g.y[i] = p->y[j];
            aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], 0x300);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            k++;
            if (n == 2)
                do next = pick();
                while (next == j);
            break;
        }
        j = next;
    }
}

// type 0x32: while the parent's (linked by its slots[2]) params 0 is 8 or 9, when the wait (f_14) runs
// out with its point (params 9 << 8, (params 12 & ~0xFF) + params 10 * 0x100) on the screen (x checked
// only on the right) and 4 shots left, every 5 seconds (halved on difficulty 2 and 4) a cross of 4
// sturdy shots (hp 5; cos/sin * 3) leaves it, from angle params 6 >> 4 a quarter turn apart
void fire_a32(EnemyContext& c, EnemyGroup& g) {   // 0x821C1748
    EnemyGroup* p = linked_parent(c, g, 2);
    if (!p || p->params[0] <= 7 || p->params[0] >= 10) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    auto& pp = p->params;
    int32_t x = int32_t(uint32_t(pp[9]) << 8);
    int32_t y = add(int32_t(uint32_t(pp[12]) & 0xFFFFFF00u), mul(pp[10], 0x100));
    if (x >= 0x1AB01 || y < 0 || y >= 0xDC01 || g.f_08 <= 3) return;
    t = frames(c, 150);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    int32_t a = pp[6] >> 4, k = 0;
    for (int s = 0; s < 4; s++, a = (a + 0x40) & 0xFF) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            g.speed_x[i] = mul(core::icos(a), 3);
            g.speed_y[i] = mul(core::isin(a), 3);
            g.x[i] = x;
            g.y[i] = y;
            g.hp[i] = 5;
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            k++;
            break;
        }
    }
}

// type 0x33: while the parent is in state 3, 5, 7 or 9, every 10 seconds (f_14; halved on difficulty
// 2 and 4), if any of its parts from 1 is alive, a resting shot leaves a random part 1..10 (hp not 0)
// aimed at the ship (0x200). (With none of 1..10 left the original would look forever; the port stops.)
void fire_a33(EnemyContext& c, EnemyGroup& g) {   // 0x821C1948
    EnemyGroup* p = linked_parent(c, g);
    if (!p) return;
    int32_t st = p->f_cc[0];
    if (st != 3 && st != 5 && st != 7 && st != 9) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = frames(c, 300);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    if (p->count <= 1) return;
    int32_t up = 0;
    for (int32_t k = 1; k < p->count; k++) up += p->hp[size_t(k)] > 0;
    if (up == 0) return;
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        size_t j;
        int tries = 0;
        do {
            j = size_t(add(rand_below(*c.world, 10), 1));
            if (++tries > 1000000) return;
        } while (j >= p->hp.size() || p->hp[j] == 0);
        g.x[i] = p->x[j];
        g.y[i] = p->y[j];
        aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], 0x200);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

// type 0x34: while the parent (linked by its slots[1]) is in state 0x11, every 5 seconds (f_14; halved
// on difficulty 2 and 4) a sturdy (hp 5) aimed shot (0x300) leaves its part 0 (no first step)
void fire_a34(EnemyContext& c, EnemyGroup& g) {   // 0x821C1C80
    EnemyGroup* p = linked_parent(c, g, 1);
    if (!p || p->f_cc[0] != 0x11) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = frames(c, 150);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    for (int32_t k = 0; k < g.count; k++) {
        size_t i = size_t(k);
        if (g.f_cc[i] != 0) continue;
        g.f_cc[i] = 1;
        g.hp[i] = 5;
        g.x[i] = p->x[0];
        g.y[i] = p->y[0];
        aim_speed(c.player->x_guess, c.player->y_guess, g.x[i], g.y[i], g.speed_x[i], g.speed_y[i], 0x300);
        g.f_fc[i] = shield_wait(c);
        g.f_08 = sub(g.f_08, 1);
        return;
    }
}

// type 0x35: while the parent (linked by its slots[2]) is in state 0x13, every 46 seconds (f_14;
// halved on difficulty 2 and 4), with 16 shots left (f_08), a ring of 16 (cos/sin * 6, a sixteenth of
// a turn apart; 15 seconds: f_ec) leaves its part 0; sound 0x79
void fire_a35(EnemyContext& c, EnemyGroup& g) {   // 0x821C1F40
    EnemyGroup* p = linked_parent(c, g, 2);
    if (!p || p->f_cc[0] != 0x13) return;
    int32_t& t = g.f_14;
    if (t != 0) {
        if (t < 1) return;
        t = sub(t, 1);
        if (t != 0) return;
    }
    t = frames(c, 1380);
    int32_t d = c.player->difficulty_guess;
    if (d == 2 || d == 4) {
        t = core::div(t, 2);
        if (t < 1) t = 1;
    }
    if (g.f_08 <= 15) return;
    int32_t a = 0, k = 0;
    for (int s = 0; s < 16; s++, k++) {
        for (; k < g.count; k++) {
            size_t i = size_t(k);
            if (g.f_cc[i] != 0) continue;
            g.f_cc[i] = 1;
            g.x[i] = p->x[0];
            g.y[i] = p->y[0];
            g.speed_x[i] = mul(core::icos(a), 6);
            g.speed_y[i] = mul(core::isin(a), 6);
            a = add(a, 0x10);
            g.f_ec[i] = frames(c, 450);
            g.f_fc[i] = shield_wait(c);
            g.f_08 = sub(g.f_08, 1);
            break;
        }
    }
    play_se(*c.world, 0x79);
}

// attached pass 2: while the ship can be shot at (player +0x30 is 1) every attached group fires by its
// type (1..0x35)
void fire_attached_groups(EnemyContext& c) {   // 0x821C2278
    if (c.player->f_30 != 1) return;
    for (EnemyGroup& g : *c.attached) {
        switch (g.type) {
        case 0x01: fire_a01(c, g); break;
        case 0x02: fire_a02(c, g); break;
        case 0x03: fire_a03(c, g); break;
        case 0x04: fire_a04(c, g); break;
        case 0x05: fire_a05(c, g); break;
        case 0x06: fire_a06(c, g); break;
        case 0x07: fire_a07(c, g); break;
        case 0x08: fire_a08(c, g); break;
        case 0x09: fire_a09(c, g); break;
        case 0x0A: fire_a0a(c, g); break;
        case 0x0B: fire_a0b(c, g); break;
        case 0x0C: fire_a0c(c, g); break;
        case 0x0D: fire_a0d(c, g); break;
        case 0x0E: fire_a0e(c, g); break;
        case 0x0F: fire_a0f(c, g); break;
        case 0x10: fire_a10(c, g); break;
        case 0x11: fire_a11(c, g); break;
        case 0x12: fire_a12(c, g); break;
        case 0x13: fire_a13(c, g); break;
        case 0x14: fire_a14(c, g); break;
        case 0x15: fire_a15(c, g); break;
        case 0x16: fire_a16(c, g); break;
        case 0x17: fire_a17(c, g); break;
        case 0x18: fire_a18(c, g); break;
        case 0x19: fire_a19(c, g); break;
        case 0x1A: fire_a1a(c, g); break;
        case 0x1B: fire_a1b(c, g); break;
        case 0x1C: fire_a1c(c, g); break;
        case 0x1D: fire_a1d(c, g); break;
        case 0x1E: fire_a1e(c, g); break;
        case 0x1F: fire_a1f(c, g); break;
        case 0x20: fire_a20(c, g); break;
        case 0x21: fire_a21(c, g); break;
        case 0x22: fire_a22(c, g); break;
        case 0x23: fire_a23(c, g); break;
        case 0x24: fire_a24(c, g); break;
        case 0x25: fire_a25(c, g); break;
        case 0x26: fire_a26(c, g); break;
        case 0x27: fire_a27(c, g); break;
        case 0x28: fire_a28(c, g); break;
        case 0x29: fire_a29(c, g); break;
        case 0x2A: fire_a2a(c, g); break;
        case 0x2B: fire_a2b(c, g); break;
        case 0x2C: fire_a2c(c, g); break;
        case 0x2D: fire_a2d(c, g); break;
        case 0x2E: fire_a2e(c, g); break;
        case 0x2F: fire_a2f(c, g); break;
        case 0x30: fire_a30(c, g); break;
        case 0x31: fire_a31(c, g); break;
        case 0x32: fire_a32(c, g); break;
        case 0x33: fire_a33(c, g); break;
        case 0x34: fire_a34(c, g); break;
        case 0x35: fire_a35(c, g); break;
        default: break;
        }
    }
}

}  // namespace game
