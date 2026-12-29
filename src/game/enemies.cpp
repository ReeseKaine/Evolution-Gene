#include "game/enemies.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <algorithm>

namespace game {

using core::add;
using core::mul;

namespace {

// |a - b| as the game does it ("sub." then the other way round if negative): 32-bit, wrapping
int32_t absdiff(int32_t a, int32_t b) {
    int32_t d = int32_t(uint32_t(a) - uint32_t(b));
    return d < 0 ? int32_t(uint32_t(b) - uint32_t(a)) : d;
}
int32_t arg(const uint16_t* cmd, int word) { return int16_t(cmd[word]); }   // word 2 = first argument

EnemyGroup* free_group(EnemyContext& c) {
    for (auto& g : *c.groups)
        if (g.type == -1) return &g;
    return nullptr;
}

EnemyGroup* free_attached(EnemyContext& c) {
    for (auto& g : *c.attached)
        if (g.type == -1) return &g;
    return nullptr;
}

int32_t index_of(EnemyContext& c, const EnemyGroup* g) { return int32_t(g - c.groups->data()); }

void link(EnemyContext& c, EnemyGroup& main, EnemyGroup& a) {
    a.slots[0] = index_of(c, &main);
    main.slots[0] = int32_t(&a - c.attached->data());
}

// the attachment is made when the command's first argument is 0, or on the harder settings
bool attach_wanted(EnemyContext& c, const uint16_t* cmd) {
    return int16_t(cmd[2]) == 0 || is_hard_guess(c.player->difficulty_guess);
}

// on the harder settings an attachment's +0x14 timer is halved (at least 1)
void halve_on_hard(EnemyContext& c, EnemyGroup& a) {
    if (is_hard_guess(c.player->difficulty_guess)) {
        a.f_14 = a.f_14 / 2;
        if (a.f_14 < 1) a.f_14 = 1;
    }
}

int32_t frames_per(EnemyContext& c, int32_t n);

// frames at 30 fps -> frames at the current rate
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(c.world->frame_rate(), n), 30); }

void common_init(EnemyGroup& g, int32_t state_size) {
    g.f_0c = -1;
    g.f_10 = -1;
    g.f_14 = -1;
    g.timer = 300;
    g.state.resize(size_t(uint32_t(state_size)), 0);
    for (auto* v : {&g.x, &g.y, &g.f_78, &g.hp, &g.f_98, &g.speed_x, &g.speed_y, &g.f_cc, &g.score_guess, &g.f_ec, &g.f_fc})
        v->resize(size_t(uint32_t(g.count)), 0);
    g.params.resize(15, 0);
}

// 0x821D2CB0
void reset_slots(EnemyGroup& g) {
    g.slots.resize(8, -1);
    g.flags.resize(8, false);
    for (int i = 0; i < 8; i++) {
        g.slots[i] = -1;
        g.flags[i] = false;
    }
}

}  // namespace

void EnemyGroup::init_one(int32_t t, int32_t px, int32_t py) {
    type = t;
    count = 1;
    f_08 = 1;
    common_init(*this, 1);
    reset_slots(*this);
    state[0] = -1;
    x[0] = px;
    y[0] = py;
    f_78[0] = 0;
    hp[0] = 0;
    f_98[0] = 0;
    f_a8 = 0;
    speed_x[0] = 0;
    speed_y[0] = 0;
    f_ec[0] = 0;
    f_fc[0] = 0;
    for (auto& p : params) p = 0;
    f_11c = 0;
}

void EnemyGroup::init_many(int32_t t, int32_t n) {
    f_08 = n;
    type = t;
    count = n;
    common_init(*this, n);
    f_a8 = 0;
    reset_slots(*this);
    for (int32_t i = 0; i < count; i++) {
        state[i] = -1;
        x[i] = y[i] = f_78[i] = hp[i] = f_98[i] = 0;
        speed_x[i] = speed_y[i] = f_ec[i] = f_fc[i] = 0;
    }
    for (auto& p : params) p = 0;
    f_11c = 0;
}

bool is_hard_guess(int32_t d) { return d == 2 || d == 4; }

namespace {
// (rate * n * 30) / 30 (the original's form, kept for the wrap-around)
int32_t frames_per(EnemyContext& c, int32_t n) { return core::div(mul(mul(c.world->frame_rate(), n), 30), 30); }
}  // namespace

int32_t rand_below(EnemyWorld& w, int32_t n) {
    uint32_t r = uint32_t(w.rand());
    return n ? int32_t(r % uint32_t(n)) : 0;
}

void play_se(EnemyWorld& w, int32_t id) {
    if (id != -1) w.se_play(id, 213, 120, 0);
}

void play_se_at(EnemyWorld& w, int32_t id, int32_t a, int32_t b, int32_t c) {
    if (id != -1) w.se_play(id, a, b, c);
}

void enemy_0a(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(10, mul(arg(cmd, 6), 256), mul(arg(cmd, 7), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->speed_x[0] = arg(cmd, 4) * 256;
    g->speed_y[0] = arg(cmd, 4) * 256;
    g->state[0] = arg(cmd, 5);
    g->f_ec[0] = frames(c, 180);
    g->params[0] = arg(cmd, 8);
    static const int32_t kScore[] = {150, 160, 170, 200, 220};
    int32_t s = g->state[0];
    g->score_guess[0] = (s >= 0 && s <= 4) ? kScore[s] : 250;
    play_se(*c.world, 0x73);
}

void enemy_0c(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    int32_t side = rand_below(*c.world, 2);   // 0 = from the left, 1 = from the right
    int32_t extra = c.game_mode_guess == 16 ? 0x2800 : 0;
    int32_t px = side == 0 ? -0x1000 - extra : extra + 0x1BB00;
    g->init_one(12, px, mul(arg(cmd, 5), 256));
    g->timer = frames(c, 18000);
    g->hp[0] = arg(cmd, 3);
    g->speed_x[0] = mul(mul(side ? -1 : 1, arg(cmd, 4)), 256);
    g->score_guess[0] = 300;
    play_se(*c.world, 0x6D);
}

void enemy_23(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x23, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->speed_x[0] = arg(cmd, 4) * 256;
    g->speed_y[0] = 0;
    g->score_guess[0] = 10;
    g->params[0] = arg(cmd, 4) * 256;
    g->params[1] = g->params[0] * 2;
    g->params[2] = arg(cmd, 7);
    g->params[3] = 0;
    g->params[4] = 0;
}

namespace {
void row(EnemyContext& c, const uint16_t* cmd, int32_t type, int32_t score) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(type, arg(cmd, 7));
    g->timer = frames(c, 13500);
    for (int32_t i = 0; i < g->count; i++) {
        g->hp[i] = arg(cmd, 3);
        g->score_guess[i] = score;
        g->x[i] = mul(add(mul(arg(cmd, 8), i), arg(cmd, 5)), 256);
        g->y[i] = mul(add(mul(arg(cmd, 9), i), arg(cmd, 6)), 256);
    }
}
}  // namespace

void enemy_24(EnemyContext& c, const uint16_t* cmd) { row(c, cmd, 0x24, 10); }
void enemy_25(EnemyContext& c, const uint16_t* cmd) { row(c, cmd, 0x25, 20); }

void enemy_0b(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x0B, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 36000);
    g->hp[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    g->f_ec[0] = frames(c, 600);
    g->score_guess[0] = 2200;
    g->f_11c = c.player->f_1d4;
    for (int i = 0; i < 9; i++) g->params[i] = -1;
    g->params[9] = 0x1AA00 - g->x[0];
    g->params[10] = absdiff(g->params[9], g->x[0]) >> 8;
}

void enemy_0f(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_simple(0x0F);
    g->timer = frames(c, 13500);
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    int32_t hi = frames(c, 3600), lo = frames(c, 2700), base = frames(c, 2700);
    g->f_ec[0] = add(rand_below(*c.world, add(add(hi, -lo), 1)), base);
    g->score_guess[0] = 200;
    g->params[0] = (rand_below(*c.world, 201) + 20) * 256;
    g->params[1] = 0xF000;
    g->params[2] = g->params[0];
    g->params[3] = 0xF000;
    g->params[4] = arg(cmd, 4) * 256;
    g->params[5] = c.player->x_guess <= g->params[0] ? -0x200 : 0x200;
    g->params[6] = rand_below(*c.world, 0xA01) - 0x500;
    g->params[7] = 0;
    g->params[8] = 0;
}

void enemy_10(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_simple(0x10);
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->speed_x[0] = arg(cmd, 4) * 256;
    g->speed_y[0] = arg(cmd, 4) * 256;
    g->score_guess[0] = 300;
    switch (arg(cmd, 7)) {   // 1: reversed across, 2: reversed up/down, 3: both
    case 1: g->speed_x[0] = -g->speed_x[0]; break;
    case 3: g->speed_x[0] = -g->speed_x[0]; g->speed_y[0] = -g->speed_y[0]; break;
    case 2: g->speed_y[0] = -g->speed_y[0]; break;
    default: break;
    }
    for (int i = 0; i < 6; i++) {
        g->params[i] = g->x[0];
        g->params[6 + i] = g->y[0];
    }
}

void enemy_1a(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x1A, arg(cmd, 7));
    g->timer = frames(c, 13500);
    if (!g->f_cc.empty()) g->f_cc[0] = 0;     // (the original writes it even for an empty group)
    if (!g->f_ec.empty()) g->f_ec[0] = frames(c, 180);
    for (int32_t i = 0; i < g->count; i++) {
        g->hp[i] = arg(cmd, 3);
        g->x[i] = arg(cmd, 5) * 256;
        g->y[i] = arg(cmd, 6) * 256;
        g->score_guess[i] = 50;
    }
    g->params[0] = arg(cmd, 5) * 256;
    g->params[1] = arg(cmd, 6) * 256;
    g->params[2] = 0;
    g->params[3] = 0;
    g->params[4] = (arg(cmd, 8) != 0 ? -1 : 1) * arg(cmd, 4);
    g->params[5] = arg(cmd, 9);
}

namespace {
// 0x5A / 0x5B: a long-lived enemy with movement limits; which pair of limits is fixed at 0x600
// depends on the direction parameter
void limits(EnemyGroup* g, int dir_index, int a, int b, int a_copy, int b_copy) {
    int32_t dir = g->params[dir_index];
    if (dir == 0 || dir == 1) g->params[b] = g->params[b_copy] = 0x600;
    else g->params[a] = g->params[a_copy] = 0x600;
}
}  // namespace

void enemy_5a(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x5A, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 108000);
    g->f_cc[0] = 1;
    g->hp[0] = 0;
    g->f_ec[0] = core::div(mul(mul(c.world->frame_rate(), arg(cmd, 9)), 30), 30);
    g->params[0] = arg(cmd, 4) * 256;
    g->params[1] = arg(cmd, 7) * 256;
    g->params[2] = arg(cmd, 8) * 256;
    g->params[3] = arg(cmd, 9);
    g->params[4] = arg(cmd, 10);
    g->params[5] = arg(cmd, 11) * 256;
    g->params[6] = arg(cmd, 12);
    g->params[7] = g->params[1];
    g->params[8] = g->params[2];
    limits(g, 6, 1, 2, 7, 8);
}

void enemy_5b(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x5B, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 108000);
    g->hp[0] = 0;
    g->params[0] = arg(cmd, 4) * 256;
    g->params[1] = arg(cmd, 7) * 256;
    g->params[2] = arg(cmd, 8) * 256;
    g->params[3] = arg(cmd, 9) * 256;
    g->params[4] = arg(cmd, 10) * 256;
    g->params[5] = arg(cmd, 11);
    g->params[6] = g->params[1];
    g->params[7] = g->params[2];
    limits(g, 5, 1, 2, 6, 7);
}

