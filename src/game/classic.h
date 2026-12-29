// The 1978 invaders (the stage's +0x150 object): 55 invaders in a main group that march one at a
// time, their three bombs in an attached group, the UFO in another main group, the ground's dents.
// Used by stage 0 (the classic opening, rules 7) and the arms select's demo window (any ship).
//   0x821B4730 reset, 0x821B4AB8 march (and the UFO), 0x821B55F8 the bombs fall, 0x821B5B30 the
//   ship's shots hit them, 0x821B8758 a bomb or an invader hits the ship, 0x821B5970 an invader
//   drops a bomb; drawn by 0x821B8948 (invaders, UFO) and 0x821B8C20 (bombs, blasts, the ground).
#pragma once
#include "game/draw.h"
#include "game/enemies.h"
#include <array>
#include <cstdint>

namespace game {

// 0x1C0 bytes, as the original lays them out (word k at +4k)
struct ClassicGuess {
    static constexpr int32_t kDir = 0x00;       // the march's direction (-1 not started; 0 right, 1 down, 2 left, 3 down)
    static constexpr int32_t kNextDir = 0x01;   // the direction once this round is done
    static constexpr int32_t kNext = 0x02;      // the invader that moves next (0..54)
    static constexpr int32_t kState = 0x03;     // +0x0C 55 states: 0/1 the two frames, 2/3 exploding, 4 gone
    static constexpr int32_t kStep = 0x3A;      // the march's four-note step (0..3)
    static constexpr int32_t kFlag = 0x3B;      // its top byte (+0xEC): rules 7's march sound has started
    static constexpr int32_t kExploding = 0x3C; // an invader is exploding (the march waits)
    static constexpr int32_t kLeft = 0x3D;      // invaders left
    static constexpr int32_t kGroup = 0x3E;     // their main group
    static constexpr int32_t kBombWait = 0x3F;  // frames until the next bomb
    static constexpr int32_t kBombs = 0x40;     // bombs that may be dropped
    static constexpr int32_t kBombTimer = 0x41; // 3 timers: the bombs' fall steps
    static constexpr int32_t kBombGroup = 0x44; // the bombs' attached group (3)
    static constexpr int32_t kDentX = 0x45;     // 3: a bomb's ground blast (x in pixels) ...
    static constexpr int32_t kDentTimer = 0x48; // ... and its timer
    static constexpr int32_t kBlastXY = 0x4B;   // 3 (x, y) pixels: a bomb shot in the air ...
    static constexpr int32_t kBlastTimer = 0x51;// ... and its timer
    static constexpr int32_t kUfoSpeed = 0x54;  // +-0x200
    static constexpr int32_t kUfo = 0x55;       // -1 none, 16 flying, 15..0 exploding
    static constexpr int32_t kUfoTimer = 0x56;  // the wait before it comes (or its step timer)
    static constexpr int32_t kUfoGroup = 0x57;  // its main group
    std::array<int32_t, 0x58> w{};
    std::array<uint8_t, 0x60> ground{};         // +0x160 the ground's dents (2 pixels a byte, from x 24)
    int32_t ufo_hit_f530 = 0;                   // the game object's byte +0x1D58 (0x8256F530): ship 9 shot the UFO in stage 0
    uint8_t flag() const { return uint8_t(uint32_t(w[kFlag]) >> 24); }
    void set_flag(uint8_t b) { w[kFlag] = int32_t((uint32_t(w[kFlag]) & 0x00FFFFFFu) | uint32_t(b) << 24); }
};

// the stage's words the object reads: +0x938 the frames in this mode, +0x914 the stage number
struct ClassicStage {
    int32_t frames_938 = 0;
    int32_t stage_914 = 0;
};

void classic_reset(ClassicGuess& k, EnemyContext& c);                          // 0x821B4730
void classic_march(ClassicGuess& k, EnemyContext& c, const ClassicStage& s);   // 0x821B4AB8
void classic_bombs_fall(ClassicGuess& k, EnemyContext& c);                     // 0x821B55F8
void classic_shots_hit(ClassicGuess& k, EnemyContext& c, const ClassicStage& s);   // 0x821B5B30
void classic_ship_hit(ClassicGuess& k, EnemyContext& c);                       // 0x821B8758
void classic_drop_bomb(ClassicGuess& k, EnemyContext& c);                      // 0x821B5970
void draw_classic_invaders(const ClassicGuess& k, EnemyContext& c, DrawList& d, int32_t dim);   // 0x821B8948
void draw_classic_bombs(const ClassicGuess& k, EnemyContext& c, DrawList& d, int32_t dim);      // 0x821B8C20

}  // namespace game
