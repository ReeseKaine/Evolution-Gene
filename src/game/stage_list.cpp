#include "game/stage_list.h"
#include "game/menu_draw.h"
#include "game/menu_font.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace game {

namespace {
constexpr int32_t kColumnX = 379;    // 0x82025858
constexpr int32_t kGoalX = 0;        // 0x8202585C
constexpr int32_t kGoalY = -160;     // 0x82025860
constexpr int32_t kLineGrey = 0x7F7F7F;   // 0x82025854
constexpr int32_t kCharW = 18;       // 0x82025780
constexpr int32_t kFadeStep = 4, kFadeMax = 255;   // 0x82025844, 0x82025848

int32_t fi(double f) {   // fctiwz
    if (f != f) return INT32_MIN;
    if (f >= 2147483647.0) return INT32_MAX;
    if (f <= -2147483648.0) return INT32_MIN;
    return int32_t(f);
}
int32_t iabs(int32_t v) { int32_t s = v >> 31; return (v ^ s) - s; }
const char* str(const TextSource& tx, const char* name, int32_t i) { const char* s = tx.get(name, i); return s ? s : ""; }
std::string fmt(const char* f, int64_t v) {
    char b[64];
    if (strcmp(f, "%lld") == 0) snprintf(b, sizeof b, "%lld", (long long)v);
    else snprintf(b, sizeof b, f, int32_t(v));
    return b;
}
void line(DrawList& d, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, int32_t col) { d.line(x0, y0, x1, y1, z, col, 0, 1); }
}  // namespace

int32_t count_genes(const GameObj& g, int32_t s) {
    int32_t n = 0;
    for (int32_t i = 0; i < kGenes; i++)
        if (g.u8(kGeneOn + uint32_t(i)) != 0 && int8_t(g.u8(kGeneSet + uint32_t(i))) == s) n++;
    return n;
}

int32_t StageList::count() const { return kind < 0 ? 0x1F : kind == 6 ? 99 : 9; }
int32_t StageList::first() const {
    static const int32_t kFirst[5] = {0x1F, 0x28, 0x31, 0x3A, 0x43};   // 0x82023F08
    return kind < 0 ? 0 : kind == 6 ? 0x4C : kFirst[kind];
}
int32_t StageList::gene_set() const { return kind < 0 ? 0 : kind == 6 ? 6 : kind + 1; }

void StageList::alloc(int32_t n) {
    int32_t m = n;
    items.assign(size_t(m > 0 ? m : 0), MenuItem{});
    for (auto& v : nav) v.assign(items.size(), -1);
}

void StageList::free() {
    shown = 0, genes = 0;
    items.clear();
    for (auto& v : nav) v.clear();
}

void StageList::stage_help(int32_t idx) {
    char name[32];
    snprintf(name, sizeof name, "STAGE_COMMENT%d", idx + 1);
    host_.help_set(host_.sys_text(name));
}

void StageList::gene_text(int32_t gene) {
    char name[32];
    snprintf(name, sizeof name, "EVOL_TEXT%d", gene + 1);
    host_.help_text(host_.sys_text(name));
}

void StageList::setup(int32_t mark_gene) {
    kind = -1;
    if (mark_gene == -1) {
        host_.new_game();
        g_.set8(0x1E2C, 0), g_.set8(0x1D58, 0), g_.set8(0x1D59, 0);
    }
    int32_t cur = g_.i32(0x9B4);
    g_.set32(0x1E20, 0);
    g_.set32(0x1DE8, 1), shown = 1, cursor = cur, mark = mark_gene;
    genes = count_genes(g_, 0);
    g_.set32(0x1DE8, g_.i32(0x1DE8) + genes);
    alloc(genes + 0x1F);
    items[0] = {kColumnX, 0x2CB, 60, 60, kSelect, kConfirm, 1, uint8_t(g_.i32(0x9B0) == 0), 0, 0, 1, 0};
    int32_t y = 0x275;
    for (int32_t i = 1; i <= 30; i++, y -= 0x56) {
        uint8_t type = 1;
        if ((mark_gene == 0x36 && i == 7) || (mark_gene == 0x37 && i == 13) || (mark_gene == 0x38 && i == 19) || (mark_gene == 0x39 && i == 25))
            type = 0;
        uint32_t r = 0xAF0 + uint32_t(i - 1) * 0x18;
        if (g_.i32(r) == 0) { items[size_t(i)].type = 0; continue; }
        items[size_t(i)] = {kColumnX, y, 60, 60, kSelect, kConfirm, type, uint8_t(g_.i32(r + 4) == 0), 0, 0, 1, 0};
        g_.set32(0x1DE8, g_.i32(0x1DE8) + 1), shown++;
    }
    gene_items(0x1F, 0, mark_gene, kSelect);
    finish_setup(cur, kDone, kCancel, kSelect);
}

