// The game's drawing: a list of commands, as the original's renderer (the 0x821A3030 object) keeps
// them. The game's draw functions append commands through 13 builders (0x821A3F48 lines, 0x821A4018
// boxes, 0x821A1E68 ellipses, ...); the platform layer draws the list (the original's 0x821A5160 runs
// one command per type on the GPU).
//
// Each command keeps the builder's address and its arguments as passed (the renderer object of
// 0x821A1E68/1F40/2000 left out; byte arguments cut to 8 bits), so the bench can compare them with
// the original's builder calls one to one.
#pragma once
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace game {

struct DrawCmd {
    uint32_t builder = 0;
    std::vector<int32_t> a;
    bool operator==(const DrawCmd& o) const { return builder == o.builder && a == o.a; }
};

namespace builder {
constexpr uint32_t kEllipse = 0x821A1E68;   // cx, cy, z, w, h, a0, a1 (degrees), colour, list
constexpr uint32_t kB1F40 = 0x821A1F40;     // 6 arguments (type 9)
constexpr uint32_t kB2000 = 0x821A2000;     // 8 (type 13)
constexpr uint32_t kLine = 0x821A3F48;      // x0, y0, x1, y1, z, colour, list, flag (type 0)
constexpr uint32_t kBox = 0x821A4018;       // x0, y0, x1, y1, z, colour, list, flag (type 1)
constexpr uint32_t kRect = 0x821A40E8;      // 8 + a byte (type 2)
constexpr uint32_t kB41C0 = 0x821A41C0;     // 8 + a word + a byte (type 3)
constexpr uint32_t kB42A0 = 0x821A42A0;     // 9 (type 4)
constexpr uint32_t kB4378 = 0x821A4378;     // 12 (culled to the 1280x720 screen)
constexpr uint32_t kB44A0 = 0x821A44A0;     // 7 (type 8)
constexpr uint32_t kSprite = 0x821A4568;    // 14 + a byte (type 10)
// not a builder: 0x820E35F0 (on the renderer's +0x28) sets a word of its state (+0xC -> +0xC -> +0x14);
// boss 0x48 sets 0x11 while it comes in
constexpr uint32_t kStateWord = 0x820E35F0;
// the port's own: one system-font glyph (game/system_font.h) from texture 13, the atlas: x, y, w, h,
// u0, v0, uw, vh (floats, as their bits), the colour (A R G B, high byte first); the original makes
// these XUI elements
constexpr uint32_t kFontQuad = 0xF0000001;
}  // namespace builder

inline int32_t wadd(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }

inline int32_t fbits(float f) { int32_t i; static_assert(sizeof i == sizeof f, ""); __builtin_memcpy(&i, &f, 4); return i; }
inline float bitsf(int32_t i) { float f; __builtin_memcpy(&f, &i, 4); return f; }

struct DrawList {
    std::vector<DrawCmd> cmds;
    int32_t colour = 0;      // 0x82545C48: the colour of the small wrappers (0x821DD220 sets it, 0x821DD230 reads it)

    void push(uint32_t b, std::initializer_list<int32_t> args) { cmds.push_back({b, std::vector<int32_t>(args)}); }

    // the wrappers (0x821DCBD8.. 0x821DD240), in the current colour where they read it
    void state_word(int32_t v) { push(builder::kStateWord, {v}); }                   // 0x820E35F0
    void set_colour(int32_t c) { colour = c; }                                        // 0x821DD220
    void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, int32_t col, int32_t list, int32_t flag) {
        push(builder::kLine, {x0, y0, x1, y1, z, col, list, flag});
    }
    void wline(int32_t x0, int32_t y0, int32_t x1, int32_t y1) { line(x0, y0, x1, y1, 0, colour, 0, 0); }   // 0x821DD050
    void wbox(int32_t x, int32_t y, int32_t w, int32_t h) {                           // 0x821DD240
        push(builder::kBox, {x, y, wadd(x, w), wadd(y, h), 0, colour, 0, 0});
    }
    // rectangles (0x821A40E8 via 0x821DCCE0 mode 0 with a byte, 0x821DCD40 mode 1)
    void rect(const int32_t (&a)[7], int32_t mode, int32_t byte) {
        push(builder::kRect, {a[0], a[1], a[2], a[3], a[4], a[5], a[6], mode, byte & 0xFF});
    }
    // sprites (0x821A4568): 0x821DCD98 mode 0, 0x821DCE28 mode 1 (both with a byte), 0x821DCEB8 mode 2,
    // 0x821DCF40 mode 4, 0x821DCFC8 mode 5 (byte 0). The mode goes between the 5th and 6th stack word.
    void sprite(int32_t mode, const int32_t (&a)[7], const int32_t (&s)[6], int32_t byte) {
        push(builder::kSprite, {a[0], a[1], a[2], a[3], a[4], a[5], a[6], s[0], s[1], s[2], s[3], s[4], mode, s[5], byte & 0xFF});
    }
    // 0x821DCBD8 / 0x821DCC30: a line, flag 0 / 1; 0x821DCC88: a box
    void line7(const int32_t (&a)[7], int32_t flag) { push(builder::kLine, {a[0], a[1], a[2], a[3], a[4], a[5], a[6], flag}); }
    void box7(const int32_t (&a)[7]) { push(builder::kBox, {a[0], a[1], a[2], a[3], a[4], a[5], a[6], 0}); }
    // 0x821DD0A0: an ellipse in the box (x, y, w, h) from angle a0 to a1 (a circle: always 0..360)
    // 0x821DD0A0 (z 0) / 0x821DD160 (z given): an ellipse in the box; a circle is always whole
    void wellipse(int32_t x, int32_t y, int32_t w, int32_t h, int32_t a0, int32_t a1, int32_t z = 0) {
        if (w == h) a0 = 0, a1 = 360;
        push(builder::kEllipse, {wadd(x, w / 2), wadd(y, h / 2), z, w, h, a0, a1, colour, 0});
    }
    // 0x821A4890: a ring
    void ring(int32_t x, int32_t y, int32_t z, int32_t r, int32_t col, int32_t list) {
        push(builder::kB44A0, {x, y, z, r, col, list, 0});
    }
};

}  // namespace game
