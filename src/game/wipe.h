// The menus' wipe (scene 0x29): a line sweeps down, then up to 6 panels slide out one by one, a picture
// fades in on each, and the scene goes on to the next one. Started by 0x82183D60 (next scene, panels),
// run by 0x82183E88, drawn by 0x82183978. A button (A or B) skips it.
//
// The state is the original's block of globals 0x82569D38..0x82569DAF, kept as its big-endian image:
// the panels are written by index, and the index can run one past the 6 (into the next scene's word).
#pragma once
#include "game/draw.h"
#include <cstdint>

namespace game {

struct Wipe {
    static constexpr uint32_t kBase = 0x82569D38, kSize = 0x7C;
    uint8_t m[kSize] = {};

    int32_t get(uint32_t off) const { return int32_t(uint32_t(m[off]) << 24 | uint32_t(m[off + 1]) << 16 | uint32_t(m[off + 2]) << 8 | m[off + 3]); }
    void set(uint32_t off, int32_t v) { for (int k = 0; k < 4; k++) m[off + uint32_t(k)] = uint8_t(uint32_t(v) >> (24 - 8 * k)); }
    // the panels: {byte on, int slide (+4), int open (+8)}, 12 bytes each
    static constexpr uint32_t on(int32_t i) { return uint32_t(i) * 12; }
    static constexpr uint32_t slide(int32_t i) { return uint32_t(i) * 12 + 4; }
    static constexpr uint32_t open(int32_t i) { return uint32_t(i) * 12 + 8; }
    static constexpr uint32_t kNext = 0x48, kBack = 0x4C, kPhase = 0x50, kSweep = 0x54, kSpeed = 0x58, kIndex = 0x5C,
                              kCount = 0x60, kFade = 0x64, kFadeSpeed = 0x68, kAlt = 0x6C, kAgain = 0x70, kAgainCount = 0x74,
                              kClosePanels = 0x78;

    void start(int32_t next, int32_t panels);   // 0x82183D60
    void reset(int32_t panels);                 // 0x82183BD8
    // 0x82183C60: the panels all out, to close; scene = the game's scene now (0x8256D7D8)
    void reset_closing(int32_t panels, int32_t scene);
    // 0x82183DA0: close the current panels, then go to next; back -> +0x4C
    void start_close(int32_t next, int32_t panels, int32_t back, int32_t scene);
    // 0x82183E18: close the current panels, open the next menu's (again panels), then go to next
    void start_close_open(int32_t next, int32_t panels, int32_t again, int32_t back, int32_t scene);
    // 0x82183E88: frames = the scene's frame count; pressed = the pad's pressed word. True when the
    // scene should change (0x82183CE0, which the caller does).
    bool update(int32_t frames, uint32_t pressed);
    void draw(DrawList& d) const;               // 0x82183978
};

}  // namespace game
