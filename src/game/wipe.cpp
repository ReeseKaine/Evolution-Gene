#include "game/wipe.h"

namespace game {

namespace {
// 0x820255E0: the panels' corners (0x82185740: 64 words, and 64 more from 0x820256E0 for the alternative
// order; the alternative's 6th panel reads on into the next tables, as the original's)
constexpr int32_t kPanels[128] = {
    296, 281, 379, 198, 379, 199, 379, 174, 296, 367, 379, 284, 379, 285, 379, 260,
    296, 453, 379, 370, 379, 371, 379, 346, 296, 539, 379, 456, 379, 457, 379, 432,
    296, 625, 379, 542, 379, 543, 379, 518, 296, 711, 379, 628, 379, 629, 379, 604,
    296, 797, 379, 714, 379, 715, 379, 690, 296, 883, 379, 800, 379, 801, 379, 776,
    296, 625, 379, 542, 379, 543, 379, 518, 296, 539, 379, 456, 379, 457, 379, 432,
    296, 453, 379, 370, 379, 371, 379, 346, 296, 367, 379, 284, 379, 285, 379, 260,
    296, 281, 379, 198, 379, 199, 379, 174, 18, 26, 34, 42, 640, 54, 2, 1,
    97, 100, 1184, 100, 296, 0, 296, 720, 379, 0, 379, 720, 38, -22, 1, 0};
int32_t corner(int32_t k, bool alt) { return k >= 0 && k < 64 ? kPanels[(alt ? 64 : 0) + k] : 0; }   // 0x82185740
// 0x82025304: the pictures' places (x, y), from 0x82025334 down the list, or up from 0x82025354 for the
// alternative order (whose 6th reads the words before it, as the original's)
constexpr int32_t kPlaces[24] = {1, -2113776964, 16777216, -2113776984, 16777216, 399394, 859786581, 1668218880,
                                 1751477360, 828323121, 841904238, 1728053248, 379, 159, 379, 245,
                                 379, 331, 379, 417, 379, 503, 379, 589};
int32_t place(int32_t i) { return i >= 0 && i < 24 ? kPlaces[i] : 0; }
constexpr int32_t kLineX0 = 296, kLineX1 = 296, kGrey = 0x7F7F7F;   // 0x820257B0, 0x820257B8, 0x82025854
int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
}  // namespace

void Wipe::reset(int32_t panels) {
    for (uint32_t k = 0; k < 0x48; k++) m[k] = 0;
    set(kIndex, 0);
    set(kCount, panels);
    set(kFade, 0);
    set(kFadeSpeed, 8);
    m[kAlt] = get(kNext) == 0x14;
}

void Wipe::reset_closing(int32_t panels, int32_t scene) {
    for (int32_t i = 0; i < 6; i++) {
        m[on(i)] = 0;
        set(open(i), 0x18);
        set(slide(i), 0x53);
    }
    set(kIndex, panels - 1);
    set(kCount, panels);
    set(kFade, 0x1E);
    set(kFadeSpeed, -8);
    m[kAlt] = scene == 0x14;
}

void Wipe::start_close(int32_t next, int32_t panels, int32_t back, int32_t scene) {
    set(kPhase, 3);
    set(kAgain, 0);
    set(kSweep, 0x2D0);
    set(kSpeed, -0x3C);
    set(kNext, next);
    reset_closing(panels, scene);
    set(kBack, back);
}

void Wipe::start_close_open(int32_t next, int32_t panels, int32_t again, int32_t back, int32_t scene) {
    set(kClosePanels, panels);
    set(kPhase, 3);
    set(kAgain, 1);
    set(kSweep, 0x2D0);
    set(kSpeed, 0);
    set(kNext, next);
    set(kAgainCount, again);
    reset_closing(panels, scene);
    set(kBack, back);
}

void Wipe::start(int32_t next, int32_t panels) {
    set(kPhase, 0);
    set(kAgain, 0);
    set(kSweep, 0);
    set(kSpeed, 0x3C);
    set(kNext, next);
    reset(panels);
}

bool Wipe::update(int32_t frames, uint32_t pressed) {
    int32_t count = get(kCount);
    uint32_t phase = uint32_t(get(kPhase));   // (compared unsigned: a negative phase does nothing)
    auto mark = [&](int32_t i) { uint32_t o = on(i); if (o < kSize) m[o] = 1; };
    if (phase == 0u) {
        int32_t s = add(get(kSweep), get(kSpeed));
        set(kSweep, s);
        if (s < 0x2D1) {
            if (s < 0) { set(kSweep, 0); return true; }
        } else {
            set(kPhase, 1);
            set(kSweep, 0x2D0);
        }
    } else if (phase == 1u) {
        if (frames % 2 == 0) {
            int32_t i = get(kIndex);
            if (i < get(kCount)) { set(kIndex, add(i, 1)); mark(i); }
            else set(kIndex, 6);
        }
        for (int32_t j = 0; j < 6; j++) {
            if (!m[on(j)]) continue;
            int32_t a = add(get(slide(j)), 0x12);
            set(slide(j), a);
            if (a > 0x52) {
                set(slide(j), 0x53);
                int32_t b = add(get(open(j)), 0x12);
                set(open(j), b);
                if (b > 0x17) {
                    set(open(j), 0x18);
                    if (j == count - 1) set(kPhase, 3);
                }
            }
        }
    } else if (phase < 3u) {
        if (frames % 2 == 0) {
            int32_t i = get(kIndex);
            if (i < 0) set(kIndex, 0);
            else { set(kIndex, sub(i, 1)); mark(i); }
        }
        int32_t again = get(kAgain), again_n = get(kAgainCount);
        for (int32_t j = 0; j < 6; j++) {
            if (!m[on(j)]) continue;
            int32_t b = sub(get(open(j)), 0x12);
            set(open(j), b);
            if (b < 0) {
                set(open(j), 0);
                int32_t a = sub(get(slide(j)), 0x12);
                set(slide(j), a);
                if (a < 0) {
                    set(slide(j), 0);
                    if (j == 0) {
                        if (again != 0) reset(again_n);
                        set(kPhase, again != 0);
                    }
                }
            }
        }
    } else if (phase == 3u) {
        int32_t f = add(get(kFade), get(kFadeSpeed));
        set(kFade, f);
        if (f > 0x1E) { set(kFade, 0x1E); return true; }
        if (f < 0) { set(kPhase, 2); set(kFade, 0); }
    }
    return (pressed & 0x10) != 0 || (pressed & 0x20) != 0;
}

void Wipe::draw(DrawList& d) const {
    d.line(kLineX0, sub(0x2D0, get(kSweep)), kLineX1, 0x2D0, 0xA00, kGrey, 0, 1);
    int32_t count = get(kCount);
    bool alt = m[kAlt] != 0;
    for (int32_t i = 0, k = 1; i < count; i++, k += 8) {
        int32_t a = get(slide(i)), b = get(open(i));
        d.line(corner(k - 1, alt), corner(k, alt), add(corner(k - 1, alt), a), sub(corner(k, alt), a), 0xA00, kGrey, 0, 1);
        d.line(corner(k + 3, alt), corner(k + 4, alt), corner(k + 5, alt), sub(corner(k + 4, alt), b), 0xA00, kGrey, 0, 1);
    }
    int32_t fade = get(kFade);
    for (int32_t i = 0; i < count; i++) {
        int32_t x = alt ? place(20 - 2 * i) : place(12 + 2 * i), y = alt ? place(21 - 2 * i) : place(13 + 2 * i);
        d.sprite(2, {3, 367, 367, 397, 397, x, y}, {1024, fade, fade, 0, 0, 2}, 0);
    }
}

}  // namespace game
