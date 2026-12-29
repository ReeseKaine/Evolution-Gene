// The 1978 invaders (game/classic.h).
#include "game/classic.h"
#include "core/intmath.h"
#include "core/trig.h"
#include "game/hit_tables.h"

namespace game {

namespace {
using core::add;
using core::mul;
using K = ClassicGuess;

// the tables (0x8202A150..): ship 0's shot cap and ship 3's lock count by level, the shots' reaches
// (ship 0 by kind 0x8202A188, ship 5 0x8202A230), ship 5's caps 0x8202A1D8, the invaders' boxes by row
// kind 0x8202A290 (left, up, right, down)
int32_t tab(uint32_t a, int32_t i) { return hit_tables::at(a + 4 * uint32_t(i)); }

// a group and a vector element, or a spare (the original reads whatever is there)
EnemyGroup g_spare;
std::vector<int32_t> g_spare_v(64);
EnemyGroup& group(EnemyGroups& gs, int32_t i) { return i >= 0 && i < kGroupCount ? gs[size_t(i)] : g_spare; }
EnemyGroup& group(AttachedGroups& gs, int32_t i) { return i >= 0 && i < kAttachedCount ? gs[size_t(i)] : g_spare; }
int32_t& el(std::vector<int32_t>& v, int32_t i) { return i >= 0 && size_t(i) < v.size() ? v[size_t(i)] : g_spare_v[0]; }

EnemyGroup& invaders(K& k, EnemyContext& c) { return group(*c.groups, k.w[K::kGroup]); }
EnemyGroup& bombs(K& k, EnemyContext& c) { return group(*c.attached, k.w[K::kBombGroup]); }
EnemyGroup& ufo(K& k, EnemyContext& c) { return group(*c.groups, k.w[K::kUfoGroup]); }

int32_t rate(EnemyContext& c) { return c.world->frame_rate(); }
int32_t frames(EnemyContext& c, int32_t n) { return core::div(mul(rate(c), n), 30); }   // rate * n / 30
// 60 / (rate * 900 / (rate * 30)), each at least 1: the steps a 30 frames a second step takes
int32_t per_step(EnemyContext& c) {
    int32_t r = mul(rate(c), 30);
    int32_t a = core::div(mul(r, 30), r);
    if (a < 1) a = 1;
    int32_t s = core::div(60, a);
    return s < 1 ? 1 : s;
}
// once every rate * 30 / 30 frames
bool on_beat(EnemyContext& c, int32_t frames) { return core::rem(frames, core::div(mul(rate(c), 30), 30)) == 0; }

void se_centre(EnemyContext& c, int32_t id) { if (id != -1) c.world->se_play(id, 0xD5, 0x78, 0); }   // 0x821B8F58
void se_at(EnemyContext& c, int32_t id, int32_t x, int32_t y) { if (id != -1) c.world->se_play(id, x, y, 0); }   // 0x821B8F88
void se_stop(EnemyContext& c, int32_t id) { c.world->se_stop_guess(id); }   // 0x821B9008

// the row kind of invader i (0 the top two rows' 10 points ... 2 the bottom two): the box table's row
int32_t row_kind(int32_t i) { return i < 22 ? 2 : i > 43 ? 0 : 1; }

bool box_hit(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t ix, int32_t iy, int32_t t) {
    uint32_t a = 0x8202A290u + 16u * uint32_t(t);
    return core::boxes_overlap(x0, y0, x1, y1, add(ix, -tab(a, 0)), add(iy, -tab(a, 1)), add(ix, tab(a, 2)), add(iy, tab(a, 3)));
}
// a segment against invader i's box edges (bottom, top, left, right)
bool seg_hit_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t ix, int32_t iy, int32_t t) {
    uint32_t a = 0x8202A290u + 16u * uint32_t(t);
    int32_t l = add(ix, -tab(a, 0)), u = add(iy, -tab(a, 1)), r = add(ix, tab(a, 2)), b = add(iy, tab(a, 3));
    return core::segments_cross(x0, y0, x1, y1, l, b, r, b) || core::segments_cross(x0, y0, x1, y1, l, u, r, u) ||
           core::segments_cross(x0, y0, x1, y1, l, u, l, b) || core::segments_cross(x0, y0, x1, y1, r, u, r, b);
}
// the same with fixed reaches (a bomb: 0x100 / 0x300; the UFO: 0x800, 0x400, 0x700, 0x300)
bool seg_hit(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t l, int32_t u, int32_t r, int32_t b) {
    return core::segments_cross(x0, y0, x1, y1, l, b, r, b) || core::segments_cross(x0, y0, x1, y1, l, u, r, u) ||
           core::segments_cross(x0, y0, x1, y1, l, u, l, b) || core::segments_cross(x0, y0, x1, y1, r, u, r, b);
}

// a bomb shot in the air: every free blast slot shows it
void blast(K& k, EnemyContext& c, int32_t x, int32_t y) {
    for (int32_t t = 0; t < 3; t++)
        if (k.w[K::kBlastTimer + t] == 0) {
            k.w[K::kBlastXY + 2 * t] = x >> 8;
            k.w[K::kBlastXY + 2 * t + 1] = y >> 8;
            k.w[K::kBlastTimer + t] = frames(c, 0x3C);
        }
}
void bomb_gone(K& k, EnemyGroup& b, int32_t s) {
    el(b.f_cc, s) = -1;
    k.w[K::kBombs] = add(k.w[K::kBombs], 1);
}
// a hit on invader i: 99 when invincible (+0x22C); else one off, and at 0 it explodes
bool hit_invader(K& k, EnemyContext& c, EnemyGroup& g, int32_t i) {
    if (c.player->f_22c == 1) {
        el(g.hp, i) = 99;
        return false;
    }
    int32_t old = el(g.hp, i);
    el(g.hp, i) = add(old, -1);
    if (old != 1) return false;
    k.w[K::kState + i] = 2;
    k.w[K::kExploding] = 1;
    k.w[K::kLeft] = add(k.w[K::kLeft], -1);
    return true;
}
void ufo_down(K& k, EnemyContext& c) {
    k.w[K::kUfo] = 0xF;
    el(ufo(k, c).hp, 0) = 0;
}
// a counter one up, at most the table's
void bump(int32_t& v, int32_t cap) { v = add(v, 1) < cap ? add(v, 1) : cap; }

// a new UFO from the side the shots' count says (0x821B4AB8, twice)
void ufo_start(K& k, EnemyContext& c) {
    for (int32_t i = 0; i < kGroupCount; i++)
        if ((*c.groups)[size_t(i)].type == -1) {
            k.w[K::kUfoGroup] = i;
            (*c.groups)[size_t(i)].init_many(1, 1);
            break;
        }
    EnemyGroup& u = ufo(k, c);
    if ((c.locks->fired_11bc & 1) == 0) {
        el(u.x, 0) = -0xC00;
        k.w[K::kUfoSpeed] = 0x200;
    } else {
        el(u.x, 0) = 0xFC00;
        k.w[K::kUfoSpeed] = -0x200;
    }
    el(u.y, 0) = 0x2D00;
    el(u.hp, 0) = 1;
    el(u.f_98, 0) = 0;
    k.w[K::kUfo] = 0x10;
    k.w[K::kUfoTimer] = frames(c, 0x5A);
    se_at(c, 0x6D, el(u.x, 0) >> 8, el(u.y, 0) >> 8);
}
}  // namespace

