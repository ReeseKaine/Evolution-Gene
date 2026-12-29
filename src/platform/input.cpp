#include "platform/input.h"
#include <cstdio>
#include <cstdlib>

namespace platform {

namespace {
// XInput's bits
enum : uint16_t {
    kXUp = 0x1, kXDown = 0x2, kXLeft = 0x4, kXRight = 0x8, kXStart = 0x10, kXBack = 0x20, kXL3 = 0x40, kXR3 = 0x80,
    kXLB = 0x100, kXRB = 0x200, kXA = 0x1000, kXB = 0x2000, kXX = 0x4000, kXY = 0x8000,
};
}  // namespace

Input::Input() { open_first(); }
Input::~Input() { if (pad_) SDL_CloseGamepad(pad_); }

void Input::open_first() {
    if (pad_) return;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    if (ids && n > 0) pad_ = SDL_OpenGamepad(ids[0]);
    if (getenv("SI_CHECK"))
        for (int i = 0; i < n; i++) fprintf(stderr, "gamepad %d: %s\n", i, SDL_GetGamepadNameForID(ids[i]));
    SDL_free(ids);
}

void Input::event(const SDL_Event& e) {
    if (e.type == SDL_EVENT_GAMEPAD_ADDED) open_first();
    if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad_ && SDL_GetGamepadID(pad_) == e.gdevice.which) {
        SDL_CloseGamepad(pad_);
        pad_ = nullptr;
        open_first();
    }
}

RawPad Input::read() const {
    RawPad r;
    r.connected = true;   // (the keyboard is always there)
    if (pad_ && use_pad_) {
        struct B { SDL_GamepadButton b; uint16_t x; };
        static const B kB[] = {{SDL_GAMEPAD_BUTTON_DPAD_UP, kXUp}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, kXDown},
            {SDL_GAMEPAD_BUTTON_DPAD_LEFT, kXLeft}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, kXRight}, {SDL_GAMEPAD_BUTTON_START, kXStart},
            {SDL_GAMEPAD_BUTTON_BACK, kXBack}, {SDL_GAMEPAD_BUTTON_LEFT_STICK, kXL3}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, kXR3},
            {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kXLB}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kXRB}, {SDL_GAMEPAD_BUTTON_SOUTH, kXA},
            {SDL_GAMEPAD_BUTTON_EAST, kXB}, {SDL_GAMEPAD_BUTTON_WEST, kXX}, {SDL_GAMEPAD_BUTTON_NORTH, kXY}};
        for (const B& b : kB)
            if (SDL_GetGamepadButton(pad_, b.b)) r.buttons |= b.x;
        auto axis = [&](SDL_GamepadAxis a) { return SDL_GetGamepadAxis(pad_, a); };
        auto flip = [](int16_t v) { return int16_t(v == -32768 ? 32767 : -v); };   // SDL: down is positive
        r.lx = axis(SDL_GAMEPAD_AXIS_LEFTX); r.ly = flip(axis(SDL_GAMEPAD_AXIS_LEFTY));
        r.rx = axis(SDL_GAMEPAD_AXIS_RIGHTX); r.ry = flip(axis(SDL_GAMEPAD_AXIS_RIGHTY));
        r.lt = uint8_t(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7);
        r.rt = uint8_t(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7);
    }
    // the keyboard: arrows move, Z / Space fire (A), X (B), C (X), V (Y), A / S the shoulders,
    // Q / W the triggers, Enter start, Escape back
    const bool* k = SDL_GetKeyboardState(nullptr);
    struct K { SDL_Scancode s; uint16_t x; };
    static const K kK[] = {{SDL_SCANCODE_UP, kXUp}, {SDL_SCANCODE_DOWN, kXDown}, {SDL_SCANCODE_LEFT, kXLeft}, {SDL_SCANCODE_RIGHT, kXRight},
        {SDL_SCANCODE_RETURN, kXStart}, {SDL_SCANCODE_ESCAPE, kXBack}, {SDL_SCANCODE_Z, kXA}, {SDL_SCANCODE_SPACE, kXA},
        {SDL_SCANCODE_X, kXB}, {SDL_SCANCODE_C, kXX}, {SDL_SCANCODE_V, kXY}, {SDL_SCANCODE_A, kXLB}, {SDL_SCANCODE_S, kXRB}};
    for (const K& e : kK)
        if (k[e.s]) r.buttons |= e.x;
    if (k[SDL_SCANCODE_Q]) r.lt = 255;
    if (k[SDL_SCANCODE_W]) r.rt = 255;
    return r;
}

void Input::rumble(bool on) {
    if (pad_) SDL_RumbleGamepad(pad_, on ? 0xFFFF : 0, on ? 0xFFFF : 0, on ? 1000 : 0);
}

}  // namespace platform
