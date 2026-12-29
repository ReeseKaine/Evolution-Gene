// The stage: runs a stage script (stage_script.h) and owns the playfield frame.
// Decompiled from the Xbox program; verified against it by bench/tests/stage.cpp.
// Fields carry the original's byte offset in a comment (the test maps them one to one);
// names ending in _guess or f_<offset> are not understood yet.
#pragma once
#include <array>
#include <cstdint>
#include <utility>
#include <vector>
#include <deque>
#include "game/score.h"
#include "game/visualizer.h"
#include "game/stage_script.h"

namespace game {

// Everything the stage asks of the rest of the game that is not ported yet. One method per
// original function, so the test can compare the calls made with the original's.
struct StageWorld : Random {
    virtual int32_t frame_rate() = 0;                                       // FrameRate::Get()->+4
    virtual Visualizer& visualizer() = 0;                                   // (*0x82567A4C)->+0xC
    virtual void visualizer_pattern_guess(int32_t n) = 0;                   // 0x82159088
    virtual void sound_stop_guess() = 0;                                    // 0x821A6598
    virtual void sound_reset_guess() = 0;                                   // 0x821A6640
    virtual void sound_play(int32_t id, int32_t a, int32_t b, int32_t c) = 0;   // 0x821A64B8
    virtual void bgm_select_guess(int32_t n) = 0;                           // 0x821A65E0 (the BGM to play)
    virtual void bgm_start_guess() = 0;                                     // 0x821A6610
    virtual void user_music_guess(bool flag) = 0;                           // 0x821A6908: (re)start the player's own music
    virtual bool user_music_on_guess() { return false; }                    // (0x821A6828())->+0xC == 1
    virtual void user_music_stop_guess() {}                                 // 0x821A6958
    // 0x8256D7D8 == 16 and 0x82149510(+0x28 of 0x820E0628, 0xA8): the network session keeps the music
    virtual bool net_hold_guess() = 0;
};

// what the script runner 0x822163F0 calls outside the stage
struct ScriptHost {
    virtual ~ScriptHost() = default;
    virtual void enemy_command(const uint16_t* cmd) = 0;   // 0x821B3460 (with the stage's objects)
    virtual void stage_command(const uint16_t* cmd) = 0;   // 0x822157F0 (the game: Stage::command)
    virtual int32_t bgm_check_guess() = 0;                 // 0x821A6AA0 on the sound manager (0: the jump may happen)
    virtual void bgm_loop_guess() = 0;                     // the sound manager's +8 = 2
    virtual void keep_pending() = 0;                       // 0x821A7F38 on the player: pending entries' +0x258 = 1
};
// what the stage loads from the game's data
struct StageLoads {
    virtual ~StageLoads() = default;
    virtual const uint8_t* map_record(int32_t id) = 0;   // 0x821A7678: map list id's map.bin record (0x8203B1A4 names)
    // 0x821A7C50 on the texture loader 0x821A7DE0: n textures into slots from slot, from the (name, flag)
    // records at rec (in the program: 0x82037D90 + 8 x boss for the bosses' own)
    virtual void load_textures(int32_t slot, int32_t n, uint32_t rec) = 0;
};

// the globals the runner's two jumps read
struct ScriptJumps {
    bool music_mode = false;   // 0x8256F604 == 1: the music stage loops back (after 450 s, every 8th frame, when the sound allows)
    bool timed_mode = false;   // 0x8256F605 == 1: jumps when the time limit has passed
    int32_t loop_time = 0;     // 0x8256F7D4 the jump's script time (s): the jump goes there while the clock is before it
    int32_t loop_command = 0;  // 0x8256F7D8 the command the script goes on from
    int32_t time_limit = 0;    // 0x8254672C (x 30 frames: 0x82243810)
};

struct DrawList;
struct TextSource;
struct PlayerGuess;

struct FramePiece {   // one edge piece of the playfield frame
    int32_t a, b, c, d;
};

// one map layer: three sub-layers of tile bytes (bits 0-5 the tile + 1, 6-7 its flips)
struct TileLayer {
    const int8_t* map[3] = {};         // +0x00 (guest pointers in the original)
    int32_t width[3] = {};             // +0x0C bytes per row (0: sub-layer off)
    int32_t f_18[3] = {};              // +0x18
    int32_t scroll_x[3] = {};          // +0x24 (x 256)
    int32_t scroll_y[3] = {};          // +0x30
    int32_t col0[3] = {}, col1[3] = {};   // +0x3C, +0x48 the columns drawn (inclusive)
    int32_t row0[3] = {}, row1[3] = {};   // +0x54, +0x60 the rows drawn
};

struct Stage {
    // +0x10..+0x33 are the score globals (score.h): shared with the enemies' code when given
    explicit Stage(ScoreGuess* shared = nullptr) : score_(shared ? shared : &own_score_) {}
    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;
    ScoreGuess own_score_;
    ScoreGuess* score_;
    int64_t& f_010 = score_->score;            // +0x010 this stage's score (cleared when a stage starts)
    int64_t& score = score_->score2;           // +0x018 the total
    int32_t& nagoya_24 = score_->near_misses;  // +0x024 the NAGOYA ATTACK count (shots brushed past)
    int32_t& chain_28 = score_->chain;         // +0x028 the chain
    int32_t& chain_time_2c = score_->chain_timer;   // +0x02C (the chain shows while > 0; it blinks after 30 s)
    int32_t& f_030 = score_->best_chain;       // +0x030 the best chain (cleared when a stage starts)
    StageWorld* world = nullptr;
    int32_t f_000 = 0;                 // +0x000 the BGM playing (0x82214A40; set to -1 by command 0x78)
    int32_t mode_04 = 0;               // +0x004 (1-3: the stage title shows; 3: the last stage's)
    int32_t tick_08 = 0;               // +0x008 frames drawn (bit 0: the dim frames)
    int32_t tileset = 0;               // +0x04C the tiles' texture (8 animates)
    TileLayer layers[2];               // +0x050, +0x0BC
    int32_t layer_order = 0;           // +0x140 (1: the layer at 0x50 first)
    // +0x144 / +0x148 / +0x14C: the stage's map list (0x822122A8: count, (width, rows) pairs, the maps)
    int32_t map_count = 0;
    std::vector<std::pair<int32_t, int32_t>> map_sizes;
    std::vector<const int8_t*> maps;
    // (the maps' bytes: kept until the stage goes, as the layers may still point at a list the
    // original has freed or dropped)
    std::deque<std::vector<int8_t>> map_store;
    int32_t wave_a[3] = {};            // +0x128 (commands 0x6E-0x70, divided by the frame rate)
    int32_t wave_b[3] = {};            // +0x134
    int32_t ship_46c = 0;              // +0x46C the ship type drawn (draw_ship's ship)
    StageScript script;                // +0x48C words, +0x490 starts, +0x494 count
    int32_t next_command = 0;          // +0x498
    int32_t frame_mode = 0;            // +0x49C
    int32_t frame_color_a = 0;         // +0x4A0
    int32_t frame_color_b = 0;         // +0x4A4
    int32_t frame_timer = 0;           // +0x4A8 counts to the next new frame piece
    int32_t frame_4ac = 0, frame_4b0 = 0;   // +0x4AC, +0x4B0 (120 after the boss warning)
    FramePiece frame_a[28] = {};       // +0x4B4 pieces moving across (a, c = x; b, d = y?)
    FramePiece frame_b[28] = {};       // +0x674 pieces moving up and down
    int32_t frame_a_speed[28] = {};    // +0x834 (0 = piece not in use)
    int32_t frame_b_speed[28] = {};    // +0x8A4 (an angle in modes 7 and 15)
    int32_t stage_number = 0;          // +0x914
    int32_t f_91c = 0;                 // +0x91C
    int32_t f_920 = 0;                 // +0x920
    int32_t f_924 = 0;                 // +0x924
    int32_t clock = 0;                 // +0x928 frames since the script's time 0 (x frame rate)
    int32_t title_end = 0;             // +0x92C the stage title shows while tick_08 < this
    int32_t saved_clock = 0;           // +0x930
    int32_t saved_command = 0;         // +0x934
    // the flow around Update (stage_flow.cpp)
    int32_t stock_020 = 0;             // +0x020 the game's ship stock setting (0x821A2EB0)
    int32_t f_93c = 0;                 // +0x93C (cleared by the stage's init)
    int32_t next_game_34 = 0;          // +0x034 the game mode asked for (1-5; 0x8221ACC0 reads it)
    // the pad's rumble (0x82213008, the enemies' bgm_fade_guess; the input system 0x82572070: its +4 ->
    // +0x10 is pad 0, whose +0x24(0) starts the motors and +0x28(0) stops them)
    int32_t rumble_on_154 = 0;         // +0x154 (set: the vibration option is on)
    int32_t rumble_wait_158 = 0;       // +0x158 frames to the stop (0x822130C8)
    int32_t rumble_state_15c = 0;      // +0x15C 0: running; 1: (asks for a restart); 2: stopped
    std::array<int32_t, 160> end_sparks{};   // +0x160 16 sparks of 10 words (0x82213EB0), drawn at the stage clear
    std::array<std::array<int32_t, 9>, 3> spin{};   // +0x3E0 three turning things of the stage clear (0x82213F78 / 0x82212E88)
    int32_t f_918 = 0;                 // +0x918 (3 or 4: the stage start adds an attached group of type 0x36)
    int32_t frames_938 = 0;            // +0x938 frames in this mode (tick_08 = frames x 30 / (rate x 30))