void classic_reset(K& k, EnemyContext& c) {
    k.w[K::kGroup] = -1;
    k.w[K::kBombGroup] = -1;
    k.w[K::kUfoGroup] = -1;
    k.set_flag(0);
    for (int32_t i = 0; i < kGroupCount; i++)
        if ((*c.groups)[size_t(i)].type == -1) {
            k.w[K::kGroup] = i;
            (*c.groups)[size_t(i)].init_many(0, 0x37);
            break;
        }
    for (int32_t i = 0; i < kAttachedCount; i++)
        if ((*c.attached)[size_t(i)].type == -1) {
            k.w[K::kBombGroup] = i;
            (*c.attached)[size_t(i)].init_many(0, 3);
            break;
        }
    EnemyGroup& g = invaders(k, c);
    for (int32_t i = 0; i < 0x37; i++) {
        el(g.x, i) = add(mul(i % 11, 0x1000), 0x2800);
        el(g.y, i) = add(mul(i / 11, -0x1000), 0x7C00);
        k.w[K::kState + i] = 4;
        el(g.hp, i) = i < 0x16 ? 0x14 : i < 0x2C ? 0xF : 10;
        el(g.f_98, i) = 0;
    }
    k.w[K::kDir] = -1;
    k.w[K::kNextDir] = 0;
    k.w[K::kNext] = 0;
    k.w[K::kStep] = 0;
    k.w[K::kExploding] = 0;
    k.w[K::kLeft] = 0x37;
    for (int32_t s = 0; s < 3; s++) {
        el(bombs(k, c).f_cc, s) = -1;
        k.w[K::kBombTimer + s] = frames(c, 0x5A);
    }
    k.w[K::kBombWait] = add(rand_below(*c.world, 0x5B), 10);
    k.w[K::kBombs] = 3;
    for (int32_t s = 0; s < 3; s++) {
        k.w[K::kDentTimer + s] = 0;
        k.w[K::kBlastTimer + s] = 0;
    }
    k.w[K::kUfo] = -1;
    k.w[K::kUfoTimer] = -1;
    k.ground.fill(0);
    PlayerGuess& p = *c.player;
    if (p.rules_21c != 7) return;
    // the classic opening: one invader in the middle, its row by the difficulty (+0x220)
    for (int32_t i = 0; i < 0x37; i++) {
        el(g.x, i) = 0x7800;
        el(g.y, i) = 0x3C00;
        bool shown = false;
        if (i == 0) {
            if (p.difficulty_guess == 0) {
                k.w[K::kState] = 0;
                el(g.hp, 0) = 0x14;
                k.w[K::kNext] = 0;
                shown = true;
            }
        } else if (i == 0x16) {
            if (p.difficulty_guess == 1) {
                k.w[K::kState + 0x16] = 0;
                el(g.hp, 0x16) = 0xF;
                k.w[K::kNext] = 0x16;
                shown = true;
            }
        } else if (i == 0x2C) {
            int32_t d = p.difficulty_guess;
            if (d == 2 || d == 3 || d == 4) {
                k.w[K::kState + 0x2C] = 0;
                el(g.hp, 0x2C) = d == 4 ? 0x14 : 10;
                k.w[K::kNext] = 0x2C;
                shown = true;
            }
        }
        if (!shown) el(g.hp, i) = 0;
        el(g.f_98, i) = 0;
    }
    k.w[K::kDir] = 0;
    k.w[K::kLeft] = 1;
}

