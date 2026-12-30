// Evolution Gene, the PC port of Space Invaders Infinity Gene: the window, the pad and one stage at a time, run by the ported
// game code. The game's data comes from the player's own Xbox 360 copy (its Media folder).
//   evolution-gene [--data DIR] [--stage N] [--ship N] [--window] [--4k]
#include "core/rand.h"
#include "core/intmath.h"
#include "data/bbx.h"
#include "data/files.h"
#include "data/messages.h"
#include "data/sys_text.h"
#include "game/menus.h"
#include "game/save_data.h"
#include "data/texture.h"
#include "game/enemies.h"
#include "game/stage.h"
#include "game/stage_draw.h"
#include "game/stage_flow.h"
#include "game/stage_frame.h"
#include "game/stage_script.h"
#include "game/visualizer.h"
#include "app/icon_png.h"
#include "app/setup.h"
#include "platform/audio.h"
#include "platform/input.h"
#include "platform/package.h"
#include "platform/render.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <map>
#include <memory>
#include <thread>
#include <string>
#include <vector>

namespace {

core::Rand g_rand(uint32_t(time(nullptr)));
platform::Audio* g_audio = nullptr;
platform::Input* g_input = nullptr;
game::Stage* g_stage = nullptr;   // (the enemies' sound calls go through the stage: 0x82214A40 on 0x8256D800)
std::string g_song;               // the music mode's song (its file)
std::string u8s(const std::filesystem::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }

// the music mode's songs: the sound files in the "music" folder by the game and in the player's Music folder
// (and their folders, two deep), by name. SI_MUSIC_DIR: that folder alone (testing).
std::vector<std::string> find_songs() {
    namespace fs = std::filesystem;
    static const char* const kExt[] = {".mp3", ".ogg", ".oga", ".opus", ".flac", ".wav", ".m4a", ".aac", ".wma", ".aiff", ".aif", ".mka", ".ape", ".wv"};
    std::vector<std::string> dirs;
    if (const char* d = getenv("SI_MUSIC_DIR")) dirs.push_back(d);
    else {
        if (const char* b = SDL_GetBasePath()) dirs.push_back(std::string(b) + "music");
        if (const char* m = SDL_GetUserFolder(SDL_FOLDER_MUSIC)) dirs.push_back(m);
    }
    std::vector<std::string> out;
    for (const std::string& d : dirs) {
        std::error_code ec;
        fs::recursive_directory_iterator it(fs::u8path(d), fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end && out.size() < 5000; it.increment(ec)) {
            if (it.depth() > 2) { it.disable_recursion_pending(); continue; }
            if (!it->is_regular_file(ec)) continue;
            std::string e = u8s(it->path().extension());
            std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            for (const char* k : kExt)
                if (e == k) { out.push_back(u8s(it->path())); break; }
        }
    }
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        return u8s(std::filesystem::u8path(a).filename()) < u8s(std::filesystem::u8path(b).filename());
    });
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// the texts the PC words its own way (no console in them)
const char* pc_text(const char* name) {
    if (!std::strcmp(name, "MUSIC_STAGE_COMMENT1"))
        return "In this mode, players can enjoy new stages evolved from their favorite music.\\n"
               "To play this mode, put music files (MP3, OGG, FLAC, WAV, M4A, WMA...) in your\\n"
               "Music folder, or in the \"music\" folder next to the game.\\n"
               "(* The song's title, artist and length shape its stage.)\\n"
               "(* Pick a song and hold on it for a moment to hear it.)";
    if (!std::strcmp(name, "GAME_MENU_TEXT4")) return "Play stages that evolve through music. (This mode uses your own music files.)";
    if (!std::strcmp(name, "HELP_TEXT14_XBOX") || !std::strcmp(name, "HELP_TEXT14_PS3"))
        return "In this mode, players can enjoy additional stages designed differently \\nfrom the ones in Normal Mode.\\n\\n"
               "This mode, however, is not available when you first start the game.\\n"
               "Bonus Mode is unlocked and its levels added as you progress through the game.";
    if (!std::strcmp(name, "HELP_TEXT18"))
        return "This mode allows players to enjoy stages that evolve through music.\\n"
               "To play this mode, put music files (MP3, OGG, FLAC, WAV, M4A, WMA...) \\n"
               "in your Music folder, or in the \"music\" folder next to the game.\\n"
               "(* The song's title, artist and length shape its stage.)\\n"
               "(* Pick a song and hold on it for a moment to hear it.)";
    if (!std::strcmp(name, "MUSIC_STAGE_COMMENT2")) return "Failed to read the music folder.\\nPlease check it.";
    if (!std::strcmp(name, "MUSIC_STAGE_COMMENT4")) return "This song could not be played.\\nPlease check the file.";
    if (!std::strcmp(name, "MUSIC_STAGE_COMMENT5"))
        return "There are no songs.\\nPlease put music files in your Music folder,\\nor in the \"music\" folder next to the game.";
    return nullptr;
}

void fail(const std::string& msg) {
    fprintf(stderr, "%s\n", msg.c_str());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Evolution Gene", msg.c_str(), nullptr);
    exit(1);
}

struct Archives {
    std::string dir;
    std::vector<uint8_t> resident, map_tex, message, script, maps, generator;
    std::vector<uint8_t> need(const char* base) {
        std::string err;
        std::vector<uint8_t> b = data::load_media(dir, base, &err);
        if (b.empty())
            fail("Could not read the game's data.\n\n" + err +
                 "\n\nPut the Media folder from your own Xbox 360 copy of the game next to the program, or start it with --data <folder>.");
        return b;
    }
    void load() {
        resident = need("texture_resident");
        map_tex = need("texture_map");
        message = need("message");
        script = need("script");
        maps = need("map");
        generator = need("generator");
    }
};

