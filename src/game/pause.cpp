// The pause (scene 4: the object 0x82187B80, update 0x821878C8, draw 0x821877B0) and the exit
// question (scene 3: 0x82185F20, update 0x82185BF8, draw 0x82185C38). Decompiled from the Xbox program.
// The PC's pause has no LEADERBOARDS or ACHIEVEMENTS (Xbox Live): RESUME GAME, HELP & OPTIONS, EXIT GAME.
#include "game/menus.h"
#include "game/menu_draw.h"
#include "game/text.h"

namespace game {

namespace {
constexpr uint32_t kPauseItems = 0x825441E0, kPauseSelect = 0x82187538, kPauseDone = 0x821879C8,
                   kPauseCancel = 0x821873D8, kResumeSound = 0x82219BB0, kConfirmSound = 0x82219B78;
constexpr uint32_t kExitItems = 0x820258C0, kExitSelect = 0x82219B40, kExitDone = 0x82185E10, kExitCancel = 0x82185ED0;
// 0x82025D48 (labels: STR_GAME_PAUSE), 0x82025D5C (actions), 0x82025D88 (help lines), the PC's three
constexpr int32_t kPauseLabels[3] = {0, 2, 5};
constexpr int32_t kPauseActions[3] = {0, 1, 4};
const char* const kPauseHelp[5] = {"PAUSE_MENU_TEXT1", "PAUSE_MENU_TEXT3", "PAUSE_MENU_TEXT4", "PAUSE_MENU_TEXT5",
                                   "PAUSE_MENU_TEXT6"};
constexpr int32_t kPauseCount = 3;   // (0x82569E30: 5 on the Xbox)
const int32_t kPauseUp[3] = {2, 0, 1}, kPauseDown[3] = {1, 2, 0};   // 0x82185728 / 0x82185710 (n - 1)
const int32_t kExitNav[2] = {1, 0};                                 // 0x820354CC
const char* txt(const TextSource& tx, const char* name, int32_t i) { const char* s = tx.get(name, i); return s ? s : ""; }
}  // namespace

int32_t Menus::pause_count() const { return kPauseCount; }

void Menus::setup_pause() {   // 0x82187B80 (0x8221ACC0's case 4: the host stops the stage's clock)
    items_.assign(size_t(kPauseCount), MenuItem{});
    for (int32_t i = 0; i < kPauseCount; i++) items_[size_t(i)] = {379, 159 + 86 * i, 60, 60, kPauseSelect, kConfirmSound, 1, 0};
    int32_t c = g.i32(8);
    if (c < 0 || c >= kPauseCount) c = 0;
    list_.init(&items_, kPauseItems, kPauseCount, 0x20, 0x20, kPauseDone, kPauseCancel, c);
    list_.set_nav(kPauseUp, kPauseDown, nullptr, nullptr);
    set_help(kPauseHelp[kPauseActions[c]]);   // 0x821874C0
}

void Menus::draw_pause(DrawList& d) {   // 0x821877B0
    int32_t x = int32_t(list_.fx), y = int32_t(list_.fy);
    menu_title(d, tx_, x, y, "STR_PAUSE", 0);
    menu_panels(d, x, y, 0, kPauseCount * 8, 0);
    menu_labels(d, tx_, items_, x, y, 0, kPauseCount, "STR_GAME_PAUSE", -1, kPauseLabels);
    menu_fades(d);
    list_.draw(d, frames);
    help_.draw(d, help_line);
}

void Menus::setup_exit() {   // 0x82185F20
    items_.assign(2, MenuItem{});
    items_[0] = {580, 317, 60, 60, kExitSelect, kConfirmSound, 1, 0};
    items_[1] = {580, 403, 60, 60, kExitSelect, kConfirmSound, 1, 0};
    list_.init(&items_, kExitItems, 2, 0x20, 0x20, kExitDone, kExitCancel, 0);
    list_.set_nav(kExitNav, kExitNav, nullptr, nullptr);
    set_help("OTHER_INFO3");
}

void Menus::draw_exit(DrawList& d) {   // 0x82185C38
    menu_title(d, tx_, 0, 0, "STR_EXIT_TITLE", 0);
    for (int32_t i = 0; i < 2; i++)
        draw_text(d, txt(tx_, "STR_YES_NO", i), items_[size_t(i)].x + 0x1E, items_[size_t(i)].y - 10, 1, 0, 0, -1, 100);
    list_.draw(d, frames);
    help_.draw(d, help_line);
}

// 0x82185D08: back to the pause, its cursor as it was
void Menus::back_to_pause() {
    g.set32(8, g.i32(0x18));
    wipe_.start(4, kPauseCount);
    change(0x29);
}

bool Menus::pause_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kPauseSelect:   // 0x82187538
        set_help(kPauseHelp[kPauseActions[b]]);
        host_.sound(0x87);
        r = 0;
        return true;
    case kResumeSound:   // 0x82219BB0
        host_.sound(100 + 0x4D);
        r = 1;
        return true;
    case kPauseCancel: {   // 0x821873D8: B is RESUME GAME, chosen and confirmed (0x821A0970, 0x821A0900)
        items_[0].confirm = kResumeSound;
        int32_t s = call(items_[0].select, kPauseItems, 0);
        if ((s >> 16 & 0xFFFF) == 0) {
            list_.blink = 1;
            if ((s & 0xFFFF) == 0) list_.cursor = 0;
            else list_.confirm = 0;
        }
        list_.blink = 1;
        if (call(items_[0].confirm, kPauseItems, 0) != 0) list_.confirm = 0;
        r = 0;
        return true;
    }
    case kPauseDone:   // 0x821879C8
        g.set32(8, 0), g.set32(0x18, b);
        switch (kPauseActions[b]) {
        case 0:   // RESUME GAME (0x82187430: the clock again, scene 2)
            host_.resume();
            break;
        case 1:   // HELP & OPTIONS (0x82183E18 into 0x1B, which comes back here)
            help_dec_ = 0, help_from_ = 4;
            wipe_.start_close_open(0x1B, kPauseCount, help_count(), 0, scene);
            change(0x29);
            break;
        default:   // EXIT GAME: the question (0x82183DA0 into 3)
            wipe_.start_close(3, kPauseCount, 0, scene);
            change(0x29);
            break;
        }
        r = 0;
        return true;
    case kExitDone:   // 0x82185E10
        if (b == 0) {   // yes: the stage dropped, back to its list (0x82185D80)
            host_.leave_stage();
            host_.sound(0x14);
            int32_t k = g.i32(0x970);
            if (k == 0) border_.start_in(list13_, g, 0x13, 0), change(0x2C);
            else if (k < 6) border_.start_in(list13_, g, 0x15, g.i32(0x96C) + 1), change(0x2C);
            else if (k == 6) border_.start_in(list13_, g, 0x16, 6), change(0x2C);
            else if (k < 8) wipe_.start(0x12, game_menu_list()), change(0x29);
            else change(0x12);
        } else {
            back_to_pause();
        }
        r = 1;
        return true;
    case kExitCancel:   // 0x82185ED0
        host_.sound(0xB1);
        back_to_pause();
        r = 0;
        return true;
    default:
        return false;
    }
}

}  // namespace game
