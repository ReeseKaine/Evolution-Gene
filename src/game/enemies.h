// Enemy groups and the stage commands that create them (codes below 0x6E, dispatched by
// 0x821B3460). Decompiled from the Xbox program; verified by bench/tests/enemies.cpp.
// Fields carry the original's byte offset; names ending in _guess or f_<offset> are not
// understood yet. Positions are fixed point (x 256).
#pragma once
#include "game/score.h"
#include <array>
#include <functional>
#include <cstdint>
#include <vector>

namespace game {

struct EnemyWorld {
    virtual ~EnemyWorld() = default;
    virtual int32_t frame_rate() = 0;                                           // FrameRate::Get()->+4
    virtual int32_t rand() = 0;                                                 // 0x82470910 (30 bits)
    virtual void se_play(int32_t id, int32_t a, int32_t b, int32_t c) = 0;      // 0x82214A40 on 0x8256D800
    virtual void bgm_fade_guess(int32_t frames) = 0;
    virtual void se_stop_guess(int32_t id) { (void)id; }
    // 0x820E6000 on the network object: at most one other player in the session? (offline: yes)
    virtual bool net_few_players_guess() { return true; }
    // 0x82228508 (the lock-ons object, the player): the weapons start over (stage end, a death; not ported yet)
    // mode 16: 0x820E6098 on the network object with the stage end's pick (found 0 attached, 1 main,
    // -1 none; the point; its distance): true, someone else's (nothing happens this tick)
    virtual bool net_end_pick_guess(int32_t found, int32_t x, int32_t y, int32_t dist) { (void)found, (void)x, (void)y, (void)dist; return false; }
    virtual void bgm_stop_guess() {}
    // mode 16: the network object's (+0x34)->+0x14 word i: whose item i is (< 0: nobody's, so this
    // player's to move and pick up)
    virtual int32_t net_item_owner_guess(int32_t i) { (void)i; return -1; }   // 0x821B9020 (0x82212F90 on 0x8256D800: the music stops)
    // mode 16: 0x820F3D78 on the network object's +0x24 with the collision's nearest hit (it may change it)
    virtual void net_collide_guess(int32_t best, int32_t& kind, int32_t& group, int32_t& enemy) { (void)best, (void)kind, (void)group, (void)enemy; }
    // 0x82149EB8 on the network object's +0x30: another player's shot (group 100 on) hit the ship
    virtual void net_shot_hit_guess(int32_t group, int32_t enemy) { (void)group, (void)enemy; }
    // mode 16 (networked?): a group is freed; list = the group's +0x1C (0: the attached list, 1: the
    // main one). The original finds the network object for it and calls its vtable +0x20.
    virtual void net_free_guess(int32_t list, const struct EnemyGroup& g) = 0;   // 0x82148568
    // mode 16: the network object's (+0x14)->+0x2850 byte +0xD (the ship can't be steered) and
    // (+0x24)->+0x50 >= 0 (the ship moves at a quarter speed)
    virtual bool net_hold_ship_guess() { return false; }
    virtual bool net_slow_ship_guess() { return false; }
    // mode 16: 0x8214AA18 on the network object's +0x2C: the shot's hit is someone else's (true: dropped)
    virtual bool net_shot_taken_guess(int32_t shot, int32_t kind, int32_t dist) { (void)shot, (void)kind, (void)dist; return false; }
    // 0x821485D8: the bomb went off with this power (list 0 the attached groups, net object +0x30;
    // 1 the main groups, +0x28) in the network game (mode 16)
    virtual void net_bomb_guess(int32_t list, int32_t power) { (void)list, (void)power; }
    // ships 1-9's per-frame shots (0x822038A0, 0x8220A858, 0x821EFF18, 0x821E0540, 0x821FC9F8, 0x82161EF8,
    // 0x821722F0, 0x82172620, 0x821EB9B8): not ported yet
    virtual void ship_shots_guess(int32_t ship) { (void)ship; }
    // 0x82229C48's moves for ships 1-8 (1-5 inline there; 6 0x82166708, 7 0x82166E78, 8 0x821796C0)
    virtual void move_shots_guess(int32_t ship) { (void)ship; }
    // 0x8222B0C0's firing for ships 1-8 (1-5 inline there; 6 0x82161A60, 7 0x82166C98, 8 0x82172408)
    virtual void fire_shots_guess(int32_t ship) { (void)ship; }
    // a shot hit main group g's enemy at (x, y): 0x821F3180 (not ported yet)
};

// 0x120 bytes in the original
struct EnemyGroup {
    int32_t type = -1;                 // +0x00 the command code that made it; -1 = free
    int32_t count = 0;                 // +0x04 enemies in the group
    int32_t f_08 = 0;                  // +0x08 (= count at creation: still alive?)
    int32_t f_0c = 0;                  // +0x0C
    int32_t f_10 = 0;                  // +0x10
    int32_t f_14 = 0;                  // +0x14
    int32_t index_guess = 0;           // +0x18 its index (in the lock-ons and the parent's slots)
    int32_t list_guess = 0;            // +0x1C 0 attached, 1 main (the lock-on kind; the network list)
    int32_t timer = 0;                 // +0x20 (lifetime?)
    std::vector<int32_t> slots;        // +0x24 (8, all -1)
    std::vector<bool> flags;           // +0x34 (8, all false)
    std::vector<int32_t> state;        // +0x48 per enemy (-1 at creation)
    std::vector<int32_t> x;            // +0x58
    std::vector<int32_t> y;            // +0x68
    std::vector<int32_t> f_78;         // +0x78
    std::vector<int32_t> hp;           // +0x88 (from the command; > 0 = alive?)
    std::vector<int32_t> f_98;         // +0x98
    int32_t f_a8 = 0;                  // +0xA8
    std::vector<int32_t> speed_x;      // +0xAC
    std::vector<int32_t> speed_y;      // +0xBC
    std::vector<int32_t> f_cc;         // +0xCC
    std::vector<int32_t> score_guess;  // +0xDC
    std::vector<int32_t> f_ec;         // +0xEC
    std::vector<int32_t> f_fc;         // +0xFC
    std::vector<int32_t> params;       // +0x10C (15)
    int32_t f_11c = 0;                 // +0x11C