// the setups' common end: the widget, the moves, the scroll's goal, the stage's help line
void StageList::finish_setup(int32_t cur, uint32_t done, uint32_t cancel, uint32_t) {
    int32_t n = count();
    w.init(&items, 0, genes + n, 0x1D, 0x1D, done, cancel, cur);
    nav_column(genes + n, n, shown - 1);
    nav_genes(n, genes);
    w.set_nav(nav[0].data(), nav[1].data(), nav[2].data(), nav[3].data());
    goal_x = float(kGoalX);
    int32_t gy = kGoalY;
    if (cur > 5) gy = -(items[size_t(cur)].y + kGoalY);
    goal_y = float(gy);
    w.fx = float(kGoalX);
    w.fy = goal_y;
    stage_help(first() + cur);
}

void StageList::setup_extra(int32_t mark_gene, int32_t list) {
    if (mark_gene == -1) {
        host_.new_game();
        g_.set8(0x1E2C, 0), g_.set8(0x1E2D, 0);
    }
    g_.set32(0x1E20, 0);
    g_.set32(0x1DE8, 0);
    if (list == -1) list = g_.i32(0x96C);
    kind = list;
    int32_t cur = g_.i32(0x9BC + 4 * uint32_t(list));
    cursor = cur, mark = mark_gene;
    genes = count_genes(g_, gene_set());
    g_.set32(0x1DE8, g_.i32(0x1DE8) + genes);
    int32_t f = first();
    if (list == 0 || list == 1) {   // (the ships' stages: open with their genes, 0x82023F1C the first ship)
        int32_t ship = list * 6;
        for (int32_t gi = 0; gi < kGenes; gi++)
            if (ship <= gi && gi <= ship + 5 && g_.u8(kGeneOn + uint32_t(gi)) != 0) g_.set32(0xAD8 + uint32_t(f - ship + gi) * 0x18, 1);
    }
    if (1 < list && list < 5)
        for (int32_t i = 0; i < 6; i++) g_.set32(0xAD8 + uint32_t(f + i) * 0x18, 1);
    int32_t n = count();
    alloc(n + genes);
    shown = 0;
    for (int32_t i = 0; i < n; i++)
        if (g_.i32(0xAD8 + uint32_t(f + i) * 0x18) != 0) shown++;
    int32_t ship = list == 1 ? 6 : 0;
    for (int32_t i = 0, y = 0x299; i < n; i++, y -= 0x56) {
        uint32_t r = 0xAD0 + uint32_t(f + i) * 0x18;
        if (g_.i32(r + 8) == 0) { items[size_t(i)].type = 0; continue; }
        uint8_t type = (list < 2 ? ship : 0) + i != mark_gene ? 1 : 0;
        items[size_t(i)] = {kColumnX, y, 60, 60, kXSelect, kConfirm, type, uint8_t(g_.i32(r + 0xC) == 0), 0, -1, 2, 0};
        g_.set32(0x1DE8, g_.i32(0x1DE8) + 1);
    }
    gene_items(n, gene_set(), mark_gene, kXSelect);
    finish_setup(cur, kXDone, kXCancel, kXSelect);
}

