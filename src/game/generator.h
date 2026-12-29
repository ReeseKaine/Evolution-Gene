// The stage generator (scene 0xB, "STR_GENERATE_WAIT"): builds a challenge stage (76-174) or the
// music stage (9999) out of the script and map pieces in generator.bin. Decompiled from the Xbox
// program: 0x822438F0 setup, 0x82243988 one step (eight a frame), 0x82243A30 the draw.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "game/stage_script.h"

namespace game {

struct DrawList;
struct TextSource;

// the music mode's song (0x8256F808 -> +0x18: +4 the title, +8 the artist, UTF-16; the player's +0x1C
// its length in ms)
struct GenSong {
    std::u16string title, artist;
    uint32_t length_ms = 0;
};

// what the generator leaves in the stage object (0x8256D800) and its globals
struct GeneratedStage {
    bool ready = false;
    StageScript script;                                     // +0x48C / +0x490 / +0x494
    int32_t map_count = 0;                                  // +0x144
    std::vector<std::pair<int32_t, int32_t>> map_sizes;     // +0x148 (width, rows)
    std::vector<std::vector<int8_t>> maps;                  // +0x14C (empty: none)
    int32_t loop_time = 0, loop_command = 0;                // 0x8256F7D4 / 0x8256F7D8: the boss part
    int32_t time_limit = 0;                                 // 0x8254672C (seconds)
    int32_t bgm = 0;                                        // 0x8256F690 the challenge's BGM
    int32_t f68c = 0;                                       // 0x8256F68C (the row's +0x18)
    bool three_d = false;                                   // 0x8256F688: the "3D" pieces
    // 0x82567C00: the 3D background's 24 pieces (only the generator sets it; no 3D background yet)
    int32_t bg3d_parity = 0;
    int32_t bg3d_seed = -1;
    std::array<std::string, 24> bg3d_names;
};

class Generator {
public:
    // 0x822438F0 (with 0x82243AD8 / 0x822450F8 and 0x82244690). mode 0 music, 1 challenge;
    // challenge 0-98 (0x8256F694); seed: 0x82470910's random, of which the low 16 bits count.
    void setup(const uint8_t* arc, int32_t mode, int32_t challenge, uint32_t seed, const GenSong& song);
    // 0x82243988: one step. Returns the phase after it (2: done; 0x82243CA0 / 0x82245240 then)
    int32_t step();
    int32_t phase() const { return phase_; }
    GeneratedStage out;

private:
    const uint8_t* arc_ = nullptr;
    int32_t mode_ = 1, challenge_ = 0, phase_ = 0;
    uint32_t seed_ = 0;                  // 0x82546740
    int32_t row_[8] = {};                // 0x8256F6B4: the challenge's row of 0x82038838
    GenSong song_;
    int32_t dc_ = 0, e0_ = 0, e4_ = 0, e8_ = 0;   // 0x8256F7DC words, F7E0 time, F7E4 commands, F7E8 the next break
    int32_t ec_ = 0;                     // 0x8256F7EC the boss's number
    int32_t letter_ = 0, piece_ = 0;     // 0x8256F7F0 the map set (a-j), F7F4 the map piece
    int32_t map_at_[3] = {};             // 0x8256F7F8 each map's bytes so far
    int32_t f804_ = 0;
    int32_t ti_ = 0, ai_ = 0, add_ = 0;  // 0x8256F814 / 818 / 81C: the music mode's place in the title / artist
    uint32_t rand();                     // (0x82546740 * 0x41C64E6D + 0x3039) >> 4
    const std::u16string& title() const;
    const std::u16string& artist() const;
    int32_t append(const std::string& name, bool force);   // 0x82244358
    void add_command(const int32_t* words, int32_t n);      // 0x822444C0 / 0x82244548
    int32_t script_step();               // 0x82244848
    void maps_start();                   // 0x82244A50
    void map_piece(const std::string& name);   // 0x82244B78
    int32_t map_step();                  // 0x82244D00
    void choose_letter();                // 0x82243B98 / 0x82245190
    std::string boss_name();             // 0x82244000 / 0x822458B0
};

// 0x82243A30: "STR_GENERATE_WAIT", centred
void draw_generate_wait(DrawList& d, const TextSource& tx);

}  // namespace game
