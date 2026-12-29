// The prompt bar: the buttons' hints at the foot of the menus (the object 0x82567A5C, vtable 0x82023954).
// Decompiled from the Xbox program: 0x82179F50 the hints of a mode, 0x82179ED8 one hint (its button's
// picture by 0x82179D38, both placed by 0x821798F0 / 0x82179948), 0x82179B48 none, 0x821798A8 the draw.
// The texts are BUTTON_COMMENT1.. (0x82179A50, the numbers 0x8202396C); the pictures menu_button's
// button_A/B/X.tex. Every scene change clears the bar (0x8221ACDC), the scene's setup sets its own.
#include "game/menus.h"
#include "game/system_font.h"
#include <cstdio>

namespace game {

namespace {
const int32_t kComment[7] = {1, 2, 7, 1, 9, 8, 6};   // 0x8202396C: a hint's text: OK, Back, Select, OK, (scores), Next, Play
const float kPicX[4] = {200, 300, 400, 100}, kPicY[2] = {240, 275};      // 0x82023904 / 0x82023924 (from the middle)
const float kTextX[4] = {880, 980, 1080, 780}, kTextY[2] = {600, 635};   // 0x82023930 / 0x8202394C
constexpr int32_t kButtonTex = 16;   // the port's slots 16-18: A, B, X
}  // namespace

void Menus::bar_clear() { bar_n_ = 0; }   // 0x82179B48

void Menus::bar_add(int32_t kind, int32_t xi, int32_t yi) {   // 0x82179ED8
    for (int32_t i = 0; i < bar_n_; i++)   // (a kind's text is one object: placed again, it moves)
        if (bar_[i].kind == kind) { bar_[i].x = xi, bar_[i].y = yi; return; }
    if (bar_n_ < 7) bar_[bar_n_++] = {kind, xi, yi};
}

void Menus::bar_set(int32_t mode) {   // 0x82179F50
    bar_clear();
    switch (mode) {
    case 0: bar_add(0, 2, 0); break;
    case 1: case 3: case 4: case 5: case 9: case 0xB: case 0xC: case 0x14: case 0x15: case 0x16:
        bar_add(0, 1, 0), bar_add(1, 2, 0); break;
    case 2: bar_add(6, 3, 0), bar_add(1, 2, 0); break;
    case 6: case 0xE: bar_add(5, 0, 1), bar_add(1, 2, 1); break;
    case 7: case 0x1A: bar_add(0, 1, 1), bar_add(1, 2, 1); break;
    case 8: case 0xD: case 0xF: case 0x10: case 0x18: bar_add(1, 2, 1); break;
    case 0xA: bar_add(5, 2, 0); break;
    case 0x11: bar_add(2, 0, 0), bar_add(1, 2, 0); break;
    case 0x12: bar_add(2, 0, 1), bar_add(1, 2, 1); break;
    case 0x19: bar_add(0, 2, 1); break;
    default: break;
    }
}

// the scenes' own modes (their setups' 0x82179F50 calls)
int32_t Menus::bar_mode(int32_t s) const {
    switch (s) {
    case 3: return 0x15;  case 4: return 0x14;  case 0x11: return 0;    case 0x12: return 1;
    case 0x13: return 3;  case 0x14: return 4;  case 0x15: return 5;    case 0x16: return 9;
    case 0x19: return 6;  case 0x1A: return 7;  case 0x1B: return 0xB;  case 0x1C: return 0x11;
    case 0x1D: return 0x12; case 0x1F: return 0xC; case 0x20: return 0xD; case 0x21: return 0x10;
    case 0x22: return 0xE; case 0x23: return 0xF; case 0x26: return 2;
    default: return -1;
    }
}

void Menus::draw_bar(DrawList& d) {   // 0x821798A8 (and the pictures, the scene graph's)
    if (bar_n_ == 0) return;
    if (!bar_loaded_) {
        bar_size_[0] = host_.load_menu_texture(kButtonTex, "button_A.tex");
        bar_size_[1] = host_.load_menu_texture(kButtonTex + 1, "button_B.tex");
        bar_size_[2] = host_.load_menu_texture(kButtonTex + 2, "button_X.tex");
        for (int32_t k = 0; k < 7; k++) {
            char name[24];
            std::snprintf(name, sizeof name, "BUTTON_COMMENT%d", kComment[k]);
            const char* s = host_.sys_text(name);
            bar_text_[k] = {};
            bar_text_[k].layout(s ? s : "");
        }
        bar_loaded_ = true;
    }
    for (int32_t i = 0; i < bar_n_; i++) {
        const BarHint& h = bar_[i];
        // 0x82179D38: the button (no A/B swap on the PC): Back B, the scores X, the rest A
        int32_t b = h.kind == 1 ? 1 : h.kind == 4 ? 2 : 0;
        int32_t tex = kButtonTex + b, tw = bar_size_[b] > 0 ? bar_size_[b] : 32;
        float px = 640.0f + kPicX[h.x], py = 360.0f + kPicY[h.y];
        int32_t sz = 0x20;   // (the picture's own texels, drawn 32 across; the sprite is placed by its middle, the text by its top)
        d.push(builder::kSprite, {tex, 0, 0, tw, tw, int32_t(px), int32_t(py) + 14, 0, sz, sz, 0, 0, 2, 2, 0});
        for (const FontQuad& q : bar_text_[h.kind].quads)   // 0x8215C110
            d.push(builder::kFontQuad, {fbits(kTextX[h.x] + q.x), fbits(kTextY[h.y] + q.y), fbits(q.w), fbits(q.h), fbits(q.u0),
                                        fbits(q.v0), fbits(q.uw), fbits(q.vh), int32_t(0xFFFFFFFFu)});
    }
}

}  // namespace game
