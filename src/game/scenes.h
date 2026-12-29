// The scenes outside the stage (the scene loop 0x8221B478 / the draw switch 0x8221A880): the title, the
// menus, the results. Each scene's draw function is ported as decoded.
#pragma once
#include "game/draw.h"
#include "game/text.h"
#include <cstdint>

namespace game {

// 0x82191470: scene 0, the title (the logo, "press any button" blinking every 15 frames, the copyright
// lines with their boxes). frames = the scene's frame count (+4).
// The logo is drawn at its own size: 0x8256CFD0/D4 are filled before the game starts by the static
// initialisers 0x82539B68 / 0x82539B88 (the box's width 670 and height 95).
void draw_title_screen(DrawList& d, const TextSource& tx, int32_t frames);

}  // namespace game
