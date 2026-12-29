#include <cstdio>
#include "game/menu_draw.h"
#include "game/hit_tables.h"
#include "game/menu_font.h"
#include <cstring>

namespace game {

namespace {
int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
}  // namespace

void menu_title(DrawList& d, const TextSource& tx, int32_t x, int32_t y, const char* name, int32_t index) {
    draw_text(d, tx.get(name, index), add(x, 0x280), add(y, 0x36), 2, 1, 0, -1, 100);
    d.line(add(x, 0x61), add(y, 100), add(x, 0x4A0), add(y, 100), 0xA00, 0xFFFFFF, 0, 1);
    d.line(add(x, 0x61), add(y, 0x65), add(x, 0x4A0), add(y, 0x65), 0xA00, 0xFFFFFF, 0, 1);
}

void menu_panels(DrawList& d, int32_t x, int32_t y, int32_t from, int32_t to, int32_t set) {
    d.line(0x128, 0, 0x128, 0x2D0, 0xA00, 0x7F7F7F, 0, 1);
    if (!(from < to)) return;
    uint32_t n = (uint32_t(to - from - 1) >> 2) + 1;
    uint32_t base = set == 0 ? 0x820255E0u : 0x820256E0u;
    for (uint32_t j = 0, k = uint32_t(from) * 4; j < n; j++, k += 16) {
        auto W = [&](uint32_t o) { return set == 0 || set == 1 ? hit_tables::at(base + k + o) : 0; };
        d.line(add(W(0), x), add(W(4), y), add(W(8), x), add(W(12), y), 0xA00, 0x7F7F7F, 0, 1);
    }
}

void menu_labels(DrawList& d, const TextSource& tx, const std::vector<MenuItem>& items, int32_t x, int32_t y,
                 int32_t from, int32_t to, const char* name, int32_t cursor, const int32_t* order) {
    for (int32_t i = from; i < to; i++) {
        const MenuItem& it = items[size_t(i)];
        int32_t iy = add(it.y, y);
        if (!(add(iy, 4) > 0) || !(iy < 720)) continue;
        int32_t lift = cursor == i ? 19 : 0;
        int32_t k = order ? order[i] : i;
        const char* s = tx.get(name, k);
        int32_t lx = add(add(it.x, x), 38), ly = add(sub(it.y, lift), y);
        if (int32_t(strlen(s)) < 26) menu_text(d, s, 1, lx, add(ly, -22), 0x300, 0, 0);
        else menu_text(d, s, 0, lx, add(ly, -15), 0x300, 0, 0);
    }
}

void menu_numbers(DrawList& d, const std::vector<MenuItem>& items, int32_t x, int32_t y, int32_t from, int32_t to,
                  int32_t list, int32_t cursor) {
    for (int32_t i = from; i < to; i++) {
        const MenuItem& it = items[size_t(i)];
        if (!(int64_t(it.y) + y + 4 > 0) || !(add(it.y, y) < 720)) continue;
        int32_t lift = cursor == i ? 19 : 0;
        char b[32];
        if (list >= 0) snprintf(b, sizeof b, "%d-%d", list, i + 1);
        else snprintf(b, sizeof b, "%02d", i + 1);
        menu_text(d, b, 1, add(add(it.x, x), 38), add(add(sub(it.y, lift), y), -22), 0x300, 0, 0);
    }
}

void menu_fades(DrawList& d) {
    d.push(builder::kB41C0, {0, 0x2B2, 0x500, 0x2D0, 0x200, 0, 0xFF, 4, 1, 0});
    d.push(builder::kB41C0, {0, 0, 0x500, 0x1E, 0x200, 0xFF, 0, 4, 1, 0});
}

}  // namespace game
