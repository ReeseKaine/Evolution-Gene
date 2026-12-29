// Scene 7, the results after a stage (0x82188D90 setup, 0x82188808 the records, 0x82189D80 update,
// 0x82188ED8 draw).
#pragma once
#include "game/draw.h"
#include "game/game_obj.h"
#include "game/score.h"
#include "game/text.h"
#include <cstdint>
#include <functional>

namespace game {

struct ResultsInputs {
    int64_t score = 0, total = 0;   // the stage's +0x10, +0x18
    int32_t chain = 0, nagoya = 0;  // +0x30 (the best chain), +0x24
    int32_t lives = 0;              // the player's +0 (game +0x68 -> +0)
    int32_t player_210 = 0;         // the player's +0x210 (no records while set)
    int32_t rank = 0;               // the ranking object's +0x4C (0x82567A58): 0 none, -1 asking, -2 failed
    int32_t language = 1;           // 0x8215CD08
};

// 0x82188808: the stage's records into the save (the best score, chain and near misses, kept at +0x1D40..
// first as the old ones for the draw's NEW RECORD)
void results_records(GameObj& g, const ResultsInputs& in);

// 0x82189D80 for a game without the ranking (0x82567A58 idle) or the music mode's extras: counts the
// frames' sounds (0x85 at 30, 60, 90, 120), skips ahead on A, and on any button after 0xD3 adds the gene
// points (+0x9A8) and says what comes next: -1 stay; 8 an evolution, 9 a challenge's gene (evolve:
// 0x8217D560 by kind 8 / 9, -1 none; both with the sound 0x86); 5 retry (music), 10 the total result;
// 0x100 the next stage (0x82188E90).
struct ResultsSound { virtual ~ResultsSound() = default; virtual void sound(int32_t id) = 0; };
int32_t results_update(GameObj& g, uint32_t pressed, const ResultsInputs& in, ResultsSound& snd,
                       const std::function<int32_t(int32_t)>& evolve);

// 0x82188AB8: after a stage's results, by the stage number (+0x968): the next scene. 2 the next stage
// (normal or an extra level's; its number at +0x968), 10 the total result, 0xB the next challenge stage,
// 0x27 the challenge's last cleared, 0x29 the music mode's wipe to the game menu, 0xD any other number.
// What the menus do around it is in `out`.
struct ResultsNext {
    bool stop_sounds = false;   // 0x82219860
    int32_t sound = -1;         // 0x82219718
    bool wipe_to_menu = false;  // 0x82183D60(0x12, 0x82180648()): the music mode's
};
int32_t results_next(GameObj& g, ResultsNext& out);

// 0x82188ED8
void draw_results(DrawList& d, const TextSource& tx, const GameObj& g, const ResultsInputs& in);

}  // namespace game
