// The platform's drawing: runs a game::DrawList on SDL3, as the original's executors (0x821A5160)
// and the engine underneath them do on the Xbox 360 GPU. The game draws in a 1280 x 720 space; the
// renderer scales that to the window (1080p, 4K, ...). The engine's depth test always passes, so
// the commands draw in their order: first those without the "later" byte, then the rest.
#pragma once
#include "data/texture.h"
#include "game/draw.h"
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <vector>

namespace platform {

class Renderer {
public:
    explicit Renderer(SDL_Renderer* r);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // texture ids as the drawers pass them: 12 the fonts (common2_512); 0-11 the slot list; 13 the
    // system font's atlas
    bool set_texture(int32_t id, const data::Texture& t);
    // the 1280 x 720 game space onto the output: scale and offset in output pixels
    void set_view(float scale, float x, float y) { scale_ = scale, view_x_ = x, view_y_ = y; }
    // the renderer's +0x18 / +0x1C: added to every coordinate
    void set_offset(int32_t x, int32_t y) { off_x_ = x, off_y_ = y; }
    void draw(const game::DrawList& d);
    // the menus' frames: the original tests depth there (the masks behind the settings' labels), so
    // the commands go farthest first (by their z; the order kept at the same z)
    void set_depth_order(bool on) { depth_order_ = on; }

private:
    bool depth_order_ = false;
    struct Tex {
        SDL_Texture* t = nullptr;
        int32_t w = 0, h = 0;
    };
    void run(const game::DrawCmd& c);
    void quad(const float (&x)[4], const float (&y)[4], SDL_FColor col, int32_t blend, const Tex* tex = nullptr,
              const float (*u)[4] = nullptr, const float (*v)[4] = nullptr, const SDL_FColor (*cols)[4] = nullptr);
    void line(float x0, float y0, float x1, float y1, SDL_FColor col, int32_t blend);
    void thin_line(float x0, float y0, float x1, float y1, SDL_FColor col, int32_t blend);
    SDL_BlendMode blend_mode(int32_t blend) const;

    SDL_Renderer* r_;
    std::array<Tex, 20> tex_{};
    SDL_BlendMode add_ = SDL_BLENDMODE_ADD, sub_ = SDL_BLENDMODE_BLEND;
    float scale_ = 1, view_x_ = 0, view_y_ = 0;
    int32_t off_x_ = 0, off_y_ = 0;
};

}  // namespace platform
