// Stage::Update (0x82216708): one frame of a stage.
#pragma once
#include <cstdint>
#include <functional>
#include "enemies.h"
#include "stage.h"

namespace game {

struct StageFrameInputs {
    ScriptHost* host = nullptr;
    StageLoads* loads = nullptr;
    ScriptJumps jumps;                 // music_mode: 0x8256F604 == 1; timed_mode: 0x8256F605 == 1
    // 0x8219B770 on 0x82567A58 (score, 1): the real-time ranking (not when 0x8256E140 is 9999)
    std::function<void(int64_t)> ranking;
};

// what Update calls (each verified on its own); the defaults are the ports
struct StageSystems {
    virtual ~StageSystems() = default;
    virtual void groups_expire(EnemyContext& c) { game::groups_expire(c); }   // 0x821D78D0
    virtual void update_explosions(EnemyContext& c) { game::update_explosions(c); }   // 0x821D8D00
    virtual void sparks_tick(EnemyContext& c) { game::sparks_tick(c); }   // 0x821DDB38
    virtual void update_player(EnemyContext& c) { game::update_player(c); }   // 0x8221D730
    virtual void items_update(EnemyContext& c) { game::items_update(c); }   // 0x8221CE50
    virtual void move_main_groups(EnemyContext& c) { game::move_main_groups(c); }   // 0x822435C8
    virtual void move_attached_groups(EnemyContext& c) { game::move_attached_groups(c); }   // 0x821D1EB8
    virtual void move_shots(EnemyContext& c) { game::move_shots(c); }   // 0x82229C48
    virtual void fire_shots(EnemyContext& c) { game::fire_shots(c); }   // 0x8222B0C0
    virtual void dispatch_ships(EnemyContext& c) { game::dispatch_ships(c); }   // 0x821DE040
    virtual void collide_player(EnemyContext& c) { game::collide_player(c); }   // 0x8221F2C8
    virtual void fire_attached_groups(EnemyContext& c) { game::fire_attached_groups(c); }   // 0x821C2278
    virtual void run_pending(EnemyContext& c) { game::run_pending(c); }   // 0x821B4690
    virtual void warning_tick(Stage& s, StageLoads& ld, bool music) { s.warning_tick(false, ld, music); }   // 0x82215198
    virtual void emergency_tick(Stage& s, bool music) { s.emergency_tick(music); }                        // 0x82215358
    virtual void run_script(Stage& s, ScriptHost& h, const ScriptJumps& j) { s.run_script(h, j); }        // 0x822163F0
    virtual void frame_step(Stage& s) { s.frame_step(); }                                                 // 0x82211288
    virtual void scroll_tiles(Stage& s, bool next) { s.scroll_tiles(next); }                              // 0x82212700
};

void update_stage(Stage& s, EnemyContext& c, const StageFrameInputs& in, StageSystems* sys = nullptr);

// the original's enemies read the stage's scroll and layers through player +0x1B4 (= stage +0x4C); the
// port's player holds a copy (drift, fx_*, bunker_tiles): in before the movers, the scroll speeds back after
void scroll_to_player(const Stage& s, PlayerGuess& p);
void scroll_from_player(Stage& s, const PlayerGuess& p);

}  // namespace game
