// The scenes outside the stage, as far as the port has them: the title (0), the wipe between menus
// (0x29), the main menu (0x11) and the game menu (0x12). The scene loop is 0x8221B478 (the frame count
// first, then the scene's update), the change 0x8221ACC0 (the scene's setup, then scene = s, frames = 0),
// the drawing 0x8221A880.
//
// The PC's main menu keeps START GAME and HELP & OPTIONS and has EXIT in place of the Xbox's leader-
// boards, achievements, downloadable content and RETURN TO GAME LIBRARY (as the Interpol port did).
#pragma once
#include "game/generator.h"
#include "game/page_viewer.h"
#include "game/draw.h"
#include "game/menu_widget.h"
#include "game/results.h"
#include "game/level_border.h"
#include "game/stage_list.h"
#include "game/evolution.h"
#include "game/help_line.h"
#include "game/system_font.h"
#include "game/text.h"
#include "game/wipe.h"
#include <cstdint>
#include <string>
#include <vector>

namespace game {

struct EnemyContext;
struct ClassicGuess;

// 0x82185850: a best record's box at (x, y): the score (i64 at rec), chain (+0x14), Nagoya attacks (+0x18)
void record_box(DrawList& d, const TextSource& tx, int64_t score, int32_t chain, int32_t nagoya, int32_t x, int32_t y);

struct MenuHost {
    virtual ~MenuHost() = default;
    virtual void sound(int32_t id) = 0;                       // 0x82219718: < 100 music, >= 100 effect id - 100
    virtual const char* sys_text(const char* name) = 0;       // text.bin (null if none)
    virtual void quit() = 0;                                  // EXIT
    virtual void start_game(int32_t mode, int32_t from) = 0;  // into the stage (mode: the game menu's 0..4; from: the scene)
    virtual void next_stage(int32_t n) = 0;                    // scene 2 again with the stage +0x968 (keep 1)
    virtual void play_stage(int32_t n) = 0;                    // the stage list's choice: a new game from stage n
    virtual int32_t rand() = 0;                                // 0x82470910 (30 bits)
    virtual bool dlc(int32_t) { return true; }                 // 0x8215F5A8: the extra levels 3-5's content (0-2) installed
    // the arms select's demo: a stage's worth of objects of its own (none: the list without the demo)
    virtual EnemyContext* demo() { return nullptr; }
    virtual ClassicGuess* demo_classic() { return nullptr; }
    virtual void set_ship(int32_t) {}                          // the stage's +0x46C (0x82211100): the ship to play
    virtual void save() {}                                     // 0x8215FFB8: the records to the save
    virtual const uint8_t* generator_data() { return nullptr; } // generator.bin (the stage generator's pieces)
    virtual uint32_t random() { return 0; }                    // 0x82470910
    virtual void resume() {}                                   // the pause's RESUME GAME (0x82187430): the stage again
    virtual void leave_stage() {}                              // the pause's EXIT GAME, yes: the stage dropped
    virtual void stop_sounds() {}
    virtual void stop_effect(int32_t) {}                       // 0x821A6568: one cue
    virtual void stop_music() {}                               // 0x821A6640
    virtual int32_t load_menu_texture(int32_t, const char*) { return 0; }   // a picture of menu_button into a slot (its width)
    virtual int32_t music_current() { return -1; }             // 0x820E3D78
    virtual bool true_ending() { return false; }
    // the music mode's songs (the PC's stand-in for the console's playlists)
    virtual int32_t song_count() { return 0; }
    virtual std::string song_name(int32_t) { return std::string(); }      // its title (or file name), UTF-8
    virtual bool song_preview(int32_t) { return false; }                   // it starts (looping)
    virtual bool song_tags(int32_t, GenSong&) { return false; }            // its title, artist and length
    virtual void song_stop() {}               // the player's +0x1E4 == 1: the last invaders destroyed
    // the drawn part (alpha > 8) of a loaded help picture's area x0, y0, x1, y1 (end not included), as
    // x, y, w, h; false if the area is empty
    virtual bool picture_bounds(int32_t, const int32_t*, int32_t*) { return false; }
    virtual void load_help_texture(int32_t, const char*) {}   // 0x821A7C50: a picture of texture_help into a slot                              // 0x82219860: the effects and the music stopped
    virtual void set_volumes(float, float) {}                  // 0x820E3CC0 / 0x820E3C58: the BGM and SE volumes (0..1)
};

class Menus : public MenuCalls, public ResultsSound, public StageListHost {
public:
    Menus(const TextSource& tx, MenuHost& host) : tx_(tx), host_(host), list13_(g, tx, *this), page_(g, list13_) {}