void StageList::setup_challenge(int32_t mark_gene) {
    if (mark_gene == -1) {
        host_.new_game();
        g_.set8(0x1E2D, 0), g_.set8(0x1E2C, 0);
    }
    g_.set32(0x1E20, 0);
    kind = 6;
    int32_t cur = g_.i32(0x9B8);
    g_.set32(0x1DE8, 0);
    g_.set32(0x11F8, 1);   // (the first challenge is always open)
    cursor = cur, mark = mark_gene;
    genes = count_genes(g_, 6);
    g_.set32(0x1DE8, g_.i32(0x1DE8) + genes);
    alloc(99 + genes);
    shown = 0;
    for (int32_t i = 0, y = 0x299; i < 99; i++, y -= 0x56) {
        if (g_.i32(0x11F8 + uint32_t(i) * 0x18) == 0) { items[size_t(i)].type = 0; continue; }
        items[size_t(i)] = {kColumnX, y, 60, 60, kCSelect, kConfirm, 1, uint8_t(g_.i32(0x11FC + uint32_t(i) * 0x18) == 0), 0, -2, 2, 0};
        g_.set32(0x1DE8, g_.i32(0x1DE8) + 1), shown++;
    }
    gene_items(99, 6, mark_gene, kCSelect);
    finish_setup(cur, kCDone, kCCancel, kCSelect);
}

void StageList::gene_items(int32_t start, int32_t set, int32_t mark_gene, uint32_t sel) {
    int32_t idx = start;
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        if (g_.u8(kGeneOn + u) == 0) continue;
        int32_t parent = int8_t(g_.u8(kGeneParent + u)), side = int8_t(g_.u8(kGeneSide + u));
        if (int8_t(g_.u8(kGeneSet + u)) != set) continue;
        uint8_t type = mark_gene == gi ? 0xFF : 2;
        if (gene_ship(gi)) continue;
        g_.set32(kGeneItem + 4 * u, idx);
        MenuItem& it = items[size_t(idx)];
        it = {0, 0, 60, 60, sel, 0, type, 0, gi, 0, 3, side};
        const MenuItem& p = items[size_t(parent)];
        it.x = side * 0x44 + p.x;
        it.y = p.y + iabs(side) * -0x44 - 0x17;
        idx++;
    }
}

void StageList::nav_column(int32_t n, int32_t limit, int32_t last) {
    for (int32_t i = 0; i < n; i++) {
        if (i >= limit) continue;
        nav[0][size_t(i)] = i != last ? i + 1 : 0;
        nav[1][size_t(i)] = i == 0 ? last : i - 1;
    }
}

void StageList::nav_genes(int32_t base, int32_t n) {
    if (base <= 0) return;
    std::vector<int32_t>& right = nav[2];
    std::vector<int32_t>& left = nav[3];
    std::vector<int32_t> maxv(static_cast<size_t>(base), 0), minv(static_cast<size_t>(base), 0), maxi(static_cast<size_t>(base), 0), mini(static_cast<size_t>(base), 0);
    for (int32_t k = 0; k < base; k++) maxi[size_t(k)] = mini[size_t(k)] = k;
    auto parent = [&](int32_t item) { return int32_t(int8_t(g_.u8(kGeneParent + uint32_t(items[size_t(item)].w1C)))); };
    auto side = [&](int32_t item) { return int32_t(int8_t(g_.u8(kGeneSide + uint32_t(items[size_t(item)].w1C)))); };
    for (int32_t col = 0; col < base; col++) {
        for (int32_t j = 0; j < n; j++) {
            int32_t it = base + j;
            int32_t s = side(it);
            if (parent(it) != col) continue;
            if (maxv[size_t(col)] < s) maxv[size_t(col)] = s, maxi[size_t(col)] = it;
            if (s < minv[size_t(col)]) minv[size_t(col)] = s, mini[size_t(col)] = it;
            if (s == 1) {
                right[size_t(col)] = it;
                left[size_t(it)] = col;
            } else {
                if (s == -1) {
                    left[size_t(col)] = it;
                    right[size_t(it)] = col;
                }
                if (s >= 2) {
                    for (int32_t k = 0; k < n; k++)
                        if (parent(base + k) == col && s - 1 == side(base + k)) {
                            right[size_t(base + k)] = it;
                            left[size_t(it)] = base + k;
                        }
                } else if (s < -1) {
                    for (int32_t k = 0; k < n; k++)
                        if (parent(base + k) == col && s + 1 == side(base + k)) {
                            left[size_t(base + k)] = it;
                            right[size_t(it)] = base + k;
                        }
                }
            }
        }
    }
    for (int32_t k = 0; k < base; k++) {
        right[size_t(maxi[size_t(k)])] = mini[size_t(k)];
        left[size_t(mini[size_t(k)])] = maxi[size_t(k)];
    }
}

