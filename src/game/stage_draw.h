// Stage::Draw 0x82218B10: everything drawn in a stage frame, in the original's order.
#pragma once
#include "game/stage.h"
#include "game/enemies.h"
#include "game/text.h"

namespace game {

// what Stage::Draw reads outside the stage and its objects
struct StageDrawInputs {
    bool title_late = false;   // 0x8221CBE0
    int32_t rank = 0;          // (*0x82567A58)->+0x4C
    int32_t language = 0;      // the text object's +0x1C
};

// c: the stage's objects (+0x38 groups, +0x3C attached, +0x40 player, +0x44 lock-ons, +0x48 explosions)
void draw_stage(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in);

// 0x82212240: the whole screen in grey a (0..255) at depth z, list 3
void screen_fade(DrawList& d, int32_t a, int32_t z, int32_t byte);

// what Stage::Render draws that is not ported yet
struct StageRenderHooks {
    virtual ~StageRenderHooks() = default;
    virtual void classic_draw_a(DrawList&, int32_t dim) { (void)dim; }   // 0x821B8948 (the classic opening's object)
    virtual void classic_draw_b(DrawList&, int32_t dim) { (void)dim; }   // 0x821B8C20
};

void draw_spin(const Stage& s, DrawList& d, int32_t limit, int32_t t);   // 0x82214140 the stage clear's turning lines
void draw_classic(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in, StageRenderHooks& h);   // 0x822184F0
void draw_stage_clear(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in, StageRenderHooks& h);   // 0x82218630
// 0x82218CC0 Stage::Render: the frame's picture for the stage's mode
void render_stage(const Stage& s, EnemyContext& c, DrawList& d, const TextSource& tx, const StageDrawInputs& in, StageRenderHooks* h = nullptr);

}  // namespace game
