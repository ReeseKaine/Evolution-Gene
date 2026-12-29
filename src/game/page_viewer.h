// The menus' sliding pages (the settings' choices, the help pages): a row of pages that eases to the
// current one. Decompiled from the Xbox program: 0x821A5ED8 init, 0x821A5F28 update, 0x821A6148 the
// last page, 0x821A6158 the settings' kinds of page drawn. (The original also follows a pointer's drag,
// +0x18; no Xbox pad has one, so the port leaves it out.)
#pragma once
#include <cstdint>
#include "game/draw.h"
#include "game/text.h"

namespace game {

// the record a viewer shows (0x2C bytes in the original)
struct PageRecord {
    int32_t x = 0, y = 0, w = 0, h = 0;
    bool enabled = true;   // +0x18
    int32_t count = 0;     // +0x1C pages
    int32_t stride = 0;    // +0x20 a page's width
};

struct PageViewer {
    int32_t x = 0, y = 0;          // +8, +0xC
    float pos = 0, yoff = 0;       // +0x10, +0x14
    int32_t page = 0;              // +0x1C
    const PageRecord* rec = nullptr;   // +0x20
    const int32_t* offsets = nullptr;  // +0x24 (each page's x; none: page x stride)
    int32_t delta = 0;             // +0x28 the last step's distance (its sign: the way it moves)

    void init(const PageRecord* r, int32_t x0, int32_t y0, const int32_t* offs, int32_t start);   // 0x821A5ED8
    void update();                                                                               // 0x821A5F28
    int32_t last() const { return rec->count - 1; }                                              // 0x821A6148
    // 0x821A6158: kind 0 the numbers 1.., 1 STR_DIFFICULTY_LIST by the list, 2 STR_STOCK_LIST,
    // 3 STR_ON_OFF; the pages within 2 of the current one
    void draw(DrawList& d, const TextSource& tx, int32_t kind, const int32_t* difficulty_list) const;
};

}  // namespace game