void StageList::update(const MenuPad& pad) {
    if (scroll() == 0 || scroll() == 1) {
        w.fx = std::fmaf(goal_x - w.fx, 0.125f, w.fx);
        w.fy = std::fmaf(goal_y - w.fy, 0.125f, w.fy);
        if (scroll() == 1) {
            int32_t gx = fi(goal_x), gy = fi(goal_y), x = fi(w.fx), y = fi(w.fy);
            if (gx - 1 <= x && x <= gx + 1 && gy - 1 <= y && y <= gy + 1) host_.help_update();
        }
    }
    w.update(pad, *this);
}

int32_t StageList::select(int32_t idx) {
    int32_t gx, gy;
    if (idx < count()) {
        if (cursor != idx) stage_help(first() + idx);
        gy = kGoalY;
        if (idx > 5) gy = -(items[size_t(idx)].y + kGoalY);
        g_.set32(0x1DE4, 1);
        gx = kGoalX;
    } else {
        const MenuItem& it = items[size_t(idx)];
        gene_text(it.w1C);
        gx = it.x < kColumnX ? iabs(it.w28) * 0x44 + kColumnX : -it.x;
        gx += 0xFA;
        g_.set32(0x1DE4, 0);
        gy = -(it.y + kGoalY);
    }
    goal_y = float(gy);
    goal_x = float(gx);
    cursor = idx;
    host_.sound(0x87);
    return 0;
}

int32_t StageList::call(uint32_t fn, uint32_t, int32_t b) {
    switch (fn) {
    case kSelect: case kXSelect: case kCSelect: return select(b);
    case kConfirm: host_.sound(100 + 0x21); return 1;   // (0x821A64B8: SE33)
    case kDone:   // (0x8256E140.. are the game object's +0x968..)
        g_.set32(0x970, 0), g_.set32(0x974, 0), g_.set32(8, 0);
        g_.set32(0x968, b), g_.set32(0x978, b), g_.set32(0x9B4, b);
        stage = b;
        free();
        next = g_.u8(0x1B65) == 0 ? 2 : 0x17;
        return 1;
    case kCancel:
        free();
        g_.set32(8, g_.i32(0x10));
        host_.sound(0xB1);
        next = 0x2C;
        return 1;
    case kXDone: {   // 0x8217F258
        int32_t k = kind;
        g_.set32(0x970, gene_set());
        g_.set32(0x9BC + 4 * uint32_t(k), b);
        g_.set32(0x968, first() + b);
        g_.set32(8, 0);
        g_.set32(0x974, g_.i32(0x970));
        g_.set32(0x978, g_.i32(0x968));
        stage = first() + b;
        free();
        next = g_.u8(0x1B65) == 0 ? 2 : 0x17;
        return 1;
    }
    case kXCancel:   // 0x8217F308 (the border out and the wipe to the extra levels' menu: the menus')
        free();
        g_.set32(8, g_.i32(0x14));
        host_.sound(0xB1);
        next = 0x2C;
        return 1;
    case kCDone:   // 0x8217A5F8 (0x82243800(1), 0x82243820(b): the challenge's start, scene 0xB)
        g_.set32(0x9B8, b);
        g_.set32(0x968, b + 0x4C);
        g_.set32(0x970, 6), g_.set32(0x974, 6);
        g_.set32(8, 0);
        g_.set32(0x978, g_.i32(0x968));
        stage = b + 0x4C;
        free();
        next = 0xB;
        return 1;
    case kCCancel:   // 0x8217A680
        free();
        g_.set32(8, g_.i32(0x10));
        host_.sound(0xB1);
        next = 0x2C;
        return 1;
    default: return 0;
    }
}

// ---- the drawing ----
void StageList::level_borders(DrawList& d, int32_t x, int32_t y) {
    for (int32_t k = 0x204; k > -0x810; k -= 0x204) {
        int32_t ly = y + 0x96 + k;
        line(d, 0, ly, 0x500, ly, 0xE00, 0x3F3F3F);
    }
    int32_t n = 0;
    for (int32_t k = 0x204; k > -0x810; k -= 0x204, n++) menu_text(d, str(tx_, "STR_LEVEL_BORDER", n), 0, x + 0x32, y + 0x7A + k, 0x1000, 1, 0);
}

