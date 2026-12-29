#pragma once
#include <cstdint>

namespace game {

// the score and the chain: globals 0x8256D810-0x8256D833, which are the stage's +0x10..+0x33 (the
// game object is at 0x8256D7D8, its stage at +0x28 = 0x8256D800); the Stage's fields of those names
// are references into one of these
struct ScoreGuess {
    int64_t score = 0;                 // 0x8256D810 = stage +0x10: this stage's (at most 9999999999)
    int64_t score2 = 0;                // 0x8256D818 = stage +0x18: the game's total (the HUD's)
    int32_t near_misses = 0;           // 0x8256D824 shielded shots brushed past (at most 99999999; 3000 points each)
    int32_t chain = 0;                 // 0x8256D828 (at most 9999)
    int32_t chain_timer = 0;           // 0x8256D82C frames left to keep the chain going
    int32_t best_chain = 0;            // 0x8256D830
};

}  // namespace game
