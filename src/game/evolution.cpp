#include "game/evolution.h"
#include "game/hit_tables.h"
#include "game/text.h"
#include <cmath>
#include <cstring>

namespace game {

namespace {
int32_t fi(double f) {
    if (f != f) return INT32_MIN;
    if (f >= 2147483647.0) return INT32_MAX;
    if (f <= -2147483648.0) return INT32_MIN;
    return int32_t(f);
}
int32_t iabs(int32_t v) { int32_t s = v >> 31; return (v ^ s) - s; }
int8_t sb(const GameObj& g, uint32_t o) { return int8_t(g.u8(o)); }
float ftab(uint32_t a) { uint32_t u = uint32_t(hit_tables::at(a)); float f; memcpy(&f, &u, 4); return f; }
float gf(const GameObj& g, uint32_t o) { uint32_t u = g.u32(o); float f; memcpy(&f, &u, 4); return f; }
void sf(GameObj& g, uint32_t o, float f) { uint32_t u; memcpy(&u, &f, 4); g.set32(o, int32_t(u)); }
constexpr uint32_t kOffX = 0x82023D3C, kOffY = 0x82023D4C, kOff2X = 0x82023D5C, kOff2Y = 0x82023D6C, kVX = 0x82023D7C,
                   kVY = 0x82023D8C, kV2X = 0x82023D9C, kV2Y = 0x82023DAC, kTime = 0x82023DBC, kTime2 = 0x82023DCC;
}  // namespace

void gene_sides(const GameObj& g, GeneSides& s) {
    for (int32_t i = 0; i < 31; i++) s.at(GeneSides::kL, i) = 0, s.at(GeneSides::kR, i) = 0;
    for (int32_t grp = 0; grp < 0xE1; grp += 0x2D)
        for (int32_t j = 0; j < 9; j++) s.at(GeneSides::kXR, grp + j) = 0, s.at(GeneSides::kXL, grp + j) = 0;
    for (int32_t i = 0; i < 99; i++) s.at(GeneSides::kCL, i) = 0, s.at(GeneSides::kCR, i) = 0;
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        if (g.u8(kGeneOn + u) == 0) continue;
        int32_t set = sb(g, kGeneSet + u), p = sb(g, kGeneParent + u), side = sb(g, kGeneSide + u);
        uint32_t L, R;
        int32_t i = p;
        if (set == 0) L = GeneSides::kL, R = GeneSides::kR;
        else if (set >= 1 && set <= 5) L = GeneSides::kXL, R = GeneSides::kXR, i = (set - 1) * 0x2D + p;
        else if (set == 6) L = GeneSides::kCL, R = GeneSides::kCR;
        else continue;
        if (s.at(R, i) < side) s.at(R, i) = side;
        if (s.at(L, i) < -side) s.at(L, i) = -side;
    }
}

void gene_place(GameObj& g, const GeneSides& s, int32_t set, int32_t gene, int32_t parent, const Rand& rand) {
    int8_t side = 0;
    uint32_t L = 0, R = 0;
    int32_t i = parent;
    bool go = true;
    if (set == 0) L = GeneSides::kL, R = GeneSides::kR;
    else if (set > 0 && set < 6) {
        static const int32_t kFirst[5] = {0x1F, 0x28, 0x31, 0x3A, 0x43};
        parent -= kFirst[set - 1];
        i = (set - 1) * 0x2D + parent;
        L = GeneSides::kXL, R = GeneSides::kXR;
    } else if (set == 6) {
        parent -= 0x4C;
        i = parent;
        L = GeneSides::kCL, R = GeneSides::kCR;
    } else go = false;
    if (go) {
        int32_t l = s.at(L, i), r = s.at(R, i);
        if (r <= l) {
            if (r < l) side = int8_t(r + 1);
            else if (uint32_t(rand()) % 2u == 0) side = int8_t(s.at(R, i) + 1);   // (0x82213138(2))
            else side = int8_t(-1 - s.at(L, i));
        } else side = int8_t(-1 - l);
    }
    g.set8(kGeneSide + uint32_t(gene), uint8_t(side));
    g.set8(kGeneParent + uint32_t(gene), uint8_t(parent));
    g.set8(kGeneSet + uint32_t(gene), uint8_t(set));
}

