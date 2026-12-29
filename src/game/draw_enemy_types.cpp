// The enemies' drawing: 0x821C2720, one case per enemy type (Stage::Draw 0x82218B10's 7th call).
#include "game/draw.h"
#include "game/enemies.h"
#include "game/hit_tables.h"
#include "core/intmath.h"
#include "core/trig.h"
#include <array>
#include <cstring>
#include <cmath>
#include <cstdlib>

namespace game {

using core::add;
using core::mul;

namespace {

int32_t q32(int32_t a, int32_t b) { return core::div(a, b); }   // divw
int32_t at(const std::vector<int32_t>& v, size_t i) { return i < v.size() ? v[i] : 0; }
int32_t tw(uint32_t a) { return hit_tables::at(a); }
// sraw: by the low 6 bits (32 and up: the sign)
int32_t sraw(int32_t v, int32_t n) { uint32_t k = uint32_t(n) & 63; return k < 32 ? v >> k : (v < 0 ? -1 : 0); }

int32_t ftoi(float f) {   // fctiwz (saturating)
    if (std::isnan(f)) return INT32_MIN;
    if (f >= 2147483648.0f) return INT32_MAX;
    if (f < -2147483648.0f) return INT32_MIN;
    return int32_t(f);
}

constexpr int32_t kDef = INT32_MIN;   // (spr(): the default size or depth)

// one group's drawing state
struct Ctx {
    EnemyContext& c;
    DrawList& d;
    int32_t dim, rate, rate30;
    size_t gi;
    EnemyGroup* g;
    int32_t r(int32_t n) const { return q32(mul(rate, n), 30); }   // n frames at 30 per second
    int32_t fr(int32_t t) const { return q32(mul(t, 30), rate30); } // a timer in 30ths
    int32_t z() const { return int32_t(uint32_t(0x3500 - int32_t(gi)) << 1); }
    int32_t zl() const { return int32_t(uint32_t(0x3600 - int32_t(gi)) << 1); }
    int32_t zd(int32_t base) const { return int32_t(uint32_t(base - int32_t(gi)) << 1); }
    int32_t X(size_t k) const { return at(g->x, k) >> 8; }
    int32_t Y(size_t k) const { return at(g->y, k) >> 8; }
    int32_t P(size_t k) const { return at(g->params, k); }
    int32_t cc(size_t k) const { return at(g->f_cc, k); }
    int32_t ec(size_t k) const { return at(g->f_ec, k); }
    int32_t hp(size_t k) const { return at(g->hp, k); }
    int32_t st(size_t k) const { return at(g->state, k); }
    size_t n() const { return g->count > 0 ? size_t(g->count) : 0; }
    int32_t col() const { return dim == 0 ? 0xFFFFFF : 0xC1C1C1; }
    // a sprite (wrapper mode 1 unless given) at the group's depth; size = the texture rectangle's
    void spr(int32_t tex, int32_t u0, int32_t v0, int32_t u1, int32_t v1, int32_t x, int32_t y, int32_t s4 = 0,
             int32_t mode = 1, int32_t w = kDef, int32_t h = kDef, int32_t rot = 0, int32_t s5 = 1, int32_t depth = kDef) {
        if (w == kDef) w = std::abs(u1 - u0);
        if (h == kDef) h = std::abs(v1 - v0);
        d.sprite(mode, {tex, u0, v0, u1, v1, x, y}, {depth == kDef ? z() : depth, w, h, rot, s4, s5}, 0);
    }
    void box(int32_t x, int32_t y, int32_t t) {   // the white box closing in as an enemy appears (24 / t)
        int32_t l = q32(24, t);
        d.box7({add(x, -l), add(y, -l), add(add(x, l), -1), add(add(y, l), -1), z(), 0xFFFFFF, 0});
    }
};

// texture 0xC's 48- and 96-pixel enemy frames by kind (0-2 small, 3-5 big)
void kind_frame(Ctx& k, int32_t kind, int32_t f, size_t e) {
    int32_t dim = k.dim;
    switch (kind) {
    case 0: k.spr(0xC, mul(f, 48), add(mul(dim, 48), 0x2C8), add(mul(f, 48), 48), add(mul(dim, 48), 0x2F8), k.X(e), k.Y(e)); break;
    case 1: k.spr(0xC, mul(add(f, 2), 48), add(mul(dim, 48), 0x2C8), mul(add(f, 3), 48), add(mul(dim, 48), 0x2F8), k.X(e), k.Y(e)); break;
    case 2: k.spr(0xC, mul(add(f, 4), 48), add(mul(dim, 48), 0x2C8), mul(add(f, 5), 48), add(mul(dim, 48), 0x2F8), k.X(e), k.Y(e)); break;
    case 3: k.spr(0xC, mul(f, 96), add(mul(dim, 96), 0x328), add(mul(f, 96), 96), add(mul(dim, 96), 0x388), k.X(e), k.Y(e)); break;
    case 4: k.spr(0xC, mul(add(f, 2), 96), add(mul(dim, 96), 0x328), mul(add(f, 3), 96), add(mul(dim, 96), 0x388), k.X(e), k.Y(e)); break;
    case 5: k.spr(0xC, mul(add(f, 4), 96), add(mul(dim, 96), 0x328), mul(add(f, 5), 96), add(mul(dim, 96), 0x388), k.X(e), k.Y(e)); break;
    default: break;
    }
}

// the frame tables at 0x8202AE04.. (u, then v by row): types 0x11 and 0x12
void table_frame(Ctx& k, uint32_t tu, uint32_t tv, int32_t& u25, int32_t& l360) {
    int32_t f = k.P(2);
    u25 = l360 = f;
    bool flip_u = k.P(0) != 0, flip_v = f >= 5;
    if (flip_v) f = add(f, -5), u25 = l360 = f;
    int32_t u = tw(tu + 4 * uint32_t(f)), v = add(tw(tv + 4 * uint32_t(f)), mul(k.dim, 0x90));
    int32_t u0 = flip_u ? add(u, 0x6C) : u, u1 = flip_u ? u : add(u, 0x6C);
    int32_t v0 = flip_v ? add(v, 0x6A) : v, v1 = flip_v ? v : add(v, 0x6A);
    k.spr(4, u0, v0, u1, v1, k.X(0), k.Y(0));
}

}  // namespace

void draw_enemies(EnemyContext& c, DrawList& d, int32_t dim) {
    int32_t rate = c.world->frame_rate();
    Ctx k{c, d, dim, rate, mul(rate, 30), 0, nullptr};
    int32_t u25 = 0, l360 = 0;   // the original's frame registers: kept from one group to the next
    EnemyGroups& gs = *c.groups;
    for (size_t gi = 0; gi < gs.size(); gi++) {
        EnemyGroup& g = gs[gi];
        k.gi = gi, k.g = &g;
        bool restore = false;   // (LAB_821CA004: u25 = l360)
        switch (g.type) {
        case 2: {
            u25 = l360 = k.P(2);
            for (size_t e = 0; e < k.n(); e++) {
                int32_t s = k.st(e);
                if (s == 0 || k.hp(e) <= 0) continue;
                int32_t kind = s >= 1 && s <= 24 ? (s - 1) % 6 : -1;
                kind_frame(k, kind, u25, e);
                if (s > 0x12 && s < 0x16 && k.ec(e) > 0 && k.ec(e) <= k.r(0xA8C)) {
                    uint32_t i = uint32_t(((k.fr(k.ec(e)) / 5) % 5) * 0x1C);
                    k.spr(3, tw(0x8202ACA0u + i), tw(0x8202ACA4u + i), tw(0x8202ACA8u + i), tw(0x8202ACACu + i), k.X(e), k.Y(e), (k.ec(e) <= k.r(60) || k.ec(e) >= k.r(2640)) ? 1 : 0, 1,
                          tw(0x8202ACB0u + i), tw(0x8202ACB4u + i), tw(0x8202ACB8u + i), 2);   // (7 words: uv, size, turn)
                }
            }
            break;
        }
        case 5: case 6: case 7: case 8: case 10: case 0x17: case 0x2D: case 0x2E: case 0x3C: {
            int32_t t = g.type;
            bool loop = true;
            if (t == 5 || t == 7) u25 = l360 = k.cc(0) != 1 ? 1 : 0;
            else if (t == 6) {
                u25 = (k.P(0) == 1 || (k.P(0) == 5 && sraw(k.ec(0), rate) == 0)) ? 0 : 1;
                l360 = u25;
            } else if (t == 8) {
                if (c.g_stage_e140 != 0x3B && c.g_stage_e140 != 0x2D) {
                    int32_t slot = at(g.slots, 0);
                    bool ok = false;
                    if (slot != -1) {
                        const EnemyGroup& a = (*c.attached)[size_t(slot)];
                        ok = g.index_guess == at(a.slots, 0) && a.f_14 <= k.r(60);
                    }
                    u25 = ok ? 0 : 1;
                } else u25 = sraw(g.timer, rate) & 1;
                l360 = u25;
            } else if (t == 10) {
                int32_t s = k.cc(0), tt = 0;
                bool boxed = s == 0 || s == 2;
                if (s == 0) tt = add(k.r(0xB4), -k.ec(0));
                else if (s == 2) tt = k.ec(0);
                if (boxed) {
                    if (tt > 0 && tt <= k.r(0x5A)) k.box(k.X(0), k.Y(0), tt);
                    if (s == 0 && k.r(0x5A) <= k.ec(0)) { restore = true; loop = false; }
                    else if (s == 2) loop = false;
                    else u25 = l360 = 0;
                } else u25 = l360 = 1;
            }
            if (!loop) break;
            if (k.n() == 0) break;
            for (size_t e = 0; e < k.n(); e++) {
                if (k.hp(e) <= 0) continue;
                int32_t kind = k.st(e);
                if (t == 0x2D) u25 = k.cc(e) != 3 ? 1 : 0;
                else if (t == 0x17 || t == 0x3C) u25 = k.ec(e) == 0 ? 1 : 0;
                else if (t == 0x2E) {
                    int32_t s = k.cc(e);
                    if (s == 0 || s == 2) {
                        int32_t tt = s == 0 ? add(k.r(0xB4), -k.ec(e)) : k.ec(e);
                        if (tt > 0 && tt <= k.r(0x5A)) k.box(k.X(e), k.Y(e), tt);
                        if ((s == 0 && k.r(0x5A) <= k.ec(e)) || s == 2) continue;
                    }
                    u25 = (s == 0 || (s == 1 && k.ec(e) <= k.r(60))) ? 0 : 1;
                }
                kind_frame(k, kind, u25, e);
            }
            l360 = u25;
            break;
        }
        case 0xB: {
            int32_t s = k.cc(0);
            if (s == 0 || s == 4) {
                int32_t f = k.fr(k.ec(0));
                u25 = f & 1;
                int32_t off = s == 4 ? add(20, -f) : f;
                k.spr(3, add(mul(u25, 90), 0x396), 0x396, add(mul(u25, 90), 0x3F0), 0x3CC, add(k.X(0), -off), k.Y(0), 1, 1, kDef, kDef, 0, 1, k.zl());
                u25 ^= 1, l360 = u25;
                k.spr(3, add(mul(u25, 90), 0x396), 0x396, add(mul(u25, 90), 0x3F0), 0x3CC, add(off, k.X(0)), k.Y(0), 1, 1, kDef, kDef, 0, 1, k.zl());
            } else if (s == 1 || s == 3) {
                k.spr(3, add(mul(dim, 90), 0x39C), 0x364, add(mul(dim, 90), 0x3EA), 0x394, k.X(0), k.Y(0));
            } else if (s == 2) {   // the bar of segments (params 0-8), then its end
                int32_t x0 = at(g.x, 0), W = k.P(10), Xc = k.P(9) >> 8;
                for (int32_t j = 0, dy = -10; dy < 8; j++, dy += 2) {
                    int32_t v = k.P(size_t(j));
                    if (v < 1) {
                        if (v == -1) {
                            int32_t i2 = j * 2;
                            int32_t l22 = 0x30 - int32_t(float(i2) * 2.25f);
                            int32_t h = 0x15 - i2, yy = add(add(k.Y(0), -(h >> 1)), 10);
                            if (h > 0) {
                                if (dim == 0) k.spr(3, 0x39C, add(0x394, -l22), 0x3EA, 0x394, k.X(0), yy, 0, 1, kDef, kDef, 0, 1, k.zl());
                                else k.spr(3, 0x3F6, add(0x394, -l22), 0x444, 0x394, k.X(0), yy, 0, 1, kDef, kDef, 0, 1, k.zl());
                            }
                            break;
                        }
                        continue;
                    }
                    int32_t X7 = x0 >> 8, xx;
                    int32_t w3 = W / 3, w23 = mul(W, 2) / 3;
                    int32_t sw = v == 5 ? w3 : v == 4 ? w23 : v == 3 ? W : v == 2 ? w23 : w3;   // the segment's width
                    bool from_x = v >= 3 && v <= 5;
                    if (x0 <= 0xD500) xx = from_x ? add(add(X7, sw >> 1), -0x11) : add(add(Xc, -(sw >> 1)), 0x11);
                    else xx = from_x ? add(add(X7, -(sw >> 1)), 0x11) : add(add(Xc, sw >> 1), -0x11);
                    int32_t vv = int32_t(float(j * 2) * 2.25f);
                    k.spr(3, 0x39C, add(vv, 0x364), 0x3EA, add(vv, 0x366), xx, add(k.Y(0), dy), 0, 1,
                          int32_t(float(sw) * 2.25f), 4, 0, 1, k.zl());
                }
                for (int32_t j = 9; j >= 0; j--)
                    if (k.P(size_t(j)) == 0) {
                        int32_t m = (j + 1) * 2;
                        if (m <= 0) break;
                        int32_t yy = add(add(k.Y(0), m >> 1), -10);
                        int32_t vv = add(int32_t(float(m) * 2.25f), 0x364);
                        if (dim == 0) k.spr(3, 0x39C, 0x364, 0x3EA, vv, k.P(9) >> 8, yy, 0, 1, kDef, kDef, 0, 1, k.zl());
                        else k.spr(3, 0x3F6, 0x364, 0x444, vv, k.P(9) >> 8, yy, 0, 1, kDef, kDef, 0, 1, k.zl());
                        break;
                    }
            }
            break;
        }
        case 0xC: case 0xD: case 0x50:
            for (size_t e = 0; e < k.n(); e++)
                if (k.hp(e) > 0) k.spr(0xC, 0x120, add(mul(dim, 48), 0x2C8), 0x180, add(mul(dim, 48), 0x2F8), k.X(e), k.Y(e));
            break;
        case 0xE:
            if (k.hp(0) > 0) {
                if (k.r(60) < k.P(8)) k.spr(3, 0x168, 0x360, 0x1B0, 0x318, k.X(0), k.Y(0));
                else {
                    int32_t f = k.fr(k.P(8));
                    k.spr(3, mul(add(f, 4), 0x48), 0x318, mul(add(f, 5), 0x48), 0x360, k.X(0), k.Y(0));
                }
            }
            break;
        case 0xF: {
            int32_t s = k.cc(0);
            if (s == 0) d.line7({k.P(0) >> 8, k.P(1) >> 8, k.P(2) >> 8, k.P(3) >> 8, k.z(), 0xFFFFFF, 1}, 0);
            else if (s == 1)   // shrinking and turning as it goes
                k.spr(3, 0, mul(add(dim, 30), 36), 0x90, mul(add(dim, 31), 36), k.X(0), k.Y(0), 0, 1, q32(144, k.ec(0)), 36,
                      mul(q32(0x3C00, k.rate30), k.ec(0)));
            else if (s == 2) k.spr(3, 0, mul(add(dim, 30), 36), 0x90, mul(add(dim, 31), 36), k.X(0), k.Y(0));
            break;
        }
        case 0x10:
            for (size_t j = 0; j < 5; j++)
                if (k.P(j) != k.P(j + 1) || k.P(j + 6) != k.P(j + 7))
                    d.line7({k.P(j) >> 8, k.P(j + 6) >> 8, k.P(j + 1) >> 8, k.P(j + 7) >> 8, k.zl(), k.col(), 0}, 0);
            k.spr(3, 0x1B0, mul(dim, 36), 0x1D4, add(mul(dim, 36), 36), k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 2);
            break;
        case 0x11: table_frame(k, 0x8202AE04u, 0x8202AE2Cu, u25, l360); break;
        case 0x12: table_frame(k, 0x8202AE18u, 0x8202AE40u, u25, l360); break;
        case 0x13: case 0x14: {
            int32_t v0 = g.type == 0x13 ? 0x120 : 0x1B0, v1 = g.type == 0x13 ? 0x1B0 : 0x240;
            int32_t rot = int32_t(uint32_t(k.st(0)) << 10);
            if (dim == 0 || (k.st(0) != 1 && k.st(0) != 3)) k.spr(4, mul(add(dim, 1), 0x90), v0, mul(add(dim, 2), 0x90), v1, k.X(0), k.Y(0), 0, 1, kDef, kDef, rot);
            else k.spr(4, 0x1B0, v0, 0x240, v1, k.X(0), k.Y(0), 0, 1, kDef, kDef, add(rot, -0x400));
            break;
        }
        case 0x16:
            if (k.P(0) == 0) k.spr(3, mul(add(dim, 6), 0x5A), 0x414, mul(add(dim, 7), 0x5A), 0x480, k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 1, k.zd(0x3400));
            else k.spr(3, mul(add(dim, 7), 0x5A), 0x414, mul(add(dim, 6), 0x5A), 0x480, k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 1, k.zd(0x3400));
            break;
        case 0x18:
            if (k.cc(0) != 0)
                for (size_t e = 1; e < k.n(); e++)
                    if (at(g.x, 0) != at(g.x, e) || at(g.y, 0) != at(g.y, e))
                        d.line7({k.X(0), k.Y(0), k.X(e), k.Y(e), k.zl(), k.col(), 0}, 0);
            if (k.cc(0) != 3) k.spr(3, mul(add(dim, 2), 0x48), 0x360, mul(add(dim, 3), 0x48), 0x3A8, k.X(0), k.Y(0), k.cc(0) == 0 ? 1 : 0, 4);
            break;
        case 0x19:
            if (k.cc(0) == 0) {
                int32_t tt = add(k.r(0xB4), -k.ec(0));
                if (tt > 0 && tt <= k.r(0x5A)) k.box(k.X(0), k.Y(0), tt);
                if (k.r(0x5A) <= k.ec(0)) { restore = true; break; }
            }
            k.spr(3, add(mul(dim, 0x5A), 0x396), 0x3CC, add(mul(dim, 0x5A), 0x3F0), 0x426, k.X(0), k.Y(0), 0, 1, kDef, kDef,
                  mul(q32(0x3C00, k.rate30), k.P(3)));
            break;
        case 0x1A: case 0x1B:
            if (k.cc(0) == 0) {
                int32_t tt = add(k.r(0xB4), -k.ec(0));
                for (size_t e = 0; e < k.n(); e++)
                    if (k.hp(e) > 0 && tt > 0 && tt <= k.r(0x5A)) { k.box(k.X(e), k.Y(e), tt); break; }
                if (k.r(0x5A) <= k.ec(0)) { restore = true; break; }
            }
            for (size_t e = 0; e < k.n(); e++)
                if (k.hp(e) > 0) k.spr(3, mul(add(dim, 2), 0x48), 0x438, mul(add(dim, 3), 0x48), 0x480, k.X(e), k.Y(e), 0, 1, kDef, kDef, 0, 2);
            break;
        case 0x1C:
            if (k.hp(0) > 0) {
                u25 = l360 = k.fr(k.ec(0)) >> 2;
                bool grow = k.cc(0) == 0;   // (growing in: further back, sized by params[4] / 1000)
                int32_t sz = grow ? q32(mul(k.P(4), 72), 1000) : 72, depth = grow ? k.zd(0x3300) : k.z();
                if (u25 == 3) k.spr(3, 0x288, 0x318, 0x240, 0x360, k.X(0), k.Y(0), 0, 1, sz, sz, 0, 1, depth);
                else k.spr(3, mul(add(u25, 7), 0x48), 0x318, mul(add(u25, 8), 0x48), 0x360, k.X(0), k.Y(0), 0, 1, sz, sz, 0, 1, depth);
            }
            break;
        case 0x1D:
            if (k.hp(0) > 0) {
                int32_t u = mul(dim, 0x120);
                bool grow = k.cc(0) == 0;
                k.spr(4, add(u, 0x276), 0x120, add(u, 0x32A), 0x240, k.X(0), k.Y(0), 0, 1, grow ? q32(mul(k.P(4), 180), 1000) : 180,
                      grow ? q32(mul(k.P(4), 288), 1000) : 288, 0, 1, grow ? k.zd(0x3300) : k.z());
            }
            break;
        case 0x1E: case 0x1F: {   // frames by ec[0] / 4; params[5] > 1000: shrinking in (size x params[5] / 1000)
            u25 = l360 = k.fr(k.ec(0)) >> 2;
            if (k.n() == 0) { restore = true; break; }
            bool grow = k.P(5) > 1000;
            int32_t sz = grow ? q32(mul(k.P(5), 72), 1000) : 72, depth = grow ? k.zd(0x3300) : k.z();
            for (size_t e = 0; e < k.n(); e++) {
                if (k.hp(e) <= 0) continue;
                u25 = k.fr(k.ec(0)) >> 2;
                if (g.type == 0x1E) {
                    if (u25 == 3) k.spr(3, 0x438, 0x318, 0x3F0, 0x360, k.X(e), k.Y(e), 0, 1, sz, sz, 0, 1, depth);
                    else k.spr(3, mul(add(u25, 13), 72), 0x318, mul(add(u25, 14), 72), 0x360, k.X(e), k.Y(e), 0, 1, sz, sz, 0, 1, depth);
                } else {
                    if (u25 == 3) k.spr(3, 0x360, 0x318, 0x318, 0x360, k.X(e), k.Y(e), 0, 1, sz, sz, 0, 1, depth);
                    else k.spr(3, mul(add(u25, 10), 72), 0x318, mul(add(u25, 11), 72), 0x360, k.X(e), k.Y(e), 0, 1, sz, sz, 0, 1, depth);
                }
            }
            if (g.type == 0x1F) l360 = u25;
            break;
        }
        case 0x20:   // turned to its heading: one frame near the axes, the other (a quarter turn on) between
            if (k.hp(0) > 0) {
                int32_t a = int32_t(uint32_t(core::iatan2(at(g.speed_x, 0), at(g.speed_y, 0))) << 4);
                bool near = (a >= 0 && a < 512) || (a >= 1536 && a < 2560) || (a >= 3584 && a < 4096);
                bool grow = k.cc(0) == 0;
                int32_t s90 = grow ? q32(mul(k.P(10), 90), 1000) : 90, s198 = grow ? q32(mul(k.P(10), 198), 1000) : 198;
                int32_t depth = grow ? k.zd(0x3300) : k.z(), u = mul(dim, 90);
                if (near) k.spr(3, add(u, 738), 864, add(u, 828), 1062, k.X(0), k.Y(0), 0, 1, s90, s198, a, 1, depth);
                else k.spr(3, 540, add(u, 864), 738, add(u, 954), k.X(0), k.Y(0), 0, 1, s198, s90, add(a, 1024) & 0xFFF, 1, depth);
            }
            break;
        case 0x21:
            if (k.hp(0) > 0) {
                int32_t sz = q32(mul(k.P(6), 171), 1000), u = mul(dim, 180);
                k.spr(4, add(u, 576), 864, add(u, 747), 1035, k.X(0), k.Y(0), 0, 1, sz, sz, k.P(4));
            }
            break;
        case 0x22:
            if (k.hp(0) > 0) {
                bool grow = k.cc(0) == 0;
                int32_t depth = grow ? k.zd(0x3700) : k.z(), u = mul(dim, 90);
                int32_t s1 = grow ? q32(mul(k.P(2), 90), 1000) : 90, s2 = grow ? q32(mul(k.P(2), 72), 1000) : 72;
                k.spr(3, add(u, 738), 1062, add(u, 828), 1152, k.X(0), k.Y(0), 0, 1, s1, s1, k.P(3), 1, depth);
                if (k.n() <= 1) { restore = true; break; }
                for (size_t e = 1; e < k.n(); e++)
                    k.spr(3, mul(add(dim, 2), 72), 936, mul(add(dim, 3), 72), 1008, k.X(e), k.Y(e), 0, 1, s2, s2, k.P(3), 1, depth);
            }
            break;
        case 0x23:
            u25 = l360 = k.fr(k.P(3)) >> 2;
            if (u25 <= 3) k.spr(3, mul(add(u25, 11), 72), 144, mul(add(u25, 12), 72), 216, k.X(0), k.Y(0), 0, 1, 72, 72, k.P(4), 2);
            else if (u25 == 4) k.spr(3, 1008, 144, 936, 216, k.X(0), k.Y(0), 0, 1, 72, 72, k.P(4), 2);
            else k.spr(3, 936, 144, 864, 216, k.X(0), k.Y(0), 0, 1, 72, 72, k.P(4), 2);
            break;
        case 0x24: case 0x25:
            for (size_t e = 0; e < k.n(); e++)
                if (k.hp(e) > 0) {
                    if (g.type == 0x24) k.spr(3, mul(dim, 72), 936, add(mul(dim, 72), 45), 981, k.X(e), k.Y(e), 0, 1, kDef, kDef, 0, 2);
                    else k.spr(3, mul(dim, 72), 864, add(mul(dim, 72), 67), 931, k.X(e), k.Y(e), 0, 1, kDef, kDef, 0, 2);
                }
            break;
        case 0x26: k.spr(3, mul(dim, 72), 1008, add(mul(dim, 72), 45), 1053, k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 2); break;
        case 0x27:
            k.spr(3, add(mul(dim, 126), 288), 864, add(mul(dim, 126), 414), 1098, k.X(0), k.Y(0), 0, 1, 126, 234,
                  int32_t(uint32_t(k.P(2)) << 6));
            break;
        case 0x28:
            if (k.hp(0) > 0) {
                bool grow = k.cc(0) == 0;
                int32_t v = mul(dim, 90);
                k.spr(4, 576, add(v, 576), 918, add(v, 666), k.X(0), k.Y(0), 0, 1, grow ? q32(mul(k.P(5), 342), 1000) : 342,
                      grow ? q32(mul(k.P(5), 90), 1000) : 90, 0, 1, grow ? k.zd(0x3700) : k.z());
            }
            break;
        case 0x29: case 0x2A:   // growing in by params[7] / 1000, nearer as it grows
            if (k.hp(0) > 0) {
                bool grow = k.cc(0) == 0, a = g.type == 0x29;
                int32_t u = mul(dim, 288), w0 = a ? 180 : 216;
                int32_t w = grow ? q32(mul(k.P(7), w0), 1000) : w0, h = grow ? q32(mul(k.P(7), 252), 1000) : 252;
                int32_t depth = grow ? add(k.zd(0x3300), -k.P(7)) : k.z();
                if (a) k.spr(4, add(u, 54), 594, add(u, 234), 846, k.X(0), k.Y(0), 0, 1, w, h, 0, 1, depth);
                else k.spr(4, add(u, 36), 882, add(u, 252), 1134, k.X(0), k.Y(0), 0, 1, w, h, 0, 1, depth);
            }
            break;
        case 0x2B: case 0x2C: {   // parts at x 3 + a float offset (tables 0x8202AD74 / AD94, 0x8202ADB4 / ADD4)
            auto ftab = [](uint32_t a) { int32_t v = tw(a); float f; std::memcpy(&f, &v, 4); return f; };
            auto px = [&](uint32_t tab, size_t i) { return ftoi(std::fmaf(float(k.X(0)), 3.0f, ftab(tab + 4 * uint32_t(i)))); };
            auto py = [&](uint32_t tab, size_t i) { return ftoi(std::fmaf(float(k.Y(0)), 3.0f, ftab(tab + 4 * uint32_t(i)))); };
            if (g.type == 0x2B) {
                if (k.P(1) != 1000) {
                    k.spr(5, 0, 0, 189, 506, k.X(0), k.Y(0), 0, 1, q32(mul(k.P(1), 189), 1000), q32(mul(k.P(1), 506), 1000), 0, 2, k.zd(0x3700));
                    break;
                }
                k.spr(5, 0, 0, 189, 506, k.X(0), k.Y(0), 0, 4, kDef, kDef, 0, 2, k.zd(0x3700));
                if (g.count < 2) { restore = true; break; }
                for (int32_t e = 1; e < g.count; e++)
                    if (k.hp(size_t(e)) > 0)
                        k.spr(5, mul(dim, 90), 522, add(mul(dim, 90), 78), 544, px(0x8202AD74u, size_t(e - 1)), py(0x8202AD94u, size_t(e - 1)),
                              0, 5, kDef, kDef, 0, 1, k.zd(0x3600));
                break;
            }
            k.spr(5, 198, 0, 828, 306, k.X(0), k.Y(0), 0, 4, kDef, kDef, 0, 2, k.zd(0x3700));
            if (g.count < 1) { restore = true; break; }
            for (int32_t e = 0; e < g.count; e++) {
                if (k.hp(size_t(e)) <= 0) continue;
                if (e == 0) k.spr(5, 342, add(mul(dim, 72), 306), 418, add(mul(dim, 72), 353), k.X(0), k.Y(0), 0, 4, kDef, kDef, 0, 1, k.zd(0x3600));
                else if (e < 3) k.spr(5, 272, add(mul(dim, 72), 319), 332, add(mul(dim, 72), 366), k.X(size_t(e)), k.Y(size_t(e)), 0, 4, kDef, kDef, 0, 1, k.zd(0x3600));
                else k.spr(5, 198, add(mul(dim, 36), 306), 270, add(mul(dim, 36), 342), px(0x8202ADB4u, size_t(e - 3)), py(0x8202ADD4u, size_t(e - 3)),
                           0, 5, kDef, kDef, 0, 1, k.zd(0x3600));
            }
            break;
        }
        case 0x32: case 0x33: case 0x34: case 0x35: {   // the body, then the early frames of its burst (kinds 0-2)
            int32_t s0 = k.cc(0);
            int32_t depth;   // the bursts' depth
            if (g.type == 0x32) {
                int32_t v = mul(dim, 198);
                if (s0 != 0 && s0 != 3) { k.spr(5, 0, add(v, 612), 630, add(v, 810), k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 1, k.zd(0x3400)); break; }
                depth = k.zd(0x3600);
                k.spr(5, 0, add(v, 612), 630, add(v, 810), k.X(0), k.Y(0), 0, 1, q32(mul(k.P(2), 630), 1000), q32(mul(k.P(2), 198), 1000), 0, 1, depth);
            } else if (g.type == 0x33) {
                int32_t v = mul(dim, 288);
                if (s0 == 0) {
                    k.spr(5, 884, add(v, 625), 1131, add(v, 814), k.X(0), k.Y(0), 0, 1, q32(mul(k.P(2), 247), 1000), q32(mul(k.P(2), 189), 1000), 0, 1, k.zd(0x3600));
                    break;
                }
                k.spr(5, 884, add(v, 625), 1131, add(v, 814), k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 1, k.zd(0x3400));
                depth = k.zd(0x3600);
            } else if (g.type == 0x34) {
                depth = k.zd(0x3400);
                k.spr(5, add(mul(dim, 90), 954), 0, add(mul(dim, 90), 1044), 324, k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 1, depth);
            } else {
                depth = k.z();
                k.spr(12, 528, add(mul(dim, 48), 712), 720, add(mul(dim, 48), 760), k.X(0), k.Y(0), 0, 1, kDef, kDef, 0, 1, depth);
            }
            struct B { int32_t state; size_t slot_param; uint32_t owner, kinds, xy; int32_t n; bool need_size; };
            static const B kB[] = {{3, 5, 0xA1B, 0x9E9, 0x2614, 10, true}, {2, 5, 0xA99, 0xA71, 0x2884, 8, true},
                                   {4, 3, 0xB8F, 0xB3F, 0x2A7C, 16, false}, {3, 3, 0xC85, 0xC35, 0x2E54, 16, false}};
            const B& b = kB[g.type - 0x32];
            if (s0 != b.state) { restore = true; break; }
            ExplosionsGuess& ex = *c.explosions;
            auto w = [&](uint32_t word) { const int32_t* p = ex.word(4 * word); return p ? *p : 0; };
            int32_t slot = k.P(b.slot_param);
            if (w(uint32_t(add(slot, int32_t(b.owner)))) != g.index_guess) slot = -1;
            if (slot == -1) { restore = true; break; }
            for (int32_t j = 0; j < b.n; j++) {
                uint32_t piece = uint32_t(add(mul(slot, b.n), j));
                int32_t kind = w(b.kinds + piece);
                if (kind == -1) continue;
                int32_t sz = tw(0x8202AA6Cu + 4 * uint32_t(kind));
                if (b.need_size && sz <= 0) continue;
                if (kind != 0 && kind > 2) continue;
                uint32_t xy = b.xy / 4 + 2 * piece;
                k.spr(3, 864, 216, 1152, 504, w(xy), w(xy + 1), kind == 0 ? 0 : 1, 0, sz, sz, 0, 2, depth);
            }
            break;
        }
        case 0x36: {   // a hub (size params[2] / 1000) with six spokes; state 4: its burst
            float f = float(k.P(2)) * 0.001f;
            int32_t sz = ftoi(f * 90.0f), u = mul(dim, 90), s0 = k.cc(0);
            auto hub = [&](int32_t depth) { k.spr(3, add(u, 918), 1062, add(u, 1008), 1152, k.X(0), k.Y(0), 0, 0, sz, sz, 0, 1, depth); };
            if (s0 == 0) { hub(k.zd(0x3300)); break; }
            if (s0 != 4) {
                int32_t z = k.zd(0x3700);
                for (size_t e = 0; e < 6; e++) {
                    int32_t x1 = k.X(e + 1), y1 = k.Y(e + 1);
                    d.line7({k.X(0), k.Y(0), x1, y1, z, k.col(), 0}, 0);
                    if (s0 < 2) continue;
                    size_t j = (e + 1) % 6;   // a spoke growing towards the next one, by ec / (rate x 30)
                    int32_t dy = mul(add(k.Y(j + 1), -y1), k.ec(e + 1)), dx = mul(add(k.X(j + 1), -x1), k.ec(e + 1));
                    d.line7({x1, y1, add(q32(dx, k.rate30), x1), add(q32(dy, k.rate30), y1), z, k.col(), 0}, 0);
                }
                hub(k.zd(0x3300));
                restore = true;
                break;
            }
            int32_t depth = k.zd(0x3600);
            hub(depth);
            ExplosionsGuess& ex = *c.explosions;
            auto w = [&](uint32_t word) { const int32_t* p = ex.word(4 * word); return p ? *p : 0; };
            int32_t slot = k.P(5);
            if (w(uint32_t(add(slot, 0xD21))) != g.index_guess) slot = -1;
            if (slot == -1) { restore = true; break; }
            for (int32_t j = 0; j < 10; j++) {
                uint32_t piece = uint32_t(add(mul(slot, 10), j));
                int32_t kind = w(0xCEF + piece);
                if (kind == -1) continue;
                int32_t bs = tw(0x8202AA6Cu + 4 * uint32_t(kind));
                if (bs <= 0 || (kind != 0 && kind > 2)) continue;
                uint32_t xy = 0x322C / 4 + 2 * piece;
                k.spr(3, 864, 216, 1152, 504, w(xy), w(xy + 1), kind == 0 ? 0 : 1, 0, bs, bs, 0, 2, depth);
            }
            break;
        }
        case 0x37: {   // states 2-3: a trail of 11 points (3: a box at its end); the body, then its wings by params[2]
            int32_t s0 = k.cc(0);
            if (s0 == 2 || s0 == 3) {
                for (size_t i = 10; i >= 1; i--) {
                    int32_t x0 = at(g.x, i), x1 = at(g.x, i - 1);
                    if (x0 == x1 && at(g.y, i) == at(g.y, i - 1)) continue;
                    d.line7({x0 >> 8, k.Y(i), x1 >> 8, k.Y(i - 1), k.zd(0x3601), k.col(), 1}, 0);
                }
                if (s0 == 3) {
                    int32_t x = k.X(10), y = k.Y(10);
                    d.box7({add(x, -5), add(y, -5), add(x, 5), add(y, 5), int32_t(0x6C01 - uint32_t(int32_t(gi) << 1)), k.col(), 0});
                }
            }
            k.spr(4, mul(add(dim, 10), 72), 1044, mul(add(dim, 11), 72), 1116, k.X(0), k.Y(0), 0, 1, 72, 72, 0, 1, k.zd(0x3600));
            int32_t p2 = k.P(2);
            if (p2 >= 6912) {   // ceil(((params[2] - 6912) >> 9) / 6) pairs, spreading out and nearer
                int32_t m = add(p2, -6912) >> 9;
                int32_t cnt = add(q32(m, 6), (m - mul(q32(m, 6), 6)) != 0 ? 1 : 0);
                int32_t xl = add(k.X(0), -9), xr = add(k.X(0), 9), depth = k.zd(0x3500);
                int32_t u0 = mul(add(dim, 18), 36), u1 = mul(add(dim, 19), 36);
                for (int32_t q = cnt; q > 0; q--) {
                    k.spr(4, u0, 1044, u1, 1116, xl, k.Y(0), 0, 1, 36, 72, 0, 1, depth);
                    k.spr(4, u0, 1044, u1, 1116, xr, k.Y(0), 0, 1, 36, 72, 0, 1, depth);
                    xl = add(xl, -6), xr = add(xr, 6), depth = add(depth, 16);
                }
            }
            int32_t a16 = mul(add(dim, 16), 36), a17 = mul(add(dim, 17), 36), depth = k.zd(0x3400);
            k.spr(4, a16, 1044, a17, 1116, add(add(at(g.x, 0), -(p2 >> 1)), 1024) >> 8, k.Y(0), 0, 1, 36, 72, 0, 1, depth);
            k.spr(4, a17, 1044, a16, 1116, add(add(p2 >> 1, at(g.x, 0)), -769) >> 8, k.Y(0), 0, 1, 36, 72, 0, 1, depth);
            restore = true;
            break;
        }
        case 0x38: {   // state 2: growing in (params[2] / 1000) with its burst; else the body and its parts
            int32_t v0 = mul(add(dim, 14), 72), v1 = mul(add(dim, 15), 72);
            if (k.cc(0) != 2) {
                k.spr(5, 0, v0, 693, v1, k.X(0), k.Y(0), 0, 4, kDef, kDef, 0, 1, k.zd(0x3600));
                if (g.count < 2) { restore = true; break; }
                auto ftab = [](uint32_t a) { int32_t v = tw(a); float f; std::memcpy(&f, &v, 4); return f; };
                for (int32_t e = 1; e < g.count; e++) {
                    if (k.hp(size_t(e)) <= 0) continue;
                    uint32_t o = 4 * uint32_t(e - 1);
                    k.spr(5, mul(add(dim, 13), 54), 1008, add(mul(dim, 54), 747), 1147,
                          ftoi(std::fmaf(float(k.X(0)), 3.0f, ftab(0x8202ADF4u + o))), ftoi(std::fmaf(float(k.Y(0)), 3.0f, ftab(0x8202ADFCu + o))),
                          0, 5, kDef, kDef, 0, 1, k.zd(0x3500));
                }
                break;
            }
            int32_t depth = k.zd(0x3700);
            k.spr(5, 0, v0, 693, v1, k.X(0), k.Y(0), 0, 1, q32(mul(k.P(2), 693), 1000), q32(mul(k.P(2), 72), 1000), 0, 1, depth);
            ExplosionsGuess& ex = *c.explosions;
            auto w = [&](uint32_t word) { const int32_t* p = ex.word(4 * word); return p ? *p : 0; };
            int32_t slot = k.P(4);
            if (w(uint32_t(add(slot, 0xDBD))) != g.index_guess) slot = -1;
            if (slot == -1) { restore = true; break; }
            for (int32_t j = 0; j < 10; j++) {
                uint32_t piece = uint32_t(add(mul(slot, 10), j));
                int32_t kind = w(0xD8B + piece);
                if (kind == -1) continue;
                int32_t bs = tw(0x8202AA6Cu + 4 * uint32_t(kind));
                if (bs <= 0 || (kind != 0 && kind > 2)) continue;
                uint32_t xy = 0x349C / 4 + 2 * piece;
                k.spr(3, 864, 216, 1152, 504, w(xy), w(xy + 1), kind == 0 ? 0 : 1, 0, bs, bs, 0, 2, depth);
            }
            break;
        }
        case 0x46: {   // a boss: frames from the tables 0x8202AE54 (u) / AE70 (v); state 0 its entry, unrolling
            auto U = [](int32_t i) { return tw(0x8202AE54u + 4 * uint32_t(i)); };
            auto V = [](int32_t i) { return tw(0x8202AE70u + 4 * uint32_t(i)); };
            if (k.cc(0) != 0) {
                for (int32_t e = 1; e < g.count; e++)
                    if (k.ec(size_t(e)) > 0)
                        k.spr(6, U(dim), add(V(dim), 576), add(U(dim), 216), add(V(dim), 828), k.X(size_t(e)), k.Y(size_t(e)), 1, 1, 216, 252, 0, 1, k.zd(0x3600));
                int32_t f3 = k.fr(k.P(3)), m = add(f3, -mul(q32(f3, 10), 10));
                u25 = l360 = m;
                if (m == 0) k.spr(6, U(dim), add(V(dim), 576), add(U(dim), 216), add(V(dim), 828), k.X(0), k.Y(0), 0, 1, 216, 252, 0, 1, k.zd(0x3500));
                else if (m <= 5) {
                    u25 = l360 = m = add(m, 1);
                    k.spr(6, U(m), add(V(m), 576), add(U(m), 216), add(V(m), 828), k.X(0), k.Y(0), 0, 1, 216, 252, 0, 1, k.zd(0x3500));
                } else {
                    u25 = l360 = m = 12 - m;
                    k.spr(6, add(U(m), 216), add(V(m), 576), U(m), add(V(m), 828), k.X(0), k.Y(0), 0, 1, 216, 252, 0, 1, k.zd(0x3500));
                }
                break;
            }
            int32_t f = k.fr(k.ec(0));
            if (f > 0 && f <= 252) {   // unrolling: the top f rows, then the next row stretched down 720
                int32_t m = add(f, -1);
                m = add(m, -mul(q32(m, 10), 10));
                int32_t x = ftoi(float(k.X(0)) * 3.0f);
                float yb = std::fmaf(float(k.Y(0)), 3.0f, -126.0f);
                int32_t y1 = ftoi(float(f >> 1) + yb), y2 = ftoi((float(f) + yb) + 360.0f), depth = k.zd(0x3500);
                int32_t u0, u1, v;
                if (m == 0) { u25 = l360 = 0; u0 = 36, u1 = 252, v = 18; }
                else if (m <= 5) { u25 = l360 = m = add(m, 1); u0 = U(m), u1 = add(U(m), 216), v = V(m); }
                else { u25 = l360 = m = 12 - m; u0 = add(U(m), 216), u1 = U(m), v = V(m); }
                k.spr(6, u0, v, u1, add(f, v), x, y1, 0, 2, 216, f, 0, 2, depth);
                k.spr(6, u0, add(f, v), u1, add(add(f, v), 1), x, y2, 0, 2, 216, 720, 0, 2, depth);
                break;
            }
            if (f > 252 && f <= 262) { k.spr(6, U(dim), V(dim), add(U(dim), 216), add(V(dim), 252), k.X(0), k.Y(0), 0, 1, 216, 252, 0, 1, k.zd(0x3500)); break; }
            if (f <= 262) { restore = true; break; }
            k.spr(6, U(dim), add(V(dim), 576), add(U(dim), 216), add(V(dim), 828), k.X(0), k.Y(0), 0, 1, 216, 252, 0, 1, k.zd(0x3500));
            break;
        }
        case 0x47: {   // a boss: its parts, the four striped panels (the player's boxes at +0x4CC), the body
            for (int32_t e = 1; e < g.count; e++) {
                size_t i = size_t(e);
                if (k.hp(i) > 0) k.spr(6, 432, mul(add(dim, 1), 72), 504, mul(add(dim, 2), 72), k.X(i), k.Y(i), 0, 1, 72, 72, g.f_0c, 1);
                else if (k.cc(i) == 1) k.spr(6, 432, 0, 504, 72, k.X(i), k.Y(i), dim != 0 ? 1 : 0, 1, 72, 72, g.f_0c, 2);
            }
            int32_t z = k.zd(0x3400);
            for (size_t b = 0; b < 4; b++) {   // every 6th row of each panel: three lines (rows +0, +1, +2)
                auto bw = [&](size_t j) { return c.player->f_4c8[1 + 4 * b + j]; };
                if (!(float(bw(3) >> 8) * 3.0f > 0.0f)) continue;
                int32_t i = 0;
                float fi = 0.0f;
                do {
                    if (i % 6 == 0) {
                        int32_t x0 = ftoi(float(bw(0) >> 8) * 3.0f), x1 = ftoi(float(add(bw(2), bw(0)) >> 8) * 3.0f);
                        float yf = std::fmaf(float(bw(1) >> 8), 3.0f, fi);
                        int32_t y0 = ftoi(yf), y1 = ftoi(yf + 1.0f), y2 = ftoi(yf + 2.0f);
                        d.line7({x0, y0, x1, y0, z, k.col(), 0}, 1);
                        d.line7({x0, y1, x1, y1, z, k.col(), 0}, 1);
                        d.line7({x0, y2, x1, y2, z, k.col(), 0}, 1);
                    }
                    i = add(i, 1);
                    fi = float(i);
                } while (fi < float(bw(3) >> 8) * 3.0f);
            }
            int32_t s0 = k.cc(0), f = k.fr(k.ec(0));
            if (s0 == 0 || s0 == 1) {
                if (f == 3) k.spr(6, 288, 0, 144, 144, k.X(0), k.Y(0), dim != 0 ? 1 : 0, 1, 144, 144, 0, 2, z);
                else k.spr(6, mul(f, 144), 0, mul(add(f, 1), 144), 144, k.X(0), k.Y(0), dim != 0 ? 1 : 0, 1, 144, 144, 0, 2, z);
                break;
            }
            if (s0 == 9 || s0 == 10 || s0 == 11) {   // opening: the two halves apart by params[11]
                int32_t p11 = k.P(11), a4 = mul(add(dim, 4), 72), a5 = mul(add(dim, 5), 72);
                k.spr(6, a4, 288, a5, 432, add(add(at(g.x, 0), -(p11 >> 1)) >> 8, -17), k.Y(0), 0, 1, 72, 144, 0, 1, k.z());
                k.spr(6, a5, 288, a4, 432, add(add(p11 >> 1, at(g.x, 0)) >> 8, 18), k.Y(0), 0, 1, 72, 144, 0, 1, k.z());
                if (p11 != 0)
                    k.spr(6, 54, mul(add(dim, 6), 72), 126, add(mul(dim, 72), 503), k.X(0), k.Y(0), 0, 1, ftoi(float(add(p11 >> 8, 36)) * 3.0f), 72, 0, 1, k.zd(0x3600));
                k.spr(6, mul(dim, 144), 288, add(mul(dim, 144), 144), 432, k.X(0), k.Y(0), 0, 1, 144, 144, 0, 1, z);
                break;
            }
            if (f == 3) k.spr(6, 288, 144, 144, 288, k.X(0), k.Y(0), 0, 1, 144, 144, 0, 1, z);
            else k.spr(6, mul(f, 144), 144, mul(add(f, 1), 144), 288, k.X(0), k.Y(0), 0, 1, 144, 144, 0, 1, z);
            break;
        }
        case 0x48: {   // a boss: 8 body pieces (mode 5, at x 3), then parts 2.. by index (state 0 = the part is drawn)
            int32_t x3 = ftoi(float(k.X(0)) * 3.0f), y3 = ftoi(float(k.Y(0)) * 3.0f), s4 = k.cc(0) == 0 ? 1 : 0;
            if (k.cc(0) == 0) d.state_word(0x11);
            int32_t z7 = k.zd(0x3700);
            auto body = [&](int32_t u0, int32_t v0, int32_t u1, int32_t v1, int32_t x, int32_t y, int32_t w, int32_t h) {
                k.spr(6, u0, v0, u1, v1, x, y, s4, 5, w, h, 0, 1, z7);
            };
            body(0, 0, 576, 378, add(x3, -1424), add(y3, 36), 576, 378);
            body(576, 0, 0, 378, add(x3, 1436), add(y3, 36), 576, 378);
            body(576, 0, 1098, 378, add(x3, -874), add(y3, 36), 524, 378);
            body(1100, 0, 576, 378, add(x3, 886), add(y3, 36), 524, 378);
            body(2, 378, 618, 747, add(x3, -303), add(y3, -183), 618, 369);
            body(618, 378, 2, 747, add(x3, 315), add(y3, -183), 618, 369);
            body(2, 747, 618, 1116, add(x3, -303), add(y3, 186), 618, 369);
            body(618, 747, 2, 1116, add(x3, 315), add(y3, 186), 618, 369);
            if (g.count < 3) { restore = true; break; }
            auto q2 = [&](size_t e) { int32_t f = k.fr(k.ec(e)); return (f & ~1) < 6 ? f >> 1 : 3; };   // a 3-frame part
            int32_t z6 = k.zd(0x3600);
            for (int32_t ei = 2; ei < g.count; ei++) {
                size_t e = size_t(ei);
                if (k.cc(e) != 0) continue;
                int32_t X = k.X(e), Y = k.Y(e);
                if (ei <= 8) { int32_t q = mul(q2(e), -72); k.spr(6, add(q, 846), 738, add(q, 918), 810, X, Y, s4, 1, 72, 72, 0, 1, z6); }
                else if (ei <= 15) { int32_t q = mul(q2(e), -72); k.spr(6, add(q, 918), 738, add(q, 846), 810, X, Y, s4, 1, 72, 72, 0, 1, z6); }
                else if (ei == 16 || ei == 17) {   // the arms, at x 3 from the body
                    int32_t q = mul(q2(e), 36);
                    float yf = std::fmaf(float(add(at(g.y, 0), 3072) >> 8), 3.0f, -1.0f);
                    if (ei == 16)
                        k.spr(6, 630, add(q, 810), 972, add(q, 846), ftoi(std::fmaf(float(add(at(g.x, 0), -0x1FF00) >> 8), 3.0f, 4.0f)), ftoi(yf), s4, 5, 344, 36, 0, 1, z6);
                    else
                        k.spr(6, 972, add(q, 810), 630, add(q, 846), ftoi(std::fmaf(float(add(at(g.x, 0), 0x1FF00) >> 8), 3.0f, -2.0f) + 10.0f), ftoi(yf), s4, 5, 344, 36, 0, 1, z6);
                }
                else if (ei <= 37) { int32_t q = mul(q2(e), -36); k.spr(6, add(q, 1098), 738, add(q, 1134), 810, X, Y, s4, 4, 36, 72, 0, 1, k.z()); }
                else if (ei <= 45) k.spr(6, 972, 378, 1116, 522, X, Y, s4, 4, 144, 144, 0, 1, z6);
                else if (ei <= 47) k.spr(6, 630, 378, 972, 522, X, Y, s4, 1, 342, 144, 0, 1, k.zd(0x3400));
                else if (ei <= 49) k.spr(6, 630, 378, 972, 522, X, Y, s4, 1, 342, 144, 0, 1, k.zd(0x3800));
                else if (ei <= 51) { int32_t q = mul(q2(e), -72); k.spr(6, add(q, 846), 810, add(q, 918), 738, X, Y, s4, 1, 72, 72, 0, 1, z6); }
                else if (ei <= 53) { int32_t q = mul(q2(e), -72); k.spr(6, add(q, 918), 810, add(q, 846), 738, X, Y, s4, 1, 72, 72, 0, 1, z6); }
                else if (ei <= 55) k.spr(6, 918, 738, 954, 810, X, Y, s4, 1, 36, 72, 0, 1, z6);
                else if (ei <= 57) k.spr(6, 954, 738, 990, 774, X, Y, s4, 1, 36, 36, 0, 1, k.zd(0x3800));
                else if (ei == 58) {   // (3 - q while its hp is 0; none at 0)
                    int32_t q = q2(e);
                    if (k.hp(e) == 0) q = 3 - q;
                    if (q != 0) k.spr(6, 637, add(mul(q, 72), 450), 862, add(mul(q, 72), 522), X, Y, s4, 4, 228, 72, 0, 1, z6);
                }
            }
            break;
        }
        case 0x49: {   // a hub with tethered parts; its frame from 0x8202AD2C / AD50 (states 2, 18-21) or AD48 / AD6C
            int32_t s0 = k.cc(0);
            if (s0 == 0 || s0 == 1) { k.spr(6, 756, 288, 1093, 468, k.X(0), k.Y(0), 0, 1, 337, 180, 0, 2); break; }
            int32_t z6 = k.zd(0x3600);
            for (int32_t ei = 1; ei < g.count; ei++) {
                size_t e = size_t(ei);
                d.line7({k.X(0), k.Y(0), k.X(e), k.Y(e), z6, k.col(), 0}, 0);
                k.spr(6, 756, mul(add(dim, 16), 36), 792, mul(add(dim, 17), 36), k.X(e), k.Y(e), 0, 1, 36, 36, 0, 1, z6);
            }
            uint32_t ta = 0x8202AD48u, tb = 0x8202AD6Cu;
            int32_t f = dim;
            if (s0 == 2 || (s0 >= 18 && s0 <= 21)) {
                ta = 0x8202AD2Cu, tb = 0x8202AD50u;
                if (k.ec(0) != 0) f = k.fr(k.ec(0));
            }
            int32_t u = tw(ta + 4 * uint32_t(f)), v = tw(tb + 4 * uint32_t(f));
            k.spr(6, u, v, add(u, 337), add(v, 180), k.X(0), k.Y(0), 0, 1, 337, 180, 0, 1);
            restore = true;
            break;
        }
        case 0x4A: {   // a formation of 60 (from params[0] >= 7), turned by params[4]; hit ones (hp or +0x78 set) flash
            if (k.P(0) < 7) break;
            int32_t rot = k.P(4), z6 = k.zd(0x3600);
            u25 = l360 = k.fr(k.P(1)) >> 1;
            auto plain = [&](size_t e) { return k.hp(e) == 0 && at(g.f_78, e) == 0; };
            for (size_t e = 0; e < 20; e++) {
                if (plain(e)) k.spr(6, mul(add(dim, 12), 72), 0, mul(add(dim, 13), 72), 72, k.X(e), k.Y(e), 0, 1, 72, 72, rot, 2, z6);
                else {
                    float m = float(k.hp(e) != 0 ? 48 : 0);
                    k.spr(6, mul(add(u25, 8), 72), ftoi(m * 2.25f), mul(add(u25, 9), 72), 72 - ftoi(m * -2.25f), k.X(e), k.Y(e), 0, 1, 72, 72, rot, 2, z6);
                }
            }
            for (size_t e = 20; e < 28; e++) {
                int32_t j = int32_t(e & 3);
                if (plain(e)) k.spr(6, mul(add(dim, 8), 72), mul(add(j, 3), 72), mul(add(dim, 9), 72), mul(add(j, 4), 72), k.X(e), k.Y(e), 0, 1, 72, 72, rot, 2, z6);
                else {
                    int32_t v = add(mul(j, 144), -ftoi(float(k.hp(e) != 0 ? 256 : 0) * -2.25f));
                    k.spr(6, mul(u25, 144), v, add(mul(u25, 144), 144), add(v, 144), k.X(e), k.Y(e), 0, 1, 144, 144, rot, 2, z6);
                }
            }
            for (size_t e = 28; e < 60; e++) {
                if (plain(e)) k.spr(6, mul(add(dim, 20), 36), 72, mul(add(dim, 21), 36), 108, k.X(e), k.Y(e), 0, 1, 36, 36, rot, 2, z6);
                else {
                    int32_t v = ftoi(float(k.hp(e) != 0 ? 48 : 0) * 2.25f);
                    k.spr(6, mul(add(u25, 16), 36), add(v, 72), mul(add(u25, 17), 36), add(v, 108), k.X(e), k.Y(e), 0, 1, 36, 36, rot, 2, z6);
                }
            }
            break;
        }
        case 0x4B: {   // a boss: by state, a spiral (0), its arms' paths (2-9), spinning squares (11-16), then the body
            int32_t s0 = k.cc(0), t0 = k.fr(g.f_0c), z6 = k.zd(0x3600);
            if (s0 == 0) {   // 12 spiral arms of 10 segments, winding in by 16 a step; the body growing in to frame 150
                int32_t a = add(t0, 192);
                for (int arm = 0; arm < 12; arm++, a = add(a, 21)) {
                    int32_t r = t0, a2 = a;
                    int32_t x = add(mul(core::icos(a), r) >> 8, 213), y = add(mul(core::isin(a), r) >> 8, 120);
                    for (int sgm = 0; sgm < 10; sgm++) {
                        a2 = add(a2, -3) & 255;
                        r = add(r, -16) >= 0 ? add(r, -16) : 0;
                        int32_t x1 = add(mul(core::icos(a2), r) >> 8, 213), y1 = add(mul(core::isin(a2), r) >> 8, 120);
                        d.line7({x, y, x1, y1, z6, k.col(), 0}, 0);
                        x = x1, y = y1;
                    }
                }
                if (t0 <= 150) {
                    int32_t sz = q32(mul(add(1000, -q32(mul(t0, 1000), 150)), 288), 1000);
                    k.spr(6, 0, 0, 288, 288, k.X(0), k.Y(0), 0, 1, sz, sz, 0, 1);
                }
                restore = true;
                break;
            }
            if (s0 == 10 || s0 == 18 || s0 == 20) {   // growing in: frames of 288 by f_0c, size by ec[0]
                int32_t fe = k.fr(k.ec(0)), sz = q32(mul(fe, 288), 1000);
                k.spr(6, mul(t0 & 3, 288), mul(add(t0 >> 2, 1), 288), mul(add(t0 & 3, 1), 288), mul(add(t0 >> 2, 2), 288),
                      k.X(0), k.Y(0), 0, 1, sz, sz, 0, 1);
                break;
            }
            if (s0 >= 2 && s0 <= 9) {   // arm e's path (0x8202A418, 24 bytes each; lengths at 0x8202A378), then a box
                int32_t h = (s0 - 2) >> 1;
                for (int32_t ei = 1; ei <= 10; ei++) {
                    size_t e = size_t(ei);
                    if (k.cc(e) == 0) continue;
                    int32_t idx = add(mul(h, 10), ei);
                    uint32_t path = 0x8202A400u + 24 * uint32_t(idx);
                    int32_t px = k.X(0), py = k.Y(0), n = k.P(e - 1);
                    for (int32_t i = 0; i < n; i++) {   // (the original copies the 3 points; more would read past them)
                        int32_t qx = tw(path + 8 * uint32_t(i)) >> 8, qy = tw(path + 8 * uint32_t(i) + 4) >> 8;
                        d.line7({px, py, qx, qy, z6, k.col(), 0}, 0);
                        px = qx, py = qy;
                    }
                    if (k.P(e - 1) < tw(0x8202A374u + 4 * uint32_t(idx))) d.line7({px, py, k.X(e), k.Y(e), z6, k.col(), 0}, 0);
                    else if (k.ec(e) > 0) {
                        int32_t f = k.fr(k.ec(e));
                        d.box7({add(px, -f), add(py, -f), add(add(f, px), -1), add(add(f, py), -1), z6, k.col(), 0});
                    }
                }
                restore = true;
            } else if (s0 >= 11 && s0 <= 16) {   // four squares turned by params, sized by ec; a chain of 5 lines
                for (size_t e = 1; e <= 4; e++) {
                    int32_t f = k.fr(k.ec(e));
                    if (f <= 0) continue;
                    int32_t b = k.P(e - 1), xr = at(g.x, e), yr = at(g.y, e);
                    int32_t px[4], py[4];
                    for (int c4 = 0; c4 < 4; c4++) {
                        int32_t an = add(b, 32 + 64 * c4);
                        px[c4] = add(mul(core::icos(an), f), xr) >> 8, py[c4] = add(mul(core::isin(an), f), yr) >> 8;
                    }
                    for (int c4 = 0; c4 < 4; c4++) d.line7({px[c4], py[c4], px[(c4 + 1) & 3], py[(c4 + 1) & 3], z6, k.col(), 0}, 0);
                }
                for (size_t e = 5; e < 10; e++) d.line7({k.X(e), k.Y(e), k.X(e + 1), k.Y(e + 1), z6, k.col(), at(g.f_fc, 5) != 0 ? 1 : 0}, 0);
                restore = true;
            } else if (s0 == 21 || s0 == 22) {   // a flash at part 1, sized by ec[1], turning with f_0c
                int32_t sz = int32_t(uint32_t(k.fr(k.ec(1))) << 1);
                k.spr(3, 864, 216, 1152, 504, k.X(1), k.Y(1), 0, 0, sz, sz, mul(t0, 342) & 0xFFF, 1, z6);
            }
            int32_t m = add(t0, -mul(q32(t0, 14), 14));   // the body: 14 frames (0x8202AE8C / AEC4)
            int32_t u = tw(0x8202AE8Cu + 4 * uint32_t(m)), v = tw(0x8202AEC4u + 4 * uint32_t(m));
            k.spr(6, u, v, add(u, 288), add(v, 288), k.X(0), k.Y(0), 0, 1, 288, 288, 0, 1);
            break;
        }
        case 0x5A: case 0x5B: {   // a beam in 4 directions: a head, 336-wide runs of 14 cells, the rest, an end cap
            bool a5 = g.type == 0x5A;
            int32_t dir = k.P(a5 ? 6 : 5), offh = k.P(a5 ? 7 : 6), offv = k.P(a5 ? 8 : 7), hmax = a5 ? 3 : 4;
            auto cell = [&](int32_t u0, int32_t v0, int32_t u1, int32_t v1, int32_t x, int32_t y, int32_t w, int32_t h) {
                k.spr(4, u0, v0, u1, v1, x, y, 0, 1, w, h, 0, 2);
            };
            if (dir == 0 || dir == 1) {   // horizontal, length params[1] >> 8 (0: towards -x, 1: towards +x)
                int32_t L = k.P(1) >> 8, Y = k.Y(0), sg = dir == 0 ? 1 : -1;
                int32_t x0 = dir == 0 ? add(add(k.X(0), -(offh >> 9)), L) : add(add(offh >> 9, k.X(0)), -L);
                int32_t px = add(x0, -4 * sg);
                if (dir == 0) cell(931, 1122, 955, 1146, px, Y, 24, 24);
                else cell(576, 1122, 600, 1146, px, Y, 24, 24);
                int32_t rest = add(L, -12);
                if (rest >= 4) {
                    int32_t cnt = int32_t((uint32_t(rest) + 4) >> 3);
                    rest = add(rest, -mul(cnt, 8));
                    px = add(add(px, -8 * sg), -mul(cnt, 8) * sg);
                    if (cnt > 0) {
                        for (int32_t j = 0; j < q32(cnt, 14); j++, cnt = add(cnt, -14), px = add(px, 112 * sg))
                            cell(594, 1122, 930, 1146, add(px, 60 * sg), Y, 336, 24);
                        int32_t half = mul(cnt, 8) >> 1;
                        cell(594, 1122, add(mul(cnt, 24), 594), 1146, dir == 0 ? add(add(half, px), 4) : add(add(px, -half), -4), Y, mul(cnt, 24), 24);
                    }
                }
                if (rest < -4 || rest > hmax) { restore = true; break; }
                cell(594, 1122, 618, 1146, dir == 0 ? add(add(k.X(0), -(offh >> 9)), 4) : add(add(offh >> 9, k.X(0)), -4), Y, 24, 24);
                break;
            }
            int32_t L = k.P(2) >> 8, X = k.X(0), sg = dir == 2 ? 1 : -1;   // vertical, length params[2] >> 8
            int32_t y0 = dir == 2 ? add(add(k.Y(0), -(offv >> 9)), L) : add(add(k.Y(0), offv >> 9), -L);
            int32_t py = add(y0, -4 * sg);
            if (dir == 2) cell(1122, 1129, 1146, 1153, X, py, 24, 24);
            else cell(1122, 774, 1146, 798, X, py, 24, 24);
            int32_t rest = add(L, -12);
            if (rest >= 4) {
                int32_t cnt = int32_t((uint32_t(rest) + 4) >> 3);
                rest = add(rest, -mul(cnt, 8));
                py = add(add(py, -8 * sg), -mul(cnt, 8) * sg);
                if (cnt > 0) {
                    int32_t half = mul(cnt, 8) >> 1;
                    cell(1122, 792, 1146, mul(add(cnt, 33), 24), X, dir == 2 ? add(add(half, py), 4) : add(add(py, -half), -4), 24, mul(cnt, 24));
                }
            }
            if (rest < -4 || rest > 3) { restore = true; break; }
            cell(1122, 792, 1146, 816, X, dir == 2 ? add(add(k.Y(0), -(offv >> 9)), 4) : add(add(offv >> 9, k.Y(0)), -4), 24, 24);
            break;
        }
        default: break;
        }
        if (restore) u25 = l360;
    }
}

}  // namespace game
