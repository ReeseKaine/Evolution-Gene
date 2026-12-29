// CONTROLS (HELP & OPTIONS' second item), scene 0x21: setup 0x8217AD90, update 0x8217ADF8, draw
// 0x8217ABC8. Decompiled from the Xbox program: the pad's picture (texture_help's control_<language>.png,
// 0x82023AB4 by the language; the original's texture 10, the port's 14 so a paused stage keeps its own),
// and CONTROL_COMMENT5 in the system font (0x8217ACB8 -> 0x8215BF40: size 0x1A, line gap 5, from the
// left at (305, 435)) in a box.
#include "game/menus.h"
#include "game/menu_draw.h"
#include <cstdio>
#include <cstdlib>

namespace game {

namespace {
constexpr int32_t kControlsTex = 14;
}

void Menus::setup_controls() {   // 0x8217AD90
    host_.load_help_texture(kControlsTex, "control_e.png");   // (the English pictures: the PC port's language)
    const char* s = host_.sys_text("CONTROL_COMMENT5");
    if (getenv("SI_TEST_SCENES")) fprintf(stderr, "CONTROL_COMMENT5: %s\n", s ? s : "(none)");
    controls_text_ = {};
    controls_text_.size = 0x1A;
    controls_text_.line_gap = 5;
    controls_text_.escapes = true;   // (the "\\n" in the text: new lines)
    controls_text_.layout(s ? s : "");
    // (0x82179F50: the prompt bar's buttons, 0x10)
}

void Menus::update_controls(const MenuPad& pad) {   // 0x8217ADF8: B back to HELP & OPTIONS
    if ((pad.pressed & 0x20) == 0) return;
    g.set32(8, g.i32(0x1C));
    host_.sound(0xB1);
    wipe_.start(0x1B, help_count());
    change(0x29);
}

void Menus::draw_controls(DrawList& d) {   // 0x8217ABC8
    menu_title(d, tx_, 0, 0, "STR_HELP_OPTION_MENU", 1);
    for (const FontQuad& q : controls_text_.quads)   // 0x8215C110
        d.push(builder::kFontQuad, {fbits(305.0f + q.x), fbits(435.0f + q.y), fbits(q.w), fbits(q.h), fbits(q.u0), fbits(q.v0),
                                    fbits(q.uw), fbits(q.vh), int32_t(0xFFFFFFFFu)});
    d.push(builder::kSprite, {kControlsTex, 0, 0, 0x2F8, 300, 0x276, 0x10E, 0, 0x2F8, 300, 0, 0, 2, 2, 0});   // 0x821A4990
    d.push(builder::kBox, {300, 0x1AE, 0x3D4, 0x262, 0, 0xFFFFFF, 0, 1});   // 0x821A46E8
}

}  // namespace game
