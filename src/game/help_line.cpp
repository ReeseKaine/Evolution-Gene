#include "game/help_line.h"

namespace game {

void HelpLine::set_text(const char* s) {
    text = s ? s : "";
    font = {};
    font.size = 0x1C;
    font.escapes = true;   // (0x821A7AE8 with its 6th argument 0: "\" a new line, {...} hidden)
    font.layout(text.c_str());
}

void HelpLine::set(const char* s, int32_t y0, int32_t x0, int32_t z0, int32_t spd) {
    set_text(s);
    h = font.size;
    w = (font.size + 2) * utf8_count(text.c_str()) - 2;   // (0x8215C7C8's +0x18)
    x = x0, y = y0, z = z0, speed = spd;
}

void HelpLine::update(bool on) {
    if (speed < 0 && on) {
        x += speed;
        if (-w <= x) return;
    }
    x = 0x500;
}

void HelpLine::draw(DrawList& d, bool on) const {
    if (speed < 0 && on) draw_help_picture(d, x, y, z, w, h);
}

void draw_help_picture(DrawList& d, int32_t x, int32_t y, int32_t z, int32_t w, int32_t h) {
    d.push(builder::kB4378, {kHelpPicture, 0, 0, 0x400, -0x80, x, y, z, w, h, 5, 1});   // (0x821A4AE0 adds the 1)
}

void expand_pictures(DrawList& d, const FontText& font) {
    std::vector<DrawCmd> out;
    out.reserve(d.cmds.size());
    for (DrawCmd& c : d.cmds) {
        if (c.builder != builder::kB4378 || c.a.empty() || c.a[0] != kHelpPicture) { out.push_back(std::move(c)); continue; }
        float left = float(c.a[5]), top = float(c.a[6]);
        float w = c.a.size() > 9 ? float(c.a[8]) : 1e9f, h = c.a.size() > 9 ? float(c.a[9]) : 1e9f;
        for (const FontQuad& q : font.quads)
            if (q.x < w && q.y < h)   // (the picture's size: what falls outside is not in it)
                out.push_back({builder::kFontQuad, {fbits(left + q.x), fbits(top + q.y), fbits(q.w), fbits(q.h), fbits(q.u0), fbits(q.v0),
                                                fbits(q.uw), fbits(q.vh), int32_t(0xFFFFFFFFu)}});
    }
    d.cmds = std::move(out);
}

}  // namespace game
