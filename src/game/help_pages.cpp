// HOW TO PLAY's pages, scene 0x20: setup 0x821811B0, update 0x821813A8, draw 0x821814E8 (the page
// count and arrows 0x82185040). A topic's pages slide by 0x500 (PageViewer with the offsets 0x82543940).
// The pages' layout is the port's own (not the original's tables): a title centred at the top, the
// text at the left, then the page's pictures and captions centred in the space left below it. The
// pictures come from the player's help1_512 texture: each has a search area picked by eye, and its
// exact edges are found in the texture's pixels at start-up. Topic 0's first page (the screen's
// callouts) and its gene gauge are drawn by the decompiled code.
#include "game/menus.h"
#include <algorithm>
#include <cstdio>

namespace game {

namespace {
constexpr int32_t kTex10 = 14, kTex11 = 15;
const int32_t kPageX[12] = {0, 0x500, 0xA00, 0xF00, 0x1400, 0x1900, 0x1E00, 0x2300, 0x2800, 0x2D00, 0x3200, 0x3700};   // 0x82543940

// the help texture's drawings: search areas (x0, y0, x1, y1), picked by eye
const int32_t kPicArea[10][4] = {
    {0, 0, 440, 362},        // 0: the invaders' formation, explosions and the ship
    {270, 362, 330, 390},    // 1: a lone invader
    {0, 480, 600, 578},      // 2: an enemy shot and the ship's wreck lines
    {1040, 340, 1090, 380},  // 3: a power-up
    {660, 770, 1015, 950},   // 4: the formation in a box
    {920, 0, 1152, 140},     // 5: the music note's box and arrow
    {590, 0, 870, 340},      // 6: a chain of hits ("2 CHAIN")
    {790, 340, 1045, 560},   // 7: a Nagoya attack
    {868, 0, 920, 342},      // 8: two shot trails and the ship
    {0, 0, 0, 0},            // (unused)
};

// a page: its title and text (rows of the topic's texts; -1 none), then pictures (0..9) and
// captions (100 + text row), in a column, or in a row
struct PageDef {
    int8_t title, body;
    int8_t items[3];
    bool row;
};
constexpr int8_t N = -1;
const PageDef kT0[7] = {{0, N, {N, N, N}, false},  // (the screen's callouts: drawn below)
                        {8, 9, {0, N, N}, false},     {10, 11, {1, 2, N}, false}, {12, 13, {114, N, N}, false},
                        {15, 16, {117, 3, N}, false}, {18, 19, {N, N, N}, false}, {N, 20, {N, N, N}, false}};
const PageDef kT1[5] = {{0, 1, {N, N, N}, false}, {2, 3, {N, N, N}, false}, {4, 5, {N, N, N}, false},
                        {6, 7, {N, N, N}, false}, {8, 9, {5, 4, N}, true}};
const PageDef kT2[3] = {{0, 1, {N, N, N}, false}, {2, 3, {N, N, N}, false}, {4, 5, {N, N, N}, false}};
const PageDef kT3[2] = {{0, 1, {6, N, N}, false}, {2, 3, {N, N, N}, false}};
const PageDef kT4[2] = {{0, 1, {7, N, N}, false}, {2, 3, {N, N, N}, false}};
const PageDef kT5[1] = {{0, 1, {8, N, N}, false}};

const char* const kT0Text[21] = {"HELP_TEXT1", "HELP_TEXT2", "HELP_TEXT3", "HELP_TEXT4", "HELP_TEXT5", "HELP_TEXT6",
                                 "HELP_TEXT7", "HELP_TEXT8", "HELP_MENU3", "HELP_MENU4", "HELP_MENU5", "HELP_MENU6",
                                 "HELP_MENU7", "HELP_MENU8", "HELP_MENU9", "HELP_MENU10", "HELP_MENU11", "HELP_MENU12",
                                 "HELP_MENU1", "HELP_MENU2", "HELP_MENU13"};
const char* const kT1Text[10] = {"HELP_TEXT9", "HELP_TEXT10", "HELP_TEXT11", "HELP_TEXT12", "HELP_TEXT13",
                                 "HELP_TEXT14_XBOX", "HELP_TEXT15", "HELP_TEXT16", "HELP_TEXT17", "HELP_TEXT18"};
const char* const kT2Text[6] = {"HELP_TEXT19", "HELP_TEXT20", "HELP_TEXT21", "HELP_TEXT22", "HELP_TEXT23", "HELP_TEXT24"};
const char* const kT3Text[4] = {"HELP_MENU14", "HELP_MENU15", "HELP_MENU16", "HELP_MENU17"};
const char* const kT4Text[4] = {"HELP_MENU18", "HELP_MENU19", "HELP_MENU20", "HELP_MENU21"};
const char* const kT5Text[2] = {"HELP_MENU22", "HELP_MENU23"};

struct TopicDef {
    int32_t pages;
    const PageDef* page;
    int32_t texts;
    const char* const* text;
};
const TopicDef kTopic[6] = {{7, kT0, 21, kT0Text}, {5, kT1, 10, kT1Text}, {3, kT2, 6, kT2Text},
                            {2, kT3, 4, kT3Text},  {2, kT4, 4, kT4Text},  {1, kT5, 2, kT5Text}};

// the layout
constexpr int32_t kTitleY = 54, kTextX = 110, kTextY = 120, kBottom = 620, kGap = 24, kRowGap = 48;
constexpr int32_t kGaugeTop = 556;   // (topic 0's gene gauge page: the gauge below)

float text_height(const FontText& f) {
    float h = 0;
    for (const FontQuad& q : f.quads) h = std::max(h, q.y + q.h);
    return h;
}

// topic 0's first page: the screen picture's callout labels (texts 1..7) at the ends of its lines
const int32_t kCalloutLabel[7][2] = {{120, 120}, {200, 535}, {950, 120}, {950, 200}, {930, 290}, {950, 400}, {680, 590}};
}  // namespace

void Menus::setup_help_pages() {   // 0x821811B0
    int32_t t = g.i32(0x1DD4);
    if (t < 0 || t > 5) t = 0;
    page_topic_ = t;
    const TopicDef& tp = kTopic[t];
    page_texts_.assign(size_t(tp.texts), FontText{});
    for (int32_t k = 0; k < tp.texts; k++) {
        const char* name = tp.text[k];
        const char* s = host_.sys_text(name);
        FontText& f = page_texts_[size_t(k)];
        f.size = 0x1C;
        f.escapes = true;
        f.layout(s ? s : "");
    }
    host_.load_help_texture(kTex10, "help1_512.png");   // 0x821A7C50 (0x82037D78: textures 10-12)
    host_.load_help_texture(kTex11, "game_howto.png");  // (0x82024478 into 11)
    for (int32_t i = 0; i < 10; i++)
        if (!host_.picture_bounds(kTex10, kPicArea[i], page_pic_[i])) page_pic_[i][2] = 0;
    page_rec_ = {0x280, 0xEF, 0x500, 0x1AD, true, tp.pages, 0};   // 0x82543838 + 0x2C t
    page_view_.init(&page_rec_, 0, 0, kPageX, 0);
}

void Menus::update_help_pages(const MenuPad& pad) {   // 0x821813A8
    int32_t p = page_view_.page;
    if (pad.pressed & 4) {   // (held and pressed: pressed)
        if (p >= 1) page_view_.page = p - 1;
    } else if ((pad.pressed & 8) && page_view_.last() > p) {
        page_view_.page = p + 1;
    }
    if (pad.pressed & 0x20) {   // B: back to the topics, on this one
        g.set32(8, g.i32(0x20));
        change(0x1F);
        return;
    }
    page_view_.update();
}

void Menus::draw_help_pages(DrawList& d) {   // 0x821814E8
    d.line7({0x61, 100, 0x4A0, 100, 100, 0xFFFFFF, 0}, 1);
    d.line7({0x61, 0x65, 0x4A0, 0x65, 100, 0xFFFFFF, 0}, 1);
    d.line7({0x61, 0x278, 0x4A0, 0x278, 100, 0xFFFFFF, 0}, 1);
    d.line7({0x61, 0x279, 0x4A0, 0x279, 100, 0xFFFFFF, 0}, 1);
    const TopicDef& tp = kTopic[page_topic_];
    float pos = page_view_.pos, yoff = page_view_.yoff;
    int32_t cur = page_view_.page;
    auto text = [&](int32_t row, float x, float y, bool centred) {   // (0x8215C180: the whole text, at x or centred on it)
        if (row < 0 || row >= int32_t(page_texts_.size())) return;
        const FontText& f = page_texts_[size_t(row)];
        float left = centred ? x - f.width * 0.5f : x;
        for (const FontQuad& q : f.quads)
            d.push(builder::kFontQuad, {fbits(left + q.x), fbits(y + q.y), fbits(q.w), fbits(q.h), fbits(q.u0), fbits(q.v0),
                                        fbits(q.uw), fbits(q.vh), int32_t(0xFFFFFFFFu)});
    };
    auto size_of = [&](int32_t it, float& w, float& h) {
        if (it >= 100) {
            const FontText& f = page_texts_[size_t(it - 100)];
            w = f.width, h = text_height(f);
        } else {
            w = float(page_pic_[it][2]), h = float(page_pic_[it][3]);
        }
    };
    for (int32_t i = 0; i < tp.pages; i++) {
        bool on = page_view_.delta > 0 ? (i == cur + 1 || i == cur) : page_view_.delta < 0 ? (i == cur - 1 || i == cur) : i == cur;
        if (!on) continue;
        const PageDef& pg = tp.page[i];
        float px = float(0x500 * i) + pos, py = yoff;
        if (page_topic_ == 0 && i == 0) {   // the screen picture and its callout labels
            text(0, px + 640, py + kTitleY, true);
            for (int32_t k = 0; k < 7; k++) text(k + 1, px + float(kCalloutLabel[k][0]), py + float(kCalloutLabel[k][1]), false);
            d.push(builder::kSprite, {kTex11, 0, 0, 576, 320, int32_t(px) + 630, int32_t(py) + 330, 0, 576, 320, 0, 0, 2, 2, 0});
            continue;
        }
        if (pg.title >= 0) text(pg.title, px + 640, py + kTitleY, true);
        float top = float(kTextY);
        if (pg.body >= 0) {
            text(pg.body, px + kTextX, py + kTextY, false);
            top += text_height(page_texts_[size_t(pg.body)]) + kGap;
        }
        float bottom = float(page_topic_ == 0 && i == 3 ? kGaugeTop : kBottom);
        // the items: their total size, then centred in [top, bottom] and across the page
        float tw = 0, th = 0;
        int32_t n = 0;
        for (int8_t it : pg.items) {
            if (it < 0 || (it < 100 && page_pic_[it][2] == 0)) continue;
            float w, h;
            size_of(it, w, h);
            if (pg.row) tw += w + (n ? kRowGap : 0), th = std::max(th, h);
            else th += h + (n ? kGap : 0), tw = std::max(tw, w);
            n++;
        }
        if (!n) continue;
        float x = 640 - (pg.row ? tw * 0.5f : 0), y = std::max(top, top + (bottom - top - th) * 0.5f);
        for (int8_t it : pg.items) {
            if (it < 0 || (it < 100 && page_pic_[it][2] == 0)) continue;
            float w, h;
            size_of(it, w, h);
            float cx = pg.row ? x + w * 0.5f : 640, cy = pg.row ? y + th * 0.5f : y + h * 0.5f;
            if (it >= 100) {
                text(it - 100, px + cx, py + cy - h * 0.5f, true);
            } else {   // 0x821A4990: a picture, centred
                const int32_t* b = page_pic_[it];
                d.push(builder::kSprite, {kTex10, b[0], b[1], b[0] + b[2], b[1] + b[3], int32_t(px + cx), int32_t(py + cy), 0, b[2], b[3],
                                          0, 0, 2, 2, 0});
            }
            if (pg.row) x += w + kRowGap;
            else y += h + kGap;
        }
    }
    if (page_topic_ == 0) {
        int32_t px = int32_t(pos), py = int32_t(yoff);
        if (cur >= 0 && cur < 2) {   // the callouts of the screen's picture
            const int32_t L[7][4] = {{0x113, 0x96, 0x177, 0xBE}, {0xE6, 0x214, 0x17C, 0x1D1}, {0x3AC, 0x86, 0x33E, 0xB8}, {0x3AC, 0xD6, 0x37A, 0xDB},
                                     {0x3B6, 0x118, 0x352, 0xFA}, {0x3B6, 400, 0x35C, 0x15E}, {0x2C6, 0x24E, 0x27B, 0x1E0}};
            for (const auto& l : L) d.line7({px + l[0], py + l[1], px + l[2], py + l[3], 100, 0xFFFFFF, 0}, 1);
        }
        if (cur > 1 && cur < 5) {   // the gene gauge
            float x1 = pos + 5019.0f, y1 = yoff + 584.0f;
            d.rect({int32_t(pos + 4014.0f), int32_t(yoff + 571.0f), int32_t(x1 - 1.0f) - 300, int32_t(y1 - 1.0f), 0x600, 0xE2, 0}, 1, 0);
            d.push(builder::kBox, {int32_t(pos + 4013.0f), int32_t(yoff + 570.0f), int32_t(x1), int32_t(y1), 0x600, 0xFFFFFF, 0, 1});
            const char* s = tx_.get("STR_GENE", 0);
            draw_text(d, s ? s : "", int32_t(pos + 3938.0f), int32_t(yoff + 568.0f), 0, 0, 0, -1, 100);
        }
    }
    // 0x82185040: "page/pages" and the blinking arrows
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d/%d", cur + 1, tp.pages);
    draw_text(d, buf, 0x280, 0x294 - 12, 0, 1, 0, -1, 100);
    if (frames % 30 < 15) {
        if (cur != tp.pages - 1) d.push(builder::kSprite, {3, 0xDC, 0x30, 0xDC + 8, 0x30 + 0xE, 0x2C1, 0x294, 0, 8, 0xE, 0, 0, 2, 2, 0});
    } else if (cur != 0) {
        d.push(builder::kSprite, {3, 0xE4, 0x30, 0xE4 - 8, 0x30 + 0xE, 0x23F, 0x294, 0, 8, 0xE, 0, 0, 2, 2, 0});
    }
}

}  // namespace game