    int32_t scene = 0, frames = 0;       // the game object's +0, +4
    int32_t main_cursor = 0;             // +8
    bool help_line = true;               // +0x984 (a setting)
    bool collection_open = false;        // (0x8256F329)

    void change(int32_t s);              // 0x8221ACC0
    void genes_loaded() { gene_sides(g, sides_); }
    // after a save is loaded (0x82160660): the genes' sides, and the comments line from +0x984
    void save_loaded() { gene_sides(g, sides_); help_line = g.i32(0x984) != 0; }   // (after the save's genes change: the sides again)
    void update(const MenuPad& pad);     // 0x8221B478
    void draw(DrawList& d);              // 0x8221A880

    int32_t call(uint32_t fn, uint32_t a, int32_t b) override;
    void sound(int32_t id) override { host_.sound(id); }
    // the stage list's host
    const char* sys_text(const char* name) override { return host_.sys_text(name); }
    void help_set(const char* t) override { help_.set(t, 0x27B, 0x280, 100, -4); }
    void help_text(const char* t) override { help_.set_text(t); }
    void help_update() override { help_.update(help_line); }
    void help_draw(DrawList& d) override { help_.draw(d, help_line); }
    bool help_on() override { return help_line; }
    void new_game() override {}
    // the scene 2 setup's mark (0x8221ACC0: +0xAD8 + 0x18 n = 1 unless +0x970 is 7): the stage has been played
    void default_settings();             // 0x82535E98's
    void clear_save(bool keep_settings); // 0x822198D0
    float f32(uint32_t o) const;
    void set_f32(uint32_t o, float f);
    void stage_started(int32_t n) { if (g.i32(0x970) != 7 && n >= 0 && n < 0xAF) g.set32(0xAD8 + 0x18 * uint32_t(n), 1); }

    GameObj g;                           // the game object's image (the save's records, the gene, ...)
    ResultsInputs results;               // the stage's numbers for scene 7 (set before change(7))
    Generator gen;                       // scene 0xB: the challenge (and music) stage built

private:
    const TextSource& tx_;
    MenuHost& host_;
    MenuPad pad_;
    MenuWidget list_;
    std::vector<MenuItem> items_;
    Wipe wipe_;
    HelpLine help_;
    bool title_sound_ = false;           // 0x8256CFC8
    // the game menu (0x8254380C: the modes, 0x82543820: their labels; 0x82569CD0 how many)
    int32_t modes_[5] = {}, mode_labels_[5] = {}, mode_count_ = 0;
    int32_t main_actions_[3] = {0, 2, 6};
    StageList list13_;                   // scene 0x13
    LevelBorder border_;                 // scene 0x2C
    GenePage page_;                      // scene 0x2A
    GeneSides sides_;                    // (0x8217C598's; rebuilt from the save's genes on load)
    int32_t evolve(int32_t kind);        // 0x8217D560 (the full game: 0x8217CA30)
    void stage_end(int32_t r);           // after the results or the gene page: 2 the next stage, 8 / 9, the rest

