// The arms select, scenes 0x17 / 0x18 (setup 0x8218DBD8, update 0x8218D580, draw 0x8218D748): the ships
// opened so far in two columns of five, and a demo of the chosen one firing at the right (its own
// player, shots and the 1978 invaders object, of which only invader 22 stands: the target the
// homing weapons aim at; it isn't drawn). Callbacks: select 0x8218DFA0 (0x8218D970: the ship),
// confirm 0x8218DB60, done 0x8218DA78 (into the stage with it), cancel 0x8218DAD8 (back to the list).
#include "game/menus.h"
#include "game/menu_draw.h"
#include "game/menu_font.h"
#include "game/enemies.h"
#include "game/classic.h"
#include <algorithm>
#include <cstdio>

namespace game {

namespace {
constexpr uint32_t kArmsItems = 0x825445B8;
constexpr uint32_t kArmsSelect = 0x8218DFA0, kArmsConfirm = 0x8218DB60, kArmsDone = 0x8218DA78, kArmsCancel = 0x8218DAD8;
// 0x820265C8: ship 7's four pods round the ship (x, y in pixels)
constexpr int32_t kPods[4][2] = {{20, 2}, {40, 2}, {-20, 2}, {-40, 2}};

int32_t& tilt(PlayerGuess& p) { return p.f_4c8[(0x50C - 0x4C8) / 4]; }
}  // namespace

bool Menus::arms_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kArmsSelect: arms_select(b); r = 0; return true;
    case kArmsConfirm: host_.sound(0x85); r = 1; return true;   // (the trial's refusal: none)
    case kArmsDone: {   // 0x8218DA78
        if (EnemyContext* c = host_.demo()) c->player->toggle_224 = 0;
        host_.set_ship(arms_ship_ % 10);
        host_.play_stage(arms_stage_);
        r = 1;
        return true;
    }
    case kArmsCancel:   // 0x8218DAD8: back to the list it came from
        host_.sound(0xB1);
        change(list_scene());
        r = 1;
        return true;
    default: return false;
    }
}

// 0x8218D970 (the ship) and 0x8218DFA0 (its help line, where the target and the ship stand)
void Menus::arms_select(int32_t i) {
    EnemyContext* cp = host_.demo();
    ClassicGuess* kp = host_.demo_classic();
    char name[32];
    snprintf(name, sizeof name, "PLAYER_INFO%d", i + 1);
    if (!cp || !kp) {
        arms_ship_ = i % 10;
        host_.sound(0x87);
        set_help(name);
        return;
    }
    EnemyContext& c = *cp;
    ClassicGuess& k = *kp;
    PlayerGuess& p = *c.player;
    int32_t gi = k.w[ClassicGuess::kGroup];
    if (i == 3) release_lock(c, 1, gi, 0x16);
    arms_ship_ = i % 10;
    host_.sound(0x87);
    arms_swing_ = false;
    ship_start(c, arms_ship_, 0, false);
    p.f_22c = 1;
    p.f_28 = (i == 1 || i == 3 || i == 6 || i == 9) ? 0 : i == 7 ? 3 : i == 8 ? 2 : 6;
    weapons_reset(c);   // (0x8256F5A0 = 1 before it: the original's)
    set_help(name);
    EnemyGroup& g = (*c.groups)[size_t(gi)];
    auto target = [&](int32_t x, int32_t y) { g.x[22] = x, g.y[22] = y; };
    target(0x14C00, 0x6E00);
    p.pos_x_guess = 0x14C00, p.pos_y_guess = 0xB400;
    if (i == 0) target(0x14C00, 0xA000);
    else if (i == 1) target(0x16A00, 0x6E00);
    else if (i == 5 || i == 9) target(0x14C00, 0xE600);
    else if (i == 6) p.pos_x_guess = 0x14B00, p.pos_y_guess = 0x7800;
    else if (i == 8) arms_swing_ = true;
}