int32_t evolve_check(GameObj& g, const GeneSides& s, int32_t kind, const Rand& rand, const std::function<void()>& apply) {
    int32_t gene = -1;
    if (kind == 9) {
        int32_t st = g.i32(0x968);
        static const int32_t kStage[5] = {6, 0xC, 0x12, 0x18, 0x1E};
        for (int32_t k = 0; k < 5 && gene == -1; k++)
            if (g.u8(0x1B6E + uint32_t(k)) == 0 && st == kStage[k]) gene = 0x36 + k;
        if (gene == -1) {
            bool all = false;
            if (g.u8(0x1B73) == 0) {
                all = true;
                for (int32_t i = 0x1F; i < 0x2E; i++) {
                    if (i == 0x25) i = 0x28;
                    if (g.i32(uint32_t(i) * 0x18 + 0xADC) == 0) { all = false; break; }
                }
            }
            if (all) gene = 0x3B;
            else {
                if (g.u8(0x1B74) != 0 || st != 0xAE) return -1;
                for (int32_t i = 0; i < 0xAF - 0x4C; i++)
                    if (g.i32(0x11FC + uint32_t(i) * 0x18) == 0) return -1;
                gene = 0x3C;
            }
        }
        g.set32(0x1DEC, gene);
        g.set8(0x1B38 + uint32_t(gene), 1);
        gene_place(g, s, g.i32(0x970), gene, g.i32(0x968), rand);
        return gene;
    }
    uint32_t level = g.u32(0x9A0);
    if (level >= 0x36 || int64_t(hit_tables::at(0x8202B3C0u + 4 * level)) > g.i64(0x9A8)) return -1;
    gene = hit_tables::at(0x8202B2E8u + 4 * level);
    g.set32(0x1DEC, gene);
    if (gene < 0 || 0xB < gene) {
        int32_t set = g.i32(0x970), parent;
        if (set == 7) {
            parent = g.i32(0x978);
            set = g.i32(0x974) != -1 ? g.i32(0x974) : 0;
            if (parent == -1) parent = g.i32(0x9B4);
        } else parent = g.i32(0x968);
        gene_place(g, s, set, gene, parent, rand);
    }
    g.set8(0x1B38 + uint32_t(gene), 1);
    if (apply) apply();
    g.set64(0x9A8, 0);
    g.set32(0x9A0, g.i32(0x9A0) + 1);
    return gene;
}

void draw_banner(DrawList& d, const TextSource& tx, int32_t f) {
    d.rect({0, 0, 0x1AB, 0xF0, 0x7800, 0xFFFFFF, 0}, 0, 0);
    if (!(0 < f && 1 < f)) return;
    const char* s = tx.get("STR_EVOLUTION", 0);
    if (!s) s = "";
    if (f < 0x26) {
        int32_t n = int32_t(strlen(s));
        int32_t x = 0x28F - ((n * 0x6C - 0x4E) >> 1);
        int32_t L = 6;
        for (int32_t i = 0; i < n; i++, x += 0x6C, L += 4) {
            int32_t c = int8_t(s[i]);
            int32_t u, v, w, h;
            bool lower = !(c < 'a' || '{' < c);
            if (!lower) {
                int32_t k = c - 0x37;
                u = (k - (k / 10) * 10) * 0x24 + 1, v = (k / 10 + 10) * 0x24, w = 0x24, h = 0x24;
            } else {
                int32_t k = c - 0x61;
                u = (k - (k / 10) * 10) * 0x24 + 0x16B, v = (k / 10) * 0x34 + 0x16F, w = 0x20, h = 0x2A;
            }
            int32_t y = lower ? 0x177 : 0x17D;
            if (L - 4 < f) {
                if (f < L) {
                    int32_t t = ((f - L) + 4) * 8;
                    glyph_scaled(d, t + x + 0x1D6, y, u + t, v, 1, h, 0x3C000, 0x100, 3, 0);
                    glyph_scaled(d, x, y, u, v, t, h, 0x100, 0x100, 3, 10);
                } else if (5 < f) {
                    glyph_scaled(d, x, y, u, v, w, h, 0x100, 0x100, 3, 10);
                }
            }
        }
        if (f & 1) d.rect({0, 0, 0x1AB, 0xF0, 0, 0x808080, 2}, 0, 0);
    } else if (f < 0x62) {
        draw_text(d, s, 0x280, 0x168, 3, 1, 3, 0x4E, 100);
        if (f & 1) d.rect({0, 0, 0x1AB, 0xF0, 200, 0x808080, 2}, 0, 0);
    } else if (f == 0x62) {
        d.line(0, 0x168, 0x500, 0x168, 0, 0, 0, 0);
        d.line(0, 0x168, 0x500, 0x169, 0, 0, 0, 0);
    }
}

