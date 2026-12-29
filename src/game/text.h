// The bitmap-font text (texture 12): 0x82215EF0 turns a string into glyph numbers, 0x82214C00 lays the
// glyphs out in one of four fonts, each glyph a mode-2 sprite (0x822132A0 -> 0x821A4990 -> 0x821A4568).
#pragma once
#include "game/draw.h"
#include <cstdint>
#include <vector>

namespace game {

// The game's text: the Squirrel root table's arrays (from message.bin / text.bin), looked up by name and
// index. 0x8215CC58 gives the text object, 0x8215CD10 a string (root[name][index]), 0x8215CD18 its length.
struct TextSource {
    virtual ~TextSource() = default;
    virtual const char* get(const char* name, int32_t index) const = 0;
    // 0x8215CD60: how many strings the name has
    virtual int32_t count(const char* name) const { int32_t n = 0; while (get(name, n)) n++; return n; }
};

// 0x82215EF0's character -> glyph: '0'-'9' 0-9, 'A'-'Z' 10-35, 'a'-'{' themselves (97-123), - / , . ! ' " & ?
// 36-44, a space 45, anything else 0.
int32_t glyph_of(char c);
std::vector<int32_t> glyphs_of(const char* s);

// 0x82214C00: n glyphs from (x, y); font 0-3 (sizes 14/20/28/30 wide); align 0 left, 1 centred, 2 right;
// gap < 0 keeps the font's own gap; flag goes to the sprite's s4 word.
void draw_glyphs(DrawList& d, const int32_t* g, int32_t n, int32_t x, int32_t y, int32_t font, int32_t align,
                 int32_t flag, int32_t gap, int32_t depth);
// 0x822132A0 with its own scales (x by sx / 256, y by sy / 256)
void glyph_scaled(DrawList& d, int32_t x, int32_t y, int32_t u, int32_t v, int32_t w, int32_t h, int32_t sx, int32_t sy,
                  int32_t flag, int32_t depth);
// 0x82215EF0: the same from a string
void draw_text(DrawList& d, const char* s, int32_t x, int32_t y, int32_t font, int32_t align, int32_t flag,
               int32_t gap, int32_t depth);
// 0x82216510: the string with its last cut_end and first cut_start characters blanked (the typing-in
// titles), at depth 100 and the font's own gap
void draw_text_cut(DrawList& d, const char* s, int32_t x, int32_t y, int32_t font, int32_t align, int32_t flag,
                   int32_t cut_end, int32_t cut_start);

}  // namespace game