    void command(const uint16_t* cmd);                        // 0x822157F0 one script command
    void wave(int32_t kind, int32_t a, int32_t b);            // 0x82212670
    void frame_shape(int32_t mode);                           // 0x82213878 (then 50 steps)
    void frame_step();                                        // 0x82211288 one frame of the frame
    void special_command(int32_t code, const uint16_t* args);  // 0x82212180 codes 200-206
    void draw_frame(DrawList& d) const;                       // 0x82211C40 the playfield frame's lines
    void draw_tiles(DrawList& d) const;                       // 0x82213C38 the two map layers
    void draw_tile(DrawList& d, int32_t tile, int32_t x, int32_t y, int32_t flips, int32_t flag, int32_t z) const;   // 0x822131C0
    // 0x82212700 the layers' scroll (by wave_a / wave_b) and the tiles in view; next_maps: the globals
    // 0x8256F604 / 0x8256F605 (either 1): tileset 7's sub-layers move on to the list's maps when they scroll past 0
    void scroll_tiles(bool next_maps);
    // 0x822163F0 the commands whose time has come (after 0x82212A40 / 0x82212B20, the two jumps)
    void run_script(ScriptHost& h, const ScriptJumps& j);
    // the map list (stage_update.cpp)
    void reset_layers(int32_t tileset);                       // 0x822124C0 both layers off, the tileset set
    void clear_maps();                                        // 0x82212410 (the count stays)
    // 0x822122A8: map list id (1..175) from its map.bin record (null: none; the count is then kept):
    // u32, u32 count, then per map u32 width, u32 rows (big endian) and the rows' bytes
    int32_t load_maps(int32_t id, const uint8_t* rec);
    // 0x82212580: maps 3*group.. onto the layer not in front, which then goes in front; mode: where
    // it starts (1 the top, 2 the right, 3 0xF000 across, else 0; all 0x1B00 left)
    void use_maps(int32_t group, int32_t mode);
    // 0x82215198 the boss warning's clock (f_920): at 33 s the boss's texture (and boss 3's maps), at
    // 162/30 s its end and the boss's BGM; no_load: the first call of a frame after a load
    void warning_tick(bool no_load, StageLoads& ld, bool music_mode);
    // 0x82215358 EMERGENCY's clock (f_924, 40 s); then in the music mode the player's music again unless
    // the world's net_hold_guess
    void emergency_tick(bool music_mode);
    // 0x82214A40: BGM n (n >= 100: sound effect n - 100 with a, b, c). In the music mode the stage
    // tunes and the boss tunes (0x82035030) leave the player's own music playing.
    void play_bgm(int32_t n, int32_t a, int32_t b, int32_t c, bool music_mode);
    void bgm_stop(bool music_mode);   // 0x82212F90 (the music stops; f_000 = -1)
    // the messages (draw_stage_text.cpp)
    void draw_warning(DrawList& d, const TextSource& tx) const;     // 0x82216EC8 the boss warning (f_920 >= 0)
    // 0x82216A58 the stage title; late: 0x8221CBE0 (the title starts 200 frames in instead of 20)
    void draw_title(DrawList& d, const TextSource& tx, bool late) const;
    void draw_emergency(DrawList& d, const TextSource& tx) const;   // 0x82217B20 (f_924 >= 0)
    // 0x82217D68 the stock, score, chain, NAGOYA ATTACK, rank and GAME OVER; rank: (*0x82567A58)->+0x4C
    // (0 none, -1 the real-time ranking's "waiting", -2 "------"); language: the text object's +0x1C
    void draw_info(DrawList& d, const TextSource& tx, const PlayerGuess& pl, int32_t rank, int32_t language) const;
};

}  // namespace game
