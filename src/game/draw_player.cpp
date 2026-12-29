// The player side's drawing (Stage::Draw 0x82218B10's calls on the player object).
#include "game/draw.h"
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/trig.h"
#include "core/intmath.h"
#include <array>

namespace game {

using core::add;
using core::mul;

namespace {

int32_t q32(int32_t a, int32_t b) { return core::div(a, b); }   // divw
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }

// 0x82161560: the n segments of ricochet spark i as ship 7/8 draw them. Each segment has an angle,
// a length and a distance from the spark's place (nibbles of the spark's +0x2DC word, scaled into the
// table's ranges); it grows out as the spark ages. Out: (x0, y0, x1, y1, list) per segment.
struct Seg { int32_t x0, y0, x1, y1, list; };
int32_t spark_segments(EnemyContext& c, int32_t i, int32_t n, uint32_t table, Seg* out) {
    const PlayerGuess& p = *c.player;
    auto t = [&](int32_t k) { return hit_tables::at(table + 4 * uint32_t(k)); };
    int32_t rate = c.world->frame_rate();
    int32_t x = p.sparks_raw[size_t(4 * i)], y = p.sparks_raw[size_t(4 * i + 1)], bits = p.sparks_raw[size_t(4 * i + 2)];
    int32_t age = add(q32(mul(rate, 150), 30), -p.sparks_raw[size_t(100 + i)]);
    int32_t x3 = mul(x, 3), y3 = mul(y, 3);
    for (int32_t k = 0, s = 8; k < n; k++, s += 4) {
        auto nib = [&](int32_t sh) { return (bits >> (sh & 31)) & 15; };
        int32_t ang = add(q32(mul(nib(s - 8), add(t(1), -t(0))), 15), t(0));
        int32_t len = add(q32(mul(nib(s - 4), add(t(3), -t(2))), 15), t(2));
        int32_t dist = add(q32(mul(nib(s), add(t(5), -t(4))), 15), t(4));
        int32_t co = core::icos(ang), si = core::isin(ang);
        int32_t r30 = mul(rate, 30);
        int32_t x0 = add(q32(mul(mul(mul(co, dist), age), 30), r30) >> 8, x3);
        int32_t y0 = add(q32(mul(mul(mul(si, dist), age), 30), r30) >> 8, y3);
        out[k] = {x0, y0, add(mul(co, len) >> 8, x0), add(mul(si, len) >> 8, y0),
                  q32(mul(rate, 120), 30) <= age ? 1 : 0};
    }
    return n;
}

// 0x82161818: ship 7/8's sparks, n segments each from the table
void spark_shapes(EnemyContext& c, DrawList& d, int32_t n, uint32_t table) {
    for (int32_t i = 0; i < 25; i++) {
        if (c.player->sparks_raw[size_t(100 + i)] <= 0) continue;
        Seg seg[16];
        int32_t m = spark_segments(c, i, n, table, seg);
        for (int32_t k = 0; k < m; k++) d.line(seg[k].x0, seg[k].y0, seg[k].x1, seg[k].y1, 0, d.colour, seg[k].list, 1);
    }
}

}  // namespace

// 0x821DDB68: the ricochet sparks (0x821DD9F0 makes them), in the ship's shape: a line (ships 0, 4,
// 6), a diamond (1, 3), a box (2), an ellipse (5), segments flying out (7, 8). Shrinking with the timer:
// q = 5 - timer / rate. dim: drawn grey (the pause).
void draw_sparks(EnemyContext& c, DrawList& d, int32_t dim) {
    const PlayerGuess& p = *c.player;
    d.set_colour(dim == 0 ? 0xFFFFFF : 0xC1C1C1);
    int32_t ship = p.mode_04;
    if (ship == 7) return spark_shapes(c, d, 5, 0x820230A0);
    if (ship == 8) return spark_shapes(c, d, 1, 0x82023760);
    if (ship != 0 && ship != 1 && ship != 2 && ship != 3 && ship != 4 && ship != 5 && ship != 6) return;
    for (int32_t i = 0; i < 25; i++) {
        int32_t r30 = mul(c.world->frame_rate(), 30);
        int32_t t = q32(mul(p.sparks_raw[size_t(100 + i)], 30), r30);
        if (t <= 0) continue;
        const int32_t* s = &p.sparks_raw[size_t(4 * i)];
        int32_t q = add(5, -t), x = s[0], y = s[1];
        int32_t q8 = mul(q, 8), q4 = mul(q, 4), q16 = mul(q, 16);
        switch (ship) {
        case 0: case 4: case 6: d.wline(s[0], s[1], s[2], s[3]); break;
        case 1:
            d.wline(x, add(y, -q4), add(x, q8), y);
            d.wline(add(x, q8), y, x, add(y, q4));
            d.wline(x, add(y, q4), add(x, -q8), y);
            d.wline(add(x, -q8), y, x, add(y, -q4));
            break;
        case 3:
            d.wline(x, add(y, -q8), add(x, q8), y);
            d.wline(add(x, q8), y, x, add(y, q8));
            d.wline(x, add(y, q8), add(x, -q8), y);
            d.wline(add(x, -q8), y, x, add(y, -q8));
            break;
        case 2: d.wbox(add(x, -q8), add(y, -q4), q16, q8); break;
        case 5: d.wellipse(add(x, -q8), add(y, -q4), q16, q8, 0, 360); break;
        }
    }
}

