// MUSIC (the game menu's 4th mode): the notice, scene 0x19 (setup 0x8218C868, update 0x8218C5F0, draw
// 0x8218C630; OK 0x8218C7B8, back 0x8218C7F8), then the song list, scene 0x1A (setup 0x8218BBF8 ->
// 0x8218B4E0, update 0x8218C290, draw 0x8218BCA0; the page 0x8218BDC0, the slide 0x8218C028, the preview
// 0x8218BA68 / 0x8218BB50, the go 0x8218B880, back 0x8218BC10), then scene 0xC (0x821A18B0 / 0x821A17C0:
// on to the generator, 0xB, in its music mode). Decompiled from the Xbox program.
//
// The Xbox listed the console's playlists (the first song of each); the PC lists the player's own sound
// files (the host's song list: the Music folder and the "music" folder by the game). 10 a page.
#include "game/menus.h"
#include "game/system_font.h"
#include "game/text.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace game {

namespace {
constexpr uint32_t kNoticeItems = 0x820264AC, kNoticeOk = 0x8218C7B8, kNoticeBack = 0x8218C7F8;
constexpr uint32_t kSongItems = 0x825443D8, kSongBack = 0x8218BC10;
constexpr int32_t kRows = 10;
const char* txt(const TextSource& tx, const char* name, int32_t i) { const char* s = tx.get(name, i); return s ? s : ""; }
void quads(DrawList& d, const FontText& f, float x, float y) {   // 0x8215C110
    for (const FontQuad& q : f.quads)
        d.push(builder::kFontQuad, {fbits(x + q.x), fbits(y + q.y), fbits(q.w), fbits(q.h), fbits(q.u0), fbits(q.v0),
                                    fbits(q.uw), fbits(q.vh), int32_t(0xFFFFFFFFu)});
}
// UTF-8: the first n characters
std::string first_chars(const std::string& s, size_t n, bool& cut) {
    size_t i = 0, k = 0;
    while (i < s.size() && k < n) {
        unsigned char c = (unsigned char)s[i];
        i += c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        k++;
    }
    cut = i < s.size();
    return s.substr(0, i);
}
}  // namespace

// 0x8218C868
void Menus::setup_music_notice() {
    if (music_seen_) return;
    items_.assign(1, MenuItem{0x82, 0x8B, 0x3C, 0x3C, 0, kNoticeOk, 1, 0});
    list_.init(&items_, kNoticeItems, 1, 0x1D, 0x1D, 0, kNoticeBack, 0);
    init_text("MUSIC_STAGE_COMMENT1");
    host_.load_help_texture(14, "help1_512.png");   // (0x821A7C50: the original's slot 6)
    // (0x821A7C50(6, 1): the picture's buttons; 0x82179F50(6): the prompt bar's)
}

void Menus::update_music_notice(const MenuPad& pad) {   // 0x8218C5F0
    if (!music_seen_) list_.update(pad, *this);
    else change(0x1A);
}

void Menus::draw_music_notice(DrawList& d) {   // 0x8218C630
    if (music_seen_) return;
    draw_text(d, txt(tx_, "STR_MUSIC_STAGE", 0), 640, 54, 2, 1, 0, -1, 100);   // 0x821846D8
    d.line(0x61, 0x278, 0x4A0, 0x278, 100, 0xFFFFFF, 0, 1);
    d.line(0x61, 0x279, 0x4A0, 0x279, 100, 0xFFFFFF, 0, 1);
    d.push(builder::kB4378, {kHelpPicture, 0, 0, 0x200, -0x54, 0x78, 0x78, 0});   // 0x821A4AE0
    d.push(builder::kSprite, {14, 0x29E, 0x30A, 0x3EE, 0x3AF, 800, 0x212, 0, 0x150, 0xA5, 0, 0, 2, 2, 0});   // 0x821A4990
    d.push(builder::kSprite, {14, 0x39E, 6, 0x47C, 0x89, 500, 0x212, 0, 0xDE, 0x83, 0, 0, 2, 2, 0});
}

// 0x8218B4E0
void Menus::setup_songs() {
    g.set32(0x970, 7);
    song_state_ = 0, song_count_ = 0, song_rows_ = 0, song_last_page_ = 0, song_page_ = 0;
    song_right_ = song_left_ = false;
    song_previewing_ = song_ready_ = false;
    song_target_ = 0.0f;
    song_at_ = 0, song_idle_ = 0, song_error_ = 0;
    song_names_.clear();
    song_long_.clear();
    // (0x82179F50(7): the prompt bar's buttons)
}