struct StageWorldImpl : game::StageWorld {
    game::Visualizer vis;
    int32_t frame_rate() override { return 2; }
    int32_t rand() override { return g_rand.bits30(); }
    game::Visualizer& visualizer() override { return vis; }
    void visualizer_pattern_guess(int32_t) override {}
    void sound_stop_guess() override { if (g_audio) g_audio->stop_effects(); }
    void sound_reset_guess() override { if (g_audio) g_audio->music_stop(); }
    void sound_play(int32_t id, int32_t x, int32_t y, int32_t) override { if (g_audio) g_audio->play_effect(id, x, y); }
    void bgm_select_guess(int32_t n) override { if (g_audio) g_audio->music_select(n); }
    void bgm_start_guess() override { if (g_audio) g_audio->music_start(); }
    // 0x821A6908: the player's song from its start (once for the stage, looping for the boss)
    void user_music_guess(bool once) override { if (g_audio && !g_song.empty()) g_audio->song_start(g_song, !once); }
    bool user_music_on_guess() override { return g_audio && g_audio->song_on(); }
    void user_music_stop_guess() override { if (g_audio) g_audio->song_stop(); }
    bool net_hold_guess() override { return false; }
};

struct EnemyWorldImpl : game::EnemyWorld {
    int32_t frame_rate() override { return 2; }
    int32_t rand() override { return g_rand.bits30(); }
    void se_play(int32_t id, int32_t a, int32_t b, int32_t c) override { if (g_stage) g_stage->play_bgm(id, a, b, c, false); }
    void se_stop_guess(int32_t id) override {   // 0x82212F08: an effect (>= 100) or the music stops
        if (id >= 100) { if (g_audio) g_audio->stop_effect(id - 100); }
        else if (id >= 0 && g_stage) g_stage->bgm_stop(false);
    }
    void bgm_stop_guess() override { if (g_stage) g_stage->bgm_stop(false); }
    void bgm_fade_guess(int32_t frames) override { (void)frames; if (g_input) g_input->rumble(true); }   // (0x82213008: the pad's rumble)
    void net_free_guess(int32_t, const game::EnemyGroup&) override {}
};

struct Host : game::ScriptHost {
    game::EnemyContext* c = nullptr;
    game::Stage* s = nullptr;
    void enemy_command(const uint16_t* cmd) override {
        game::run_enemy_command(*c, cmd);
        if (getenv("SI_CHECK"))
            for (auto& g : *c->groups)
                if (g.type != -1 && (size_t(g.count) > g.x.size() || g.x.empty())) {
                    fprintf(stderr, "group type %d count %d x %zu after command", g.type, g.count, g.x.size());
                    for (int k = 0; k < 6; k++) fprintf(stderr, " %04x", cmd[k]);
                    fprintf(stderr, "\n");
                }
    }
    void stage_command(const uint16_t* cmd) override { s->command(cmd); }
    int32_t bgm_check_guess() override { return g_audio && g_audio->song_playing() ? 1 : 0; }   // 0x821A6AA0
    void bgm_loop_guess() override {}
    void keep_pending() override {}
};

struct Textures {
    platform::Renderer* pr = nullptr;
    Archives* a = nullptr;
    std::map<int32_t, data::Texture> kept;
    bool bounds(int32_t slot, const int32_t* area, int32_t* out) const {
        auto it = kept.find(slot);
        if (it == kept.end()) return false;
        const data::Texture& t = it->second;
        int32_t x0 = std::max(area[0], 0), y0 = std::max(area[1], 0), x1 = std::min(area[2], int32_t(t.width)),
                y1 = std::min(area[3], int32_t(t.height));
        int32_t bx0 = x1, by0 = y1, bx1 = x0 - 1, by1 = y0 - 1;
        for (int32_t y = y0; y < y1; y++)
            for (int32_t x = x0; x < x1; x++)
                if ((t.rgba[size_t(y) * size_t(t.width) + size_t(x)] >> 24) > 8)
                    bx0 = std::min(bx0, x), by0 = std::min(by0, y), bx1 = std::max(bx1, x), by1 = std::max(by1, y);
        if (bx1 < bx0) return false;
        out[0] = bx0, out[1] = by0, out[2] = bx1 - bx0 + 1, out[3] = by1 - by0 + 1;
        return true;
    }
    int32_t put(int32_t slot, const std::vector<uint8_t>& arc, std::string name) {   // (the texture's width)
        size_t dot = name.rfind(".png");
        if (dot != std::string::npos) name.replace(dot, 4, ".tex");
        const uint8_t* p = data::bbx_data(arc.data(), name.c_str());
        if (!p) fail("The game's data has no " + name + ".");
        data::Texture t;
        std::string e;
        if (!data::decode_texture(p, data::bbx_size(arc.data(), name.c_str()), t, &e)) fail(name + ": " + e);
        pr->set_texture(slot, t);
        if (slot == 14 || slot == 15) kept[slot] = t;   // (the help pictures: their edges are looked up)
        if (const char* dd = getenv("SI_TEST_TEX_DUMP")) {   // (testing: the decoded texture, raw RGBA, into that folder)
            if (FILE* f = fopen((std::string(dd) + "/" + name + ".rgba").c_str(), "wb")) {
                fwrite(&t.width, 4, 1, f), fwrite(&t.height, 4, 1, f), fwrite(t.rgba.data(), 4, t.rgba.size(), f);
                fclose(f);
            }
        }
        if (getenv("SI_TEST_SCENES")) fprintf(stderr, "texture %s: %dx%d\n", name.c_str(), t.width, t.height);
        return t.width;
    }
};

struct Loads : game::StageLoads {
    Archives* a = nullptr;
    Textures* t = nullptr;
    const uint8_t* map_record(int32_t id) override {
        const char* n = game::map_name(id);
        return n ? data::bbx_data(a->maps.data(), n) : nullptr;
    }
    void load_textures(int32_t slot, int32_t n, uint32_t rec) override {
        // the (name, flag) records the game passes: 0x82037D28 the four fences, 0x82037D90 the six bosses
        static const char* const kFences[4] = {"fence1_512.png", "fence2_512.png", "fence6_512a.png", "fence3_512.png"};
        static const char* const kBosses[6] = {"boss1_512a.png", "boss2_512c.png", "boss3_512a.png", "boss4_512a.png", "boss5_512a.png", "boss6_512.png"};
        for (int32_t k = 0; k < n; k++) {
            uint32_t r = rec + 8 * uint32_t(k);
            if (r >= 0x82037D28u && r < 0x82037D48u) t->put(slot + k, a->map_tex, kFences[(r - 0x82037D28u) / 8]);
            else if (r >= 0x82037D90u && r < 0x82037DC0u) t->put(slot + k, a->resident, kBosses[(r - 0x82037D90u) / 8]);   // the boss sheets are in texture_resident
        }
    }
};