// 0x8221C968: the dropped items: 36x36 frames of texture 3, the frame from the item's clock
void draw_items(EnemyContext& c, DrawList& d) {
    const PlayerGuess& p = *c.player;
    for (size_t i = 0; i < 6; i++) {
        if (p.items_raw[i] != 1) continue;
        int32_t r30 = mul(c.world->frame_rate(), 30);
        int32_t f = q32(mul(p.items_raw[30 + i], 30), r30) >> 1;
        d.sprite(1, {3, mul(add(f, 10), 36), 0x1D4, mul(add(f, 11), 36), 0x1F8, p.items_raw[6 + 2 * i] >> 8, p.items_raw[7 + 2 * i] >> 8},
                 {0x6600, 36, 36, 0, 5, 0}, 1);
    }
}

// 0x822287E8: ship 4's two lock-ons while they hold (state 5 and up): rings shrinking with the
// lock-on's timer, white and grey by turns
void draw_ship4_rings(EnemyContext& c, DrawList& d, int32_t dim) {
    if (c.player->mode_04 != 4) return;
    LockOnsGuess& l = *c.locks;
    auto w = [&](uint32_t off) { return *l.word(off); };
    for (uint32_t n = 0; n < 2; n++) {
        int32_t st = w(0x648 + 4 * n);
        if (st == 0 || st < 5) continue;
        int32_t v = w(0x690 + 4 * n), s = v >> 8;
        if (s < 2) continue;
        int32_t x = w(0x650 + 8 * n) >> 8, y = w(0x654 + 8 * n) >> 8;
        int32_t grey = dim;
        auto ring = [&](int32_t r) { d.push(builder::kB44A0, {x, y, 0x6C00, r / 2, grey == 0 ? 0xFFFFFF : 0xC1C1C1, 0, 0}); };
        ring(s);
        int32_t k = q32(mul(mul(w(0x6A4 + 4 * n) >> 1, v) >> 3, 30), mul(c.world->frame_rate(), 30));
        int32_t r = add(s, -k);
        for (int i = 0; i < 3; i++) {
            if (r < 2) continue;
            grey ^= 1;
            ring(r);
            r = q32(mul(r, 2), 3);
        }
    }
}

// 0x82161488: ships 6-8's body, frame n of their row at 0x820223D8 (u, v, w, h; 72 apart, the dim one
// 72 below), mirrored with flip, drawn at scale/1000. (The original takes h from row "frame", not the ship's.)
static void body678(DrawList& d, int32_t ship, int32_t x, int32_t y, int32_t frame, bool flip, int32_t dim, int32_t wait, int32_t scale) {
    uint32_t row = 0x820223D8 + 16 * uint32_t(ship - 6);
    int32_t w = hit_tables::at(row + 8), v = hit_tables::at(row + 4);
    int32_t u0 = add(hit_tables::at(row), mul(frame, 0x48)), u1 = add(w, u0);
    if (flip) std::swap(u0, u1);
    int32_t h = hit_tables::at(0x820223E4 + 16 * uint32_t(frame)), top = add(mul(dim, 0x48), v);
    d.sprite(1, {0xC, u0, top, u1, add(h, top), x, y},
             {0x6600, q32(mul(w, scale), 1000), q32(mul(hit_tables::at(row + 12), scale), 1000), 0, wait, 1}, 0);
}

