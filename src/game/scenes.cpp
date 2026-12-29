#include "game/scenes.h"
#include <cstring>

namespace game {

namespace {
// 0x82025804: the logo's texture box, then the copyright lines {x, y, font, align}; the lines' boxes'
// x (0x82025834) and y (0x8202583C) overlap it (the original indexes past the 2 lines when the text has more)
constexpr int32_t kTitle[24] = {16, 1032, 686, 1127, 658, 615, 0, 1, 658, 647, 0, 1, -10, -10, 624, 656,
                                4, 255, 255, 16777215, 8355711, 379, 0, -160};
constexpr int32_t kCharW = 18;   // 0x82025780
int32_t word(int32_t i) { return i >= 0 && i < 24 ? kTitle[i] : 0; }
}  // namespace

void draw_title_screen(DrawList& d, const TextSource& tx, int32_t frames) {
    const int32_t logo_w = kTitle[2] - kTitle[0], logo_h = kTitle[3] - kTitle[1];   // 0x82539B68, 0x82539B88
    d.sprite(2, {12, kTitle[0], kTitle[1], kTitle[2], kTitle[3], 640, 148}, {0, logo_w, logo_h, 0, 0, 2}, 0);
    if (frames % 30 < 15) draw_text(d, tx.get("STR_PRESS_ANY_BUTTON", 0), 640, 428, 1, 1, 0, -1, 100);
    d.rect({96, 596, 1183, 598, 0, 0xFFFFFF, 0}, 1, 0);
    int32_t n = tx.count("STR_COPYRIGHT");
    for (int32_t i = 0; uint32_t(i) < uint32_t(n); i++) {
        const char* s = tx.get("STR_COPYRIGHT", i);
        int32_t len = int32_t(strlen(s)), w = int32_t(uint32_t(kCharW) * uint32_t(len));
        int32_t x = int32_t(uint32_t(word(12 + i)) - uint32_t(w / 2) + uint32_t(word(4 + 4 * i)));
        // 0x822132A0: the box glyph (180, 36, 36 x 36), scale 256/256, depth 0
        d.push(builder::kSprite, {12, 180, 36, 216, 72, x, word(14 + i), 0, 36, 36, 0, 0, 2, 2, 0});
        draw_text(d, s, word(4 + 4 * i), word(5 + 4 * i), word(6 + 4 * i), word(7 + 4 * i), 0, -1, 100);
    }
    // (the trial version's banner, 0x821A4AE0 with the image 0x8256CFC0, is left out: the PC port is the full game)
}

}  // namespace game