void enemy_05(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(5, mul(arg(cmd, 6), 256), mul(arg(cmd, 7), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->state[0] = arg(cmd, 5);
    static const int32_t kScore[] = {100, 120, 150, 200, 220};
    int32_t s = g->state[0];
    g->score_guess[0] = (s >= 0 && s <= 4) ? kScore[s] : 250;
    for (int i = 0; i < 4; i++) g->params[i] = arg(cmd, 6 + i) * 256;
    int32_t v = arg(cmd, 4);
    if (g->params[2] <= g->params[0]) v = -v;
    g->speed_x[0] = v * 256;
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_simple(3);
    a->timer = frames(c, 13500);
    link(c, *g, *a);
    a->f_cc[0] = -1;
    a->f_ec[0] = frames(c, 90);
    a->score_guess[0] = 10;
}

namespace {
// 0x11 / 0x12: one enemy with an attached group of n
void with_group(EnemyContext& c, const uint16_t* cmd, int32_t type, int32_t score, int32_t a_type, int32_t a_max,
                int32_t a_score) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(type, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = score;
    g->params[0] = arg(cmd, 9);
    g->params[1] = 0x40;
    g->params[2] = 0;
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    int32_t n = arg(cmd, 7);
    if (a_max && n > a_max) n = a_max;
    a->init_many(a_type, n);
    a->timer = frames(c, 13500);
    a->f_10 = frames_per(c, arg(cmd, 8));
    a->f_14 = frames_per(c, arg(cmd, 8));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        if (a_score) a->score_guess[k] = a_score;
    }
}
}  // namespace

void enemy_11(EnemyContext& c, const uint16_t* cmd) { with_group(c, cmd, 0x11, 200, 0x16, 0, 100); }
void enemy_12(EnemyContext& c, const uint16_t* cmd) { with_group(c, cmd, 0x12, 300, 0x17, 6, 0); }

void enemy_19(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x19, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->speed_x[0] = 0;
    g->speed_y[0] = 0;
    g->f_ec[0] = frames(c, 180);
    g->score_guess[0] = 600;
    g->params[2] = arg(cmd, 4) * 256;
    g->params[3] = 0;
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x0B, 16);
    a->timer = frames(c, 13500);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_1b(EnemyContext& c, const uint16_t* cmd) {   // a ring of n enemies, radius 427
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x1B, arg(cmd, 7));
    g->timer = frames(c, 13500);
    if (!g->f_cc.empty()) g->f_cc[0] = 1;
    if (!g->f_ec.empty()) g->f_ec[0] = frames(c, 180);
    for (int32_t i = 0; i < g->count; i++) {
        g->hp[i] = arg(cmd, 3);
        g->score_guess[i] = 50;
    }
    g->params[0] = arg(cmd, 5) * 256;
    g->params[1] = arg(cmd, 6) * 256;
    g->params[2] = 427;
    g->params[3] = 0;
    g->params[4] = (arg(cmd, 8) != 0 ? -1 : 1) * arg(cmd, 4);
    g->params[5] = arg(cmd, 9);
    int32_t n = g->count;
    if (n == 0) return;   // (the original crashes: a divide by zero)
    int32_t r = g->params[2], cx = g->params[0], cy = g->params[1];
    int32_t a = mul(g->params[3], 25);
    for (int32_t i = 0; i < n; i++) {
        g->x[i] = add(mul(core::icos(a), r), cx);
        g->y[i] = add(mul(core::isin(a), r), cy);
        a = add(256 / n, a) & 0xFF;
    }
}

void enemy_26(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x26, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 100;
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x11, 1);
    a->timer = frames(c, 13500);
    int32_t hi = frames(c, 1350), lo = frames(c, 300), base = frames(c, 300);
    a->f_14 = add(rand_below(*c.world, add(add(hi, -lo), 1)), base);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_34(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x34, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 36000);
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    g->score_guess[0] = 1500;
    g->params[0] = arg(cmd, 7) * 256;
    g->params[1] = arg(cmd, 8) * 256;
    g->params[2] = 0;
    g->f_11c = c.player->f_1d4;
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x1F, 1);
    a->timer = frames(c, 36000);
    a->f_10 = frames(c, 300);
    a->f_14 = frames(c, 300);
    link(c, *g, *a);
    a->f_cc[0] = 0;
    a->params[0] = 0;
    a->params[1] = 3;
}

void enemy_46(EnemyContext& c, const uint16_t* cmd) {   // the boss? 100000 points
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x46, 5);
    c.player->f_1d0 = c.player->f_1cc;
    g->timer = frames(c, 67500);
    g->f_cc[0] = 0;
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->x[0] = 0xD500;
    g->y[0] = 0x5000;
    g->f_ec[0] = 0;
    g->score_guess[0] = 100000;
    g->f_08 = 1;
    g->params[2] = 0;
    g->params[3] = 0;
    g->params[4] = 8;
    for (int32_t k = 1; k < g->count; k++) {
        g->hp[k] = 0;
        g->f_ec[k] = 0;
    }
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x24, 20);
    a->timer = frames(c, 67500);
    a->params[0] = 0;
    a->f_14 = frames(c, 60);
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 100;
    }
}

void enemy_06(EnemyContext& c, const uint16_t* cmd) {   // three enemies coming in from the sides
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(6, 3);
    g->timer = frames(c, 13500);
    for (int k = 0; k < 3; k++) {
        g->f_cc[k] = 0;
        g->hp[k] = arg(cmd, 3);
    }
    if (c.game_mode_guess == 16) *c.edge_margin_guess = 0x3200;
    int32_t m = *c.edge_margin_guess;
    bool big = arg(cmd, 5) != 0;
    int32_t x0 = add(big ? -0x2000 : -0x1000, -m);
    int32_t step = big ? 0x1800 : 0x1000, score = big ? 300 : 200;
    g->state[0] = big ? 5 : 2;
    g->state[1] = big ? 4 : 1;
    g->state[2] = big ? 3 : 0;
    g->x[0] = x0;
    g->x[1] = add(m, big ? 0x1CB00 : 0x1BB00);
    g->x[2] = x0;
    g->y[0] = arg(cmd, 7) * 256;
    g->y[1] = add(g->y[0], step);
    g->y[2] = add(g->y[1], step);
    for (int k = 0; k < 3; k++) g->score_guess[k] = score;
    g->f_ec[0] = 0;
    g->f_ec[1] = add(frames(c, 300), g->f_ec[0]);
    g->f_ec[2] = add(frames(c, 300), g->f_ec[1]);
    g->params[0] = 0;
    g->params[1] = arg(cmd, 6) * 256;
    g->params[2] = g->y[0];
    g->speed_x[0] = arg(cmd, 4) * 256;
    g->speed_x[1] = arg(cmd, 4) * -256;
    g->speed_x[2] = arg(cmd, 4) * 256;
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_simple(4);
    a->timer = frames(c, 13500);
    link(c, *g, *a);
    a->f_cc[0] = 0;
}

namespace {
// a child group in the main array: main.slots[0] -> child, main.flags[0] set
EnemyGroup* make_child(EnemyContext& c, EnemyGroup& main) {
    EnemyGroup* ch = free_group(c);
    if (!ch) return nullptr;
    main.slots[0] = index_of(c, ch);
    main.flags[0] = true;
    return ch;
}

void child_common(EnemyContext& c, EnemyGroup& ch) {
    ch.f_08 = 0;
    ch.f_0c = 0;
    ch.timer = frames(c, 13500);
}

void link_child(EnemyContext& c, EnemyGroup& ch, EnemyGroup& a) {   // attachment of a child
    a.slots[0] = index_of(c, &ch);
    ch.slots[0] = int32_t(&a - c.attached->data());
}
}  // namespace

