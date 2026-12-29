// INITIALIZE (SETTINGS' last item): the question, scene 0x1D (setup 0x82186F30, update 0x82186C40, draw
// 0x82186D00; done 0x82186EB8, cancel 0x821869F0), then the "done" page, scene 0x1E (setup 0x82186A50,
// update 0x82186AB8, draw 0x82186B50). Decompiled from the Xbox program. Yes clears the records, the genes
// and the ships (0x822198D0 with 1: the settings' volumes, vibration and comments kept) and saves.
#include "game/menus.h"
#include "game/text.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace game {

namespace {
constexpr uint32_t kInitItems = 0x82025C38, kInitSelect = 0x82219B40, kInitConfirm = 0x82219B78, kInitDone = 0x82186EB8,
                   kInitCancel = 0x821869F0;
const int32_t kInitNav[2] = {1, 0};   // 0x820354CC
const char* txt(const TextSource& tx, const char* name, int32_t i) { const char* s = tx.get(name, i); return s ? s : ""; }
}  // namespace

// 0x822198D0: a new save; keep_settings (1) leaves vibration, comments and the volumes
void Menus::clear_save(bool keep_settings) {
    if (!keep_settings) {
        g.set32(0x980, 1), g.set32(0x984, 1);
        set_f32(0x990, 1.0f), set_f32(0x994, 1.0f);
        host_.set_volumes(1.0f, 1.0f);
    }
    g.set32(0x98C, 1), g.set32(0x988, 3), g.set32(0x99C, 0);
    std::memset(g.m + 0x9D0, 0, 0x100);
    std::memset(g.m + 0xAD0, 0, 0x1068);
    std::memset(g.m + 0x1B38, 0, 0x3D);
    std::memset(g.m + 0x1B75, 0, 0x3D);
    std::memset(g.m + 0x1BB2, 0, 0x3D);
    std::memset(g.m + 0x1BEF, 0, 0x3D);
    std::memset(g.m + 0x1C2C, 0, 0xF4);
    g.set32(0x9A0, 0), g.set64(0x9A8, 0);
    for (uint32_t o = 0x9B0; o <= 0x9CC; o += 4) g.set32(o, 0);
    gene_sides(g, sides_);   // 0x8217C598
    g.set8(0x1D58, 0), g.set8(0x1D59, 0);
    g.set32(0x974, -1), g.set32(0x978, -1);
    help_line = g.i32(0x984) != 0;
    // (0x82211128 / 0x82213120: the stage's vibration; 0x822190E8 the genes' switches: the app's at each start)
}

// the question's and the page's text, written into the help picture (0x821A7AE8, size 0x1C)
void Menus::init_text(const char* name) {
    const char* s = host_.sys_text(name);
    if (getenv("SI_TEST_SCENES")) fprintf(stderr, "%s: %s\n", name, s ? s : "(none)");
    help_.set_text(s);
}

void Menus::setup_init_ask() {   // 0x82186F30
    items_.assign(2, MenuItem{});
    items_[0] = {580, 317, 60, 60, kInitSelect, kInitConfirm, 1, 0};
    items_[1] = {580, 403, 60, 60, kInitSelect, kInitConfirm, 1, 0};
    list_.init(&items_, kInitItems, 2, 0x1D, 0x1D, kInitDone, kInitCancel, 1);
    list_.set_nav(kInitNav, kInitNav, nullptr, nullptr);
    init_text("OTHER_INFO4");
    // (0x82179F50: the prompt bar's buttons, 0x12)
}

void Menus::setup_init_done() { init_text("OTHER_INFO1_XBOX"); }   // 0x82186A50 (the Xbox's OTHER_INFO1_XBOX)

// 0x82186D00 / 0x82186B50: the title, its line and the text picture
void Menus::draw_init(DrawList& d, bool ask) {
    draw_text(d, txt(tx_, "STR_INITIALIZE", 0), 640, 54, 2, 1, 0, -1, 100);
    d.line(97, 100, 1184, 100, 0x200, 0xFFFFFF, 0, 1);
    d.push(builder::kB4378, {kHelpPicture, 0, 0, 0x200, -0x54, 0x82, 0x78, 0});   // 0x821A4AE0
    if (!ask) return;
    for (int32_t i = 0; i < 2; i++)
        draw_text(d, txt(tx_, "STR_YES_NO", i), items_[size_t(i)].x + 0x1E, items_[size_t(i)].y - 10, 1, 0, 0, -1, 100);
    list_.draw(d, frames);
}

void Menus::update_init_done(const MenuPad& pad) {   // 0x82186AB8: any button, back to the main menu
    if ((pad.pressed & 0x1FFF0) == 0) return;
    g.set32(8, 0);
    host_.stop_sounds();   // 0x82219860
    host_.sound(0x14);
    change(0x11);
}

bool Menus::init_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    // (the select and confirm, 0x82219B40 / 0x82219B78, are the retry's: retry_call has them)
    case kInitDone:   // 0x82186EB8: yes cleared and saved (then 0x82186C40 waits for the save: at once here)
        if (b == 0) {
            clear_save(true);
            host_.save();
            change(0x1E);
        } else {
            change(0x1C);
        }
        r = 1;
        return true;
    case kInitCancel:   // 0x821869F0
        host_.sound(0xB1);
        change(0x1C);
        r = 1;
        return true;
    default:
        return false;
    }
}

}  // namespace game