    void init_one(int32_t type, int32_t x, int32_t y);   // 0x821D3140
    void init_many(int32_t type, int32_t count);         // 0x821D2F30
    void init_simple(int32_t type) { init_one(type, 0, 0); }   // 0x821D2D70
};

// the object the dispatcher gets first (the stage's +0x40): the player? Only the fields read so far.
struct PlayerGuess {
    int32_t lives_00 = 0;              // +0x00 ships left (a death with none left starts the game-over wait +0x1D8)
    int32_t mode_04 = 0;               // +0x04 the ship (0-9; 3 = the lock-on ship, 0x821DE040)
    int32_t prev_x_10 = 0;             // +0x10 last frame's position
    int32_t prev_y_14 = 0;             // +0x14
    int32_t speed_x_20 = 0;            // +0x20 the ship's speed (the pad: +-0x100..0x600; per 30 fps frame)
    int32_t speed_y_24 = 0;            // +0x24
    int32_t f_28 = 0;                  // +0x28 (cleared on a respawn; the weapons tables are indexed by it)
    int32_t wait_2c = 0;               // +0x2C counts down to 0 each frame (set when the ship comes in)
    int32_t timer_34 = 0;              // +0x34 the coming-in / respawn countdown
    std::array<int32_t, 12> marks_38{};   // +0x38..+0x64 6 "level up" marks: x, y in pixels (0x8221B8C0)
    std::array<int32_t, 6> timers_68{};   // +0x68..+0x7C count down to 0 each frame (the marks' timers)
    std::array<int32_t, 40> shape_80{};   // +0x80..+0x11C the ship's pieces flying apart when it dies (0x8221EE48 sets 40)
    int32_t death_120 = 0;             // +0x120 frames since the death (ship 9: counts down)
    int32_t angle_1b8 = 0;             // +0x1B8 ship 5's heading (0..255, turns 8 a frame)
    int32_t f_1d8 = 0;                 // +0x1D8 the game-over wait (set when the last ship dies)
    int32_t free_move_204 = 0;         // +0x204 set: the ship moves up and down too (outside the classic modes)
    int32_t rules_21c = 0;             // +0x21C 0 or 7: classic (the ship stays on its row, x 0x1800..0xD800)
    int32_t toggle_224 = 0;            // +0x224 flipped by button 4 (0x82211138/0x82211128 via 0x8256D800, whose +0x40 is the player)
    int32_t drift_x_guess = 0;         // (+0x1B4)->+0xDC: added to some enemies each frame (scrolling?)
    int32_t drift_y_guess = 0;         // (+0x1B4)->+0xE8
    int32_t pos_x_guess = 0;           // +0x08 (drawn at >> 8: the ship?)
    int32_t pos_y_guess = 0;           // +0x0C
    int32_t x_guess = 0;               // +0x18 (compared with enemy x positions)
    int32_t y_guess = 0;               // +0x1C
    int32_t f_1cc = 0;                 // +0x1CC
    int32_t f_1d0 = 0;                 // +0x1D0 (command 0x46 copies +0x1CC here)
    int32_t f_1d4 = 0;                 // +0x1D4
    int32_t f_1e0 = 0;                 // +0x1E0 (command 0x48: 0, or 0x159 when +0x1CC is set)
    int32_t chain_1c4 = 0;             // +0x1C4 the chain shown (0x822436C8 copies the count here)
    int32_t f_30 = 0;                  // +0x30 (1: boss 0x48's beam can push the ship)
    int32_t hold_1bc = 0;              // +0x1BC frames the formation is held (0x822435C8 counts it down)
    // +0x124..+0x1B4 as words: 6 items (0x8221B7E8): on +0x124, x/y +0x13C + 8i, speeds +0x16C + 8i, timers +0x19C
    std::array<int32_t, 36> items_raw{};
    int32_t items_on_200 = 0;          // +0x200 items drop when set
    int32_t f_1c8 = 0;                 // +0x1C8 set: the stage-end sequence (0x821DB908) runs instead of the movers
    // the +0x1B4 object besides the drift (+0xDC, +0xE8): boss 0x49 grows +0xE8 +0xEC +0xF0 while it sinks,
    // and reads +0xF4 (0/1: which half) and the words from +0: two halves of 27, three things in each
    // (words 4.. set, 13.. a height << 8, 22.. a row)
    int32_t fx_ec = 0, fx_f0 = 0, fx_f4 = 0;
    std::array<int32_t, 54> fx_tab{};
    // the bunker tiles: each half's +0x04 points at its tile bytes (width +0x10 per row; low 6 bits the
    // shape + 1 in shot_tables::kTiles, bit 6 flips x, bit 7 flips y); +0x28/+0x34 the corner, columns
    // +0x40..+0x4C and rows +0x58..+0x64 the part in play
    std::array<const uint8_t*, 2> bunker_tiles{};
    // +0x2D4..+0x4C8 as words: 25 ricochet sparks (0x821DD9F0): (x, y, x2, y2) in pixels from +0x2D4 + 16i,
    // timers from +0x464 + 4i (words 100..124); the next one is f_4c8[0] (0..24)
    std::array<int32_t, 125> sparks_raw{};
    int32_t f_1f0 = 0;                 // +0x1F0 (bosses 0x46/0x47 set 2 when they have come in)
    int32_t bomb_1e8 = 0;              // +0x1E8 the bomb's power (0x23's kill sets it; 0x821DE040 fires it)
    int32_t bomb_1ec = 0;              // +0x1EC frames the bomb goes on
    int32_t near_miss_on_1fc = 0;      // +0x1FC near misses count (0x82243790)
    int32_t near_miss_2d0 = 0;         // +0x2D0 frames the near-miss mark shows (60 on each)
    int32_t f_1c0 = 0;                 // +0x1C0 set: the ship can't be hit
    int32_t f_1e4 = 0;                 // +0x1E4 (cleared when ship 9 dies under rules 7)
    int32_t f_208 = 0;                 // +0x208 set (with +0x200): a death scatters power-ups
    int32_t f_210 = 0;                 // +0x210 set: the ship can't be hit
    int32_t f_20c = 0;                 // +0x20C set (and the ship still): the faster shots
    int32_t f_22c = 0;                 // +0x22C set: ship 9's shot is silent
    int32_t f_214 = 0, f_218 = 0;      // +0x214, +0x218: (0, 2) with rules 6: the stage end makes it ship 9
    int32_t chain_on_1f4 = 0;          // +0x1F4 kills count towards the chain when set
    int32_t f_1f8 = 0;                 // +0x1F8 revenge shots wait 300 before firing when set
    int32_t difficulty_guess = 0;      // +0x220 (attachments with a "hard only" flag need 2 or 4)
    int32_t stock_228 = 0;             // +0x228 the ships a game starts with (the stage's +0x20)
    // +0x4C8..: boxes of 4 words from +0x4CC (x, y, ?, size): four set by command 0x47; the
    // 0x2E mover reads box k for its enemy k (up to 10)
    std::array<int32_t, 42> f_4c8{};
    // code 0x81: up to 10 delayed script entries (the command's words from word 3 on)
    std::array<const uint16_t*, 10> pending{};   // +0x230 (null = free)
    std::array<int32_t, 10> pending_life{};     // +0x258 frames left (0x821B4690 drops the entry at 0)
    std::array<int32_t, 10> pending_period{};   // +0x280 frames between runs
    std::array<int32_t, 10> pending_wait{};     // +0x2A8 frames to the next run
};

// 30 explosions (the dispatcher's last argument): positions in pixels
struct ExplosionsGuess {
    // 10 big explosions (0x821D7DC0; kind 2 = a boss: the music fades)
    std::array<int32_t, 10> big_kind{};         // +0x00 (-1 free)
    std::array<int32_t, 10> big_x{}, big_y{};   // +0x28 + 8i, +0x2C + 8i (pixels)
    std::array<int32_t, 10> big_timer{};        // +0x78
    // the stage-clear sequence (0x821D8A58): once, two delayed script commands
    int32_t clear_on = 0;                       // +0x2608
    int32_t clear_y = 0;                        // +0x260C (pixels)
    int32_t clear_f2610 = 0;                    // +0x2610
    std::array<uint16_t, 10> clear_cmds{};      // +0x396C: {0, 0x81, 100, 10, 0x75}, {0, 0x81, 100, 10, 0x71}
    // sparks on dying bosses: 5 bosses of 10 (type 0x32), 8 (0x33), 16 (0x34), 10 (0x38)
    std::array<int32_t, 5 * 10> spark10b_x{}, spark10b_y{};   // +0x2614 + 8i, +0x2618 + 8i
    std::array<int32_t, 5 * 10> spark10b_state{};   // +0x27A4
    std::array<int32_t, 5> spark10b_owner{};    // +0x286C
    std::array<int32_t, 5 * 16> spark16b_x{}, spark16b_y{};   // +0x2E54 + 8i, +0x2E58 + 8i (type 0x35)
    std::array<int32_t, 5 * 16> spark16b_state{};   // +0x30D4
    std::array<int32_t, 5> spark16b_owner{};    // +0x3214
    std::array<int32_t, 5 * 10> spark10c_x{}, spark10c_y{};   // +0x322C + 8i, +0x3230 + 8i (type 0x36: falling)
    std::array<int32_t, 5 * 10> spark10c_state{};   // +0x33BC
    std::array<int32_t, 5> spark10c_owner{};    // +0x3484
    std::array<int32_t, 5 * 8> spark8_x{}, spark8_y{};   // +0x2884 + 8i, +0x2888 + 8i
    std::array<int32_t, 5 * 8> spark8_state{};  // +0x29C4 (-1 off; else counts 1..7 round)
    std::array<int32_t, 5> spark8_owner{};      // +0x2A64 the boss group's index
    std::array<int32_t, 5 * 16> spark16_x{}, spark16_y{};   // +0x2A7C + 8i, +0x2A80 + 8i
    std::array<int32_t, 5 * 16> spark16_state{};   // +0x2CFC
    std::array<int32_t, 5> spark16_owner{};     // +0x2E3C
    std::array<int32_t, 5 * 10> spark10_x{}, spark10_y{};   // +0x349C + 8i, +0x34A0 + 8i (type 0x38: rising)
    std::array<int32_t, 5 * 10> spark10_state{};   // +0x362C
    std::array<int32_t, 5> spark10_owner{};     // +0x36F4
    std::array<int32_t, 30> x{}, y{};  // +0x24A0 + 8i, +0x24A4 + 8i
    std::array<int32_t, 30> timer{};   // +0x2590 + 4i (0 = free)
    // 15 bursts of up to 8 pieces of debris (0x821D8010)
    std::array<int32_t, 15> burst_kind{};       // +0x7E4 (-1 free; 0, 1, 2 = 40, 80, 120 pixels across)
    std::array<int32_t, 15 * 8> piece_x{}, piece_y{};   // +0x820 + 64s + 8k, +0x824 + ... (pixels)
    std::array<int32_t, 15 * 8> piece_state{};  // +0xBE0 + 32s + 4k (-1 at the start)
    std::array<int32_t, 15> burst_timer{};      // +0xDC0 (pieces << the frame rate)
    std::array<int32_t, 15> burst_count{};      // +0xDFC pieces
    // +0xE38..+0x148C as words: 15 trails (0x821D8138): kinds +0xE38, pieces x/y +0xE6C + 8i, states
    // +0x1230 + 4i (i = slot * 8 + 1..n: a slot's last runs into the next, the very last onto state 0),
    // timers +0x1414, counts +0x1450
    std::array<int32_t, (0x148C - 0xE38) / 4> trail_raw{};
    // +0x148C..+0x1770 as words: 5 rows of 9 (0x821D82A0): kind and flags +0x148C + 0x24s, x/y
    // +0x1540 + 0x48s, states +0x16A8 + 0x24s, timers +0x175C
    std::array<int32_t, (0x1770 - 0x148C) / 4> row_raw{};
    // +0x1CC8..+0x1EF8 as words: 2 clouds (0x821D86B8), 17 words a slot: kind and flags +0x1CC8, x/y
    // +0x1D50 + 0x88s, states +0x1E60, timers +0x1EE8, counts +0x1EF0
    std::array<int32_t, (0x1EF8 - 0x1CC8) / 4> cloud_raw{};
    // +0x1EF8..+0x2428 as words: 2 wide clouds (0x821D87D8), 41 words a slot: kind and flags +0x1EF8,
    // x/y +0x2040 + 0x148s, states +0x22D0, timers +0x2418, counts +0x2420
    std::array<int32_t, (0x2428 - 0x1EF8) / 4> wide_raw{};
    // +0xA0..+0x3AC as words: 15 shard bursts (0x821D7E30): kinds +0xA0, up to 5 shards x/y +0xDC + 40s + 8j
    // (more run on into the next slot), timers +0x334, counts +0x370
    std::array<int32_t, (0x3AC - 0xA0) / 4> shards_raw{};
    // +0x3AC..+0x7E4 as words: 15 rays (0x821D7F28): kinds +0x3AC, 8 points x/y +0x3E8 + 64s + 8j, timers +0x7A8
    std::array<int32_t, (0x7E4 - 0x3AC) / 4> rays_raw{};
    // +0x1978..+0x1AA0 as words: 2 stars (0x821D84B0), 9 words a slot: kinds +0x1978 (2, then 1 for each
    // point), x/y +0x19C0 + 72s + 8j (j 0 the centre), states +0x1A50 + 36s + 4j, timers +0x1A98
    std::array<int32_t, (0x1AA0 - 0x1978) / 4> star_raw{};
    // +0x2428..+0x24A0 as words: 3 diamonds (0x821D88F8): 4 corners +0x2428 + 32s, angles +0x2488, flags
    // +0x2494 (-1 free, then 0)
    std::array<int32_t, (0x24A0 - 0x2428) / 4> diamond_raw{};
    // the next boss-spark set (0-4) of each kind: 10b +0x2880, 8 +0x2A78, 16 +0x2E50, 16b +0x3228,
    // 10c +0x3498, 10 +0x3708 (the main-group hit 0x821F3180 takes one when a boss part breaks)
    int32_t next_10b = 0, next_8 = 0, next_16 = 0, next_16b = 0, next_10c = 0, next_10 = 0;
    // the stage end (0x821D8AF0 starts it, 0x821DB908 runs it): +0x370C..+0x3968 as words: [0] the
    // state, [1..50] 50 blasts' kinds (-1 free; [1] the first, the others 0x821D8BB8's), [51..150] their
    // x, y in pixels (the first's the point the farthest enemy is picked from, in 1/256 until state 4);
    // +0x3968 its timer; +0x3980 16 sparks of 10 words (0x82213EB0 sets, 0x82212BD8 moves them on)
    std::array<int32_t, (0x3968 - 0x370C) / 4> end_raw{};
    int32_t end_3968 = 0, end_3c28 = 0;
    std::array<int32_t, 160> end_sparks{};
    // 5 rings of 8 sparks (0x821D83B0)
    std::array<int32_t, 5> ring_kind{};         // +0x1770 (-1 free; 0, 1, 2 = radius 20, 42, 70)
    std::array<int32_t, 5 * 8> ring_x{}, ring_y{};   // +0x1784 + 64s + 8k, +0x1788 + ... (pixels)
    std::array<int32_t, 5 * 8> ring_state{};    // +0x18C4 + 32s + 4k (-1 at the start)
    std::array<int32_t, 5> ring_timer{};        // +0x1964 (0 at the start)
    // +0x1AA0..+0x1CC8 as words: 2 slots of 17 pieces (not made by anything ported yet): kinds
    // +0x1AA0 + 68s, x/y +0x1B28 + 0x88s (+8: the pieces), states +0x1C38 + 68s, timers +0x1CC0
    std::array<int32_t, (0x1CC8 - 0x1AA0) / 4> slots17_raw{};
    // the "chain x10" popups (0x821D8C20 through the global 0x8256D848, which points here)
    std::array<int32_t, 10> chain_timer{};      // +0x3C00
    // the word at offset off as the original lays it out (nullptr: not modelled; the halfword
    // commands +0x396C aren't words)
    int32_t* word(uint32_t off);
};


// the global 0x8256D848 points at the explosions object: its +0x3C00 timers are the "chain x10" popups
using PopupsGuess = ExplosionsGuess;

// 8 lock-ons (the dispatcher's second argument): which enemy each one holds
struct LockOnsGuess {
    // the player's shots (ship 0 0x821F5DD0): kind (0 = none, 1-6: the reach in shot_tables::kShotBox),
    // where it is and where it was last frame
    std::array<int32_t, 10> shot{};    // +0x00
    std::array<int32_t, 20> shot_xy{};      // +0x28 (x, y) pairs
    std::array<int32_t, 20> shot_prev{};    // +0x78 (x, y) pairs
    std::array<int32_t, 10> shot_speed{};   // +0xC8 how far up a shot goes a frame (at 30 frames a second)
    int32_t shots_spent_f0 = 0;        // +0xF0 shots that hit something (held to shot_tables::kCap[player +0x28])
    std::array<int32_t, 8> kind{};     // +0x4FC (0 attached group, 1 main group, -1 none)
    std::array<int32_t, 8> group{};    // +0x53C
    std::array<int32_t, 8> enemy{};    // +0x55C
    std::array<int32_t, 8> f_5dc{};    // +0x5DC
    // ship 4's lock-ons: two lists of 20 (group, enemy), held while the list's state is 5-9
    std::array<int32_t, 2> ship4_state{};    // +0x648
    std::array<int32_t, 40> ship4_group{};   // +0x7EC
    std::array<int32_t, 40> ship4_enemy{};   // +0x88C
    // ship 9's one shot: x, y, last frame's x, y, speed (0 = none), and "ready to fire" (+0xAC8..+0xADC)
    std::array<int32_t, 6> ship9_shot{};
    int32_t twin_f4 = 0;               // +0xF4 ship 0's twin shots (levels 4 on): which side goes first (0/1)
    int32_t cooldown_f8 = 0;           // +0xF8 frames until ship 0 may fire again
    int32_t f_150 = 0, f_1f8 = 0, f_644 = 0, f_68c = 0, f_af0 = 0, f_10a4 = 0;   // other ships' timers (count down)
    std::array<int32_t, 3> f_abc{};    // +0xABC timers (count down)
    int32_t fired_11bc = 0;            // +0x11BC shots fired (30 bits, wraps)
    std::array<int32_t, 8> ship3_5fc{}, ship3_61c{};   // +0x5FC, +0x61C: ship 3's lock-ons count down and spin while it holds fire
    // every other word of the object (0x1200 bytes), as the original lays it out: ships 1-8's state
    // the port has no names for yet (the weapons reset 0x82228508 writes them)
    static constexpr uint32_t kSize = 0x1200;
    std::array<int32_t, kSize / 4> rest{};
    int32_t* word(uint32_t off);                 // the word at off (named or not; nullptr past the end)
    void set_byte(uint32_t off, uint8_t v);      // one byte of it (big-endian, as the original)
};

constexpr int kGroupCount = 200;
using EnemyGroups = std::array<EnemyGroup, kGroupCount>;
// groups attached to a main group (escorts? shields?), linked both ways through slots[0]
constexpr int kAttachedCount = 100;
using AttachedGroups = std::array<EnemyGroup, kAttachedCount>;

// the controller (0x8246BD80's object: +0x30 stick x, +0x34 stick y as floats, +0x14 the buttons:
// 1 up, 2 down, 4 left, 8 right)
struct PadGuess {
    float stick_x = 0, stick_y = 0;
    uint32_t buttons = 0;              // vtable +0x14 (pad 0): held (platform/pad.h's bits)
    uint32_t buttons_18 = 0;           // vtable +0x18 (pad 0): pressed this frame (X / Y fire once a press)
};
// the input object 0x821A7568 (0x8256D798): +0xC8 buttons pressed this frame (a byte), +0xD0/+0xD4
struct InputGuess {
    uint8_t pressed_c8 = 0;
    int32_t f_d0 = 0, f_d4 = 0;
};
// globals the player update uses
struct PlayerGlobalsGuess {
    int32_t g_d808 = 0, g_e12c = 0;    // 0x8256D808, 0x8256E12C: the wait after coming in is (e12c - d808 + 50) when e12c is the bigger
    int32_t g_e138 = 0;                // 0x8256E138 frames of play (0x820E6928 counts it; d808 = it in 30ths of a second)
    int32_t toggle_wait_f5d4 = 0;      // 0x8256F5D4 frames left after the toggle
    int32_t mirror_dc78 = 0;           // 0x8256DC78 (the 0x8256D800 object's +0x478): a copy of the player's +0x224
};

struct EnemyContext {
    EnemyWorld* world = nullptr;
    EnemyGroups* groups = nullptr;     // the stage's +0x38
    AttachedGroups* attached = nullptr;   // the stage's +0x3C
    PlayerGuess* player = nullptr;
    int32_t game_mode_guess = 0;       // the global 0x8256D7D8 (16 = ?)
    int32_t* edge_margin_guess = nullptr;   // the global 0x8256D7A0 (command 0x06 sets 0x3200 in mode 16)
    LockOnsGuess* locks = nullptr;
    ExplosionsGuess* explosions = nullptr;
    ScoreGuess* score = nullptr;
    PopupsGuess* popups = nullptr;
    PadGuess* pad = nullptr;
    InputGuess* input = nullptr;
    PlayerGlobalsGuess* pglobals = nullptr;
    int32_t g_d804_guess = 0;
    int32_t g_stage_e140 = 0;          // 0x8256E140 the stage number (9999: the music mode)          // the global 0x8256D804 (2 or 3: the ship drawn at 3x from +0x5D: a wide layout?)
    int32_t flag_8256f604_guess = 0;   // the byte 0x8256F604 (boss 0x48 plays sound 8 when it's 0)     // the global 0x8256D848
};

// kill rewards (rewards.cpp)
void add_score(ScoreGuess& s, int64_t n);                                     // 0x82243678
void popup_chain(EnemyContext& c);                                            // 0x821D8C20
void chain_kill(EnemyContext& c);                                             // 0x822436C8
void add_burst(EnemyContext& c, int32_t kind, int32_t x, int32_t y, int32_t pieces);   // 0x821D8010
void revenge_shot(EnemyContext& c, int32_t x, int32_t y);                     // 0x821C2108
void add_ring(EnemyContext& c, int32_t kind, int32_t x, int32_t y);           // 0x821D83B0
void add_big_explosion(EnemyContext& c, int32_t kind, int32_t x, int32_t y);  // 0x821D7DC0
void stage_clear(EnemyContext& c, int32_t y);                                 // 0x821D8A58
void bgm_fade_ms(EnemyContext& c, int32_t ms);                                // 0x821B9030
void add_pending(EnemyContext& c, const uint16_t* cmd);                       // 0x821A7E70

// 0x821B3460: one enemy script command (cmd[1] = its code): the commands below, and
// 0x71-0x74 clear main groups by type, 0x75 the attached groups, 0x76-0x83 flags and sound
void run_enemy_command(EnemyContext& c, const uint16_t* cmd);
void run_pending(EnemyContext& c);   // 0x821B4690 (each frame): the delayed entries of code 0x81
void add_explosion(EnemyContext& c, int32_t x, int32_t y);                    // 0x821D89C0
void free_enemy_group(EnemyContext& c, EnemyGroup& g);                        // 0x821D3308
void explosions_reset(ExplosionsGuess& e);   // 0x821D7950: every list empty (a stage starts, the classic opening)
void start_end_sparks(EnemyWorld& w, std::array<int32_t, 160>& s);   // 0x82213EB0: the 16 end sparks start
// 0x8221CC40: the ship comes in (rules 0: from the left; 7: classic, in place; else from the right,
// or late = 0x8221CBE0: straight in); keep 1 keeps the ship, its +0x28 and the lives
void ship_start(EnemyContext& c, int32_t ship, int32_t keep, bool late);
void unlink_enemy_group(EnemyContext& c, EnemyGroup& g);                      // 0x821D24D8
void release_lock(EnemyContext& c, int32_t kind, int32_t group, int32_t enemy);   // 0x8222CF38
void release_group_locks(EnemyContext& c, EnemyGroup& g);                     // 0x822296D0

// per-frame movers of main groups (0x822434B8 picks one by type)
void move_0c(EnemyContext& c, EnemyGroup& g);   // 0x8222FAC0
void move_26(EnemyContext& c, EnemyGroup& g);   // 0x82234338
void move_2c(EnemyContext& c, EnemyGroup& g);   // 0x82235560
void move_50(EnemyContext& c, EnemyGroup& g);   // 0x82242DC8
void move_08(EnemyContext& c, EnemyGroup& g);   // 0x8222F5C0
void move_13(EnemyContext& c, EnemyGroup& g);   // 0x82231888 (types 0x13, 0x14)
void move_16(EnemyContext& c, EnemyGroup& g);   // 0x82235910
void move_28(EnemyContext& c, EnemyGroup& g);   // 0x82234658
void move_29(EnemyContext& c, EnemyGroup& g);   // 0x82234BA0 (types 0x29, 0x2A)
void move_2b(EnemyContext& c, EnemyGroup& g);   // 0x822353C8
void move_3c(EnemyContext& c, EnemyGroup& g);   // 0x822369E8
void move_1a(EnemyContext& c, EnemyGroup& g);   // 0x82232378
void move_27(EnemyContext& c, EnemyGroup& g);   // 0x82234458
void move_2e(EnemyContext& c, EnemyGroup& g);   // 0x8223C240
void move_05(EnemyContext& c, EnemyGroup& g);   // 0x8222EB48
void move_1b(EnemyContext& c, EnemyGroup& g);   // 0x82232598
void move_2d(EnemyContext& c, EnemyGroup& g);   // 0x82230300
void move_11(EnemyContext& c, EnemyGroup& g);   // 0x82231628 (types 0x11, 0x12)
void move_17(EnemyContext& c, EnemyGroup& g);   // 0x82235AF8
void move_23(EnemyContext& c, EnemyGroup& g);   // 0x822356A0
void move_5b(EnemyContext& c, EnemyGroup& g);   // 0x82243258
int32_t step_min1(EnemyContext& c, int32_t speed);                  // 0x8222D7D0
void add_cloud(EnemyContext& c, int32_t x, int32_t y);               // 0x821D86B8
void add_wide_cloud(EnemyContext& c, int32_t x, int32_t y);          // 0x821D87D8
void drop_item(EnemyContext& c, int32_t x, int32_t y);               // 0x8221B7E8
bool stage_may_end(EnemyContext& c);                                  // 0x82213608
void start_stage_end(EnemyContext& c, int32_t x, int32_t y);         // 0x821D8AF0
bool in_triangle(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t cx, int32_t cy, int32_t px, int32_t py);   // 0x821DD448
void add_trail(EnemyContext& c, int32_t kind, int32_t x, int32_t y, int32_t n);   // 0x821D8138
void add_row(EnemyContext& c, int32_t x, int32_t y);                             // 0x821D82A0
void add_shards(EnemyContext& c, int32_t kind, int32_t x, int32_t y, int32_t n);  // 0x821D7E30
void add_rays(EnemyContext& c, int32_t kind, int32_t x, int32_t y);              // 0x821D7F28
void add_star(EnemyContext& c, int32_t x, int32_t y);                            // 0x821D84B0
void add_diamond(EnemyContext& c, int32_t x, int32_t y);                         // 0x821D88F8
void add_three_bursts(EnemyContext& c, int32_t x, int32_t y);                    // 0x821D8C98
// 0x821F3180: a ship-0 shot hit enemy k of main group g at (x, y): its damage and kill effects by type
// (the attached groups' twin is shot_hit_attached 0x821F5B20)
void shot_hit_main(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y);
bool main_hit(EnemyContext& c, EnemyGroup& g, int32_t k, bool centred = false, int32_t dmg = 0x14, bool at_enemy = false, bool pods7 = false, int32_t part37 = 0, bool kill9 = false);   // 0x821F3180's outcome (true: a spark; centred: ships 1-8 play 0x6C in the middle; dmg: ships 0-1 0x14, 2 9, 3 0x1E; at_enemy: ship 5's sounds where the enemy is; pods7: ship 7's pods' outcome 0x82169B10 (dmg 1): 0x37's core and parts wear 10, 0x47 leaves the groups it holds; part37: 0x37's parts wear this (ship 8: 1); kill9: ship 9's 0x821E9660, every hit kills)
void ship1_beams(EnemyContext& c);  // 0x822038A0: ship 1's two beams against every enemy
void ship1_move(EnemyContext& c);    // 0x82229C48's ship 1: the beams' heads, length and end
void ship1_fire(EnemyContext& c);    // 0x8222B0C0's ship 1: a new beam
void ship2_waves(EnemyContext& c);   // 0x8220A858
void ship2_move(EnemyContext& c);    // 0x82229C48's ship 2: the waves rise and spread
void ship2_fire(EnemyContext& c);    // 0x8222B0C0's ship 2: a new wave
void ship3_fire(EnemyContext& c);    // 0x8222B0C0's ship 3 (fire held): lock on, then the webs
void ship3_move(EnemyContext& c);    // 0x82229C48's ship 3: the webs home in
void ship4_fire(EnemyContext& c);    // 0x8222B0C0's ship 4: a bomb
void ship4_move(EnemyContext& c);    // 0x82229C48's ship 4: the bombs fly, burst and shrink
void ship5_fire(EnemyContext& c);    // 0x8222B0C0's ship 5: three groups of shots
void ship5_move(EnemyContext& c);    // 0x82229C48's ship 5: they fly until off screen
void ship6_fire(EnemyContext& c);    // 0x82161A60: fire held this frame
void ship6_move(EnemyContext& c);    // 0x82166708: the beam's energy and its timed entries
void ship6_hits(EnemyContext& c);    // 0x82161EF8: the field's tick on every enemy it touches
void ship9_hits(EnemyContext& c);    // 0x821EB9B8: ship 9's (and up) one shot, nearest hit (ship 0's sweep)
void ship8_fire(EnemyContext& c);    // 0x82172408: fire held this frame (+0x1170)
void ship8_move(EnemyContext& c);    // 0x821796C0: the beams' length and their four segments from the ship
void ship8_beams(EnemyContext& c);   // 0x82172620: ship 1's beam sweep on the four (wear 5)
void ship7_fire(EnemyContext& c);    // 0x82166C98: two shots, then the pods' (lock-ons +0xF88 / +0xFC0)
void ship7_move(EnemyContext& c);    // 0x82166E78: the trail, the pods along it, the shots up
void ship7_hits(EnemyContext& c);    // 0x821722F0: the shots (and, while the ship is in play, the pods) pierce
// ship 7's sweep of the main groups for a shot (or a pod: touch_only, the hit where it is)
void ship7_sweep_main(EnemyContext& c, int32_t x, int32_t y, int32_t px, int32_t py, bool pods,
                      const std::function<void(int32_t, int32_t, const int32_t*)>& hit);
void ship5_attached_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y);   // 0x821FC828
void ship5_main_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y);       // 0x821FA568
bool ship3_lockable(const EnemyGroup& g, int32_t k);   // 0x822299F8
void ship3_hits(EnemyContext& c);    // 0x821EFF18: the webs hit their targets
void ship4_main_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y);       // 0x821DE1D8
struct Ship4Hit { int32_t kind = -1, group = -1, enemy = -1, x = 0, y = 0, dist = 0; };
bool ship4_sweep(EnemyContext& c, int n, const std::function<void()>& wall, Ship4Hit& hit);   // (ship0.cpp)
bool ship5_sweep(EnemyContext& c, int grp, int j, Ship4Hit& hit);   // 0x821FC9F8's sweep of ship 5's shot (false: the 0x1F wall took it)
void ship5_hits(EnemyContext& c);   // 0x821FC9F8
void ship4_hits(EnemyContext& c);    // 0x821E0540: the bombs fly, burst and pull
void ship4_attached_hit(EnemyContext& c, EnemyGroup& g, int32_t k, int32_t x, int32_t y);   // 0x821E0298
void bomb(EnemyContext& c, int32_t power);   // 0x821D4320: every enemy on the screen loses power hp
void dispatch_ships(EnemyContext& c);        // 0x821DE040: the bomb while it lasts, then the ship's shots
void near_miss(EnemyContext& c);             // 0x82243790: a shielded shot brushed past the ship
void shot_hit_ship(EnemyContext& c, EnemyGroup& g, int32_t k);   // 0x8221D1C0: attached shot k of g hit the ship
// 0x8221EE48: the collision's result (kind -1 none, 0 a shot, 1 an enemy, 2 a bunker): the ship dies
void player_hit(EnemyContext& c, int32_t x, int32_t y, int32_t kind, int32_t group, int32_t enemy);
bool fire_held(EnemyContext& c);             // 0x82229790: a fire button is held
void fire_shots(EnemyContext& c);            // 0x8222B0C0: the weapons' timers, and new shots while fire is held
void move_shots(EnemyContext& c);           // 0x82229C48: the ship's shots move (ships 1-8 not ported yet)
void sparks_tick(EnemyContext& c);           // 0x821DDB38: the ricochet sparks' timers count down
void weapons_reset(EnemyContext& c);         // 0x82228508: the weapons start over (stage end, a death)
void groups_expire(EnemyContext& c);         // 0x821D78D0: groups whose time is up go (0x821D36E0 attached, 0x821D3C30 main)
void items_update(EnemyContext& c);          // 0x8221CE50: the dropped items drift, home in and are picked up
void level_up(EnemyContext& c);              // 0x8221B8C0: an item picked up: the weapon a level up (1000 points at the top)
struct DrawList;
void draw_sparks(EnemyContext& c, DrawList& d, int32_t dim);   // 0x821DDB68: the ricochet sparks in the ship's shape
void draw_items(EnemyContext& c, DrawList& d);                 // 0x8221C968: the dropped items
void draw_ship7_pods(EnemyContext& c, DrawList& d, int32_t dim, int32_t wait);   // 0x82166A48: ship 7's pods
void draw_ship4_rings(EnemyContext& c, DrawList& d, int32_t dim);   // 0x822287E8: ship 4's lock-on rings
// 0x8221BB98: the ship (its type, at x, y in pixels, tilted by the speed), its level-up marks; mode 1: as
// the stage-end picture draws it
void draw_ship(EnemyContext& c, DrawList& d, int32_t ship, int32_t x, int32_t y, int32_t tilt, int32_t dim, int32_t mode);
void draw_end_sparks(EnemyContext& c, DrawList& d, const std::array<int32_t, 160>& sp, int32_t t, int32_t fade);   // 0x82212BF8
void draw_stage_end(EnemyContext& c, DrawList& d, int32_t dim);   // 0x821DB528: the stage-end picture
void draw_shots(EnemyContext& c, DrawList& d, int32_t dim);       // 0x82228978: the ship's shots and lock-ons
void draw_explosions(EnemyContext& c, DrawList& d, int32_t dim);  // 0x821D9F90: the explosions object's effects
void draw_enemy_fx(EnemyContext& c, DrawList& d, int32_t dim);    // 0x821CB618: some types' bursts, rings and arcs
void draw_enemy_shots(EnemyContext& c, DrawList& d, int32_t dim); // 0x821CBE18: the enemies' shots
void draw_enemies(EnemyContext& c, DrawList& d, int32_t dim);     // 0x821C2720: the enemies, by type
void update_explosions(EnemyContext& c);     // 0x821D8D00: the explosions' pieces step on, the timed ones go off
void stage_end(EnemyContext& c);             // 0x821DB908: the stage clear, enemy by enemy (player +0x1C8 set)
void end_blast(ExplosionsGuess& e, EnemyWorld& w, int32_t kind, int32_t x, int32_t y);   // 0x821D8BB8
void collide_player(EnemyContext& c);        // 0x8221F2C8: the ship against the enemies, their shots, the bunkers
void head_between(EnemyGroup& g, const int32_t* a, const int32_t* b);          // 0x821B0100
int32_t ray_hit(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t px, int32_t py, int32_t vx, int32_t vy,
                int32_t* out);                          // 0x821DD6A0