void enemy_0d(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    int32_t side = rand_below(*c.world, 2);
    g->init_one(0x0D, side == 0 ? -0x1000 : 0x1BB00, mul(arg(cmd, 5), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->speed_x[0] = mul(mul(side ? -1 : 1, arg(cmd, 4)), 256);
    g->score_guess[0] = 600;
    g->params[0] = (rand_below(*c.world, 0x148) + 0x32) * 256;
    g->params[1] = 0;
    g->params[2] = 0;
    g->params[3] = frames(c, -360);
    if (EnemyGroup* ch = make_child(c, *g)) {
        ch->init_many(0x2D, 5);
        child_common(c, *ch);
        for (int32_t k = 0; k < ch->count; k++) ch->f_cc[k] = ch->hp[k] = 0;
        if (attach_wanted(c, cmd))
            if (EnemyGroup* a = free_attached(c)) {
                a->init_many(7, 5);
                a->timer = frames(c, 13500);
                a->f_14 = frames(c, 1800);
                halve_on_hard(c, *a);
                link_child(c, *ch, *a);
                for (int32_t k = 0; k < a->count; k++) {
                    a->f_cc[k] = -1;
                    a->score_guess[k] = 10;
                    a->f_ec[k] = frames(c, 90);
                }
            }
    }
    play_se(*c.world, 0x6D);
}

void enemy_0e(EnemyContext& c, const uint16_t* cmd) {   // moves from (p0, p1) toward (p2, p3)
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x0E, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    g->f_ec[0] = 0;
    g->score_guess[0] = 100;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 5) * 256;
    p[1] = arg(cmd, 6) * 256;
    p[2] = arg(cmd, 7) * 256;
    p[3] = arg(cmd, 8) * 256;
    p[4] = arg(cmd, 4) * 256;
    p[5] = arg(cmd, 9);
    p[6] = arg(cmd, 10);
    p[7] = arg(cmd, 11);
    p[8] = 0;
    int32_t dx = absdiff(p[2], p[0]), dy = absdiff(p[3], p[1]);
    int32_t v = arg(cmd, 9);
    int32_t sx = p[2] <= p[0] ? -v : v, sy = p[3] <= p[1] ? -v : v;
    if (dx == 0) {
        g->speed_x[0] = 0;
        g->speed_y[0] = sy;
        g->state[0] = 0;
    } else if (dy == 0) {
        g->speed_x[0] = sx;
        g->speed_y[0] = 0;
        g->state[0] = 0;
    } else if (dy < dx) {
        g->speed_x[0] = sx;
        g->speed_y[0] = p[3] <= p[1] ? -0x100 : 0x100;
        g->state[0] = 1;
    } else {
        g->speed_x[0] = p[2] <= p[0] ? -0x100 : 0x100;
        g->speed_y[0] = sy;
        g->state[0] = 2;
    }
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(8, 1);
    a->timer = frames(c, 13500);
    a->f_14 = frames(c, 300);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_16(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x16, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 300;
    g->f_10 = frames_per(c, arg(cmd, 9));
    g->f_14 = frames_per(c, arg(cmd, 9));
    g->params[0] = arg(cmd, 7);
    EnemyGroup* ch = make_child(c, *g);
    if (!ch) return;
    ch->init_many(0x17, arg(cmd, 8));
    child_common(c, *ch);
    for (int32_t k = 0; k < ch->count; k++) {
        ch->f_cc[k] = 0;
        ch->hp[k] = 0;
        ch->state[k] = arg(cmd, 10);
        ch->f_78[k] = (ch->state[k] < 0 || ch->state[k] > 2) ? 3 : 1;
        ch->score_guess[k] = ch->state[k] < 3 ? 30 : 60;
    }
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x1C, arg(cmd, 8));
    a->timer = frames(c, 13500);
    a->f_10 = frames(c, 450);
    a->f_14 = frames(c, 450);
    halve_on_hard(c, *a);
    link_child(c, *ch, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_22(EnemyContext& c, const uint16_t* cmd) {   // four enemies, three round the first
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x22, 4);
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = (arg(cmd, 6) + 0x32) * 256;
    g->speed_x[0] = 0;
    g->speed_y[0] = arg(cmd, 4) * -256;
    g->score_guess[0] = 800;
    g->f_14 = frames(c, 900);
    g->params[0] = arg(cmd, 5) * 256;
    g->params[1] = arg(cmd, 6) * 256;
    g->params[2] = 0;
    g->params[3] = 0x1000;
    g->params[4] = 0;
    int32_t a = 0x40;
    for (int32_t k = 1; k < g->count; k++, a += 0x55) {
        g->x[k] = add(core::icos(a) * 40, g->x[0]);
        g->y[k] = add(core::isin(a) * 40, g->y[0]);
    }
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* at = free_attached(c);
    if (!at) return;
    at->init_many(0x10, arg(cmd, 7));
    at->timer = frames(c, 13500);
    at->f_0c = frames_per(c, arg(cmd, 8));
    at->f_10 = frames_per(c, arg(cmd, 9));
    at->f_14 = frames_per(c, arg(cmd, 9));
    halve_on_hard(c, *at);
    at->params[0] = arg(cmd, 8);
    at->params[1] = at->count;
    link(c, *g, *at);
    for (int32_t k = 0; k < at->count; k++) {
        at->f_cc[k] = 0;
        at->score_guess[k] = 20;
    }
}

void enemy_36(EnemyContext& c, const uint16_t* cmd) {   // seven enemies flying to a target point
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x36, 7);
    g->timer = frames(c, 36000);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->score_guess[0] = 2000;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = 4000;
    p[3] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[4] = 0;
    for (int32_t k = 1; k < g->count; k++) {
        g->x[k] = g->x[0];
        g->y[k] = g->y[0];
        g->f_ec[k] = 0;
    }
    g->f_ec[0] = 0;
    g->f_0c = 0;
    g->f_11c = c.player->f_1d4;
    int32_t x0 = g->x[0], y0 = g->y[0];
    int32_t dx = absdiff(p[0], x0), dy = absdiff(p[1], y0);
    int32_t sx = p[0] <= x0 ? -0x500 : 0x500, sy = y0 < p[1] ? 0x500 : -0x500;
    if (dx == dy) {
        g->speed_x[0] = sx;
        g->speed_y[0] = sy;
    } else if (dx == 0) {
        g->speed_x[0] = 0;
        g->speed_y[0] = sy;
    } else if (dy == 0) {
        g->speed_x[0] = sx;
        g->speed_y[0] = 0;
    } else if (dy < dx) {   // mostly across: full speed across, the rest in proportion
        g->speed_x[0] = sx;
        g->speed_y[0] = core::div(mul(dy, y0 < p[1] ? 0x500 : -0x500), dx);
    } else {
        g->speed_x[0] = core::div(mul(dx, x0 < p[0] ? 0x500 : -0x500), dy);
        g->speed_y[0] = sy;
    }
}

namespace {
int32_t neg(int32_t v) { return int32_t(0u - uint32_t(v)); }

// speed v (already *256) from (x0, y0) toward (tx, ty): full speed along the longer distance,
// in proportion along the other (0x18, 0x21)
void aim(EnemyGroup& g, int32_t tx, int32_t ty, int32_t v) {
    int32_t x0 = g.x[0], y0 = g.y[0];
    int32_t dx = absdiff(tx, x0), dy = absdiff(ty, y0);
    int32_t sx = tx <= x0 ? neg(v) : v, sy = ty <= y0 ? neg(v) : v;
    if (dx == dy) {
        g.speed_x[0] = sx;
        g.speed_y[0] = sy;
    } else if (dx == 0) {
        g.speed_x[0] = 0;
        g.speed_y[0] = sy;
    } else if (dy == 0) {
        g.speed_x[0] = sx;
        g.speed_y[0] = 0;
    } else if (dy < dx) {
        g.speed_x[0] = sx;
        int32_t q = core::div(mul(v, dy), dx);
        g.speed_y[0] = y0 < ty ? q : neg(q);
    } else {
        int32_t q = core::div(mul(v, dx), dy);
        g.speed_x[0] = x0 < tx ? q : neg(q);
        g.speed_y[0] = sy;
    }
}
}  // namespace

void enemy_07(EnemyContext& c, const uint16_t* cmd) {   // flies from (p0, p1) toward (p2, p3)
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(7, mul(arg(cmd, 6), 256), mul(arg(cmd, 7), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->state[0] = arg(cmd, 5);
    int32_t s = g->state[0];
    g->score_guess[0] = s == 0 ? 100 : s == 1 ? 120 : s == 2 ? 140 : s == 3 ? 200 : s == 4 ? 220 : 250;
    int32_t* p = g->params.data();
    for (int k = 0; k < 4; k++) p[k] = arg(cmd, 6 + k) * 256;
    int32_t dx = absdiff(p[2], p[0]), dy = absdiff(p[3], p[1]);
    int32_t v = arg(cmd, 4) * 256;
    int32_t sx = p[2] <= p[0] ? neg(v) : v, sy = p[3] <= p[1] ? neg(v) : v;
    if (dx == dy) {
        g->speed_x[0] = sx;
        g->speed_y[0] = sy;
    } else if (dx == 0) {   // straight down/up: very fast, toward the player's height
        g->speed_x[0] = 0;
        g->speed_y[0] = c.player->y_guess <= g->y[0] ? -0x80000 : 0x80000;
    } else if (dy == 0) {
        g->speed_x[0] = c.player->x_guess <= g->x[0] ? -0x80000 : 0x80000;
        g->speed_y[0] = 0;
    } else if (dx <= dy) {
        int32_t q = core::div(mul(v, dx), dy);
        g->speed_x[0] = p[0] < p[2] ? q : neg(q);
        g->speed_y[0] = sy;
    } else {
        g->speed_x[0] = sx;
        int32_t q = core::div(mul(v, dy), dx);
        g->speed_y[0] = p[1] < p[3] ? q : neg(q);
    }
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_simple(5);
    a->timer = frames(c, 13500);
    link(c, *g, *a);
    a->f_cc[0] = -1;
    a->f_ec[0] = frames(c, 90);
    a->score_guess[0] = 10;
}

void enemy_18(EnemyContext& c, const uint16_t* cmd) {   // a leader and three in fixed directions
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x18, 4);
    g->timer = frames(c, 18000);
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->score_guess[0] = 400;
    g->params[0] = arg(cmd, 7) * 256;
    g->params[1] = arg(cmd, 8) * 256;
    for (int32_t k = 1; k < g->count; k++) {   // direction 0..7: 0 right, 2 down, 4 left, 6 up
        g->f_cc[k] = 1;
        int32_t d = g->state[k] = arg(cmd, 8 + k);
        g->speed_x[k] = (d == 0 || d == 1 || d == 7) ? 0x300 : (d == 3 || d == 4 || d == 5) ? -0x300 : 0;
        g->speed_y[k] = (d == 1 || d == 2 || d == 3) ? 0x300 : (d == 5 || d == 6 || d == 7) ? -0x300 : 0;
    }
    aim(*g, g->params[0], g->params[1], arg(cmd, 4) * 256);
}

void enemy_21(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x21, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->f_78[0] = arg(cmd, 3);
    g->score_guess[0] = 500;
    g->f_0c = frames_per(c, arg(cmd, 9));
    g->f_10 = frames_per(c, arg(cmd, 10));
    g->f_14 = frames_per(c, arg(cmd, 10));
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = 0;
    int32_t q = core::div(0x5000, g->f_78[0]);   // the original traps on 0 hit points
    int32_t m = q > 0 ? q : 1;
    p[3] = core::div(mul(m, 30), mul(c.world->frame_rate(), 30));
    p[4] = 0;
    p[5] = arg(cmd, 9);
    p[6] = 1000;
    aim(*g, p[0], p[1], arg(cmd, 4) * 256);
}

namespace {
// 0x1E / 0x1F: four enemies; the first flies to (p0, p1); p5 = 4000 if p2 is under the distance
EnemyGroup* homing_four(EnemyContext& c, const uint16_t* cmd, int32_t type, int32_t time, int32_t score) {
    EnemyGroup* g = free_group(c);
    if (!g) return nullptr;
    g->init_many(type, 4);
    g->timer = frames(c, time);
    g->f_08 = 1;
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->f_ec[0] = 0;
    g->score_guess[0] = score;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = arg(cmd, 9) * 256;
    p[3] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[4] = arg(cmd, 4) * 256;
    p[5] = p[2] < p[3] ? 4000 : 1000;
    aim(*g, p[0], p[1], p[4]);
    return g;
}
}  // namespace

void enemy_1e(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = homing_four(c, cmd, 0x1E, 9000, 300);
    if (!g || c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x0D, 4);
    a->timer = frames(c, 9000);
    a->f_14 = frames(c, 240);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_1f(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = homing_four(c, cmd, 0x1F, 13500, 400);
    if (!g || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x0E, 4);
    a->timer = frames(c, 13500);
    a->f_14 = frames(c, 240);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) a->f_cc[k] = 0;
}

void enemy_2b(EnemyContext& c, const uint16_t* cmd) {   // a centre and eight round it, all moving together
    static const int32_t dx[8] = {-0x1127, 0x1127, -0x1127, 0x1127, -0x1127, 0x1127, -0x1127, 0x1127};
    static const int32_t dy[8] = {-0x2349, -0x2349, -0xBC9, -0xBC9, 0xBC9, 0xBC9, 0x2348, 0x2348};
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x2B, 9);
    int32_t time = frames(c, 54000);
    g->f_08 = add(g->f_08, -1);
    g->timer = time;
    g->f_cc[0] = 0;
    g->hp[0] = 0;
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->score_guess[0] = 1000;
    g->params[1] = 1000;
    g->params[0] = arg(cmd, 7);
    int32_t v = arg(cmd, 4);
    switch (g->params[0]) {   // direction: 0 down, 1 left, 2 up, 3 right
    case 0: g->speed_x[0] = 0; g->speed_y[0] = v; break;
    case 1: g->speed_x[0] = -v; g->speed_y[0] = 0; break;
    case 2: g->speed_x[0] = 0; g->speed_y[0] = -v; break;
    case 3: g->speed_x[0] = v; g->speed_y[0] = 0; break;
    default: break;
    }
    for (int32_t k = 1; k < g->count; k++) {
        g->hp[k] = arg(cmd, 3);
        g->speed_x[k] = g->speed_x[0];
        g->speed_y[k] = g->speed_y[0];
        g->score_guess[k] = 200;
    }
    for (int32_t k = 1; k < g->count; k++) {
        g->x[k] = add(dx[k - 1], g->x[0]);
        g->y[k] = add(dy[k - 1], g->y[0]);
    }
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x19, arg(cmd, 8));
    a->timer = frames(c, 54000);
    a->f_10 = frames_per(c, arg(cmd, 9));
    a->f_14 = frames_per(c, arg(cmd, 10));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

namespace {
// 0x13 / 0x14: one enemy flying to (p0, p1) with a row of attached ones moving in a fixed direction
void row_shooter(EnemyContext& c, const uint16_t* cmd, int32_t type, int32_t a_type, int32_t a_max,
                 int32_t a_speed, bool a_score, bool need_difficulty) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(type, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->hp[0] = arg(cmd, 3);
    g->state[0] = arg(cmd, 9);
    g->score_guess[0] = 400;
    g->params[0] = arg(cmd, 7) * 256;
    g->params[1] = arg(cmd, 8) * 256;
    aim(*g, g->params[0], g->params[1], arg(cmd, 4) * 256);
    if (need_difficulty && c.player->difficulty_guess == 0) return;
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    int32_t n = mul(arg(cmd, 10), 2);
    if (a_max && n > a_max - 1) n = a_max;
    a->init_many(a_type, n);
    a->f_0c = 0;
    a->timer = frames(c, 13500);
    a->f_10 = frames_per(c, arg(cmd, 11));
    a->f_14 = frames_per(c, arg(cmd, 11));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    int32_t d = arg(cmd, 9);   // 0 down, 1 left, 2 up, else right
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        if (a_score) a->score_guess[k] = 20;
        a->state[k] = d;
        a->speed_x[k] = d == 0 || d == 2 ? 0 : d == 1 ? -a_speed : a_speed;
        a->speed_y[k] = d == 0 ? a_speed : d == 2 ? -a_speed : 0;
    }
}
}  // namespace

void enemy_13(EnemyContext& c, const uint16_t* cmd) { row_shooter(c, cmd, 0x13, 9, 6, 0x400, false, false); }
void enemy_14(EnemyContext& c, const uint16_t* cmd) { row_shooter(c, cmd, 0x14, 10, 0, 0x200, true, true); }

void enemy_1c(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x1C, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->f_ec[0] = 0;
    g->score_guess[0] = 200;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[3] = arg(cmd, 4) * 256;
    p[4] = 4000;
    p[5] = arg(cmd, 9);
    aim(*g, p[0], p[1], p[3]);
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x0C, arg(cmd, 10));
    a->timer = frames(c, 13500);
    a->f_10 = frames_per(c, arg(cmd, 11));
    a->f_14 = frames_per(c, arg(cmd, 11));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_1d(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x1D, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->f_ec[0] = 0;
    g->score_guess[0] = 500;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[3] = arg(cmd, 4) * 256;
    p[4] = 4000;
    p[5] = arg(cmd, 9);
    aim(*g, p[0], p[1], arg(cmd, 13) * 256);   // the first leg uses a separate speed (word 13)
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x14, arg(cmd, 10));
    a->timer = frames(c, 13500);
    a->f_10 = frames_per(c, arg(cmd, 11));
    a->f_14 = frames_per(c, arg(cmd, 11));
    halve_on_hard(c, *a);
    a->params[0] = arg(cmd, 12);
    a->params[1] = 0;
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 50;
    }
}

