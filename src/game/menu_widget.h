// The menus' button list (the class 0x821A0EC8, vtable 0x82027D10; the menus' subclass 0x82187130,
// vtable 0x82025CC0, adds the pad and the neighbour tables). Items are 0x2C bytes in the original:
// {x, y, w, h, select (+0x10), confirm (+0x14), type byte (+0x18: 1 a button, 2 a dot), flag byte (+0x19)}.
// Confirming grows a box round the button for 9 frames, then calls the list's done function.
//
// The callbacks are the original's function addresses; the menus' code answers them (MenuCalls), so the
// bench can stub them.
#pragma once
#include "game/draw.h"
#include <cstdint>
#include <vector>

namespace game {

struct MenuItem {
    int32_t x = 0, y = 0, w = 0, h = 0;
    uint32_t select = 0, confirm = 0;   // select (items, index); confirm (items, index) -> nonzero: confirmed
    uint8_t type = 0, flag = 0;
    int32_t w1C = 0, w20 = 0, w24 = 0, w28 = 0;   // +0x1C.. (the stage list: the gene, the kind, 1 a stage / 3 a gene, the side)
};

struct MenuCalls {
    virtual ~MenuCalls() = default;
    virtual int32_t call(uint32_t fn, uint32_t a, int32_t b) = 0;
};

// the pad's words the menus read (the pad object's +0x18 pressed, +0x1C auto-repeat)
struct MenuPad { uint32_t pressed = 0, repeat = 0, held = 0; };

struct MenuWidget {
    float fx = 0.0f, fy = 0.0f;        // +0x08, +0x0C: the list's offset
    int32_t cursor = -1;               // +0x10
    int32_t count = 0;                 // +0x14
    int32_t blink = -1;                // +0x18: frames of the "moved" picture
    int32_t confirm = -1;              // +0x1C: < 0 idle, else frames since confirming
    int32_t grow = 0;                  // +0x20
    int32_t box_w = 0, box_h = 0;      // +0x24, +0x28
    int32_t base_w = 0, base_h = 0;    // +0x2C, +0x30
    uint32_t done = 0, cancel = 0;     // +0x34 (0, cursor), +0x38 (0, cursor)
    std::vector<MenuItem>* items = nullptr;   // +0x3C
    uint32_t items_addr = 0;           // (the original's table address, passed to the callbacks)
    const int32_t* nav[4] = {};        // +0x40 up, +0x44 down, +0x48 right, +0x4C left: cursor -> item (-1 none)

    void reset();                                                       // 0x821A07E8 (vtable +4)
    // 0x821872B0 (vtable +8): the neighbour tables cleared, then 0x821A0F80
    void init(std::vector<MenuItem>* list, uint32_t addr, int32_t n, int32_t w, int32_t h, uint32_t done_fn,
              uint32_t cancel_fn, int32_t start);
    void set_nav(const int32_t* up, const int32_t* down, const int32_t* right, const int32_t* left);   // 0x82187118
    void set_cursor(int32_t c);                                         // 0x821A0860
    void stop_confirm();                                                // 0x821A0F58
    void update(const MenuPad& pad, MenuCalls& calls);                  // 0x82187370 (vtable +0xC)
    void animate(MenuCalls& calls);                                     // 0x821A0890
    // 0x821A0A38: frames = the game object's frame count (0x8256D7DC)
    void draw(DrawList& d, int32_t frames);

    bool check_cancel(const MenuPad& pad, MenuCalls& calls);            // 0x82187008
    int32_t neighbour(const MenuPad& pad) const;                        // 0x821871E0
    bool check_move(const MenuPad& pad, MenuCalls& calls);              // 0x821872F0
    bool check_confirm(const MenuPad& pad, MenuCalls& calls);           // 0x82187080
};

}  // namespace game
