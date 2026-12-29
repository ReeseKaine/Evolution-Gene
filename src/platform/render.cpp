#include <algorithm>
#include "render.h"
#include <cmath>
#include <utility>

namespace platform {

namespace {
constexpr float kScale = 3.0f;   // 0x82545208: 3.0, as byte 0x82545204 starts at 1 (the playfield is 427 x 240)

// 0x821A19E8 (shapes) / 0x821A1B00 (sprites): the list -> the engine's blend and the alpha
struct Look { int32_t blend; uint8_t alpha; };
Look shape_look(int32_t list) {
    switch (list) {
    case 1: case 4: return {1, 0x7F};
    case 2: return {2, 0xFF};
    case 3: return {3, 0xFF};
    default: return {1, 0xFF};   // 0 (and others: left as the pool set it, blend 1)
    }
}
Look sprite_look(int32_t list) {
    switch (list) {
    case 1: return {1, 0x7F};
    case 2: return {2, 0xFF};
    case 3: return {3, 0xFF};
    default: return {1, 0xFF};   // 0, 5
    }
}
SDL_FColor colour(int32_t c, uint8_t a) {
    return {float((c >> 16) & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f, float(a) / 255.0f};
}
int32_t half_toward_zero(int32_t v) { return v / 2; }   // srawi 1 + addze
}  // namespace

Renderer::Renderer(SDL_Renderer* r) : r_(r) {
    // the engine's blend-control words (0x8208B3C8): 2 = SRC_ALPHA, ONE, add; 3 = the same, reverse
    // subtract (dst - src); alpha ONE, ZERO
    add_ = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD,
                                      SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ZERO, SDL_BLENDOPERATION_ADD);
    sub_ = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_REV_SUBTRACT,
                                      SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ZERO, SDL_BLENDOPERATION_ADD);
}

Renderer::~Renderer() {
    for (Tex& t : tex_) if (t.t) SDL_DestroyTexture(t.t);
}

bool Renderer::set_texture(int32_t id, const data::Texture& t) {
    if (id < 0 || id >= int32_t(tex_.size())) return false;
    Tex& slot = tex_[size_t(id)];
    if (slot.t) SDL_DestroyTexture(slot.t), slot.t = nullptr;
    slot.t = SDL_CreateTexture(r_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, t.width, t.height);
    if (!slot.t) return false;
    SDL_UpdateTexture(slot.t, nullptr, t.rgba.data(), t.width * 4);
    SDL_SetTextureScaleMode(slot.t, SDL_SCALEMODE_LINEAR);
    slot.w = t.width, slot.h = t.height;
    return true;
}

SDL_BlendMode Renderer::blend_mode(int32_t blend) const {
    switch (blend) {
    case 0: return SDL_BLENDMODE_NONE;
    case 2: return add_;
    case 3: return sub_;
    default: return SDL_BLENDMODE_BLEND;
    }
}

void Renderer::quad(const float (&x)[4], const float (&y)[4], SDL_FColor col, int32_t blend, const Tex* tex,
                    const float (*u)[4], const float (*v)[4], const SDL_FColor (*cols)[4]) {
    // the engine's quads: vertices 0 1 2 3 = top left, top right, bottom left, bottom right
    SDL_Vertex vx[4];
    for (int i = 0; i < 4; i++) {
        vx[i].position = {view_x_ + x[i] * scale_, view_y_ + y[i] * scale_};
        vx[i].color = cols ? (*cols)[i] : col;
        vx[i].tex_coord = {u ? (*u)[i] : 0.0f, v ? (*v)[i] : 0.0f};
    }
    static const int kIdx[6] = {0, 1, 2, 1, 3, 2};
    SDL_Texture* t = tex ? tex->t : nullptr;
    bool ok = t ? SDL_SetTextureBlendMode(t, blend_mode(blend)) : SDL_SetRenderDrawBlendMode(r_, blend_mode(blend));
    if (!ok && blend == 3) {
        // no reverse subtract (the software renderer): dst x (1 - src x alpha) instead, the same
        // for the screen fades (a grey over the picture) and near it for small values
        for (SDL_Vertex& q : vx) {
            float k = q.color.a;
            q.color = {1.0f - q.color.r * k, 1.0f - q.color.g * k, 1.0f - q.color.b * k, 1.0f};
        }
        if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_MOD);
        else SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_MOD);
    } else if (!ok && blend == 2) {
        if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD);
        else SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_ADD);
    }
    // (SDL_RenderGeometry uses the texture's blend mode, or the renderer's without one)
    SDL_RenderGeometry(r_, t, vx, 4, kIdx, 6);
}

