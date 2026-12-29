// The platform's input: an SDL3 gamepad and the keyboard made into the pad words the game reads, as
// the original's pad layer does with XInput (0x82473AF0 polls, 0x82473368 maps the buttons through
// the table 0x8208CD78, 0x82473618 makes held / pressed / released / auto-repeat).
#pragma once
#include "platform/pad.h"
#include <SDL3/SDL.h>
#include <cstdint>

namespace platform {

// the PC side: the first gamepad SDL finds, plus the keyboard (both may be used at once)
class Input {
public:
    Input();
    ~Input();
    void event(const SDL_Event& e);    // pass every SDL event (gamepads come and go)
    RawPad read() const;               // the gamepad and the keyboard together
    void rumble(bool on);              // the stage's +0x154 rumble
    void use_gamepad(bool on) { use_pad_ = on; }   // (testing: the keyboard only)
private:
    SDL_Gamepad* pad_ = nullptr;
    bool use_pad_ = true;
    void open_first();
};

}  // namespace platform
