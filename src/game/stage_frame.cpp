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
// scroll_to_player / scroll_from_player (stage_frame.h): the player's +0x1B4 points at the stage's +0x4C
// (the tileset, then the two layers of 27 words, the scroll speeds and the layer order): the enemies'
// "drift" +0xDC / +0xE8 are wave_a[0] / wave_b[0], +0xEC / +0xF0 wave_b[1] / [2], +0xF4 layer_order,
// and the words from +0 the layers (boss 0x49 and the bunker hits read their widths, heights, rows).
// The port keeps a copy in the player; the app's systems copy it in before the movers, out after.
int32_t layer_word(const TileLayer& L, int32_t w) {
    if (w < 3) return L.map[w] ? 1 : 0;   // (guest pointers: only "set" matters)
    const int32_t* f[8] = {L.width, L.f_18, L.scroll_x, L.scroll_y, L.col0, L.col1, L.row0, L.row1};
    return f[(w - 3) / 3][(w - 3) % 3];
}
}  // namespace

void scroll_to_player(const Stage& s, PlayerGuess& p) {
    p.drift_x_guess = s.wave_a[0];
    p.drift_y_guess = s.wave_b[0];
    p.fx_ec = s.wave_b[1];
    p.fx_f0 = s.wave_b[2];
    p.fx_f4 = s.layer_order;
    for (int32_t i = 0; i < int32_t(p.fx_tab.size()); i++) {   // word i from +0x4C
        int32_t v;
        if (i == 0) v = s.tileset;
        else if (i <= 27) v = layer_word(s.layers[0], i - 1);
        else v = layer_word(s.layers[1], i - 28);
        p.fx_tab[size_t(i)] = v;
    }
    for (size_t u = 0; u < 2; u++) {   // each half's +0x04: sub-layer 0's tile bytes (the ship and its shots hit them)
        p.bunker_tiles[u] = reinterpret_cast<const uint8_t*>(s.layers[u].map[0]);
        if (!p.bunker_tiles[u]) p.fx_tab[27 * u + 4] = 0;   // (no bytes: off)
    }
}
void scroll_from_player(Stage& s, const PlayerGuess& p) {
    s.wave_a[0] = p.drift_x_guess;
    s.wave_b[0] = p.drift_y_guess;
    s.wave_b[1] = p.fx_ec;
    s.wave_b[2] = p.fx_f0;
}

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