// 0x8218BDC0: the rows of a page
void Menus::song_page_fill(int32_t page) {
    int32_t first = page * kRows;
    if (song_count_ < first) first -= kRows;
    song_rows_ = song_count_ - first;
    if (song_rows_ > kRows) song_rows_ = kRows;
    song_names_.assign(size_t(song_rows_), FontText{});
    song_long_.assign(size_t(song_rows_), false);
    items_.assign(size_t(song_rows_), MenuItem{});
    for (int32_t i = 0; i < song_rows_; i++) {
        bool cut = false;   // 0x8215A9C0: 31 characters, then "..." (MUSIC_CHAR_MAX)
        std::string s = first_chars(host_.song_name(first + i), 0x1F, cut);
        song_long_[size_t(i)] = cut;
        song_names_[size_t(i)].layout(s.c_str());   // 0x8215BE20 (size 0x1C)
        items_[size_t(i)] = {175, 142 + 50 * i, 60, 60, 0, 0, 1, 0};
    }
    list_.init(&items_, kSongItems, song_rows_, 0x1D, 0x1D, 0, kSongBack, 0);
    // 0x821852D0: up and down wrap within the page
    for (int32_t i = 0; i < kRows; i++) {
        song_up_[i] = song_rows_ > 0 ? (i + song_rows_ - 1) % song_rows_ : -1;
        song_down_[i] = song_rows_ > 0 ? (i + 1) % song_rows_ : -1;
    }
    list_.set_nav(song_up_, song_down_, nullptr, nullptr);
}

// 0x8218B968: a message instead of the list (B leaves)
void Menus::song_fail(int32_t why) {
    song_error_ = why;
    song_state_ = 3;
    if (why == 1 || why == 2 || why == 3 || why == 4) {
        char name[32];
        std::snprintf(name, sizeof name, "MUSIC_STAGE_COMMENT%d", why + 1);
        const char* s = host_.sys_text(name);
        song_message_ = {};
        song_message_.escapes = true;
        song_message_.layout(s ? s : "");
    }
    bar_set(8);   // 0x82179B48 / 0x82179F50(8)
}

// 0x8218C028: the page's slide
void Menus::song_slide() {
    list_.fx += float(int32_t((song_target_ - list_.fx) * 0.2f));
    float near = (song_right_ || song_left_) ? 200.0f : 10.0f;
    if (!(song_target_ - near <= list_.fx && list_.fx <= song_target_ + near)) return;
    if (song_right_) {
        song_page_fill(song_page_);
        list_.fx = 1280.0f;
        song_right_ = false;
    } else if (song_left_) {
        song_page_fill(song_page_);
        list_.fx = -1280.0f;
        song_left_ = false;
    } else {
        return;
    }
    song_target_ = 0.0f;
}

void Menus::song_leave() {   // 0x8218BC10 / the message's B
    host_.song_stop();
    host_.stop_sounds();
    host_.sound(0x14);
    song_names_.clear();
}

// 0x8218C290
void Menus::update_songs(const MenuPad& pad) {
    if (song_state_ == 0) {   // 0x8218C150: the list read
        song_count_ = host_.song_count();
        if (song_count_ <= 0) { song_fail(4); return; }
        song_last_page_ = song_count_ / kRows;
        if (song_count_ == song_last_page_ * kRows) song_last_page_--;
        song_page_ = 0;
        song_page_fill(0);
        song_state_ = 1;
        return;
    }
    if (song_state_ == 3) {
        if (pad.pressed & 0x20) {   // B
            song_leave();
            wipe_.start(0x12, mode_count_);   // 0x82180648: the game menu's panels
            change(0x29);
        }
        return;
    }
    int32_t at = song_page_ * kRows + list_.cursor;
    if (song_state_ == 1) {
        if (song_at_ == at) {
            if (++song_idle_ > 9999) song_idle_ = 9999;
        } else {
            song_previewing_ = song_ready_ = false;
            song_idle_ = 0;
            song_at_ = at;
        }
        if (!song_previewing_ && song_idle_ > 0x3B) song_preview(at);   // a second on a row: hear it
        if (song_previewing_ && !song_ready_) song_check(at);
        if (!song_right_ && !song_left_) {
            if (pad.pressed & 4) {   // left
                if (song_page_ > 0) song_page_--, song_left_ = true, song_target_ = 1280.0f;
            } else if ((pad.pressed & 8) && song_page_ < song_last_page_) {
                song_page_++, song_right_ = true, song_target_ = -1280.0f;
            }
        }
        song_slide();
        if (-10.0f <= list_.fx && list_.fx <= 10.0f) {
            if (pad.pressed & 0x10) {   // A
                host_.sound(0x85);
                song_previewing_ = song_ready_ = false;
                song_state_ = 2;
            } else {
                list_.update(pad, *this);
            }
        }
        return;
    }
    // 2: the chosen song, read; then the stage
    if (!song_previewing_) song_preview(at);
    if (song_previewing_ && !song_ready_) song_check(at);
    song_slide();
    if (song_ready_) song_go();
}