void StageList::gene_lines(DrawList& d, int32_t set, int32_t mark_gene) {
    double fx = double(w.fx), fy = double(w.fy);
    if (set == 0) level_borders(d, fi(fx), fi(fy));
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        if (g_.u8(kGeneOn + u) == 0 || int8_t(g_.u8(kGeneSet + u)) != set || gene_ship(gi) || mark_gene == gi) continue;
        int32_t s = int8_t(g_.u8(kGeneSide + u));
        const MenuItem& p = items[size_t(int8_t(g_.u8(kGeneParent + u)))];
        int32_t lx = s * 0x44 + fi(double(p.x) + fx);
        int32_t ly = fi(double(p.y) + fy) + iabs(s) * -0x44;
        int32_t lx2 = s < 1 ? lx + 0x44 : lx - 0x44;
        auto on = [](int32_t v) { return 0 < v && v < 0x2D0; };
        if (on(ly + 0x10) || on(ly - 0x17)) line(d, lx, ly + 0x10, lx, ly - 0x17, 0xC00, kLineGrey);
        if (on(ly + 0x53) || on(ly + 0xF)) line(d, lx2, ly + 0x53, lx, ly + 0xF, 0xC00, kLineGrey);
    }
}

void StageList::stage_info(DrawList& d, int32_t idx, int32_t kind, int32_t x, int32_t y) {
    d.line(x + 0xE, y, 0x500, y, 100, 0xFFFFFF, 0, 1);
    const char* name = nullptr;
    int32_t i = idx;
    if (kind == 0) name = "STR_STAGE_TITLE1";
    else if (kind == -1) name = "STR_MISSION_TITLE1", i = idx - 0x1F;
    else if (kind == -2) name = "STR_CHALLENGE_STAGE", i = idx - 0x4C;
    if (name) menu_text(d, str(tx_, name, i), 0, x + 0xA2, y - kCharW - 0x10, 100, 0, 0);
    if (idx > 0 || kind != 0) {
        int32_t x2 = x + 0xA2, x3 = x + 0x1D4;
        uint32_t r = uint32_t(idx) * 0x18;
        menu_text(d, str(tx_, "STR_HIGH_SCORE", 0), 0, x2, y + 10, 100, 0, 0);
        draw_text(d, fmt("%lld", g_.i64(0xAD0 + r)).c_str(), x3, y + 10, 1, 0, 0, -1, 100);
        menu_text(d, str(tx_, "STR_CHAIN", 0), 0, x2, y + 0x28, 100, 0, 0);
        draw_text(d, fmt("%d", g_.i32(0xAE0 + r)).c_str(), x3, y + 0x28, 1, 0, 0, -1, 100);
        menu_text(d, str(tx_, "STR_NAGOYA_ATTACK", 0), 0, x2, y + 0x46, 100, 0, 0);
        draw_text(d, fmt("%d", g_.i32(0xAE4 + r)).c_str(), x3, y + 0x46, 1, 0, 0, -1, 100);
    }
}

void StageList::gene_info(DrawList& d, int32_t gene, int32_t x, int32_t y, int32_t dir) {
    int32_t lx = 0x8E, off = 0, px = x + 3, py;
    if (!gene_ship(gene)) {
        if (dir == -1) lx = -0x1BA, px = x - 4;
        py = y - 2;
    } else {
        if (gene == 0 || gene == 6) off = 0x32, py = y + 0x32;
        else off = -0xF, py = y - 0xF;
        px = x + 0xF;
    }
    d.line(px, py + 1, int32_t(int64_t(px + 0x500) * dir), py + 1, 0, 0xFFFFFF, 0, 1);
    menu_text(d, str(tx_, "STR_EVOLUTION_TITLE", gene), 0, lx + x, off - kCharW + y - 0x10, 0, 0, 0);
    char name[40];
    snprintf(name, sizeof name, "STR_EVOLUTION_ENGLISH%d", gene + 1);
    uint32_t n = uint32_t(tx_.count(name));
    for (uint32_t k = 0; k < n; k++) menu_text(d, str(tx_, name, int32_t(k)), 0, lx + x, (kCharW + 0xC) * int32_t(k) + off + y + 10, 0, 0, 0);
}

