// The menus' font (texture 12's second alphabet), three sizes: the renderer's 0x821A4B38 draws one
// character from the tables at 0x82027D7C..; 0x821A50C0 (font 0), 0x821A5020 (font 1) and 0x821A4F80
// (font 2) draw strings, a fixed step a character (a space a shorter one).
#pragma once
#include "game/draw.h"
#include <cstdint>

namespace game {

// 0x821A4B38: character c of font f at (x, y); depth and flag go to the sprite; skip: nothing drawn
void menu_glyph(DrawList& d, char c, int32_t font, int32_t x, int32_t y, int32_t depth, int32_t flag, int32_t skip);
// 0x821A50C0 / 0x821A5020 / 0x821A4F80
void menu_text(DrawList& d, const char* s, int32_t font, int32_t x, int32_t y, int32_t depth, int32_t flag, int32_t skip);

}  // namespace game
