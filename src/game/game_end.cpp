// After a game over (or the last stage): the total result, scene 10 (setup 0x821889D8, update
// 0x8218A088, draw 0x82189860), then retry, scene 5 (setup in 0x8221ACC0, update the widget, draw
// 0x82219598, done 0x82219BE8). The total result's fourth row, the online "real time ranking", is
// left out on the PC (no Xbox Live).
#include "game/menus.h"
#include "game/menu_draw.h"
#include "game/hit_tables.h"
#include "game/text.h"
#include <cstdio>
#include <string>

namespace game {

namespace {
constexpr uint32_t kRetryItems = 0x82546258, kRetrySelect = 0x82219B40, kRetryConfirm = 0x82219B78, kRetryDone = 0x82219BE8;
const int32_t kRetryNav[2] = {1, 0};   // 0x820354CC: up and down, two items

const char* txt(const TextSource& tx, const char* name, int32_t i) { const char* s = tx.get(name, i); return s ? s : ""; }
std::string num(const char* f, int64_t v) {
    char b[48];
    snprintf(b, sizeof b, f, static_cast<long long>(v));
    return b;
}
}  // namespace

// 0x8212C000: the records' row of a stage: 0 normal, 1-5 the extra levels, 6 challenge, 7 music
int32_t record_row(int32_t stage) {
    if (stage >= 0 && stage < 0x1F) return 0;
    if (stage >= 0x1F && stage < 0x28) return 1;
    if (stage > 0x27 && stage < 0x31) return 2;
    if (stage > 0x30 && stage < 0x3A) return 3;
    if (stage > 0x39 && stage < 0x43) return 4;
    if (stage > 0x42 && stage < 0x4C) return 5;
    if (stage > 0x4B && stage < 0xAF) return 6;
    if (stage == 9999) return 7;
    return 0;
}

// the list the done / cancel callbacks go back to (0x8256E148: the list's kind)
int32_t Menus::list_scene() const {
    int32_t k = g.i32(0x970);
    if (k == 0) return 0x13;
    if (k < 6) return 0x15;
    if (k == 6) return 0x16;
    if (k < 8) return 0x1A;
    return 0x12;
}

void Menus::setup_total() {   // 0x821889D8: the old best kept for "new record", the new one saved
    uint32_t r = 0x9D0 + 0x20 * uint32_t(record_row(g.i32(0x968)));
    for (uint32_t o = 0; o < 0x20; o += 8) g.set64(0x1D20 + o, g.i64(r + o));
    if (g.i32(0x988) == 3 && g.i32(0x98C) != 0) {   // (the player's +0x210: never set on the PC)
        if (g.i64(r) < g.i64(0x1D90)) {
            g.set64(r, g.i64(0x1D90));
            g.set32(r + 8, g.i32(0x1D98));
            g.set32(r + 0xC, g.i32(0x1D9C));
            g.set32(r + 0x10, g.i32(0x494));
        }
        if (g.i32(r + 0x14) < g.i32(0x1D98)) g.set32(r + 0x14, g.i32(0x1D98));
        if (g.i32(r + 0x18) < g.i32(0x1D9C)) g.set32(r + 0x18, g.i32(0x1D9C));
    }
    host_.save();   // 0x8215FFB8
}

void Menus::update_total(const MenuPad& pad) {   // 0x8218A088 (the profile's and achievements' waits: none)
    if (frames < 0x97) {
        if (pad.pressed & 0x10) frames = 0xB4;
        if (frames == 0x1E || frames == 0x3C || frames == 0x5A || frames == 0x78 || frames == 0x96) host_.sound(0x85);
        return;
    }
    if (frames < 0xB5 || (pad.pressed & 0x1FFF0) == 0) return;
    int32_t n = g.i32(0x968);
    bool over = g.i32(0x1D88) != 0;
    if (!over && (n == 0x1E || (g.u8(0x1E2D) == 1 && n == 0xAE))) {   // all cleared: to the main menu
        host_.sound(0x14);
        change(0x11);
        return;
    }
    if (n > 0x1E && n < 0x49 && !over) {   // an extra level's last stage, or the newest one open
        int32_t k = g.i32(0x96C);
        int32_t first = k >= 0 && k < 5 ? hit_tables::at(0x82023F08 + 4 * uint32_t(k)) : 0;
        int32_t count = k >= 0 && k < 5 ? hit_tables::at(0x82023EF4 + 4 * uint32_t(k)) : 0;
        int32_t played = 0;
        for (int32_t i = 0; i < count; i++)
            if (g.i32(0xAD8 + 0x18 * uint32_t(first + i)) != 0) played++;
        if (n == 0x24 || n == 0x2D || n == 0x36 || n == 0x3F || n == 0x48 || n == first + played - 1) {
            host_.sound(0x14);
            change(0x15);
            return;
        }
    }
    change(5);
}

void Menus::draw_total(DrawList& d) {   // 0x82189860
    bool newrec = g.i32(0x988) == 3 && g.i32(0x98C) != 0 && (frames & 1) == 0;
    if (frames > 0x1D) {
        draw_text(d, txt(tx_, "STR_TOTAL_RESULT", 0), 0x280, 0x35, 2, 1, 0, -1, 100);
        d.rect({0x60, 100, 0x49F, 0x66, 0, 0xFFFFFF, 0}, 1, 0);
    }
    if (frames > 0x3B) {
        draw_text(d, txt(tx_, "STR_RESULT", 0), 0x280, 0x81, 1, 1, 0, -1, 100);
        draw_text(d, num("%d", g.i32(0x1D98)).c_str(), 0x280, 0xA3, 1, 1, 0, -1, 100);
        if (newrec && g.i32(0x1D34) < g.i32(0x1D98)) draw_text(d, txt(tx_, "STR_NEW_RECORD", 0), 0x280, 0xC5, 0, 1, 0, -1, 100);
    }
    if (frames > 0x59) {
        draw_text(d, txt(tx_, "STR_RESULT", 1), 0x280, 0x109, 1, 1, 0, -1, 100);
        draw_text(d, num("%d", g.i32(0x1D9C)).c_str(), 0x280, 299, 1, 1, 0, -1, 100);
        if (newrec && g.i32(0x1D38) < g.i32(0x1D9C)) draw_text(d, txt(tx_, "STR_NEW_RECORD", 0), 0x280, 0x14D, 0, 1, 0, -1, 100);
    }
    if (frames > 0x77) {
        draw_text(d, txt(tx_, "STR_RESULT", 2), 0x280, 0x191, 1, 1, 0, -1, 100);
        draw_text(d, num("%lld", g.i64(0x1D90)).c_str(), 0x280, 0x1B3, 1, 1, 0, -1, 100);
        if (newrec && g.i64(0x1D20) < g.i64(0x1D90)) draw_text(d, txt(tx_, "STR_NEW_RECORD", 0), 0x280, 0x1D5, 0, 1, 0, -1, 100);
    }
    // (frames > 0x95: STR_RESULT[3] and the online rank: not on the PC)
    if (frames > 0xB3 && frames % 0x1E < 0xF) draw_text(d, txt(tx_, "STR_PRESS_ANY_BUTTON", 0), 0x280, 0x28A, 0, 1, 0, -1, 100);
}

// ---- retry (5) ----
void Menus::setup_retry() {   // 0x8221ACC0's case 5
    g.set32(8, 0);
    items_.assign(2, MenuItem{});
    items_[0] = {580, 317, 60, 60, kRetrySelect, kRetryConfirm, 1, 0};
    items_[1] = {580, 403, 60, 60, kRetrySelect, kRetryConfirm, 1, 0};
    list_.init(&items_, kRetryItems, 2, 0x20, 0x20, kRetryDone, 0, 0);
    list_.set_nav(kRetryNav, kRetryNav, nullptr, nullptr);
    set_help("OTHER_INFO2");
}

bool Menus::retry_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kRetrySelect: host_.sound(100 + 0x23); r = 0; return true;   // 0x82219B40 (SE 0x23 at the centre)
    case kRetryDone:   // 0x82219BE8: yes, the same stage again (by the arms select once a ship is open); no, the list
        if (b == 0) {
            if (g.u8(0x1B65) == 0) {
                host_.set_ship(0);
                host_.play_stage(g.i32(0x968));
            } else {
                host_.sound(0x14);
                arms_stage_ = g.i32(0x968);
                change(0x18);
            }
        } else {
            host_.sound(0x14);   // (the music and timed modes' own clean-up: 0x82212410 / 0x822129E0, with those)
            change(list_scene());
        }
        r = 1;
        return true;
    default: return false;
    }
}

void Menus::draw_retry(DrawList& d) {   // 0x82219598
    menu_title(d, tx_, 0, 0, "STR_RETRY", 0);
    list_.draw(d, frames);
    for (int32_t i = 0; i < 2; i++)
        draw_text(d, txt(tx_, "STR_YES_NO", i), items_[size_t(i)].x + 0x1E, items_[size_t(i)].y - 10, 1, 0, 0, -1, 100);
    help_.draw(d, help_line);
}

}  // namespace game
