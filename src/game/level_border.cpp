#include "game/level_border.h"
#include <cmath>

namespace game {

namespace {
constexpr int32_t kColumnX = 379, kGoalY = -160, kGrey = 0x7F7F7F;
constexpr float kSlide = 48.0f;   // 0x8200A2B8
int32_t fi(double f) {
    if (f != f) return INT32_MIN;
    if (f >= 2147483647.0) return INT32_MAX;
    if (f <= -2147483648.0) return INT32_MIN;
    return int32_t(f);
}
int32_t iabs(int32_t v) { int32_t s = v >> 31; return (v ^ s) - s; }
int32_t wa(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t cur_of(const GameObj& g, int32_t kind) {   // 0x821903C0
    if (kind == 0) return g.i32(0x9B4);
    if (uint32_t(kind) < 6) return g.i32(0x9BC + 4 * uint32_t(g.i32(0x96C)));
    if (kind == 6) return g.i32(0x9B8);
    return 0;
}
// 0x82190368: the list the border is about (prompt 0); its stages shown (0x8218CD20 / 0x8217EFE8 / 0x8217A418)
int32_t list_setup(StageList& sl, int32_t kind) {
    if (kind == 0) sl.setup(-1);
    else if (uint32_t(kind) < 6) sl.setup_extra(-1, -1);
    else if (kind == 6) sl.setup_challenge(-1);
    else return 0;
    return sl.shown;
}
}  // namespace

void LevelBorder::start_in(StageList& sl, GameObj& g, int32_t next, int32_t kind) {
    set(kOut, 0), set(kKind, kind), set(kNext, next);
    int32_t n = list_setup(sl, kind);
    set(kCount, n);
    set(kTop, 0x370), set(kGrow, -100), set(kLast, 0);
    set(kEnd, n > 0 ? sl.items[size_t(n - 1)].y : 0);
    sl.goal_x = 0.0f;
    set(kSpeed, -0x2D), set(kBoxStep, 10), set(kGeneStep, 5);
    sl.goal_y = float(kGoalY);
    sl.w.fx = 0.0f;
    sl.w.fy = float(kGoalY);
    int32_t c = cur_of(g, kind);
    set(kGoal, c < 6 ? kGoalY : 0xA0 - sl.items[size_t(c)].y);
}

void LevelBorder::start_out(StageList& sl, GameObj& g, int32_t next, int32_t kind) {
    set(kOut, 1), set(kKind, kind), set(kNext, next);
    int32_t n = list_setup(sl, kind);
    set(kCount, n);
    set(kTop, n * -0x56 + 0x321);
    set(kEnd, 0x370), set(kSpeed, 0x2D), set(kBoxStep, -10), set(kGeneStep, -5);
    int32_t c = cur_of(g, kind);
    set(kGrow, c + 2);
    if (get(kGrow) < n && 6 < n) {
        if (c < 6) set(kLast, 6), set(kGrow, 7);
        else set(kLast, c + 1);
    } else {
        set(kLast, n - 1), set(kGrow, n);
    }
    set(kGoal, c < 6 ? kGoalY : 0xA0 - sl.items[size_t(c)].y);
    set(kTop, get(kGrow) * -0x56 + 0x321);
    set(kLine, 0xA0 - sl.items[size_t(get(kLast))].y);
}

void LevelBorder::genes(const GameObj& g, int32_t kind, int32_t out) {
    if (out == 0) {
        for (int32_t gi = 0; gi < kGenes; gi++) {
            uint32_t u = uint32_t(gi);
            if (g.u8(kGeneOn + u) == 0 || gi < 0xC || int8_t(g.u8(kGeneSet + u)) != kind) {
                set(rec(gi, 4), 0), set(rec(gi, 0), -1);
            } else {
                int32_t s = int8_t(g.u8(kGeneSide + u));
                set(rec(gi, 0), int8_t(g.u8(kGeneParent + u)));
                set(rec(gi, 4), iabs(s) * 0x44 - 0x44);
            }
            set(rec(gi, 5), 0), set(rec(gi, 3), 0), set(rec(gi, 2), 0), set(rec(gi, 1), 0);
        }
        return;
    }
    int32_t n = get(kCount);
    std::vector<int32_t> lo(size_t(n > 0 ? n : 0), 0), hi(size_t(n > 0 ? n : 0), 0);
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        if (g.u8(kGeneOn + u) == 0 || gene_ship(gi)) continue;
        int32_t s = int8_t(g.u8(kGeneSide + u)), p = int8_t(g.u8(kGeneParent + u));
        if (int8_t(g.u8(kGeneSet + u)) != kind || p >= n) continue;
        if (s < 1) { if (s < lo[size_t(p)]) lo[size_t(p)] = s; }
        else if (hi[size_t(p)] < s) hi[size_t(p)] = s;
    }
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        int32_t p = int8_t(g.u8(kGeneParent + u)), s = int8_t(g.u8(kGeneSide + u));
        if (g.u8(kGeneOn + u) == 0 || gene_ship(gi) || int8_t(g.u8(kGeneSet + u)) != kind || n <= p) {
            set(rec(gi, 1), 0), set(rec(gi, 2), 0), set(rec(gi, 0), -1), set(rec(gi, 3), 0), set(rec(gi, 4), 0), set(rec(gi, 5), 0);
            continue;
        }
        set(rec(gi, 0), p), set(rec(gi, 1), 0), set(rec(gi, 2), 0x44), set(rec(gi, 3), 0x26);
        int32_t e = s < 1 ? lo[size_t(p)] : hi[size_t(p)];
        set(rec(gi, 5), 10);
        set(rec(gi, 4), iabs(iabs(s) - iabs(e)) * 0x44);
    }
}

