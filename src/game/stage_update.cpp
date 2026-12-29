// The stage's per-frame parts of Stage::Update 0x82216708.
#include "game/stage.h"
#include "core/intmath.h"

namespace game {

using core::add;
using core::mul;

void Stage::scroll_tiles(bool next_maps) {
    for (int pass = 0; pass < 2; pass++) {
        TileLayer& L = layers[pass == 0 ? layer_order : 1 - layer_order];
        for (size_t u = 0; u < 3; u++) {
            if (L.width[u] == 0) continue;
            L.scroll_x[u] = add(wave_a[u], L.scroll_x[u]);
            L.scroll_y[u] = add(L.scroll_y[u], wave_b[u]);
            if (next_maps && L.scroll_y[u] > 0 && tileset == 7) {
                L.map[u] = u < maps.size() ? maps[u] : nullptr;
                std::pair<int32_t, int32_t> sz = u < map_sizes.size() ? map_sizes[u] : std::pair<int32_t, int32_t>{0, 0};
                L.width[u] = sz.first;
                L.f_18[u] = sz.second;
                L.scroll_y[u] = mul(add(8, -sz.second), 7680);
            }
            int32_t c = core::div(L.scroll_x[u] >> 8, -30);
            if (c < -1) c = -1;
            L.col0[u] = c;
            L.col1[u] = add(c, 16) > L.width[u] ? add(L.width[u], -1) : add(c, 15);
            int32_t r = core::div(L.scroll_y[u] >> 8, -30);
            if (r < 0) r = 0;
            if (r > L.f_18[u]) r = add(L.f_18[u], -1);
            L.row0[u] = r;
            L.row1[u] = add(r, 9) < L.f_18[u] ? add(r, 8) : add(L.f_18[u], -1);
        }
    }
}

}  // namespace game

namespace game {

void Stage::run_script(ScriptHost& h, const ScriptJumps& j) {
    int32_t rate = world->frame_rate();
    auto jump = [&] {
        h.bgm_loop_guess();
        clock = core::div(mul(mul(add(title_end, j.loop_time), world->frame_rate()), 30), 30);
        next_command = j.loop_command;
        h.keep_pending();
    };
    if (j.music_mode && clock > core::div(mul(rate, 13500), 30) &&
        clock < core::div(mul(mul(world->frame_rate(), j.loop_time), 30), 30) && (tick_08 & 7) == 0 && h.bgm_check_guess() == 0)
        jump();
    if (j.timed_mode && clock < core::div(mul(mul(world->frame_rate(), j.loop_time), 30), 30) && tick_08 >= mul(j.time_limit, 30))
        jump();
    while (next_command < script.count) {
        int32_t t = add(core::div(mul(clock, 30), mul(world->frame_rate(), 30)), -title_end);
        if (t <= 0) t = 0;
        const uint16_t* cmd = script.words.data() + script.starts[size_t(next_command)];
        if (int16_t(cmd[0]) > t) break;
        h.enemy_command(cmd);
        h.stage_command(cmd);
        next_command = add(next_command, 1);
    }
}

}  // namespace game

namespace game {

namespace {
constexpr int32_t kBossBgm[18] = {17, 17, 47, 17, 17, 20, 34, 35, 36, 37, 38, 39, 40, 41, 47, 43, 44, 45};   // 0x82035030
bool boss_bgm(int32_t n) {
    for (int32_t b : kBossBgm) if (b == n) return true;
    return false;
}
}  // namespace

void Stage::play_bgm(int32_t n, int32_t a, int32_t b, int32_t c, bool music_mode) {
    if (n < 0) return;
    if (n >= 100) {
        int32_t id = add(n, -100);
        world->sound_play(id < 0 ? 0 : id, a, b, c);
        return;
    }
    if (music_mode && (n < 20 || boss_bgm(n))) world->user_music_guess(!boss_bgm(n) && (n > 17 || n < 15));
    else {
        world->sound_reset_guess();
        world->bgm_select_guess(n);
        world->bgm_start_guess();
    }
    f_000 = n;
}

}  // namespace game

