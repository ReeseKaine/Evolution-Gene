// CREDITS (HELP & OPTIONS' last item), scene 0x2D: setup 0x8217AE98, update 0x8217AFA8, draw 0x8217AF08,
// the ending's staff roll (scene 6: setup 0x8217B078, update 0x8217C278, draw 0x8217C1C8) with its
// states: 0 the roll (0x8217B1A8; the bars 0x8217C058), 1 the music fading (60 frames), 3 the copyright
// page (0x8217BEF0, its fade 0x8217BE30), 4 done. Decompiled from the Xbox program. (State 2, the
// ending's own last page 0x8217C100 / 0x8217C220, is skipped here, as the original does for CREDITS.)
// game +0x1DBC the roll's y (8.8), +0x1DC0 the page's step, +0x1DC4 the fade, +0x1DCC a count, +0x1DD8
// the music's fade count.
#include "game/menus.h"
#include "game/menu_draw.h"
#include <cstdio>
#include <cstring>
#include <string>

namespace game {

namespace {
// 0x82025804..: the logo's box, then the copyright lines {x, y, font, align}, and the lines' boxes
constexpr int32_t kTitle[24] = {16, 1032, 686, 1127, 658, 615, 0, 1, 658, 647, 0, 1, -10, -10, 624, 656,
                                4, 255, 255, 16777215, 8355711, 379, 0, -160};
int32_t tw(int32_t i) { return i >= 0 && i < 24 ? kTitle[i] : 0; }
const char* txt_or(const char* s) { return s ? s : ""; }
constexpr int32_t kCharW = 18;   // 0x82025780
constexpr int32_t kLine = 26;    // 0x82025784
constexpr int32_t kLang = 1;     // (0x82569094: the language's number; English)
// by the language (0x82023B2C..): how far the walker goes; the flag's two spots; the flag's frame
const int32_t kWalkTo[6] = {782, 782, 860, 795, 808, 808};
const int32_t kFlagAX[6] = {484, 484, 407, 471, 458, 458}, kFlagAY[6] = {243, 243, 242, 242, 242, 242};
const int32_t kFlagBX[6] = {484, 484, 407, 471, 458, 458}, kFlagBY[6] = {242, 242, 242, 242, 242, 242};
const int32_t kFlagU[6] = {154, 154, 334, 334, 46, 10}, kFlagV[6] = {190, 190, 154, 154, 154, 118};
// 0x8217B3D8: the 20 x 20 flag of texture 3 at (x, y), mirrored when flip
void flag_sprite(DrawList& d, int32_t x, int32_t y, bool flip) {
    int32_t u = kFlagU[kLang], v = kFlagV[kLang];
    int32_t u0 = flip ? u + 0x14 : u, v0 = flip ? v + 0x14 : v, u1 = flip ? u : u + 0x14, v1 = flip ? v : v + 0x14;
    d.push(builder::kSprite, {3, u0, v0, u1, v1, x, y, 0, 0x14, 0x14, 0, 0, 2, 2, 0});
}
}  // namespace

void Menus::setup_roll() {   // 0x8217B078
    roll_state_ = 0;
    g.set32(0x1DBC, 0x2EE00), g.set32(0x1DC0, 0), g.set32(0x1DC4, 0xFF), g.set32(0x1DC8, 0), g.set32(0x1DCC, 0);
    g.set32(0x1DD8, 0x3C), g.set32(0x1DDC, 0);
    if (g.u8(0x1E2C) == 0) {
        host_.stop_sounds();
        host_.sound(0x17);   // the ending's music
    }
    roll_credits_ = false;
}

void Menus::setup_credits() {   // 0x8217AE98
    credits_music_ = g.u8(0x1E2C) == 0 ? host_.music_current() : -1;
    setup_roll();
    roll_credits_ = true;   // 0x8217B048(0)
    roll_state_ = 0;
}

void Menus::update_ending(const MenuPad& pad) {   // 0x8217C278 for the ending
    update_roll(pad);
}

void Menus::credits_exit() {   // 0x8217AF10
    g.set32(8, g.i32(0x1C));
    if (g.u8(0x1E2C) == 0) {
        host_.stop_sounds();
        host_.set_volumes(f32(0x990), f32(0x994));   // (the fade's volume back)
        if (credits_music_ != -1) host_.sound(credits_music_);
    }
    wipe_.start(0x1B, help_count());
    change(0x29);
}

void Menus::update_credits(const MenuPad& pad) {   // 0x8217AFA8
    if (pad.pressed & 0x20) {
        host_.sound(0xB1);
        credits_exit();
        return;
    }
    if (roll_state_ == 2) {   // 0x8217B048(3): straight to the copyright
        g.set32(0x1DC0, 0xD);
        roll_state_ = 3;
    } else if (roll_state_ == 4) {
        credits_exit();
        return;
    }
    update_roll(pad);
}

void Menus::update_roll(const MenuPad& pad) {   // 0x8217C278
    if (roll_state_ == 0) {
        if (g.i32(0x1DBC) > -0x507800) {
            int32_t step = (pad.held & 2) ? 0xA00 : 0x300;
            if (!roll_credits_ && (pad.pressed & 0x10) && frames > 400) {
                g.set32(0x1DBC, int32_t(0xFFFFAF88u));
                roll_fade_ = 0;
                roll_state_ = 1;
            }
            g.set32(0x1DBC, g.i32(0x1DBC) - step);
            return;
        }
        if (g.i32(0x1DC0) != 0) return;
        roll_state_ = 1;
        roll_fade_ = 0;
    } else if (roll_state_ == 1) {
        if (g.i32(0x1DC0) == 0) {
            int32_t n = g.i32(0x1DD8) - 1;
            g.set32(0x1DD8, n);
            if (n < 1) {
                if (g.u8(0x1E2C) == 0) host_.stop_sounds();
                bool page = (host_.true_ending() || g.u8(0x1E2D) == 1) && !roll_credits_;
                g.set32(0x1DC0, page ? g.i32(0x1DC0) + 1 : 0xD);   // (the last page: after the last invaders, or a challenge)
                return;
            }
            if (g.u8(0x1E2C) != 0) return;
            if (++roll_fade_ < 5) return;
            host_.set_volumes(float(n) * (1.0f / 60.0f) * f32(0x990), f32(0x994));   // 0x820E3CC0
            roll_fade_ = 0;
            return;
        }
        roll_state_ = 2;
    } else if (roll_state_ == 2) {
        if (g.i32(0x1DC0) < 0xD) { ending_page_step(); return; }   // 0x8217C220
        roll_state_ = 3;
    } else if (roll_state_ == 3) {
        if (g.i32(0x1DC0) != 0x10 || g.i32(0x1DCC) != 0) {   // 0x8217BE30
            int32_t s = g.i32(0x1DC0);
            if (s == 0xD) {
                int32_t a = g.i32(0x1DC4) - 10;
                if (a < 0) a = 0;
                g.set32(0x1DC4, a);
                if (a == 0) g.set32(0x1DC0, 0xE), g.set32(0x1DCC, 0x3C);
            } else if (s == 0xE) {
                g.set32(0x1DCC, g.i32(0x1DCC) - 1);
                if (g.i32(0x1DCC) == 0) g.set32(0x1DC0, 0xF);
            } else if (s == 0xF) {
                int32_t a = g.i32(0x1DC4) + 10;
                if (a > 0xFF) a = 0xFF;
                g.set32(0x1DC4, a);
                if (a == 0xFF) g.set32(0x1DC0, 0x10), g.set32(0x1DCC, 0xF);
            } else if (s == 0x10) {
                g.set32(0x1DCC, g.i32(0x1DCC) - 1);
            }
            return;
        }
        roll_state_ = 4;
    } else if (roll_state_ == 4) {   // 0x8217B128 (the ending; CREDITS leaves before)
        host_.stop_sounds();
        if (g.u8(0x1E2D) == 1) { change(10); return; }
        host_.set_volumes(f32(0x990), f32(0x994));
        host_.sound(0x84);
        change(7);
    }
}

// 0x8217C220: the ending's last page, by the difficulty (a challenge: as EASY's)
void Menus::ending_page_step() {
    int32_t s = g.i32(0x1DC0), c = g.i32(0x1DCC), a = g.i32(0x1DC4);
    int32_t dif = g.i32(0x98C);
    auto fade_out = [&](int32_t next) {   // 1: the black lifts
        a -= 5;
        if (a < 0) a = 0;
        g.set32(0x1DC4, a);
        if (a != 0) return;
        if (next == 0xB) g.set32(0x1DC0, 0xB), g.set32(0x1DCC, 0x5A);
        else walk_x_ = 0, g.set32(0x1DC0, 2);
    };
    auto tail = [&]() -> bool {   // 0xB the wait, 0xC the black back
        if (s == 0xB) {
            g.set32(0x1DCC, --c);
            if (c == 0) g.set32(0x1DC0, 0xC), g.set32(0x1DCC, 0);
            return true;
        }
        if (s == 0xC) {
            a += 5;
            if (a > 0xFF) a = 0xFF;
            g.set32(0x1DC4, a);
            if (a == 0xFF) g.set32(0x1DC0, 0xD);
            return true;
        }
        return false;
    };
    if (g.u8(0x1E2D) == 1 || dif == 0 || dif == 1) {
        if (s == 1) fade_out(0xB);
        else tail();
        return;
    }
    if (dif == 3 || dif == 4) {   // one walk across
        if (s == 1) fade_out(2);
        else if (s == 2) {
            g.set32(0x1DC8, g.i32(0x1DC8) + 1);
            walk_x_ += 4;
            if (walk_x_ >= 0x550) g.set32(0x1DC0, 0xB), g.set32(0x1DCC, 0x5A);
        } else tail();
        return;
    }
    if (dif != 2) return;
    // VERY HARD... (2): there and back twice, the flag shown in between
    const int32_t target = kWalkTo[kLang];
    auto steps = g.i32(0x1DC8);
    switch (s) {
    case 1: fade_out(2); break;
    case 2: case 7:
        g.set32(0x1DC8, steps + 1);
        walk_x_ += 2;
        if (walk_x_ >= target) g.set32(0x1DC0, s == 2 ? 3 : 8), g.set32(0x1DCC, 0xF);
        break;
    case 3: case 8:
        g.set32(0x1DCC, --c);
        if (c == 0) g.set32(0x1DC0, s == 3 ? 4 : 9), g.set32(0x1DCC, 0xF), g.set32(0x1DDC, g.i32(0x1DDC) + 1);
        break;
    case 4:
        g.set32(0x1DCC, --c);
        if (c == 0) g.set32(0x1DC0, 5), g.set32(0x1DCC, 0xF);
        break;
    case 5: case 9:
        g.set32(0x1DCC, --c);
        if (c == 0) g.set32(0x1DC0, s == 5 ? 6 : 10), g.set32(0x1DCC, 0);
        break;
    case 6: case 10:
        g.set32(0x1DC8, steps - 1);
        walk_x_ -= 2;
        if (walk_x_ < 1) {
            if (s == 6) g.set32(0x1DC0, 7);
            else g.set32(0x1DC0, 0xB), g.set32(0x1DCC, 0x5A);
        }
        break;
    default: tail(); break;
    }
}

// 0x82216600: s with the characters before start and after end blanked
static void text_window(DrawList& d, const char* s, int32_t x, int32_t y, int32_t font, int32_t start, int32_t end) {
    std::string t = s ? s : "";
    for (int32_t i = 0; i < int32_t(t.size()); i++)
        if (i < start || end < i) t[size_t(i)] = ' ';
    draw_text(d, t.c_str(), x, y, font, 1, 0, -1, 100);
}

void Menus::draw_credits(DrawList& d) {   // 0x8217AF08 -> 0x8217C1C8
    if (roll_state_ == 0) {
        int32_t y0 = g.i32(0x1DBC);
        if (y0 > -0x507800) {   // 0x8217B1A8
            int32_t y = y0 >> 8;
            if (y > -0x33 && y < 0x303) d.sprite(2, {12, tw(0), tw(1), tw(2), tw(3), 0x280, y + 6}, {0, 0, 0, 0, 0, 2}, 0);
            int32_t ly = y + 0x104;
            for (int32_t k = 1; k < 0x90 && ly <= 0x2DA; k++) {
                char name[32];
                std::snprintf(name, sizeof name, "STR_ENDING_STAFF%d", k);
                int32_t n = tx_.count(name);
                for (int32_t i = 0; i < n && ly <= 0x2DA; i++) {
                    const char* s = tx_.get(name, i);
                    int32_t len = s ? int32_t(std::strlen(s)) : 0, start = 0, end = len;
                    if (ly >= 360) end = (720 - ly) >> 1;   // (typed in from the bottom, out at the top)
                    else if (ly < 90) start = 90 - ly;
                    if (i == 0) {
                        if (ly > -11) text_window(d, s, 0x280, ly - 2, 0, start, end);
                        ly += n == 1 ? 0x28 : 0x1E;
                    } else {
                        if (ly > -11) text_window(d, s, 0x280, ly - 3, 1, start, end);
                        ly += i == n - 1 ? 0x5A : 0x28;
                    }
                }
            }
        }
        // 0x8217C058: the black bars at the bottom and the top
        d.push(builder::kB41C0, {0, 0x1A4, 0x500, 0x2D0, 0x32, 0, 0xFF, 4, 1, 0});
        d.push(builder::kB41C0, {0, 0, 0x500, 0x1E, 0x32, 0xFF, 0xFF, 4, 1, 0});
        d.push(builder::kB41C0, {0, 0x1E, 0x500, 0x5A, 0x32, 0xFF, 0, 4, 1, 0});
    } else if (roll_state_ == 2) {   // 0x8217C100
        int32_t s = g.i32(0x1DC0);
        if (s > 0 && s < 0xD) {
            draw_ending_page(d);
            if (s == 1 || s == 0xC) {
                int32_t a = g.i32(0x1DC4);
                a = a > 0xFF ? 0xFF : a < 0 ? 0 : a;
                d.push(builder::kB41C0, {0, 0, 0x500, 0x2D0, 0, a, a, 4, 1, 0});
            }
        }
    } else if (roll_state_ == 3 && g.i32(0x1DC0) > 0xC) {   // 0x8217BEF0: the copyright, faded in and out
        int32_t n = tx_.count("STR_COPYRIGHT");
        for (int32_t i = 0; i < n; i++) {
            const char* s = tx_.get("STR_COPYRIGHT", i);
            int32_t w = kCharW * int32_t(s ? std::strlen(s) : 0);
            int32_t x = tw(12 + i) - w / 2 + tw(4 + 4 * i);
            d.push(builder::kSprite, {12, 180, 36, 216, 72, x, tw(14 + i), 0, 36, 36, 0, 0, 2, 2, 0});
            draw_text(d, s ? s : "", tw(4 + 4 * i), tw(5 + 4 * i), tw(6 + 4 * i), tw(7 + 4 * i), 0, -1, 100);
        }
        int32_t s = g.i32(0x1DC0);
        if (s == 0xD || s == 0xF || s == 0x10) {   // 0x82184E70
            int32_t a = g.i32(0x1DC4);
            a = a > 0xFF ? 0xFF : a < 0 ? 0 : a;
            d.push(builder::kB41C0, {0, 0, 0x500, 0x2D0, 0, a, a, 4, 1, 0});
        }
    }
}

}  // namespace game