void LevelBorder::setup(const GameObj& g) {
    genes(g, get(kKind), get(kOut));
    int32_t n = get(kCount);
    boxes.assign(size_t(n > 0 ? n : 0) * 2, 0);
    if (get(kOut) != 0)
        for (int32_t i = 0; i < n; i++) boxes[size_t(2 * i + 1)] = 0x1E;
}

void LevelBorder::finish(StageList& sl) {
    boxes.clear();
    if (uint32_t(get(kKind)) <= 6) sl.free();   // 0x821907B0 (0x8218CA88 / 0x8217ED30 / 0x8217A040)
    finished++;
}

void LevelBorder::step(StageList& sl) {
    int32_t grow = get(kGrow);
    if (grow >= 0) boxes[size_t(2 * grow)] = 1;
    int32_t n = get(kCount);
    for (int32_t i = 0; i < n; i++) {
        if (boxes[size_t(2 * i)] == 0) continue;
        int32_t& sz = boxes[size_t(2 * i + 1)];
        sz = wa(sz, get(kBoxStep));
        if (sz < 0x1F) {
            if (sz < 0) sz = 0;
        } else {
            sz = 0x1E;
            if (get(kTop) == get(kEnd)) {
                int32_t gy = fi(sl.goal_y), fy = fi(sl.w.fy);
                if (gy - 1 <= fy && fy <= gy + 1) { finish(sl); return; }
            }
        }
    }
}

void LevelBorder::grow_in(StageList& sl) {
    if (get(kTop) < 500) {
        sl.goal_y = sl.goal_y + kSlide;
        if (float(get(kGoal)) < sl.goal_y) sl.goal_y = float(get(kGoal));
    }
    set(kTop, wa(get(kSpeed), get(kTop)));
    if (get(kTop) < get(kEnd)) set(kTop, get(kEnd));
    if (get(kTop) < 0x2CC && get(kGrow) < 0) set(kGrow, 0);
    if (get(kTop) <= get(kLast) * -0x56 + 0x275 && get(kGrow) < get(kCount) - 1) set(kGrow, get(kGrow) + 1), set(kLast, get(kLast) + 1);
    int32_t grow = get(kGrow);
    for (int32_t gi = 0; gi < kGenes; gi++) {
        int32_t p = get(rec(gi, 0));
        if (p == -1 || grow < p) continue;
        int32_t d = wa(get(rec(gi, 4)), -0x28);
        set(rec(gi, 4), d);
        if (d < 0) set(rec(gi, 1), 1), set(rec(gi, 4), 0);
    }
    for (int32_t gi = 0; gi < kGenes; gi++) {
        if (get(rec(gi, 1)) == 0) continue;
        int32_t b = wa(get(rec(gi, 2)), 0x28);
        set(rec(gi, 2), b);
        if (0x44 < b) {
            set(rec(gi, 2), 0x44);
            int32_t c = wa(get(rec(gi, 3)), 0x28);
            set(rec(gi, 3), c > 0x26 ? 0x26 : c);
        }
    }
    int32_t gs = get(kGeneStep);
    for (int32_t gi = 0; gi < kGenes; gi++) {
        if (get(rec(gi, 1)) == 0 || get(rec(gi, 3)) != 0x26) continue;
        int32_t e = wa(get(rec(gi, 5)), gs);
        set(rec(gi, 5), e > 10 ? 10 : e);
    }
    step(sl);
}

