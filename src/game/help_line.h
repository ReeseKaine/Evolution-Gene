// The help line (0x8256D7C0..: +0 speed, +4 w, +8 h, +0xC z, +0x10 y, +0x14 x; 0x8222D238 sets it,
// 0x8222D2B0 scrolls it, 0x8222D300 draws it) and its text picture (0x82546724: 0x821A7AE8 writes text in
// it; the stage list's gene panel 0x8217D088 and 0x8217D010 use it too). The draws give the original's
// 0x821A4378 command for the picture; the app turns it into the text's glyphs (expand_pictures).
#pragma once
#include "game/draw.h"
#include "game/system_font.h"
#include <cstdint>
#include <string>

namespace game {

constexpr int32_t kHelpPicture = 0x7E1F0001;   // the picture's handle (the original keeps it at 0x82546724; the port's own value)

struct HelpLine {
    int32_t speed = 0, w = 0, h = 0, z = 0, y = 0, x = 0;
    std::string text;
    FontText font;
    void set_text(const char* s);                                               // 0x821A7AE8 into the picture
    void set(const char* s, int32_t y0, int32_t x0, int32_t z0, int32_t spd);   // 0x8222D238
    void update(bool on);                                                       // 0x8222D2B0 (on: game +0x984)
    void draw(DrawList& d, bool on) const;                                      // 0x8222D300
};

// 0x821A4AE0 (-> 0x821A4378) of the picture: its top left at (x, y), w x h
void draw_help_picture(DrawList& d, int32_t x, int32_t y, int32_t z, int32_t w, int32_t h);

// the app: each 0x821A4378 command of the picture becomes the text's glyphs (kFontQuad) at its top left
void expand_pictures(DrawList& d, const FontText& font);

}  // namespace game
