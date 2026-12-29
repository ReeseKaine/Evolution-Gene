// The first-run setup screen: shown in the game's window when there is no Media folder yet. It looks
// for the player's copy of the game by itself (next to the program, in Downloads, on the Desktop),
// and offers buttons (mouse, keyboard or controller) to choose a package, a .zip or a folder, or to
// drop one onto the window; then it unpacks the game's files with a progress bar.
#pragma once
#include <SDL3/SDL.h>
#include <functional>
#include <string>

namespace app {

// Returns the new Media folder, or "" if the player quits. base: the program's folder; pref: the save
// folder (used when the program's folder can't be written to). media_ok tells a usable Media folder.
std::string setup_media(SDL_Window* win, SDL_Renderer* r, const std::string& base, const std::string& pref,
                        const std::function<bool(const std::string&)>& media_ok);

}  // namespace app