void draw_ship(EnemyContext& c, DrawList& d, int32_t ship, int32_t x, int32_t y, int32_t tilt, int32_t dim, int32_t mode) {
    const PlayerGuess& p = *c.player;
    int32_t wait = mode != 0 ? 3 : p.wait_2c != 0 ? 1 : 0;
    bool wide = c.g_d804_guess == 2 || c.g_d804_guess == 3;
    if (p.f_30 == 2) {   // dying
        if (ship == 9) {
            int32_t f = (q32(mul(p.death_120, 30), mul(c.world->frame_rate(), 30)) >> 1) & 1;
            int32_t u = mul(f, 0x48), v0 = add(mul(dim, 0x30), 0x2C8), v1 = add(mul(dim, 0x30), 0x2F8);
            if (wide) return d.sprite(2, {0xC, add(u, 0x302), v0, add(u, 0x34A), v1, mul(add(x, 0x5D), 3), mul(y, 3)}, {0x6600, 72, 48, 0, 0, 2}, 0);
            return d.sprite(1, {0xC, add(u, 0x302), v0, add(u, 0x34A), v1, x, y}, {0x6600, 72, 48, 0, 0, 2}, 0);
        }
        for (size_t i = 0; i < 10; i++) {   // the pieces flying apart
            const int32_t* s = &p.shape_80[4 * i];
            if (s[0] < s[2]) d.line7({s[0], s[1], s[2], s[3], 0x6600, dim == 0 ? 0xFFFFFF : 0xC1C1C1, 0}, 1);
        }
        if (q32(mul(c.world->frame_rate(), 60), 30) < p.death_120) return;
    }
    if (ship == 0x20) {
        if (dim == 0) d.sprite(1, {3, 0x438, 0x48, 0x45C, 0x6C, x, y}, {0x6600, 36, 36, 0, 0, 2}, 0);
        else d.sprite(1, {3, 0x45C, 0x48, 0x480, 0x6C, x, y}, {0x6600, 36, 36, 0, 1, 2}, 0);
        return;   // (no marks)
    } else if (ship >= 0 && ship <= 5) {
        // 45x45 frames in 72-pixel cells: the ship's column, five tilts (the outer two mirrored)
        int32_t base = (ship % 3) * 0xD8, row = ship < 3 ? 7 : 9, bottom = ship < 3 ? 0x225 : 0x2B5;
        int32_t u0, u1;
        if (tilt < -0x17F) u0 = 0x90, u1 = 0xBD;
        else if (tilt < -0xFF) u0 = 0x48, u1 = 0x75;
        else if (tilt < 0x100) u0 = 0, u1 = 0x2D;
        else if (tilt < 0x180) u0 = 0x75, u1 = 0x48;
        else u0 = 0xBD, u1 = 0x90;
        d.sprite(1, {3, base + u0, mul(add(dim, row), 0x48), base + u1, add(mul(dim, 0x48), bottom), x, y}, {0x6600, 45, 45, 0, wait, 1}, 0);
        if (ship == 5) {   // its two side pods
            int32_t v0 = mul(add(dim, 8), 0x24), v1 = mul(add(dim, 9), 0x24);
            d.sprite(1, {3, 0x318, v0, 0x33C, v1, add(x, -0x10), y}, {0x6600, 36, 36, 0, wait, 1}, 0);
            d.sprite(1, {3, 0x318, v0, 0x33C, v1, add(x, 0x10), y}, {0x6600, 36, 36, 0, wait, 1}, 0);
        }
    } else if (ship == 6 || ship == 7) {   // 0x82161998 / 0x82166858: three frames, by the global 0x8256D808
        int32_t g = c.pglobals ? c.pglobals->g_d808 : 0;
        body678(d, ship, x, y, (g / 2) % 3, false, dim, wait, 1000);
    } else if (ship == 8) {   // 0x82179580: the frame by the tilt, then its four beam ends
        int32_t frame = 0;
        bool flip = false;
        if (tilt <= -0x180) frame = 2;
        else if (tilt <= -0x100) frame = 1;
        else if (tilt >= 0x180) frame = 2, flip = true;
        else if (tilt >= 0x100) frame = 1, flip = true;
        body678(d, 8, x, y, frame, flip, dim, wait, 1000);
        int32_t sz = q32(mul(1000, 45), 1000), turn = p.f_4c8[(0x50C - 0x4C8) / 4];   // (the player's tilt, 0x8256D840)
        for (uint32_t r = 0; r < 4; r++) {
            uint32_t row = 0x82023730 + 12 * r;
            int32_t ox = hit_tables::at(row), oy = hit_tables::at(row + 4), ang = hit_tables::at(row + 8);
            d.sprite(1, {0xC, 0x2D0, add(mul(dim, 0x48), 0x242), 0x2FD, add(mul(dim, 0x48), 0x26F), add(ox, x), add(y, oy)},
                     {0x6600, sz, sz, mul(ang, turn) >> 8, wait, 1}, 0);
        }
    } else {
        int32_t v0 = add(mul(dim, 0x30), 0x2C8), v1 = add(mul(dim, 0x30), 0x2F8);
        if (wide) d.sprite(2, {0xC, 0x2D1, v0, 0x301, v1, mul(add(x, 0x5D), 3), mul(y, 3)}, {0x6600, 48, 48, 0, wait, 1}, 0);
        else d.sprite(1, {0xC, 0x2D1, v0, 0x301, v1, x, y}, {0x6600, 48, 48, 0, wait, 1}, 0);
    }
    for (size_t i = 0; i < 6; i++) {   // the level-up marks: boxes shrinking in
        int32_t t = p.timers_68[i];
        if (t <= 0) continue;
        int32_t l = 0x1AB / t, mx = p.marks_38[2 * i], my = p.marks_38[2 * i + 1];
        d.box7({add(mx, -l), add(my, -l), add(add(mx, l), -1), add(add(my, l), -1), 0x6A00, 0xFFFFFF, 0});
    }
}