// the game's objects for one stage
struct Game {
    StageWorldImpl sw;
    EnemyWorldImpl ew;
    std::unique_ptr<game::EnemyGroups> groups = std::make_unique<game::EnemyGroups>();
    std::unique_ptr<game::AttachedGroups> att = std::make_unique<game::AttachedGroups>();
    std::unique_ptr<game::PlayerGuess> pl = std::make_unique<game::PlayerGuess>();
    std::unique_ptr<game::LockOnsGuess> lk = std::make_unique<game::LockOnsGuess>();
    std::unique_ptr<game::ExplosionsGuess> ex = std::make_unique<game::ExplosionsGuess>();
    std::unique_ptr<game::ScoreGuess> sc = std::make_unique<game::ScoreGuess>();
    std::unique_ptr<game::Stage> s = std::make_unique<game::Stage>(sc.get());   // (its +0x10..+0x33 are the score globals)
    std::unique_ptr<game::PopupsGuess> pop = std::make_unique<game::PopupsGuess>();
    game::PadGuess pad;
    game::InputGuess in;
    game::PlayerGlobalsGuess pg;
    int32_t margin = 0;
    game::EnemyContext c;
    game::StageFlowGlobals g;
    game::MapResume resume;
    game::ClassicGuess classic;   // the stage's +0x150 object: the 1978 invaders
    Host host;
    Game() {
        s->world = &sw;
        c.world = &ew; c.groups = groups.get(); c.attached = att.get(); c.player = pl.get(); c.locks = lk.get();
        c.explosions = ex.get(); c.score = sc.get(); c.popups = pop.get(); c.pad = &pad; c.input = &in; c.pglobals = &pg;
        c.edge_margin_guess = &margin;
        host.c = &c;
        host.s = s.get();
    }
};

}  // namespace

// ---- first-run setup: unpack the Media folder from the player's own Xbox 360 package ----
bool media_ok(const std::string& dir) { return !data::load_media(dir, "systemfont").empty(); }

int main(int argc, char** argv) {
    std::string dir;
    int stage = 1, ship = 0;
    bool windowed = false, uhd = false, direct = false;   // direct: --stage, straight into a stage (testing)
    long frames = -1;          // (testing: stop after n frames)
    std::string shot;          // (testing: the last frame to a .bmp)
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--data" && i + 1 < argc) dir = argv[++i];
        else if (a == "--stage" && i + 1 < argc) stage = atoi(argv[++i]), direct = true;
        else if (a == "--ship" && i + 1 < argc) ship = atoi(argv[++i]);
        else if (a == "--window") windowed = true;
        else if (a == "--4k") uhd = true;
        else if (a == "--frames" && i + 1 < argc) frames = atol(argv[++i]);
        else if (a == "--shot" && i + 1 < argc) shot = argv[++i];
    }
#ifdef __linux__
    if (frames >= 0) prctl(PR_SET_DUMPABLE, 0);   // (testing under WSL: no crash dumps on the Windows drive)