void classic_march(K& k, EnemyContext& c, const ClassicStage& st) {
    PlayerGuess& p = *c.player;
    int32_t alive = 0;
    bool ufo_free = false;   // the UFO's run is over: its timer starts again and its group goes
    if (k.w[K::kUfo] == 0x10) {   // the UFO flies
        k.w[K::kUfoTimer] = add(k.w[K::kUfoTimer], -per_step(c));
        if (k.w[K::kUfoTimer] < 0) {
            EnemyGroup& u = ufo(k, c);
            el(u.x, 0) = add(el(u.x, 0), k.w[K::kUfoSpeed]);
            int32_t v = k.w[K::kUfoSpeed], x = el(u.x, 0);
            if ((v > 0 && x >= 0xFC00) || (v < 0 && x <= -0xC00)) {
                k.w[K::kUfo] = -1;
                se_stop(c, 0x6D);
                ufo_free = true;
            } else {
                k.w[K::kUfoTimer] = frames(c, 0x5A);
            }
        }
    } else if (k.w[K::kUfo] < 0) {   // waiting
        if (k.w[K::kUfoTimer] > 0) {
            k.w[K::kUfoTimer] = add(k.w[K::kUfoTimer], -per_step(c));
            if (k.w[K::kUfoTimer] < 0) ufo_start(k, c);
        }
    } else {   // exploding
        if (on_beat(c, st.frames_938)) k.w[K::kUfo] = add(k.w[K::kUfo], -1);
        if (k.w[K::kUfo] == -1) ufo_free = true;
    }
    if (ufo_free) {
        k.w[K::kUfoTimer] = frames(c, 27000);
        if (p.mode_04 == 3) release_group_locks(c, ufo(k, c));
        free_enemy_group(c, ufo(k, c));
    }

    if (k.w[K::kExploding] != 0) {   // the explosions run on; the march waits
        k.w[K::kExploding] = 0;
        for (int32_t i = 0; i < 0x37; i++) {
            int32_t& s = k.w[K::kState + i];
            k.w[K::kExploding] = (k.w[K::kExploding] != 0 || s == 2) ? 1 : 0;
            if ((s == 2 || s == 3) && on_beat(c, st.frames_938)) s = add(s, 1);
        }
        return;
    }
    if (k.w[K::kDir] != -1) {
        for (int32_t i = 0; i < 0x37; i++) {
            int32_t& s = k.w[K::kState + i];
            if (s < 2) alive++;
            else if (s < 4) {
                if (on_beat(c, st.frames_938)) s = add(s, 1);
            } else if (i == 0x36 && alive == 0) {   // all gone
                p.f_1e4 = 1;
                bgm_fade_ms(c, 500);
                return;
            }
        }
    }
    int32_t n;   // 60 / a + 1 (at least 1)
    {
        int32_t r = mul(rate(c), 30);
        int32_t a = core::div(mul(r, 30), r);
        if (a < 1) a = 1;
        n = add(core::div(60, a), 1);
        if (n < 1) n = 1;
    }
    EnemyGroup& g = invaders(k, c);
    do {
        if (on_beat(c, st.frames_938)) {
            bool moved = false;
            do {
                int32_t d = k.w[K::kDir], idx = k.w[K::kNext], u = idx;
                if (d == 3) u = add(add(mul(idx / 11, 11), -add(idx, -mul(idx / 11, 11))), 10);   // right to left
                if (d == -1) {
                    k.w[K::kState + u] = 0;
                    moved = true;
                } else if (k.w[K::kState + u] < 2) {
                    bool rules7_check = false;
                    if (d == 0) {
                        el(g.x, u) = add(el(g.x, u), p.rules_21c == 7 ? 0x600 : 0x200);
                        if (el(g.x, u) >= 0xD600) k.w[K::kNextDir] = 1;
                    } else if (d == 1) {
                        el(g.y, u) = add(el(g.y, u), 0x800);
                        k.w[K::kNextDir] = 2;
                        if (p.rules_21c == 0) {
                            if (k.w[K::kUfoTimer] < 0 && k.w[K::kUfo] == -1) ufo_start(k, c);
                        } else {
                            rules7_check = true;
                        }
                    } else if (d == 2) {
                        el(g.x, u) = add(el(g.x, u), p.rules_21c == 7 ? -0x400 : -0x200);
                        if (el(g.x, u) <= 0x1800) k.w[K::kNextDir] = 3;
                    } else if (d == 3) {
                        el(g.y, u) = add(el(g.y, u), 0x800);
                        k.w[K::kNextDir] = 0;
                        rules7_check = true;
                    }
                    if (rules7_check && p.rules_21c == 7 && p.pos_y_guess <= el(g.y, u)) {   // it reached the ship's row
                        se_centre(c, 0x65);
                        p.f_30 = 2;
                        p.f_1e4 = 2;
                        p.death_120 = frames(c, 900);
                        se_stop(c, 0x6B);
                    }
                    k.w[K::kState + u] ^= 1;
                    moved = true;
                }
                int32_t nx = add(k.w[K::kNext], 1);
                k.w[K::kNext] = add(nx, -mul(nx / 0x37, 0x37));
                if (k.w[K::kNext] == 0) {   // a round done
                    k.w[K::kDir] = k.w[K::kNextDir];
                    if (p.rules_21c == 7) {
                        if (k.flag() == 0) {
                            se_centre(c, 0x6B);
                            k.set_flag(1);
                        }
                    } else {
                        se_stop(c, int32_t((uint32_t(k.w[K::kStep]) + 1) & 3));
                        se_centre(c, add(k.w[K::kStep], 0x66));
                    }
                    k.w[K::kStep] = int32_t((uint32_t(k.w[K::kStep]) + 1) & 3);
                    break;
                }
            } while (!moved);
        }
        n = add(n, -1);
    } while (n > 0 && k.w[K::kNext] != 0);
}

void classic_bombs_fall(K& k, EnemyContext& c) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    for (int32_t s = 0; s < 3; s++) {
        if (k.w[K::kDentTimer + s] != 0) k.w[K::kDentTimer + s] = add(k.w[K::kDentTimer + s], -1);
        if (k.w[K::kBlastTimer + s] != 0) k.w[K::kBlastTimer + s] = add(k.w[K::kBlastTimer + s], -1);
        EnemyGroup& b = bombs(k, c);
        if (el(b.f_cc, s) == -1) continue;
        if (p.mode_04 == 4) {   // ship 4 holds it
            bool held = false;
            for (int32_t l = 0; l < 2 && !held; l++) {
                int32_t st = *lk.word(0x648 + 4 * uint32_t(l));
                if (st > 4 && st < 10)
                    for (int32_t j = 0; j < 20; j++)
                        if (*lk.word(0x7EC + 4 * uint32_t(20 * l + j)) == k.w[K::kBombGroup] && *lk.word(0x88C + 4 * uint32_t(20 * l + j)) == s) {
                            held = true;
                            break;
                        }
            }
            if (held) continue;
        }
        k.w[K::kBombTimer + s] = add(k.w[K::kBombTimer + s], -per_step(c));
        if (k.w[K::kBombTimer + s] >= 0) continue;
        el(b.y, s) = add(el(b.y, s), 0x400);
        el(b.f_cc, s) = core::rem(add(el(b.f_cc, s), 1), 3);
        k.w[K::kBombTimer + s] = frames(c, 0x5A);
        if (el(b.y, s) > 0xE2FF) {   // the ground
            int32_t v = add(el(b.x, s) >> 8, -0x18);
            int32_t gx = v / 2;
            if (gx < 0) gx = 0;
            else if (gx > 0x5F) gx = 0x5F;
            k.ground[size_t(gx)] = 1;
            el(b.f_cc, s) = -1;
            k.w[K::kBombs] = add(k.w[K::kBombs], 1);
            for (int32_t t = 0; t < 3; t++)
                if (k.w[K::kDentTimer + t] == 0) {
                    k.w[K::kDentX + t] = el(b.x, s) >> 8;
                    k.w[K::kDentTimer + t] = frames(c, 0x3C);
                }
        }
    }
}

