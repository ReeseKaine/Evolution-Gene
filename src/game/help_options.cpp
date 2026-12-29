// HELP & OPTIONS (scene 0x1B): setup 0x821864A0, update 0x821843A0, draw 0x821861B8; from the main
// menu (0x82182DC0) or the pause (0x821879C8). Decompiled from the Xbox program.
#include "game/menus.h"
#include "game/menu_draw.h"

namespace game {

namespace {
constexpr uint32_t kHelpItems = 0x82025958, kHelpSelect = 0x82186558, kHelpDone = 0x82186278, kHelpCancel = 0x82186338,
                   kConfirmSound = 0x82219B78;
constexpr int32_t kHelpCount = 4;   // 0x82569DE8
constexpr int32_t kHelpLabels[4] = {0, 1, 2, 3};    // 0x82025A08 (STR_HELP_OPTION_MENU)
constexpr int32_t kHelpActions[4] = {0, 1, 2, 3};   // 0x825440E0
// 0x821863E8: the help line by action (2: TRIAL_VERSION_TEXT13 in the trial)
const char* const kHelpLine[4] = {"HELP_OPTION_TEXT1", "HELP_OPTION_TEXT2", "HELP_OPTION_TEXT3", "HELP_OPTION_TEXT6"};
const int32_t kUp[4] = {3, 0, 1, 2}, kDown[4] = {1, 2, 3, 0};   // 0x82185728 / 0x82185710 (n - 1)
}  // namespace

bool Menus::scene_ported(int32_t) const { return true; }   // (every HELP & OPTIONS page is ported)

int32_t Menus::help_count() const { return kHelpCount; }   // 0x8249FF88

void Menus::setup_help_options() {   // 0x821864A0
    items_.assign(size_t(kHelpCount), MenuItem{});
    for (int32_t i = 0; i < kHelpCount; i++) items_[size_t(i)] = {379, 159 + 86 * i, 60, 60, kHelpSelect, kConfirmSound, 1, 0};
    int32_t c = g.i32(8);
    if (c < 0 || c >= kHelpCount) c = 0;
    list_.init(&items_, kHelpItems, kHelpCount, 0x1D, 0x1D, kHelpDone, kHelpCancel, c);
    list_.set_nav(kUp, kDown, nullptr, nullptr);
    set_help(kHelpLine[kHelpActions[c]]);
}

void Menus::draw_help_options(DrawList& d) {   // 0x821861B8
    int32_t x = int32_t(list_.fx), y = int32_t(list_.fy);
    menu_title(d, tx_, x, y, "STR_HELP_OPTION_TITLE", 0);
    menu_panels(d, x, y, 0, kHelpCount * 8, 0);
    menu_labels(d, tx_, items_, x, y, 0, kHelpCount, "STR_HELP_OPTION_MENU", -1, kHelpLabels);
    menu_fades(d);
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

bool Menus::help_options_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kHelpSelect:   // 0x82186558
        set_help(kHelpLine[kHelpActions[b]]);
        host_.sound(0x87);
        r = 0;
        return true;
    case kHelpDone: {   // 0x82186278: HOW TO PLAY 0x1F, CONTROLS 0x21, SETTINGS 0x1C, CREDITS 0x2D
        g.set32(8, 0), g.set32(0x1C, b);
        static const int32_t kNext[4] = {0x1F, 0x21, 0x1C, 0x2D};
        int32_t next = kNext[kHelpActions[b]];
        if (!scene_ported(next)) {   // (the pages still to come)
            list_.stop_confirm();
            r = 1;
            return true;
        }
        if (next == 0x1C) settings_from_ = help_dec_;   // 0x8218E610
        wipe_.start_close(next, kHelpCount, 0, scene);
        change(0x29);
        r = 1;
        return true;
    }
    case kHelpCancel:   // 0x82186338: back where it came from
        host_.sound(0xB1);
        if (help_from_ == 0x11) {
            g.set32(8, main_cursor);
            wipe_.start_close_open(0x11, kHelpCount, 3, 0, scene);   // (the Xbox's main menu had 6 panels)
        } else {
            g.set32(8, g.i32(0x18));
            wipe_.start_close_open(help_from_, kHelpCount, pause_count(), 0, scene);
        }
        change(0x29);
        r = 1;
        return true;
    default:
        return false;
    }
}

}  // namespace game
