// The menus' shared drawing (0x82184600..0x82186000): the title, the panels' outlines, the items'
// labels, the fades at the top and bottom.
#pragma once
#include "game/draw.h"
#include "game/menu_widget.h"
#include "game/text.h"
#include <cstdint>

namespace game {

// 0x821846D8: the title name[index] (bitmap font 2, centred) and its double line, offset by (x, y)
void menu_title(DrawList& d, const TextSource& tx, int32_t x, int32_t y, const char* name, int32_t index);
// 0x82185AD8: the grey line down the left and the panels' outlines words [from, to) of set 0 / 1
void menu_panels(DrawList& d, int32_t x, int32_t y, int32_t from, int32_t to, int32_t set);
// 0x821847A0: items [from, to)'s labels name[order ? order[i] : i] in the menu font (1, or 0 when 26
// characters or longer); the cursor's lifted 19
void menu_labels(DrawList& d, const TextSource& tx, const std::vector<MenuItem>& items, int32_t x, int32_t y,
                 int32_t from, int32_t to, const char* name, int32_t cursor, const int32_t* order);
// 0x82184AD0 ("%d-%d": list, i + 1) / 0x82184A00 ("%02d": i + 1): items [from, to)'s numbers in the menu
// font 1; the cursor's lifted 19. list < 0: the second form
void menu_numbers(DrawList& d, const std::vector<MenuItem>& items, int32_t x, int32_t y, int32_t from, int32_t to,
                  int32_t list, int32_t cursor);
// 0x82184FC8: the black fades at the bottom and the top
void menu_fades(DrawList& d);

}  // namespace game
