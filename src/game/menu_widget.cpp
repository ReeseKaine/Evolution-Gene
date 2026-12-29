#include "game/menu_widget.h"
#include <cmath>

namespace game {

namespace {
int32_t ftoi(float f) {   // fctiwz (saturating)
    if (std::isnan(f)) return INT32_MIN;
    if (f >= 2147483648.0f) return INT32_MAX;
    if (f < -2147483648.0f) return INT32_MIN;
    return int32_t(f);
}
int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t half(int32_t v) { return v / 2; }   // srawi 1, addze
}  // namespace

void MenuWidget::reset() {
    count = 0;
    cursor = -1;
    blink = -1;
    fx = 0.0f;
    confirm = -1;
    fy = 0.0f;
    grow = 0;
    box_w = box_h = 0;
    base_w = base_h = 0;
    done = 0;
    items = nullptr;
    items_addr = 0;
}

void MenuWidget::init(std::vector<MenuItem>* list, uint32_t addr, int32_t n, int32_t w, int32_t h, uint32_t done_fn,
                      uint32_t cancel_fn, int32_t start) {
    for (auto& p : nav) p = nullptr;
    items = list;
    items_addr = addr;
    base_w = w;
    count = n;
    base_h = h;
    cursor = start;
    blink = -1;
    confirm = -1;
    fx = 0.0f;
    grow = 0;
    fy = 0.0f;
    box_w = w;
    box_h = h;
    done = done_fn;
    cancel = cancel_fn;
    // (0x821A6F60 gives the list to the pointer input, which the pad menus don't use)
}

void MenuWidget::set_nav(const int32_t* up, const int32_t* down, const int32_t* right, const int32_t* left) {
    nav[0] = up, nav[1] = down, nav[2] = right, nav[3] = left;
}

void MenuWidget::set_cursor(int32_t c) {
    cursor = c;
    blink = -1;
    confirm = -1;
    grow = 0;
    box_w = base_w;
    box_h = base_h;
}

void MenuWidget::stop_confirm() {
    confirm = -1;
    grow = 0;
    box_w = base_w;
    box_h = base_h;
}

bool MenuWidget::check_cancel(const MenuPad& pad, MenuCalls& calls) {
    if (cancel == 0) return false;
    if (!(pad.pressed & 0x20)) return false;
    calls.call(cancel, 0, cursor);
    return true;
}

int32_t MenuWidget::neighbour(const MenuPad& pad) const {
    int32_t at = cursor, r = -1;
    uint32_t w = pad.repeat;
    const int32_t* t = nullptr;
    bool ud = true;
    if (w & 1) t = nav[0];
    else if (w & 2) t = nav[1];
    else ud = false;
    if (ud) {
        if (!t) r = -1;
        else {
            r = t[at];
            if (r != -1) at = r;
        }
    }
    if (w & 8) t = nav[2];
    else if (w & 4) t = nav[3];
    else return r;
    if (!t) return -1;
    return t[at];
}

bool MenuWidget::check_move(const MenuPad& pad, MenuCalls& calls) {
    int32_t i = neighbour(pad);
    if (i == -1) return false;
    uint32_t fn = (*items)[size_t(i)].select;
    if (fn) {
        calls.call(fn, items_addr, i);
        cursor = i;
        blink = 1;
    }
    return true;
}

bool MenuWidget::check_confirm(const MenuPad& pad, MenuCalls& calls) {
    if (!(pad.pressed & 0x10)) return false;
    blink = 1;
    uint32_t fn = (*items)[size_t(cursor)].confirm;
    if (fn && calls.call(fn, items_addr, cursor) != 0) confirm = 0;
    return true;
}

void MenuWidget::animate(MenuCalls& calls) {
    if (confirm < 0) return;
    confirm = add(confirm, 1);
    if (confirm < 2) return;
    box_h = add(box_h, 0x3C);
    box_w = add(box_w, 0xB4);
    grow = add(grow, 1);
    if (grow < 9) return;
    if (done) calls.call(done, 0, cursor);
}

void MenuWidget::update(const MenuPad& pad, MenuCalls& calls) {
    if (confirm < 0) {
        if (check_cancel(pad, calls)) return;
        if (check_move(pad, calls)) return;
        if (check_confirm(pad, calls)) return;
    }
    animate(calls);
}

void MenuWidget::draw(DrawList& d, int32_t frames) {
    int32_t b = int32_t(uint32_t(frames % 2) * 72u);
    auto spr = [&](int32_t u0, int32_t v0, int32_t u1, int32_t v1, int32_t x, int32_t y, int32_t depth, int32_t size) {
        d.sprite(2, {3, u0, v0, u1, v1, x, y}, {depth, size, size, 0, 0, 2}, 0);
    };
    for (int32_t i = 0; i < count; i++) {
        const MenuItem& it = (*items)[size_t(i)];
        int32_t hw = half(it.w), hh = half(it.h);
        int32_t x = ftoi(float(it.x) + fx), y = ftoi(float(it.y) + fy);
        if (it.type == 0) continue;
        if (!(add(x, hw) > 0) || !(sub(x, hw) < 0x500) || !(add(y, hh) > 0) || !(sub(y, hh) < 0x2D0)) continue;
        if (it.type == 1) {
            if (i == cursor) {
                if (blink > 0) {
                    spr(799, 367, 829, 397, x, y, 1024, 30);
                    blink--;
                } else if (confirm > 1) {
                    const MenuItem& c = (*items)[size_t(cursor)];
                    int32_t cx = ftoi(float(c.x) + fx), cy = ftoi(float(c.y) + fy);
                    spr(367, 367, 397, 397, cx, cy, 1024, 30);
                    int32_t px = ftoi(float(c.x) + fx), py = ftoi(float(c.y) + fy);
                    int32_t l = sub(px, box_w), r = add(box_w, px), t = sub(py, box_h), bt = add(box_h, py);
                    d.line7({l, t, r, t, 100, 0xFFFFFF, 0}, 1);
                    d.line7({r, t, r, bt, 100, 0xFFFFFF, 0}, 1);
                    d.line7({r, bt, l, bt, 100, 0xFFFFFF, 0}, 1);
                    d.line7({l, bt, l, t, 100, 0xFFFFFF, 0}, 1);
                } else if (confirm <= 0) {
                    spr(add(b, 655), 367, add(b, 685), 397, x, y, 1024, 30);
                }
            } else if (it.flag == 0) {
                spr(439, 367, 469, 397, x, y, 2048, 30);
            } else {
                spr(add(b, 511), 367, add(b, 541), 397, x, y, 2048, 30);
            }
        } else if (it.type == 2) {
            if (i == cursor) {
                spr(432, 432, 452, 452, x, y, 1024, 10);
                if (blink > 0) blink--;
            } else {
                spr(396, 432, 416, 452, x, y, 2048, 10);
            }
        }
    }
}

}  // namespace game