// ---- the page ----
void GenePage::setup_tree() {
    int32_t gene = g_.i32(0x1DEC);
    set = sb(g_, 0x1BEF + uint32_t(gene));
    if (set == 0) sl_.setup(gene);
    else if (set >= 1 && set <= 5) sl_.setup_extra(gene, set - 1);
    else if (set == 6) sl_.setup_challenge(gene);
    else { unported = true; return; }   // (no list: the original reads on with the last one's)
    count = sl_.shown;
    parent = sb(g_, kGeneParent + uint32_t(gene));
    item = g_.i32(kGeneItem + 4 * uint32_t(gene));
    const MenuItem& p = sl_.items[size_t(parent)];
    int32_t s = sb(g_, kGeneSide + uint32_t(gene));
    x = s * 0x44 + p.x;
    y = p.y + iabs(s) * -0x44 - 0x26;
    int32_t gx;
    if (g_.u8(kGeneSide + uint32_t(gene)) < 0x80) g_.set32(0x1DF4, 2), gx = 0xFA - x;
    else g_.set32(0x1DF4, 1), gx = 0x352 - x;
    sl_.goal_x = float(gx);
    sl_.goal_y = float(0x96 - y);
    uint32_t k = 4 * uint32_t(g_.i32(0x1DF4));
    sl_.w.fx = -(float(sl_.items[size_t(parent)].x) + ftab(kOffX + k));
    sl_.w.fy = -(float(sl_.items[size_t(parent)].y) + ftab(kOffY + k));
}

// 0x8217D5B8: a ship's gene: its stage, the last of the extra list 0 (ships 0-5) or 1 (6-11)
void GenePage::setup_ship() {
    int32_t gene = g_.i32(0x1DEC);
    set = 1;
    int32_t list = gene > 5 && gene < 0xC ? 1 : 0;
    sl_.setup_extra(gene, list);
    count = sl_.shown;
    x = 0x17B;
    item = count - 1;
    y = sl_.items[size_t(item)].y;
    sl_.goal_x = 21.0f;   // 0x82008908
    grow = 0;
    sl_.goal_y = float(200 - y);
    sl_.w.fx = 21.0f;
    sl_.w.fy = float(y + 200);
    if (count == 1) {
        g_.set32(0x1DF4, 3);
        sl_.w.cursor = -1;
        y = 0x2EB, lift = 0x1E;
    } else {
        g_.set32(0x1DF4, 0);
        sl_.w.cursor = 0;
        lift = 0xF;
    }
}

void GenePage::setup(int32_t scene) {
    int32_t gene = g_.i32(0x1DEC);
    unported = false;
    ship = gene_ship(gene) ? 1 : 0;   // (0x82569BD8 is the other way round)
    if (!ship) setup_tree();
    else setup_ship();
    mode = 1;
    uint32_t k = 4 * uint32_t(g_.i32(0x1DF4));
    g_.set32(0x1E00, hit_tables::at(kOffX + k));
    g_.set32(0x1E04, hit_tables::at(kOffY + k));
    g_.set32(0x1E08, hit_tables::at(kVX + k));
    g_.set32(0x1E0C, hit_tables::at(kVY + k));
    g_.set32(0x1DF0, 0);
    g_.set32(0x1DF8, scene);
    sl_.gene_text(gene);
    grow = 0;
}

bool GenePage::update(uint32_t pressed, bool saved, GeneSides& sides) {
    sl_.w.fx = std::fmaf(sl_.goal_x - sl_.w.fx, 0.125f, sl_.w.fx);
    sl_.w.fy = std::fmaf(sl_.goal_y - sl_.w.fy, 0.125f, sl_.w.fy);
    uint32_t phase = g_.u32(0x1DF0);
    int32_t frames = g_.i32(4);
    uint32_t k = 4 * uint32_t(g_.i32(0x1DF4));
    if (phase == 0) {
        sf(g_, 0x1E04, gf(g_, 0x1E04) + gf(g_, 0x1E0C));
        sf(g_, 0x1E00, gf(g_, 0x1E08) + gf(g_, 0x1E00));
        if (float(frames) <= ftab(kTime + k)) return false;
        int32_t kind = g_.i32(0x1DF4);
        if (kind != 0 && kind != 3) {
            g_.set32(0x1DF0, 1);
            g_.set32(0x1E00, hit_tables::at(kOff2X + k));
            g_.set32(0x1E04, hit_tables::at(kOff2Y + k));
            g_.set32(0x1E08, hit_tables::at(kV2X + k));
            g_.set32(0x1E0C, hit_tables::at(kV2Y + k));
            g_.set32(4, 0);
            return false;
        }
        g_.set32(4, 0);
        g_.set32(0x1DF0, 2);
        return false;
    }
    if (phase == 1) {
        sf(g_, 0x1E00, gf(g_, 0x1E08) + gf(g_, 0x1E00));
        sf(g_, 0x1E04, gf(g_, 0x1E0C) + gf(g_, 0x1E04));
        if (float(frames) <= ftab(kTime2 + k)) return false;
        g_.set32(0x1DF0, 2);
        g_.set32(4, 0);
        g_.set32(0x1E00, 0), g_.set32(0x1E04, 0);
        return false;
    }
    if (phase == 2) {
        if (grow < 0xF) grow++;
        if (frames < 0xF) return false;
        sl_.w.cursor = item;
        MenuItem& it = sl_.items[size_t(item)];
        if (1 < int8_t(it.type)) it.type = uint8_t(it.type - 2);
        mode = 2;
        g_.set32(0x1E20, 0);
        gene_sides(g_, sides);
        g_.set32(0x1DF0, 3);
        return false;
    }
    if (phase == 3) {
        sl_.w.cursor = item;
        if (grow < 0xF) grow++;
        if (!saved || (pressed & 0x10) == 0) return false;
        return true;
    }
    return false;
}

