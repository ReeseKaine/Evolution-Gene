// The stage's messages: the boss warning, the stage title, EMERGENCY and the info line (score, stock,
// chain, rank, game over). The text comes from the game's text (TextSource); see text.h for the font.
#include "game/stage.h"
#include "game/stage_draw.h"
#include "game/text.h"
#include "game/enemies.h"
#include "core/intmath.h"
#include <cstdio>
#include <cstring>
#include <string>

namespace game {

using core::add;
using core::mul;

namespace {

const char* str(const TextSource& tx, const char* name, int32_t i) {
    const char* s = tx.get(name, i);
    return s ? s : "";
}
int32_t len(const TextSource& tx, const char* name, int32_t i) { return int32_t(std::strlen(str(tx, name, i))); }
int32_t half(int32_t v) { return core::div(v, 2); }   // srawi 1 + addze

// 0x824799A8 (sprintf) with the game's formats: the text uses only "%d" (and the score "%lld")
std::string format(const char* f, int64_t v) {
    std::string out;
    for (const char* p = f; *p; p++) {
        if (*p != '%') { out += *p; continue; }
        if (p[1] == '%') { out += '%'; p++; continue; }
        if (p[1] == 'd') { out += std::to_string(int32_t(v)); p++; continue; }
        if (p[1] == 'l' && p[2] == 'l' && p[3] == 'd') { out += std::to_string(v); p += 3; continue; }
        out += *p;
    }
    return out;
}


}  // namespace

// The warning: 162/30 s from f_920 = 0: a fade in (32 steps), "WARNING" blinking in two sizes in a cycle of 16,
// a line growing from the middle, the three lines typed in, a fade out from 130.
void Stage::draw_warning(DrawList& d, const TextSource& tx) const {
    const char* kW = "STR_WARNING";
    int32_t l1 = len(tx, kW, 1), lb = len(tx, "STR_BOSS", f_91c), l2 = len(tx, kW, 2);
    int32_t rate = world->frame_rate();
    int32_t t = core::div(mul(f_920, 30), mul(rate, 30));
    if (t >= 162) return;
    if (t <= 32) screen_fade(d, core::div(mul(t, 255), 32), 0x6E00, 0);
    else if (t < 130) screen_fade(d, 255, 0x6E00, 0);
    else screen_fade(d, add(core::div(mul(add(130, -t), 255), 32), 255), 0x6E00, 0);
    if (t >= 130) return;
    const char* w = str(tx, kW, 0);
    switch (core::rem(t, 16)) {
    case 0: draw_text(d, w, 640, 323, 1, 1, 1, 70, 100); break;
    case 1: draw_text(d, w, 640, 323, 1, 1, 0, 70, 100); draw_text(d, w, 640, 310, 3, 1, 1, 46, 100); break;
    case 2: draw_text(d, w, 640, 310, 3, 1, 0, 56, 100); draw_text(d, w, 640, 310, 3, 1, 1, 46, 100); break;
    case 3: case 5: case 7: case 9: draw_text(d, w, 640, 310, 3, 1, 1, 56, 100); break;
    case 4: case 6: case 8: case 10: draw_text(d, w, 640, 310, 3, 1, 0, 56, 100); break;
    case 11: draw_text(d, w, 640, 310, 3, 1, 1, 56, 100); draw_text(d, w, 640, 323, 1, 1, 0, 79, 100); break;
    case 12: draw_text(d, w, 640, 323, 1, 1, 1, 116, 100); break;
    default: break;
    }
    int32_t x0 = 96, x1 = 1183;
    if (t <= 23) x0 = add(640, -mul(t, t)), x1 = add(mul(t, t), 640);
    d.rect({x0, 361, x1, 359, 0, 0xFFFFFF, 0}, 1, 0);
    draw_text_cut(d, str(tx, kW, 1), 640, 381, 0, 1, 0, add(l1, -half(t)), 0);
    draw_text_cut(d, str(tx, "STR_BOSS", f_91c), 640, 417, 1, 1, 0, add(lb, -half(add(t, -mul(l1, 2)))), 0);
    draw_text_cut(d, str(tx, kW, 2), 640, 459, 0, 1, 0, add(l2, -half(add(t, -mul(add(lb, l1), 2)))), 0);
}

// The stage title, typed in from 20 (or 200) frames and typed out again: two lines (the title's two
// halves) or one (a music stage, a challenge stage).
void Stage::draw_title(DrawList& d, const TextSource& tx, bool late) const {
    if (mode_04 != 1 && mode_04 != 2 && mode_04 != 3) return;
    int32_t t = add(tick_08, late ? -200 : -20);
    if (!(tick_08 < title_end)) return;
    auto two = [&](const char* a, const char* b, int32_t i) {
        int32_t la = len(tx, a, i), lb = len(tx, b, i);
        draw_text_cut(d, str(tx, a, i), 640, 317, 1, 1, 0, add(la, -half(t)), half(add(t, -mul(add(add(lb, 45), la), 2))));
        draw_text_cut(d, str(tx, b, i), 640, 360, 1, 1, 0, add(lb, -half(add(t, -mul(la, 2)))),
                      half(add(t, -mul(add(add(mul(la, 2), 45), lb), 2))));
    };
    auto one = [&](const char* a, int32_t il, int32_t is) {
        int32_t l = len(tx, a, il);
        draw_text_cut(d, str(tx, a, is), 640, 317, 1, 1, 0, add(l, -half(t)), half(add(t, -mul(add(l, 45), 2))));
    };
    int32_t n = stage_number;
    if (mode_04 == 3) two("STR_STAGE_TITLE0", "STR_STAGE_TITLE1", 31);
    else if (n < 31) two("STR_STAGE_TITLE0", "STR_STAGE_TITLE1", n);
    else if (n < 76) two("STR_MISSION_TITLE0", "STR_MISSION_TITLE1", add(n, -31));
    else if (n == 9999) one("STR_MUSIC_STAGE", 0, 0);
    else if (n <= 175) one("STR_CHALLENGE_STAGE", 0, add(n, -76));   // (the length of entry 0)
}

// EMERGENCY: the two lines slide in from the sides (2 frames), meet in the middle under a line, and
// slide on after 38 s.
void Stage::draw_emergency(DrawList& d, const TextSource& tx) const {
    const char* kE = "STR_EMERGENCY";
    if (f_924 < 2) {
        draw_text(d, str(tx, kE, 0), -266, 322, 1, 1, 1, 58, 100);
        draw_text(d, str(tx, kE, 1), 752, 389, 0, 1, 1, -1, 100);
        return;
    }
    int32_t rate = world->frame_rate();
    if (f_924 > core::div(mul(rate, 1140), 30)) {
        draw_text(d, str(tx, kE, 0), 906, 322, 1, 1, 1, 58, 100);
        draw_text(d, str(tx, kE, 1), -431, 389, 0, 1, 1, -1, 100);
        return;
    }
    int32_t dx = core::div(f_924, core::div(mul(rate, 60), 30));
    draw_text(d, str(tx, kE, 0), add(dx, 640), 322, 1, 1, 0, 58, 100);
    draw_text(d, str(tx, kE, 1), add(640, -dx), 389, 0, 1, 0, -1, 100);
    d.rect({96, 361, 1183, 359, 100, 0xFFFFFF, 0}, 1, 0);
}

void Stage::draw_info(DrawList& d, const TextSource& tx, const PlayerGuess& pl, int32_t rank, int32_t language) const {
    const char* kI = "STR_GAME_INFO";
    constexpr int32_t kChar = 18;   // 0x82025780
    auto info = [&](int32_t i, int32_t x, int32_t y, int32_t font, int32_t align, int64_t v) {
        draw_text(d, format(str(tx, kI, i), v).c_str(), x, y, font, align, 0, -1, 100);
    };
    info(0, 96, 650, 0, 0, 0);                                                  // STOCK
    info(1, add(mul(kChar, len(tx, kI, 0)), 106), 645, 1, 0, pl.lives_00);
    info(2, 832, 63, 0, 0, 0);                                                  // SCORE
    draw_text(d, format("%lld", score).c_str(), 1183, 58, 1, 2, 0, -1, 100);
    int32_t rate = world->frame_rate();
    int32_t lim = core::div(mul(rate, 900), 30);
    if ((chain_time_2c > lim || (chain_time_2c > 0 && (tick_08 & 1))) && chain_28 > 0) {   // CHAIN
        info(4, 1183, 105, 0, 2, 0);
        info(5, add(1177, -mul(kChar, len(tx, kI, 4))), 87, 3, 2, chain_28);
    }
    if (pl.near_miss_2d0 > 0 && (tick_08 & 1)) {                              // NAGOYA ATTACK
        info(6, 1183, 147, 0, 2, 0);
        info(7, add(1177, -mul(kChar, len(tx, kI, 6))), 129, 3, 2, nagoya_24);
    }
    if (rank != 0) draw_text(d, str(tx, kI, 8), 96, 63, 0, 0, 0, -1, 100);    // RANK
    int32_t rx = add(mul(len(tx, kI, 8), kChar), 106);
    if (rank == -2) draw_text(d, "------", rx, 58, 1, 0, 0, -1, 100);
    else if (rank == -1) draw_text(d, str(tx, "STR_REAL_TIME_RANKING", 2), rx, 58, language != 5 ? 1 : 0, 0, 0, -1, 100);
    else if (rank != 0) info(9, rx, 58, 1, 0, rank);
    if (pl.f_1d8 > 0 && (tick_08 & 1)) {                                        // GAME OVER
        draw_text(d, str(tx, "STR_GAMEOVER", 0), 203, 356, 3, 0, 0, 84, 100);
        draw_text(d, str(tx, "STR_GAMEOVER", 1), 1077, 356, 3, 2, 0, 84, 100);
    }
}

}  // namespace game

