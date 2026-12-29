// The game's pad words, as the original's pad layer makes them from XInput (0x82473AF0 polls,
// 0x82473368 maps the buttons through the table 0x8208CD78, 0x82473618 makes held / pressed /
// released / auto-repeat). No SDL here: the bench checks it against the original.
#pragma once
#include <cstdint>

namespace platform {

// the game's button bits (0x8208CD78)
enum : uint32_t {
    kPadUp = 0x1, kPadDown = 0x2, kPadLeft = 0x4, kPadRight = 0x8,
    kPadA = 0x10, kPadB = 0x20, kPadX = 0x40, kPadY = 0x80,
    kPadLB = 0x100, kPadRB = 0x200, kPadLT = 0x400, kPadRT = 0x800,
    kPadL3 = 0x1000, kPadR3 = 0x2000, kPadStart = 0x4000, kPadBack = 0x10000,
};

// one pad as the game sees it (the 0x68-byte record of 0x82473618)
struct PadState {
    bool connected = false;            // +4
    uint32_t held = 0;                 // +8
    uint32_t pressed = 0;              // +0xC this frame
    uint32_t released = 0;             // +0x10
    uint32_t repeat = 0;               // +0x14 pressed, then again every period while held
    float lx = 0, ly = 0, rx = 0, ry = 0;   // +0x5C.. -1..1, up is positive (XInput's way)
};

// XInput's numbers, as the original gets them (0x82473A40 makes the stick floats)
struct RawPad {
    bool connected = false;
    uint16_t buttons = 0;              // XINPUT_GAMEPAD_* bits
    uint8_t lt = 0, rt = 0;
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
};

float stick_float(int16_t v, int16_t dead);   // 0x82473A40
// 0x82473368: the game's button word; stick_dpad = the pad object's +0x1AC (the left stick moves the d-pad too)
uint32_t pad_word(const RawPad& r, bool stick_dpad);

// 0x82473618's per-pad step, with its auto-repeat counters (17 of them, one per bit)
class PadTracker {
public:
    void set_repeat(int32_t wait, int32_t period) { wait_ = wait, period_ = period; }   // 0x824737E8
    void step(const RawPad& r, bool stick_dpad, PadState& out);
private:
    int32_t count_[17] = {};
    int32_t wait_ = 0, period_ = 1;
};

}  // namespace platform
