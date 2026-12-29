#include "platform/pad.h"

namespace platform {

namespace {
// XInput's bits
enum : uint16_t {
    kXUp = 0x1, kXDown = 0x2, kXLeft = 0x4, kXRight = 0x8, kXStart = 0x10, kXBack = 0x20, kXL3 = 0x40, kXR3 = 0x80,
    kXLB = 0x100, kXRB = 0x200, kXA = 0x1000, kXB = 0x2000, kXX = 0x4000, kXY = 0x8000,
};
struct Map { uint16_t x; uint32_t game; };
// 0x8208CD78
const Map kMap[14] = {{0x1, 0x1}, {0x2, 0x2}, {0x4, 0x4}, {0x8, 0x8}, {0x10, 0x4000}, {0x100, 0x100}, {0x200, 0x200},
                      {0x40, 0x1000}, {0x80, 0x2000}, {0x1000, 0x10}, {0x2000, 0x20}, {0x4000, 0x40}, {0x8000, 0x80}, {0x20, 0x10000}};
constexpr int16_t kDeadLeft = 7849, kDeadRight = 8689;   // 0x8256350C, 0x82563510 (XInput's own)
}  // namespace

float stick_float(int16_t v, int16_t dead) {
    int32_t x = v, d = dead;
    float f;
    if (d < x) {
        f = float(int64_t(x - d));
    } else {
        if (-d <= x) return 0.0f;
        f = float(int64_t(d + x)) + 1.0f;
    }
    return f / (32767.0f - float(int64_t(d)));
}

uint32_t pad_word(const RawPad& r, bool stick_dpad) {
    uint32_t w = 0;
    for (const Map& m : kMap)
        if (r.buttons & m.x) w |= m.game;
    if (stick_dpad) {
        float x = stick_float(r.lx, kDeadLeft), y = stick_float(r.ly, kDeadLeft);
        if (x < -0.6f) w |= 4; else if (x > 0.6f) w |= 8;
        if (y < -0.6f) w |= 2; else if (y > 0.6f) w |= 1;
    }
    if (r.lt > 160) w |= 0x400;
    if (r.rt > 160) w |= 0x800;
    return w;
}

void PadTracker::step(const RawPad& r, bool stick_dpad, PadState& o) {
    o.connected = r.connected;
    uint32_t w = pad_word(r, stick_dpad), was = o.held;
    o.repeat = 0;
    o.held = w;
    o.pressed = w & ~was;
    o.released = was & ~w;
    for (int k = 0; k < 17; k++) {
        uint32_t bit = 1u << k;
        if (!(bit & w)) { count_[k] = 0; continue; }
        if (count_[k] < wait_) o.repeat |= o.pressed & bit;
        else if (period_ != 0 && (count_[k] - wait_) % period_ == 0) o.repeat |= bit;
        count_[k] += 1;
    }
    o.lx = stick_float(r.lx, kDeadLeft);
    o.ly = stick_float(r.ly, kDeadLeft);
    o.rx = stick_float(r.rx, kDeadRight);
    o.ry = stick_float(r.ry, kDeadRight);
}

}  // namespace platform
