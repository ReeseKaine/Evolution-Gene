// SETTINGS (scene 0x1C): setup 0x8218F438, update 0x8218E9C0, draw 0x8218EF38; select 0x8218E620,
// done 0x8218E6C8, cancel 0x8218F3B0, defaults 0x8218E8A0, apply 0x8218E7E0. Decompiled from the Xbox
// program. The settings live in the game object: +0x980 vibration, +0x984 comments (the help line),
// +0x988 stock (3, 5, 7, 9), +0x98C difficulty, +0x990 / +0x994 the BGM / SE volumes (0..1).
#include "game/menus.h"
#include "game/menu_draw.h"
#include "game/menu_font.h"
#include <cstdio>
#include <cstring>

namespace game {

namespace {
constexpr uint32_t kSetItems = 0x825447B8, kSetSelect = 0x8218E620, kSetConfirm7 = 0x8218E720, kSetDone = 0x8218E6C8,
                   kSetCancel = 0x8218F3B0;
constexpr int32_t kSetCount = 8;
constexpr int32_t kViewerItem[4] = {0, 1, 4, 5};   // 0x82026760
constexpr int32_t kViewerKind[4] = {2, 1, 3, 3};   // 0x82026720
constexpr int32_t kSliders[2] = {2, 3};            // 0x82026770
const int32_t kUp[8] = {7, 0, 1, 2, 3, 4, 5, 6}, kDown[8] = {1, 2, 3, 4, 5, 6, 7, 0};   // 0x82185728 / 0x82185710 (7)
}  // namespace

float Menus::f32(uint32_t o) const { uint32_t u = g.u32(o); float f; std::memcpy(&f, &u, 4); return f; }
void Menus::set_f32(uint32_t o, float f) { uint32_t u; std::memcpy(&u, &f, 4); g.set32(o, int32_t(u)); }

// 0x82535E98's defaults (and DEFAULT SETTINGS'): stock 3, NORMAL, vibration and comments on, full volumes
void Menus::default_settings() {
    g.set32(0x980, 1), g.set32(0x984, 1), g.set32(0x988, 3), g.set32(0x98C, 1);
    set_f32(0x990, 1.0f), set_f32(0x994, 1.0f);
    help_line = true;
}

void Menus::setup_settings() {   // 0x8218F438
    bool from_pause = settings_from_ == 0;
    items_.assign(size_t(kSetCount), MenuItem{});
    for (int32_t i = 0; i < kSetCount; i++)
        items_[size_t(i)] = {219, 153 + 66 * i, 60, 60, kSetSelect, i == 7 ? kSetConfirm7 : 0u, 1, 0};
    items_[0].w28 = items_[1].w28 = from_pause ? 1 : 0;   // (stock and difficulty: not in the middle of a game)
    list_.init(&items_, kSetItems, kSetCount, 0x1D, 0x1D, kSetDone, kSetCancel, 0);
    list_.set_nav(kUp, kDown, nullptr, nullptr);
    // the difficulties open (0x82544918): EASY, NORMAL, then HARD, VERY HARD, ... by +0x1B72..74
    for (int32_t k = 0; k < 5; k++) diff_list_[k] = k;
    int32_t n = 2;
    if (g.u8(0x1B72) != 0) diff_list_[n++] = 2;
    if (g.u8(0x1B73) != 0) diff_list_[n++] = 3;
    if (g.u8(0x1B74) != 0) diff_list_[n++] = 4;
    // the stocks open: 1 + by +0x1B4B, 3 with +0x1B4C, 4 with +0x1B4D
    int32_t stocks = g.u8(0x1B4D) != 0 ? 4 : g.u8(0x1B4C) != 0 ? 3 : g.u8(0x1B4B) != 0 ? 2 : 1;
    // the values as they were (0x8256C8E4..) and the ones being set (0x8256C8FC..)
    SettingValues v;
    v.stock = (g.i32(0x988) - 3) / 2;
    v.difficulty = 0;
    for (int32_t k = 0; k < 5; k++)
        if (g.i32(0x98C) == diff_list_[k]) { v.difficulty = k; break; }
    v.bgm = f32(0x990) * 10.0f;
    v.se = f32(0x994) * 10.0f;
    v.vibration = g.i32(0x980);
    v.comments = g.i32(0x984);
    set_was_ = v;
    set_ = v;
    host_.set_volumes(set_.bgm * 0.1f, set_.se * 0.1f);   // 0x820E3CC0 / 0x820E3C58
    // the choices' rows (0x82544930 as the start-up code leaves them, the counts set here)
    set_rec_[0] = {960, 153, 320, 64, true, stocks, 120};
    set_rec_[1] = {960, 219, 320, 64, true, n, 180};
    set_rec_[2] = {960, 417, 320, 64, true, 2, 170};
    set_rec_[3] = {960, 483, 320, 64, true, 2, 170};
    const int32_t start[4] = {v.stock, v.difficulty, g.i32(0x980) == 0 ? 1 : 0, g.i32(0x984) == 0 ? 1 : 0};
    for (int32_t k = 0; k < 4; k++) set_view_[k].init(&set_rec_[k], set_rec_[k].x, set_rec_[k].y - 10, nullptr, start[k]);
    set_help("SETTING_INFO1");
}

// 0x8218E8A0: DEFAULT SETTINGS (stock and difficulty only from the main menu)
void Menus::settings_defaults() {
    if (settings_from_ == 1) set_.stock = 0, set_.difficulty = 1;
    set_.vibration = 1, set_.comments = 1;
    set_.bgm = 10.0f, set_.se = 10.0f;
    const int32_t start[4] = {set_.stock, set_.difficulty, set_.vibration == 0 ? 1 : 0, set_.comments == 0 ? 1 : 0};
    for (int32_t k = 0; k < 4; k++) set_view_[k].init(&set_rec_[k], set_rec_[k].x, set_rec_[k].y - 10, nullptr, start[k]);
    host_.set_volumes(set_.bgm * 0.1f, set_.se * 0.1f);
}

void Menus::update_settings(const MenuPad& pad) {   // 0x8218E9C0 (the saving's overlay: host_.save at once)
    int32_t c = list_.cursor, v = -1;
    bool left = (pad.pressed & 4) != 0, right = (pad.pressed & 8) != 0;
    bool rleft = (pad.repeat & 4) != 0, rright = (pad.repeat & 8) != 0;
    if (c == 0) {
        if (items_[0].w28 == 0) {
            if (left) { if (set_.stock > 0) set_.stock--; }
            else if (right && set_view_[0].last() > set_.stock) set_.stock++;
        }
        v = 0;
    } else if (c == 1) {
        if (items_[1].w28 == 0) {
            if (left) { if (set_.difficulty > 0) set_.difficulty--; }
            else if (right && set_view_[1].last() > set_.difficulty) set_.difficulty++;
        }
        v = 1;
    } else if (c == 2 || c == 3) {   // the volumes, by tenths, as the stick repeats
        float& vol = c == 2 ? set_.bgm : set_.se;
        if (rleft) { if (vol > 0.0f) vol -= 1.0f; else goto views; }
        else if (rright && vol < 10.0f) vol += 1.0f;
        else goto views;
        host_.set_volumes(set_.bgm * 0.1f, set_.se * 0.1f);
        goto views;
    } else if (c == 4) {
        if (left) { if (set_.vibration == 0) set_.vibration = 1; }
        else if (right && set_.vibration == 1) set_.vibration = 0;
        v = 2;
    } else if (c == 5) {
        if (left) { if (set_.comments == 0) set_.comments = 1; }
        else if (right && set_.comments == 1) set_.comments = 0;
        v = 3;
    } else if (c == 6) {
        if (pad.pressed & 0x10) settings_defaults();
        goto views;
    } else {
        goto views;
    }
    if (items_[size_t(v)].w28 == 0) {   // (the original checks the item of the viewer's number)
        int32_t p = set_view_[v].page;
        if (left) { if (p >= 1) set_view_[v].page = p - 1; }
        else if (right && set_view_[v].last() > p) set_view_[v].page = p + 1;
    }
views:
    for (int32_t k = 0; k < 4; k++)
        if (items_[size_t(k)].w28 == 0) set_view_[k].update();
    list_.update(pad, *this);
    help_.update(help_line);
}

void Menus::draw_settings(DrawList& d) {   // 0x8218EF38
    menu_title(d, tx_, 0, 0, "STR_SETTING_TITLE", 0);
    d.push(builder::kB42A0, {0, 0, 808, 720, 0x2800, 255, 255, 4, 1});
    d.push(builder::kB42A0, {1108, 0, 1280, 720, 0x2800, 255, 255, 4, 1});
    d.push(builder::kB42A0, {908, 0, 808, 720, 0x2600, 0, 255, 4, 1});
    d.push(builder::kB42A0, {1008, 0, 1108, 720, 0x2600, 0, 255, 4, 1});
    for (int32_t k = 0; k < kSetCount; k++) {
        const MenuItem& it = items_[size_t(k)];
        const char* s = tx_.get("STR_SETTINGS_MENU", k);
        menu_text(d, s ? s : "", 1, it.x + 0x17, it.y - 0x12, 0x300, it.w28 != 0 ? 1 : 0, 0);
    }
    for (int32_t v = 0; v < 4; v++) {   // the arrows by the current choice, blinking
        int32_t i = kViewerItem[v];
        if (list_.cursor != i) continue;
        int32_t y = items_[size_t(i)].y;
        if (frames % 30 < 15) {
            if (set_view_[v].page != set_view_[v].last())
                d.push(builder::kSprite, {3, 0xDC, 0x30, 0xDC + 8, 0x30 + 0xE, 0x42C, y, 0, 8, 0xE, 0, 0, 2, 2, 0});
        } else if (set_view_[v].page != 0) {
            d.push(builder::kSprite, {3, 0xE4, 0x30, 0xE4 - 8, 0x30 + 0xE, 0x350, y, 0, 8, 0xE, 0, 0, 2, 2, 0});
        }
    }
    for (int32_t i : kSliders) {   // the volumes' lines
        int32_t y = items_[size_t(i)].y;
        d.line(0x322, y, 0x44E, y, 0x1E00, 0xFFFFFF, 0, 1);
        d.line(0x322, y + 1, 0x44E, y + 1, 0x1E00, 0xFFFFFF, 0, 1);
    }
    for (int32_t s = 0; s < 2; s++) {   // and their knobs
        int32_t k = int32_t(double(s == 0 ? set_.bgm : set_.se) * 30.0), y = items_[size_t(kSliders[s])].y;
        d.rect({k + 800, y - 9, k + 0x328, y + 0xB, 0x1400, 0xFFFFFF, 0}, 1, 0);
        d.rect({k + 0x322, y - 7, k + 0x326, y + 9, 0x1200, 0, 0}, 1, 0);
    }
    for (int32_t v = 0; v < 4; v++) set_view_[v].draw(d, tx_, kViewerKind[v], diff_list_);
    menu_fades(d);
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

bool Menus::settings_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kSetSelect: {   // 0x8218E620
        char name[24];
        std::snprintf(name, sizeof name, "SETTING_INFO%d", b + 1);
        set_help(name);
        host_.sound(0x87);
        r = 0;
        return true;
    }
    case kSetConfirm7:   // 0x8218E720: INITIALIZE
        host_.sound(0x85);
        r = 1;
        return true;
    case kSetDone:   // 0x8218E6C8
        g.set32(0x1E24, b);
        if (b == 7) {
            if (scene_ported(0x1D)) change(0x1D);
            else list_.stop_confirm();
        }
        r = 1;
        return true;
    case kSetCancel:   // 0x8218F3B0: kept if anything changed (0x8218E7E0), then saved; back to HELP & OPTIONS
        host_.sound(0xB1);
        if (std::memcmp(&set_, &set_was_, sizeof set_) != 0) {
            g.set32(0x988, set_.stock * 2 + 3);
            set_f32(0x990, set_.bgm * 0.1f);
            set_f32(0x994, set_.se * 0.1f);
            g.set32(0x980, set_.vibration);
            g.set32(0x98C, diff_list_[set_.difficulty]);
            g.set32(0x984, set_.comments);
            help_line = set_.comments != 0;
            host_.set_volumes(f32(0x990), f32(0x994));
            host_.save();   // (0x8217E558: the saving's overlay, 0x82181000)
        }
        g.set32(8, g.i32(0x1C));   // 0x8218E778
        wipe_.start(0x1B, help_count());
        change(0x29);
        r = 1;
        return true;
    default:
        return false;
    }
}

}  // namespace game