// 0x821A3098: a line is a quad 2 pixels wide around the segment between pixel centres (0x821A2F80:
// the normal from atan2, x half the width)
void Renderer::line(float x0, float y0, float x1, float y1, SDL_FColor col, int32_t blend) {
    float a = std::atan2(y0 - y1, x0 - x1) + 1.5707964f;
    float nx = std::cos(a) * 1.0f, ny = std::sin(a) * 1.0f;   // 2.0 x 0.5
    float x[4] = {x0 - nx, x0 + nx, x1 - nx, x1 + nx};
    float y[4] = {y0 - ny, y0 + ny, y1 - ny, y1 + ny};
    quad(x, y, col, blend);
}

// the strips' segments: one game pixel wide
void Renderer::thin_line(float x0, float y0, float x1, float y1, SDL_FColor col, int32_t blend) {
    float a = std::atan2(y0 - y1, x0 - x1) + 1.5707964f;
    float nx = std::cos(a) * 0.5f, ny = std::sin(a) * 0.5f;
    float x[4] = {x0 - nx, x0 + nx, x1 - nx, x1 + nx};
    float y[4] = {y0 - ny, y0 + ny, y1 - ny, y1 + ny};
    quad(x, y, col, blend);
}

void Renderer::run(const game::DrawCmd& c) {
    const std::vector<int32_t>& a = c.a;
    auto arg = [&](size_t i) { return i < a.size() ? a[i] : 0; };
    switch (c.builder) {
    case game::builder::kFontQuad: {
        const Tex& t = tex_[13];
        if (!t.t) break;
        float x0 = game::bitsf(arg(0)) + float(off_x_), y0 = game::bitsf(arg(1)) + float(off_y_);
        float x1 = x0 + game::bitsf(arg(2)), y1 = y0 + game::bitsf(arg(3));
        float u0 = game::bitsf(arg(4)), v0 = game::bitsf(arg(5)), u1 = u0 + game::bitsf(arg(6)), v1 = v0 + game::bitsf(arg(7));
        uint32_t c32 = uint32_t(arg(8));
        SDL_FColor col{float((c32 >> 16) & 0xFF) / 255.0f, float((c32 >> 8) & 0xFF) / 255.0f, float(c32 & 0xFF) / 255.0f, float(c32 >> 24) / 255.0f};
        float x[4] = {x0, x1, x0, x1}, y[4] = {y0, y0, y1, y1}, u[4] = {u0, u1, u0, u1}, v[4] = {v0, v0, v1, v1};
        quad(x, y, col, 1, &t, &u, &v);
        break;
    }
    case game::builder::kLine: {   // x0, y0, x1, y1, z, colour, list, mode
        int32_t mode = arg(7);
        float s = mode % 3 == 0 ? kScale : 1.0f;
        float f = mode > 5 ? 1.0f / 256.0f : 1.0f;
        auto at = [&](int32_t v, int32_t o) { return float(int32_t(float(game::wadd(o, v)) * f * s)) + 0.5f; };
        Look k = shape_look(arg(6));
        line(at(arg(0), off_x_), at(arg(1), off_y_), at(arg(2), off_x_), at(arg(3), off_y_), colour(arg(5), k.alpha), k.blend);
        break;
    }
    case game::builder::kBox: {   // 0x821A3300: the four edges as lines
        int32_t mode = arg(7);
        float s = mode % 3 == 0 ? kScale : 1.0f;
        float x0 = float(game::wadd(off_x_, arg(0))) * s + 0.5f, y0 = float(game::wadd(off_y_, arg(1))) * s + 0.5f;
        float x1 = float(game::wadd(off_x_, arg(2))) * s + 0.5f, y1 = float(game::wadd(off_y_, arg(3))) * s + 0.5f;
        Look k = shape_look(arg(6));
        SDL_FColor col = colour(arg(5), k.alpha);
        line(x0, y0, x1, y0, col, k.blend);
        line(x1, y0, x1, y1, col, k.blend);
        line(x1, y1, x0, y1, col, k.blend);
        line(x0, y1, x0, y0, col, k.blend);
        break;
    }
    case game::builder::kRect: {   // 0x821A20C8: x0, y0, x1, y1, z, colour, list, mode, later
        int32_t mode = arg(7);
        float s = mode % 3 == 0 ? kScale : 1.0f;
        float x0 = float(game::wadd(off_x_, arg(0))) * s, y0 = float(game::wadd(off_y_, arg(1))) * s;
        float x1 = float(game::wadd(off_x_, arg(2))) * s, y1 = float(game::wadd(off_y_, arg(3))) * s;
        Look k = shape_look(arg(6));
        float x[4] = {x0, x1, x0, x1}, y[4] = {y0, y0, y1, y1};
        quad(x, y, colour(arg(5), k.alpha), k.blend);
        break;
    }
    case game::builder::kB41C0: {   // 0x821A2248: x0, y0, x1, y1, z, colour above, colour below, list, mode, later
        int32_t mode = arg(8), list = arg(7);
        float s = mode % 3 == 0 ? kScale : 1.0f;
        float x0 = float(game::wadd(off_x_, arg(0))) * s, y0 = float(game::wadd(off_y_, arg(1))) * s;
        float x1 = float(game::wadd(off_x_, arg(2))) * s, y1 = float(game::wadd(off_y_, arg(3))) * s;
        Look k = shape_look(list);
        auto vc = [&](int32_t c) {   // list 4: the words are R G B A (high byte first); else R G B and the list's alpha
            if (list == 4) return SDL_FColor{float((c >> 24) & 0xFF) / 255.0f, float((c >> 16) & 0xFF) / 255.0f,
                                             float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f};
            return colour(c, k.alpha);
        };
        SDL_FColor top = vc(arg(5)), bottom = vc(arg(6));
        SDL_FColor cols[4] = {top, top, bottom, bottom};
        float x[4] = {x0, x1, x0, x1}, y[4] = {y0, y0, y1, y1};
        quad(x, y, top, k.blend, nullptr, nullptr, nullptr, &cols);
        break;
    }
    case game::builder::kB42A0: {   // 0x821A1990 (type 4): x0, y0, x1, y1, z, colour left, colour right, list, mode
        int32_t list = arg(7), mode = arg(8);
        float s = mode % 3 == 0 ? kScale : 1.0f;
        float x0 = float(game::wadd(off_x_, arg(0))) * s, y0 = float(game::wadd(off_y_, arg(1))) * s;
        float x1 = float(game::wadd(off_x_, arg(2))) * s, y1 = float(game::wadd(off_y_, arg(3))) * s;
        Look k = shape_look(list);
        auto vc = [&](int32_t c) {   // list 4: the words are R G B A (high byte first); else R G B and the list's alpha
            if (list == 4) return SDL_FColor{float((c >> 24) & 0xFF) / 255.0f, float((c >> 16) & 0xFF) / 255.0f,
                                             float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f};
            return colour(c, k.alpha);
        };
        SDL_FColor left = vc(arg(5)), right = vc(arg(6));
        SDL_FColor cols[4] = {left, right, left, right};
        float x[4] = {x0, x1, x0, x1}, y[4] = {y0, y0, y1, y1};
        quad(x, y, left, k.blend, nullptr, nullptr, nullptr, &cols);
        break;
    }
    case game::builder::kB2000: {   // 0x821A3AC0 a map tile: tileset (the texture id), tile, X, Y, z, shape, turn, list
        // the tables (0x825452B8, 204 entries set at the start, 0x8222D754): 0-48 the 7 x 7 tiles of a
        // sheet (column k / 7, row k % 7, 1/8 apart, 21/256 wide), 49-97 mirrored across, 98-146 up and
        // down, 147-195 both; 196 the tile's quad (+-47 around its point); these are made here
        int32_t id = arg(0), tile = arg(1), shape = arg(5), turn = arg(6);
        const Tex* t = id >= 0 && id < int32_t(tex_.size()) ? &tex_[size_t(id)] : nullptr;
        if (!t || !t->t || tile < 0 || tile >= 196 || shape != 196) break;   // (the game only draws shape 196)
        int32_t k = tile % 49, flips = tile / 49;
        float u0 = float(k / 7) * 0.125f, v0 = float(k % 7) * 0.125f, u1 = u0 + 0.08203125f, v1 = v0 + 0.08203125f;
        if (flips & 1) std::swap(u0, u1);
        if (flips & 2) std::swap(v0, v1);
        float u[4] = {u0, u1, u0, u1}, v[4] = {v0, v0, v1, v1};
        float cx = float(game::wadd(off_x_, arg(2))), cy = float(game::wadd(off_y_, arg(3)));   // (mode 2: no scale)
        float px[4] = {-47, 47, -47, 47}, py[4] = {-47, -47, 47, 47}, x[4], y[4];
        float an = turn != 0 ? float(double(float(turn) * (1.0f / 4096.0f)) * 6.283185307179586) : 0.0f;
        float cs = std::cos(an), sn = std::sin(an);
        for (int i = 0; i < 4; i++) x[i] = cx + px[i] * cs - py[i] * sn, y[i] = cy + px[i] * sn + py[i] * cs;
        Look lk = sprite_look(arg(7));
        quad(x, y, colour(0xFFFFFF, lk.alpha), lk.blend, t, &u, &v);
        break;
    }
    case game::builder::kSprite: {   // 0x821A3620: tex, u0, v0, u1, v1, x, y, depth, w, h, turn, list, mode, depth mode, later
        int32_t id = arg(0), mode = arg(12), w = arg(8), h = arg(9), turn = arg(10);
        const Tex* t = id >= 0 && id < int32_t(tex_.size()) ? &tex_[size_t(id)] : nullptr;
        if (!t || !t->t) break;
        int32_t m3 = mode % 3;
        float corner = m3 != 0 ? 1.0f : kScale, centre = m3 == 2 ? 1.0f : kScale;
        int32_t hw = half_toward_zero(w), hh = half_toward_zero(h);
        float l = float(int32_t(float(-hw) * corner)), tp = float(int32_t(float(-hh) * corner));
        float r = float(int32_t(float(w - hw) * corner)), b = float(int32_t(float(h - hh) * corner));
        float cx = float(game::wadd(off_x_, arg(5))) * centre, cy = float(game::wadd(off_y_, arg(6))) * centre;
        if (mode > 5) cx *= 1.0f / 256.0f, cy *= 1.0f / 256.0f;
        if (mode > 2 && mode < 6) cx = float(int32_t(cx)), cy = float(int32_t(cy));
        float px[4] = {l, r, l, r}, py[4] = {tp, tp, b, b}, x[4], y[4];
        float an = turn != 0 ? float(double(float(turn) * (1.0f / 4096.0f)) * 6.283185307179586) : 0.0f;
        float cs = std::cos(an), sn = std::sin(an);
        for (int i = 0; i < 4; i++) {
            x[i] = cx + px[i] * cs - py[i] * sn;
            y[i] = cy + px[i] * sn + py[i] * cs;
        }
        float u[4], v[4];
        float u0 = float(arg(1)) / float(t->w), v0 = float(arg(2)) / float(t->h);
        float u1 = float(arg(3)) / float(t->w), v1 = float(arg(4)) / float(t->h);
        u[0] = u0, u[1] = u1, u[2] = u0, u[3] = u1;
        v[0] = v0, v[1] = v0, v[2] = v1, v[3] = v1;
        Look k = sprite_look(arg(11));
        quad(x, y, colour(0xFFFFFF, k.alpha), k.blend, t, &u, &v);
        break;
    }
    case game::builder::kEllipse:   // 0x821A2898: cx, cy, z, w, h, a0, a1 (the span, degrees), colour, list (mode 0)
    case game::builder::kB44A0: {   // 0x821A2AC0 the ring: x, y, z, r, colour, list, mode
        bool ring = c.builder == game::builder::kB44A0;
        int32_t mode = ring ? arg(6) : 0, m3 = mode % 3;
        float pos = m3 == 0 ? kScale : 1.0f, rad = m3 == 2 ? 1.0f : kScale;
        float cx = float(game::wadd(off_x_, arg(0))) * pos, cy = float(game::wadd(off_y_, arg(1))) * pos;
        float rx = ring ? float(arg(3)) : float(half_toward_zero(arg(3))), ry = ring ? float(arg(3)) : float(half_toward_zero(arg(4)));
        // 49 points; the angle in radians as the game makes it (x 6.28 / 360: not quite 2 pi)
        float an = ring ? 0.0f : float(arg(5)) * 0.0027777778f * 6.28f;
        float step = ring ? 0.13083334f : float(arg(6)) * 0.0027777778f * 6.28f * 0.020833334f;
        Look k = shape_look(ring ? arg(5) : arg(8));
        SDL_FColor col = colour(ring ? arg(4) : arg(7), k.alpha);
        float px = 0, py = 0;
        for (int i = 0; i < 49; i++) {
            float x = float(std::cos(double(an))) * rx * rad + cx;
            float y = cy - float(std::sin(double(an))) * ry * rad;
            an += step;
            if (an >= 360.0f) an -= 360.0f;   // (the game's wrap: in degrees against radians)
            if (i > 0) thin_line(px, py, x, y, col, k.blend);
            px = x, py = y;
        }
        break;
    }
    case game::builder::kB1F40: {   // 0x821A2C88 (type 9) the disc: x, y, z, r, colour, list (mode 0)
        // a fan of 48 slices round the centre, the angle as the rings make it (x 6.28 / 360 a step)
        float cx = float(game::wadd(off_x_, arg(0))) * kScale, cy = float(game::wadd(off_y_, arg(1))) * kScale;
        float rad = float(arg(3)) * kScale;
        Look k = shape_look(arg(5));
        SDL_FColor col = colour(arg(4), k.alpha);
        float an = 0.0f, px = cx + rad, py = cy;
        for (int i = 0; i < 48; i++) {
            an += 0.13083334f;
            if (an >= 360.0f) an -= 360.0f;
            float x1 = float(std::cos(double(an))) * rad + cx, y1 = cy - float(std::sin(double(an))) * rad;
            if (i == 47) x1 = cx + rad, y1 = cy;   // (the last point is the first again: 0x8256D774..)
            float x[4] = {cx, px, cx, x1}, y[4] = {cy, py, cy, y1};
            quad(x, y, col, k.blend);
            px = x1, py = y1;
        }
        break;
    }
    default:
        break;   // the rest: types 3, 11, 13, 14 (0x821A2570, ...)
    }
}