void enemy_20(EnemyContext& c, const uint16_t* cmd) {   // flies through several way points
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x20, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 500;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = arg(cmd, 9) * 256;
    p[3] = arg(cmd, 10) * 256;
    p[6] = arg(cmd, 11) * 256;
    p[7] = arg(cmd, 12) * 256;
    p[4] = arg(cmd, 13) * 256;
    p[5] = arg(cmd, 14) * 256;
    p[8] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[9] = arg(cmd, 4) * 256;
    p[10] = 3000;
    p[11] = arg(cmd, 15);
    aim(*g, p[0], p[1], p[9]);
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x0F, arg(cmd, 16));
    a->timer = frames(c, 13500);
    a->f_10 = frames_per(c, arg(cmd, 17));
    a->f_14 = frames_per(c, arg(cmd, 17));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_27(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x27, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 20700);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 600;
    g->params[0] = arg(cmd, 7) * 256;
    g->params[1] = arg(cmd, 8) * 256;
    g->params[2] = arg(cmd, 9);
    g->state[0] = arg(cmd, 9);
    aim(*g, g->params[0], g->params[1], arg(cmd, 4) * 256);
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x12, mul(arg(cmd, 10), 3));   // rows of three
    a->timer = frames(c, 20700);
    a->f_0c = frames_per(c, arg(cmd, 11));
    a->f_10 = frames_per(c, arg(cmd, 12));
    a->f_14 = frames_per(c, arg(cmd, 12));
    halve_on_hard(c, *a);
    a->params[0] = arg(cmd, 11);
    a->params[1] = core::div(a->count, 3);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_28(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x28, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 13500);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 600;
    int32_t* p = g->params.data();
    for (int k = 0; k < 4; k++) p[k] = arg(cmd, 7 + k) * 256;
    p[4] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[5] = 500;
    p[6] = arg(cmd, 4) * 256;
    aim(*g, p[0], p[1], arg(cmd, 14) * 256);
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x13, mul(arg(cmd, 11), 2));   // pairs
    a->timer = frames(c, 13500);
    a->f_0c = frames_per(c, arg(cmd, 12));
    a->f_10 = frames_per(c, arg(cmd, 13));
    a->f_14 = frames_per(c, arg(cmd, 13));
    halve_on_hard(c, *a);
    a->params[0] = arg(cmd, 12);
    a->params[1] = core::div(a->count, 2);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

namespace {
// 0x29 / 0x2A: one enemy over three way points (p0,p1) (p2,p3) (p4,p5)
EnemyGroup* three_points(EnemyContext& c, const uint16_t* cmd, int32_t type) {
    EnemyGroup* g = free_group(c);
    if (!g) return nullptr;
    g->init_one(type, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 54000);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 500;
    int32_t* p = g->params.data();
    for (int k = 0; k < 6; k++) p[k] = arg(cmd, 7 + k) * 256;
    p[6] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    p[7] = 3000;
    p[8] = arg(cmd, 4) * 256;
    aim(*g, p[0], p[1], p[8]);
    return g;
}
}  // namespace

void enemy_29(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = three_points(c, cmd, 0x29);
    if (!g || c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x15, mul(arg(cmd, 13), 2));
    a->timer = frames(c, 54000);
    a->f_10 = frames_per(c, arg(cmd, 15));
    a->f_14 = frames_per(c, arg(cmd, 14));
    halve_on_hard(c, *a);
    int32_t* p = a->params.data();
    p[0] = arg(cmd, 16);
    p[1] = 0;
    p[2] = arg(cmd, 14);
    p[3] = 0;
    p[4] = arg(cmd, 13);
    p[5] = arg(cmd, 13);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 50;
    }
}

void enemy_2a(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = three_points(c, cmd, 0x2A);
    if (!g || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x18, arg(cmd, 13));
    a->timer = frames(c, 54000);
    a->f_10 = frames_per(c, arg(cmd, 14));
    a->f_14 = frames_per(c, arg(cmd, 14));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 100;
    }
}

namespace {
// like aim(), but the sign goes on before the division (0x33, 0x35)
void aim_signed(EnemyGroup& g, int32_t tx, int32_t ty, int32_t v) {
    int32_t x0 = g.x[0], y0 = g.y[0];
    int32_t dx = absdiff(tx, x0), dy = absdiff(ty, y0);
    int32_t sx = tx <= x0 ? neg(v) : v, sy = y0 < ty ? v : neg(v);
    if (dx == dy) {
        g.speed_x[0] = sx;
        g.speed_y[0] = sy;
    } else if (dx == 0) {
        g.speed_x[0] = 0;
        g.speed_y[0] = sy;
    } else if (dy == 0) {
        g.speed_x[0] = sx;
        g.speed_y[0] = 0;
    } else if (dy < dx) {
        g.speed_x[0] = sx;
        g.speed_y[0] = core::div(mul(dy, sy), dx);
    } else {
        g.speed_x[0] = core::div(mul(dx, sx), dy);
        g.speed_y[0] = sy;
    }
}
}  // namespace

void enemy_2c(EnemyContext& c, const uint16_t* cmd) {   // a formation of eleven with two attachments
    static const int32_t off[10][2] = {{-0x1800, 0}, {0x1800, 0}, {-0x3C99, -0x1980}, {-0x3C99, 0x1980},
                                       {-0x35E6, -0xD87}, {-0x35E6, 0xD87}, {0x3C99, -0x1980}, {0x3C99, 0x1980},
                                       {0x35E6, -0xD87}, {0x35E6, 0xD87}};   // 0x82028290
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x2C, 11);
    g->timer = frames(c, 54000);
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->score_guess[0] = 1200;
    int32_t v = arg(cmd, 4);
    switch (arg(cmd, 7)) {   // direction: 0 down, 1 left, 2 up, 3 right
    case 0: g->speed_x[0] = 0; g->speed_y[0] = v; break;
    case 1: g->speed_x[0] = -v; g->speed_y[0] = 0; break;
    case 2: g->speed_x[0] = 0; g->speed_y[0] = -v; break;
    case 3: g->speed_x[0] = v; g->speed_y[0] = 0; break;
    default: break;
    }
    for (int32_t k = 1; k < g->count; k++) {
        g->hp[k] = arg(cmd, 12);
        g->x[k] = add(g->x[0], off[k - 1][0]);
        g->y[k] = add(g->y[0], off[k - 1][1]);
        g->speed_x[k] = g->speed_x[0];
        g->speed_y[k] = g->speed_y[0];
        g->score_guess[k] = k > 2 ? 200 : 300;
    }
    if (c.player->difficulty_guess != 0 && attach_wanted(c, cmd))
        if (EnemyGroup* a = free_attached(c)) {
            a->init_many(0x1A, arg(cmd, 8));
            a->timer = frames(c, 54000);
            a->f_10 = frames_per(c, arg(cmd, 9));
            a->f_14 = frames_per(c, arg(cmd, 13));
            halve_on_hard(c, *a);
            link(c, *g, *a);
            for (int32_t k = 0; k < a->count; k++) {
                a->f_cc[k] = 0;
                a->score_guess[k] = 20;
            }
        }
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);   // the second one: main.slots[1]
    if (!a) return;
    a->init_many(0x1B, arg(cmd, 10));
    a->timer = frames(c, 54000);
    a->f_10 = frames_per(c, arg(cmd, 11));
    a->f_14 = frames_per(c, arg(cmd, 14));
    halve_on_hard(c, *a);
    a->slots[0] = index_of(c, g);
    g->slots[1] = int32_t(a - c.attached->data());
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 100;
    }
}

void enemy_33(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x33, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 45000);
    g->hp[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    g->score_guess[0] = 1300;
    g->f_10 = frames_per(c, arg(cmd, 10));
    g->f_14 = frames_per(c, arg(cmd, 10));
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = 500;
    p[4] = 0;
    g->f_11c = c.player->f_1d4;
    p[3] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    aim_signed(*g, p[0], p[1], 0x200);
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x1E, arg(cmd, 9));
    a->timer = frames(c, 45000);
    a->f_10 = frames_per(c, arg(cmd, 10));
    a->f_14 = frames_per(c, arg(cmd, 10));
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 30;
    }
}

void enemy_35(EnemyContext& c, const uint16_t* cmd) {
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x35, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 36000);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->score_guess[0] = 1500;
    g->params[0] = arg(cmd, 7) * 256;
    g->params[1] = arg(cmd, 8) * 256;
    g->params[2] = 0;
    g->f_11c = c.player->f_1d4;
    aim_signed(*g, g->params[0], g->params[1], 0x300);
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x20, mul(arg(cmd, 10), 15));
    a->timer = frames(c, 36000);
    link(c, *g, *a);
    a->f_14 = frames_per(c, arg(cmd, 9));
    a->f_10 = frames_per(c, arg(cmd, 9));
    halve_on_hard(c, *a);
    a->params[0] = arg(cmd, 10);
    a->params[1] = arg(cmd, 10);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = -1;
        a->score_guess[k] = 10;
        a->f_ec[k] = frames(c, 90);
    }
}

void enemy_37(EnemyContext& c, const uint16_t* cmd) {   // eleven, flying to a point; 2500 points
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x37, 11);
    g->timer = frames(c, 72000);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->f_ec[0] = 0;
    g->score_guess[0] = 2500;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = 0x1500;
    p[3] = add(rand_below(*c.world, 0x3201), 0x4700);
    p[3] = add(p[3], ~p[3] & 1);   // made odd
    p[4] = 0;
    p[5] = 0;
    g->f_11c = c.player->f_1d4;
    aim_signed(*g, p[0], p[1], 0x500);
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x23, 10);
    a->timer = frames(c, 72000);
    a->f_14 = frames(c, 900);
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = 0;
        a->score_guess[k] = 20;
    }
}

void enemy_38(EnemyContext& c, const uint16_t* cmd) {   // a centre and two sides, two attachments of 40
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x38, 3);
    g->timer = frames(c, 36000);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->x[0] = arg(cmd, 5) * 256;
    g->y[0] = arg(cmd, 6) * 256;
    g->score_guess[0] = 1500;
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = 1000;
    p[3] = 0;
    g->f_11c = c.player->f_1d4;
    aim_signed(*g, p[0], p[1], 0x500);
    g->hp[1] = arg(cmd, 9);
    g->hp[2] = arg(cmd, 9);
    g->x[1] = add(g->x[0], -0x4A00);
    g->y[1] = g->y[0];
    g->x[2] = add(g->x[0], 0x4A00);
    g->y[2] = g->y[0];
    g->score_guess[1] = 1000;
    g->score_guess[2] = 1000;
    auto fill = [&](EnemyGroup& a, int32_t type, int wa, int wb) {
        a.init_many(type, 40);
        a.timer = frames(c, 36000);
        a.f_0c = frames_per(c, arg(cmd, wa));
        a.f_10 = frames_per(c, arg(cmd, wb));
        a.f_14 = frames_per(c, arg(cmd, wb));
        halve_on_hard(c, a);
    };
    auto finish = [&](EnemyGroup& a, int wa) {
        a.params[0] = arg(cmd, wa);
        a.params[1] = 5;
        for (int32_t k = 0; k < a.count; k++) {
            a.f_cc[k] = 0;
            a.score_guess[k] = 20;
        }
    };
    if (c.player->difficulty_guess != 0 && attach_wanted(c, cmd))
        if (EnemyGroup* a = free_attached(c)) {
            fill(*a, 0x21, 12, 13);
            link(c, *g, *a);
            finish(*a, 12);
        }
    EnemyGroup* a = free_attached(c);   // always made: main.slots[1]
    if (!a) return;
    fill(*a, 0x22, 10, 11);
    a->slots[0] = index_of(c, g);
    g->slots[1] = int32_t(a - c.attached->data());
    finish(*a, 10);
}

