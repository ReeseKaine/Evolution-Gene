// Scene 0x2C, the level border: the stage list (kind 0; 1-5 the extra levels' lists, 6 the challenge)
// drawn growing up the screen before its scene, or shrinking away after it (0x82190958 in, 0x82190B08
// out, 0x82190D00 the scene's setup, 0x82191190 update, 0x82190038 draw, 0x821907B0 the end). Globals
// 0x8256C9C8..0x8256CFC0 as a big-endian image (the two pointers aside): +8 + 24 g the genes' {parent
// (-1 none), on, line, stem, delay, box}; +0x5C0 the scene after, kind, stages, out, -, the column's top,
// its end, the stage growing, the last, speed, box step, the goal, the genes' box step, the out's line.
#pragma once
#include "game/stage_list.h"
#include <cstdint>
#include <vector>

namespace game {

class LevelBorder {
public:
    static constexpr uint32_t kBase = 0x8256C9C8, kSize = 0x5F8;
    enum : uint32_t { kNext = 0x5C0, kKind = 0x5C4, kCount = 0x5C8, kOut = 0x5CC, kTop = 0x5D4, kEnd = 0x5D8, kGrow = 0x5DC,
                      kLast = 0x5E0, kSpeed = 0x5E4, kBoxStep = 0x5E8, kGoal = 0x5EC, kGeneStep = 0x5F0, kLine = 0x5F4 };
    static uint32_t rec(int32_t g, int32_t k) { return 8 + 24 * uint32_t(g) + 4 * uint32_t(k); }

    uint8_t m[kSize] = {};
    std::vector<int32_t> boxes;          // 0x8256C9C8 -> pairs {growing, size}
    int32_t finished = 0;                // (the scene changes asked for: to kNext)

    int32_t get(uint32_t o) const { return int32_t(uint32_t(m[o]) << 24 | uint32_t(m[o + 1]) << 16 | uint32_t(m[o + 2]) << 8 | m[o + 3]); }
    void set(uint32_t o, int32_t v) { for (int k = 0; k < 4; k++) m[o + uint32_t(k)] = uint8_t(uint32_t(v) >> (24 - 8 * k)); }

    void start_in(StageList& sl, GameObj& g, int32_t next, int32_t kind);    // 0x82190958
    void start_out(StageList& sl, GameObj& g, int32_t next, int32_t kind);   // 0x82190B08
    void setup(const GameObj& g);                                            // 0x82190D00
    void update(StageList& sl, uint32_t pressed);                            // 0x82191190
    void draw(DrawList& d, StageList& sl, const GameObj& g) const;           // 0x82190038

private:
    void genes(const GameObj& g, int32_t kind, int32_t out);                 // 0x82190418
    void grow_in(StageList& sl);                                             // 0x82190DE0
    void grow_out(StageList& sl);                                            // 0x82190FC8
    void step(StageList& sl);                                                // 0x82190838
    void finish(StageList& sl);                                              // 0x821907B0
};

}  // namespace game
