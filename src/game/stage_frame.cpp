// Stage::Update (0x82216708).
#include "stage_frame.h"
#include "../core/intmath.h"

namespace game {

using core::add;

namespace {
int32_t down(int32_t v) { return v > 0 ? add(v, -1) : 0; }

template <class Groups>
void count_down(Groups& gs) {   // the groups' +0xFC counters
    for (EnemyGroup& g : gs) {
        if (g.type == -1 || g.count <= 0) continue;
        for (int32_t i = 0; i < g.count && size_t(i) < g.f_fc.size(); i++)
            if (g.f_fc[size_t(i)] > 0) g.f_fc[size_t(i)]--;
    }
}
}  // namespace

void update_stage(Stage& s, EnemyContext& c, const StageFrameInputs& in, StageSystems* sys) {
    StageSystems ports;
    StageSystems& y = sys ? *sys : ports;
    PlayerGuess& p = *c.player;
    p.f_1f0 = down(p.f_1f0);
    if (p.f_1cc == 0 || p.f_1d0 == 0) s.clock = add(s.clock, 1);
    y.warning_tick(s, *in.loads, in.jumps.music_mode);
    y.emergency_tick(s, in.jumps.music_mode);
    if (c.explosions->clear_on == 0 && s.chain_time_2c > 0) {
        s.chain_time_2c = add(s.chain_time_2c, -1);
        if (s.chain_time_2c <= 0) s.chain_28 = 0;
    }
    p.near_miss_2d0 = down(p.near_miss_2d0);
    if (p.f_1f8 != 0) {
        count_down(*c.attached);
        count_down(*c.groups);
    }
    y.groups_expire(c);
    y.update_explosions(c);
    y.sparks_tick(c);
    y.update_player(c);
    y.items_update(c);
    y.move_main_groups(c);
    y.move_attached_groups(c);
    y.move_shots(c);
    if (s.tick_08 > s.title_end) y.fire_shots(c);
    y.dispatch_ships(c);
    y.collide_player(c);
    y.fire_attached_groups(c);
    y.run_pending(c);
    y.run_script(s, *in.host, in.jumps);
    y.frame_step(s);
    y.scroll_tiles(s, in.jumps.music_mode || in.jumps.timed_mode);
    if (c.g_stage_e140 != 9999 && in.ranking) in.ranking(s.score);
}

}  // namespace game