void enemy_08(EnemyContext& c, const uint16_t* cmd) {   // flies from (p0, p1) toward (p2, p3), shoots
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(8, mul(arg(cmd, 6), 256), mul(arg(cmd, 7), 256));
    g->timer = frames(c, 27000);
    g->f_cc[0] = 0;
    g->hp[0] = arg(cmd, 3);
    g->state[0] = arg(cmd, 5);
    int32_t s = g->state[0];
    g->score_guess[0] = s == 0 ? 10 : s == 1 ? 20 : s == 2 ? 30 : s == 3 ? 50 : s == 4 ? 60 : 70;
    int32_t* p = g->params.data();
    for (int k = 0; k < 4; k++) p[k] = arg(cmd, 6 + k) * 256;
    aim(*g, p[2], p[3], arg(cmd, 4) * 256);   // the start (p0, p1) is the enemy's own position
    if (!attach_wanted(c, cmd) || arg(cmd, 10) < 1) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(6, arg(cmd, 10));
    a->timer = frames(c, 27000);
    a->f_10 = arg(cmd, 12);
    a->f_14 = arg(cmd, 11);
    if (a->f_14 == -1)   // -1: a random delay up to 30 seconds' worth
        a->f_14 = rand_below(*c.world, add(frames(c, 900), 1));
    else
        a->f_14 = frames_per(c, a->f_14);
    halve_on_hard(c, *a);
    link(c, *g, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = -1;
        a->score_guess[k] = 10;
        a->f_ec[k] = frames(c, 90);
    }
}

void enemy_32(EnemyContext& c, const uint16_t* cmd) {   // flies to a point, with a child group
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_one(0x32, mul(arg(cmd, 5), 256), mul(arg(cmd, 6), 256));
    g->timer = frames(c, 36000);
    g->hp[0] = arg(cmd, 3);
    g->f_cc[0] = 0;
    g->score_guess[0] = 1000;
    g->f_10 = frames_per(c, arg(cmd, 10));
    g->f_14 = frames_per(c, arg(cmd, 10));
    int32_t* p = g->params.data();
    p[0] = arg(cmd, 7) * 256;
    p[1] = arg(cmd, 8) * 256;
    p[2] = 500;
    p[4] = 0;
    p[6] = arg(cmd, 11) * 256;
    p[7] = arg(cmd, 12) * 256;
    g->f_11c = c.player->f_1d4;
    p[3] = int32_t(core::distance(g->x[0], g->y[0], p[0], p[1]));
    aim_signed(*g, p[0], p[1], 0x200);
    EnemyGroup* ch = make_child(c, *g);
    if (!ch) return;
    ch->init_many(0x3C, arg(cmd, 9));
    ch->f_08 = 0;
    ch->f_0c = 0;
    ch->timer = frames(c, 36000);
    for (int32_t k = 0; k < ch->count; k++) {
        ch->f_cc[k] = 0;
        ch->hp[k] = 0;
        int32_t h = arg(cmd, 3) >> 2;
        ch->f_78[k] = h < 1 ? 1 : h > 5 ? 5 : h;
    }
    if (!attach_wanted(c, cmd)) return;
    EnemyGroup* a = free_attached(c);
    if (!a) return;
    a->init_many(0x1D, arg(cmd, 9));
    a->timer = frames(c, 36000);
    a->f_14 = frames(c, 1800);
    link_child(c, *ch, *a);
    for (int32_t k = 0; k < a->count; k++) {
        a->f_cc[k] = -1;
        a->score_guess[k] = 10;
        a->f_ec[k] = 3;
    }
}

void enemy_49(EnemyContext& c, const uint16_t* cmd) {   // a boss: 250000 points, three attachments
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x49, 5);
    c.player->f_1d0 = c.player->f_1cc;
    g->timer = frames(c, 112500);
    g->f_cc[0] = 0;
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->x[0] = 0xD500;
    g->y[0] = -0x2000;
    g->speed_x[0] = 0;
    g->speed_y[0] = 0xA00;
    g->f_ec[0] = 0;
    g->score_guess[0] = 250000;
    g->params[0] = 0xD500;
    g->params[1] = 0x11000;
    g->params[11] = 0xD5 - (arg(cmd, 5) >> 1);
    g->params[12] = (arg(cmd, 5) >> 1) + 0xD5;
    g->f_08 = 1;
    for (int32_t k = 1; k < g->count; k++) {
        g->hp[k] = 0;
        g->x[k] = g->x[0];
        g->y[k] = g->y[0];
        g->f_ec[k] = 0;
    }
    if (c.player->difficulty_guess == 0 || !attach_wanted(c, cmd)) return;
    auto attach = [&](int32_t type, int32_t n, int slot) -> EnemyGroup* {
        EnemyGroup* a = free_attached(c);
        if (!a) return nullptr;
        a->init_many(type, n);
        a->timer = frames(c, 112500);
        a->slots[0] = index_of(c, g);
        g->slots[slot] = int32_t(a - c.attached->data());
        return a;
    };
    if (EnemyGroup* a = attach(0x2D, 40, 0)) {
        a->f_14 = frames(c, 1800);
        halve_on_hard(c, *a);
        a->params[1] = 0;
        for (int32_t k = 0; k < a->count; k++) {
            a->f_cc[k] = 0;
            a->score_guess[k] = 50;
        }
    }
    if (EnemyGroup* a = attach(0x2E, 20, 1)) {
        a->f_14 = frames(c, 450);
        halve_on_hard(c, *a);
        a->params[0] = 4;
        a->params[1] = rand_below(*c.world, 4) + 1;
        for (int32_t k = 0; k < a->count; k++) {
            a->f_cc[k] = 0;
            a->score_guess[k] = 20;
        }
    }
    if (EnemyGroup* a = attach(0x2F, 4, 2))
        for (int32_t k = 0; k < a->count; k++) a->f_cc[k] = 0;
}

namespace {
int32_t row_score(int32_t kind) {   // 0: no score written
    static const int32_t t[25] = {0,   10,  20,  30,  50,  100, 150, 20,  40,  60,  60,  110, 160,
                                  100, 150, 200, 300, 350, 400, 150, 160, 170, 200, 250, 300};
    return kind >= 1 && kind <= 24 ? t[kind] : 0;
}
}  // namespace

void enemy_02(EnemyContext& c, const uint16_t* cmd) {   // the classic block: five rows of invaders
    struct Row { int32_t kind, hp, speed, n, x_step, y_step; } rows[5];
    int32_t total = 0;
    for (int r = 0; r < 5; r++) {
        Row& w = rows[r];
        w.kind = arg(cmd, 7 + 3 * r);
        w.hp = arg(cmd, 8 + 3 * r);
        w.speed = arg(cmd, 9 + 3 * r);
        bool wide = w.kind != 0 && (core::div(w.kind - 1, 3) & 1);   // kinds 4-6, 10-12, ...: big
        w.n = w.kind == 0 ? 2 : wide ? 6 : 12;
        w.x_step = wide ? 0x2000 : 0x1000;
        w.y_step = wide ? 0x1800 : 0x1000;
        total += w.n;
    }
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(2, total);
    g->timer = frames(c, 27000);
    g->f_0c = frames_per(c, arg(cmd, 5));
    g->f_10 = frames_per(c, arg(cmd, 6));
    g->f_14 = frames_per(c, arg(cmd, 6));
    g->params[0] = 0;
    g->params[2] = 1;
    g->params[8] = 0;
    g->params[9] = 0;
    g->params[10] = frames(c, 600);
    int32_t next_y = arg(cmd, 4) * 256, idx = 0, small_rows = 0, big_rows = 0;
    for (int r = 0; r < 5; r++) {
        const Row& w = rows[r];
        int32_t row_y = (r ? w.y_step >> 1 : 0) + next_y;
        int32_t margin = c.game_mode_guess == 16 ? 0x2800 : 0;
        bool fixed_y = w.kind >= 7 && w.kind <= 12;
        for (int32_t i = 0; i < w.n; i++) {   // pairs from both edges inward
            int32_t x = (i >> 1) * (w.x_step * 2) + margin + w.x_step;
            g->x[idx + i] = (i & 1) ? x + 0x1AB00 : -x;
            g->y[idx + i] = fixed_y ? 0xBC00 : row_y;
        }
        if (w.kind < 13 || w.kind > 18) small_rows += w.n;
        else big_rows += w.n;
        for (int32_t i = 0; i < w.n; i++) {
            int32_t k = idx + i;
            g->state[k] = w.kind;
            g->f_78[k] = w.hp;
            g->hp[k] = w.hp;
            g->speed_x[k] = w.speed * 256;
            g->speed_y[k] = w.speed * 256;
            g->f_cc[k] = w.kind == 0 ? 2 : 0;
            g->f_ec[k] = frames_per(c, w.kind >= 19 && w.kind <= 24 ? 87 : 0);
            if (int32_t s = row_score(w.kind)) g->score_guess[k] = s;
        }
        idx += w.n;
        g->f_08 = add(g->f_08, w.kind == 0 ? -2 : 0);
        next_y = (w.y_step >> 1) + row_y;
        g->params[3 + r] = row_y;
    }
    if (attach_wanted(c, cmd)) small_rows = big_rows = 0;   // (sic: the flag turns them off here)
    if (small_rows > 0)
        if (EnemyGroup* a = free_attached(c)) {
            a->init_many(1, small_rows / 3);
            a->timer = frames(c, 27000);
            link(c, *g, *a);
            int32_t lo = frames(c, 300);
            a->params[0] = add(rand_below(*c.world, add(add(frames(c, 3000), -lo), 1)), lo);
            int32_t d = c.player->difficulty_guess;
            if (d == 2 || d == 4) {
                a->params[0] = a->params[0] / 2;
                if (a->params[0] < 1) a->params[0] = 1;
            }
            for (int32_t k = 0; k < a->count; k++) {
                a->f_cc[k] = -1;
                a->score_guess[k] = 10;
                a->f_ec[k] = frames(c, 90);
            }
        }
    if (big_rows > 0) {
        int32_t m = big_rows / 3, n = m < 2 ? 2 : m > 3 ? 4 : m;
        for (int32_t j = 0; j < n; j++) {
            EnemyGroup* a = free_attached(c);
            if (!a) continue;
            a->init_many(2, 4);
            a->timer = frames(c, 27000);
            a->slots[0] = index_of(c, g);
            g->slots[1 + j] = int32_t(a - c.attached->data());
            int32_t lo = frames(c, 300);
            a->params[0] = add(rand_below(*c.world, add(add(frames(c, 900), -lo), 1)), lo);
            a->f_cc[0] = 0;
        }
    }
}

namespace {
// an attached group linked to main.slots[slot]
EnemyGroup* attach_slot(EnemyContext& c, EnemyGroup& g, int32_t type, int32_t n, int32_t time, int slot) {
    EnemyGroup* a = free_attached(c);
    if (!a) return nullptr;
    a->init_many(type, n);
    a->timer = frames(c, time);
    a->slots[0] = index_of(c, &g);
    g.slots[slot] = int32_t(a - c.attached->data());
    return a;
}

int32_t rand_frames(EnemyContext& c, int32_t lo, int32_t hi) {   // frames(lo) .. frames(hi)
    int32_t a = frames(c, hi), b = frames(c, lo), base = frames(c, lo);
    return add(rand_below(*c.world, add(add(a, -b), 1)), base);
}

void fill_attached(EnemyGroup& a, int32_t f_cc, int32_t score) {
    for (int32_t k = 0; k < a.count; k++) {
        a.f_cc[k] = f_cc;
        a.score_guess[k] = score;
    }
}
}  // namespace