void classic_drop_bomb(K& k, EnemyContext& c) {
    if (k.w[K::kDir] == -1) return;
    int32_t v = k.w[K::kBombWait];
    bool due = v == 0;
    if (v > 0) {
        k.w[K::kBombWait] = add(v, -1);
        due = k.w[K::kBombWait] == 0;
    }
    if (!due || k.w[K::kBombs] < 1) return;
    int32_t list[11], n = 0;   // each column's lowest invader
    for (int32_t col = 0; col < 11; col++)
        for (int32_t row = 0; row < 5; row++)
            if (k.w[K::kState + col + 11 * row] < 2) {
                list[n++] = col + 11 * row;
                break;
            }
    if (n < 1) return;
    int32_t who = list[rand_below(*c.world, n)];
    EnemyGroup& b = bombs(k, c);
    EnemyGroup& g = invaders(k, c);
    for (int32_t s = 0; s < 3; s++)
        if (el(b.f_cc, s) == -1) {
            el(b.x, s) = el(g.x, who);
            el(b.y, s) = add(el(g.y, who), 0x1000);
            el(b.f_cc, s) = 0;
            k.w[K::kBombTimer + s] = frames(c, 0x5A);
            k.w[K::kBombWait] = add(rand_below(*c.world, 0x5B), 10);
            k.w[K::kBombs] = add(k.w[K::kBombs], -1);
            return;
        }
}

void classic_ship_hit(K& k, EnemyContext& c) {
    PlayerGuess& p = *c.player;
    if (p.f_30 != 1) return;
    int32_t px = p.pos_x_guess, py = p.pos_y_guess;
    int32_t x0 = add(px, -0x600), y0 = add(py, -0x100), x1 = add(px, 0x600), y1 = add(py, 0x300);
    bool hit = false;
    EnemyGroup& b = bombs(k, c);
    for (int32_t s = 0; s < 3 && !hit; s++)
        if (el(b.f_cc, s) != -1) {
            int32_t sx = el(b.x, s), sy = el(b.y, s);
            hit = core::boxes_overlap(x0, y0, x1, y1, add(sx, -0x100), add(sy, -0x300), add(sx, 0x100), add(sy, 0x300));
        }
    EnemyGroup& g = invaders(k, c);
    for (int32_t i = 0; i < 0x37 && !hit; i++)
        if (k.w[K::kState + i] < 2) hit = box_hit(x0, y0, x1, y1, el(g.x, i), el(g.y, i), row_kind(i));
    if (!hit) return;
    se_at(c, 0x65, px >> 8, py >> 8);
    p.f_30 = 2;
    p.death_120 = frames(c, 900);
    if (p.rules_21c == 7) {
        p.f_1e4 = 0;
        se_stop(c, 0x6B);
    }
}