void head_for(EnemyGroup& g, int32_t x, int32_t y, int32_t tx, int32_t ty, int32_t sp);   // 0x821B05C0
bool held_still(const PlayerGuess& pl, int32_t type);   // 0x8222D830: skipped while +0x1BC counts down
void move_group(EnemyContext& c, EnemyGroup& g);        // 0x822434B8: the mover for its type
void move_main_groups(EnemyContext& c);                 // 0x822435C8: every main group, once a frame
void move_02(EnemyContext& c, EnemyGroup& g);   // 0x8222D908 (the classic formation)
void move_06(EnemyContext& c, EnemyGroup& g);   // 0x8222ED80
void move_07(EnemyContext& c, EnemyGroup& g);   // 0x8222F298
void move_0a(EnemyContext& c, EnemyGroup& g);   // 0x8222F7A0
void move_0d(EnemyContext& c, EnemyGroup& g);   // 0x8222FB60
void move_0e(EnemyContext& c, EnemyGroup& g);   // 0x82230550
void move_0f(EnemyContext& c, EnemyGroup& g);   // 0x82230D20
void move_10(EnemyContext& c, EnemyGroup& g);   // 0x822312E8
void move_0b(EnemyContext& c, EnemyGroup& g);   // 0x82235D50
void move_18(EnemyContext& c, EnemyGroup& g);   // 0x82231A68
void move_19(EnemyContext& c, EnemyGroup& g);   // 0x82232028
void move_32(EnemyContext& c, EnemyGroup& g);   // 0x822360B8
void move_33(EnemyContext& c, EnemyGroup& g);   // 0x82236BB0
void move_34(EnemyContext& c, EnemyGroup& g);   // 0x822371D8
void move_35(EnemyContext& c, EnemyGroup& g);   // 0x82237840
void move_36(EnemyContext& c, EnemyGroup& g);   // 0x82237DF0
void move_37(EnemyContext& c, EnemyGroup& g);   // 0x82238860
void move_38(EnemyContext& c, EnemyGroup& g);   // 0x822395D0
void move_46(EnemyContext& c, EnemyGroup& g);   // 0x82239D08
void move_47(EnemyContext& c, EnemyGroup& g);   // 0x8223AEC0
void move_48(EnemyContext& c, EnemyGroup& g);   // 0x8223C440
void move_4b(EnemyContext& c, EnemyGroup& g);   // 0x82240DD0
// the attached groups' first pass (0x821D1EB8: by type; attached_moves.cpp)
void move_snake(EnemyContext& c, int32_t& st, int32_t* x, int32_t* y, int32_t& sx, int32_t& sy, int32_t px, int32_t py);   // 0x821CD168
void move_a02(EnemyContext& c, EnemyGroup& g);   // 0x821CD7F8
void move_a04(EnemyContext& c, EnemyGroup& g);   // 0x821CDBE8
void move_a01(EnemyContext& c, EnemyGroup& g);   // 0x821CDFA8 (types 1, 6, 7, 0x1D, 0x30)
void move_a03(EnemyContext& c, EnemyGroup& g);   // 0x821CD948
void move_a05(EnemyContext& c, EnemyGroup& g);   // 0x821CDD10
void move_a08(EnemyContext& c, EnemyGroup& g);   // 0x821CE2B0 (types 8, 0x0A-0x0D, 0x0F-0x13, 0x19, 0x1A, 0x21, 0x23, 0x33)
void move_a09(EnemyContext& c, EnemyGroup& g);   // 0x821CE4D8
void move_a0e(EnemyContext& c, EnemyGroup& g);   // 0x821CE710
bool home_step(EnemyContext& c, int32_t& x, int32_t& y, int32_t& sx, int32_t& sy, int32_t& n, int32_t px, int32_t py);   // 0x821CD4E8
void move_a14(EnemyContext& c, EnemyGroup& g);   // 0x821CE8C8 (types 0x14, 0x15, 0x28, 0x2D)
void move_a16(EnemyContext& c, EnemyGroup& g);   // 0x821CEAD0 (types 0x16, 0x18)
void move_a17(EnemyContext& c, EnemyGroup& g);   // 0x821CEC58
void move_a1b(EnemyContext& c, EnemyGroup& g);   // 0x821CEFB8 (types 0x1B, 0x29, 0x31, 0x34)
void move_a1c(EnemyContext& c, EnemyGroup& g);   // 0x821CF140
void move_a1e(EnemyContext& c, EnemyGroup& g);   // 0x821CF308
void move_a1f(EnemyContext& c, EnemyGroup& g);   // 0x821CF538
void move_a20(EnemyContext& c, EnemyGroup& g);   // 0x821CF9A0
bool slow_step(EnemyContext& c, int32_t& x, int32_t& y, int32_t& sx, int32_t& sy, int32_t& n);   // 0x821CD6E8
void move_a22(EnemyContext& c, EnemyGroup& g);   // 0x821D1B40
void move_a24(EnemyContext& c, EnemyGroup& g);   // 0x821CFCC8
void move_a25(EnemyContext& c, EnemyGroup& g);   // 0x821CFEC0
void move_a26(EnemyContext& c, EnemyGroup& g);   // 0x821D0050
void move_a27(EnemyContext& c, EnemyGroup& g);   // 0x821D01E8
void move_a2e(EnemyContext& c, EnemyGroup& g);   // 0x821D0638
void move_a2f(EnemyContext& c, EnemyGroup& g);   // 0x821D08B0
void move_a32(EnemyContext& c, EnemyGroup& g);   // 0x821D0B20
void move_a2a(EnemyContext& c, EnemyGroup& g);   // 0x821D0D50
void move_a2b(EnemyContext& c, EnemyGroup& g);   // 0x821D1150
void move_a2c(EnemyContext& c, EnemyGroup& g);   // 0x821D1508
void move_a35(EnemyContext& c, EnemyGroup& g);   // 0x821D18C0
void move_a36(EnemyContext& c, EnemyGroup& g);   // 0x821D1CE0
void move_attached_groups(EnemyContext& c);       // 0x821D1EB8: attached pass 1, every attached group's mover, once a frame
// speeds 0x200 on the longer axis from (x, y) towards (tx, ty), in proportion on the other (inline in the original)
void aim_speed(int32_t tx, int32_t ty, int32_t x, int32_t y, int32_t& sx, int32_t& sy, int32_t speed);   // (the firing aims; "speed" on the longer axis)
void aim_200(int32_t tx, int32_t ty, int32_t x, int32_t y, int32_t& sx, int32_t& sy);