// 0x82212BF8: the stage-end sparks (16 of 10 words, 0x82213EB0 makes them): a path of three lines
// (x, y at words 2..9) drawn up to y = the spark's age * 4, a 20x20 spark at its head; with fade, a
// rectangle over the screen growing white from t = 30 to 90
void draw_end_sparks(EnemyContext& c, DrawList& d, const std::array<int32_t, 160>& sp, int32_t t, int32_t fade) {
    if (fade != 0 && t > 30) {
        int32_t col = t < 90 ? mul(q32(mul(add(t, -30), 255), 60), 0x10101) : 0xFFFFFF;
        d.rect({0, 0, 0x1AB, 0xF0, 0, col, 2}, 0, 0);
    }
    auto ln = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1) { d.line(x0, y0, x1, y1, 0, 0xFFFFFF, 0, 0); };
    auto head = [&](int32_t x, int32_t y) { d.sprite(1, {3, 0x168, 0x1B0, 0x17C, 0x1C4, x, y}, {0, 20, 20, 0, 0, 2}, 0); };
    for (size_t k = 0; k < 16; k++) {
        const int32_t* e = &sp[10 * k];
        int32_t L = int32_t(uint32_t(add(q32(mul(e[1], 30), mul(c.world->frame_rate(), 30)), -e[0])) << 2);
        if (L <= 0) continue;
        if (L <= e[5]) {
            ln(e[2], e[3], e[4], add(L, -2));
            head(e[4], add(L, 1));
            continue;
        }
        ln(e[2], e[3], e[4], e[5]);
        if (L <= e[7]) {
            int32_t x = e[6] < e[4] ? add(add(e[4], -L), e[5]) : add(add(e[4], -e[5]), L);
            ln(e[4], e[5], e[6] < e[4] ? add(x, 2) : add(x, -2), add(L, -2));
            head(x, add(L, 1));
            continue;
        }
        ln(e[4], e[5], e[6], e[7]);
        if (L <= e[9]) {
            ln(e[6], e[7], e[8], add(L, -2));
            head(e[8], L);
            continue;
        }
        ln(e[6], e[7], e[8], e[9]);
    }
}

// 0x821DB528: the stage-end picture (while the player's +0x1C8 is set; 0x821DB908 runs it): the blasts
// as sprites of texture 3 (sizes per kind and frame from 0x8202B4A8), then over a white (state 3:
// black at first) screen the ship, the sparks (state 2), and the blasts turning to rings (state 4)
void draw_stage_end(EnemyContext& c, DrawList& d, int32_t dim) {
    const PlayerGuess& p = *c.player;
    if (p.f_1c8 == 0) return;
    const ExplosionsGuess& e = *c.explosions;
    const auto& r = e.end_raw;
    auto size = [](int32_t i) { return hit_tables::at(0x8202B4A8u + 4 * uint32_t(i)); };
    auto blast = [&](int32_t x, int32_t y, int32_t sz, int32_t w4) {
        d.sprite(0, {3, 0x360, 0xD8, 0x480, 0x1F8, x, y}, {0x6A00, sz, sz, 0, w4, 2}, 0);
    };
    int32_t rate = c.world->frame_rate(), t = e.end_3968;
    int32_t frame = q32(mul(t, 30), mul(rate, 30));
    d.set_colour(dim == 0 ? 0xFFFFFF : 0xC1C1C1);
    int32_t st = r[0];
    if (st == 1 || st == 2)
        for (size_t i = 0; i < 49; i++)
            if (r[2 + i] != -1) blast(r[53 + 2 * i], r[54 + 2 * i], size(mul(r[2 + i], 47)), 0);
    if (st == 3 || st == 4 || st == 5) {
        d.set_colour(st == 3 && !(q32(mul(rate, 60), 30) < t) ? 0 : 0xFFFFFF);
        d.rect({0, 0, 0x1AB, 0xF0, 0x7000, d.colour, 0}, 0, 0);
        draw_ship(c, d, p.mode_04, p.pos_x_guess >> 8, p.pos_y_guess >> 8, p.speed_x_20, dim, 1);
    }
    if (st == 2) return draw_end_sparks(c, d, e.end_sparks, add(90, -frame), 0);
    if (st != 4) return;
    d.set_colour(dim != 0 ? 0xC1C1C1 : 0);
    for (size_t i = 0; i < 50; i++) {
        if (r[1 + i] == -1) continue;
        int32_t sz = size(add(frame, mul(r[1 + i], 47))), x = r[51 + 2 * i], y = r[52 + 2 * i];
        if (t != 0 && q32(mul(rate, 60), 30) < t) d.wellipse(add(x, -(sz >> 1)), add(y, -(sz >> 1)), sz, sz, 0, 360);
        else blast(x, y, sz, 3);
    }
    if (q32(mul(rate, 90), 30) <= t) {
        int32_t sz = hit_tables::at(0x8202B6DCu + 4 * uint32_t(frame));
        d.wellipse(add(r[51], -(sz >> 1)), add(r[52], -(sz >> 1)), sz, sz, 0, 360);
    }
}