void classic_shots_hit(K& k, EnemyContext& c, const ClassicStage& st) {
    PlayerGuess& p = *c.player;
    LockOnsGuess& lk = *c.locks;
    auto W = [&](int32_t i) -> int32_t& { return *lk.word(4 * uint32_t(i)); };   // the lock-ons object's word i
    EnemyGroup& g = invaders(k, c);
    EnemyGroup& b = bombs(k, c);
    auto bomb_box = [&](int32_t s, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        int32_t sx = el(b.x, s), sy = el(b.y, s);
        return core::boxes_overlap(x0, y0, x1, y1, add(sx, -0x100), add(sy, -0x300), add(sx, 0x100), add(sy, 0x300));
    };
    auto bomb_seg = [&](int32_t s, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        int32_t sx = el(b.x, s), sy = el(b.y, s);
        return seg_hit(x0, y0, x1, y1, add(sx, -0x100), add(sy, -0x300), add(sx, 0x100), add(sy, 0x300));
    };
    auto ufo_box = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        EnemyGroup& u = ufo(k, c);
        int32_t ux = el(u.x, 0), uy = el(u.y, 0);
        return core::boxes_overlap(x0, y0, x1, y1, add(ux, -0x800), add(uy, -0x400), add(ux, 0x700), add(uy, 0x300));
    };
    auto ufo_seg = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        EnemyGroup& u = ufo(k, c);
        int32_t ux = el(u.x, 0), uy = el(u.y, 0);
        return seg_hit(x0, y0, x1, y1, add(ux, -0x800), add(uy, -0x400), add(ux, 0x700), add(uy, 0x300));
    };
    auto shot_down = [&](int32_t s) {   // a bomb hit by the ship's shot
        blast(k, c, el(b.x, s), el(b.y, s));
        bomb_gone(k, b, s);
    };
    int32_t level = p.f_28;
    switch (p.mode_04) {
    case 0: {   // ten shots: kind (0x8202A188's reach), where they are, where they were
        auto reach = [&](int32_t j, int32_t q) { return tab(0x8202A188u + 16u * uint32_t(W(j)), q); };
        auto sx0 = [&](int32_t j) { return add(W(0x0A + 2 * j), -reach(j, 0)); };
        auto sy0 = [&](int32_t j) { return add(W(0x0B + 2 * j), -reach(j, 1)); };
        auto sx1 = [&](int32_t j) { return add(W(0x1E + 2 * j), reach(j, 2)); };
        auto sy1 = [&](int32_t j) { return add(W(0x1F + 2 * j), reach(j, 3)); };
        auto spent = [&]() { bump(W(0x3C), tab(0x8202A150u, level)); };
        for (int32_t s = 0; s < 3; s++) {
            if (el(b.f_cc, s) == -1) continue;
            for (int32_t j = 0; j < 10; j++)
                if (W(j) != 0 && bomb_box(s, sx0(j), sy0(j), sx1(j), sy1(j))) {
                    blast(k, c, el(b.x, s), el(b.y, s));
                    W(j) = 0;
                    spent();
                    bomb_gone(k, b, s);
                    break;
                }
        }
        for (int32_t i = 0; i < 0x37; i++) {
            int32_t t = row_kind(i);
            if (k.w[K::kState + i] >= 2) continue;
            for (int32_t j = 0; j < 10; j++)
                if (W(j) != 0 && box_hit(sx0(j), sy0(j), sx1(j), sy1(j), el(g.x, i), el(g.y, i), t)) {
                    hit_invader(k, c, g, i);
                    W(j) = 0;
                    spent();
                    break;
                }
        }
        if (k.w[K::kUfo] == 0x10)
            for (int32_t j = 0; j < 10; j++)
                if (W(j) != 0 && ufo_box(sx0(j), sy0(j), sx1(j), sy1(j))) {
                    k.w[K::kUfo] = 0xF;
                    el(ufo(k, c).hp, 0) = 0;
                    W(j) = 0;
                    spent();
                    return;
                }
        break;
    }
    case 1: {   // two beams (on: words 0x51, 0x52), each a line of four points from word 0x3F + 8k
        auto seg = [&](int32_t bm, int32_t l, int32_t q) { return W(0x3F + 8 * bm + 2 * l + q); };
        auto flat = [&](int32_t bm, int32_t l) { return seg(bm, l, 0) == seg(bm, l, 2) && seg(bm, l, 1) == seg(bm, l, 3); };
        for (int32_t s = 0; s < 3; s++) {
            if (el(b.f_cc, s) == -1) continue;
            for (int32_t bm = 0; bm < 2; bm++) {
                if (W(0x51 + bm) == 0) continue;
                for (int32_t l = 0; l < 3; l++) {
                    if (flat(bm, l)) continue;
                    if (!bomb_seg(s, seg(bm, l, 0), seg(bm, l, 1), seg(bm, l, 2), seg(bm, l, 3))) continue;
                    shot_down(s);   // (the next beam may hit it again)
                    break;
                }
            }
        }
        for (int32_t i = 0; i < 0x37; i++) {
            int32_t t = row_kind(i);
            if (k.w[K::kState + i] >= 2) continue;
            for (int32_t bm = 0; bm < 2; bm++) {
                if (W(0x51 + bm) == 0) continue;
                for (int32_t l = 0; l < 3; l++) {
                    if (flat(bm, l)) continue;
                    if (!seg_hit_box(seg(bm, l, 0), seg(bm, l, 1), seg(bm, l, 2), seg(bm, l, 3), el(g.x, i), el(g.y, i), t)) continue;
                    if (hit_invader(k, c, g, i)) break;
                }
            }
        }
        if (k.w[K::kUfo] == 0x10)
            for (int32_t bm = 0; bm < 2; bm++) {
                if (W(0x51 + bm) == 0) continue;
                for (int32_t l = 0; l < 3; l++) {
                    if (flat(bm, l)) continue;
                    if (ufo_seg(seg(bm, l, 0), seg(bm, l, 1), seg(bm, l, 2), seg(bm, l, 3))) {
                        ufo_down(k, c);
                        break;
                    }
                }
            }
        break;
    }
    case 2: {   // four shots (life: word 0x75 + 2i), boxes (word 0x55 + 4i, 0x56, 0x57; 0x68 + 4i)
        auto valid = [&](int32_t i) { return W(0x75 + 2 * i) > 0 && W(0x55 + 4 * i) != W(0x57 + 4 * i) && W(0x65 + 4 * i) != W(0x67 + 4 * i); };
        auto X0 = [&](int32_t i) { return W(0x55 + 4 * i); };
        auto Y0 = [&](int32_t i) { return W(0x56 + 4 * i); };
        auto X1 = [&](int32_t i) { return W(0x57 + 4 * i); };
        auto Y1 = [&](int32_t i) { return W(0x68 + 4 * i); };
        for (int32_t s = 0; s < 3; s++) {
            if (el(b.f_cc, s) == -1) continue;
            for (int32_t i = 0; i < 4; i++)
                if (valid(i) && bomb_box(s, X0(i), Y0(i), X1(i), Y1(i))) {
                    shot_down(s);
                    break;
                }
        }
        for (int32_t i = 0; i < 0x37; i++) {
            int32_t t = row_kind(i);
            if (k.w[K::kState + i] >= 2) continue;
            for (int32_t q = 0; q < 4; q++)
                if (valid(q) && box_hit(X0(q), Y0(q), X1(q), Y1(q), el(g.x, i), el(g.y, i), t) && hit_invader(k, c, g, i)) break;
        }
        if (k.w[K::kUfo] == 0x10)
            for (int32_t i = 0; i < 4; i++)
                if (valid(i) && ufo_box(X0(i), Y0(i), X1(i), Y1(i))) {
                    ufo_down(k, c);
                    return;
                }
        break;
    }
    case 3: {   // the lock-ons: which main group / enemy each one has (words 0x15F, 0x167), where it is
        int32_t n = tab(0x8202A16Cu, level);
        for (int32_t j = 0; j < n; j++) {
            int32_t gi = W(0x15F + j);
            if (gi < 0 || (W(0x11F + 3 * j) == 0 && W(0x120 + 3 * j) == 0)) continue;
            EnemyGroup& e = group(*c.groups, gi);
            int32_t ei = W(0x167 + j);
            if (e.type == -1 || el(e.hp, ei) <= 0) continue;
            int32_t x = W(0x7F + 20 * j), y = W(0x80 + 20 * j), ex = el(e.x, ei), ey = el(e.y, ei);
            uint32_t m = uint32_t(add(add(y, -ey), -0x400)) & uint32_t(add(add(x, -ex), -0x400)) & uint32_t(add(add(ey, -y), -0x400)) &
                         uint32_t(add(add(ex, -x), -0x400));
            if ((m & 0x80000000u) == 0) continue;
            W(0x11F + 3 * j) = 0;
            W(0x120 + 3 * j) = 0;
            el(e.f_98, ei) = add(el(e.f_98, ei), -0x1E);
            if (p.f_22c == 1) {
                el(e.hp, ei) = 999;
                continue;
            }
            int32_t old = el(e.hp, ei);
            el(e.hp, ei) = add(old, -1);
            if (old != 1) continue;
            for (int32_t q = 0; q < tab(0x8202A16Cu, level); q++)
                if (W(0x15F + j) == W(0x14F + q) && W(0x167 + j) == W(0x157 + q)) {
                    W(0x177 + q) = 0;
                    W(0x14F + q) = -1;
                    W(0x157 + q) = -1;
                }
            if (e.type == 0) {
                k.w[K::kState + ei] = 2;
                k.w[K::kExploding] = 1;
                k.w[K::kLeft] = add(k.w[K::kLeft], -1);
            } else if (e.type == 1) {
                k.w[K::kUfo] = 0xF;
            }
        }
        break;
    }
    case 4: {   // two shots (state word 0x192 + k: 1-4 flying, 5-9 holding), size 0x1A4 + k, from
                // (0x194 + 2k, 0x195 + 2k) to (0x198 + 2k, 0x199 + 2k); held bombs in lists of 20
        auto grow = [&](int32_t kk) {
            W(0x192 + kk) = add(W(0x192 + kk), 4);
            W(0x19E + kk) = frames(c, 900);
            int32_t v = W(0x192 + kk);
            W(0x1A4 + kk) = v == 5 ? 0x2000 : v == 6 ? 0x3000 : v == 7 ? 0x4000 : 0x5000;
        };
        for (int32_t s = 0; s < 3; s++) {
            if (el(b.f_cc, s) == -1) continue;
            for (int32_t kk = 0; kk < 2; kk++) {
                int32_t stt = W(0x192 + kk);
                if (stt == 0) continue;
                int32_t x = W(0x194 + 2 * kk), y = W(0x195 + 2 * kk);
                if (stt < 5) {
                    int32_t r = W(0x1A4 + kk) >> 1;
                    if (!bomb_box(s, add(x, -r), add(y, -r), add(W(0x198 + 2 * kk), r), add(W(0x199 + 2 * kk), r))) continue;
                    blast(k, c, el(b.x, s), el(b.y, s));
                    grow(kk);
                    bomb_gone(k, b, s);
                    break;
                }
                if (stt >= 10) continue;
                int32_t r = W(0x1A4 + kk);
                if (core::distance(x, y, el(b.x, s), el(b.y, s)) > int64_t(int32_t(uint32_t(r) << 2))) continue;
                bool done = false, found = false;
                int32_t q = 0;
                for (; q < 20; q++) {
                    if (W(0x1FB + 20 * kk + q) == k.w[K::kBombGroup] && W(0x223 + 20 * kk + q) == s) {
                        found = true;
                        break;
                    }
                    if (q == 19 && core::distance(x, y, el(b.x, s), el(b.y, s)) <= int64_t(int32_t(uint32_t(r) << 1))) {
                        bool held = false;   // in either list already?
                        for (int32_t l = 0; l < 2 && !held; l++)
                            for (int32_t j = 0; j < 20 && !held; j++)
                                held = W(0x1FB + 20 * l + j) == k.w[K::kBombGroup] && W(0x223 + 20 * l + j) == s;
                        if (held) break;
                        for (int32_t j = 0; j < 20; j++)
                            if (W(0x1FB + 20 * kk + j) == -1) {   // it holds the bomb now
                                W(0x1FB + 20 * kk + j) = k.w[K::kBombGroup];
                                W(0x223 + 20 * kk + j) = s;
                                W(0x1D3 + 20 * kk + j) = int32_t(core::distance(el(b.x, s), el(b.y, s), x, y));
                                W(0x1AB + 20 * kk + j) = core::iatan2(add(el(b.x, s), -x), add(el(b.y, s), -y));
                                done = true;
                                break;
                            }
                    }
                }
                if (found) {   // held: it circles in
                    int32_t lv = 20 * kk + q;
                    el(b.x, s) = add(mul(core::icos(W(0x1AB + lv)), W(0x1D3 + lv)) >> 8, x);
                    el(b.y, s) = add(mul(core::isin(W(0x1AB + lv)), W(0x1D3 + lv)) >> 8, y);
                    int32_t dd = add(W(0x1D3 + lv), -core::div(0x9600, mul(rate(c), 30)));
                    W(0x1D3 + lv) = dd < 0 ? 0 : dd;
                    int32_t now = W(0x1D3 + lv);
                    W(0x1AB + lv) = int32_t(uint32_t(add(core::div(0x1DC4, mul(rate(c), 30)), W(0x1AB + lv))) & 0xFF);
                    if (now == 0) {
                        W(0x1A0 + kk) = add(W(0x1A0 + kk), 1);
                        bomb_gone(k, b, s);
                        W(0x1FB + lv) = -1;
                        W(0x223 + lv) = -1;
                    }
                    done = true;
                }
                if (done) break;
            }
        }
        for (int32_t i = 0; i < 0x37; i++) {
            int32_t t = row_kind(i);
            if (k.w[K::kState + i] >= 2) continue;
            bool dead = false;
            for (int32_t kk = 0; kk < 2 && !dead; kk++) {
                int32_t stt = W(0x192 + kk);
                if (stt == 0) continue;
                int32_t x = W(0x194 + 2 * kk), y = W(0x195 + 2 * kk);
                if (stt < 5) {
                    int32_t r = W(0x1A4 + kk) >> 1;
                    if (!box_hit(add(x, -r), add(y, -r), add(W(0x198 + 2 * kk), r), add(W(0x199 + 2 * kk), r), el(g.x, i), el(g.y, i), t)) continue;
                    dead = hit_invader(k, c, g, i);
                    grow(kk);
                } else if (stt < 10 &&
                           core::distance(x, y, el(g.x, i), el(g.y, i)) <=
                               int64_t(add(tab(0x8202A290u + 16u * uint32_t(t), 0), W(0x1A4 + kk) >> 1))) {
                    if (p.f_22c == 1) {
                        el(g.hp, i) = 99;
                    } else {
                        int32_t v = add(add(el(g.hp, i), -W(0x1A0 + kk)), -1);
                        el(g.hp, i) = v < 0 ? 0 : v;
                        if (el(g.hp, i) == 0) {
                            k.w[K::kState + i] = 2;
                            dead = true;
                            k.w[K::kExploding] = 1;
                            k.w[K::kLeft] = add(k.w[K::kLeft], -1);
                        }
                    }
                }
            }
        }
        if (k.w[K::kUfo] == 0x10)
            for (int32_t kk = 0; kk < 2; kk++) {
                int32_t stt = W(0x192 + kk);
                if (stt == 0) continue;
                int32_t x = W(0x194 + 2 * kk), y = W(0x195 + 2 * kk);
                if (stt < 5) {
                    int32_t r = W(0x1A4 + kk) >> 1;
                    if (ufo_box(add(x, -r), add(y, -r), add(W(0x198 + 2 * kk), r), add(W(0x199 + 2 * kk), r))) {
                        ufo_down(k, c);
                        grow(kk);
                        return;
                    }
                } else if (stt < 10) {
                    EnemyGroup& u = ufo(k, c);
                    if (core::distance(x, y, el(u.x, 0), el(u.y, 0)) <= int64_t(add(W(0x1A4 + kk) >> 1, 0x800))) {
                        ufo_down(k, c);
                        return;
                    }
                }
            }
        break;
    }
    case 5: {   // 3 x 4 shots: kind word 0x24B + i (0x8202A230's reach), from (0x257 + 2i, 0x258 + 2i)
                // to (0x26F + 2i, 0x270 + 2i); hits counted in 0x2AC + u (0x8202A1D8's cap)
        auto reach = [&](int32_t i, int32_t q) { return tab(0x8202A230u + 16u * uint32_t(W(0x24B + i)), q); };
        auto pbox = [&](int32_t i, int32_t end, auto&& test) {   // the shot's box at one end
            int32_t x = W(0x257 + 0x18 * end + 2 * i), y = W(0x258 + 0x18 * end + 2 * i);
            return test(add(x, -reach(i, 0)), add(y, -reach(i, 1)), add(x, reach(i, 2)), add(y, reach(i, 3)));
        };
        auto P = [&](int32_t i, int32_t q) { return W((q < 2 ? 0x257 : 0x26F) + 2 * i + (q & 1)); };
        for (int32_t s = 0; s < 3; s++) {
            if (el(b.f_cc, s) == -1) continue;
            bool done = false;
            for (int32_t u = 0; u < 3 && !done; u++)
                for (int32_t l = 0; l < 4 && !done; l++) {
                    int32_t i = 4 * u + l;
                    if (W(0x24B + i) == 0) continue;
                    auto bt = [&](int32_t a0, int32_t a1, int32_t a2, int32_t a3) { return bomb_box(s, a0, a1, a2, a3); };
                    int32_t sx = el(b.x, s), sy = el(b.y, s);
                    int32_t lft = add(sx, -0x100), rgt = add(sx, 0x100), top = add(sy, -0x300), bot = add(sy, 0x300);
                    bool hit = pbox(i, 0, bt) || pbox(i, 1, bt) || core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, top, lft, bot) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), rgt, top, rgt, bot) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, top, rgt, top) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, bot, rgt, bot);
                    if (!hit) continue;
                    blast(k, c, sx, sy);
                    if (u == 0) {
                        W(0x24B + l) = 0;
                        bump(W(0x2AC), tab(0x8202A1D8u, level));
                    }
                    done = true;
                    bomb_gone(k, b, s);
                }
        }
        for (int32_t iv = 0; iv < 0x37; iv++) {
            int32_t t = row_kind(iv);
            if (k.w[K::kState + iv] >= 2) continue;
            bool dead = false;
            for (int32_t u = 0; u < 3 && !dead; u++)
                for (int32_t l = 0; l < 4 && !dead; l++) {
                    int32_t i = 4 * u + l;
                    if (W(0x24B + i) == 0) continue;
                    int32_t ix = el(g.x, iv), iy = el(g.y, iv);
                    auto bt = [&](int32_t a0, int32_t a1, int32_t a2, int32_t a3) { return box_hit(a0, a1, a2, a3, ix, iy, t); };
                    uint32_t a = 0x8202A290u + 16u * uint32_t(t);
                    int32_t lft = add(ix, -tab(a, 0)), top = add(iy, -tab(a, 1)), rgt = add(ix, tab(a, 2)), bot = add(iy, tab(a, 3));
                    bool hit = pbox(i, 0, bt) || pbox(i, 1, bt) || core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, top, lft, bot) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), rgt, top, rgt, bot) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, top, rgt, top) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, bot, rgt, bot);
                    if (!hit) continue;
                    dead = hit_invader(k, c, g, iv);
                    W(0x24B + i) = 0;
                    bump(W(0x2AC + u), tab(0x8202A1D8u, add(level, 7 * u)));
                }
        }
        if (k.w[K::kUfo] == 0x10) {
            for (int32_t u = 0; u < 3; u++)
                for (int32_t l = 0; l < 4; l++) {
                    int32_t i = 4 * u + l;
                    if (W(0x24B + i) == 0) continue;
                    EnemyGroup& uf = ufo(k, c);
                    int32_t ux = el(uf.x, 0), uy = el(uf.y, 0);
                    int32_t lft = add(ux, -0x800), top = add(uy, -0x400), rgt = add(ux, 0x700), bot = add(uy, 0x300);
                    auto bt = [&](int32_t a0, int32_t a1, int32_t a2, int32_t a3) { return ufo_box(a0, a1, a2, a3); };
                    bool hit = pbox(i, 0, bt) || pbox(i, 1, bt) || core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, top, lft, bot) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), rgt, top, rgt, bot) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, top, rgt, top) ||
                               core::segments_cross(P(i, 0), P(i, 1), P(i, 2), P(i, 3), lft, bot, rgt, bot);
                    if (!hit) continue;
                    ufo_down(k, c);
                    W(0x24B + i) = 0;
                    bump(W(0x2AC + u), tab(0x8202A1D8u, add(level, 7 * u)));
                    return;
                }
        }
        break;
    }
    case 6:
    case 7:
    case 8: break;   // (0x824DBC78: nothing)
    default: {   // ship 9: one shot (0x2B2..0x2B7: x, y, last x, last y, speed, ready)
        auto box = [&](auto&& test) { return test(add(W(0x2B2), -0x100), add(W(0x2B3), -0x300), add(W(0x2B4), 0x100), add(W(0x2B5), 0x200)); };
        auto spent = [&]() { W(0x2B6) = 0; W(0x2B7) = 1; };
        if (W(0x2B6) > 0)
            for (int32_t s = 0; s < 3; s++)
                if (el(b.f_cc, s) != -1 && box([&](int32_t a0, int32_t a1, int32_t a2, int32_t a3) { return bomb_box(s, a0, a1, a2, a3); })) {
                    blast(k, c, el(b.x, s), el(b.y, s));
                    spent();
                    bomb_gone(k, b, s);
                    break;
                }
        if (W(0x2B6) > 0)
            for (int32_t i = 0; i < 0x37; i++) {
                int32_t t = row_kind(i);
                if (k.w[K::kState + i] >= 2) continue;
                if (!box([&](int32_t a0, int32_t a1, int32_t a2, int32_t a3) { return box_hit(a0, a1, a2, a3, el(g.x, i), el(g.y, i), t); })) continue;
                if (p.f_22c == 0) {
                    el(g.hp, i) = 0;
                    k.w[K::kState + i] = 2;
                    k.w[K::kExploding] = 1;
                    k.w[K::kLeft] = add(k.w[K::kLeft], -1);
                    se_at(c, 0x6C, el(g.x, i) >> 8, el(g.y, i) >> 8);
                    if (p.rules_21c == 7) se_stop(c, 0x6B);
                }
                spent();
                break;
            }
        if (W(0x2B6) > 0 && k.w[K::kUfo] == 0x10 && box([&](int32_t a0, int32_t a1, int32_t a2, int32_t a3) { return ufo_box(a0, a1, a2, a3); })) {
            ufo_down(k, c);
            spent();
            EnemyGroup& u = ufo(k, c);
            se_at(c, 0x6E, el(u.x, 0) >> 8, el(u.y, 0) >> 8);
            if (st.stage_914 == 0) k.ufo_hit_f530 = 1;
        }
        break;
    }
    }
}