// the player (player.cpp)
void pad_steer(EnemyContext& c);       // 0x8221D430: the pad sets the ship's speed
int32_t ship5_aim(EnemyContext& c);    // 0x8221CA68: ship 5's wanted heading from the pad (-1: none)
void ship8_tilt(EnemyContext& c);      // 0x82172480: ship 8's tilt (player +0x50C, -0x200..0x200)
void update_player(EnemyContext& c);   // 0x8221D730: once a frame: coming in, steering, bunkers, dying, respawn
void ship0_shots(EnemyContext& c);     // 0x821F5DD0: ship 0's shots against everything (the nearest hit counts)
void shot_hit_attached(EnemyContext& c, EnemyGroup& g, int32_t enemy, int32_t x, int32_t y, bool one_hit = false);   // 0x821F5B20
void ricochet(EnemyContext& c, int32_t x, int32_t y);   // 0x821DD9F0: a shot bounced off at (x, y)

// attached pass 2, the firing (attached_fire.cpp)
void fire_a01(EnemyContext& c, EnemyGroup& g);   // 0x821B9098
void fire_a02(EnemyContext& c, EnemyGroup& g);   // 0x821B9368
void fire_a03(EnemyContext& c, EnemyGroup& g);   // 0x821B9628
void fire_a04(EnemyContext& c, EnemyGroup& g);   // 0x821B9788
void fire_a05(EnemyContext& c, EnemyGroup& g);   // 0x821B98C8
void fire_a06(EnemyContext& c, EnemyGroup& g);   // 0x821B9A00
void fire_a07(EnemyContext& c, EnemyGroup& g);   // 0x821B9BE8
void fire_a08(EnemyContext& c, EnemyGroup& g);   // 0x821B9E40
void fire_a09(EnemyContext& c, EnemyGroup& g);   // 0x821BA168
void fire_a0a(EnemyContext& c, EnemyGroup& g);   // 0x821BA458
void fire_a0b(EnemyContext& c, EnemyGroup& g);   // 0x821BA688
void fire_a0c(EnemyContext& c, EnemyGroup& g);   // 0x821BA8C0
void fire_a0d(EnemyContext& c, EnemyGroup& g);   // 0x821BAC18
void fire_a0e(EnemyContext& c, EnemyGroup& g);   // 0x821BAF30
void fire_a0f(EnemyContext& c, EnemyGroup& g);   // 0x821BB168
void fire_a10(EnemyContext& c, EnemyGroup& g);   // 0x821BB4C0
void fire_a11(EnemyContext& c, EnemyGroup& g);   // 0x821BB878
void fire_a12(EnemyContext& c, EnemyGroup& g);   // 0x821BBBC8
void fire_a13(EnemyContext& c, EnemyGroup& g);   // 0x821BBFD8
void fire_a14(EnemyContext& c, EnemyGroup& g);   // 0x821BC218
void fire_a15(EnemyContext& c, EnemyGroup& g);   // 0x821BC590
void fire_a16(EnemyContext& c, EnemyGroup& g);   // 0x821BC810
void fire_a17(EnemyContext& c, EnemyGroup& g);   // 0x821BCBA0
void fire_a18(EnemyContext& c, EnemyGroup& g);   // 0x821BCFC0
void fire_a19(EnemyContext& c, EnemyGroup& g);   // 0x821BD320
void fire_a1a(EnemyContext& c, EnemyGroup& g);   // 0x821BD758
void fire_a1b(EnemyContext& c, EnemyGroup& g);   // 0x821BDBE8
void fire_a1c(EnemyContext& c, EnemyGroup& g);   // 0x821BE060
void fire_a1d(EnemyContext& c, EnemyGroup& g);   // 0x821BE428
void fire_a1e(EnemyContext& c, EnemyGroup& g);   // 0x821BE638
void fire_a1f(EnemyContext& c, EnemyGroup& g);   // 0x821BE7E8
void fire_a20(EnemyContext& c, EnemyGroup& g);   // 0x821BE960
void fire_a21(EnemyContext& c, EnemyGroup& g);   // 0x821BEBE8
void fire_a22(EnemyContext& c, EnemyGroup& g);   // 0x821BEE38
void fire_a23(EnemyContext& c, EnemyGroup& g);   // 0x821BF170
void fire_a24(EnemyContext& c, EnemyGroup& g);   // 0x821BF468
void fire_a25(EnemyContext& c, EnemyGroup& g);   // 0x821BF7B0
void fire_a26(EnemyContext& c, EnemyGroup& g);   // 0x821BFA70
void fire_a27(EnemyContext& c, EnemyGroup& g);   // 0x821BFBE8
void fire_a28(EnemyContext& c, EnemyGroup& g);   // 0x821BFE00
void fire_a29(EnemyContext& c, EnemyGroup& g);   // 0x821BFFF8
void fire_a2a(EnemyContext& c, EnemyGroup& g);   // 0x821C04F0
void fire_a2b(EnemyContext& c, EnemyGroup& g);   // 0x821C07B8
void fire_a2c(EnemyContext& c, EnemyGroup& g);   // 0x821C09A8
void fire_a2d(EnemyContext& c, EnemyGroup& g);   // 0x821C0B98
void fire_a2e(EnemyContext& c, EnemyGroup& g);   // 0x821C0D78
void fire_a2f(EnemyContext& c, EnemyGroup& g);   // 0x821C0FB8
void fire_a30(EnemyContext& c, EnemyGroup& g);   // 0x821C1148
void fire_a31(EnemyContext& c, EnemyGroup& g);   // 0x821C1360
void fire_a32(EnemyContext& c, EnemyGroup& g);   // 0x821C1748
void fire_a33(EnemyContext& c, EnemyGroup& g);   // 0x821C1948
void fire_a34(EnemyContext& c, EnemyGroup& g);   // 0x821C1C80
void fire_a35(EnemyContext& c, EnemyGroup& g);   // 0x821C1F40
void fire_attached_groups(EnemyContext& c);   // 0x821C2278
void move_49(EnemyContext& c, EnemyGroup& g);   // 0x8223E4A0
void move_4a(EnemyContext& c, EnemyGroup& g);   // 0x82240190
void move_5a(EnemyContext& c, EnemyGroup& g);   // 0x82242EE0
void move_1c(EnemyContext& c, EnemyGroup& g);   // 0x822327D0
void move_1d(EnemyContext& c, EnemyGroup& g);   // 0x82232BB8
void move_1e(EnemyContext& c, EnemyGroup& g);   // 0x82232F70 (types 0x1E, 0x1F)
void move_20(EnemyContext& c, EnemyGroup& g);   // 0x82233400
void move_21(EnemyContext& c, EnemyGroup& g);   // 0x82233A98
void move_22(EnemyContext& c, EnemyGroup& g);   // 0x82233F80
int32_t turret_frame(int32_t upside_down, int32_t angle);   // (0x82231628) the sprite for an aim angle