namespace game {

void Stage::reset_layers(int32_t ts) {
    layer_order = 0;
    for (int u = 0; u < 3; u++) wave_a[u] = 0, layers[0].width[u] = 0, layers[1].width[u] = 0;
    for (auto& L : layers)
        for (int u = 0; u < 3; u++) {
            L.scroll_x[u] = 0, L.scroll_y[u] = 0, L.col0[u] = 0, L.col1[u] = -1, L.row0[u] = 0, L.row1[u] = -1;
        }
    tileset = ts;
}

void Stage::clear_maps() {
    map_sizes.clear();
    maps.clear();
}

int32_t Stage::load_maps(int32_t id, const uint8_t* rec) {
    if (id == 0 || id > 175) { map_count = 0; return 0; }
    if (!rec) return 0;
    auto be = [](const uint8_t* p) { return int32_t(uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]); };
    int32_t n = be(rec + 4);
    map_count = n;
    clear_maps();
    const uint8_t* p = rec + 8;
    for (int32_t j = 0; j < n; j++) {
        int32_t w = be(p), h = be(p + 4);
        p += 8;
        map_sizes.push_back({w, h});
        map_store.emplace_back();
        if (w == 0 || h == 0) { maps.push_back(nullptr); continue; }
        std::vector<int8_t>& m = map_store.back();
        int64_t size = int64_t(w) * h;
        if (h > 0 && w > 0) {
            m.assign(p, p + size_t(size));
            p += size;
        }
        maps.push_back(m.data());
    }
    return 0;
}

void Stage::use_maps(int32_t group, int32_t mode) {
    if (map_count == 0 || core::div(map_count, 3) < group) return;
    TileLayer& L = layers[1 - layer_order];
    for (size_t u = 0; u < 3; u++) {
        size_t j = size_t(add(mul(group, 3), int32_t(u)));
        std::pair<int32_t, int32_t> sz = j < map_sizes.size() ? map_sizes[j] : std::pair<int32_t, int32_t>{0, 0};
        L.map[u] = j < maps.size() ? maps[j] : nullptr;
        L.width[u] = sz.first;
        L.f_18[u] = sz.second;
        int32_t sy;
        if (mode == 1) sy = mul(sz.second, -0x1E00), L.scroll_x[u] = 0;
        else {
            sy = mul(add(8, -sz.second), 0x1E00);
            L.scroll_x[u] = mode == 2 ? mul(sz.first, -0x1E00) : mode == 3 ? 0xF000 : 0;
        }
        L.scroll_y[u] = sy;
        L.scroll_x[u] = add(L.scroll_x[u], -0x1B00);
    }
    layer_order = 1 - layer_order;
}

}  // namespace game

namespace game {

void Stage::warning_tick(bool no_load, StageLoads& ld, bool music_mode) {
    if (f_920 < 0) return;
    f_920 = add(f_920, 1);
    int32_t rate = world->frame_rate();
    if (f_920 == core::div(mul(rate, 990), 30) && !no_load) {
        frame_mode = -1;
        frame_color_a = frame_color_b = frame_timer = 0;
        frame_4ac = frame_4b0 = 120;
        reset_layers(0);
        clear_maps();
        if (f_91c == 3) {
            load_maps(76, ld.map_record(76));
            reset_layers(8);
            use_maps(0, 0);
        }
        if (f_91c >= 0 && f_91c <= 5) ld.load_textures(6, 1, 0x82037D90u + 8 * uint32_t(f_91c));
    }
    if (core::div(mul(f_920, 30), mul(world->frame_rate(), 30)) >= 162) {
        f_920 = -1;
        world->sound_stop_guess();
        world->sound_reset_guess();
        f_000 = -1;
        play_bgm(kBossBgm[f_91c], 213, 120, 0, music_mode);
    }
}

void Stage::emergency_tick(bool music_mode) {
    if (f_924 < 0) return;
    f_924 = add(f_924, 1);
    if (!(f_924 > core::div(mul(world->frame_rate(), 1200), 30))) return;
    f_924 = -1;
    if (music_mode && !world->net_hold_guess()) play_bgm(17, 213, 120, 0, music_mode);
}

}  // namespace game