void StageList::gene_panel(DrawList& d) {
    if (!host_.help_on()) return;
    d.push(builder::kBox, {0x8D, 0x169, 0x473, 0x255, 0, 0xFFFFFF, 0, 1});
    d.push(builder::kBox, {0x8E, 0x16A, 0x472, 0x254, 0, 0xFFFFFF, 0, 1});
    draw_help_picture(d, 0xA2, 0x17C, 0, 0x400, 0x80);
}

void StageList::gene_focus(DrawList& d, int32_t x, int32_t y, int32_t c) {
    const MenuItem& it = items[size_t(c)];
    gene_info(d, it.w1C, it.x + x, it.y + y, it.x < 0x17B ? -1 : 1);
    int32_t gx = fi(goal_x), gy = fi(goal_y), fx = fi(w.fx), fy = fi(w.fy);
    if (gx - 1 <= fx && fx <= gx + 1 && gy - 1 <= fy && fy <= gy + 1) gene_panel(d);
}

void StageList::draw_column(DrawList& d, int32_t x, int32_t y, int32_t n, int32_t set, int32_t base, int32_t mark_gene) {
    int32_t x0 = x + items[0].x;
    int32_t c = w.cursor;
    if (mark_gene != 0 && mark_gene != 6) line(d, x0, 0x2D0, x0, items[0].y + y, 0xA00, kLineGrey);
    int32_t last = n - 1, k = last;
    if (mark_gene != -1 && n != 1 && (gene_ship(mark_gene) || gene_3x(mark_gene))) k = n - 2;
    line(d, x0, items[0].y + y, x0, items[size_t(k)].y + y, 0xA00, kLineGrey);
    gene_lines(d, set, mark_gene);
    if (mark_gene == -1) {
        const MenuItem& it = items[size_t(c)];
        if (it.w24 == 1 || it.w24 == 2) stage_info(d, c + base, it.w20, it.x + x, it.y + y);
    } else if (gene_ship(mark_gene) && last == c) {
        gene_info(d, mark_gene, items[size_t(c)].x + x, items[size_t(c)].y + y, 1);
        gene_panel(d);
    }
}

void StageList::draw(DrawList& d, int32_t mode, int32_t frames) {
    int32_t c = w.cursor;
    if (c == -1 || items.empty()) return;
    int32_t iy = fi(w.fy), ix = fi(w.fx);
    auto fade = [&]() {   // 0x82184EE8
        int32_t v = g_.i32(0x1E20);
        if (v > 0x7F) v = 0x7F;
        d.push(builder::kB41C0, {0, 0, 0x500, 0x2D0, 0, v, v, 4, 1, 0});
    };
    if (kind < 0) draw_column(d, ix, iy, shown, 0, 0, mark), fade();
    else fade(), draw_column(d, ix, iy, shown, gene_set(), first(), mark);
    if (items[size_t(c)].w24 == 3) {
        int32_t f = g_.i32(0x1E20) + kFadeStep;
        if (kind == 6 && f > kFadeMax) f = kFadeMax;
        g_.set32(0x1E20, f);
        gene_focus(d, ix, iy, c);
    } else if (mode == 0) {
        g_.set32(0x1E20, 0);
        if (kind < 0) menu_labels(d, tx_, items, ix, iy, 0, shown, "STR_STAGE_NO_LIST2", c, nullptr);
        else menu_numbers(d, items, ix, iy, 0, shown, kind == 6 ? -1 : kind + 1, c);
        host_.help_draw(d);
    } else if (kind == 6) {
        g_.set32(0x1E20, kFadeMax);
    } else {
        if (mode == 1) g_.set32(0x1E20, kFadeMax);
        if (mode == 2) {
            int32_t f = g_.i32(0x1E20) + kFadeStep;
            g_.set32(0x1E20, f > kFadeMax ? kFadeMax : f);
        }
    }
    menu_fades(d);
    if (c >= 0 && int8_t(items[size_t(c)].type) < 3 && mode != 0) {   // 0x82184F50
        int32_t a = g_.i32(0x1E20);
        if (a > 0xFF) a = 0xFF;
        int32_t col = int32_t(uint32_t(-1 - a) | 0xFFFFFF00u);
        d.push(builder::kB41C0, {0, 0, 0x500, 0x2D0, 0, col, col, 4, 1, 0});
    }
    w.draw(d, frames);
}

}  // namespace game
