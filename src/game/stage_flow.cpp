// Stage::Frame 0x82218280 and the stage's modes around Update.
#include "game/stage_flow.h"
#include <cstring>
#include "core/intmath.h"

namespace game {

using core::add;
using core::mul;

namespace {
// 0x8203A2C8: four rules words per stage (0x82245988), then from word 699 (0x8203ADB4) stages 0-75's
// tilesets, a word, then (0x8203AEE8) the stages' BGM: one array, as the original reads on from each
// table into the next
constexpr int32_t kTileset0 = 699, kBgm0 = 699 + 77;
const int32_t kStageWords[952] = {
    0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 2, 0, 0, 1, 3, 0, 0, 1, 4, 0,
    0, 1, 5, 0, 0, 1, 6, 0, 0, 2, 1, 0, 0, 2, 2, 0, 0, 2, 3, 0,
    0, 2, 4, 0, 0, 2, 5, 0, 0, 2, 6, 0, 0, 3, 1, 0, 0, 3, 2, 0,
    0, 3, 3, 0, 0, 3, 4, 0, 0, 3, 5, 0, 0, 3, 6, 0, 0, 4, 1, 1,
    0, 4, 2, 1, 0, 4, 3, 1, 0, 4, 4, 1, 0, 4, 5, 1, 0, 4, 6, 1,
    0, 5, 1, 1, 0, 5, 2, 1, 0, 5, 3, 1, 0, 5, 4, 1, 0, 5, 5, 1,
    0, 5, 6, 1, 1, 1, 1, 0, 1, 1, 2, 1, 1, 1, 3, 1, 1, 1, 4, 0,
    1, 1, 5, 0, 1, 1, 6, 1, 1, 1, 9, 1, 1, 1, 9, 1, 1, 1, 9, 1,
    1, 2, 1, 1, 1, 2, 2, 0, 1, 2, 3, 0, 1, 2, 4, 0, 1, 2, 5, 1,
    1, 2, 6, 1, 1, 2, 9, 1, 1, 2, 9, 1, 1, 2, 9, 1, 1, 3, 1, 1,
    1, 3, 2, 1, 1, 3, 3, 0, 1, 3, 4, 1, 1, 3, 5, 0, 1, 3, 6, 0,
    1, 3, 9, 0, 1, 3, 9, 0, 1, 3, 9, 0, 1, 4, 1, 1, 1, 4, 2, 0,
    1, 4, 3, 1, 1, 4, 4, 1, 1, 4, 5, 0, 1, 4, 6, 1, 1, 4, 9, 0,
    1, 4, 9, 0, 1, 4, 9, 0, 1, 5, 1, 1, 1, 5, 2, 0, 1, 5, 3, 0,
    1, 5, 4, 1, 1, 5, 5, 1, 1, 5, 6, 1, 1, 5, 9, 0, 1, 5, 9, 0,
    1, 5, 9, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0,
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0,
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0,
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0,
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0,
    1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    6, 7, 6, 7, 6, 8, 6, 7, 6, 7, 6, 8, 6, 7, 6, 7, 6, 8, 6, 7,
    6, 7, 6, 8, 6, 7, 6, 7, 6, 8, 6, 7, 6, 7, 6, 8, 6, 7, 6, 6,
    7, 7, 7, 6, 8, 6, 7, 6, 6, 7, 6, 7, 6, 8, 6, 7, 6, 6, 7, 6,
    7, 7, 8, 6, 7, 6, 6, 7, 6, 7, 6, 8, 6, 7, 6, -2113693700, -1, 0, 3, 6,
    9, 12, 127, 1, 4, 7, 10, 13, 127, 2, 5, -1, 11, 14, 47, 24, 26, 28, 30, 32,
    49, 25, 27, -1, 31, 33, 50, 43, 35, 36, 41, 25, 47, 127, 127, 127, 21, 1, 34, 40,
    46, 20, 127, 127, 127, 37, 44, 27, 46, 42, 17, 127, 127, 127, 18, 22, 33, 43, 31, 127,
    127, 127, 127, 39, 19, 38, 33, 50, 127, 127, 127, 127, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
int32_t text_len(const TextSource& tx, const char* name, int32_t i) {   // 0x8215CD18
    const char* t = tx.get(name, i);
    return t ? int32_t(std::strlen(t)) : 0;
}
}  // namespace

constexpr int32_t kWords = int32_t(sizeof kStageWords / sizeof kStageWords[0]);
int32_t stage_tileset(int32_t n) { return n >= 0 && kTileset0 + n < kWords ? kStageWords[kTileset0 + n] : 0; }
int32_t stage_bgm(int32_t n) { return n >= 0 && kBgm0 + n < kWords ? kStageWords[kBgm0 + n] : -1; }
int32_t stage_rules(int32_t n, int32_t k) { int32_t i = n * 4 + k; return n >= 0 && i < kWords ? kStageWords[i] : 0; }

void Stage::bgm_stop(bool music_mode) {
    world->sound_stop_guess();
    if (music_mode && world->user_music_on_guess()) world->user_music_stop_guess();
    else world->sound_reset_guess();
    f_000 = -1;
}

void ship_start(EnemyContext& c, int32_t ship, int32_t keep, bool late) {
    PlayerGuess& p = *c.player;
    int32_t rate = c.world->frame_rate();
    if (keep != 1) {
        p.mode_04 = ship;
        p.f_28 = 0;
        p.lives_00 = add(p.stock_228, -1);
    }
    if (p.rules_21c == 0) {   // from the left
        p.speed_x_20 = 0; p.speed_y_24 = 0; p.wait_2c = 0; p.f_30 = 0;
        p.pos_x_guess = -0x8F00; p.pos_y_guess = 0xD400;
        p.timer_34 = core::div(mul(rate, 0x708), 30);
    } else if (p.rules_21c == 7) {   // classic: in place
        p.speed_x_20 = 0; p.speed_y_24 = 0; p.wait_2c = 0;
        p.pos_x_guess = 0x7800; p.pos_y_guess = 0xD400;
        p.f_30 = 1; p.timer_34 = 0;
    } else {
        p.speed_y_24 = 0; p.wait_2c = 0; p.f_30 = 0;
        p.pos_y_guess = 0x4D00; p.pos_x_guess = 0x11800; p.speed_x_20 = -0x2800;
        p.timer_34 = core::div(mul(rate, 600), 30);
        if (late) {
            p.f_30 = 3; p.speed_x_20 = 0;
            p.pos_x_guess = 0xD500; p.pos_y_guess = 0xD800;
            p.timer_34 = core::div(mul(rate, 6000), 30);
        }
    }
    for (int32_t& v : p.timers_68) v = 0;
    p.death_120 = -1;
    for (size_t k = 0; k < 6; k++) p.items_raw[k] = 0;
    p.near_miss_2d0 = 0;
    p.angle_1b8 = 0x40;
    p.hold_1bc = 0;
    p.x_guess = p.pos_x_guess; p.y_guess = p.pos_y_guess;
    p.prev_x_10 = p.pos_x_guess; p.prev_y_14 = p.pos_y_guess;
    p.f_1c0 = 0; p.chain_1c4 = 0; p.f_1c8 = 0; p.f_1cc = 0; p.f_1d0 = 0; p.f_1d4 = 0; p.f_1d8 = 0;
    p.bomb_1e8 = 0; p.bomb_1ec = 0; p.f_1f0 = 0; p.f_22c = 0;
    p.f_4c8[17] = 0;   // +0x50C
}

void stage_init(Stage& s, EnemyContext& c, int32_t number, int32_t keep, StageFlowGlobals& g, StageFlowSystems& sys) {
    s.mode_04 = 0;
    s.frames_938 = 0;
    s.f_93c = 0;
    s.tick_08 = core::div(0, mul(s.world->frame_rate(), 30));
    g.d7dc = add(g.d7dc & 1, g.d7dc);
    sys.rumble_stop_guess();   // 0x822130C8
    s.rumble_state_15c = 2;
    s.rumble_wait_158 = 0;
    s.f_010 = 0;
    s.next_game_34 = 0;
    s.stage_number = number;
    if (keep != 1) s.score = 0;
    PlayerGuess& p = *c.player;
    p.stock_228 = s.stock_020;
    if (number == 9999) {
        p.f_214 = 1; p.f_218 = 1; p.rules_21c = 1;
    } else {
        p.f_214 = stage_rules(number, 0); p.f_218 = stage_rules(number, 1); p.rules_21c = stage_rules(number, 2);
    }
    if (keep != 2) {
        s.saved_clock = 0;
        s.saved_command = 0;
    }
    sys.player_ship(c, p.rules_21c != 0 ? s.ship_46c : 9, keep);
}

void stage_set_mode(Stage& s, EnemyContext& c, int32_t mode, StageFlowGlobals& g) {
    PlayerGuess& p = *c.player;
    if (mode == 4) {   // the ship's place in the stage clear's picture
        p.pos_x_guess = int32_t(uint32_t(int32_t(float(add(p.pos_x_guess >> 8, 0x5D)) * 3.0f * 0.33333334f)) << 8);
        p.pos_y_guess = int32_t(uint32_t(int32_t(float(p.pos_y_guess >> 8) * 3.0f * 0.33333334f)) << 8);
    } else if (mode == 6) {
        stage_spin_start(s, *c.world);
    }
    s.mode_04 = mode;
    s.frames_938 = 0;
    s.tick_08 = core::div(0, mul(s.world->frame_rate(), 30));
    g.d7dc = add(g.d7dc & 1, g.d7dc);
}

void stage_rumble(Stage& s, StageFlowSystems& sys, int32_t frames) {
    if (s.rumble_on_154 == 0) return;
    if (s.rumble_state_15c != 0) {
        sys.rumble_start_guess();
        s.rumble_state_15c = 0;
    }
    s.rumble_wait_158 = frames;
}

void stage_rumble_tick(Stage& s, StageFlowSystems& sys) {
    if (s.rumble_wait_158 > 0) {
        s.rumble_wait_158 = add(s.rumble_wait_158, -1);
        if (s.rumble_wait_158 == 0) {   // 0x822130C8
            sys.rumble_stop_guess();
            s.rumble_state_15c = 2;
            s.rumble_wait_158 = 0;
        }
    }
    if (s.rumble_state_15c == 1 && s.rumble_wait_158 > 0) stage_rumble(s, sys, s.rumble_wait_158);
}

void stage_end_check(Stage& s, EnemyContext& c, bool net, StageFlowGlobals& g, StageFlowSystems& sys) {
    if (g.trial && s.stage_number == 25 && g.trial_end_25) { stage_set_mode(s, c, 5, g); return; }
    PlayerGuess& p = *c.player;
    if (p.f_1d8 > 0) {   // the game-over wait
        p.f_1d8 = add(p.f_1d8, -1);
        if (p.f_1d8 == 0) stage_set_mode(s, c, 7, g);
        return;
    }
    if (s.next_command < 1 || s.next_command < s.script.count) return;
    if (p.f_1c0 < 1) {   // the script is done: once every group has gone, 45 s more
        if (!net) {
            for (const EnemyGroup& e : *c.groups)
                if (e.type >= 0) return;
        } else if (!sys.net_end_guess()) {
            return;
        }
        p.f_1c0 = core::div(mul(s.world->frame_rate(), 0x546), 30);
        return;
    }
    p.f_1c0 = add(p.f_1c0, -1);
    if (p.f_1c0 > 0) return;
    stage_set_mode(s, c, p.f_1c8 != 0 ? 6 : 5, g);
}

void stage_intro(Stage& s, EnemyContext& c, StageFlowSystems& sys) {
    PlayerGuess& p = *c.player;
    p.f_1f0 = p.f_1f0 < 1 ? 0 : p.f_1f0 - 1;
    if (s.title_end >= s.tick_08) return;
    sys.update_player(c);
    sys.move_shots(c);
    if (sys.classic_on()) sys.fire_shots(c);
    sys.classic_b4ab8(c);
    sys.classic_b55f8(c);
    sys.classic_b5b30(c);
    sys.classic_b8758(c);
    sys.classic_b5970(c);
}

void stage_spin_start(Stage& s, EnemyWorld& w) {
    uint32_t a = uint32_t(w.rand());
    auto scaled = [&](int32_t v) { return core::div(mul(mul(v, w.frame_rate()), 30), 30); };
    for (int32_t k = 0; k < 3; k++) {
        std::array<int32_t, 9>& b = s.spin[size_t(k)];
        int32_t odd = k % 2, up = 1 - 2 * odd, down = 2 * odd - 1;
        b[0] = scaled(int32_t(a % 360));
        b[1] = scaled(mul(int32_t(uint32_t(w.rand()) % 90 + 60), up));
        b[2] = scaled(mul(int32_t(uint32_t(w.rand()) % 120 + 60), down));
        b[3] = scaled(mul(int32_t(uint32_t(w.rand()) % 180 + 60), up));
        b[4] = scaled(int32_t(uint32_t(w.rand()) % 20 + 10));
        b[5] = scaled(int32_t(uint32_t(w.rand()) % 20 + 10));
        b[6] = scaled(int32_t(uint32_t(w.rand()) % 10 + 20));
        b[7] = 0;
        b[8] = 0;
    }
}

void stage_spin_step(Stage& s) {
    for (std::array<int32_t, 9>& b : s.spin) {
        b[8] = add(b[8], 1);
        if (add(add(b[5], b[6]), b[4]) <= add(b[8], -b[7])) {
            b[7] = b[8];
            b[0] = add(add(add(b[0], b[3]), b[2]), b[1]);
        }
    }
}

void stage_restart(Stage& s, EnemyContext& c, const TextSource& tx, StageFlowSystems& sys) {
    int32_t a = text_len(tx, "STR_STAGE_TITLE1", 0), b = text_len(tx, "STR_STAGE_TITLE0", 0);
    s.frame_color_a = 0;
    s.frame_color_b = 0;
    s.frame_timer = 0;
    s.title_end = add(mul(add(a, b), 4), 0x6F);
    s.frame_mode = -1;
    s.frame_4ac = 120;
    s.frame_4b0 = 120;
    sys.weapons_reset(c);
    sys.explosions_reset(c);
    for (EnemyGroup& g : *c.attached) sys.free_group(c, g);
    for (EnemyGroup& g : *c.groups) sys.free_group(c, g);
    sys.classic_reset(c);
}

void stage_setup(Stage& s, EnemyContext& c, const TextSource& tx, StageFlowSystems& sys) {
    for (EnemyGroup& g : *c.attached) sys.free_group(c, g);
    for (EnemyGroup& g : *c.groups) sys.free_group(c, g);
    PlayerGuess& p = *c.player;
    for (size_t k = 0; k < 4; k++) p.f_4c8[4 + 4 * k] = 0;   // the bunkers' +0x4D8 words
    for (size_t k = 0; k < 10; k++) {   // 0x821A7E48: no delayed entries
        p.pending[k] = nullptr;
        p.pending_life[k] = 0;
        p.pending_period[k] = 0;
        p.pending_wait[k] = 0;
    }
    for (size_t k = 100; k < 125; k++) p.sparks_raw[k] = 0;   // 0x821DD9C8: the ricochet sparks' timers
    p.f_4c8[0] = 0;
    sys.weapons_reset(c);
    sys.explosions_reset(c);
    if (s.f_918 == 3 || s.f_918 == 4) sys.attached_36(c);
    s.f_920 = -1;
    s.f_924 = -1;
    sys.end_sparks(*c.world, s.end_sparks);
    sys.end_sparks(*c.world, c.explosions->end_sparks);
    int32_t n = s.stage_number;
    if (n >= 1 && n <= 30) {
        int32_t t = mul(add(text_len(tx, "STR_STAGE_TITLE1", n), text_len(tx, "STR_STAGE_TITLE0", n)), 4);
        s.title_end = add(t, 0x6F);
        if (sys.score_attack_guess()) s.title_end = add(t, 0x123);
    } else if (n >= 31 && n <= 75) {
        s.title_end = add(mul(add(text_len(tx, "STR_MISSION_TITLE1", n - 31), text_len(tx, "STR_MISSION_TITLE0", n - 31)), 4), 0x6F);
    } else if (n == 9999) {
        s.title_end = add(mul(text_len(tx, "STR_MUSIC_STAGE", 0), 4), 0x6F);
    } else if (n >= 76 && n <= 175) {
        s.title_end = add(mul(text_len(tx, "STR_CHALLENGE_STAGE", 0), 4), 0x6F);
    }
    if (s.saved_clock == 0) {
        s.clock = 0;
        s.next_command = 0;
    } else {
        s.next_command = s.saved_command;
        s.clock = add(s.saved_clock, -core::div(mul(mul(s.title_end, s.world->frame_rate()), 30), 30));
    }
}

namespace {
void save_maps_to(const Stage& s, MapResume& r) {   // 0x82244178
    r.kept = true;
    r.tileset = s.tileset;
    for (int n = 0; n < 2; n++) r.layers[n] = s.layers[n];
    for (int k = 0; k < 3; k++) r.wave_a[k] = s.wave_a[k], r.wave_b[k] = s.wave_b[k];
    r.layer_order = s.layer_order;
    r.map_count = s.map_count;
    r.map_sizes = s.map_sizes;
    r.maps.clear();
    for (size_t j = 0; j < s.maps.size(); j++) {
        std::pair<int32_t, int32_t> z = j < s.map_sizes.size() ? s.map_sizes[j] : std::pair<int32_t, int32_t>{0, 0};
        const int8_t* m = s.maps[j];
        if (m && z.first > 0 && z.second > 0) r.maps.emplace_back(m, m + size_t(z.first) * size_t(z.second));
        else r.maps.emplace_back();
    }
}
// 0x82244258 (by what it means: the layers are pointed at the stage's own copies of the maps)
void restore_maps_from(Stage& s, const MapResume& r) {
    if (!r.kept) return;
    std::vector<const int8_t*> old = s.maps;
    s.tileset = r.tileset;
    s.map_count = r.map_count;
    s.map_sizes = r.map_sizes;
    s.maps.clear();
    for (const std::vector<int8_t>& m : r.maps) {
        s.map_store.emplace_back(m);
        s.maps.push_back(m.empty() ? nullptr : s.map_store.back().data());
    }
    for (int n = 0; n < 2; n++) {
        TileLayer L = r.layers[n];
        for (int u = 0; u < 3; u++) {
            const int8_t* p = L.map[u];
            L.map[u] = nullptr;
            for (size_t j = 0; p && j < old.size() && j < s.maps.size(); j++)
                if (old[j] == p) L.map[u] = s.maps[j];
            if (!L.map[u]) L.width[u] = 0;
        }
        s.layers[n] = L;
    }
    for (int k = 0; k < 3; k++) s.wave_a[k] = r.wave_a[k], s.wave_b[k] = r.wave_b[k];
    s.layer_order = r.layer_order;
}
}  // namespace

void StageFlowSystems::save_maps(Stage& s, MapResume* r) { if (r) save_maps_to(s, *r); }
void StageFlowSystems::restore_maps(Stage& s, MapResume* r) { if (r) restore_maps_from(s, *r); }

void stage_start(Stage& s, EnemyContext& c, const StageFlowInputs& in, StageFlowSystems& sys) {
    s.f_010 = 0;
    s.nagoya_24 = 0;
    s.chain_28 = 0;
    s.f_030 = 0;
    s.chain_time_2c = 0;
    s.frame_mode = -1;
    s.frame_color_a = 0;
    s.frame_color_b = 0;
    s.frame_timer = 0;
    s.frame_4ac = 120;
    s.frame_4b0 = 120;
    const ScriptJumps& j = in.frame.jumps;
    if (j.music_mode || j.timed_mode) {
        s.reset_layers(7);
        if (s.saved_clock == 0) {
            sys.save_maps(s, in.resume);
        } else {
            s.clear_maps();
            s.map_count = 0;
            sys.restore_maps(s, in.resume);
        }
    } else {
        s.reset_layers(stage_tileset(s.stage_number));
    }
    s.use_maps(0, 0);
    for (int k = 0; k < 3; k++) s.wave_a[k] = 0, s.wave_b[k] = 0;
    stage_setup(s, c, *in.text, sys);
    if (s.saved_clock == 0) return;
    for (int32_t k = 0; k < s.script.count; k++) {   // the commands at time 0 and before, at once
        const uint16_t* cmd = &s.script.words[size_t(s.script.starts[size_t(k)])];
        if (int16_t(cmd[0]) > 0) return;
        in.frame.host->enemy_command(cmd);
        in.frame.host->stage_command(cmd);
    }
}

void stage_start_bgm(Stage& s, bool music_mode, int32_t challenge_bgm) {
    int32_t n = s.stage_number, id = 0;
    if (n != 9999) {
        id = n < 76 || n > 174 ? stage_bgm(n) : challenge_bgm;
        if (id == -1) return;
    }
    s.play_bgm(id, 0xD5, 0x78, 0, music_mode);
}

void stage_frame(Stage& s, EnemyContext& c, const StageFlowInputs& in, StageFlowSystems* sysp) {
    StageFlowSystems ports;
    StageFlowSystems& sys = sysp ? *sysp : ports;
    StageFlowGlobals& g = *in.globals;
    bool music = in.frame.jumps.music_mode;
    PlayerGuess& p = *c.player;
    s.frames_938 = add(s.frames_938, 1);
    s.tick_08 = core::div(mul(s.frames_938, 30), mul(s.world->frame_rate(), 30));
    stage_rumble_tick(s, sys);
    int32_t rate30 = mul(s.world->frame_rate(), 30);
    switch (uint32_t(s.mode_04)) {
    case 0:
        if (s.stage_number == 0) {   // the classic opening
            stage_restart(s, c, *in.text, sys);
            stage_set_mode(s, c, 2, g);
        } else {
            stage_start(s, c, in, sys);
            stage_start_bgm(s, music, g.challenge_bgm);
            stage_set_mode(s, c, 1, g);
        }
        break;
    case 1:
        sys.update(s, c, in.frame);
        stage_end_check(s, c, false, g, sys);
        break;
    case 2:
        stage_intro(s, c, sys);
        if (s.tick_08 < 0x1C3) return;
        s.bgm_stop(music);
        stage_rumble(s, sys, 3);
        sys.end_sparks(*c.world, s.end_sparks);
        stage_spin_start(s, *c.world);
        p.speed_x_20 = 0;
        p.speed_y_24 = 0;
        p.f_30 = 1;
        g.f531 = 1;
        stage_set_mode(s, c, 4, g);
        break;
    case 3: {   // 0x82213558
        stage_intro(s, c, sys);
        int32_t v = p.f_1e4;
        if (v == 1 || (v == 0 && p.death_120 < 2) || (v == 2 && p.death_120 < 30)) s.next_game_34 = 5;
        break;
    }
    case 4:   // the stage clear
        if (s.tick_08 < 0x78) {
            for (size_t k = 0; k < 16; k++) s.end_sparks[10 * k + 1] = add(s.end_sparks[10 * k + 1], 1);
        } else {
            stage_spin_step(s);
        }
        if (s.tick_08 == 0x5A) s.world->sound_play(0x20, 0xD5, 0x78, 0);
        if (s.tick_08 == 0x1FE) {
            s.bgm_stop(music);
            s.world->sound_play(0x1E, 0xD5, 0x78, 0);
        }
        if (s.tick_08 > 0x2B1) {
            g.e188 = 1;
            g.e18c = 1;
            g.e2b4 = 1;
            s.next_game_34 = 4;
        }
        if (s.tick_08 < 0x1FF) return;
        stage_rumble(s, sys, 3);
        break;
    case 5:   // 0x82213498
        if (rate30 < s.frames_938) {
            s.bgm_stop(music);
            s.next_game_34 = 2;
            if (s.stage_number == 30) {
                s.bgm_stop(music);
                s.next_game_34 = 5;
            }
        }
        break;
    case 6:   // 0x822161B8
        stage_spin_step(s);
        if (s.tick_08 > 0xB4) {
            if (s.stage_number == 30) {
                s.bgm_stop(music);
                p.rules_21c = 7;
                sys.player_ship(c, 9, 0);
                stage_restart(s, c, *in.text, sys);
                p.f_1e4 = -1;
                stage_set_mode(s, c, 3, g);
                sys.menu_5_guess();
            } else {
                s.next_game_34 = 1;
            }
        }
        break;
    case 7:   // 0x82213508
        if (rate30 < s.frames_938) {
            s.bgm_stop(music);
            s.next_game_34 = 3;
        }
        break;
    default:
        break;
    }
}

}  // namespace game
