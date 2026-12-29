// The stage's modes around Update: Stage::Frame (0x82218280) and what it calls. Decompiled from
// the Xbox program; verified by bench/tests/enemies.cpp ("stage flow").
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "game/classic.h"
#include "game/enemies.h"
#include "game/stage.h"
#include "game/stage_frame.h"
#include "game/text.h"

namespace game {

// the globals the flow reads and sets
struct StageFlowGlobals {
    bool trial = false;          // IsTrialVersion (0x82160E10)
    bool trial_end_25 = false;   // 0x82569039 (0x82160E30): the trial ends at stage 25
    uint8_t f531 = 0;            // 0x8256F531 (1 when the classic opening ends)
    int32_t e188 = 0, e18c = 0, e2b4 = 0;   // 0x8256E188, 0x8256E18C, 0x8256E2B4 (1 when a stage clear is over)
    int32_t d7dc = 0;            // 0x8256D7DC (made even on each mode change)
    int32_t challenge_bgm = 0;   // 0x8256F690 (0x82243860): the BGM of stages 76-174
};

// the music stage's map state kept between its plays (0x8256F6B8.., 0x82244178 / 0x82244258)
struct MapResume {
    bool kept = false;
    int32_t tileset = 0;
    TileLayer layers[2];
    int32_t wave_a[3] = {}, wave_b[3] = {};
    int32_t layer_order = 0, map_count = 0;
    std::vector<std::pair<int32_t, int32_t>> map_sizes;
    std::vector<std::vector<int8_t>> maps;
};

// what the flow calls that is not ported yet (the classic opening's object at Stage+0x150, ...)
struct StageFlowInputs;
struct StageFlowSystems : StageSystems {
    // (ported: these call the port; the test logs them instead)
    virtual void update(Stage& s, EnemyContext& c, const StageFrameInputs& in) { update_stage(s, c, in, this); }   // 0x82216708
    virtual void weapons_reset(EnemyContext& c) { game::weapons_reset(c); }                        // 0x82228508
    virtual void free_group(EnemyContext& c, EnemyGroup& g) { free_enemy_group(c, g); }            // 0x821D3308
    virtual void end_sparks(EnemyWorld& w, std::array<int32_t, 160>& a) { start_end_sparks(w, a); }   // 0x82213EB0
    virtual void save_maps(Stage& s, MapResume* r);       // 0x82244178
    virtual void restore_maps(Stage& s, MapResume* r);    // 0x82244258
    // the 1978 invaders (the stage's +0x150 object, game/classic.h; none: nothing happens)
    ClassicGuess* classic = nullptr;
    const Stage* classic_stage = nullptr;     // (its +0x938 and +0x914, read at each call)
    ClassicStage classic_words() const { return classic_stage ? ClassicStage{classic_stage->frames_938, classic_stage->stage_number} : ClassicStage{}; }
    virtual bool classic_on() { return classic && classic->w[ClassicGuess::kDir] != -1; }   // **(Stage+0x150) != -1
    virtual void classic_reset(EnemyContext& c) { if (classic) game::classic_reset(*classic, c); }                     // 0x821B4730
    virtual void classic_b4ab8(EnemyContext& c) { if (classic) classic_march(*classic, c, classic_words()); }           // 0x821B4AB8
    virtual void classic_b55f8(EnemyContext& c) { if (classic) classic_bombs_fall(*classic, c); }                      // 0x821B55F8
    virtual void classic_b5b30(EnemyContext& c) { if (classic) classic_shots_hit(*classic, c, classic_words()); }      // 0x821B5B30
    virtual void classic_b8758(EnemyContext& c) { if (classic) classic_ship_hit(*classic, c); }                        // 0x821B8758
    virtual void classic_b5970(EnemyContext& c) { if (classic) classic_drop_bomb(*classic, c); }                       // 0x821B5970
    virtual void explosions_reset(EnemyContext& c) { game::explosions_reset(*c.explosions); }   // 0x821D7950
    virtual void player_ship(EnemyContext& c, int32_t ship, int32_t keep) { ship_start(c, ship, keep, score_attack_guess()); }   // 0x8221CC40
    virtual void attached_36(EnemyContext&) {}                // 0x821B16C0
    virtual bool score_attack_guess() { return false; }       // 0x8221CBE0
    virtual void menu_5_guess() {}                            // 0x82199B50 (0x82192E18 +0x65C, 5)
    virtual bool net_end_guess() { return false; }            // 0x82149200(+0x28 of 0x820E0628)
    virtual void rumble_start_guess() {}                      // pad 0 (0x82572070 +4 -> +0x10): its +0x24(0), the motors on
    virtual void rumble_stop_guess() {}                       // its +0x28(0): off
};

struct StageFlowInputs {
    StageFrameInputs frame;
    StageFlowGlobals* globals = nullptr;
    const TextSource* text = nullptr;
    MapResume* resume = nullptr;
};

// 0x8203ADB4 the tileset of stages 0-75 (then the next table's words, as the original reads on)
int32_t stage_tileset(int32_t stage);
// 0x822459D8: stage n's BGM (0x8203AEE8)
int32_t stage_bgm(int32_t stage);

int32_t stage_rules(int32_t stage, int32_t k);   // 0x82245988: the player's +0x214 / +0x218 / +0x21C for a stage
// 0x82213660: a stage begins (mode 0): keep 1 keeps the score and the ship, 2 the saved script place
void stage_init(Stage& s, EnemyContext& c, int32_t number, int32_t keep, StageFlowGlobals& g, StageFlowSystems& sys);
void stage_set_mode(Stage& s, EnemyContext& c, int32_t mode, StageFlowGlobals& g);   // 0x822156C0
void stage_rumble_tick(Stage& s, StageFlowSystems& sys);                               // 0x82214B98
void stage_rumble(Stage& s, StageFlowSystems& sys, int32_t frames);               // 0x82213008
void stage_end_check(Stage& s, EnemyContext& c, bool net, StageFlowGlobals& g, StageFlowSystems& sys);   // 0x82216048
void stage_intro(Stage& s, EnemyContext& c, StageFlowSystems& sys);                   // 0x82211148
void stage_spin_start(Stage& s, EnemyWorld& w);                                       // 0x82213F78
void stage_spin_step(Stage& s);                                                       // 0x82212E88
void stage_restart(Stage& s, EnemyContext& c, const TextSource& tx, StageFlowSystems& sys);   // 0x82213798
void stage_setup(Stage& s, EnemyContext& c, const TextSource& tx, StageFlowSystems& sys);     // 0x82215410
void stage_start(Stage& s, EnemyContext& c, const StageFlowInputs& in, StageFlowSystems& sys); // 0x82216250
void stage_start_bgm(Stage& s, bool music_mode, int32_t challenge_bgm);              // 0x82215648
// 0x82218280 Stage::Frame: one frame of whichever mode the stage is in
void stage_frame(Stage& s, EnemyContext& c, const StageFlowInputs& in, StageFlowSystems* sys = nullptr);

}  // namespace game