    void set_help(const char* name);
    int32_t game_menu_list();            // 0x82180648
    void setup_main();                   // 0x82182F28
    void setup_game_menu();              // 0x82180D78
    // the extra levels' menu, scene 0x14 (0x8217EA48 setup, 0x8217EB60 update, 0x8217E6B8 draw)
    int32_t extra_lists();               // 0x8217E7E0: the lists open (0x82185A30), their numbers in order_
    void setup_extra_menu();
    void draw_extra_menu(DrawList& d);
    void list_next();                    // the lists' (0x13, 0x15, 0x16) done / cancel
    int32_t order_[5] = {}, extra_count_ = 0;
    void draw_main(DrawList& d);         // 0x82182C38
    void draw_game_menu(DrawList& d);    // 0x821809B0
    // the arms select, scenes 0x17 / 0x18 (arms_select.cpp)
    void setup_arms(int32_t from);       // 0x8218DBD8 (from: the list to go back to)
    void update_arms(const MenuPad& pad);   // 0x8218D580
    void draw_arms(DrawList& d);         // 0x8218D748
    void arms_select(int32_t i);         // 0x8218DFA0 / 0x8218D970
    bool arms_call(uint32_t fn, int32_t b, int32_t& r);
    int32_t arms_nav_[4][10] = {};
    int32_t arms_ship_ = 0, arms_from_ = 0x13;   // 0x8256C8CC
    bool arms_swing_ = false, arms_swing_back_ = false;   // 0x8256C8C8 / C9: ship 8's demo turns
    int32_t arms_stage_ = 0;             // the stage it starts
    // after the game (game_end.cpp): the total result 10, retry 5
    int32_t list_scene() const;          // the list to go back to (by +0x970)
    void setup_total();                  // 0x821889D8
    void update_total(const MenuPad& pad);   // 0x8218A088
    void draw_total(DrawList& d);        // 0x82189860
    void setup_retry();                  // 0x8221ACC0's case 5
    bool retry_call(uint32_t fn, int32_t b, int32_t& r);
    void draw_retry(DrawList& d);        // 0x82219598
    // the pause 4 and its exit question 3 (pause.cpp); HELP & OPTIONS 0x1B (help_options.cpp)
    int32_t pause_count() const;         // 0x82187788 (0x82569E30)
    void setup_pause();                  // 0x82187B80
    void draw_pause(DrawList& d);        // 0x821877B0
    void setup_exit();                   // 0x82185F20
    void draw_exit(DrawList& d);         // 0x82185C38
    void back_to_pause();                // 0x82185D08
    bool pause_call(uint32_t fn, int32_t b, int32_t& r);
    int32_t help_count() const;          // 0x8249FF88
    void setup_help_options();           // 0x821864A0
    void draw_help_options(DrawList& d); // 0x821861B8
    bool help_options_call(uint32_t fn, int32_t b, int32_t& r);
    bool scene_ported(int32_t s) const;  // (the help pages still to come)
    int32_t help_from_ = 0x11;           // 0x825440DC: the scene HELP & OPTIONS goes back to
    int32_t help_dec_ = 1;               // 0x82569DEC (1 from the main menu, 0 from the pause)
    int32_t settings_from_ = 1;          // 0x8256C914 (0x8218E610): 1 from the main menu, 0 from the pause
    // SETTINGS 0x1C (settings.cpp)
    struct SettingValues { int32_t stock = 0, difficulty = 0; float bgm = 0, se = 0; int32_t vibration = 0, comments = 0; };
    SettingValues set_, set_was_;        // 0x8256C8FC.. being set, 0x8256C8E4.. as they were
    PageRecord set_rec_[4];              // 0x82544930
    PageViewer set_view_[4];             // 0x8256F628..
    int32_t diff_list_[5] = {0, 1, 2, 3, 4};   // 0x82544918
    void setup_settings();               // 0x8218F438
    void update_settings(const MenuPad& pad);   // 0x8218E9C0
    void draw_settings(DrawList& d);     // 0x8218EF38
    void settings_defaults();            // 0x8218E8A0
    bool settings_call(uint32_t fn, int32_t b, int32_t& r);
    // HOW TO PLAY 0x1F (how_to_play.cpp)
    struct TextPiece { FontText font; int32_t x = 0, y = 0; };   // system-font text written into a texture
    std::vector<TextPiece> htp_pic_;     // texture 11's topics
    int32_t htp_topics_[6] = {}, htp_count_ = 0;   // 0x82569DF0.., 0x82569E08
    int32_t htp_up_[6] = {}, htp_down_[6] = {};
    void htp_help(int32_t item);         // 0x82186648
    void setup_how_to_play();            // 0x821868F8
    void draw_how_to_play(DrawList& d);  // 0x82186590
    void draw_text_pieces(DrawList& d, const std::vector<TextPiece>& pic, int32_t x, int32_t y);
    bool htp_call(uint32_t fn, int32_t b, int32_t& r);
    // the pages 0x20 (help_pages.cpp)
    int32_t page_topic_ = 0;
    std::vector<FontText> page_texts_;   // the topic's text texture's rows
    int32_t page_pic_[10][4] = {};          // each help picture's drawn part (x, y, w, h; w 0: none)
    PageRecord page_rec_;
    PageViewer page_view_;               // 0x8256F628's (the settings' first)
    void setup_help_pages();             // 0x821811B0
    void update_help_pages(const MenuPad& pad);   // 0x821813A8
    void draw_help_pages(DrawList& d);   // 0x821814E8
    // CREDITS 0x2D (credits.cpp)
    int32_t roll_state_ = 0, roll_fade_ = 0, credits_music_ = -1;   // 0x82569098, 0x825690A4, 0x82569090
    bool roll_credits_ = false;          // 0x825690A0
    void setup_credits();                // 0x8217AE98
    void update_credits(const MenuPad& pad);   // 0x8217AFA8
    void draw_credits(DrawList& d);      // 0x8217AF08
    void credits_exit();                 // 0x8217AF10
    // the ending, scene 6 (the same roll)
    int32_t walk_x_ = 0;                 // 0x8256909C
    void setup_roll();                   // 0x8217B078
    void update_roll(const MenuPad& pad);   // 0x8217C278
    void update_ending(const MenuPad& pad);
    void ending_page_step();             // 0x8217C220
    void draw_ending_page(DrawList& d);  // 0x8217C100's pages
    // MUSIC: the notice 0x19, the songs 0x1A (music_mode.cpp)
    bool music_seen_ = false;            // 0x8256C804
    int32_t song_state_ = 0, song_count_ = 0, song_rows_ = 0, song_last_page_ = 0, song_page_ = 0;   // 0x8256C7DC, 7E0, 7E4, 7E8, 7EC
    bool song_right_ = false, song_left_ = false;                 // 0x8256C7F0 / 7F1
    bool song_previewing_ = false, song_ready_ = false;           // 0x8256C7F2 / 7F3
    float song_target_ = 0.0f;                                    // 0x82569DD8
    int32_t song_at_ = 0, song_idle_ = 0, song_error_ = 0;        // 0x8256C7FC / C800 / C7F4
    int32_t song_up_[10] = {}, song_down_[10] = {};               // 0x82569E48 / E70
    std::vector<FontText> song_names_;
    std::vector<bool> song_long_;
    FontText song_dots_, song_message_;
    GenSong song_;                       // 0x8256C3F8: the song read
    void setup_music_notice();           // 0x8218C868
    void update_music_notice(const MenuPad& pad);
    void draw_music_notice(DrawList& d);
    void setup_songs();                  // 0x8218B4E0
    void update_songs(const MenuPad& pad);   // 0x8218C290
    void draw_songs(DrawList& d);        // 0x8218BCA0
    void song_page_fill(int32_t page);   // 0x8218BDC0
    void song_fail(int32_t why);         // 0x8218B968
    void song_slide();                   // 0x8218C028
    void song_leave();
    void song_preview(int32_t i);        // 0x8218BA68
    void song_check(int32_t i);          // 0x8218BB50
    void song_go();                      // 0x8218B880
    bool music_call(uint32_t fn, int32_t b, int32_t& r);
    // COLLECTION, scene 0x26 (collection.cpp)
    PageRecord coll_rec_[21];
    PageViewer coll_view_[21];
    bool coll_on_[21] = {};
    int32_t coll_up_[21] = {}, coll_down_[21] = {};               // 0x8256C970 / C918
    int32_t coll_count_ = 0;                                      // 0x8256C9C4
    int32_t coll_music_ = 100, coll_effect_ = -1;                 // 0x8256F5AC / F5A8
    int32_t coll_rows();                 // 0x8218FD70
    void setup_collection();             // 0x8218FF20
    void update_collection(const MenuPad& pad);   // 0x8218F7B8
    void draw_collection(DrawList& d);   // 0x8218F948
    bool coll_call(uint32_t fn, int32_t b, int32_t& r);
    // the prompt bar (prompt_bar.cpp)
    struct BarHint { int32_t kind = 0, x = 0, y = 0; };
    BarHint bar_[7];
    int32_t bar_n_ = 0;
    bool bar_loaded_ = false;
    int32_t bar_size_[3] = {};
    FontText bar_text_[7];
    void bar_clear();                    // 0x82179B48
    void bar_add(int32_t kind, int32_t xi, int32_t yi);   // 0x82179ED8
    void bar_set(int32_t mode);          // 0x82179F50
    int32_t bar_mode(int32_t s) const;
    void draw_bar(DrawList& d);          // 0x821798A8
public:
    GenSong music_song_;                 // the generator's song (0x8256F808 -> +0x18)
private:
    // CONTROLS 0x21 (controls.cpp)
    FontText controls_text_;
    void setup_controls();               // 0x8217AD90
    void update_controls(const MenuPad& pad);   // 0x8217ADF8
    void draw_controls(DrawList& d);     // 0x8217ABC8
    // INITIALIZE 0x1D / 0x1E (initialize.cpp)
    void init_text(const char* name);
    void setup_init_ask();               // 0x82186F30
    void setup_init_done();              // 0x82186A50
    void draw_init(DrawList& d, bool ask);   // 0x82186D00 / 0x82186B50
    void update_init_done(const MenuPad& pad);   // 0x82186AB8
    bool init_call(uint32_t fn, int32_t b, int32_t& r);
};

}  // namespace game