void draw_classic_invaders(const K& kc, EnemyContext& c, DrawList& d, int32_t dim) {
    K& k = const_cast<K&>(kc);
    int32_t v0 = add(mul(dim, 0x30), 0x2C8), v1 = add(mul(dim, 0x30), 0x2F8);
    int32_t u = k.w[K::kUfo];
    if (u != -1) {
        int32_t x = mul(add(el(ufo(k, c).x, 0) >> 8, 0x5D), 3);
        if (u == 0x10) d.sprite(2, {0xC, 0x120, v0, 0x180, v1, x, 0x87}, {0x6A00, 0x60, 0x30, 0, 0, 1}, 0);
        else if (u < 8) d.sprite(2, {0xC, 200, 0, 0x110, 0x30, x, 0x87}, {0x6A00, 0x48, 0x30, 0, 0, 2}, 0);
        else d.sprite(2, {0xC, 0x1B0, v0, 0x210, v1, x, 0x87}, {0x6A00, 0x60, 0x30, 0, 0, 2}, 0);
    }
    int32_t n = 0;
    for (int32_t i = 0; i < 0x37; i++) {
        if (k.w[K::kState + i] < 4) n++;
        else if (i == 0x36 && n == 0) return;
    }
    EnemyGroup& g = invaders(k, c);
    for (int32_t i = 0; i < 0x37; i++) {
        int32_t s = k.w[K::kState + i];
        int32_t x = mul(add(el(g.x, i) >> 8, 0x5D), 3), y = mul(el(g.y, i) >> 8, 3);
        if (s < 2) {
            int32_t a = i < 0x16 ? s : i < 0x2C ? add(s, 2) : add(s, 4);
            d.sprite(2, {0xC, mul(a, 0x30), v0, mul(add(a, 1), 0x30), v1, x, y}, {0x6A00, 0x30, 0x30, 0, 0, 1}, 0);
        } else if (s < 4) {
            d.sprite(2, {0xC, 0x180, v0, 0x1B0, v1, x, y}, {0x6A00, 0x30, 0x30, 0, 0, 2}, 0);
        }
    }
}

