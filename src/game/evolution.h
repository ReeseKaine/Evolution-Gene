// The evolution: the gene a gene level gives (0x8217CA30, after the results; kind 9 the challenge
// clears' genes 0x36-0x3C), where it goes on its tree (0x8217C788, 0x8217C598), the "EVOLUTION" banner
// (scenes 8 and 9, 0x822191C0; after 0x68 frames the page) and the gene's page (scene 0x2A: 0x8217E5A0
// setup, 0x8217DB50 update, 0x8217DE60 draw, 0x8217DA50 the end): the list scrolled to the new gene, a
// line growing out to it, its box, its text.
#pragma once
#include "game/draw.h"
#include "game/game_obj.h"
#include "game/stage_list.h"
#include <cstdint>
#include <functional>

namespace game {

// 0x825690A8..0x82569BD4: each tree's widest left / right per stage (challenge 99 + 99, the extra levels
// 5 x 45 + 5 x 45, normal 31 + 31), as words
struct GeneSides {
    static constexpr uint32_t kBase = 0x825690A8, kSize = 0xB2C;
    static constexpr uint32_t kCL = 0, kCR = 0x190, kXL = 0x320, kXR = 0x6A8, kL = 0xA30, kR = 0xAB0;
    int32_t w[kSize / 4] = {};
    int32_t& at(uint32_t off, int32_t i) { return w[(off >> 2) + uint32_t(i)]; }
    int32_t at(uint32_t off, int32_t i) const { return w[(off >> 2) + uint32_t(i)]; }
};

using Rand = std::function<int32_t()>;   // 0x82470910 (30 bits)

void gene_sides(const GameObj& g, GeneSides& s);                                        // 0x8217C598
void gene_place(GameObj& g, const GeneSides& s, int32_t set, int32_t gene, int32_t parent, const Rand& rand);   // 0x8217C788
// 0x8217CA30: the gene (or -1); the gene's flag on, its place, the level up. apply: 0x822190E8 (the
// player's gene switches from +0x1B44..+0x1B4A)
int32_t evolve_check(GameObj& g, const GeneSides& s, int32_t kind, const Rand& rand, const std::function<void()>& apply);
inline bool gene_challenge_end(int32_t gene) { return gene == 0x3A || gene == 0x3B || gene == 0x3C; }   // 0x8217C520

// 0x822191C0: the banner (frames = the game object's +4)
void draw_banner(DrawList& d, const TextSource& tx, int32_t frames);

// the page's globals (0x82569BD4.. and 0x82543718)
class GenePage {
public:
    GenePage(GameObj& g, StageList& sl) : g_(g), sl_(sl) {}
    int32_t ship = 0, set = 0, count = 0, parent = 0, item = 0, x = 0, y = 0, grow = 0, lift = 0, mode = 1;
    bool markers = false;                // (the bench: the list and the panel as stand-in commands)
    bool unported = false;               // (a gene of no list: none in the game)

    void setup(int32_t scene);           // 0x8217E5A0 (scene: the game object's +0, 8 or 9)
    // 0x8217DB50: true when the page ends (0x8217DA50: then end() gives the scene)
    // (phase 2 rebuilds the sides)
    bool update(uint32_t pressed, bool saved, GeneSides& sides);
    // 0x8217DA50: 8 / 9 (another evolution: its sound 0x86 first), 10 / 5, or 0x100 the next stage
    int32_t end(const GeneSides& s, const Rand& rand, const std::function<void()>& apply, const std::function<void(int32_t)>& sound);
    void draw(DrawList& d, int32_t frames);   // 0x8217DE60
private:
    GameObj& g_;
    StageList& sl_;
    void setup_tree();                   // 0x8217D740
    void setup_ship();                   // 0x8217D5B8
};

}  // namespace game
