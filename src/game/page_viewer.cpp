// The menus' sliding pages: see page_viewer.h.
#include "game/page_viewer.h"
#include <cstdio>

namespace game {

void PageViewer::init(const PageRecord* r, int32_t x0, int32_t y0, const int32_t* offs, int32_t start) {
    rec = r;
    page = start;
    offsets = offs;
    yoff = 0.0f;   // 0x8200087C
    x = x0, y = y0;
    delta = 0;
    pos = float(-(r->stride * start));
}

void PageViewer::update() {
    if (!rec->enabled) return;
    float p = pos;
    int32_t step = int32_t(float(-(rec->stride * page)) - p);
    if (offsets) step = int32_t(float(-offsets[page]) - p);
    delta = step;
    pos = p + float(step) * 0.16666667f;   // 0x8200C214
}

void PageViewer::draw(DrawList& d, const TextSource& tx, int32_t kind, const int32_t* difficulty_list) const {
    if (!rec->enabled) return;
    for (int32_t i = 0; i < rec->count; i++) {
        if (i < page - 2 || i > page + 2) continue;
        int32_t px = int32_t(float(double(rec->stride * i) + double(x)) + pos);
        int32_t py = int32_t(float(y) + yoff);
        const char* s = nullptr;
        char num[16];
        if (kind == 0) {
            std::snprintf(num, sizeof num, "%d", i + 1);
            s = num;
        } else if (kind == 1) {
            s = tx.get("STR_DIFFICULTY_LIST", difficulty_list[i]);   // 0x8218E5F8
        } else if (kind == 2) {
            s = tx.get("STR_STOCK_LIST", i);
        } else if (kind == 3) {
            s = tx.get("STR_ON_OFF", i);
        }
        if (s) draw_text(d, s, px, py, 0, 1, 0, -1, 0x2A00);   // (behind the masks)
    }
}

}  // namespace game