void enemy_4a(EnemyContext& c, const uint16_t* cmd) {   // the mothership: 72 parts in rings
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x4A, 72);
    c.player->f_1d0 = c.player->f_1cc;
    g->timer = frames(c, 58500);
    int32_t cx = 0xD5, cy = 0x78, cz = 0;
    if (c.game_mode_guess == 16) {
        cx = arg(cmd, 8);
        cy = arg(cmd, 9);
        cz = arg(cmd, 10);
    }
    int32_t X = cx * 256, Y = cy * 256;
    auto part = [&](int k, int32_t hp_word, int32_t a, int32_t r, int32_t ox, int32_t oy, int32_t score) {
        g->hp[k] = 0;
        g->f_78[k] = arg(cmd, hp_word);
        g->x[k] = add(core::icos(a) * r, ox);
        g->y[k] = add(core::isin(a) * r, oy);
        g->score_guess[k] = score;
    };
    for (int i = 0; i < 20; i++) part(i, 5, ((i * 256) / 20 - 64) & 255, 0x6D, X, Y, 200);   // outer ring
    for (int j = 0; j < 8; j++) {   // inner ring; every other one also marks a point (64..67)
        part(20 + j, 6, (j * 32 - 64) & 255, 0x45, X, Y, 800);
        if (!(j & 1)) {
            int m = j / 2 + 64;
            g->x[m] = g->x[20 + j] >> 8;
            g->y[m] = g->y[20 + j] >> 8;
            g->f_ec[m] = 0;
        }
    }
    static const int32_t ring_angle[4] = {0xC0, 0x00, 0x40, 0x80};
    for (int s = 0; s < 4; s++) {   // four small rings round points 20 out; centres in 68..71
        int32_t ox = add(core::icos(ring_angle[s]) * 20, X), oy = add(core::isin(ring_angle[s]) * 20, Y);
        for (int j = 0; j < 8; j++) part(28 + 8 * s + j, 7, (j * 32 - 64) & 255, 20, ox, oy, 500);
        g->x[68 + s] = ox >> 8;
        g->y[68 + s] = oy >> 8;
        g->f_ec[68 + s] = 0;
    }
    for (int k = 60; k < 64; k++) {
        g->x[k] = cx;
        g->y[k] = cy;
        g->f_ec[k] = 0;
    }
    int32_t* p = g->params.data();
    for (int k = 0; k < 13; k++) p[k] = 0;
    p[5] = 0x96;
    p[9] = cx;
    p[10] = cy;
    p[11] = cz;
    g->f_08 = 0x3C;
    if (!attach_wanted(c, cmd)) return;
    if (EnemyGroup* a = attach_slot(c, *g, 0x30, 100, 58500, 0)) {
        a->f_14 = rand_frames(c, 1800, 3600);
        halve_on_hard(c, *a);
        fill_attached(*a, -1, 10);
    }
    if (EnemyGroup* a = attach_slot(c, *g, 0x31, 10, 58500, 1)) {
        a->f_14 = rand_frames(c, 900, 1800);
        halve_on_hard(c, *a);
        fill_attached(*a, 0, 100);
    }
    if (c.player->difficulty_guess == 0) return;
    if (EnemyGroup* a = attach_slot(c, *g, 0x32, 40, 58500, 2)) {
        a->f_14 = frames(c, 150);
        halve_on_hard(c, *a);
        fill_attached(*a, 0, 30);
    }
}

void enemy_4b(EnemyContext& c, const uint16_t* cmd) {   // a boss of 11 parts
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x4B, 11);
    c.player->f_1d0 = c.player->f_1cc;
    g->timer = frames(c, 162000);
    g->f_cc[0] = 0;
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->x[0] = 0xD500;
    g->y[0] = 0x7800;
    g->f_08 = 1;
    g->f_0c = frames(c, 9000);
    for (int k = 1; k <= 10; k++) {
        g->f_cc[k] = 0;
        g->hp[k] = 0;
        g->f_78[k] = arg(cmd, 5);
        g->f_ec[k] = 0;
        g->params[k - 1] = 0;
    }
    if (!attach_wanted(c, cmd)) return;
    if (c.player->difficulty_guess != 0)
        if (EnemyGroup* a = attach_slot(c, *g, 0x33, 30, 162000, 0)) {
            a->f_14 = frames(c, 300);
            halve_on_hard(c, *a);
            fill_attached(*a, 0, 20);
        }
    if (EnemyGroup* a = attach_slot(c, *g, 0x34, 30, 162000, 1)) {
        a->f_14 = frames(c, 150);
        halve_on_hard(c, *a);
        fill_attached(*a, 0, 100);
    }
    if (EnemyGroup* a = attach_slot(c, *g, 0x35, 80, 162000, 2)) {
        a->f_14 = frames(c, 1380);
        halve_on_hard(c, *a);
        fill_attached(*a, 0, 20);
    }
}

void enemy_47(EnemyContext& c, const uint16_t* cmd) {   // a boss: 150000 points, a ring of 8, a child
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x47, 9);
    c.player->f_1d0 = c.player->f_1cc;
    g->timer = frames(c, 67500);
    g->f_cc[0] = 0;
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->x[0] = 0xD500;
    g->y[0] = 0x12200;
    g->speed_x[0] = 0;
    g->speed_y[0] = -0x500;
    g->f_ec[0] = 0;
    g->score_guess[0] = 150000;
    g->f_08 = 1;
    g->params[0] = 0xD500;
    g->params[1] = 0x2000;
    g->params[10] = 6;
    g->params[11] = 0;
    int32_t u = 0xD0;
    for (int32_t k = 1; k < g->count; k++, u += 0x20) {   // a ring round (0xD500, 0x2000)
        int32_t a = u % 256;
        g->f_cc[k] = 1;
        g->hp[k] = 0;
        g->f_78[k] = arg(cmd, 5);
        g->x[k] = core::icos(a) * 0x15E + 0xD500;
        g->y[k] = core::isin(a) * 0x15E + 0x2000;
        g->f_ec[k] = frames(c, 10500);
        g->score_guess[k] = 1000;
    }
    g->f_0c = 0;
    g->f_10 = 0xD0;
    for (int i = 0; i < 4; i++) {   // four boxes in the player/game object (+0x4C8 ...)
        int32_t* b = &c.player->f_4c8[4 * i];
        b[1] = 0x3900 + 0x6000 * i;
        b[3] = 0x1800;
        b[2] = 0xC800;
        b[4] = 0;
    }
    if (attach_wanted(c, cmd)) {
        if (EnemyGroup* a = attach_slot(c, *g, 0x25, 8, 67500, 0)) {
            a->f_14 = frames(c, 60);
            for (int32_t k = 0; k < a->count; k++) a->f_cc[k] = 0;
        }
        if (EnemyGroup* a = attach_slot(c, *g, 0x26, 60, 67500, 1)) {
            a->f_14 = frames(c, 450);
            for (int32_t k = 0; k < a->count; k++) a->f_cc[k] = 0;
        }
        if (EnemyGroup* a = attach_slot(c, *g, 0x27, 20, 67500, 2)) {
            a->f_14 = frames(c, 60);
            halve_on_hard(c, *a);
            fill_attached(*a, 0, 100);
        }
    }
    EnemyGroup* ch = free_group(c);   // a child in slot 3 (the original searches after the boss)
    if (!ch) return;
    ch->init_many(0x2E, 4);
    ch->f_08 = 0;
    ch->timer = frames(c, 67500);
    g->slots[3] = index_of(c, ch);
    g->flags[3] = true;
    ch->f_0c = 0;
    for (int32_t k = 0; k < ch->count; k++) {
        ch->f_cc[k] = 0;
        ch->hp[k] = 0;
        ch->speed_y[k] = 0;
        ch->state[k] = 1;
        ch->f_ec[k] = frames(c, 180);
        ch->score_guess[k] = 200;
    }
}

namespace {
// 0x821B0100: put the first enemy at "from", aim it at "to" (params 0, 1) at unit speed
void place_and_aim(EnemyGroup& g, const int32_t from[2], const int32_t to[2]) {
    g.x[0] = from[0];
    g.y[0] = from[1];
    g.params[0] = to[0];
    g.params[1] = to[1];
    int32_t a = core::iatan2((to[0] - from[0]) >> 8, (to[1] - from[1]) >> 8);
    g.speed_x[0] = core::icos(a);
    g.speed_y[0] = core::isin(a);
}

EnemyGroup* child_in_slot(EnemyContext& c, EnemyGroup& main, int slot) {
    EnemyGroup* ch = free_group(c);
    if (!ch) return nullptr;
    main.slots[slot] = index_of(c, ch);
    main.flags[slot] = true;
    return ch;
}
}  // namespace

void enemy_48(EnemyContext& c, const uint16_t* cmd) {   // the last boss: 59 parts, 200000 points
    static const int32_t start[2] = {0x36E00, 0x15400}, home[2] = {-0x10B00, -0xCA00};   // 0x820282E0
    static const int32_t off[59][2] = {   // 0x82028460: part positions round the first
        {0, 0}, {0, 0x6400}, {-0x1CF00, -0x3000}, {-0x19300, -0x3000}, {-0x12A00, -0x3000},
        {-0x11100, -0x3000}, {-0xF900, -0x3000}, {-0x9700, -0x4E00}, {-0x7900, -0x6100},
        {0x1CF00, -0x3000}, {0x19300, -0x3000}, {0x12A00, -0x3000}, {0x11100, -0x3000},
        {0xF900, -0x3000}, {0x9700, -0x4E00}, {0x7900, -0x6100}, {-0x1FF00, 0xC00}, {0x1FF00, 0xC00},
        {-0x1F500, 0x3A00}, {-0x1D300, 0x3A00}, {-0x1B100, 0x3A00}, {-0x19500, 0x3A00},
        {-0x17E00, 0x3A00}, {-0x16700, 0x3A00}, {-0x15000, 0x3A00}, {-0x13000, 0x3A00},
        {-0x10E00, 0x3A00}, {-0xC600, 0x3A00}, {0x1F500, 0x3A00}, {0x1D300, 0x3A00}, {0x1B100, 0x3A00},
        {0x19500, 0x3A00}, {0x17E00, 0x3A00}, {0x16700, 0x3A00}, {0x15000, 0x3A00}, {0x13000, 0x3A00},
        {0x10E00, 0x3A00}, {0xC600, 0x3A00}, {-0x1C500, 0x4D00}, {-0x16000, 0x4D00}, {-0xFB00, 0x4D00},
        {-0x9600, 0x4D00}, {0x1C500, 0x4D00}, {0x16000, 0x4D00}, {0xFB00, 0x4D00}, {0x9600, 0x4D00},
        {-0x17300, 0x4000}, {0x17300, 0x4000}, {-0xF100, 0x5400}, {0xF100, 0x5400}, {-0xD700, 0x4400},
        {-0xBE00, 0x4400}, {0xD700, 0x4400}, {0xBE00, 0x4400}, {-0x6900, 0x7800}, {0x6900, 0x7800},
        {-0x3900, 0x7D00}, {0x3900, 0x7D00}, {0x200, 0x6B00}};
    EnemyGroup* g = free_group(c);
    if (!g) return;
    g->init_many(0x48, 59);
    c.player->f_1d0 = c.player->f_1cc;
    g->timer = frames(c, 333000);
    g->f_cc[0] = 0;
    g->hp[0] = 0;
    g->f_78[0] = arg(cmd, 3);
    g->f_ec[0] = 0;
    g->f_0c = frames(c, 4500);
    if (c.player->f_1cc == 0) {   // flies in from the corner
        place_and_aim(*g, start, home);
        g->params[2] = 1;
        c.player->f_1e0 = 0;
    } else {
        place_and_aim(*g, home, home);
        g->params[2] = 1;
        c.player->f_1e0 = 0x159;
    }
    g->params[5] = 0;
    g->params[6] = arg(cmd, 3);
    for (int32_t k = 1; k < g->count; k++) {
        g->f_cc[k] = 0;
        g->hp[k] = 0;
        g->f_ec[k] = 0;
        auto part = [&](int word, int32_t score, bool delay) {
            g->f_78[k] = arg(cmd, word);
            g->score_guess[k] = score;
            if (delay) g->f_ec[k] = frames(c, 900);
        };
        if (k == 1) part(3, 200000, true);   // the core
        else if (k <= 15 || (k >= 50 && k <= 53)) part(5, 500, true);
        else if (k <= 17) part(6, 2500, true);
        else if (k <= 37) part(7, 400, true);
        else if (k <= 45) part(8, 1500, false);
        else if (k <= 49) part(9, 2000, false);
        else if (k <= 57) part(10, 1500, false);
        else if (k == 58) {
            g->f_78[58] = arg(cmd, 3);
            g->f_ec[58] = 0;
        }
        g->x[k] = add(off[k][0], g->x[0]);
        g->y[k] = add(off[k][1], g->y[0]);
        g->speed_x[k] = 0;
        g->speed_y[k] = 0;
    }
    bool hard_ok = c.player->difficulty_guess != 0 && attach_wanted(c, cmd);
    if (hard_ok) {
        if (EnemyGroup* a = attach_slot(c, *g, 0x28, 20, 333000, 0)) {
            a->f_14 = frames(c, 2700);
            halve_on_hard(c, *a);
            a->params[1] = 0;
            fill_attached(*a, 0, 50);
        }
        if (EnemyGroup* a = attach_slot(c, *g, 0x29, 20, 333000, 1)) {
            a->f_14 = frames(c, 900);
            halve_on_hard(c, *a);
            fill_attached(*a, 0, 100);
        }
        if (EnemyGroup* a = attach_slot(c, *g, 0x2A, 4, 333000, 2)) {
            a->f_14 = frames(c, 1800);
            for (int32_t k = 0; k < a->count; k++) a->f_cc[k] = 0;
        }
        for (int s = 3; s <= 4; s++)
            if (EnemyGroup* a = attach_slot(c, *g, s == 3 ? 0x2B : 0x2C, 2, 333000, s)) {
                a->f_14 = 0;
                for (int32_t k = 0; k < a->count; k++) a->f_cc[k] = 0;
            }
    }
    if (EnemyGroup* ch = child_in_slot(c, *g, 5)) {
        ch->init_many(0x17, 10);
        ch->f_08 = 0;
        ch->timer = frames(c, 333000);
        ch->f_14 = frames(c, 450);
        ch->f_0c = 0;
        ch->f_10 = frames(c, 450);
        for (int32_t k = 0; k < ch->count; k++) {
            ch->f_cc[k] = 0;
            ch->hp[k] = 0;
            ch->f_78[k] = 1;
            ch->state[k] = 0;
            ch->score_guess[k] = 30;
        }
        if (c.player->difficulty_guess != 0 && attach_wanted(c, cmd))
            if (EnemyGroup* a = free_attached(c)) {
                a->init_many(0x1C, 10);
                a->timer = frames(c, 333000);
                a->f_10 = frames(c, 450);
                a->f_14 = frames(c, 450);
                halve_on_hard(c, *a);
                link_child(c, *ch, *a);
                fill_attached(*a, 0, 20);
            }
    }
    if (EnemyGroup* ch = child_in_slot(c, *g, 6)) {
        ch->init_many(0x3C, 30);
        ch->f_08 = 0;
        ch->timer = frames(c, 333000);
        ch->f_14 = frames(c, 300);
        ch->f_0c = 0;
        ch->f_10 = frames(c, 300);
        for (int32_t k = 0; k < ch->count; k++) {
            ch->f_cc[k] = 0;
            ch->hp[k] = 0;
            ch->f_78[k] = 10;
        }
        if (attach_wanted(c, cmd))
            if (EnemyGroup* a = free_attached(c)) {
                a->init_many(0x1D, 30);
                a->timer = frames(c, 333000);
                a->f_14 = frames(c, 1800);
                halve_on_hard(c, *a);
                link_child(c, *ch, *a);
                for (int32_t k = 0; k < a->count; k++) {
                    a->f_cc[k] = -1;
                    a->score_guess[k] = 10;
                    a->f_ec[k] = 3;
                }
            }
    }
    if (EnemyGroup* ch = child_in_slot(c, *g, 7)) {
        rand_below(*c.world, 2);   // drawn and not used
        ch->init_many(0x50, 4);
        ch->f_08 = 0;
        ch->timer = frames(c, 333000);
        ch->f_14 = frames(c, 900);
        ch->f_0c = 0;
        ch->f_10 = frames(c, 900);
        for (int32_t k = 0; k < ch->count; k++) {
            ch->hp[k] = 0;
            ch->f_78[k] = 20;
            ch->score_guess[k] = 300;
        }
    }
}

}  // namespace game

