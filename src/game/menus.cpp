#include "game/menus.h"
#include "game/menu_draw.h"
#include "game/menu_font.h"
#include "game/scenes.h"
#include <cstdio>
#include <algorithm>
#include <cstdlib>

namespace game {

namespace {
// the callbacks (the original's addresses)
constexpr uint32_t kMainSelect = 0x82182920, kConfirmSound = 0x82219B78, kMainDone = 0x82182DC0, kMainCancel = 0x8245A3D8;
constexpr uint32_t kGameSelect = 0x821808D0, kGameDone = 0x82180C68, kGameCancel = 0x82180948;
constexpr uint32_t kExtraSelect = 0x8217E8B8, kExtraDone = 0x8217E930, kExtraCancel = 0x8217E9D0, kExtraItems = 0x82023DE0;
constexpr uint32_t kMainItems = 0x820250D8, kGameItems = 0x82024350;
// 0x820253E0 / 0x820254E0: up / down for n + 1 items (each wraps round)
int32_t g_up[8][8], g_down[8][8];
void make_nav() {
    static bool done = false;
    if (done) return;
    done = true;
    for (int n = 0; n < 8; n++)
        for (int i = 0; i < 8; i++) {
            g_up[n][i] = i <= n ? (i == 0 ? n : i - 1) : -1;
            g_down[n][i] = i <= n ? (i == n ? 0 : i + 1) : -1;
        }
}
// the items: x 379, y 159 + 86 i, 60 x 60, a button (0x820250D8, 0x82024350)
std::vector<MenuItem> column(int32_t n, uint32_t select) {
    std::vector<MenuItem> v;
    v.resize(size_t(n));
    for (int32_t i = 0; i < n; i++) v[size_t(i)] = {379, 159 + 86 * i, 60, 60, select, kConfirmSound, 1, 0};
    return v;
}
// 0x82025244: the main menu's actions' help lines (the port's 6 is its own: EXIT)
const char* const kMainHelp[7] = {"MAIN_MENU_TEXT1", "MAIN_MENU_TEXT2", "MAIN_MENU_TEXT4", "MAIN_MENU_TEXT5_XBOX",
                                  "MAIN_MENU_TEXT3", "PAUSE_MENU_TEXT2", "MAIN_MENU_TEXT6_PC"};
}  // namespace

// ---- the scenes ----
void Menus::set_help(const char* name) {
    if (!host_.sys_text(name) && getenv("SI_TEST_SCENES")) fprintf(stderr, "no help text %s\n", name);
    help_.set(host_.sys_text(name), 0x27B, 0x280, 100, -4);
}

void Menus::change(int32_t s) {
    switch (s) {
    case 0: title_sound_ = false; break;   // 0x821912E0 (the profile's checks)
    case 0x11: setup_main(); break;
    case 0x12: setup_game_menu(); break;
    case 7: results_records(g, results); host_.save(); break;   // 0x82188D90 (the ranking's upload: none on the PC; saved here)
    case 0x2C: border_.setup(g); break;            // 0x82190D00
    case 0x13: list13_.setup(-1); break;           // 0x8218D000(game, -1, 1)
    case 0x14: setup_extra_menu(); break;          // 0x8217EA48
    case 0x15: list13_.setup_extra(-1, -1); break; // 0x8217F380(game, -1, 1, -1)
    case 0x16: list13_.setup_challenge(-1); break; // 0x8217A6F0(game, -1, 1)
    case 0x17:
    case 0x18: setup_arms(scene); break;           // 0x8218DBD8
    case 10: setup_total(); break;                 // 0x821889D8
    case 4: setup_pause(); break;                  // 0x82183460 (0x82187B80)
    case 3: setup_exit(); break;                   // 0x821834F0 (0x82185F20)
    case 0x1B: setup_help_options(); break;        // 0x821864A0
    case 0x1C: setup_settings(); break;            // 0x8218F438
    case 0x1D: setup_init_ask(); break;            // 0x82186F30
    case 0x21: setup_controls(); break;            // 0x8217AD90
    case 0x1F: setup_how_to_play(); break;         // 0x821868F8
    case 0x20: setup_help_pages(); break;          // 0x821811B0
    case 0x2D: setup_credits(); break;             // 0x8217AE98
    case 0x19: setup_music_notice(); break;        // 0x8218C868
    case 0x26: setup_collection(); break;          // 0x8218FF20
    case 0x1A: setup_songs(); break;               // 0x8218BBF8
    case 6: setup_roll(); break;                   // 0x8221B21C: 0x822130C8 (the pad's rumble off) and 0x8217B078
    case 0x1E: setup_init_done(); break;           // 0x82186A50
    case 0xB:   // 0x822438F0 (0x8256F684 = 1, F694 = the challenge from the list's done; 0 the music mode's)
        if (g.i32(0x968) == 9999) gen.setup(host_.generator_data(), 0, 0, host_.random(), music_song_);
        else gen.setup(host_.generator_data(), 1, g.i32(0x9B8), host_.random(), GenSong{});
        break;
    case 5: setup_retry(); break;
    default: break;
    }
    scene = s;
    frames = 0;
    bar_set(bar_mode(s));   // (0x8221ACDC clears the bar; the scene's setup sets its own)
}

void Menus::update(const MenuPad& pad) {
    pad_ = pad;
    frames++;
    switch (scene) {
    case 0:   // 0x82191368
        if (!title_sound_) { host_.sound(0x84); title_sound_ = true; }
        if (pad.pressed & 0x1FFF0) {   // 0x821860B8
            host_.sound(0x14);
            wipe_.start(0x11, 6);
            change(0x29);
        }
        break;
    case 0x27:   // 0x8221B748: "challenge clear", then the ending's roll (0x8217B078 as scene 6's setup)
        if (frames > 240) change(6);
        break;
    case 0x29:   // 0x82183E88
        if (wipe_.update(frames, pad.pressed)) change(wipe_.get(Wipe::kNext));   // 0x82183CE0
        break;
    case 7: {   // 0x82189D80
        g.set32(4, frames);
        int32_t r = results_update(g, pad.pressed, results, *this, [this](int32_t k) { return evolve(k); });
        frames = g.i32(4);
        if (r != -1) stage_end(r);
        break;
    }
    case 8:
    case 9:   // the banner, then the gene's page (0x8217E5A0; 0x82179B48 the prompt bar: the app's)
        if (frames < 0x68) break;
        g.set32(4, frames);
        page_.setup(g.i32(0));
        host_.save();   // 0x8217E5A0 -> 0x8217E558
        if (page_.unported) {   // (a ship's or an extra tree's gene: its page is to come)
            stage_end(page_.end(sides_, [this]() { return host_.rand(); }, nullptr, [this](int32_t id) { host_.sound(id); }));
            break;
        }
        scene = 0x2A, frames = 0;
        break;
    case 0x2A:   // 0x8217DB50 (the autosave: done at once on the PC)
        g.set32(4, frames);
        if (page_.update(pad.pressed, true, sides_)) {
            frames = g.i32(4);
            stage_end(page_.end(sides_, [this]() { return host_.rand(); }, nullptr, [this](int32_t id) { host_.sound(id); }));
            break;
        }
        frames = g.i32(4);
        break;
    case 0x2C:   // 0x82191190
        border_.update(list13_, pad.pressed);
        if (border_.finished) {
            border_.finished = 0;
            change(border_.get(LevelBorder::kNext));
        }
        break;
    case 0x13:
    case 0x15:
    case 0x16:   // 0x8217A108
        list13_.update(pad);
        list_next();
        break;
    case 0x14:   // 0x8217EB60 (the ranking: idle on the PC)
        help_.update(help_line);
        list_.update(pad, *this);
        break;
    case 0x11:   // 0x82182B00
    case 0x12:   // 0x82180B88
        help_.update(help_line);
        list_.update(pad, *this);
        break;
    case 0x17:
    case 0x18: update_arms(pad); break;   // 0x8218D580
    case 10: update_total(pad); break;    // 0x8218A088
    case 0x1C: update_settings(pad); break;   // 0x8218E9C0
    case 0x1D: list_.update(pad, *this); break;   // 0x82186C40 (the save: done at once)
    case 0x1E: update_init_done(pad); break;  // 0x82186AB8
    case 0x21: update_controls(pad); break;   // 0x8217ADF8
    case 0x1F: help_.update(help_line); list_.update(pad, *this); break;   // 0x821843A0
    case 0x20: update_help_pages(pad); break;   // 0x821813A8
    case 0x2D: update_credits(pad); break;    // 0x8217AFA8
    case 6: update_ending(pad); break;        // 0x8217C278
    case 0x19: update_music_notice(pad); break;   // 0x8218C5F0
    case 0x26: update_collection(pad); break;    // 0x8218F7B8
    case 0x1A: update_songs(pad); break;      // 0x8218C290
    case 0xC: change(0xB); break;             // 0x821A17C0
    case 4: case 3: case 0x1B:            // 0x821878C8, 0x82185BF8, 0x821843A0
        help_.update(help_line);
        list_.update(pad, *this);
        break;
    case 0xB:   // 0x82243988 eight times, then 0x82243CA0
        for (int32_t i = 0; i < 8 && gen.phase() < 2; i++) gen.step();
        if (gen.phase() == 2) {
            int32_t n = g.i32(0x968);
            if (n == 9999) {   // 0x82245240: the music stage
                g.set8(0x1E2C, 1);
                if (g.u8(0x1B65) == 0) {
                    host_.stop_sounds();
                    host_.set_ship(0);
                    host_.play_stage(n);
                } else {
                    arms_stage_ = n;
                    change(0x17);
                }
            } else if (g.u8(0x1E2D) == 0) {
                g.set8(0x1E2D, 1);
                if (g.u8(0x1B65) == 0) {
                    host_.set_ship(0);
                    host_.play_stage(n);
                } else {
                    arms_stage_ = n;
                    change(0x17);
                }
            } else {
                host_.play_stage(n);   // (scene 0x28)
            }
        }
        break;
    case 5:
        list_.update(pad, *this);
        help_.update(help_line);
        break;
    default: break;
    }
}

int32_t Menus::evolve(int32_t kind) {
    return evolve_check(g, sides_, kind, [this]() { return host_.rand(); }, nullptr);   // (0x822190E8: the app copies the genes at each stage start)
}

// what the results (0x82189D80) or the gene page's end (0x8217DA50) chose
void Menus::stage_end(int32_t r) {
    if (r == 0x100) {   // 0x82188E90 -> 0x82188AB8
        ResultsNext out;
        r = results_next(g, out);
        if (out.stop_sounds) host_.stop_sounds();
        if (out.sound >= 0) host_.sound(out.sound);
        if (out.wipe_to_menu) wipe_.start(0x12, game_menu_list());   // 0x82183D60(0x12, 0x82180648())
        if (r == 0xD) r = 0x12;   // (scene 0xD, for a stage number no game has: not ported; the game menu)
    }
    if (r == 2) host_.next_stage(g.i32(0x968));
    else if (r == 8 || r == 9 || r == 10 || r == 5 || r == 0xB || r == 0x27 || r == 0x29 || r == 0x12) change(r);
}

void Menus::draw(DrawList& d) {
    switch (scene) {
    case 0: draw_title_screen(d, tx_, frames); break;
    case 0x29: wipe_.draw(d); break;
    case 0x27:   // 0x8221AB30
        if (frames < 0xEF) {   // STR_CHALLENGE_CLEAR's lines (0x820354B8: y 350, 370, 390), blinking between two looks
            static const int32_t kY[3] = {350, 370, 390};
            int32_t n = std::min(tx_.count("STR_CHALLENGE_CLEAR"), 3);
            for (int32_t i = 0; i < n; i++)
                draw_text(d, tx_.get("STR_CHALLENGE_CLEAR", i), 640, kY[i], 0, 1, (frames & 1) ? 0 : 1, -1, 100);
        } else if (frames == 0xEF) {
            d.line(0, 120, 427, 120, 0, 0xFFFFFF, 0, 0);   // 0x82213350
        }
        break;
    case 7: g.set32(4, frames); draw_results(d, tx_, g, results); break;
    case 8:
    case 9: draw_banner(d, tx_, frames); break;   // 0x822191C0
    case 0x2A: g.set32(4, frames); page_.draw(d, frames); break;   // 0x8217DE60
    case 0x2C: border_.draw(d, list13_, g); break;
    case 0x13:
    case 0x15:
    case 0x16: g.set32(4, frames); list13_.draw(d, 0, frames); break;
    case 0x14: draw_extra_menu(d); break;
    case 0x11: draw_main(d); break;
    case 0x12: draw_game_menu(d); break;
    case 0x17:
    case 0x18: draw_arms(d); break;
    case 10: draw_total(d); break;
    case 4: draw_pause(d); break;
    case 3: draw_exit(d); break;
    case 0x1B: draw_help_options(d); break;
    case 0x1C: draw_settings(d); break;
    case 0x1D: draw_init(d, true); break;
    case 0x1E: draw_init(d, false); break;
    case 0x21: draw_controls(d); break;
    case 0x1F: draw_how_to_play(d); break;
    case 0x20: draw_help_pages(d); break;
    case 0x2D: case 6: draw_credits(d); break;   // 0x8217C1C8
    case 0x19: draw_music_notice(d); break;
    case 0x26: draw_collection(d); break;
    case 0x1A: draw_songs(d); break;
    case 0xB: draw_generate_wait(d, tx_); break;   // 0x82243A30
    case 5: draw_retry(d); break;
    default: break;
    }
    draw_bar(d);
    expand_pictures(d, help_.font);
}

// ---- the main menu (0x11) ----
void Menus::setup_main() {
    make_nav();
    items_ = column(3, kMainSelect);
    if (main_cursor < 0 || main_cursor > 2) main_cursor = 0;
    list_.init(&items_, kMainItems, 3, 0x1D, 0x1D, kMainDone, kMainCancel, main_cursor);
    list_.set_nav(g_up[2], g_down[2], nullptr, nullptr);
    set_help(kMainHelp[main_actions_[main_cursor]]);   // 0x821828A8
}

void Menus::draw_main(DrawList& d) {
    int32_t y = int32_t(list_.fy), x = int32_t(list_.fx);
    menu_title(d, tx_, x, y, "STR_MAIN_MENU_PC", 0);
    menu_panels(d, x, y, 0, 3 * 8, 0);
    static const int32_t kOrder[3] = {1, 2, 3};
    menu_labels(d, tx_, items_, x, y, 0, 3, "STR_MAIN_MENU_PC", -1, kOrder);
    menu_fades(d);
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

// ---- the game menu (0x12) ----
// the lists' done / cancel (0x8218CF00 / 0x8217F258 / 0x8217A5F8, 0x8218CF90 / 0x8217F308 / 0x8217A680)
void Menus::list_next() {
    int32_t n = list13_.next;
    if (n == -1) return;
    list13_.next = -1;
    int32_t kind = list13_.kind;
    if (n == 0x17) {   // ships opened: choose one first
        arms_stage_ = list13_.stage;
        change(0x17);
        return;
    }
    if (n == 0xB) {   // the challenge: its stage built first
        change(0xB);
        return;
    }
    if (n == 2) {
        host_.play_stage(list13_.stage);
        return;
    }
    if (n != 0x2C) return;
    if (kind < 0) {   // the border out, then the wipe to the game menu
        border_.start_out(list13_, g, 0x29, 0);
        change(0x2C);
        wipe_.start(0x12, game_menu_list());
    } else if (kind == 6) {
        border_.start_out(list13_, g, 0x29, 6);
        change(0x2C);
        wipe_.start(0x12, game_menu_list());
    } else {   // back to the extra levels' menu
        border_.start_out(list13_, g, 0x29, kind + 1);
        change(0x2C);
        wipe_.start(0x14, extra_lists());
    }
}

// 0x8217E7E0 / 0x82185A30: lists 1 and 2 open with ships 0 and 6 (+0x1B38, +0x1B3E), 3-5 with their content
int32_t Menus::extra_lists() {
    int32_t n = 0;
    if (g.u8(0x1B38) != 0) order_[n++] = 0;
    if (g.u8(0x1B3E) != 0) order_[n++] = 1;
    for (int32_t k = 0; k < 3; k++)
        if (host_.dlc(k)) order_[n++] = 2 + k;
    return n;
}

void Menus::setup_extra_menu() {
    make_nav();
    extra_count_ = extra_lists();
    if (g.i32(8) > extra_count_) g.set32(8, 0);
    items_.assign(5, MenuItem{});
    for (int32_t i = 0; i < 5; i++) items_[size_t(i)] = {379, 503 - 86 * i, 60, 60, kExtraSelect, kConfirmSound, 1, 0, 0, 0, 0, i + 1};
    list_.init(&items_, kExtraItems, extra_count_, 0x1D, 0x1D, kExtraDone, kExtraCancel, g.i32(8));
    list_.set_nav(g_down[extra_count_ - 1], g_up[extra_count_ - 1], nullptr, nullptr);   // (the items go up the screen)
    char name[32];
    snprintf(name, sizeof name, "EXTRA_LEVEL_TEXT%d", order_[g.i32(8)] + 1);
    set_help(name);
}

void record_box(DrawList& d, const TextSource& tx, int64_t score, int32_t chain, int32_t nagoya, int32_t x, int32_t y) {
    auto get = [&](const char* n) { const char* s = tx.get(n, 0); return s ? s : ""; };
    d.line(x + 0xD, y, 0x500, y, 100, 0xFFFFFF, 0, 1);
    int32_t lx = x + 0x14A, vx = x + 600;
    char b[32];
    menu_text(d, get("STR_BEST_RECORD"), 0, lx, y - 0x22, 100, 0, 0);
    menu_text(d, get("STR_HIGH_SCORE"), 0, lx, y + 10, 100, 0, 0);
    snprintf(b, sizeof b, "%lld", (long long)score);
    draw_text(d, b, vx, y + 0xF, 0, 0, 0, -1, 100);
    menu_text(d, get("STR_CHAIN"), 0, lx, y + 0x28, 100, 0, 0);
    snprintf(b, sizeof b, "%d", chain);
    draw_text(d, b, vx, y + 0x2D, 0, 0, 0, -1, 100);
    menu_text(d, get("STR_NAGOYA_ATTACK"), 0, lx, y + 0x46, 100, 0, 0);
    snprintf(b, sizeof b, "%d", nagoya);
    draw_text(d, b, vx, y + 0x4B, 0, 0, 0, -1, 100);
}

void Menus::draw_extra_menu(DrawList& d) {
    int32_t c = list_.cursor;
    int32_t y = int32_t(list_.fy), x = int32_t(list_.fx);
    menu_panels(d, x, y, 0, extra_count_ * 8, 1);
    menu_labels(d, tx_, items_, x, y, 0, extra_count_, "STR_EXTRA_LEVEL", c, order_);
    if (c >= 0 && c < extra_count_)
    {
        uint32_t rec = 0x9D0 + 0x20 * uint32_t(items_[size_t(order_[c])].w28);
        record_box(d, tx_, g.i64(rec), g.i32(rec + 0x14), g.i32(rec + 0x18), items_[size_t(c)].x + x, items_[size_t(c)].y + y);
    }
    menu_fades(d);
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

int32_t Menus::game_menu_list() {
    int32_t n = 1;
    modes_[0] = 0, mode_labels_[0] = 1;
    if (extra_lists() != 0) modes_[1] = 1, mode_labels_[1] = 2, n = 2;
    modes_[n] = 2, mode_labels_[n] = 3;
    modes_[n + 1] = 3, mode_labels_[n + 1] = 4;
    n += 2;
    if (collection_open || g.u8(0x1B51) != 0) modes_[n] = 4, mode_labels_[n] = 5, n++;   // (0x8256F329: the first music heard)
    return n;
}

void Menus::setup_game_menu() {
    make_nav();
    mode_count_ = game_menu_list();
    items_ = column(mode_count_, kGameSelect);
    int32_t c = 0;
    list_.init(&items_, kGameItems, mode_count_, 0x1D, 0x1D, kGameDone, kGameCancel, c);
    list_.set_nav(g_up[mode_count_ - 1], g_down[mode_count_ - 1], nullptr, nullptr);
    char name[32];
    snprintf(name, sizeof name, "GAME_MENU_TEXT%d", modes_[c] + 1);
    set_help(name);
}

void Menus::draw_game_menu(DrawList& d) {
    int32_t y = int32_t(list_.fy), x = int32_t(list_.fx);
    menu_title(d, tx_, x, y, "STR_GAME_MENU", 0);
    menu_panels(d, x, y, 0, mode_count_ * 8, 0);
    int32_t cursor = modes_[list_.cursor] == 4 ? -1 : list_.cursor;
    menu_labels(d, tx_, items_, x, y, 0, mode_count_, "STR_GAME_MENU", cursor, mode_labels_);
    // (0x82185850, the mode's best record box: with the saved records, step 2)
    menu_fades(d);
    help_.draw(d, help_line);
    list_.draw(d, frames);
}

// ---- the callbacks ----
int32_t Menus::call(uint32_t fn, uint32_t, int32_t b) {
    if (int32_t r = 0; arms_call(fn, b, r) || retry_call(fn, b, r) || pause_call(fn, b, r) || help_options_call(fn, b, r) || settings_call(fn, b, r) || init_call(fn, b, r) || htp_call(fn, b, r) || music_call(fn, b, r) || coll_call(fn, b, r)) return r;
    switch (fn) {
    case kConfirmSound: host_.sound(100 + 0x21); return 1;   // (0x821A64B8: SE33 at the centre)
    case kMainSelect:
        set_help(kMainHelp[main_actions_[b]]);
        host_.sound(0x87);
        return 0;
    case kMainDone: {
        main_cursor = b;
        int32_t a = main_actions_[b];
        if (a == 0) {
            wipe_.start_close_open(0x12, 3, game_menu_list(), 0, scene);
            change(0x29);
        } else if (a == 6) {
            host_.quit();
        } else if (a == 2) {   // HELP & OPTIONS (0x82182DC0)
            help_dec_ = 1, help_from_ = 0x11;
            wipe_.start_close_open(0x1B, 3, help_count(), 0, scene);
            change(0x29);
        } else {
            list_.stop_confirm();
        }
        return 1;
    }
    case kMainCancel: return 1;
    case kGameSelect: {
        char name[32];
        snprintf(name, sizeof name, "GAME_MENU_TEXT%d", modes_[b] + 1);
        set_help(name);
        host_.sound(0x87);
        return 0;
    }
    case kGameDone:   // 0x82180C68
        g.set32(8, 0), g.set32(0x10, b);
        if (modes_[b] == 0) {   // NORMAL (0x82180808 once the ranking is in: none on the PC)
            wipe_.start_close(0x2C, mode_count_, 0, scene);
            change(0x29);
            border_.start_in(list13_, g, 0x13, 0);
            return 1;
        }
        if (modes_[b] == 1) {   // EXTRA (0x82180B40: the content check, at once on the PC)
            wipe_.start_close_open(0x14, mode_count_, extra_lists(), 0, scene);
            change(0x29);
            return 1;
        }
        if (modes_[b] == 2) {   // CHALLENGE (0x82180808)
            wipe_.start_close(0x2C, mode_count_, 0, scene);
            change(0x29);
            border_.start_in(list13_, g, 0x16, 6);
            return 1;
        }
        if (modes_[b] == 3) {   // MUSIC (0x82160E10, a custom soundtrack on: none on the PC)
            g.set32(0x48, -1);
            wipe_.start_close(0x19, mode_count_, 0, scene);
            change(0x29);
            return 1;
        }
        if (modes_[b] == 4) {   // COLLECTION
            wipe_.start_close(0x26, mode_count_, 0, scene);
            change(0x29);
            return 1;
        }
        return 1;
    case kExtraSelect: {   // 0x8217E8B8
        char name[32];
        snprintf(name, sizeof name, "EXTRA_LEVEL_TEXT%d", order_[b] + 1);
        set_help(name);
        host_.sound(0x87);
        return 1;
    }
    case kExtraDone:   // 0x8217E930 (and 0x8217EB60 once the ranking is in)
        g.set32(0x96C, order_[b]);
        g.set32(8, 0), g.set32(0x14, b);
        wipe_.start_close(0x2C, extra_lists(), 0, scene);
        change(0x29);
        border_.start_in(list13_, g, 0x15, g.i32(0x96C) + 1);
        return 1;
    case kExtraCancel:   // 0x8217E9D0
        g.set32(8, g.i32(0x10));
        host_.sound(0xB1);
        wipe_.start_close_open(0x12, extra_lists(), game_menu_list(), 0, scene);
        change(0x29);
        return 1;
    case kGameCancel:
        host_.sound(0xB1);
        wipe_.start_close_open(0x11, mode_count_, 3, 0, scene);
        change(0x29);
        return 1;
    default: return 0;
    }
}

}  // namespace game