// 0x82228978: the ship's shots and lock-ons, per ship (all in the lock-ons object)
// 0x82166A48: ship 7's pods (+0x10A8: byte on, x, y; 28 apart, +0x116C of them) while the ship is in play
void draw_ship7_pods(EnemyContext& c, DrawList& d, int32_t dim, int32_t wait) {
    if (c.player->f_30 != 1) return;
    LockOnsGuess& l = *c.locks;
    for (int32_t n = 0; n < *l.word(0x116C); n++) {
        uint32_t o = 0x10A8 + 28 * uint32_t(n);
        const int32_t* p = l.word(o);
        if (!p || !l.word(o + 8)) break;   // (a wild count: past the lock-ons)
        if ((uint32_t(*p) >> 24) != 1) continue;
        d.sprite(1, {0xC, 0x1B0, add(mul(dim, 0x48), 0x242), 0x1DD, add(mul(dim, 0x48), 0x26F), *l.word(o + 4) >> 8, *l.word(o + 8) >> 8},
                 {0x6600, 45, 45, 0, wait, 1}, 0);
    }
}

void draw_shots(EnemyContext& c, DrawList& d, int32_t dim) {
    LockOnsGuess& l = *c.locks;
    auto w = [&](uint32_t off) { return *l.word(off); };
    int32_t col = dim == 0 ? 0xFFFFFF : 0xC1C1C1;
    int32_t ship = c.player->mode_04;
    int32_t rate30 = mul(c.world->frame_rate(), 30);
    auto small = [&](int32_t x, int32_t y) {   // the 18x36 shot of ships 0 and 5
        d.sprite(1, {3, 0x29A, mul(add(dim, 8), 0x24), 0x2AC, mul(add(dim, 9), 0x24), x, y}, {0x6800, 18, 36, 0, 0, 2}, 0);
    };
    auto seg = [&](uint32_t o, int32_t z) {   // a line from the four words at o (1/256 pixels)
        d.line7({w(o) >> 8, w(o + 4) >> 8, w(o + 8) >> 8, w(o + 12) >> 8, z, col, 0}, 0);
    };
    switch (ship) {
    case 0:
        for (uint32_t i = 0; i < 10; i++) {
            int32_t k = w(4 * i), x = w(0x28 + 8 * i) >> 8, y = w(0x2C + 8 * i) >> 8;
            if (k == 1) small(x, y);
            else if (k == 2) small(add(x, -5), y), small(add(x, 5), y);
            else if (k == 3) small(add(x, -5), y);
            else if (k == 4) small(add(x, 5), y);
        }
        return;
    case 1:   // two chains of three links (+0xFC.. points), while +0x144 / +0x148 is set
        for (uint32_t n = 0; n < 2; n++) {
            if (w(0x144 + 4 * n) == 0) continue;
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t o = 0xFC + 8 * (4 * n + k);
                if (w(o) != w(o + 8) || w(o + 4) != w(o + 12)) seg(o, 0x6600);
            }
        }
        return;
    case 2:   // four beams while their timer runs
        for (uint32_t n = 0; n < 4; n++)
            if (w(0x1D4 + 8 * n) > 0) seg(0x154 + 16 * n, 0x6600);
        return;
    case 3: {   // the lock-ons: a turning triangle on each locked enemy, then the webs
        auto count = [&] { return hit_tables::at(0x82037890u + 4 * uint32_t(c.player->f_28)); };
        for (int32_t i = 0; i < count(); i++) {
            uint32_t o = 4 * uint32_t(i);
            int32_t grp = w(0x53C + o), k = w(0x55C + o), list = w(0x4FC + o);
            if (w(0x5DC + o) == 0 || grp < 0) continue;
            const EnemyGroup* g = list == 0 ? &(*c.attached)[size_t(grp)] : list == 1 ? &(*c.groups)[size_t(grp)] : nullptr;
            if (!g || !(k < g->count)) continue;
            int32_t rad = w(0x5FC + o) == 0 ? 0x14 : 0x18, a = w(0x61C + o);
            int32_t px = g->x[size_t(k)], py = g->y[size_t(k)];
            auto pt = [&](int32_t ang, int32_t& x, int32_t& y) {
                x = add(mul(core::icos(ang), rad), px) >> 8, y = add(mul(core::isin(ang), rad), py) >> 8;
            };
            int32_t x0, y0, x1, y1, x2, y2;
            pt(add(a, 0x3F), x0, y0), pt(add(a, 0x93), x1, y1), pt(add(a, 0xE7), x2, y2);
            d.line7({x0, y0, x1, y1, 0x6C00, col, 1}, 0);
            d.line7({x1, y1, x2, y2, 0x6C00, col, 1}, 0);
            d.line7({x2, y2, x0, y0, 0x6C00, col, 1}, 0);
        }
        for (int32_t i = 0; i < count(); i++) {
            if (w(0x5BC + 4 * uint32_t(i)) != 1) continue;
            for (uint32_t k = 0; k < 9; k++) seg(0x1FC + 8 * (10 * uint32_t(i) + k), 0x6600);
        }
        return;
    }
    case 4:   // the two lock-ons while they fly (state 1-4): three frames, then the open one
        for (uint32_t n = 0; n < 2; n++) {
            int32_t st = w(0x648 + 4 * n);
            if (st == 0 || st > 4) continue;
            int32_t x = w(0x650 + 8 * n) >> 8, y = w(0x654 + 8 * n) >> 8;
            int32_t f = q32(mul(w(0x698 + 4 * n), 30), rate30);
            if (f < 3) d.sprite(1, {3, mul(add(f, 19), 36), 0x144, mul(add(f, 20), 36), 0x168, x, y}, {0x6C00, 36, 36, 0, 0, 2}, 0);
            else d.sprite(1, {3, 0x2D0, 0x168, 0x2F4, 0x144, x, y}, {0x6C00, 36, 36, 0, 0, 2}, 0);
        }
        return;
    case 5:   // 12 shots: the plain one, or three spinning kinds (two frames, turned by the timer)
        for (uint32_t m = 0; m < 12; m++) {
            int32_t k = w(0x92C + 4 * m), x = w(0x95C + 8 * m) >> 8, y = w(0x960 + 8 * m) >> 8;
            if (k == 0) continue;
            if (k == 1) { small(x, y); continue; }
            if (k < 2 || k > 4) continue;
            int32_t tm = w(0xA1C + 4 * m);
            int32_t rot = int32_t(uint32_t(tm) << 9 & 0xFFFFFC00u);
            int32_t u = 0x1F8 + 0x48 * (k - 2) + ((q32(mul(tm, 30), rate30) & 1) ? 0x24 : 0);
            d.sprite(1, {3, u, mul(add(dim, 12), 36), u + 0x24, mul(add(dim, 13), 36), x, y}, {0x6800, 36, 36, rot, 0, 2}, 0);
        }
        return;
    case 6: {   // 0x82161E68: the field ring (+0xAE0 x, y, radius), then 0x82161B60's 30 bolts
        if (w(0xAE8) > 0) d.ring(w(0xAE0) >> 8, w(0xAE4) >> 8, 0x6C00, w(0xAE8) >> 8, col, 1);
        bool thick = ((uint32_t(w(0xAF4)) >> 8) & 0xFF) != 0;   // (the byte +0xAF6)
        auto mag = [](int32_t v) { int32_t m = v >> 31; return int32_t(uint32_t(v ^ m) - uint32_t(m)); };
        for (uint32_t n = 0; n < 30; n++) {   // +0xAF8: x0, y0, x1, y1, life; drawn x3 (the 1280 frame)
            uint32_t o = 0xAF8 + 20 * n;
            if (w(o + 16) <= 0) continue;
            int32_t x0 = mul(w(o) >> 8, 3), y0 = mul(w(o + 4) >> 8, 3), x1 = mul(w(o + 8) >> 8, 3), y1 = mul(w(o + 12) >> 8, 3);
            d.line7({x0, y0, x1, y1, 0x6600, col, 0}, 1);
            if (!thick) continue;
            bool steep = mag(sub(x1, x0)) <= mag(sub(y1, y0));   // a steep bolt doubles sideways, a flat one up and down
            int32_t ox = steep ? 1 : 0, oy = steep ? 0 : 1;
            d.line7({add(ox, x0), add(oy, y0), add(ox, x1), add(oy, y1), 0x6600, col, 0}, 1);
            d.line7({sub(x0, ox), sub(y0, oy), sub(x1, ox), sub(y1, oy), 0x6600, col, 0}, 1);
        }
        return;
    }
    case 7: {   // 0x82166B08: the two shots and the pods' seven, six frames by 0x8256D808; then the pods
        int32_t g = c.pglobals ? c.pglobals->g_d808 : 0;
        uint32_t row = 0x82023040 + 16 * uint32_t(g % 6);
        int32_t u = hit_tables::at(row), v = hit_tables::at(row + 4), fw = hit_tables::at(row + 8), fh = hit_tables::at(row + 12);
        auto shot = [&](uint32_t o) {   // the record at o: byte on, x, y
            const int32_t* p = l.word(o);
            if (!p || (uint32_t(*p) >> 24) != 1) return;
            d.sprite(1, {0xC, u, v, add(u, fw), add(v, fh), w(o + 4) >> 8, w(o + 8) >> 8}, {0x6800, fw, fh, 0, 0, 2}, 0);
        };
        for (uint32_t n = 0; n < 2; n++) shot(0xF88 + 28 * n);
        for (int32_t n = 0; n < w(0x116C); n++) {
            if (!l.word(0xFC8 + 28 * uint32_t(n))) break;   // (a wild count: past the lock-ons)
            shot(0xFC0 + 28 * uint32_t(n));
        }
        draw_ship7_pods(c, d, dim, c.player->wait_2c != 0);
        return;
    }
    case 8:   // 0x82172598: the four beams while they're out
        if (w(0x1174) > 0)
            for (uint32_t b = 0; b < 4; b++) seg(0x117C + 16 * b, 0x6600);
        return;
    default:   // ship 9 (and any other): its one shot
        if (w(0xAD8) <= 0) return;
        int32_t v0 = add(mul(dim, 0x18), 0x2C8), v1 = add(mul(dim, 0x18), 0x2E0), x = w(0xAC8) >> 8, y = w(0xACC) >> 8;
        int32_t g = c.g_d804_guess;
        if (g == 2 || g == 3 || g == 4) d.sprite(2, {0xC, 0x391, v0, 0x3A9, v1, mul(add(x, 0x5D), 3), mul(y, 3)}, {0x6800, 24, 24, 0, 0, 2}, 0);
        else d.sprite(1, {0xC, 0x391, v0, 0x3A9, v1, x, y}, {0x6800, 24, 24, 0, 0, 2}, 0);
    }
}