// ---- the dispatcher 0x821B3460 and what it calls ----
namespace game {

void add_explosion(EnemyContext& c, int32_t x, int32_t y) {
    ExplosionsGuess& e = *c.explosions;
    for (int i = 0; i < 30; i++)
        if (e.timer[i] == 0) {
            e.y[i] = y >> 8;
            e.x[i] = x >> 8;
            e.timer[i] = frames(c, 90);
            return;
        }
}

void free_enemy_group(EnemyContext& c, EnemyGroup& g) {
    if (c.game_mode_guess == 16 && (g.list_guess == 0 || g.list_guess == 1)) c.world->net_free_guess(g.list_guess, g);
    g.type = -1;
    g.count = 0;
    g.f_08 = 0;
    g.f_0c = -1;
    g.f_10 = -1;
    g.f_14 = -1;
    reset_slots(g);
    for (auto* v : {&g.state, &g.x, &g.y, &g.f_78, &g.hp, &g.f_98, &g.speed_x, &g.speed_y, &g.f_cc, &g.score_guess, &g.f_ec, &g.f_fc})
        std::vector<int32_t>().swap(*v);   // emptied and freed (params are kept)
    g.f_a8 = 0;
    g.f_11c = 0;
}

void unlink_enemy_group(EnemyContext& c, EnemyGroup& g) {
    for (size_t k = 0; k < g.slots.size(); k++) {
        int32_t s = g.slots[k];
        if (s < 0) continue;
        bool main = k < g.flags.size() && g.flags[k];
        if (s >= (main ? kGroupCount : kAttachedCount)) continue;   // (never in the game)
        EnemyGroup& t = main ? (*c.groups)[s] : (*c.attached)[s];
        for (size_t j = 0; j < t.slots.size(); j++)
            if (t.slots[j] == -1 || t.slots[j] == g.index_guess) {   // (a free slot unlinks too)
                g.slots[k] = -1;
                if (k < g.flags.size()) g.flags[k] = false;
                t.slots[j] = -1;
            }
    }
}

void release_lock(EnemyContext& c, int32_t kind, int32_t group, int32_t enemy) {
    LockOnsGuess& l = *c.locks;
    for (int i = 0; i < 8; i++)
        if (l.kind[i] == kind && l.group[i] == group && l.enemy[i] == enemy) {
            l.f_5dc[i] = 0;
            l.kind[i] = l.group[i] = l.enemy[i] = -1;
            break;
        }
    // (groups past the local arrays live in the network lists: not reached from the dispatcher)
    if (group < 0 || (kind != 0 && kind != 1) || group >= (kind ? kGroupCount : kAttachedCount)) return;
    EnemyGroup& g = kind ? (*c.groups)[group] : (*c.attached)[group];
    if (enemy >= 0 && enemy < g.count) g.f_98[enemy] = 0;   // no longer locked on
}

namespace {

// 0x71-0x74: every main group of the chosen types blows up (living enemies explode) and is freed
void clear_main(EnemyContext& c, bool (*match)(int32_t)) {
    for (int32_t gi = 0; gi < kGroupCount; gi++) {
        EnemyGroup& g = (*c.groups)[gi];
        if (!match(g.type)) continue;
        for (int32_t k = 0; k < g.count; k++)
            if (g.hp[k] > 0) {
                add_explosion(c, g.x[k], g.y[k]);
                if (c.player->mode_04 == 3) release_lock(c, 1, gi, k);
            }
        unlink_enemy_group(c, g);
        free_enemy_group(c, g);
    }
}

void clear_boxes(EnemyContext& c) {   // the four boxes of command 0x47
    auto& b = c.player->f_4c8;
    for (int i = 0; i < 4; i++)
        if (b[4 + 4 * i] > 0) {
            b[4 + 4 * i] = 0;
            add_explosion(c, b[1 + 4 * i], b[2 + 4 * i]);
        }
}

// explode the enemies whose +0xCC is not "gone", mark them gone, count them in +0x08
void kill_parts(EnemyContext& c, EnemyGroup& a, int32_t ai, int32_t gone, bool zero_hp, bool locks) {
    for (int32_t k = 0; k < a.count; k++)
        if (a.f_cc[k] != gone) {
            if (zero_hp) a.hp[k] = 0;
            add_explosion(c, a.x[k], a.y[k]);
            if (locks && c.player->mode_04 == 3) release_lock(c, 0, ai, k);
            a.f_cc[k] = gone;
            a.f_08 = std::min(a.f_08 + 1, a.count);
        }
}

// an attached group whose parent no longer holds it in slot n is freed
void free_unless_held(EnemyContext& c, EnemyGroup& a, int n) {
    int32_t p = a.slots[0];
    if (p != -1 && a.index_guess == (*c.groups)[p].slots[n]) return;
    free_enemy_group(c, a);
}
void free_if_done(EnemyContext& c, EnemyGroup& a, int n) {
    if (a.f_08 == a.count) free_unless_held(c, a, n);
}

// 0x75: every attached group's parts blow up; the group is freed when its parent let go of it
void clear_attached(EnemyContext& c) {
    for (int32_t ai = 0; ai < kAttachedCount; ai++) {
        EnemyGroup& a = (*c.attached)[ai];
        switch (a.type) {
        case 0x00: case 0x01: case 0x03: case 0x05: case 0x06: case 0x07: case 0x1D: case 0x20: case 0x30:
            kill_parts(c, a, ai, -1, false, false);
            free_if_done(c, a, 0);
            break;
        case 0x02: {
            if (a.count < 1) break;   // (the original reads past an empty vector)
            if (a.f_cc[0] != 0) {
                add_explosion(c, a.x[0], a.y[0]);
                a.f_cc[0] = 0;
            }
            if (a.slots[0] == -1) {
                free_enemy_group(c, a);
                break;
            }
            const auto& ps = (*c.groups)[a.slots[0]].slots;
            for (int j = 1; j < 8; j++) {
                if (a.index_guess == ps[j]) break;
                if (j == 7) free_enemy_group(c, a);   // held in none of slots 1-7
            }
            break;
        }
        case 0x04:
            if (a.count < 1) break;
            if (a.f_cc[0] != 0) {
                add_explosion(c, a.x[0], a.y[0]);
                a.f_cc[0] = 0;
            }
            free_unless_held(c, a, 0);   // (whether or not all are counted)
            break;
        case 0x08: case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
            kill_parts(c, a, ai, 0, false, false);
            if (a.type != 0x36) free_if_done(c, a, 0);
            break;
        case 0x09: case 0x0E: case 0x17: case 0x25: case 0x24:
            kill_parts(c, a, ai, 0, false, false);
            free_if_done(c, a, 0);
            break;
        case 0x14: case 0x15: case 0x28: case 0x2D:
            kill_parts(c, a, ai, 0, true, true);
            free_if_done(c, a, 0);
            break;
        case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34:
            kill_parts(c, a, ai, 0, true, false);
            free_if_done(c, a, a.type == 0x27 ? 2 : (a.type == 0x29 || a.type == 0x31 || a.type == 0x34) ? 1 : 0);
            break;
        case 0x1E: case 0x32:
            kill_parts(c, a, ai, 0, false, false);
            if (a.f_08 == a.count) {
                if (a.slots[0] == -1) free_enemy_group(c, a);
                else if (a.type == 0x1E) { if (a.index_guess != (*c.groups)[a.slots[0]].slots[0]) free_enemy_group(c, a); }
                else free_unless_held(c, a, 2);
            }
            break;
        case 0x1F:   // no explosion
            if (a.count < 1) break;
            if (a.f_cc[0] != 0) {
                a.f_cc[0] = 0;
                a.f_08 = std::min(a.f_08 + 1, a.count);
            }
            free_if_done(c, a, 0);
            break;
        case 0x22: case 0x35:
            kill_parts(c, a, ai, 0, false, false);
            if (a.f_08 == a.count) {
                int32_t p = a.slots[0];
                if (p != -1 && (a.type != 0x22 || a.index_guess == (*c.groups)[p].slots[1])) {
                    if (a.type == 0x35) free_unless_held(c, a, 2);
                } else {
                    free_enemy_group(c, a);
                }
            }
            break;
        case 0x26: case 0x2E:
            kill_parts(c, a, ai, 0, false, false);
            free_if_done(c, a, 1);
            break;
        case 0x2F:
            kill_parts(c, a, ai, 0, false, false);
            free_if_done(c, a, 2);
            break;
        case 0x2A: case 0x2B: case 0x2C: {   // the explosions sit half a radius out along each part's angle
            int n = a.type - 0x2A + 2;   // the parent's slot: 2, 3, 4
            for (int32_t k = 0; k < a.count; k++) {
                if (size_t(k + 4) >= a.params.size()) break;   // (the original reads on past params)
                int32_t r = a.params[k], ang = a.params[k + 4];
                add_explosion(c, add(a.x[k], mul(core::icos(ang), r) / 2), add(a.y[k], mul(core::isin(ang), r) / 2));
                a.f_cc[k] = 0;
                a.f_08 = std::min(a.f_08 + 1, a.count);
                if (a.f_08 == a.count) {
                    int32_t p = a.slots[0];
                    if (p == -1 || a.index_guess != (*c.groups)[p].slots[n]) free_enemy_group(c, a);   // (ends the loop)
                }
            }
            break;
        }
        default: break;
        }
    }
}

}  // namespace

// 0x821B9030: the music fades over "ms" (in 1/1000 s); the original traps when the frame rate * 30
// is 0 or above 1000
void bgm_fade_ms(EnemyContext& c, int32_t ms) {
    int32_t r = mul(c.world->frame_rate(), 30);
    if (r == 0) return;
    int32_t q = 1000 / r;
    if (q == 0) return;
    c.world->bgm_fade_guess(ms / q);
}

// 0x821A7E70
void add_pending(EnemyContext& c, const uint16_t* cmd) {
    PlayerGuess& p = *c.player;
    for (int i = 0; i < 10; i++)
        if (!p.pending[i]) {
            p.pending[i] = cmd + 3;
            p.pending_life[i] = core::div(mul(mul(arg(cmd, 2), c.world->frame_rate()), 30), 30);
            p.pending_period[i] = core::div(mul(mul(c.world->frame_rate(), arg(cmd, 3)), 30), 30);
            p.pending_wait[i] = core::div(mul(mul(c.world->frame_rate(), arg(cmd, 3)), 30), 30);
            return;
        }
}

namespace {

bool clear_71(int32_t t) { return (t >= 0 && t < 0x2F && t != 0x0B) || t == 0x3C || t == 0x50; }
bool clear_72(int32_t t) { return (t > 0x31 && t < 0x39) || t == 0x0B; }
bool clear_73(int32_t t) { return t > 0x45 && t < 0x4C; }
bool clear_74(int32_t t) { return (t >= 0 && t < 0x2F) || (t > 0x31 && t < 0x39) || t == 0x3C || (t > 0x45 && t < 0x4C) || t == 0x50; }

}  // namespace

void run_enemy_command(EnemyContext& c, const uint16_t* cmd) {
    using Fn = void (*)(EnemyContext&, const uint16_t*);
    static const struct { uint16_t code; Fn fn; } kCommands[] = {
        {0x02, enemy_02}, {0x05, enemy_05}, {0x06, enemy_06}, {0x07, enemy_07}, {0x08, enemy_08}, {0x0A, enemy_0a},
        {0x0B, enemy_0b}, {0x0C, enemy_0c}, {0x0D, enemy_0d}, {0x0E, enemy_0e}, {0x0F, enemy_0f}, {0x10, enemy_10},
        {0x11, enemy_11}, {0x12, enemy_12}, {0x13, enemy_13}, {0x14, enemy_14}, {0x16, enemy_16}, {0x18, enemy_18},
        {0x19, enemy_19}, {0x1A, enemy_1a}, {0x1B, enemy_1b}, {0x1C, enemy_1c}, {0x1D, enemy_1d}, {0x1E, enemy_1e},
        {0x1F, enemy_1f}, {0x20, enemy_20}, {0x21, enemy_21}, {0x22, enemy_22}, {0x23, enemy_23}, {0x24, enemy_24},
        {0x25, enemy_25}, {0x26, enemy_26}, {0x27, enemy_27}, {0x28, enemy_28}, {0x29, enemy_29}, {0x2A, enemy_2a},
        {0x2B, enemy_2b}, {0x2C, enemy_2c}, {0x32, enemy_32}, {0x33, enemy_33}, {0x34, enemy_34}, {0x35, enemy_35},
        {0x36, enemy_36}, {0x37, enemy_37}, {0x38, enemy_38}, {0x46, enemy_46}, {0x47, enemy_47}, {0x48, enemy_48},
        {0x49, enemy_49}, {0x4A, enemy_4a}, {0x4B, enemy_4b}, {0x5A, enemy_5a}, {0x5B, enemy_5b},
    };
    uint16_t code = cmd[1];
    for (auto& e : kCommands)
        if (e.code == code) return e.fn(c, cmd);
    PlayerGuess& p = *c.player;
    switch (code) {
    case 0x71: clear_main(c, clear_71); break;
    case 0x72: clear_main(c, clear_72); break;
    case 0x73: clear_main(c, clear_73); clear_boxes(c); break;
    case 0x74: clear_main(c, clear_74); clear_boxes(c); break;
    case 0x75: clear_attached(c); break;
    case 0x76:
        p.f_1d4 = 1;
        play_se(*c.world, 0x80);
        bgm_fade_ms(c, 1000);
        break;
    case 0x77: p.f_1d4 = 0; break;
    case 0x78: bgm_fade_ms(c, 3000); break;
    case 0x81: add_pending(c, cmd); break;
    case 0x82: p.f_1cc = 1; p.f_1d0 = 0; break;
    case 0x83: p.f_1cc = 0; p.f_1d0 = 0; break;
    default: break;
    }
}

void run_pending(EnemyContext& c) {
    PlayerGuess& p = *c.player;
    for (int i = 0; i < 10; i++) {
        if (!p.pending[i]) continue;
        p.pending_life[i] = int32_t(uint32_t(p.pending_life[i]) - 1);
        if (p.pending_life[i] == 0) {
            p.pending[i] = nullptr;
            p.pending_life[i] = p.pending_period[i] = p.pending_wait[i] = 0;
            continue;
        }
        p.pending_wait[i] = int32_t(uint32_t(p.pending_wait[i]) - 1);
        if (p.pending_wait[i] == 0) {
            p.pending_wait[i] = p.pending_period[i];
            run_enemy_command(c, p.pending[i]);   // (the words after the 0x81 command's own: time, code, ...)
        }
    }
}

}  // namespace game