namespace game {

void Menus::draw_ending_page(DrawList& d) {   // 0x8217B478 / B5C0 / B650 / B950 / BC00 / BD18
    int32_t dif = g.i32(0x98C), s = g.i32(0x1DC0);
    auto lines = [&](const char* name) {
        int32_t n = tx_.count(name);
        for (int32_t i = 0; i < n; i++) draw_text(d, txt_or(tx_.get(name, i)), 0x280, kLine * i + 0xE6, 1, 1, 0, -1, 100);
    };
    int32_t f = frames & 1;
    if (g.u8(0x1E2D) == 1) {
        lines("STR_ENDING_MSG7");
    } else if (dif == 0) {   // (the original draws the first line, once per line, at 0x166)
        int32_t n = tx_.count("STR_ENDING_MSG1");
        for (int32_t i = 0; i < n; i++) draw_text(d, txt_or(tx_.get("STR_ENDING_MSG1", 0)), 0x280, 0x166, 0, 1, 0, -1, 100);
    } else if (dif == 1) {
        lines("STR_ENDING_MSG2");
    } else if (dif == 2) {
        lines("STR_ENDING_MSG3");
        int32_t k = g.i32(0x1DDC);
        if (k == 0) flag_sprite(d, kFlagBX[kLang], kFlagBY[kLang], true);
        else if (k == 2) flag_sprite(d, kFlagAX[kLang], kFlagAY[kLang], false);
        if (s < 0xC) {
            int32_t b = (g.i32(0x1DC8) >> 1) & 1, v = f * 0x30 + 0x2C8;
            d.push(builder::kSprite, {12, (b + 4) * 0x30, v, (b + 5) * 0x30, v + 0x30, 0x50C - walk_x_, 0xD7, 0, 0x30, 0x30, 0, 0, 2, 2, 0});
            if (s >= 4 && s <= 6) flag_sprite(d, 0x4F3 - walk_x_, 0xD7, true);
            else if (s == 7 || s == 8) flag_sprite(d, 0x4F3 - walk_x_, 0xD7, false);
        }
    } else if (dif == 3) {
        lines("STR_ENDING_MSG5");
        if (s < 0xC) {
            int32_t v = f * 0x30 + 0x2C8;
            d.push(builder::kSprite, {12, 0x120, v, 0x180, v + 0x30, 0x528 - walk_x_, 0xD7, 0, 0x60, 0x30, 0, 0, 2, 2, 0});
        }
    } else if (dif == 4) {
        lines("STR_ENDING_MSG6");
        if (s < 0xC) {
            int32_t v = f * 0x30 + 0x400;
            d.push(builder::kSprite, {12, 0x34A, v, 0x386, v + 0x1C, 0x528 - walk_x_, 0xD2, 0, 0x3C, 0x1C, 0, 0, 2, 2, 0});
        }
    }
}

}  // namespace game