namespace {
// slw: 1 << n by the low 6 bits of n (0 from 32 up)
int32_t shl1(int32_t n) { uint32_t k = uint32_t(n) & 63; return k < 32 ? int32_t(1u << k) : 0; }
}  // namespace

// 0x821D9F90: the explosions object's effects. Each blast piece: its frame = timer / rate; frame 0
// and 1-2 a sprite of texture 3 (sized by kind and frame, 0x8202B4A8), later a circle that size.
void draw_explosions(EnemyContext& c, DrawList& d, int32_t dim) {
    ExplosionsGuess& e = *c.explosions;
    auto w = [&](uint32_t off) { const int32_t* p = e.word(off); return p ? *p : 0; };
    int32_t rate30 = mul(c.world->frame_rate(), 30);
    int32_t col = dim == 0 ? 0xFFFFFF : 0xC1C1C1;
    d.set_colour(col);
    auto frame_of = [&](int32_t timer) { return q32(mul(timer, 30), rate30); };
    auto piece = [&](int32_t kind, int32_t f, uint32_t at, bool need_size) {
        int32_t sz = hit_tables::at(0x8202B4A8u + 4 * uint32_t(add(mul(kind, 47), f)));
        if (need_size && sz <= 0) return;
        int32_t x = w(at), y = w(at + 4);
        if (f == 0) d.sprite(0, {3, 0x360, 0xD8, 0x480, 0x1F8, x, y}, {0x6A00, sz, sz, 0, 0, 0}, 1);
        else if (f < 3) d.sprite(0, {3, 0x360, 0xD8, 0x480, 0x1F8, x, y}, {0x6A00, sz, sz, 0, 1, 0}, 1);
        else d.wellipse(add(x, -(sz >> 1)), add(y, -(sz >> 1)), sz, sz, 0, 360);
    };
    // groups whose pieces share a kind and a timer
    for (uint32_t i = 0; i < 10; i++)   // small blasts
        if (w(4 * i) != -1) piece(w(4 * i), frame_of(w(0x78 + 4 * i)), 0x28 + 8 * i, false);
    for (uint32_t j = 0; j < 15; j++) {   // bursts: up to 5 pieces
        int32_t k = w(0xA0 + 4 * j);
        if (k == -1) continue;
        int32_t f = frame_of(w(0x334 + 4 * j));
        for (int32_t p = 0; p < w(0x370 + 4 * j); p++) piece(k, f, 0xDC + 8 * (5 * j + uint32_t(p)), false);
    }
    for (uint32_t j = 0; j < 15; j++) {   // 8 pieces
        int32_t k = w(0x3AC + 4 * j);
        if (k == -1) continue;
        int32_t f = frame_of(w(0x7A8 + 4 * j));
        for (uint32_t p = 0; p < 8; p++) piece(k, f, 0x3E8 + 8 * (8 * j + p), false);
    }
    // groups whose pieces have their own timers (skipped while < 0)
    auto own = [&](uint32_t kind_at, uint32_t count_at, uint32_t timer_at, uint32_t xy_at, int32_t n, bool per_kind, bool need_size) {
        if (w(kind_at) == -1) return;
        int32_t cnt = count_at ? w(count_at) : n;
        for (int32_t p = 0; p < cnt; p++) {
            uint32_t u = uint32_t(p);
            int32_t tm = w(timer_at + 4 * u), f = frame_of(tm);
            if (tm < 0) continue;
            piece(w(per_kind ? kind_at + 4 * u : kind_at), f, xy_at + 8 * u, need_size);
        }
    };
    for (uint32_t j = 0; j < 15; j++) own(0x7E4 + 4 * j, 0xDFC + 4 * j, 0xBE0 + 32 * j, 0x820 + 64 * j, 0, false, false);
    for (uint32_t j = 0; j < 15; j++) own(0xE38 + 4 * j, 0x1450 + 4 * j, 0x1234 + 32 * j, 0xE74 + 64 * j, 0, false, false);
    for (uint32_t r = 0; r < 5; r++) own(0x148C + 36 * r, 0, 0x16A8 + 36 * r, 0x1540 + 72 * r, 9, true, false);
    for (uint32_t s = 0; s < 5; s++) own(0x1770 + 4 * s, 0, 0x18C4 + 32 * s, 0x1784 + 64 * s, 8, false, false);
    for (uint32_t r = 0; r < 2; r++) own(0x1978 + 36 * r, 0, 0x1A50 + 36 * r, 0x19C0 + 72 * r, 9, true, false);
    for (uint32_t r = 0; r < 2; r++) own(0x1AA0 + 68 * r, 0, 0x1C38 + 68 * r, 0x1B28 + 136 * r, 17, true, false);
    for (uint32_t r = 0; r < 2; r++) own(0x1CC8 + 68 * r, 0x1EF0 + 4 * r, 0x1E60 + 68 * r, 0x1D50 + 136 * r, 0, true, true);
    for (uint32_t r = 0; r < 2; r++) own(0x1EF8 + 164 * r, 0x2420 + 4 * r, 0x22D0 + 164 * r, 0x2040 + 328 * r, 0, true, false);
    // 3 turning sparks: 4 arms of short lines around four points each, a growing number of them
    for (uint32_t n = 0; n < 3; n++) {
        int32_t f = frame_of(w(0x2494 + 4 * n));
        if (f < 0) continue;
        int32_t end = f < 20 ? f : 20, a = w(0x2488 + 4 * n);
        for (int32_t i = mul(f % 20, f / 20); i < end; i++)
            for (uint32_t k = 0; k < 4; k++) {
                uint32_t m = 4 * n + k;
                int32_t x = w(0x2428 + 8 * m), y = w(0x242C + 8 * m);
                int32_t A = add(add(a, mul(-2, i)), 64 * int32_t(k)) & 0xFF, B = add(add(a, -i), 64 * int32_t(k)) & 0xFF;
                d.line7({add(mul(core::icos(B), mul(i, 16)) >> 8, x), add(mul(core::isin(B), mul(i, 16)) >> 8, y),
                         add(mul(core::icos(A), mul(i, 8)) >> 8, x), add(mul(core::isin(A), mul(i, 8)) >> 8, y), 0x6A00, col, 0}, 0);
            }
    }
    for (uint32_t i = 0; i < 30; i++) {   // boxes shrinking in
        int32_t tm = w(0x2590 + 4 * i);
        if (tm <= 0) continue;
        int32_t l = q32(24, tm), x = w(0x24A0 + 8 * i), y = w(0x24A4 + 8 * i);
        d.box7({add(x, -l), add(y, -l), add(add(x, l), -1), add(add(y, l), -1), 0x6A00, col, 0});
    }
    // the screen-wide beam (+0x2608 its state, +0x260C its y, +0x2610 its timer)
    int32_t st = w(0x2608), by = w(0x260C), f = frame_of(w(0x2610));
    if (st == 1) {
        int32_t h = shl1(f);
        d.line7({0, add(by, -h), 0x1AB, add(by, -h), 0x6200, 0xFFFFFF, 0}, 0);
        d.line7({0, add(by, h), 0x1AB, add(by, h), 0x6200, 0xFFFFFF, 0}, 0);
    } else if (st == 2 || st == 3) {
        int32_t sh = st == 2 ? 1 : 2, h = add(mul(f & (st == 2 ? 1 : 3), shl1(f >> sh)) >> sh, shl1(f >> sh));
        if (st == 3 && h > 360) h = 360;
        d.rect({0, add(by, -h), 0x1AB, add(by, h), 0x6200, 0xFFFFFF, 0}, 0, 0);
    }
    for (uint32_t i = 0; i < 10; i++) {   // boxes opening from the screen's middle
        int32_t v = w(0x3C00 + 4 * i);
        if (v <= 0) continue;
        int32_t r5 = q32(mul(c.world->frame_rate(), 150), 30);
        int32_t sz = q32(mul(add(q32(mul(rate30, 5), 30), -v), 240), r5);
        int32_t x = add(213, -(mul(sz, 3) >> 1)), y = add(120, -(sz >> 1));
        d.box7({x, y, add(x, mul(sz, 3)), add(y, sz), 0x3E00, col, 0});
    }
}

}  // namespace game
