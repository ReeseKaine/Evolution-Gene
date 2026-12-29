#include "game/stage.h"
#include "core/intmath.h"
#include "core/trig.h"

namespace game {

using core::add;
using core::mul;

namespace {

int32_t arg(const uint16_t* cmd, int i) { return int16_t(cmd[2 + i]); }

void reset_a(Stage& s) {
    for (int k = 0; k < 28; k++) {
        s.frame_a[k].b = 0;
        s.frame_a[k].d = 240;
        s.frame_a_speed[k] = 0;
    }
}

void reset_b(Stage& s) {
    for (int k = 0; k < 28; k++) {
        s.frame_b[k].a = 0;
        s.frame_b[k].c = 427;
        s.frame_b_speed[k] = 0;
    }
}

// frame b: pieces from both sides, stepping in by k/4
void pattern_b_sides(Stage& s) {
    for (int k = 0; k < 28; k++) {
        bool odd_pair = (k >> 1) & 1;
        int32_t q = k >> 2, d;
        FramePiece& p = s.frame_b[k];
        if (!(k & 1)) {
            p.a = 0;
            p.c = 106;
            p.b = 120 - (odd_pair ? -64 : 64) * q;
            d = odd_pair ? -24 : 24;
        } else {
            p.a = 318;
            p.c = 427;
            p.b = 120 - (odd_pair ? -24 : 24) * q;
            d = odd_pair ? -64 : 64;
        }
        p.d = 120 - d * q;
    }
}

// frame a: the same idea across
void pattern_a_sides(Stage& s) {
    for (int k = 0; k < 28; k++) {
        bool odd_pair = (k >> 1) & 1;
        int32_t q = k >> 2, d;
        FramePiece& p = s.frame_a[k];
        if (!(k & 1)) {
            p.b = 0;
            p.d = 60;
            p.a = 213 - (odd_pair ? -85 : 85) * q;
            d = odd_pair ? -28 : 28;
        } else {
            p.b = 180;
            p.d = 240;
            p.a = 213 - (odd_pair ? -28 : 28) * q;
            d = odd_pair ? -85 : 85;
        }
        p.c = 213 - d * q;
    }
}

void pattern_a_middle(Stage& s) {
    for (int k = 0; k < 28; k++) {
        bool odd_pair = (k >> 1) & 1;
        int32_t q = k >> 2;
        FramePiece& p = s.frame_a[k];
        p.b = 180;
        p.d = 240;
        p.a = 213 - (odd_pair ? -28 : 28) * q;
        p.c = 213 - (odd_pair ? -85 : 85) * q;
    }
}

// frame b: 12 pieces round a circle of radius 200
void pattern_b_circle(Stage& s) {
    for (int i = 0, k = 0; i < 1536; i += 128, k++) {
        int32_t angle = i / 12;
        FramePiece& p = s.frame_b[k];
        p.a = (core::icos(angle) * 200) >> 8;
        p.b = (core::isin(angle) * 200) >> 8;
        p.c = (core::icos(angle) * -200) >> 8;
        p.d = (core::isin(angle) * -200) >> 8;
        s.frame_b_speed[k] = angle;
    }
}

// move each piece in use by speed/3 per 30th of a second; a piece leaving [0, bound] stops,
// one in use speeds up (by 1 away from 0 when signed, else by +1)
void move(Stage& s, bool across, int32_t bound, bool sign) {
    for (int k = 0; k < 28; k++) {
        int32_t& v = across ? s.frame_a_speed[k] : s.frame_b_speed[k];
        FramePiece& p = across ? s.frame_a[k] : s.frame_b[k];
        int32_t& x1 = across ? p.a : p.b;
        int32_t& x2 = across ? p.c : p.d;
        int32_t r = mul(s.world->frame_rate(), 30);
        x1 = add(core::div(mul(v / 3, 30), r), x1);
        r = mul(s.world->frame_rate(), 30);
        x2 = add(core::div(mul(v / 3, 30), r), x2);
        if (x1 < 0 || x1 > bound) v = 0;
        else if (v != 0) v = add(v, sign ? (v < 1 ? -1 : 1) : 1);
    }
}

// advance the timer; true when it wraps to 0 (period = per_30 frames at 30 fps)
bool tick(Stage& s, int32_t per_30) {
    int32_t period = core::div(mul(s.world->frame_rate(), per_30), 30);
    s.frame_timer = core::rem(add(s.frame_timer, 1), period);
    return s.frame_timer == 0;
}

// start up to two new pieces (the first two not in use); value/speed per piece j = 0, 1
void spawn(Stage& s, bool across, int32_t v0, int32_t v1, int32_t sp0, int32_t sp1) {
    int i = 0;
    for (int j = 0; j < 2; j++)
        for (; i < 28; i++) {
            int32_t& sp = across ? s.frame_a_speed[i] : s.frame_b_speed[i];
            if (sp != 0) continue;
            FramePiece& p = across ? s.frame_a[i] : s.frame_b[i];
            int32_t v = j ? v1 : v0;
            if (across) p.a = p.c = v;
            else p.b = p.d = v;
            sp = j ? sp1 : sp0;
            break;
        }
}

}  // namespace

void Stage::frame_step() {
    switch (frame_mode) {
    case 0: case 8: case 2: case 10:
        move(*this, true, 427, true);
        if (tick(*this, 120)) spawn(*this, true, 318, 106, 1, -1);
        break;
    case 1: case 9: case 5: case 13:
        move(*this, false, 240, false);
        if (tick(*this, 120)) spawn(*this, false, 180, 180, 1, 1);
        break;
    case 3: case 11:
        move(*this, false, 240, true);
        if (tick(*this, 120)) spawn(*this, false, 180, 60, 1, -1);
        break;
    case 4: case 12: {
        bool wrap = tick(*this, 300);
        for (int k = 0; k < 28; k++)
            frame_b_speed[k] = frame_b_speed[k] < 1 ? 0 : add(frame_b_speed[k], 4) % 854;
        if (wrap)
            for (int k = 0; k < 28; k++)
                if (frame_b_speed[k] == 0) {
                    frame_b_speed[k] = 2;
                    break;
                }
        break;
    }
    case 6: case 14:
        tick(*this, 120);
        break;
    case 7: case 15:   // 12 pieces turning round a circle of radius 240
        for (int k = 0; k < 12; k++) {
            int32_t r = mul(world->frame_rate(), 30);
            int32_t a = add(core::div(60, r), frame_b_speed[k]) & 0xFF;
            frame_b_speed[k] = a;
            FramePiece& p = frame_b[k];
            p.a = (core::icos(a) * 240) >> 8;
            p.b = (core::isin(a) * 240) >> 8;
            p.c = -p.a;
            p.d = -p.b;
        }
        break;
    default:
        break;
    }
}

void Stage::frame_shape(int32_t mode) {
    frame_mode = mode;
    switch (mode) {
    case 0: case 8: reset_a(*this); break;
    case 1: case 9: reset_b(*this); break;
    case 2: case 10: reset_a(*this); pattern_b_sides(*this); break;
    case 3: case 11: reset_b(*this); pattern_a_sides(*this); break;
    case 4: case 12: for (auto& v : frame_b_speed) v = 0; break;
    case 5: case 13: reset_b(*this); pattern_a_middle(*this); break;
    case 7: case 15: pattern_b_circle(*this); break;
    default: break;
    }
    for (int i = 0; i < 50; i++) frame_step();
}

void Stage::wave(int32_t kind, int32_t a, int32_t b) {
    wave_a[kind] = core::div(mul(a, 30), mul(world->frame_rate(), 30));
    wave_b[kind] = core::div(mul(b, 30), mul(world->frame_rate(), 30));
}

void Stage::special_command(int32_t code, const uint16_t* args) {
    Visualizer& v = world->visualizer();
    int32_t a0 = int16_t(args[0]);
    switch (code) {
    case 200: v.f_08 = 1; break;
    case 201: v.f_08 = 2; break;
    case 202: v.f_0c = 1; break;
    case 203: v.f_0c = 2; break;
    case 204: v.f_24 = a0; v.f_28 = 0; v.f_2c = 0; v.f_30 = 1; break;
    case 205: v.range_lo = a0; v.range_hi = int16_t(args[1]); v.picked = v.pick(*world); break;
    case 206: world->visualizer_pattern_guess(a0); break;
    default: break;
    }
}

void Stage::command(const uint16_t* cmd) {
    uint32_t code = cmd[1];
    if (code > 206) return;
    if (code >= 200) {
        special_command(int32_t(code), cmd + 2);
        return;
    }
    if (code >= 0x79 && code <= 0x7F) { frame_shape(int32_t(code - 0x79)); return; }        // 0-6
    if (code >= 0x84 && code <= 0x8C) { frame_shape(int32_t(code - 0x84 + 7)); return; }    // 7-15
    switch (code) {
    case 0x6E: case 0x6F: case 0x70:
        wave(int32_t(code - 0x6E), arg(cmd, 0), arg(cmd, 1));
        break;
    case 0x76:
        f_924 = 0;
        break;
    case 0x78: {
        int32_t n = stage_number;
        if (n < 31 || n == 9999 || (n >= 76 && n <= 175)) {
            saved_clock = clock;
            saved_command = next_command;
        }
        f_920 = 0;
        f_91c = arg(cmd, 0);
        world->sound_stop_guess();
        world->sound_reset_guess();
        f_000 = -1;
        world->sound_play(26, 213, 120, 0);
        break;
    }
    case 0x80:
        frame_color_b = int32_t((uint32_t(arg(cmd, 3)) * 256 + uint32_t(arg(cmd, 4))) * 256 + uint32_t(arg(cmd, 5)));
        frame_color_a = int32_t((uint32_t(arg(cmd, 0)) * 256 + uint32_t(arg(cmd, 1))) * 256 + uint32_t(arg(cmd, 2)));
        break;
    case 0x8D:
        frame_color_a = 0;
        frame_color_b = 0;
        break;
    case 0x8E:   // jump: continue the script at command arg0, with the clock at time arg1
        next_command = arg(cmd, 0);
        clock = core::div(mul(mul(arg(cmd, 1), world->frame_rate()), 30), 30);
        break;
    default:
        break;
    }
}

}  // namespace game
