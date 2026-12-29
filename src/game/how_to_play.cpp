// HOW TO PLAY (HELP & OPTIONS' first item): the topics, scene 0x1F (setup 0x821868F8, update the list's
// 0x821843A0, draw 0x82186590; select 0x821867E0, done 0x82186818, cancel 0x82186880). Decompiled from
// the Xbox program. The topics' names are system-font text written into texture 11 (0x821A7B80 with the
// records at 0x825440F8: on, name, x, y; drawn at (0x1F7, 0xAA)); topics 3-5 come with the genes
// +0x1B44, +0x1B4A, +0x1B47 (0x821866A8).
#include "game/menus.h"
#include "game/menu_draw.h"
#include <cstdio>

namespace game {

namespace {
constexpr uint32_t kHtpItems = 0x82025AB0, kHtpSelect = 0x821867E0, kHtpConfirm = 0x82219B78, kHtpDone = 0x82186818,
                   kHtpCancel = 0x82186880;
struct TopicRec { const char* name; int32_t y; };
const TopicRec kTopics[6] = {{"HOW_TO_PLAY_MENU1", 0}, {"HOW_TO_PLAY_MENU2", 0x42}, {"HOW_TO_PLAY_MENU3", 0x84},
                             {"HOW_TO_PLAY_MENU4", 0xC6}, {"HOW_TO_PLAY_MENU5", 0x108}, {"HOW_TO_PLAY_MENU6", 0x14A}};
}  // namespace

void Menus::htp_help(int32_t item) {   // 0x82186648
    char name[32];
    std::snprintf(name, sizeof name, "HOW_TO_PLAY_COMMENT%d", htp_topics_[item] + 1);
    set_help(name);
}

void Menus::setup_how_to_play() {   // 0x821868F8
    // 0x821866A8: the topics open, and where the last two are written
    bool t3 = g.u8(0x1B44) != 0, t4 = g.u8(0x1B4A) != 0, t5 = g.u8(0x1B47) != 0;
    // (the PC leaves out topic 2, the online rankings; the topics after it move up, as the original moves
    // topic 5 up into topic 4's place when 4 is shut)
    bool shown[6] = {true, true, false, t3, t4, t5};
    htp_count_ = 0;
    htp_pic_.clear();
    for (int32_t k = 0; k < 6; k++) {
        if (!shown[k]) continue;
        TextPiece p;
        p.font.size = 0x1C;
        p.font.layout(host_.sys_text(kTopics[k].name) ? host_.sys_text(kTopics[k].name) : "");
        p.x = 0, p.y = kTopics[htp_count_].y;
        htp_pic_.push_back(std::move(p));
        htp_topics_[htp_count_++] = k;
    }
    int32_t n = htp_count_;
    items_.assign(size_t(n), MenuItem{});
    for (int32_t i = 0; i < n; i++) items_[size_t(i)] = {0x1D1, 0xB9 + 0x42 * i, 60, 60, kHtpSelect, kHtpConfirm, 1, 0};
    list_.init(&items_, kHtpItems, n, 0x1D, 0x1D, kHtpDone, kHtpCancel, g.i32(8));
    for (int32_t i = 0; i < n; i++) htp_up_[i] = i == 0 ? n - 1 : i - 1, htp_down_[i] = i == n - 1 ? 0 : i + 1;   // 0x82185728 / 0x82185710
    list_.set_nav(htp_up_, htp_down_, nullptr, nullptr);
    // (0x821A7C50: help1_512.png into textures 10-12 for the pages; the prompt bar 0x82179F50 (0xC))
    htp_help(g.i32(8) < n ? g.i32(8) : 0);
}

void Menus::draw_text_pieces(DrawList& d, const std::vector<TextPiece>& pic, int32_t x, int32_t y) {
    for (const TextPiece& p : pic)
        for (const FontQuad& q : p.font.quads)
            d.push(builder::kFontQuad, {fbits(float(x + p.x) + q.x), fbits(float(y + p.y) + q.y), fbits(q.w), fbits(q.h), fbits(q.u0),
                                        fbits(q.v0), fbits(q.uw), fbits(q.vh), int32_t(0xFFFFFFFFu)});
}

void Menus::draw_how_to_play(DrawList& d) {   // 0x82186590
    menu_title(d, tx_, int32_t(list_.fx), int32_t(list_.fy), "STR_HELP_OPTION_MENU", 0);
    draw_text_pieces(d, htp_pic_, 0x1F7, 0xAA);   // 0x821A4AE0 of texture 11
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

bool Menus::htp_call(uint32_t fn, int32_t b, int32_t& r) {
    switch (fn) {
    case kHtpSelect:   // 0x821867E0
        htp_help(b);
        host_.sound(0x87);
        r = 0;
        return true;
    case kHtpDone:   // 0x82186818
        g.set32(0x1DD4, htp_topics_[b]);
        g.set32(8, 0);
        g.set32(0x20, b);
        if (scene_ported(0x20)) change(0x20);
        else list_.stop_confirm();
        r = 1;
        return true;
    case kHtpCancel:   // 0x82186880
        g.set32(8, g.i32(0x1C));
        host_.sound(0xB1);
        wipe_.start(0x1B, help_count());
        change(0x29);
        r = 1;
        return true;
    default:
        return false;
    }
}

}  // namespace game
