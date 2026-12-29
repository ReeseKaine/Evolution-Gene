// COLLECTION (the game menu's 5th mode, the sound test), scene 0x26: setup 0x8218FF20, update 0x8218F7B8,
// draw 0x8218F948; the rows' count 0x8218FD70, their neighbours 0x8218FE68, a row's help 0x8218FC78,
// back 0x8218FCD0. Decompiled from the Xbox program. 21 rows: 20 of music (the ones heard so far:
// game +0x1B51..), the 11th the sound effects (game +0x1B4E, more with +0x1B4F / +0x1B50); left and
// right choose the piece, A plays it.
#include "game/menus.h"
#include "game/menu_draw.h"
#include "game/menu_font.h"
#include "game/text.h"
#include <cstdio>

namespace game {

namespace {
constexpr uint32_t kCollItems = 0x825449E0, kCollSelect = 0x8218FC78, kCollBack = 0x8218FCD0;
constexpr int32_t kEffectsRow = 10;
// 0x825449E0: the rows (x, y; +0x1C the first of the row's pieces in 0x820267C8)
const int32_t kRowX[2] = {0x8A, 0x2B7};
const int32_t kRowFirst[21] = {0, 5, 10, 15, 20, 25, 28, 31, 34, 35, 0, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45};
// 0x82544D80 (filled at the start): the choosers' x (by the row's), pieces, page width 0x32
const int32_t kViewCount[21] = {5, 5, 5, 5, 5, 3, 3, 3, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
// 0x820267C8: the music by the piece
const int32_t kMusic[46] = {0, 1, 2, 24, 25, 3, 4, 5, 26, 27, 6, 7, 8, 28, 29, 9, 10, 11, 30, 31, 12, 13, 14,
                            32, 33, 15, 16, 17, 18, 19, 20, 21, 22, 23, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45};
// 0x820268A0: the sound effects (100 + the cue)
const int32_t kEffects[76] = {100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118,
                              119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137,
                              138, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 153, 154, 155, 156, 158, 159,
                              160, 161, 162, 164, 165, 166, 167, 168, 170, 171, 172, 173, 174, 175, 181, 177, 178, 179, 180};
int32_t row_x(int32_t i) { return kRowX[i <= kEffectsRow ? 0 : 1]; }
int32_t row_y(int32_t i) { return 0x87 + 0x2F * (i <= kEffectsRow ? i : i - 11); }
}  // namespace

// 0x8218FD70: which rows are open, and how many
int32_t Menus::coll_rows() {
    int32_t n = 0;
    for (int32_t i = 0, k = 0; i < 21; i++) {
        if (i == kEffectsRow) continue;
        coll_on_[i] = g.u8(0x1B51 + uint32_t(k++)) != 0;
        if (coll_on_[i]) n++;
    }
    coll_on_[kEffectsRow] = g.u8(0x1B4E) != 0;
    coll_rec_[kEffectsRow].enabled = coll_on_[kEffectsRow];
    if (coll_on_[kEffectsRow]) {
        coll_rec_[kEffectsRow].count = 0x19;
        if (n > 8) n++;
        if (g.u8(0x1B4F)) coll_rec_[kEffectsRow].count = 0x32;
        if (g.u8(0x1B50)) coll_rec_[kEffectsRow].count = 0x4C;
    }
    return n;
}

void Menus::setup_collection() {   // 0x8218FF20
    // (0x821A66E8 / 0x820E3C58: the music at full volume while here)
    host_.set_volumes(1.0f, f32(0x994));
    for (int32_t i = 0; i < 21; i++) {
        coll_rec_[i] = {i <= kEffectsRow ? 0x19A : 0x163, row_y(i), 0x3C, 0x3C, true, kViewCount[i], 0x32};
        coll_on_[i] = false;
    }
    coll_count_ = coll_rows();
    items_.assign(21, MenuItem{});
    for (int32_t i = 0; i < 21; i++) {
        items_[size_t(i)] = {row_x(i), row_y(i), 0x3C, 0x3C, kCollSelect, 0, uint8_t(coll_on_[i] ? 1 : 0), 0};
        if (i != kEffectsRow) coll_rec_[i].enabled = coll_on_[i];
    }
    list_.init(&items_, kCollItems, 21, 0x1D, 0x1D, 0, kCollBack, 0);
    // 0x8218FE68: up and down through the open rows (the first coll_count_), the effects' row after them
    int32_t c = coll_count_, last = c - 1;
    for (int32_t i = 0; i < 21; i++) {
        coll_up_[i] = i == 0 ? last : i - 1;
        coll_down_[i] = i != last ? i + 1 : 0;
    }
    if (c < 10 && coll_on_[kEffectsRow]) {
        coll_up_[0] = kEffectsRow;
        coll_up_[kEffectsRow] = last;
        if (c >= 1) coll_down_[c - 1] = kEffectsRow;
        coll_down_[kEffectsRow] = 0;
    }
    list_.set_nav(coll_up_, coll_down_, nullptr, nullptr);
    for (int32_t i = 0; i < 21; i++)
        coll_view_[i].init(&coll_rec_[i], coll_rec_[i].x + row_x(i), row_y(i) - 10, nullptr, 0);
    set_help("SOUND_COLLECTION1");
    // (0x82179F50(2): the prompt bar's buttons)
}

void Menus::update_collection(const MenuPad& pad) {   // 0x8218F7B8
    int32_t row = list_.cursor;
    if (row >= 0 && row < 21) {
        PageViewer& v = coll_view_[row];
        int32_t p = v.page;
        if (pad.pressed & 0x10) {   // A: play it
            int32_t id;
            if (row == kEffectsRow) {
                if (coll_effect_ >= 0 && kEffects[coll_effect_] > 99) host_.stop_effect(kEffects[coll_effect_] - 100);   // 0x822197E0
                coll_effect_ = p < 76 ? p : 75;
                id = kEffects[coll_effect_];
            } else {
                if (coll_music_ < 100) host_.stop_music();   // 0x822197E0
                coll_music_ = kRowFirst[row] + p;
                id = kMusic[coll_music_ < 46 ? coll_music_ : 45];
            }
            host_.sound(id);   // 0x82219718
        }
        if (pad.repeat & 4) {
            if (p >= 1) v.page = p - 1;
        } else if ((pad.repeat & 8) && v.last() > p) {
            v.page = p + 1;
        }
    }
    for (PageViewer& v : coll_view_) v.update();
    list_.update(pad, *this);
    help_.update(help_line);
}

void Menus::draw_collection(DrawList& d) {   // 0x8218F948
    menu_title(d, tx_, 0, 0, "STR_SOUND", 0);
    for (int32_t i = 0; i < 21; i++) {
        if (!coll_on_[i]) continue;
        const char* s = tx_.get("STR_SOUND_LIST", i);
        menu_text(d, s ? s : "", 1, row_x(i) + 0x17, row_y(i) - 0x12, 0x300, 0, 0);   // 0x821A5020
    }
    d.push(builder::kB42A0, {0, 0, 0x1DB, 0x2D0, 0x2800, 0xFF, 0xFF, 4, 1});   // 0x821A4848: the choosers' masks
    d.push(builder::kB42A0, {0x271, 0, 0x3CF, 0x2D0, 0x2800, 0xFF, 0xFF, 4, 1});
    d.push(builder::kB42A0, {0x465, 0, 0x500, 0x2D0, 0x2800, 0xFF, 0xFF, 4, 1});
    d.push(builder::kB42A0, {0x212, 0, 0x1DB, 0x2D0, 0x2600, 0, 0xFF, 4, 1});
    d.push(builder::kB42A0, {0x23A, 0, 0x271, 0x2D0, 0x2600, 0, 0xFF, 4, 1});
    d.push(builder::kB42A0, {0x406, 0, 0x3CF, 0x2D0, 0x2600, 0, 0xFF, 4, 1});
    d.push(builder::kB42A0, {0x42E, 0, 0x465, 0x2D0, 0x2600, 0, 0xFF, 4, 1});
    int32_t row = list_.cursor;
    if (row >= 0 && row < 21 && coll_on_[row]) {   // the blinking arrows by the current row's piece
        int32_t x = coll_rec_[row].x + row_x(row), y = row_y(row);
        const PageViewer& v = coll_view_[row];
        if (frames % 30 < 15) {
            if (v.page != v.last()) d.push(builder::kSprite, {3, 0xDC, 0x30, 0xDC + 8, 0x30 + 0xE, x + 0x41, y, 0, 8, 0xE, 0, 0, 2, 2, 0});
        } else if (v.page != 0) {
            d.push(builder::kSprite, {3, 0xE4, 0x30, 0xE4 - 8, 0x30 + 0xE, x - 0x41, y, 0, 8, 0xE, 0, 0, 2, 2, 0});
        }
    }
    for (int32_t i = 0; i < 21; i++)
        if (coll_on_[i]) coll_view_[i].draw(d, tx_, 0, nullptr);
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

bool Menus::coll_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kCollSelect: {   // 0x8218FC78
        char name[24];
        std::snprintf(name, sizeof name, "SOUND_COLLECTION%d", b + 1);
        help_.set(host_.sys_text(name), 0x276, 0x280, 100, -4);
        r = 1;
        return true;
    }
    case kCollBack:   // 0x8218FCD0
        host_.stop_sounds();
        host_.set_volumes(f32(0x990), f32(0x994));
        g.set32(8, g.i32(0x10));
        host_.sound(0xB1);
        host_.sound(0x14);
        wipe_.start(0x12, mode_count_);
        change(0x29);
        coll_music_ = 100, coll_effect_ = -1;
        r = 1;
        return true;
    default: return false;
    }
}

}  // namespace game