int32_t GenePage::end(const GeneSides& s, const Rand& rand, const std::function<void()>& apply, const std::function<void(int32_t)>& sound) {
    if (uint32_t(set) <= 6) sl_.free();   // 0x8218CA88 / 0x8217ED30 / 0x8217A040
    if (g_.i32(0x1DF8) != 8) return 0x100;
    if (g_.i32(0x1D88) != 0) return g_.i32(0x968) == 9999 ? 5 : 10;
    int32_t e = evolve_check(g_, s, 9, rand, apply);
    if (e == -1) return 0x100;
    sound(0x86);
    if (!gene_challenge_end(g_.i32(0x1DEC))) {
        g_.set32(0xAF0 + uint32_t(g_.i32(0x968)) * 0x18, 1);
        return 9;
    }
    return 8;
}

void GenePage::draw(DrawList& d, int32_t frames) {
    if (markers) { if (set == 0) d.push(0x8218CB50, {mode}); else if (set < 6) d.push(0x8217EDF8, {mode}); else if (set == 6) d.push(0x8217A270, {mode}); }
    else if (uint32_t(set) <= 6) sl_.draw(d, mode, frames);
    float fx = sl_.w.fx, fy = sl_.w.fy;
    int32_t kind = g_.i32(0x1DF4), phase = g_.i32(0x1DF0);
    uint32_t k = 4 * uint32_t(kind);
    float bx = float(x), by = float(y);
    float ax = bx + gf(g_, 0x1E00), ay = by + gf(g_, 0x1E04);
    int32_t col = 0xFFFFFF;
    if (kind == 0 || kind == 3) {
        d.line(fi((ax) + fx), fi((ay) + fy), fi((ftab(kOffX + k) + bx) + fx), fi((ftab(kOffY + k) + by) + fy), 0xA00, col, 0, 1);
    } else {
        if (phase == 3) col = 0x7F7F7F;
        if (phase != 0) {
            d.line(fi(ax + fx), fi(ay + fy) + 0xF, fi((ftab(kOff2X + k) + bx) + fx), fi((ftab(kOff2Y + k) + by) + fy) + 0x10, 0xA00, col, 0, 1);
            d.line(fi((ftab(kOff2X + k) + bx) + fx), fi((ftab(kOff2Y + k) + by) + fy) + 0xF, fi((ftab(kOffX + k) + bx) + fx),
                   fi((ftab(kOffY + k) + by) + fy) + 0xF, 0xA00, col, 0, 1);
        } else {
            d.line(fi(ax + fx), fi(ay + fy) + 0xF, fi((ftab(kOffX + k) + bx) + fx), fi((ftab(kOffY + k) + by) + fy) + 0xF, 0xA00, col, 0, 1);
        }
        d.sprite(2, {3, 0x1B0, 0x1B0, 0x1C4, 0x1C4, fi(ax + fx), fi(ay + fy) + 0xF}, {0, 10, 10, 0, 0, 2}, 0);
    }
    if ((kind == 0 || kind == 3) && (phase == 2 || phase == 3)) {
        float t = float(grow), l = float(lift);
        int32_t x0 = fi((bx + fx) - t), y0 = fi(((by + fy) - t) - l), x1 = fi((t + bx) + fx), y1 = fi(((t + by) + fy) - l);
        d.rect({x0, y0, x1, y1, 0x200, 0, 0}, 1, 0);
        d.push(builder::kBox, {x0, y0, x1, y1, 0, 0xFFFFFF, 0, 1});
    }
    if (phase == 3) {
        if (markers) d.push(0x8217D088, {g_.i32(0x1DEC)});
        else sl_.gene_panel(d);
    }
}

}  // namespace game