void LevelBorder::grow_out(StageList& sl) {
    set(kLine, get(kLine) - 0x30);
    if (get(kLine) <= get(kGoal)) {
        sl.goal_y = sl.goal_y - kSlide;
        if (sl.goal_y < float(kGoalY)) sl.goal_y = float(kGoalY);
    }
    set(kTop, wa(get(kSpeed), get(kTop)));
    if (get(kEnd) < get(kTop)) {
        set(kTop, get(kEnd));
        finish(sl);
        return;
    }
    if (get(kLast) * -0x56 + 0x203 <= get(kTop) && 0 < get(kGrow)) set(kGrow, get(kGrow) - 1), set(kLast, get(kLast) - 1);
    int32_t last = get(kLast);
    for (int32_t gi = 0; gi < kGenes; gi++) {
        int32_t p = get(rec(gi, 0));
        if (p == -1 || p < last) continue;
        int32_t d = wa(get(rec(gi, 4)), -0x28);
        set(rec(gi, 4), d);
        if (d < 0) set(rec(gi, 4), 0), set(rec(gi, 1), 1);
    }
    for (int32_t gi = 0; gi < kGenes; gi++) {
        if (get(rec(gi, 1)) == 0 || get(rec(gi, 5)) != 0) continue;
        int32_t c = wa(get(rec(gi, 3)), -0x28);
        set(rec(gi, 3), c);
        if (c < 0) {
            set(rec(gi, 3), 0);
            int32_t b = wa(get(rec(gi, 2)), -0x28);
            set(rec(gi, 2), b < 0 ? 0 : b);
        }
    }
    int32_t gs = get(kGeneStep);
    for (int32_t gi = 0; gi < kGenes; gi++)
        if (get(rec(gi, 1)) != 0) {
            int32_t e = wa(get(rec(gi, 5)), gs);
            set(rec(gi, 5), e < 0 ? 0 : e);   // (the disassembly's add. / bf 0: Ghidra leaves the clamp out)
        }
    step(sl);
}

void LevelBorder::update(StageList& sl, uint32_t pressed) {
    sl.w.fx = std::fmaf(sl.goal_x - sl.w.fx, 0.125f, sl.w.fx);
    sl.w.fy = std::fmaf(sl.goal_y - sl.w.fy, 0.125f, sl.w.fy);
    if (get(kOut) == 0) grow_in(sl);
    else grow_out(sl);
    if ((pressed & 0x10) == 0 && (pressed & 0x20) == 0) {
        if (get(kOut) != 0) return;
        if (sl.goal_y != float(get(kGoal))) return;
        if (0.0f <= float(get(kTop)) + sl.w.fy) return;
        int32_t fy = fi(sl.w.fy), gy = fi(sl.goal_y);
        if (fy < gy - 1 || gy + 1 < fy) return;
    }
    finish(sl);
}

void LevelBorder::draw(DrawList& d, StageList& sl, const GameObj& g) const {
    int32_t fx = fi(sl.w.fx), fy = fi(sl.w.fy);
    int32_t kind = get(kKind);
    if (kind == 0) sl.level_borders(d, fx, fy);
    d.line(kColumnX, 0x2D0, kColumnX, wa(get(kTop), fy), 0xA00, kGrey, 0, 1);
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        if (g.u8(kGeneOn + u) == 0 || gene_ship(gi)) continue;
        int32_t s = int8_t(g.u8(kGeneSide + u)), p = int8_t(g.u8(kGeneParent + u)), a = iabs(s);
        if (int8_t(g.u8(kGeneSet + u)) != kind) continue;
        const MenuItem& it = sl.items[size_t(p)];
        int32_t b = get(rec(gi, 2)), c = get(rec(gi, 3));
        int32_t x = s * 0x44 + fx + it.x;
        d.line(x, it.y + a * -0x44 + fy + 0xF, x, (it.y - c) + a * -0x44 + fy + 0xF, 0xC00, kGrey, 0, 1);
        if (b != 0) {
            int32_t off = s < 1 ? s * 0x44 + 0x44 : s * 0x44 - 0x44;
            d.line(it.x + off + fx, (it.y - (a * 0x44 - 0x53)) + fy, b * s + it.x + fx, (it.y - b * a) + fy + 0xF, 0xC00, kGrey, 0, 1);
        }
    }
    int32_t n = get(kCount);
    for (int32_t i = 0; i < n; i++) {
        int32_t sz = boxes[size_t(2 * i + 1)];
        d.sprite(2, {3, 0x16F, 0x16F, 0x18D, 0x18D, kColumnX + fx, sl.items[size_t(i)].y + fy}, {0x400, sz, sz, 0, 0, 2}, 0);
    }
    for (int32_t gi = 0; gi < kGenes; gi++) {
        uint32_t u = uint32_t(gi);
        if (g.u8(kGeneOn + u) == 0 || gene_ship(gi) || int8_t(g.u8(kGeneSet + u)) != kind) continue;
        const MenuItem& it = sl.items[size_t(g.i32(kGeneItem + 4 * u))];
        int32_t sz = get(rec(gi, 5));
        d.sprite(2, {3, 0x1B0, 0x1B0, 0x1C4, 0x1C4, it.x + fx, it.y + fy}, {0x400, sz, sz, 0, 0, 2}, 0);
    }
}

}  // namespace game