void Renderer::draw(const game::DrawList& d) {
    // 0x821A5538: the builders put a command in the renderer's +8 list when its list argument is 0,
    // else in +0xC; +8 is drawn, then +0xC; rects, gradients and sprites with their last byte set
    // wait in a third list (0x821A5160) drawn after both
    auto list_of = [](const game::DrawCmd& c) -> int32_t {
        auto at = [&](size_t i) { return i < c.a.size() ? c.a[i] : 0; };
        switch (c.builder) {
        case game::builder::kEllipse: return at(8);
        case game::builder::kB1F40: return at(5);
        case game::builder::kLine: case game::builder::kBox: case game::builder::kRect: return at(6);
        case game::builder::kB41C0: case game::builder::kB42A0: return at(7);
        case game::builder::kB4378: return at(10);
        case game::builder::kB44A0: return at(5);
        case game::builder::kSprite: return at(11);
        case game::builder::kB2000: return 1;   // the tiles (0x821A2000) always go in +0xC
        default: return 0;
        }
    };
    auto later = [](const game::DrawCmd& c) {
        if (c.builder == game::builder::kRect) return c.a.size() > 8 && c.a[8] != 0;
        if (c.builder == game::builder::kB41C0) return c.a.size() > 9 && c.a[9] != 0;
        if (c.builder == game::builder::kSprite) return c.a.size() > 14 && c.a[14] != 0;
        return false;
    };
    auto z_of = [](const game::DrawCmd& c) -> int32_t {
        auto at = [&](size_t i) { return i < c.a.size() ? c.a[i] : 0; };
        switch (c.builder) {
        case game::builder::kEllipse: case game::builder::kB44A0: case game::builder::kB1F40: return at(2);
        case game::builder::kLine: case game::builder::kBox: case game::builder::kRect:
        case game::builder::kB41C0: case game::builder::kB42A0: return at(4);
        case game::builder::kSprite: case game::builder::kB4378: return at(7);
        default: return 0;
        }
    };
    std::vector<const game::DrawCmd*> order, last;
    for (int pass = 0; pass < 2; pass++)
        for (const game::DrawCmd& c : d.cmds) {
            if ((list_of(c) != 0) != (pass == 1)) continue;
            if (later(c)) last.push_back(&c);
            else order.push_back(&c);
        }
    if (depth_order_)
        std::stable_sort(order.begin(), order.end(),
                         [&](const game::DrawCmd* a, const game::DrawCmd* b) { return z_of(*a) > z_of(*b); });
    for (const game::DrawCmd* c : order) run(*c);
    for (const game::DrawCmd* c : last) run(*c);
}

}  // namespace platform
