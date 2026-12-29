// The system font (the game's own "FontSprite" text, not XUI's): text.bin's mixed-case, UTF-8 strings
// (the help line, the button prompts, the unlock messages) drawn from a 2048x3392 atlas of 32x32 cells
// (systemfont.bin's systemfont.crp, XOR 0xF1). 0x8215ACB0 finds a character's cell, 0x8215AE78 its
// texture box and width, 0x8215C9D0 lays a string out.
#pragma once
#include <cstdint>
#include <vector>

namespace game {

// 0x8215AA40: the UTF-8 character at s as a big-endian word of its bytes ("A" = 0x41000000)
uint32_t utf8_word(const char* s);
// 0x8215A988: its length in bytes
int32_t utf8_len(const char* s);
// 0x8215A918: the characters in s
int32_t utf8_count(const char* s);

// 0x8215ACB0: the cell of the character at s (-1 none); scale = its width's scale (0.5 for the
// half-width ones)
int32_t font_cell(const char* s, float& scale);

struct FontGlyph {
    int32_t cell = -1;          // -1: none (a line feed)
    float u0 = 0, v0 = 0, uw = 0, vh = 0;   // the atlas box (0..1)
    bool drawn = false;         // (cell 0, the wide space, is not drawn)
    int32_t advance = 0;        // the width given (the size) cut to the glyph's, times the scale
};
// 0x8215AE78: size = the text's size (its advance before the cut)
FontGlyph font_glyph(const char* s, int32_t size);

struct FontQuad { float x, y, w, h, u0, v0, uw, vh; };
struct FontText {
    int32_t size = 0x1C, spacing = 2, line_gap = 0;   // +0x20, +0x24, +0x2C
    bool escapes = false;                              // +0x30: "\" a new line, {...} hidden
    std::vector<FontQuad> quads;
    float width = 0;                                   // +0x28: the widest line
    // 0x8215C9D0: s from (0, 0), the quads at their top-left corners
    void layout(const char* s);
};

}  // namespace game