int32_t rand_below(EnemyWorld& w, int32_t n);       // 0x82213138: rand % n (unsigned)
void play_se(EnemyWorld& w, int32_t id);            // 0x821B8F58 (nothing for -1)
void play_se_at(EnemyWorld& w, int32_t id, int32_t a, int32_t b, int32_t c);   // 0x821B8F88 (its own volume/pan?)

// the commands (cmd = the script command's words); each takes the first free group, if any
bool is_hard_guess(int32_t difficulty);              // 0x822135E8: 2 or 4

void enemy_02(EnemyContext& c, const uint16_t* cmd);   // 0x821A7FD0
void enemy_05(EnemyContext& c, const uint16_t* cmd);   // 0x821A87D8
void enemy_06(EnemyContext& c, const uint16_t* cmd);   // 0x821A89F8
void enemy_07(EnemyContext& c, const uint16_t* cmd);   // 0x821A8D18
void enemy_08(EnemyContext& c, const uint16_t* cmd);   // 0x821A90C0
void enemy_0a(EnemyContext& c, const uint16_t* cmd);   // 0x821A9510
void enemy_0b(EnemyContext& c, const uint16_t* cmd);   // 0x821AE858
void enemy_0c(EnemyContext& c, const uint16_t* cmd);   // 0x821A9660
void enemy_0d(EnemyContext& c, const uint16_t* cmd);   // 0x821B17D8
void enemy_0e(EnemyContext& c, const uint16_t* cmd);   // 0x821A9758
void enemy_0f(EnemyContext& c, const uint16_t* cmd);   // 0x821A9A88
void enemy_10(EnemyContext& c, const uint16_t* cmd);   // 0x821A9C08
void enemy_11(EnemyContext& c, const uint16_t* cmd);   // 0x821A9D60
void enemy_12(EnemyContext& c, const uint16_t* cmd);   // 0x821A9F50
void enemy_13(EnemyContext& c, const uint16_t* cmd);   // 0x821AA140
void enemy_14(EnemyContext& c, const uint16_t* cmd);   // 0x821AA558
void enemy_16(EnemyContext& c, const uint16_t* cmd);   // 0x821B1AE8
void enemy_18(EnemyContext& c, const uint16_t* cmd);   // 0x821AA970
void enemy_19(EnemyContext& c, const uint16_t* cmd);   // 0x821AACE0
void enemy_1a(EnemyContext& c, const uint16_t* cmd);   // 0x821AAE98
void enemy_1b(EnemyContext& c, const uint16_t* cmd);   // 0x821AAFF0
void enemy_1c(EnemyContext& c, const uint16_t* cmd);   // 0x821AB1B0
void enemy_1d(EnemyContext& c, const uint16_t* cmd);   // 0x821AB588
void enemy_1e(EnemyContext& c, const uint16_t* cmd);   // 0x821AB988
void enemy_1f(EnemyContext& c, const uint16_t* cmd);   // 0x821ABD38
void enemy_20(EnemyContext& c, const uint16_t* cmd);   // 0x821AC0D8
void enemy_21(EnemyContext& c, const uint16_t* cmd);   // 0x821AC508
void enemy_22(EnemyContext& c, const uint16_t* cmd);   // 0x821AC840
void enemy_23(EnemyContext& c, const uint16_t* cmd);   // 0x821AE768
void enemy_24(EnemyContext& c, const uint16_t* cmd);   // 0x821ACB40
void enemy_25(EnemyContext& c, const uint16_t* cmd);   // 0x821ACC48
void enemy_26(EnemyContext& c, const uint16_t* cmd);   // 0x821ACD50
void enemy_27(EnemyContext& c, const uint16_t* cmd);   // 0x821ACF10
void enemy_28(EnemyContext& c, const uint16_t* cmd);   // 0x821AD308
void enemy_29(EnemyContext& c, const uint16_t* cmd);   // 0x821AD740
void enemy_2a(EnemyContext& c, const uint16_t* cmd);   // 0x821ADB90
void enemy_2b(EnemyContext& c, const uint16_t* cmd);   // 0x821ADF90
void enemy_2c(EnemyContext& c, const uint16_t* cmd);   // 0x821AE338
void enemy_32(EnemyContext& c, const uint16_t* cmd);   // 0x821B1E10
void enemy_33(EnemyContext& c, const uint16_t* cmd);   // 0x821AE988
void enemy_34(EnemyContext& c, const uint16_t* cmd);   // 0x821AED58
void enemy_35(EnemyContext& c, const uint16_t* cmd);   // 0x821AEF10
void enemy_36(EnemyContext& c, const uint16_t* cmd);   // 0x821AF2C0
void enemy_37(EnemyContext& c, const uint16_t* cmd);   // 0x821AFB00
void enemy_38(EnemyContext& c, const uint16_t* cmd);   // 0x821AF5A0
void enemy_47(EnemyContext& c, const uint16_t* cmd);   // 0x821B22C0
void enemy_48(EnemyContext& c, const uint16_t* cmd);   // 0x821B2830
void enemy_49(EnemyContext& c, const uint16_t* cmd);   // 0x821B0190
void enemy_4a(EnemyContext& c, const uint16_t* cmd);   // 0x821B0738
void enemy_4b(EnemyContext& c, const uint16_t* cmd);   // 0x821B1000
void enemy_46(EnemyContext& c, const uint16_t* cmd);   // 0x821AFEB8
void enemy_5a(EnemyContext& c, const uint16_t* cmd);   // 0x821B13F0
void enemy_5b(EnemyContext& c, const uint16_t* cmd);   // 0x821B1568

}  // namespace game
