// The enemy side's drawing (Stage::Draw 0x82218B10's calls on the groups).
#include "game/draw.h"
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <array>
#include <cmath>

namespace game {

using core::add;
using core::mul;

namespace {

int32_t q32(int32_t a, int32_t b) { return core::div(a, b); }   // divw
// element i of a group vector (0 past its end: the heap's spare words)
int32_t at(const std::vector<int32_t>& v, size_t i) { return i < v.size() ? v[i] : 0; }
// fctiwz: a float to an int, toward zero (saturating)
int32_t ftoi(float f) {
    if (std::isnan(f)) return INT32_MIN;
    if (f >= 2147483648.0f) return INT32_MAX;
    if (f < -2147483648.0f) return INT32_MIN;
    return int32_t(f);
}
float f3(int32_t v) { return float(v) * 3.0f; }   // fcfid, frsp, fmuls by 3.0f
int32_t blast_size(int32_t kind) { return hit_tables::at(0x8202AA6Cu + 4 * uint32_t(kind)); }

}  // namespace

// 0x821CB618: the effects some enemy types draw over the enemies: their shot bursts (pieces in the
// explosions object, one slot per group: a circle per piece past kind 2), type 0x0D's rings, type
// 0x48's arcs and type 0x4A's rings.
void draw_enemy_fx(EnemyContext& c, DrawList& d, int32_t dim) {
    ExplosionsGuess& e = *c.explosions;
    auto w = [&](uint32_t word) { const int32_t* p = e.word(4 * word); return p ? *p : 0; };
    int32_t col = dim == 0 ? 0xFFFFFF : 0xC1C1C1;
    int32_t rate30 = mul(c.world->frame_rate(), 30);
    // a burst: the group's slot (checked against the owner table), then n pieces
    struct Burst { int32_t type, state; size_t slot_param; uint32_t owner, kinds, xy; int32_t n; bool need_size; };
    static const Burst kBursts[] = {
        {0x35, 3, 3, 0xC85, 0xC35, 0x2E54, 16, false}, {0x32, 3, 5, 0xA1B, 0x9E9, 0x2614, 10, true},
        {0x33, 2, 5, 0xA99, 0xA71, 0x2884, 8, true}, {0x34, 4, 3, 0xB8F, 0xB3F, 0x2A7C, 16, false},
        {0x36, 4, 5, 0xD21, 0xCEF, 0x322C, 10, true}, {0x38, 2, 4, 0xDBD, 0xD8B, 0x349C, 10, true},
    };
    EnemyGroups& gs = *c.groups;
    for (size_t gi = 0; gi < 200 && gi < gs.size(); gi++) {
        EnemyGroup& g = gs[gi];
        bool burst = false;
        for (const Burst& b : kBursts) {
            if (g.type != b.type) continue;
            burst = true;
            if (at(g.f_cc, 0) != b.state) break;
            int32_t slot = at(g.params, b.slot_param);
            if (w(uint32_t(add(slot, int32_t(b.owner)))) != g.index_guess || slot == -1) break;
            d.set_colour(col);
            for (int32_t k = 0; k < b.n; k++) {
                uint32_t piece = uint32_t(add(mul(slot, b.n), k));
                int32_t kind = w(b.kinds + piece);
                if (kind == -1) continue;
                int32_t sz = blast_size(kind);
                if ((b.need_size && sz <= 0) || kind <= 2) continue;
                uint32_t xy = b.xy + 8 * piece;
                d.wellipse(add(w(xy / 4), -(sz >> 1)), add(w(xy / 4 + 1), -(sz >> 1)), sz, sz, 0, 360);
            }
            break;
        }
        if (burst) continue;
        if (g.type == 0x0D) {
            if (!(at(g.hp, 0) > 0 && at(g.x, 0) == at(g.params, 0) && at(g.params, 1) == 0)) continue;
            d.set_colour(0xC1C1C1);
            for (size_t k = 2; k < 4; k++) {
                int32_t r = q32(mul(at(g.params, k), 60), rate30);
                if (r > 0) d.ring(at(g.x, 0) >> 8, at(g.y, 0) >> 8, 0x6A00, r >> 1, 0xC1C1C1, 0);
            }
        } else if (g.type == 0x48) {
            if (at(g.params, 5) == 0) continue;
            d.set_colour(col);
            for (int32_t yy = at(g.params, 4); yy <= at(g.params, 3); yy = add(yy, 0x2800)) {
                bool top = yy == at(g.params, 4) && yy == add(at(g.y, 0), 0x7800);
                d.wellipse(add(at(g.x, 0) >> 8, -0x50), add(yy >> 8, -0x1E), 0xA0, 0x3C, top ? 0xB4 : 0, top ? 0xB4 : 0x168,
                           int32_t(uint32_t(0x3800 - int32_t(gi)) << 1));
                if (add(yy, 0x2800) < yy) break;   // (wraps: the original would loop on)
            }
        } else if (g.type == 0x4A) {
            for (size_t k = 60; k < 72; k++) {
                int32_t r = q32(mul(at(g.f_ec, k), 30), rate30);
                if (r > 0) d.ring(at(g.x, k), at(g.y, k), 0x7400, r, dim == 0 ? 0xC0C0C0 : 0xC1C1C1, 0);
            }
        }
    }
}

// 0x821CBE18: the enemies' shots (the 100 shot groups), by type
void draw_enemy_shots(EnemyContext& c, DrawList& d, int32_t dim) {
    int32_t rate30 = mul(c.world->frame_rate(), 30);
    auto fr = [&](int32_t v) { return q32(mul(v, 30), rate30); };
    AttachedGroups& gs = *c.attached;
    for (size_t gi = 0; gi < 100 && gi < gs.size(); gi++) {
        EnemyGroup& g = gs[gi];
        int32_t col = dim == 0 ? 0xFFFFFF : 0xC1C1C1;
        size_t n = g.count > 0 ? size_t(g.count) : 0;
        auto X = [&](size_t k) { return at(g.x, k) >> 8; };
        auto Y = [&](size_t k) { return at(g.y, k) >> 8; };
        auto lst = [&](size_t k) { return at(g.f_fc, k) != 0 ? 1 : 0; };
        // a 36x36 sprite of texture 3 per live shot (u0, u1; v by dim)
        auto small = [&](int32_t u0, int32_t u1, int32_t sz, int32_t v1) {
            for (size_t k = 0; k < n; k++)
                if (at(g.f_cc, k) == 1)
                    d.sprite(1, {3, u0, mul(dim, 36), u1, add(mul(dim, 36), v1), X(k), Y(k)}, {0x6800, sz, sz, 0, lst(k), 2}, 0);
        };
        auto beam = [&](size_t k, size_t k2) {   // a line from the shot to params[k], params[k2]
            d.line7({X(k), Y(k), at(g.params, k) >> 8, at(g.params, k2) >> 8, 0x6800, col, lst(k)}, 0);
        };
        auto big = [&](size_t k, int32_t f) {   // texture 0xC: 24x48 by frame (2 mirrored)
            int32_t v0 = add(mul(dim, 48), 0x2C8), v1 = add(mul(dim, 48), 0x2F8);
            int32_t u0 = f == 2 ? 0x3EE : add(mul(f, 24), 0x3BE), u1 = f == 2 ? 0x3D6 : add(mul(f, 24), 0x3D6);
            return std::array<int32_t, 7>{0xC, u0, v0, u1, v1, X(k), Y(k)};
        };
        switch (g.type) {
        case 1: case 5: case 6: case 7: case 0x1D: case 0x20: case 0x30:
            for (size_t k = 0; k < n; k++) {
                int32_t f = at(g.f_cc, k);
                if (f == -1) continue;
                auto a = big(k, f);
                d.sprite(1, {a[0], a[1], a[2], a[3], a[4], a[5], a[6]}, {0x6800, 24, 48, 0, lst(k), 2}, 0);
            }
            break;
        case 2:
            if (at(g.f_cc, 0) == 0) break;
            for (size_t k = 0; k < 3; k++)
                if (at(g.x, k) != at(g.x, k + 1) || at(g.y, k) != at(g.y, k + 1))
                    d.line7({X(k), Y(k), X(k + 1), Y(k + 1), 0x6800, col, lst(0)}, 0);
            break;
        case 3: {
            int32_t f = fr(at(g.f_cc, 0));
            if (f == -1) break;
            auto a = big(0, f);
            d.sprite(1, {a[0], a[1], a[2], a[3], a[4], a[5], a[6]}, {0x6800, 24, 48, at(g.speed_x, 0) > 0 ? 0xC00 : 0x400, lst(0), 2}, 0);   // (turned by its heading)
            break;
        }
        case 4: {
            if (at(g.f_cc, 0) == 0) break;
            int32_t m = fr(at(g.f_ec, 0)), y = Y(0);
            for (int32_t i = 0; i < m; i++, y = add(y, -14))
                d.sprite(1, {3, mul(add(dim, 10), 72), 0x1B0, add(mul(dim, 72), 0x2FD), 0x1DD, X(0), y}, {0x6800, 45, 45, 0, lst(0), 2}, 0);
            break;
        }
        case 8: case 10: case 0xB: case 0xC: case 0xD: case 0xF: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x19: case 0x1A: case 0x1C: case 0x21: case 0x23: case 0x33: case 0x36:
            small(0xFC, 0x112, 22, 0x16);
            break;
        case 9: case 0x17:
            for (size_t k = 0; k < n; k++) if (at(g.f_cc, k) == 1) beam(k, k + 6);
            break;
        case 0xE: case 0x2F:
            for (size_t k = 0; k < n; k++) if (at(g.f_cc, k) == 1) beam(k, k + 4);
            break;
        case 0x14: case 0x15: case 0x28: case 0x2D: {
            int32_t f = fr(at(g.params, 1));
            for (size_t k = 0; k < n; k++, f = add(f, 1) & 3)
                if (at(g.f_cc, k) == 1) {
                    if (f < 3) d.sprite(1, {3, mul(add(f, 13), 36), 0, mul(add(f, 14), 36), 0x24, X(k), Y(k)}, {0x6800, 36, 36, 0, lst(k), 2}, 0);
                    else d.sprite(1, {3, 0x21C, 0, 0x1F8, 0x24, X(k), Y(k)}, {0x6800, 36, 36, 0, lst(k), 2}, 0);
                }
            break;
        }
        case 0x16: case 0x18: case 0x1B: case 0x27: case 0x29: case 0x31: case 0x34: small(0x18C, 0x1B0, 36, 36); break;
        case 0x1E: case 0x32: small(0x168, 0x18C, 36, 36); break;
        case 0x22: case 0x35: small(0x120, 0x144, 36, 36); break;
        case 0x2E: small(0x144, 0x168, 36, 36); break;
        case 0x1F: {
            int32_t s = at(g.f_cc, 0);
            if (s == 0) break;
            if (s == 1) {   // the column (not while dimmed); the frame otherwise
                if (dim != 0) break;
                int32_t x = ftoi(f3(X(0)));
                for (int32_t y = ftoi(f3(Y(0))); y < 0x310; y = add(y, 0x80))
                    d.sprite(2, {5, 0x46E, 0, 0x480, 0x120, x, y}, {0x6B00, 18, 288, 0, 1, 2}, 0);
                break;
            }
            int32_t h = at(g.params, 0) >> 1;
            d.rect({ftoi(std::fmaf(float(add(X(0), -h)), 3.0f, 2.0f)), ftoi(f3(add(Y(0), -0x40))), ftoi(f3(add(X(0), h))), 0x2D6,
                    0x6B00, col, lst(0)}, 1, 0);
            break;
        }
        case 0x24:
            for (size_t k = 0; k < n; k++) {
                if (at(g.f_cc, k) == 0) continue;
                int32_t t = fr(at(g.f_ec, k));
                if ((t & 1) == 0) d.sprite(1, {6, mul(add(t, 0x18), 36), 0x132, mul(add(t, 0x19), 36), 0x19E, X(k), Y(k)}, {0x6C00, 36, 108, 0, lst(k), 2}, 0);
                else d.sprite(1, {6, 900, 0x132, 0x3A8, 0x19E, X(k), Y(k)}, {0x6C00, 36, 108, 0, lst(k), 2}, 0);
            }
            break;
        case 0x25:
            for (size_t k = 0; k < n; k++) {
                if (at(g.f_cc, k) != 1) continue;
                int32_t div = int32_t(uint32_t(q32(240, rate30)) << 8);
                int32_t x1 = add(at(g.x, k), -q32(mul(fr(at(g.speed_x, k)), 0x3200), div)) >> 8;
                int32_t y1 = add(at(g.y, k), -q32(mul(fr(at(g.speed_y, k)), 0x3200), div)) >> 8;
                d.line7({X(k), Y(k), x1, y1, 0x6800, col, lst(k)}, 0);
            }
            break;
        case 0x26:
            for (size_t k = 0; k < n; k++) {
                if (at(g.f_cc, k) != 1) continue;
                int32_t m = int32_t(k % 15), w = (m == 0 || m == 14) ? 0x3600 : 0x1800;
                d.line7({add(at(g.x, k), -(w >> 1)) >> 8, Y(k), add(at(g.x, k), w >> 1) >> 8, Y(k), 0x6800, col, lst(k)}, 0);
            }
            break;
        case 0x2A: case 0x2B: case 0x2C:
            for (size_t k = 0; k < n; k++) {
                if (at(g.f_cc, k) != 1) continue;
                int32_t px = X(k), py = Y(k), l = at(g.params, k), a = at(g.params, k + 4);
                int32_t cx = add(mul(core::icos(a), l) >> 8, px), cy = add(mul(core::isin(a), l) >> 8, py);
                float f1 = f3(px), f2 = f3(cx);
                int32_t y0 = ftoi(f3(py)), y1 = ftoi(f3(cy));
                d.line7({ftoi(f1), y0, ftoi(f2), y1, 0x6800, col, lst(k)}, 1);
                d.line7({ftoi(f1 - 1.0f), y0, ftoi(f2 - 1.0f), y1, 0x6800, col, lst(k)}, 1);
            }
            break;
        default: break;
        }
    }
}

}  // namespace game