void Menus::setup_arms(int32_t from) {   // 0x8218DBD8
    arms_from_ = from;
    arms_swing_ = arms_swing_back_ = false;
    arms_ship_ = 0;
    uint8_t on[10];
    on[0] = 1;
    for (uint32_t s = 1; s < 10; s++) on[s] = g.u8(0x1B64 + s);   // the ships opened (+0x1B65..)
    for (uint32_t s = 0; s < 10; s++) g.set8(0x1DA0 + s, on[s]);
    if (EnemyContext* cp = host_.demo()) {
        EnemyContext& c = *cp;
        PlayerGuess& p = *c.player;
        ship_start(c, 0, 0, false);
        p.f_22c = 1;
        p.f_28 = 6;
        p.toggle_224 = 1;   // (it fires by itself)
        weapons_reset(c);
        p.pos_x_guess = 0x14C00, p.pos_y_guess = 0xB400;
        for (auto& gr : *c.attached) free_enemy_group(c, gr);   // 0x82184660
        for (auto& gr : *c.groups) free_enemy_group(c, gr);
        if (ClassicGuess* kp = host_.demo_classic()) {
            ClassicGuess& k = *kp;
            classic_reset(k, c);
            EnemyGroup& gr = (*c.groups)[size_t(k.w[ClassicGuess::kGroup])];
            for (int32_t n = 0; n < 55; n++) {   // all but invader 22 go (0x821D2218)
                if (n == 22) continue;
                size_t j = size_t(n);
                gr.f_08 = gr.f_08 == 0 ? 0 : gr.f_08 - 1;
                gr.state[j] = -1, gr.f_78[j] = 0, gr.hp[j] = 0, gr.f_98[j] = 0, gr.f_ec[j] = 0, gr.f_fc[j] = 0;
                k.w[size_t(ClassicGuess::kState + n)] = 4;
            }
            gr.x[22] = 0x14C00, gr.y[22] = 0xA000;
            k.w[size_t(ClassicGuess::kState + 22)] = 1;
        }
    }
    // the items: x 135 / 511, y 194 + 88 i, 60 x 60 (0x825445B8); only the opened ones are buttons
    items_.assign(10, MenuItem{});
    int32_t last = 0;
    for (int32_t s = 0; s < 10; s++) {
        items_[size_t(s)] = {s < 5 ? 135 : 511, 194 + 88 * (s % 5), 60, 60, kArmsSelect, kArmsConfirm, on[s], 0};
        if (on[s]) last = s;
    }
    // the neighbours (0x8256C8A0 up, 0x8256C878 down, 0x8256C828 right, 0x8256C850 left)
    for (int32_t s = 0; s < 10; s++) {
        int32_t* up = arms_nav_[0], *down = arms_nav_[1], *right = arms_nav_[2], *left = arms_nav_[3];
        up[s] = s == 0 ? std::min(last, 4) : s == 5 ? std::min(last, 9) : s - 1;
        if (last < 4) down[s] = s != last ? s + 1 : 0;
        else if (s == 4) down[s] = 0;
        else down[s] = s != last ? s + 1 : 5;
        int32_t other = s < 5 ? (s + 4 < last ? s + 5 : -1) : s - 5;
        right[s] = other, left[s] = other;
    }
    list_.init(&items_, kArmsItems, last + 1, 0x1D, 0x1D, kArmsDone, kArmsCancel, 0);
    list_.set_nav(arms_nav_[0], arms_nav_[1], arms_nav_[2], arms_nav_[3]);
    set_help("PLAYER_INFO1");
}

void Menus::update_arms(const MenuPad& pad) {   // 0x8218D580
    if (EnemyContext* cp = host_.demo()) {
        EnemyContext& c = *cp;
        PlayerGuess& p = *c.player;
        p.speed_x_20 = 0x100;
        p.f_30 = 1;
        p.mode_04 = arms_ship_;
        int32_t bob = g.i32(0x1DC8);   // ship 5's spread swings between 0x20 and 0x60
        p.angle_1b8 = int32_t(uint32_t(p.angle_1b8) + uint32_t(bob));
        if (p.angle_1b8 == 0x20) bob = 1;
        if (p.angle_1b8 == 0x60) bob = -1;
        g.set32(0x1DC8, bob);
        if (arms_swing_) {   // ship 8 turns from side to side
            int32_t& t = tilt(p);
            if (!arms_swing_back_) {
                t -= 0x14;
                if (t < -0x1FF) arms_swing_back_ = true;
            } else {
                t += 0x14;
                if (t > 0x1FF) arms_swing_back_ = false;
            }
        }
        move_shots(c);
        if (ClassicGuess* kp = host_.demo_classic()) {
            ClassicStage st;
            classic_shots_hit(*kp, c, st);
        }
        LockOnsGuess& w = *c.locks;
        for (uint32_t n = 0; n < 4; n++) {   // ship 7's pods stay round the ship
            *w.word(0x10AC + 28 * n) = int32_t(uint32_t(kPods[n][0]) * 0x100 + uint32_t(p.pos_x_guess));
            *w.word(0x10B0 + 28 * n) = int32_t(uint32_t(kPods[n][1]) * 0x100 + uint32_t(p.pos_y_guess));
        }
        fire_shots(c);
    }
    list_.update(pad, *this);
    help_.update(help_line);
}

void Menus::draw_arms(DrawList& d) {   // 0x8218D748
    int32_t dim = frames & 1;
    if (EnemyContext* cp = host_.demo()) {
        EnemyContext& c = *cp;
        const PlayerGuess& p = *c.player;
        draw_ship(c, d, arms_ship_, p.pos_x_guess >> 8, p.pos_y_guess >> 8, 0, dim, 0);
        draw_shots(c, d, dim);
        draw_ship4_rings(c, d, dim);
    }
    // the demo's window: black round it, a white double frame
    d.rect({0, 0, 0x500, 0x95, 0x2800, 0, 0}, 1, 0);
    d.rect({0, 0x95, 0x339, 0x250, 0x2800, 0, 0}, 1, 0);
    d.rect({0, 0x250, 0x500, 0x2D0, 0x2800, 0, 0}, 1, 0);
    d.rect({0x489, 0x95, 0x500, 0x250, 0x2800, 0, 0}, 1, 0);
    d.push(builder::kBox, {0x339, 0x95, 0x489, 0x24F, 0x2600, 0xFFFFFF, 0, 1});
    d.push(builder::kBox, {0x33A, 0x96, 0x488, 0x24E, 0x2600, 0xFFFFFF, 0, 1});
    menu_title(d, tx_, 0, 0, "STR_ARMS_SELECT", 0);
    for (int32_t s = 0; s < 10; s++) {
        if (g.u8(0x1DA0 + uint32_t(s)) == 0) continue;
        const char* t = tx_.get("STR_MENU_PLAYER_LIST", s);
        if (t) menu_text(d, t, 1, items_[size_t(s)].x + 0x17, items_[size_t(s)].y - 0x12, 0x400, 0, 0);
    }
    list_.draw(d, frames);
    help_.draw(d, help_line);
}

}  // namespace game
