// The bitmap-font text (see text.h).
#include "game/text.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include <string>

namespace game {

using core::add;
using core::mul;

namespace {

struct Font {
    int32_t digit_u, lower_v, lower_u, lower_du, lower_dv, width, lower_col, gap, lower_row, cell, lower_w, digit_v, lower_h;
};
// per font: the digits' / capitals' cells (8 or 16 x 2.25) from (digit_u, digit_v x 2.25); the small letters
// in rows of 10 from (lower_u + lower_du, lower_v + lower_dv)
constexpr Font kFonts[4] = {
    {0, 0, 360, 2, 2, 14, 18, 4, 24, 8, 15, 0, 22},
    {2, 63, 360, 9, 9, 20, 36, 6, 36, 16, 22, 32, 36},
    {1, 207, 357, 6, 9, 28, 36, 6, 42, 16, 33, 96, 45},
    {1, 356, 358, 5, 11, 30, 36, 6, 52, 16, 32, 160, 42},
};

int32_t ftoi(float v) {   // fctiwz
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return int32_t(v);
}

int32_t iabs(int32_t v) { return v < 0 ? int32_t(0u - uint32_t(v)) : v; }

// 0x822132A0: a glyph (u, v, w, h) of texture 12 at (x, y), scaled by 256/256
void glyph(DrawList& d, int32_t x, int32_t y, int32_t u, int32_t v, int32_t w, int32_t h, int32_t flag, int32_t depth) {
    int32_t sw = mul(iabs(w), 256) >> 8, sh = mul(iabs(h), 256) >> 8;
    d.push(builder::kSprite, {12, u, v, add(u, w), add(v, h), x, y, depth, sw, sh, 0, flag, 2, 2, 0});
}

}  // namespace

void glyph_scaled(DrawList& d, int32_t x, int32_t y, int32_t u, int32_t v, int32_t w, int32_t h, int32_t sx, int32_t sy,
                  int32_t flag, int32_t depth) {
    int32_t sw = mul(iabs(w), sx) >> 8, sh = mul(iabs(h), sy) >> 8;
    d.push(builder::kSprite, {12, u, v, add(u, w), add(v, h), x, y, depth, sw, sh, 0, flag, 2, 2, 0});
}

int32_t glyph_of(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return c - 55;
    if (c >= 'a' && c <= '{') return c;
    switch (c) {
    case '-': return 36;
    case '/': return 37;
    case ',': return 38;
    case '.': return 39;
    case '!': return 40;
    case '\'': return 41;
    case '"': return 42;
    case ' ': return 45;
    case '&': return 43;
    case '?': return 44;
    default: return 0;
    }
}

std::vector<int32_t> glyphs_of(const char* s) {
    std::vector<int32_t> g;
    for (; *s; s++) g.push_back(glyph_of(*s));
    return g;
}

void draw_glyphs(DrawList& d, const int32_t* g, int32_t n, int32_t x, int32_t y, int32_t font, int32_t align,
                 int32_t flag, int32_t gap_in, int32_t depth) {
    const Font& f = kFonts[font == 0 ? 0 : font == 1 ? 1 : font == 2 ? 2 : 3];
    int32_t cell = ftoi(float(f.cell) * 2.25f), digit_v = ftoi(float(f.digit_v) * 2.25f);
    int32_t gap = gap_in >= 0 ? gap_in : f.gap;
    if (align == 1) x = add(x, -(add(mul(f.width, n), mul(add(n, -1), gap)) / 2));
    else if (align == 2) x = add(add(x, -mul(add(n, -1), gap)), -mul(f.width, n));
    int32_t half = f.width / 2, y0 = add(half, y);
    x = add(half, x);
    auto t = [&](uint32_t base) { return hit_tables::at(base + 4 * uint32_t(font)); };
    for (int32_t i = 0; i < n; i++, x = add(x, add(gap, f.width))) {
        int32_t c = g[i], yy = y0;
        if (c == 45) continue;   // a space
        if (c == 38) yy = add(t(0x820351D8u), yy);   // ','
        if (c >= 97 && c <= 123) {   // the small letters
            int32_t k = c - 97;
            glyph(d, x, yy, add(add(mul(k % 10, f.lower_col), f.lower_du), f.lower_u),
                  add(add(mul(k / 10, f.lower_row), f.lower_dv), f.lower_v), f.lower_w, f.lower_h, flag, depth);
        } else if (c == 43) glyph(d, x, yy, t(0x820351E8u), t(0x82035218u), cell, f.lower_h, flag, depth);   // &
        else if (c == 44) glyph(d, x, yy, t(0x820351F8u), t(0x82035218u), cell, f.lower_h, flag, depth);     // ?
        else if (c == 41)                                                                                     // '
            glyph(d, x, add(yy, -t(0x82035188u)), t(0x820351B8u), t(0x820351A8u), t(0x82028190u), t(0x82035198u), flag, depth);
        else if (c == 40) glyph(d, x, yy, t(0x820351C8u), t(0x82035218u), cell, f.lower_h, flag, depth);     // !
        else if (c == 42) glyph(d, x, add(t(0x82035208u), yy), 182, 0, 10, 20, flag, depth);                 // "
        else {   // digits, capitals, - / , .
            if (font == 0 || font == 2) yy = add(yy, 2);
            else if (font != 1) yy = add(yy, 6);
            glyph(d, x, yy, add(mul(c % 10, cell), f.digit_u), add(mul(c / 10, cell), digit_v), cell, cell, flag, depth);
        }
    }
}

void draw_text(DrawList& d, const char* s, int32_t x, int32_t y, int32_t font, int32_t align, int32_t flag,
               int32_t gap, int32_t depth) {
    std::vector<int32_t> g = glyphs_of(s);
    draw_glyphs(d, g.data(), int32_t(g.size()), x, y, font, align, flag, gap, depth);
}

void draw_text_cut(DrawList& d, const char* s, int32_t x, int32_t y, int32_t font, int32_t align, int32_t flag,
                   int32_t cut_end, int32_t cut_start) {
    std::string b = s;
    for (int32_t i = 0; i < cut_end && i < int32_t(b.size()); i++) b[b.size() - 1 - size_t(i)] = ' ';
    for (int32_t i = 0; i < cut_start && i < int32_t(b.size()); i++) b[size_t(i)] = ' ';
    draw_text(d, b.c_str(), x, y, font, align, flag, -1, 100);
}

}  // namespace game
