#include "game/menu_font.h"
#include "game/hit_tables.h"
#include <cstring>

namespace game {

namespace {
int32_t W(uint32_t a) { return hit_tables::at(a); }
int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t mul(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }
}  // namespace

void menu_glyph(DrawList& d, char ch, int32_t font, int32_t x, int32_t y, int32_t depth, int32_t flag, int32_t skip) {
    int32_t c = int8_t(ch);
    uint32_t f = uint32_t(font) * 4;   // (the per-font words)
    auto F = [&](uint32_t base) { return W(base + f); };
    int32_t w = F(0x82027DFC), h = F(0x82027E0C), u = 0, v = 0, dy = 0;
    bool add_dy = true;
    if (c < '!' || c > '/') {
        if (c > '/' && c < ':') {
            u = add(add(mul(F(0x82027DDC), c - '0'), F(0x82027D7C)), F(0x82027DBC));
            v = add(F(0x82027D8C), F(0x82027DCC));
            y = add(F(0x82027F5C), y);
            add_dy = false;
        } else if (c < '<' || c > '?') {
            if (c < 'A' || c > 'Z') {
                if (c < '[' || c > '^') {
                    if (c < 'a' || c > '{') return;
                    w = F(0x82027E7C), h = F(0x82027E8C);
                    u = add(add(mul(F(0x82027E5C), (c - 'a') % 10), F(0x82027E1C)), F(0x82027E3C));
                    v = add(add(mul(F(0x82027E6C), (c - 'a') / 10), F(0x82027E2C)), F(0x82027E4C));
                    add_dy = false;
                } else {
                    uint32_t i = uint32_t(add(int32_t(f), c - 0x5B)) * 4;
                    u = add(W(0x8202801C + i), F(0x82027DBC));
                    v = add(W(0x8202804C + i), F(0x82027DCC));
                    dy = F(0x82027F5C);
                }
            } else {
                u = add(add(mul(F(0x82027DDC), (c - 'A') % 10), F(0x82027D9C)), F(0x82027DBC));
                v = add(add(mul(F(0x82027DEC), (c - 'A') / 10), F(0x82027DAC)), F(0x82027DCC));
                dy = F(0x82027F5C);
            }
        } else if (c == '?') {
            static constexpr int32_t kQ[8] = {0x1FB, 0x292, 0x28D, 0x28B, 0x38, 0x99, 0x136, 0x1E3};
            u = kQ[font & 7];
            v = font + 4 < 8 ? kQ[font + 4] : 0;
            dy = F(0x82027F5C);
        } else {
            uint32_t i = uint32_t(add(int32_t(f), c - 60)) * 4;
            u = add(W(0x8202807C + i), F(0x82027DBC));
            v = add(W(0x820280AC + i), F(0x82027DCC));
            dy = F(0x82027F5C);
        }
    } else if (c == '&') {
        u = W(0x820281D0 + f), w = F(0x82027E7C), v = W(0x82035218 + f), h = F(0x82027E8C);
        add_dy = false;
    } else if (c == '\'') {
        y = add(W(0x820281C0 + f), y);
        u = W(0x820281B0 + f), v = W(0x820281A0 + f), w = W(0x82028190 + f), h = W(0x82035198 + f);
        add_dy = false;
    } else if (c == '!') {
        y = add(F(0x82027F5C), y);
        u = W(0x82028170 + f), v = W(0x82028160 + f);
        add_dy = false;
    } else if (c == '"') {
        u = 0xB6, v = 0, w = 0xC, h = 10;
        dy = W(0x82028150 + f);
    } else {   // the other punctuation ('#'..'/', ',' with its own drop)
        uint32_t i = uint32_t(add(mul(font, 15), c - 0x21)) * 4;
        u = add(W(0x82027EA8 + i), F(0x82027DBC));
        v = add(W(0x82027F68 + i), F(0x82027DCC));
        dy = c == ',' ? W(0x82028180 + f) : F(0x82027F5C);
    }
    if (add_dy) y = add(dy, y);
    if (uint8_t(skip) != 0) return;
    d.sprite(2, {12, u, v, add(w, u), add(h, v), add(w / 2, x), add(h / 2, y)}, {depth, w, h, 0, flag, 2}, 0);
}

void menu_text(DrawList& d, const char* s, int32_t font, int32_t x, int32_t y, int32_t depth, int32_t flag, int32_t skip) {
    static constexpr int32_t kStep[3] = {0x13, 0x1C, 0x27}, kSpace[3] = {0xF, 0x16, 0x21};
    for (size_t n = strlen(s); n != 0; n--, s++) {
        if (*s == ' ') x = add(x, kSpace[font]);
        else {
            menu_glyph(d, *s, font, x, y, depth, flag, skip);
            x = add(x, kStep[font]);
        }
    }
}

}  // namespace game