#endif
    if (stage < 0 || stage > 75) stage = 1;
    if (ship < 0 || ship > 9) ship = 0;
    std::string base_dir, pref_dir;
    if (dir.empty()) {   // the Media folder: next to the program, else in the save folder (made by the setup)
        const char* base = SDL_GetBasePath();
        base_dir = base ? base : "";
        if (char* pp = SDL_GetPrefPath("", "Evolution Gene")) pref_dir = pp, SDL_free(pp);
        dir = base_dir + "Media";
        if (!media_ok(dir) && !pref_dir.empty() && media_ok(pref_dir + "Media")) dir = pref_dir + "Media";
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) fail(std::string("SDL: ") + SDL_GetError());
    int ww = uhd ? 3840 : 1920, wh = uhd ? 2160 : 1080;
    SDL_Window* win = SDL_CreateWindow("Evolution Gene", windowed ? ww / 2 : ww, windowed ? wh / 2 : wh,
                                       (windowed ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_FULLSCREEN) | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!win) fail(std::string("SDL: ") + SDL_GetError());
    if (SDL_Surface* icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(kIconPng, sizeof kIconPng), true)) {   // (the title bar, Alt+Tab)
        SDL_SetWindowIcon(win, icon);
        SDL_DestroySurface(icon);
    }
    if (!windowed) SDL_SetWindowFullscreenMode(win, nullptr);   // borderless, at the desktop's size
    SDL_Renderer* r = SDL_CreateRenderer(win, nullptr);
    if (!r) fail(std::string("SDL: ") + SDL_GetError());
    SDL_SetRenderVSync(r, 1);
    SDL_HideCursor();

    if (!base_dir.empty() && !media_ok(dir)) {   // first run: no Media folder yet
        if (!windowed) SDL_SetWindowFullscreen(win, false), SDL_SetWindowSize(win, ww / 2, wh / 2);
        dir = app::setup_media(win, r, base_dir, pref_dir.empty() ? base_dir : pref_dir, media_ok);
        if (dir.empty()) {
            SDL_DestroyRenderer(r);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;
        }
        if (!windowed) SDL_SetWindowFullscreen(win, true);
    }

    {
    Archives arc;
    arc.dir = dir;
    arc.load();
    platform::Renderer pr(r);
    Textures tex;
    tex.pr = &pr;
    tex.a = &arc;
    // the slots as the game's start fills them (0x8222D668; 0-2 the text textures and fasttest: not drawn in a stage)
    tex.put(12, arc.resident, "common2_512.tex");
    tex.put(3, arc.resident, "common512.tex");
    tex.put(4, arc.resident, "enemy1_512a.tex");
    tex.put(5, arc.resident, "enemy2_512a.tex");
    Loads ld;
    ld.a = &arc;
    ld.t = &tex;
    ld.load_textures(6, 4, 0x82037D28u);
    data::MessageTable text;
    text.load_bbx(arc.message.data(), arc.message.size(), 1);
    {   // the PC's own lines
        static const char kPc[] = "STR_MAIN_MENU_PC <- [\"MAIN MENU\", \"START GAME\", \"HELP & OPTIONS\", \"EXIT GAME\"]\n";
        text.parse(kPc, sizeof kPc - 1);
    }
    data::SysText sys_text;
    {
        std::vector<uint8_t> tb = data::load_media(dir, "text");
        if (tb.empty() || !sys_text.load(tb.data(), tb.size(), 2)) fprintf(stderr, "no text.bin: the help lines are blank\n");
        sys_text.set("MAIN_MENU_TEXT6_PC", "Quit the game and return to the desktop.");
        // the system font's atlas (systemfont.bin: systemfont.crp, XOR 0xF1, then a texture)
        std::vector<uint8_t> fb = data::load_media(dir, "systemfont");
        const uint8_t* fp = fb.empty() ? nullptr : data::bbx_data(fb.data(), "systemfont.crp");
        if (fp) {
            std::vector<uint8_t> x(fp, fp + data::bbx_size(fb.data(), "systemfont.crp"));
            for (uint8_t& b : x) b ^= 0xF1;
            data::Texture t;
            std::string e;
            if (data::decode_texture(x.data(), x.size(), t, &e)) pr.set_texture(13, t);
            else fprintf(stderr, "systemfont: %s\n", e.c_str());
        } else fprintf(stderr, "no systemfont.bin: the help lines are blank\n");
    }

    platform::Audio audio;
    {
        std::string err;
        std::vector<uint8_t> snd = data::load_media(dir, "sound", &err);
        if (snd.empty() || !audio.load_effects(snd, &err)) fprintf(stderr, "no sound effects: %s\n", err.c_str());
        audio.set_music_dir(dir + "/BGM");
    }
    g_audio = &audio;
    platform::Input input;
    g_input = &input;
    if (frames >= 0) input.use_gamepad(false);   // (testing: the same every run)
    platform::PadTracker tracker;
    tracker.set_repeat(20, 4);   // 0x82472050: a held direction repeats after 20 frames, then every 4
    platform::PadState pad;

    auto game = std::make_unique<Game>();
    // scene 2 (0x8221ACC0): keep 1 after the scenes between stages (24, 5), 0 for a new game
    game::Menus* menus_p = nullptr;   // (set once the menus are made)
    auto start = [&](int n, int keep, bool same_game = false) {
        if (keep == 0 && !same_game) game = std::make_unique<Game>();
        Game& G = *game;
        g_stage = G.s.get();
        G.c.g_stage_e140 = n;
        G.s->stock_020 = menus_p->g.i32(0x988);   // 0x8221ACC0's case 2: the settings' stock (0x821A2EB0)
        {   // and difficulty (0x82211118; a challenge's own: 0x82243850)
            int32_t dif = n >= 76 && n <= 174 ? menus_p->gen.out.f68c : menus_p->g.i32(0x98C);
            G.s->f_918 = dif;
            G.pl->difficulty_guess = dif;
        }
        G.s->ship_46c = ship;
        // 0x82219658: the stage's maps and script
        // 0x82219658: stages 1-75 have maps and a script (stage 0, the 1978 stage, none)
        if ((n >= 76 && n <= 174) || n == 9999) {   // 0x82219658: a challenge's and the music stage are the generator's (scene 0xB)
            game::Generator& gen = menus_p->gen;
            if (n == 9999 && (!gen.out.ready || menus_p->g.u8(0x1E2C) != 1)) {   // (started from the command line)
                gen.setup(arc.generator.data(), 0, 0, uint32_t(g_rand.bits30()), menus_p->music_song_);
                while (gen.step() < 2) {}
                menus_p->g.set8(0x1E2C, 1);
            } else if (n != 9999 && (!gen.out.ready || menus_p->g.u8(0x1E2D) != 1)) {   // (started from the command line)
                gen.setup(arc.generator.data(), 1, n - 76, uint32_t(g_rand.bits30()), game::GenSong{});
                while (gen.step() < 2) {}
                menus_p->g.set8(0x1E2D, 1);
            }
            const game::GeneratedStage& o = gen.out;
            G.s->clear_maps();
            G.s->map_count = o.map_count;
            G.s->map_sizes = o.map_sizes;
            G.s->maps.clear();
            for (const auto& m : o.maps) {
                G.s->map_store.push_back(m);
                G.s->maps.push_back(m.empty() ? nullptr : G.s->map_store.back().data());
            }
            G.s->script = o.script;
            G.g.challenge_bgm = o.bgm;
        } else if (n != 0) {
            G.s->load_maps(n, ld.map_record(n));
            const char* sname = game::stage_script_name(n, false);
            const uint8_t* dat = sname ? data::bbx_data(arc.script.data(), sname) : nullptr;
            if (!dat) fail(std::string("The game's data has no ") + (sname ? sname : "script") + ".");
            G.s->script = game::unpack_stage_script(dat);
        }
        ld.load_textures(6, 4, 0x82037D28u);
        game::StageFlowSystems sys;
        sys.classic = &G.classic;
        sys.classic_stage = G.s.get();
        game::stage_init(*G.s, G.c, n, keep, G.g, sys);
    };
    // the menus (title, main menu, game menu: game/menus.h)
    bool in_menus = !direct;
    struct Host2 : game::MenuHost {
        data::SysText* st = nullptr;
        bool quitting = false, go = false;
        int32_t mode = 0;
        void sound(int32_t id) override {
            if (!g_audio || id < 0) return;
            if (id >= 100) g_audio->play_effect(id - 100, 213, 120);
            else { g_audio->music_stop(); g_audio->music_select(id); g_audio->music_start(); }
        }
        const char* sys_text(const char* name) override {
            if (const char* p = pc_text(name)) return p;
            return st->get(name);
        }
        std::vector<std::string> songs;
        int32_t song_count() override { songs = find_songs(); return int32_t(songs.size()); }
        std::string song_name(int32_t i) override {
            if (i < 0 || i >= int32_t(songs.size())) return std::string();
            std::u16string t, a;
            uint32_t ms = 0;
            if (platform::Audio::song_info(songs[size_t(i)], t, a, ms) && !t.empty()) {
                std::string o;
                for (char16_t c : t) {   // (UTF-16 back to UTF-8; the pairs as they come)
                    uint32_t u = c;
                    if (u < 0x80) o += char(u);
                    else if (u < 0x800) o += char(0xC0 | (u >> 6)), o += char(0x80 | (u & 0x3F));
                    else o += char(0xE0 | (u >> 12)), o += char(0x80 | ((u >> 6) & 0x3F)), o += char(0x80 | (u & 0x3F));
                }
                return o;
            }
            return u8s(std::filesystem::u8path(songs[size_t(i)]).stem());
        }
        bool song_preview(int32_t i) override {
            if (i < 0 || i >= int32_t(songs.size())) return false;
            return !g_audio || g_audio->song_start(songs[size_t(i)], true);
        }
        bool song_tags(int32_t i, game::GenSong& s) override {
            if (i < 0 || i >= int32_t(songs.size())) return false;
            s = {};
            if (!platform::Audio::song_info(songs[size_t(i)], s.title, s.artist, s.length_ms)) return false;
            if (s.title.empty())
                for (char c : u8s(std::filesystem::u8path(songs[size_t(i)]).stem())) s.title += char16_t((unsigned char)c);
            g_song = songs[size_t(i)];
            return true;
        }
        void song_stop() override { if (g_audio) g_audio->song_stop(); }
        std::vector<uint8_t> button_arc;
        int32_t load_menu_texture(int32_t slot, const char* name) override {
            if (button_arc.empty() && texs) button_arc = texs->a->need("menu_button");
            if (!texs || button_arc.empty()) return 0;
            return texs->put(slot, button_arc, name);
        }
        void stop_effect(int32_t id) override { if (g_audio) g_audio->stop_effect(id); }
        void stop_music() override { if (g_audio) g_audio->music_stop(); }
        void quit() override { quitting = true; }
        void start_game(int32_t m, int32_t) override { go = true; mode = m; }
        int32_t next = 0, play = -1;
        void next_stage(int32_t n) override { next = n; }
        void play_stage(int32_t n) override { play = n; }
        int32_t rand() override { return g_rand.bits30(); }
        // the arms select's demo (its own objects) and the ship it chose
        Game* demo_g = nullptr;
        int* ship_out = nullptr;
        game::EnemyContext* demo() override { return demo_g ? &demo_g->c : nullptr; }
        game::ClassicGuess* demo_classic() override { return demo_g ? &demo_g->classic : nullptr; }
        void set_ship(int32_t s) override { if (ship_out) *ship_out = s; }
        const uint8_t* gen_arc = nullptr;
        const uint8_t* generator_data() override { return gen_arc; }
        uint32_t random() override { return uint32_t(g_rand.bits30()); }
        void set_volumes(float bgm, float se) override { if (g_audio) g_audio->set_volumes(se, bgm); }
        Textures* texs = nullptr;
        std::vector<uint8_t> help_arc;
        bool picture_bounds(int32_t slot, const int32_t* area, int32_t* out) override {
            return texs && texs->bounds(slot, area, out);
        }
        void load_help_texture(int32_t slot, const char* name) override {
            if (help_arc.empty() && texs) help_arc = texs->a->need("texture_help");
            if (texs) texs->put(slot, help_arc, name);
        }
        bool ending_true = false;
        bool true_ending() override { return ending_true; }
        int32_t music_current() override { return g_audio ? g_audio->music_current() : -1; }
        void stop_sounds() override { if (g_audio) g_audio->stop_effects(), g_audio->music_stop(); }
        std::string save_path;   // (empty: no saving, the test runs)
        game::GameObj* gobj = nullptr;
        void save() override {   // 0x8217E558 -> 0x82160568 then the file (written whole, then renamed over)
            if (save_path.empty() || !gobj) return;
            std::vector<uint8_t> b = game::make_save(*gobj);
            std::string tmp = save_path + ".new";
            if (FILE* f = fopen(tmp.c_str(), "wb")) {
                bool ok = fwrite(b.data(), 1, b.size(), f) == b.size();
                ok = fclose(f) == 0 && ok;
                if (ok) {
                    std::remove(save_path.c_str());
                    ok = std::rename(tmp.c_str(), save_path.c_str()) == 0;
                }
                if (!ok) { std::remove(tmp.c_str()); SDL_Log("save: could not write %s", save_path.c_str()); }
            }
        }
        bool resumed = false, left = false;
        void resume() override { resumed = true; }
        void leave_stage() override { left = true; }
    } mh;
    mh.gen_arc = arc.generator.data();
    mh.st = &sys_text;
    auto demo = std::make_unique<Game>();
    mh.demo_g = demo.get();
    mh.ship_out = &ship;
    game::Menus menus(text, mh);
    menus_p = &menus;
    menus.default_settings();
    mh.gobj = &menus.g;
    mh.texs = &tex;
    // the save: gamedata.bin in the user's folder (Windows: %APPDATA%\Evolution Gene);
    // the test runs (--frames) leave it alone unless SI_SAVE_DIR names a folder
    if (const char* sd = getenv("SI_SAVE_DIR")) mh.save_path = std::string(sd) + "/gamedata.bin";
    else if (frames < 0) {
        if (char* pp = SDL_GetPrefPath("", "Evolution Gene")) {
            mh.save_path = std::string(pp) + "gamedata.bin";
            SDL_free(pp);
        }
    }
    if (!mh.save_path.empty()) {
        if (FILE* f = fopen(mh.save_path.c_str(), "rb")) {   // 0x82160660
            std::vector<uint8_t> b(game::kSaveSize + 1);
            size_t n = fread(b.data(), 1, b.size(), f);
            fclose(f);
            if (n == game::kSaveSize && game::load_save(menus.g, b.data(), n)) menus.save_loaded();
            else SDL_Log("save: %s is not a save; it will be written over", mh.save_path.c_str());
        }
    }
    audio.set_volumes(menus.f32(0x994), menus.f32(0x990));
    // after each start: the stage's mark, and the genes' switches into the player (0x822190E8: the
    // original's player outlives the stages, so the evolution sets them there)
    auto new_game = [&] {   // (a new game: the game over flag and the game's totals cleared)
        menus.g.set32(0x1D88, 0);
        menus.g.set64(0x1D90, 0);
        menus.g.set32(0x1D98, 0), menus.g.set32(0x1D9C, 0);
    };
    auto started = [&](int32_t n) {
        menus.stage_started(n);
        const game::GameObj& g = menus.g;
        game::PlayerGuess& p = *game->pl;
        p.chain_on_1f4 = g.u8(0x1B44) != 0;
        p.items_on_200 = g.u8(0x1B45) != 0;
        p.f_208 = g.u8(0x1B46) != 0;
        p.f_20c = g.u8(0x1B47) != 0;
        p.free_move_204 = g.u8(0x1B48) != 0;
        p.f_1f8 = g.u8(0x1B49) != 0;
        p.near_miss_on_1fc = g.u8(0x1B4A) != 0;
    };
    if (const char* gl = getenv("SI_TEST_GENES")) {   // (testing: "0,6,12": genes on, the save's to come)
        for (const char* q = gl; *q;) {
            char* e = nullptr;
            long gi = strtol(q, &e, 10);
            if (e == q) break;
            if (gi >= 0 && gi < 0x3D) menus.g.set8(0x1B38 + uint32_t(gi), 1);
            q = *e == ',' ? e + 1 : e;
        }
        menus.genes_loaded();
    }
    if (getenv("SI_PRINT_ALL_TEXT"))   // (testing: every text.bin string)
        for (const auto& kv : sys_text.all()) fprintf(stderr, "%s = %s\n", kv.first.c_str(), kv.second.c_str());
    if (const char* pt = getenv("SI_PRINT_TEXT")) {   // (testing: "NAME,NAME": text.bin's strings to stderr)
        std::string all = pt;
        for (size_t p0 = 0; p0 < all.size();) {
            size_t p1 = all.find(',', p0);
            if (p1 == std::string::npos) p1 = all.size();
            std::string n = all.substr(p0, p1 - p0);
            const char* v = sys_text.get(n.c_str());
            fprintf(stderr, "%s = %s\n", n.c_str(), v ? v : "(none)");
            p0 = p1 + 1;
        }
    }
    if (const char* sv = getenv("SI_TEST_SET")) {   // (testing: "off:value,...": game object words)
        for (const char* q = sv; *q;) {
            char* e = nullptr;
            unsigned long o = strtoul(q, &e, 16);
            if (*e != ':') break;
            long v = strtol(e + 1, &e, 16);
            if (o + 4 <= sizeof menus.g.m) menus.g.set32(uint32_t(o), int32_t(v));
            q = *e == ',' ? e + 1 : e;
        }
    }
    if (getenv("SI_TEST_TRUE_ENDING")) mh.ending_true = true;
    if (const char* ts = getenv("SI_TEST_START_SCENE")) menus.change(int32_t(strtol(ts, nullptr, 16)));   // (testing)
    else if (in_menus) menus.change(0);
    else start(stage, 0);

    const uint64_t step = 1000000000ull / 60;
    uint64_t next = SDL_GetTicksNS();
    bool quit = false;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            input.event(e);
            if (e.type == SDL_EVENT_QUIT) quit = true;
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F4 && (e.key.mod & SDL_KMOD_ALT)) quit = true;
        }
        uint64_t now = SDL_GetTicksNS();
        if (frames >= 0 && !getenv("SI_TEST_REALTIME")) now = next;   // (testing: one game frame a picture)
        int steps = 0;
        while (now >= next && steps < 4) {
            platform::RawPad raw = input.read();
            static long tick = 0;   // (testing: the frames so far)
            tick++;
            if (const char* hold = getenv("SI_TEST_HOLD"))   // (testing: XInput buttons held, from frame SI_TEST_HOLD_AT on)
                if ((!getenv("SI_TEST_HOLD_AT") || tick >= atol(getenv("SI_TEST_HOLD_AT"))) &&
                    (!getenv("SI_TEST_HOLD_END") || tick < atol(getenv("SI_TEST_HOLD_END"))))   // (and up to SI_TEST_HOLD_END)
                    raw.buttons |= uint16_t(strtoul(hold, nullptr, 16));
            if (const char* pr = getenv("SI_TEST_PRESS")) {   // (testing: "frame:hex,frame:hex": XInput buttons on those frames)
                for (const char* q = pr; *q;) {
                    char* e = nullptr;
                    long f = strtol(q, &e, 10);
                    if (*e != ':') break;
                    unsigned long b = strtoul(e + 1, &e, 16);
                    if (f == tick) raw.buttons |= uint16_t(b);
                    q = *e == ',' ? e + 1 : e;
                    if (!*e) break;
                }
            }
            tracker.step(raw, true, pad);
            if (in_menus) {
                if ((pad.pressed & platform::kPadBack) && menus.scene == 0) quit = true;
                audio.update();
                game::MenuPad mp;
                mp.pressed = pad.pressed;
                mp.repeat = pad.repeat;
                mp.held = pad.held;
                menus.update(mp);
                if (getenv("SI_TEST_SCENES")) {   // (testing: the menus' scene changes)
                    static int32_t last = -1;
                    if (menus.scene != last) fprintf(stderr, "frame %ld: scene 0x%X\n", tick, menus.scene), last = menus.scene;
                }
                if (mh.quitting) quit = true;
                if (mh.resumed) {   // (the pause: back to the stage where it was)
                    mh.resumed = false;
                    in_menus = false;
                    audio.music_pause(false);
                    next += step;
                    steps++;
                    continue;
                }
                if (mh.left) {   // (the pause's EXIT GAME: the stage dropped)
                    mh.left = false;
                    audio.stop_effects();
                    audio.music_stop();
                }
                if (mh.next) {   // (the results: on to the next stage)
                    stage = mh.next;
                    mh.next = 0;
                    in_menus = false;
                    start(stage, 1);
                    started(stage);
                }
                if (mh.play >= 0) {   // (the stage list's choice)
                    if (getenv("SI_TEST_SCENES")) fprintf(stderr, "frame %ld: stage %d, ship %d\n", tick, mh.play, ship);
                    stage = mh.play;
                    mh.play = -1;
                    menus.g.set32(0x968, stage);
                    in_menus = false;
                    audio.music_stop();
                    new_game();
                    start(stage, 0);
                    started(stage);
                }
                if (mh.go) {   // (the game menu's choice: every mode a normal game from stage 1 until their scenes are in)
                    mh.go = false;
                    in_menus = false;
                    stage = 1;
                    audio.music_stop();
                    new_game();
                    start(stage, 0);
                    started(stage);
                }
                next += step;
                steps++;
                continue;
            }
            // 0x8221B260: Start (or Back) pauses, but not while the stage is clearing, over, or ending
            if ((pad.pressed & (platform::kPadStart | platform::kPadBack)) && game->s->mode_04 != 2 &&
                game->s->mode_04 != 3 && game->s->mode_04 != 4) {
                audio.music_pause(true);
                in_menus = true;
                menus.g.set32(8, 0);
                menus.change(4);
                next += step;
                steps++;
                continue;
            }
            Game& G = *game;
            G.pad.stick_x = pad.lx;
            G.pad.stick_y = pad.ly;
            G.pad.buttons = pad.held;
            G.pad.buttons_18 = pad.pressed;
            audio.update();
            {   // 0x820E6928: the frame count, and it in 30ths of a second
                G.pg.g_e138 = core::add(G.pg.g_e138, 1);
                G.pg.g_d808 = core::div(core::mul(G.pg.g_e138, 30), core::mul(G.ew.frame_rate(), 30));
            }
            game::StageFlowInputs fin;
            Host& h = G.host;
            fin.frame.host = &h;
            fin.frame.loads = &ld;
            fin.globals = &G.g;
            fin.text = &text;
            fin.resume = &G.resume;
            if (menus.g.u8(0x1E2C) == 1) {   // the music stage: the boss once the song ends (0x8256F604)
                fin.frame.jumps.music_mode = true;
                fin.frame.jumps.loop_time = menus.gen.out.loop_time;
                fin.frame.jumps.loop_command = menus.gen.out.loop_command;
            } else if (menus.g.u8(0x1E2D) == 1) {   // a challenge: the boss once its time is up (0x82212B20)
                fin.frame.jumps.timed_mode = true;
                fin.frame.jumps.loop_time = menus.gen.out.loop_time;
                fin.frame.jumps.loop_command = menus.gen.out.loop_command;
                fin.frame.jumps.time_limit = menus.gen.out.time_limit;
            }
            struct CheckSys : game::StageFlowSystems {
                game::Stage* st = nullptr;
                // (the stage's scroll and layers, which the original's movers read through player +0x1B4)
                void move_main_groups(game::EnemyContext& c) override {
                    if (st) game::scroll_to_player(*st, *c.player);
                    game::StageFlowSystems::move_main_groups(c);
                }
                void move_attached_groups(game::EnemyContext& c) override {
                    game::StageFlowSystems::move_attached_groups(c);
                    if (st) game::scroll_from_player(*st, *c.player);
                }
                void collide_player(game::EnemyContext& c) override {
                    if (getenv("SI_CHECK"))
                        for (size_t i = 0; i < c.groups->size(); i++) {
                            auto& g = (*c.groups)[i];
                            if (g.type != -1 && (size_t(g.count) > g.x.size() || g.x.empty()))
                                fprintf(stderr, "group %zu type %d count %d x %zu f_08 %d\n", i, g.type, g.count, g.x.size(), g.f_08);
                        }
                    game::StageFlowSystems::collide_player(c);
                }
            } chk;
            chk.classic = &G.classic;
            chk.classic_stage = G.s.get();
            chk.st = G.s.get();
            game::stage_frame(*G.s, G.c, fin, &chk);
            if (getenv("SI_TEST_LIVES") && G.pl->lives_00 < 3) G.pl->lives_00 = 3;   // (testing: never runs out of ships)
            if (const char* bl = getenv("SI_BOSS_LOG")) {   // (testing: type n's state, place and the scroll every 60 frames)
                static long bf = 0;
                if (++bf % 60 == 0)
                    for (const game::EnemyGroup& g : *G.c.groups)
                        if (g.type == int32_t(strtol(bl, nullptr, 16)))
                            fprintf(stderr, "frame %ld: state %d x %d y %d hp %d drift %d\n", bf, g.f_cc[0], g.x[0] >> 8, g.y[0] >> 8, g.hp[0], G.s->wave_b[0]);
            }
            if (getenv("SI_CHECK") && (raw.buttons || raw.lx || raw.ly)) {
                static int shown = 0;
                if (shown++ < 3) fprintf(stderr, "pad: buttons %04x lx %d ly %d lt %d rt %d\n", raw.buttons, raw.lx, raw.ly, raw.lt, raw.rt);
            }
            if (getenv("SI_EDBG")) {   // (testing: the hold and the type 8 enemies every 20 frames)
                static long ef = 0;
                if (++ef % atol(getenv("SI_EDBG")) == 0) {
                    int n8 = 0, frozen = 0; long sx = 0;
                    for (const game::EnemyGroup& g : *G.c.groups)
                        if (g.type == 8) { n8++; frozen += g.f_cc[0] != 0; sx += g.x[0] >> 8; }
                    int used = 0;
                    for (const game::EnemyGroup& g : *G.c.groups) used += g.type != -1;
                    fprintf(stderr, "frame %ld: hold %d f_1c8 %d groups used %d type8 %d (f_cc set %d) sum x %ld\n", ef, G.pl->hold_1bc, G.pl->f_1c8, used, n8, frozen, sx);
                }
            }
            if (getenv("SI_PDBG")) {   // (testing: the ship every 50 frames)
                static long pf = 0;
                if (++pf % 50 == 0) fprintf(stderr, "frame %ld: tick %d ship %d f_30 %d timer %d pos %d,%d rules %d\n", pf, G.s->tick_08, G.pl->mode_04, G.pl->f_30, G.pl->timer_34, G.pl->pos_x_guess >> 8, G.pl->pos_y_guess >> 8, G.pl->rules_21c);
            }
            if (getenv("SI_CHECK")) {
                static int32_t last_mode = -99, last_next = -99, last_pm = -99, last_lives = -99;
                static long fr = 0;
                fr++;
                if (G.s->mode_04 != last_mode || G.s->next_game_34 != last_next || G.pl->mode_04 != last_pm || G.pl->lives_00 != last_lives)
                    fprintf(stderr, "frame %ld: stage mode %d next %d tick %d; player mode %d f_30 %d lives %d death %d pos %d,%d score %lld\n", fr,
                            G.s->mode_04, G.s->next_game_34, G.s->tick_08, G.pl->mode_04, G.pl->f_30, G.pl->lives_00, G.pl->death_120,
                            G.pl->pos_x_guess >> 8, G.pl->pos_y_guess >> 8, (long long)G.s->score);
                last_mode = G.s->mode_04, last_next = G.s->next_game_34, last_pm = G.pl->mode_04, last_lives = G.pl->lives_00;
            }
            switch (G.s->next_game_34) {
            // 0x8221B260: 4 the next stage at once; 1 / 2 the results (scene 7: not ported yet), then the next;
            // 3 game over; 5 the last stage's ending
            case 1: case 2: {   // 0x8221B260: the clear's sound, then the results (scene 7)
                if (direct) { start(stage < 75 ? ++stage : stage, 1); break; }
                // 2: the sounds and the music stop (0x82219860), then the jingle. 1 (after the boss's
                // blasts): nothing stops, and the jingle only if the blasts did not play it (+0x3C28 set)
                if (G.s->next_game_34 == 2) audio.stop_effects(), audio.music_stop(), audio.play_effect(0x20, 213, 120);
                else if (G.ex->end_3c28 != 0) audio.play_effect(0x20, 213, 120);
                menus.g.set32(0x968, stage);
                menus.results.score = G.sc->score;
                menus.results.total = G.sc->score2;
                menus.results.chain = G.sc->best_chain;
                menus.results.nagoya = G.sc->near_misses;
                menus.results.lives = G.pl->lives_00;
                in_menus = true;
                menus.change(7);
                break;
            }
            // (0x8221ACC0 case 2: keep is 0 coming from a stage, so the opening's classic cannon gives way to
            // the chosen ship, its power and stock afresh; the game object itself stays)
            case 4: start(stage < 75 ? ++stage : stage, 0, true); started(stage); break;
            case 3: {   // 0x8221B260: game over: +0x1D88 = 1, the sound, the results (then the total result, retry)
                audio.music_stop();
                audio.play_effect(0x20, 213, 120);
                menus.g.set32(0x1D88, 1);
                menus.g.set32(0x968, stage);
                menus.results.score = G.sc->score;
                menus.results.total = G.sc->score2;
                menus.results.chain = G.sc->best_chain;
                menus.results.nagoya = G.sc->near_misses;
                menus.results.lives = G.pl->lives_00;
                in_menus = true;
                menus.change(7);
                break;
            }
            case 5:   // 0x8221B260: the last stage's ending, scene 6 (then the results)
                mh.ending_true = G.pl->f_1e4 == 1;
                menus.g.set32(0x968, stage);
                menus.results.score = G.sc->score;
                menus.results.total = G.sc->score2;
                menus.results.chain = G.sc->best_chain;
                menus.results.nagoya = G.sc->near_misses;
                menus.results.lives = G.pl->lives_00;
                in_menus = true;
                menus.change(6);
                break;
            default: break;
            }
            next += step;
            steps++;
        }
        if (frames < 0 && now >= next) next = now + step;   // (too far behind: drop frames)
        if (steps == 0) { SDL_DelayNS(500000); continue; }   // (nothing new to draw: no busy loop)

        int ow = 0, oh = 0;
        SDL_GetCurrentRenderOutputSize(r, &ow, &oh);
        float scale = std::min(ow / 1280.0f, oh / 720.0f);
        pr.set_view(scale, (ow - 1280 * scale) / 2, (oh - 720 * scale) / 2);
        game::DrawList d;
        if (in_menus) menus.draw(d);
        else {
            game::StageDrawInputs di;
            di.language = 1;
            struct ClassicDraw : game::StageRenderHooks {   // the 1978 invaders
                Game* G = nullptr;
                void classic_draw_a(game::DrawList& dl, int32_t dim) override { game::draw_classic_invaders(G->classic, G->c, dl, dim); }
                void classic_draw_b(game::DrawList& dl, int32_t dim) override { game::draw_classic_bombs(G->classic, G->c, dl, dim); }
            } hooks;
            hooks.G = game.get();
            game->c.g_d804_guess = game->s->mode_04;   // (the global 0x8256D804 is the stage's +4)
            game::render_stage(*game->s, game->c, d, text, di, &hooks);
        }
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        pr.set_depth_order(in_menus || !getenv("SI_TEST_OLD_ORDER"));   // (the stages too: the original tests depth)
        pr.draw(d);
        if (frames >= 0 && --frames < 0) {
            quit = true;
            if (!shot.empty()) {
                SDL_Surface* sf = SDL_RenderReadPixels(r, nullptr);
                if (sf) SDL_SaveBMP(sf, shot.c_str()), SDL_DestroySurface(sf);
            }
        }
        SDL_RenderPresent(r);
    }
        g_audio = nullptr, g_input = nullptr, g_stage = nullptr;
    }   // (the game's objects, the sound, the pad and the textures go before SDL does)
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
