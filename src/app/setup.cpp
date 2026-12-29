#include "app/setup.h"
#include "platform/package.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

namespace app {

namespace {

constexpr float kW = 640, kH = 360;   // the screen's own size (scaled to the window, letterboxed)

struct Picked {
    std::atomic<int> state{0};   // 0 waiting, 1 picked, 2 cancelled
    std::string path;
};

void SDLCALL on_picked(void* ud, const char* const* list, int) {
    auto* p = static_cast<Picked*>(ud);
    if (list && list[0]) p->path = list[0], p->state = 1;
    else p->state = 2;
}

// ---- drawing: SDL's built-in 8 x 8 font ----
void text(SDL_Renderer* r, float x, float y, const std::string& s, float scale = 1, SDL_Color c = {255, 255, 255, 255}) {
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDebugText(r, x / scale, y / scale, s.c_str());
    SDL_SetRenderScale(r, 1, 1);
}
void centred(SDL_Renderer* r, float y, const std::string& s, float scale = 1, SDL_Color c = {255, 255, 255, 255}) {
    text(r, (kW - 8 * scale * float(s.size())) / 2, y, s, scale, c);
}
std::vector<std::string> wrap(const std::string& s, size_t width) {
    std::vector<std::string> out;
    std::string line, word;
    auto flush_word = [&] {
        if (word.empty()) return;
        if (!line.empty() && line.size() + 1 + word.size() > width) out.push_back(line), line.clear();
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    };
    for (char ch : s) {
        if (ch == '\n') { flush_word(); out.push_back(line); line.clear(); }
        else if (ch == ' ') flush_word();
        else word += ch;
    }
    flush_word();
    if (!line.empty()) out.push_back(line);
    return out;
}
std::string shorten(const std::string& s, size_t n) {
    if (s.size() <= n) return s;
    size_t head = n / 3;
    return s.substr(0, head) + "..." + s.substr(s.size() - (n - head - 3));
}
std::string ascii(const std::string& s) {   // (the built-in font has ASCII only)
    std::string o;
    for (unsigned char ch : s) {
        if (ch >= 0x80 && ch < 0xC0) continue;   // (the rest of a UTF-8 letter)
        o += ch >= 0x20 && ch < 0x7F ? char(ch) : '?';
    }
    return o;
}

void backdrop(SDL_Renderer* r) {   // dark, a little lighter at the top (the game's own look)
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    SDL_FColor top{0.16f, 0.16f, 0.18f, 1}, bottom{0.02f, 0.02f, 0.03f, 1};
    SDL_Vertex v[4] = {{{0, 0}, top, {0, 0}}, {{kW, 0}, top, {0, 0}}, {{0, kH}, bottom, {0, 0}}, {{kW, kH}, bottom, {0, 0}}};
    const int idx[6] = {0, 1, 2, 1, 3, 2};
    SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
}

struct Button {
    std::string label;
    int id;
    SDL_FRect box;
};

enum : int { kInstallFound = 1, kChooseFile, kChooseFolder, kQuit };

}  // namespace

std::string setup_media(SDL_Window* win, SDL_Renderer* r, const std::string& base, const std::string& pref,
                        const std::function<bool(const std::string&)>& media_ok) {
    std::string root = base;
    {   // can we write next to the program?
        std::string probe = base + "Media.unpacking";
        if (!SDL_CreateDirectory(probe.c_str())) root = pref;
        else SDL_RemovePath(probe.c_str());
    }
    if (const char* tr = getenv("SI_TEST_SETUP_ROOT")) root = std::string(tr) + "/";
    const char* test = getenv("SI_TEST_PACKAGE");   // (testing: no questions)
    long shot_at = getenv("SI_TEST_SETUP_FRAMES") ? atol(getenv("SI_TEST_SETUP_FRAMES")) : -1;   // (testing: a picture)

    SDL_SetRenderLogicalPresentation(r, int(kW), int(kH), SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_ShowCursor();

    // look for the game by itself while the screen is up
    std::atomic<bool> stop{false}, searching{true};
    std::string found;
    std::thread finder([&] {
        std::vector<std::pair<std::string, int>> places;
        if (const char* t = getenv("SI_TEST_SETUP_SEARCH")) places.push_back({t, 3});
        else {
            places.push_back({base, 3});
            if (const char* d = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS)) places.push_back({d, 2});
            if (const char* d = SDL_GetUserFolder(SDL_FOLDER_DESKTOP)) places.push_back({d, 2});
        }
        std::string f;
        for (auto& [dir, depth] : places) {
            if (stop || !f.empty()) break;
            f = platform::find_package(dir, depth, stop);
        }
        found = f;
        searching = false;
    });
    struct Join {
        std::atomic<bool>& stop;
        std::thread& t;
        ~Join() { stop = true; if (t.joinable()) t.join(); }
    } join{stop, finder};

    SDL_Gamepad* pad = nullptr;
    std::string error, result;
    bool quit = false, quit_after = false, found_seen = false;
    int sel = 0;
    long frame = 0;
    std::unique_ptr<Picked> pick;
    std::unique_ptr<platform::UnpackProgress> prog;
    std::thread worker;
    std::string source;

    auto begin_unpack = [&](const std::string& src) {
        error.clear();
        source = src;
        prog = std::make_unique<platform::UnpackProgress>();
        worker = std::thread([&, s = src, p = prog.get()] { platform::unpack_media(s, root, *p); });
    };
    if (test) begin_unpack(test);

    while (result.empty() && !quit) {
        // the buttons this frame
        bool busy = prog || pick;
        bool have_found = !searching && !found.empty();
        if (have_found && !found_seen) found_seen = true, sel = 0;   // (the found game: picked first)
        std::vector<Button> buttons;
        if (!busy) {
            if (have_found) buttons.push_back({"Install from the game found", kInstallFound, {}});
            buttons.push_back({"Choose the game's file (or .zip)...", kChooseFile, {}});
            buttons.push_back({"Choose a folder to search...", kChooseFolder, {}});
            buttons.push_back({"Quit", kQuit, {}});
            float y = have_found ? 196 : 210;
            for (Button& b : buttons) b.box = {170, y, 300, 22}, y += 28;
            sel = std::clamp(sel, 0, int(buttons.size()) - 1);
        }
        auto activate = [&](int id) {
            if (id == kQuit) quit = true;
            else if (id == kInstallFound) begin_unpack(found);
            else {
                error.clear();
                pick = std::make_unique<Picked>();
                static const SDL_DialogFileFilter any[] = {{"Game package or .zip", "*"}};
                if (id == kChooseFile) SDL_ShowOpenFileDialog(on_picked, pick.get(), win, any, 1, base.c_str(), false);
                else SDL_ShowOpenFolderDialog(on_picked, pick.get(), win, base.c_str(), false);
            }
        };

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            SDL_ConvertEventToRenderCoordinates(r, &e);
            switch (e.type) {
            case SDL_EVENT_QUIT:
                quit = true;
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                if (!pad) pad = SDL_OpenGamepad(e.gdevice.which);
                break;
            case SDL_EVENT_DROP_FILE:   // a file or folder dropped onto the window
                if (!busy && e.drop.data) begin_unpack(e.drop.data);
                break;
            case SDL_EVENT_MOUSE_MOTION:
                for (size_t i = 0; i < buttons.size(); i++) {
                    SDL_FPoint pt{e.motion.x, e.motion.y};
                    if (SDL_PointInRectFloat(&pt, &buttons[i].box)) sel = int(i);
                }
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.button == SDL_BUTTON_LEFT)
                    for (const Button& b : buttons) {
                        SDL_FPoint pt{e.button.x, e.button.y};
                        if (SDL_PointInRectFloat(&pt, &b.box)) { activate(b.id); break; }
                    }
                break;
            case SDL_EVENT_KEY_DOWN:
                if (buttons.empty()) break;
                if (e.key.key == SDLK_UP) sel = (sel + int(buttons.size()) - 1) % int(buttons.size());
                else if (e.key.key == SDLK_DOWN || e.key.key == SDLK_TAB) sel = (sel + 1) % int(buttons.size());
                else if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER || e.key.key == SDLK_SPACE) activate(buttons[size_t(sel)].id);
                else if (e.key.key == SDLK_ESCAPE) quit = true;
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if (buttons.empty()) break;
                if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_UP) sel = (sel + int(buttons.size()) - 1) % int(buttons.size());
                else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_DOWN) sel = (sel + 1) % int(buttons.size());
                else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || e.gbutton.button == SDL_GAMEPAD_BUTTON_START)
                    activate(buttons[size_t(sel)].id);
                break;
            default:
                break;
            }
            if (quit || prog || pick) break;   // (the buttons changed)
        }

        if (const char* en = getenv("SI_TEST_SETUP_ENTER"))   // (testing: Enter on that frame)
            if (frame == atol(en) && !buttons.empty()) activate(buttons[size_t(sel)].id);
        // a file window's answer
        if (pick && pick->state != 0) {
            bool chosen = pick->state == 1;
            std::string path = pick->path;
            pick.reset();
            if (chosen) begin_unpack(path);
        }
        // the unpacking's end
        if (prog && prog->finished) {
            worker.join();
            std::string media = root + "Media";
            if (prog->ok && media_ok(media)) result = media;
            else {
                error = prog->ok ? "The unpacked files could not be read." : prog->error;
                fprintf(stderr, "setup: %s\n", error.c_str());
                if (test && shot_at < 0) quit = true;
            }
            prog.reset();
            if (quit_after) quit = true;
        }
        if (quit && prog) {   // (closing while unpacking: finishing is quicker and safer than stopping half-way)
            quit = false;
            quit_after = true;
        }

        // the screen
        backdrop(r);
        centred(r, 22, "EVOLUTION GENE", 3);
        centred(r, 56, "FIRST-TIME SETUP", 1, {170, 170, 180, 255});
        SDL_SetRenderDrawColor(r, 90, 90, 100, 255);
        SDL_RenderLine(r, 40, 72, kW - 40, 72);
        float y = 86;
        for (const std::string& l : wrap("Evolution Gene plays with the game files from your own copy of Space Invaders "
                                         "Infinity Gene for Xbox 360. Point it to the game's package file, a .zip holding "
                                         "it, or a folder to search. The files are copied once (about 170 MB).", 70)) {
            centred(r, y, l, 1, {220, 220, 225, 255});
            y += 12;
        }
        y = 150;
        SDL_Color dim{150, 150, 160, 255}, warn{255, 190, 90, 255}, good{140, 230, 140, 255};
        if (prog) {
            static const char* steps[] = {"Looking for the game...", "Unzipping the package...",
                                          "Copying the game's files...", "Done!"};
            int st = std::clamp(int(prog->step), 0, 3);
            centred(r, 170, steps[st], 1.5f);
            centred(r, 196, ascii(shorten(source, 70)), 1, dim);
            uint64_t t = prog->total, d = prog->done;
            float bar = st == 0 || !t ? -1 : float(double(d) / double(t));
            SDL_FRect box{120, 220, 400, 16};
            SDL_SetRenderDrawColor(r, 200, 200, 210, 255);
            SDL_RenderRect(r, &box);
            SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
            if (bar >= 0) {
                SDL_FRect fill{123, 223, 394 * std::min(bar, 1.0f), 10};
                SDL_RenderFillRect(r, &fill);
            } else {   // (still looking: a block running back and forth)
                float k = float(frame % 120) / 60.0f, at = k < 1 ? k : 2 - k;
                SDL_FRect fill{123 + 334 * at, 223, 60, 10};
                SDL_RenderFillRect(r, &fill);
            }
            centred(r, 250, "Please wait: this takes a minute or so.", 1, dim);
        } else if (pick) {
            centred(r, 190, "A window has opened: choose your copy of the game there.", 1, {255, 255, 255, 255});
        } else {
            if (!error.empty()) {
                std::vector<std::string> ls = wrap(ascii(error), 74);
                if (ls.size() > 3) ls.resize(3);
                y = 150 + (3 - float(ls.size())) * 6;
                for (const std::string& l : ls) centred(r, y, l, 1, warn), y += 12;
            } else if (searching) {
                std::string dots(size_t(frame / 20 % 4), '.');
                centred(r, 160, "Looking for your game" + dots + std::string(3 - dots.size(), ' '), 1, dim);
            } else if (!found.empty()) {
                centred(r, 154, "Found your game:", 1, good);
                centred(r, 168, ascii(shorten(found, 66)), 1, {220, 220, 225, 255});
            } else {
                centred(r, 154, "Your game wasn't found next to Evolution Gene, in Downloads", 1, dim);
                centred(r, 166, "or on the Desktop. Please show Evolution Gene where it is.", 1, dim);
            }
            for (size_t i = 0; i < buttons.size(); i++) {
                const Button& b = buttons[i];
                bool on = int(i) == sel;
                SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
                if (on) SDL_RenderFillRect(r, &b.box);
                else SDL_RenderRect(r, &b.box);
                SDL_Color c = on ? SDL_Color{0, 0, 0, 255} : SDL_Color{255, 255, 255, 255};
                text(r, b.box.x + (b.box.w - 8 * float(b.label.size())) / 2, b.box.y + 7, b.label, 1, c);
            }
            centred(r, 318, "Mouse, arrow keys + Enter, or a controller's d-pad + A.", 1, dim);
            centred(r, 330, "You can also drag the game's file or folder onto this window.", 1, dim);
        }
        centred(r, 346, ascii("Files go to: " + shorten(root + "Media", 56)), 1, {110, 110, 120, 255});

        if (shot_at >= 0 && frame >= shot_at) {   // (testing: the screen to a picture, then stop)
            if (const char* f = getenv("SI_TEST_SETUP_SHOT"))
                if (SDL_Surface* sf = SDL_RenderReadPixels(r, nullptr)) SDL_SaveBMP(sf, f), SDL_DestroySurface(sf);
            quit = true;
            if (prog) worker.join(), prog.reset();
        }
        SDL_RenderPresent(r);
        frame++;
        SDL_Delay(16);
    }
    if (worker.joinable()) worker.join();
    if (pad) SDL_CloseGamepad(pad);
    SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_HideCursor();
    return quit ? "" : result;
}

}  // namespace app