namespace game {
int32_t* ExplosionsGuess::word(uint32_t off) {
    if (off & 3) return nullptr;
    struct Run { uint32_t lo, n; int32_t* a; int32_t* b; };   // n words from lo; with b, pairs (a, b) 8 apart
    const Run runs[] = {
        {0x0, 10, big_kind.data(), nullptr}, {0x28, 20, big_x.data(), big_y.data()}, {0x78, 10, big_timer.data(), nullptr},
        {0xA0, uint32_t(shards_raw.size()), shards_raw.data(), nullptr}, {0x3AC, uint32_t(rays_raw.size()), rays_raw.data(), nullptr},
        {0x7E4, 15, burst_kind.data(), nullptr}, {0x820, 240, piece_x.data(), piece_y.data()},
        {0xBE0, 120, piece_state.data(), nullptr}, {0xDC0, 15, burst_timer.data(), nullptr}, {0xDFC, 15, burst_count.data(), nullptr},
        {0xE38, uint32_t(trail_raw.size()), trail_raw.data(), nullptr}, {0x148C, uint32_t(row_raw.size()), row_raw.data(), nullptr},
        {0x1770, 5, ring_kind.data(), nullptr}, {0x1784, 80, ring_x.data(), ring_y.data()}, {0x18C4, 40, ring_state.data(), nullptr},
        {0x1964, 5, ring_timer.data(), nullptr}, {0x1978, uint32_t(star_raw.size()), star_raw.data(), nullptr},
        {0x1AA0, uint32_t(slots17_raw.size()), slots17_raw.data(), nullptr}, {0x1CC8, uint32_t(cloud_raw.size()), cloud_raw.data(), nullptr},
        {0x1EF8, uint32_t(wide_raw.size()), wide_raw.data(), nullptr}, {0x2428, uint32_t(diamond_raw.size()), diamond_raw.data(), nullptr},
        {0x24A0, 60, x.data(), y.data()}, {0x2590, 30, timer.data(), nullptr},
        {0x2608, 1, &clear_on, nullptr}, {0x260C, 1, &clear_y, nullptr}, {0x2610, 1, &clear_f2610, nullptr},
        {0x2614, 100, spark10b_x.data(), spark10b_y.data()}, {0x27A4, 50, spark10b_state.data(), nullptr},
        {0x286C, 5, spark10b_owner.data(), nullptr}, {0x2880, 1, &next_10b, nullptr},
        {0x2884, 80, spark8_x.data(), spark8_y.data()}, {0x29C4, 40, spark8_state.data(), nullptr},
        {0x2A64, 5, spark8_owner.data(), nullptr}, {0x2A78, 1, &next_8, nullptr},
        {0x2A7C, 160, spark16_x.data(), spark16_y.data()}, {0x2CFC, 80, spark16_state.data(), nullptr},
        {0x2E3C, 5, spark16_owner.data(), nullptr}, {0x2E50, 1, &next_16, nullptr},
        {0x2E54, 160, spark16b_x.data(), spark16b_y.data()}, {0x30D4, 80, spark16b_state.data(), nullptr},
        {0x3214, 5, spark16b_owner.data(), nullptr}, {0x3228, 1, &next_16b, nullptr},
        {0x322C, 100, spark10c_x.data(), spark10c_y.data()}, {0x33BC, 50, spark10c_state.data(), nullptr},
        {0x3484, 5, spark10c_owner.data(), nullptr}, {0x3498, 1, &next_10c, nullptr},
        {0x349C, 100, spark10_x.data(), spark10_y.data()}, {0x362C, 50, spark10_state.data(), nullptr},
        {0x36F4, 5, spark10_owner.data(), nullptr}, {0x3708, 1, &next_10, nullptr},
        {0x370C, uint32_t(end_raw.size()), end_raw.data(), nullptr}, {0x3968, 1, &end_3968, nullptr},
        {0x3980, uint32_t(end_sparks.size()), end_sparks.data(), nullptr},
        {0x3C00, 10, chain_timer.data(), nullptr}, {0x3C28, 1, &end_3c28, nullptr},
    };
    for (const Run& r : runs) {
        if (off < r.lo || off >= r.lo + 4 * r.n) continue;
        uint32_t i = (off - r.lo) / 4;
        if (!r.b) return r.a + i;
        return (i & 1) ? r.b + i / 2 : r.a + i / 2;
    }
    return nullptr;
}
}  // namespace game

namespace game {
int32_t* LockOnsGuess::word(uint32_t off) {
    if (off >= kSize) return nullptr;
    struct Run { uint32_t lo, n; int32_t* a; };
    const Run runs[] = {
        {0x00, 10, shot.data()}, {0x28, 20, shot_xy.data()}, {0x78, 20, shot_prev.data()}, {0xC8, 10, shot_speed.data()},
        {0xF0, 1, &shots_spent_f0}, {0xF4, 1, &twin_f4}, {0xF8, 1, &cooldown_f8}, {0x150, 1, &f_150}, {0x1F8, 1, &f_1f8},
        {0x4FC, 8, kind.data()}, {0x53C, 8, group.data()}, {0x55C, 8, enemy.data()}, {0x5DC, 8, f_5dc.data()},
        {0x5FC, 8, ship3_5fc.data()}, {0x61C, 8, ship3_61c.data()}, {0x644, 1, &f_644}, {0x648, 2, ship4_state.data()},
        {0x68C, 1, &f_68c}, {0x7EC, 40, ship4_group.data()}, {0x88C, 40, ship4_enemy.data()}, {0xABC, 3, f_abc.data()},
        {0xAC8, 6, ship9_shot.data()}, {0xAF0, 1, &f_af0}, {0x10A4, 1, &f_10a4}, {0x11BC, 1, &fired_11bc},
    };
    for (const Run& r : runs)
        if (off >= r.lo && off < r.lo + 4 * r.n) return r.a + (off - r.lo) / 4;
    return &rest[off / 4];
}

void LockOnsGuess::set_byte(uint32_t off, uint8_t v) {
    int32_t* w = word(off & ~3u);
    if (!w) return;
    uint32_t sh = 8 * (3 - (off & 3));
    *w = int32_t((uint32_t(*w) & ~(0xFFu << sh)) | (uint32_t(v) << sh));
}
}  // namespace game