// 0x8218BA68: the row's song starts (the preview)
void Menus::song_preview(int32_t i) {
    if (!host_.song_preview(i)) {
        song_fail(3);
        return;
    }
    song_previewing_ = true;
}

// 0x8218BB50: its tags read
void Menus::song_check(int32_t i) {
    if (!host_.song_tags(i, song_)) {
        song_fail(3);
        return;
    }
    song_ready_ = true;
}

// 0x8218B880: the song's title, artist and length to the generator; stage 9999; scene 0xC
void Menus::song_go() {
    song_names_.clear();
    g.set32(0x968, 9999);
    music_song_ = song_;
    change(0xC);
}

// 0x8218BCA0
void Menus::draw_songs(DrawList& d) {
    draw_text(d, txt(tx_, "STR_MUSIC_LIST_TITLE", 0), 640, 54, 2, 1, 0, -1, 100);
    d.line(0x61, 0x278, 0x4A0, 0x278, 100, 0xFFFFFF, 0, 1);
    d.line(0x61, 0x279, 0x4A0, 0x279, 100, 0xFFFFFF, 0, 1);
    if (song_state_ == 0) {
        draw_text(d, txt(tx_, "STR_NOW_LOADING", 0), 0x280, 0x15E, 2, 1, 0, -1, 100);
    } else if (song_state_ < 3) {   // 0x8218B638
        int32_t x = int32_t(list_.fx);
        for (int32_t i = 0; i < song_rows_; i++) {
            const MenuItem& it = items_[size_t(i)];
            const FontText& s = song_names_[size_t(i)];
            quads(d, s, float(it.x + x + 35), float(it.y - 15));
            if (song_long_[size_t(i)]) {
                if (song_dots_.quads.empty()) {
                    const char* dots = host_.sys_text("MUSIC_CHAR_MAX");
                    song_dots_.layout(dots ? dots : "...");
                }
                quads(d, song_dots_, float(it.x + x + 35) + s.width, float(it.y - 15));
            }
        }
        // 0x82185040: "page/pages" and the blinking arrows
        char buf[16];
        std::snprintf(buf, sizeof buf, "%d/%d", song_page_ + 1, song_last_page_ + 1);
        draw_text(d, buf, 0x280, 0x28F - 12, 0, 1, 0, -1, 100);
        if (frames % 30 < 15) {
            if (song_page_ != song_last_page_) d.push(builder::kSprite, {3, 0xDC, 0x30, 0xDC + 8, 0x30 + 0xE, 0x2C1, 0x28F, 0, 8, 0xE, 0, 0, 2, 2, 0});
        } else if (song_page_ != 0) {
            d.push(builder::kSprite, {3, 0xE4, 0x30, 0xE4 - 8, 0x30 + 0xE, 0x23F, 0x28F, 0, 8, 0xE, 0, 0, 2, 2, 0});
        }
        list_.draw(d, frames);
    } else {   // the message (0x8215BD60 at 150, 120, size 28)
        quads(d, song_message_, 150.0f, 120.0f);
    }
}

bool Menus::music_call(uint32_t fn, int32_t, int32_t& r) {
    r = 1;
    switch (fn) {
    case kNoticeOk:   // 0x8218C7B8
        change(0x1A);
        music_seen_ = true;
        return true;
    case kNoticeBack:   // 0x8218C7F8
        g.set32(8, g.i32(0x10));
        host_.sound(0xB1);
        music_seen_ = true;
        wipe_.start(0x12, mode_count_);
        change(0x29);
        return true;
    case kSongBack:   // 0x8218BC10
        song_leave();
        g.set32(8, g.i32(0x10));
        host_.sound(0xB1);
        wipe_.start(0x12, mode_count_);
        change(0x29);
        return true;
    default: return false;
    }
}

}  // namespace game