// 0x82212240: the whole screen (1280x720) in grey a (clamped to 0..255) at depth z, list 3
void game::screen_fade(DrawList& d, int32_t a, int32_t z, int32_t byte) {
    a = a > 255 ? 255 : a < 0 ? 0 : a;
    d.rect({0, 0, 1280, 720, z, core::mul(a, 0x10101), 3}, 0, byte);
}

// ---- Stage::Draw 0x82218B10 ----
#include "game/stage_draw.h"

namespace game {

void draw_stage(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in) {
    int32_t dim = s.tick_08 & 1;
    s.draw_frame(d);
    s.draw_tiles(d);
    if (s.f_920 >= 0) s.draw_warning(d, tx);
    const PlayerGuess& p = *c.player;
    draw_ship(c, d, s.ship_46c, p.pos_x_guess >> 8, p.pos_y_guess >> 8, p.speed_x_20, dim, 0);
    draw_shots(c, d, dim);
    draw_items(c, d);
    draw_enemies(c, d, dim);
    draw_enemy_shots(c, d, dim);
    draw_stage_end(c, d, dim);
    draw_enemy_fx(c, d, dim);
    draw_ship4_rings(c, d, dim);
    draw_explosions(c, d, dim);
    draw_sparks(c, d, dim);
    s.draw_title(d, tx, in.title_late);
    if (s.f_924 >= 0) s.draw_emergency(d, tx);
    s.draw_info(d, tx, p, in.rank, in.language);
    if (c.player->f_1f0 > 0) d.rect({0, 0, 0x1AB, 0xF0, 0, 0xFFFFFF, 0}, 0, 0);   // 0x821A4710: a white flash
}

}  // namespace game