void draw_classic_bombs(const K& kc, EnemyContext& c, DrawList& d, int32_t dim) {
    K& k = const_cast<K&>(kc);
    int32_t v0 = add(mul(dim, 0x30), 0x2C8), v1 = add(mul(dim, 0x30), 0x2F8);
    for (int32_t s = 0; s < 3; s++) {
        EnemyGroup& b = bombs(k, c);
        int32_t st = el(b.f_cc, s);
        if (st != -1) {
            int32_t x = mul(add(el(b.x, s) >> 8, 0x5D), 3), y = mul(el(b.y, s) >> 8, 3);
            if (st == 2) d.sprite(2, {0xC, 0x3EE, v0, 0x3D6, v1, x, y}, {0x6800, 0x18, 0x30, 0, 0, 2}, 0);
            else d.sprite(2, {0xC, add(mul(st, 0x18), 0x3BE), v0, add(mul(st, 0x18), 0x3D6), v1, x, y}, {0x6800, 0x18, 0x30, 0, 0, 2}, 0);
        }
        int32_t r = mul(rate(c), 30);
        if (core::div(mul(k.w[K::kDentTimer + s], 30), r) != 0)
            d.sprite(2, {0xC, 0x41E, v0, 0x436, v1, mul(add(k.w[K::kDentX + s], 0x5D), 3), 0x29D}, {0x6400, 0x18, 0x30, 0, 0, 2}, 0);
        if (core::div(mul(k.w[K::kBlastTimer + s], 30), mul(rate(c), 30)) != 0) {
            int32_t x = mul(add(k.w[K::kBlastXY + 2 * s], 0x5D), 3), y = mul(k.w[K::kBlastXY + 2 * s + 1], 3);
            d.sprite(2, {0xC, 0x41E, v0, 0x436, v1, x, y}, {0x6400, 0x18, 0x30, 0, 0, 2}, 0);
            d.sprite(2, {0xC, 0x3EE, v0, 0x41E, v1, x, y}, {0x6200, 0x30, 0x30, 0, 0, 2}, 0);
        }
    }
    d.line7({0x117, 0x2A9, 999, 0x2A9, 0x6800, 0xFFFFFF, 0}, 1);
    for (int32_t i = 0, x = 0x159; x < 0x399; x += 6, i++)
        if (k.ground[size_t(i)] != 0) {
            d.line7({x + 6, 0x2AC, x + 6, 0x2A6, 0x6600, 0, 0}, 1);
            d.line7({x, 0x2AC, x, 0x2A6, 0x6600, 0, 0}, 1);
            d.line7({x + 12, 0x2AC, x + 12, 0x2A6, 0x6600, 0, 0}, 1);
        }
}

}  // namespace game
