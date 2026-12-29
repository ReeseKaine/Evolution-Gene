#include "game/system_font.h"
#include "game/hit_tables.h"
#include <algorithm>
#include <unordered_map>

namespace game {

namespace {
constexpr uint32_t kGlyphs = 0x8200E508, kFallbackKana = 0x820220A0, kFallbackAscii = 0x820221F8;
constexpr int32_t kCount = 6732;   // 0x82022098
int32_t word(uint32_t a) { return hit_tables::at(a); }

// 0x8215BC80 sorts pointers to the 6732 glyphs by their code; 0x8215B608 finds a code's first
const std::unordered_map<uint32_t, int32_t>& code_map() {
    static const std::unordered_map<uint32_t, int32_t> m = [] {
        std::unordered_map<uint32_t, int32_t> r;
        for (int32_t g = kCount - 1; g >= 0; g--) r[uint32_t(word(kGlyphs + 12 * uint32_t(g)))] = g;   // (code 0, the only twice, is never asked for)
        return r;
    }();
    return m;
}
}  // namespace

namespace {
// the leading one bits of a byte >= 0x80 (the original's shift loop)
int32_t lead(uint32_t b) {
    int32_t n = 0;
    uint32_t t;
    do { t = b << 1; b = t & 0xFE; n++; } while (t & 0x80);
    return n;
}
}  // namespace

uint32_t utf8_word(const char* s) {
    uint32_t b = uint8_t(*s);
    int32_t n = b < 0x80 ? 1 : lead(b);
    uint32_t w = 0;
    for (int32_t i = 0, sh = 24; i < n; i++, sh -= 8) {   // (slw: a shift of 32-63 gives 0)
        uint32_t k = uint32_t(sh) & 0x3F;
        if (k < 32) w |= uint32_t(uint8_t(s[i])) << k;
    }
    return w;
}

int32_t utf8_len(const char* s) {
    uint32_t b = uint8_t(*s);
    return b < 0x80 ? 1 : lead(b);
}

int32_t utf8_count(const char* s) {
    uint32_t len = 0;
    while (s[len]) len++;
    if (len == 0) return 0;
    int32_t n = 0;
    uint32_t i = 0;
    do {
        uint32_t b = uint8_t(s[i]);
        n++;
        i += b < 0x80 ? 1u : uint32_t(lead(b));
    } while (i < len);
    return n;
}

int32_t font_cell(const char* s, float& scale) {
    uint32_t c = utf8_word(s);
    scale = 1.0f;
    int32_t g;
    if (c >= 0x30000000 && c <= 0x39000000) g = int32_t((c - 0x30000000) >> 24) + 0x5A, scale = 0.5f;
    else if (c >= 0x41000000 && c <= 0x5A000000) g = int32_t((c - 0x41000000) >> 24) + 100, scale = 0.5f;
    else if (c >= 0x61000000 && c <= 0x7A000000) g = int32_t((c - 0x61000000) >> 24) + 0x7E, scale = 0.5f;
    else {
        auto it = code_map().find(c);
        g = it == code_map().end() ? -1 : it->second;
        if (g < 0) {
            for (int32_t k = 0; k < 0x49; k++)
                if (c == uint32_t(word(kFallbackAscii + 4 * uint32_t(k)))) { scale = 0.5f; g = k; break; }
        }
        if (g < 0) {
            for (int32_t k = 0; k < 0x55; k++) {
                if (c != uint32_t(word(kFallbackKana + 4 * uint32_t(k)))) continue;
                uint32_t next = utf8_word(s + utf8_len(s));
                int32_t idx = k;
                if (k == 5) {
                    if (next == 0xEFBE9E) idx = 0x13E;
                    else if (next == 0xEFBE9F) idx += 2;
                } else if (next == 0xEFBE9E) idx += 1;
                else if (next == 0xEFBE9F) idx += 2;
                g = idx + 0xEB;
                break;
            }
        }
        if (g < 0) return -1;
    }
    if (g > 0x1A13 && g != 0xD09) scale = 0.5f;
    return g;
}

FontGlyph font_glyph(const char* s, int32_t size) {
    FontGlyph r;
    float scale = 1.0f;
    int32_t g = font_cell(s, scale);
    r.uw = 0.015625f;
    r.vh = 0.009433962404727936f;
    if (g == -1) {
        if (*s == '\n') { r.cell = -1; r.advance = 0; return r; }
        g = 0x4F;
    }
    r.cell = g;
    int32_t row = g / 64;
    uint32_t e = kGlyphs + 12 * uint32_t(g);
    uint32_t w = uint32_t(word(e + 4));
    r.v0 = float(row * 32) * 0.000294811325147748f;
    r.u0 = float(int32_t(uint32_t((g - row * 64) * 32) + uint32_t(word(e + 8)))) * 0.00048828125f;
    r.uw = float(w) * 0.00048828125f;
    r.drawn = g != 0;
    uint32_t in = uint32_t(size), cut = in > w ? in - w : 0;
    r.advance = int32_t(float(int32_t(in - cut)) * scale);
    return r;
}

void FontText::layout(const char* s) {
    quads.clear();
    width = 0.0f;
    float x0 = 0.0f, x = 0.0f, y = 0.0f;
    bool hidden = false;
    while (*s) {
        FontGlyph gl = font_glyph(s, size);
        if (escapes && *s == '\\') {
            y = float(line_gap + size) + y;
            x = x0;
            s += utf8_len(s);
            if (!(width > x)) width = x;
            if (!*s) break;   // (a "\\" at the end: the original reads on past the end; as if zeros followed)
        } else if (escapes && *s == '{') {
            hidden = true;
        } else if (escapes && *s == '}') {
            hidden = false;
        } else {
            if (gl.drawn && !hidden) quads.push_back({x, y, float(gl.advance), float(size), gl.u0, gl.v0, gl.uw, gl.vh});
            if (gl.cell >= 0) x = float(spacing + gl.advance) + x;
            if (!(width > x)) width = x;
        }
        s += utf8_len(s);
    }
}

}  // namespace game
