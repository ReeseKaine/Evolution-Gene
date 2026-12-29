// The stage generator (scene 0xB): see generator.h.
#include "game/generator.h"
#include <cstdio>
#include <cstring>
#include "data/bbx.h"
#include "game/draw.h"
#include "game/text.h"

namespace game {

namespace {
// 0x82038838: the challenges' rows: first, last (1-based), 3D, 3D background, map set kind, boss kind,
// +0x18, time limit (s)
constexpr int32_t kRows[19][8] = {
    {1, 5, 0, -1, 0, -1, 1, 40},   {6, 10, 0, -1, 0, 0, 1, 50},   {11, 15, 0, -1, 1, 0, 1, 50},
    {16, 20, 0, -1, 0, 1, 1, 50},  {21, 25, 0, -1, 1, 1, 1, 50},  {26, 30, 1, 0, 0, 2, 1, 60},
    {31, 35, 1, 0, 2, 2, 1, 60},   {36, 40, 1, 0, 1, 2, 1, 60},   {41, 50, 1, 0, 0, 2, 1, 60},
    {51, 55, 1, 1, 2, 2, 1, 60},   {56, 60, 1, 1, 1, 2, 1, 60},   {61, 65, 1, 1, 2, 3, 1, 50},
    {66, 70, 1, 1, 2, 3, 1, 60},   {71, 75, 1, 1, 2, 3, 1, 70},   {76, 80, 1, 1, 1, 3, 1, 70},
    {81, 85, 1, 1, 2, 3, 2, 60},   {86, 90, 1, 1, 2, 3, 2, 70},   {91, 95, 1, 1, 2, 3, 3, 60},
    {96, 99, 1, 1, 2, 3, 3, 70},
};
constexpr int32_t kBgm[6] = {15, 16, 18, 19, 21, 22};   // 0x82038A98
// 0x82546748 / 0x825467B0: the challenge's bosses (2D, 3D)
const char* const kBoss2D[26] = {
    "b_011.dat", "b_007.dat", "b_009.dat", "b_010.dat", "b_012.dat", "b_013.dat", "b_014.dat", "b_008.dat",
    "b_001.dat", "b_002.dat", "b_003.dat", "b_004.dat", "b_005.dat", "b_006.dat", "b_011.dat", "b_011.dat",
    "b_011.dat", "b_011.dat", "b_011.dat", "b_011.dat", "b_011.dat", "b_011.dat", "b_011.dat", "b_011.dat",
    "b_011.dat", "b_011.dat"};
const char* const kBoss3D[26] = {
    "3Db_011.dat", "3Db_007.dat", "3Db_009.dat", "3Db_010.dat", "3Db_012.dat", "3Db_013.dat", "3Db_014.dat",
    "3Db_008.dat", "3Db_001.dat", "3Db_002.dat", "3Db_003.dat", "3Db_004.dat", "3Db_005.dat", "3Db_006.dat",
    "3Db_015.dat", "3Db_016.dat", "3Db_017.dat", "3Db_018.dat", "3Db_019.dat", "3Db_020.dat", "3Db_021.dat",
    "3Db_022.dat", "3Db_023.dat", "3Db_024.dat", "3Db_025.dat", "3Db_026.dat"};
// 0x82546B28 / 0x82546B60 / 0x82546BC0: the music stage's bosses (2D by 14, 3D by 24, 3D 'U' / 'N')
const char* const kMusicBoss2D[14] = {"b_001.dat", "b_013.dat", "b_002.dat", "b_005.dat", "b_012.dat",
                                      "b_009.dat", "b_006.dat", "b_007.dat", "b_008.dat", "b_014.dat",
                                      "b_003.dat", "b_010.dat", "b_004.dat", "b_011.dat"};
const char* const kMusicBoss3D[24] = {
    "3Db_011.dat", "3Db_007.dat", "3Db_009.dat", "3Db_010.dat", "3Db_012.dat", "3Db_013.dat",
    "3Db_014.dat", "3Db_008.dat", "3Db_001.dat", "3Db_002.dat", "3Db_003.dat", "3Db_004.dat",
    "3Db_005.dat", "3Db_006.dat", "3Db_015.dat", "3Db_016.dat", "3Db_017.dat", "3Db_018.dat",
    "3Db_019.dat", "3Db_020.dat", "3Db_021.dat", "3Db_022.dat", "3Db_024.dat", "3Db_025.dat"};
const char* const kMusicBossUN[2] = {"3Db_023.dat", "3Db_026.dat"};
constexpr int32_t kPieceKind[24] = {1, 2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                                    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1};   // 0x820396B0
constexpr int32_t kMapWidth[3] = {32, 32, 32};    // 0x820396A4 (x 0x180 rows: each map's buffer)
constexpr int32_t kJump[4] = {0, 0x8E, 4, 167};   // 0x82039728: the waves start again (command 4, time 167)
constexpr int32_t kEnd[2] = {0, 0x8F};            // 0x82039738
const char16_t kUnknownTitle[] = u"UNKNOWN TITLE", kUnknownArtist[] = u"UNKNOWN ARTIST";   // 0x82546CE0 / CE4

int32_t be32(const uint8_t* p) { return int32_t(uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]); }
}  // namespace

uint32_t Generator::rand() {
    seed_ = seed_ * 0x41C64E6Du + 0x3039u;
    return seed_ >> 4 & 0x7FFFFFF;
}

const std::u16string& Generator::title() const {
    static const std::u16string unknown(kUnknownTitle);
    return song_.title.empty() ? unknown : song_.title;
}
const std::u16string& Generator::artist() const {
    static const std::u16string unknown(kUnknownArtist);
    return song_.artist.empty() ? unknown : song_.artist;
}

// 0x82244358: a piece's commands onto the script, their times made absolute; unless forced, only while
// the script has room (0x1EFF commands, 0x35FC words, the time 0x6C77). 2 added, 0 no room, -1 no piece.
int32_t Generator::append(const std::string& name, bool force) {
    const uint8_t* p = data::bbx_data(arc_, name.c_str());
    if (!p) return -1;
    int16_t count = int16_t(p[1] << 8 | p[2]);
    int32_t words = 0;
    const uint8_t* q = p + 3;
    for (int32_t i = 0; i < count; i++) {
        int8_t n = int8_t(*q);
        words += n;
        q += 1 + n * 2;
    }
    if (!force && (e4_ + count > 0x1EFF || dc_ + words > 0x35FC || e0_ > 0x6C77)) return 0;
    StageScript& s = out.script;
    q = p + 3;
    for (int32_t i = 0; i < count; i++) {
        int8_t n = int8_t(*q++);
        int32_t start = dc_;
        s.starts.push_back(start);
        for (int32_t k = 0; k < n; k++, q += 2, dc_++) s.words.push_back(uint16_t(q[0] << 8 | q[1]));
        if (n > 0) {
            int16_t delta = int16_t(s.words[size_t(start)]);
            s.words[size_t(start)] = uint16_t(e0_);
            e0_ += delta;
        }   // (no words: the original reads a word not yet written, 0, so the time stays)
    }
    e4_ += count;
    s.count = e4_;
    return 2;
}

// 0x822444C0 / 0x82244548: one command of the program's own
void Generator::add_command(const int32_t* w, int32_t n) {
    StageScript& s = out.script;
    s.starts.push_back(dc_);
    int32_t start = dc_;
    for (int32_t k = 0; k < n; k++, dc_++) s.words.push_back(uint16_t(w[k]));
    int16_t delta = int16_t(s.words[size_t(start)]);
    s.words[size_t(start)] = uint16_t(e0_);
    e0_ += delta;
    e4_++;
    s.count = e4_;
}

void Generator::setup(const uint8_t* arc, int32_t mode, int32_t challenge, uint32_t seed, const GenSong& song) {
    out = GeneratedStage{};
    arc_ = arc;
    mode_ = mode;
    challenge_ = challenge;
    song_ = song;
    ti_ = ai_ = add_ = 0;
    letter_ = piece_ = 0;
    map_at_[0] = map_at_[1] = map_at_[2] = 0;
    if (mode == 1) {   // 0x82243AD8: the row the challenge is in
        seed_ = seed & 0xFFFF;
        int32_t r = -1;
        for (int32_t i = 0; i < 19; i++)
            if (kRows[i][0] <= challenge + 1 && challenge + 1 <= kRows[i][1]) { r = i; break; }
        if (r < 0) r = 0;   // (the original reads before the table)
        std::memcpy(row_, kRows[r], sizeof row_);
        out.time_limit = row_[7];
        out.f68c = row_[6];
    }
    // 0x82244690
    dc_ = e0_ = e4_ = ec_ = 0;
    out.script = StageScript{};
    e8_ = 0xA7;
    uint32_t a, b;   // the two numbers that choose the opening pieces
    if (mode == 0) {   // 0x822457C0: the title's first and last letters
        int32_t t = int32_t(song_.length_ms) / 1000 % 60 / 10;   // (the player's length is signed)
        out.three_d = t % 2 == 1;
        a = title().front(), b = title().back();
    } else {           // 0x82243D28
        out.three_d = row_[2] == 1;
        if (row_[2] == 1) out.bg3d_parity = row_[3] % 2;
        a = uint16_t(rand());
        b = uint16_t(rand());
        out.bgm = kBgm[rand() % 6];
    }
    // 0x82546820 / 0x82546920: the background piece (bg, then vi), 0x82546A18 / 0x82546AA0: the start (sc)
    char name[32];
    if (!out.three_d) {
        uint32_t k = a % 63;
        std::snprintf(name, sizeof name, k < 21 ? "bg_%03u.dat" : "vi_%03u.dat", k < 21 ? k + 1 : k - 20);
    } else {
        uint32_t k = a % 61;
        std::snprintf(name, sizeof name, k < 19 ? "3Dbg_%03u.dat" : "3Dvi_%03u.dat", k < 19 ? k + 1 : k - 18);
    }
    append(name, false);
    std::snprintf(name, sizeof name, "%ssc_%03u.dat", out.three_d ? "3D" : "", b % 34 + 1);
    append(name, false);
    e0_ += 0xA7;
    out.map_count = 0;   // (0x822438F0: +0x144 = 0)
    phase_ = 0;
}

// 0x82244000 / 0x822458B0 (0x822456B0): the boss's piece
std::string Generator::boss_name() {
    uint32_t n = uint16_t(ec_);
    if (mode_ == 1) return out.three_d ? kBoss3D[n % 26] : kBoss2D[n % 26];
    if (!out.three_d) return kMusicBoss2D[n % 14];
    std::string r;
    char16_t c = song_.title.empty() ? 0 : song_.title[0];
    if (c == u'U' || c == u'u') r = kMusicBossUN[0];
    else if (c == u'N' || c == u'n') r = kMusicBossUN[1];
    else r = kMusicBoss3D[n % 24];
    int32_t p = int32_t(song_.length_ms) / 1000 % 60 % 10 % 2;
    out.bg3d_parity = p == 1 ? 0 : 1;
    return r;
}

// 0x82244848: one piece of waves; when none fits, the jump back, then the boss (or the end)
int32_t Generator::script_step() {
    uint32_t a, b;
    if (e0_ < e8_) {
        if (mode_ == 0) {   // 0x822452B0
            a = uint16_t(title()[size_t(ti_)] + add_);
            b = uint16_t(artist()[size_t(ai_)] + add_);
            ec_ = int16_t(a);
        } else {            // 0x82243DE0
            a = uint16_t(rand());
            b = uint16_t(rand());
        }
    } else {
        e8_ = e0_ + 100;
        a = 0x30, b = 1;    // 0x82245350
    }
    char name[32];
    std::snprintf(name, sizeof name, "%s%03u.dat", out.three_d ? "3D" : "", (a * b & 0x1FF) + 1);
    if (append(name, false) == 2) {
        if (mode_ == 0) {   // 0x82245368: the next letters
            if (++ti_ >= int32_t(title().size())) {
                ti_ = 0;
                add_ = add_ + 1 < 0x200 ? add_ + 1 : 0;
            }
            ai_ = ai_ + 1 < int32_t(artist().size()) ? ai_ + 1 : 0;
        }
        return 2;
    }
    add_command(kJump, 4);
    out.loop_time = e0_;
    out.loop_command = e4_;
    if (mode_ == 1) {   // 0x82243E20: the boss
        int32_t k = row_[5];
        static const uint32_t kMod[4] = {7, 13, 19, 25};
        if (k == -1) ec_ = 0x1B;
        else if (k >= 0 && k <= 3) ec_ = int32_t(rand() % kMod[k]) + 1;
        else ec_ = 0;
        if (ec_ == 0x1B) {   // 0x82243F30: none; the stage ends there
            add_command(kEnd, 2);
            return 0;
        }
    }
    append(boss_name(), true);
    return 0;
}

// 0x82243B98 / 0x82245190: the map set, then the maps (or none)
void Generator::choose_letter() {
    if (mode_ == 1) {
        uint32_t k = uint32_t(row_[4]);
        if (k == 0) letter_ = int32_t(rand() % 5) + 5;
        else if (k == 1) letter_ = int32_t(rand() % 5);
        else if (k == 2) letter_ = int32_t(rand() % 10);
        else letter_ = 0;
    } else {
        uint32_t sum = 0;
        for (char16_t c : title()) sum += c;
        letter_ = int32_t(uint16_t(sum) % 10);
    }
    if (letter_ < 10) {
        maps_start();
        phase_ = 1;
    } else {
        phase_ = 2;
    }
}

// 0x82244A50: three empty maps of 32 x 0x180
void Generator::maps_start() {
    out.map_count = 3;
    out.map_sizes.assign(3, {0, 0});
    out.maps.assign(3, {});
    for (int32_t i = 0; i < 3; i++) {
        out.maps[size_t(i)].assign(size_t(kMapWidth[i] * 0x180), 0);
        map_at_[i] = 0;
    }
    piece_ = 0;
    if (mode_ == 0) {   // 0x82245438, 0x82245648
        int32_t n = int32_t(artist().size());
        ai_ = n < 1 ? 0 : n - 1;
        ti_ = 0;
        uint32_t sum = 0;
        for (char16_t c : title()) sum += c;
        f804_ = int32_t(song_.length_ms + uint16_t(sum));
    } else {
        f804_ = int32_t(rand());
    }
}

// 0x82244B78: a map piece below the others (a map with no width or rows drops that map)
void Generator::map_piece(const std::string& name) {
    const uint8_t* p = data::bbx_data(arc_, name.c_str());
    if (!p) return;
    int32_t n = be32(p + 4);
    const uint8_t* q = p + 8;
    for (int32_t i = 0; i < n && i < 3; i++) {
        int32_t w = be32(q), h = be32(q + 4);
        q += 8;
        std::vector<int8_t>& m = out.maps[size_t(i)];
        if (w == 0 || h == 0 || m.empty()) {
            m.clear();
            continue;
        }
        for (int32_t r = 0, at = 0; r < h; r++, at += w)
            for (int32_t k = 0; k < w; k++) {
                uint32_t o = uint32_t(map_at_[i] + at + k);
                if (o < uint32_t(kMapWidth[i] * 0x180)) m[o] = int8_t(*q);
                q++;
            }
        map_at_[i] += h * w;
        out.map_sizes[size_t(i)].first = w;
        out.map_sizes[size_t(i)].second += h;
    }
}

// 0x82244D00: the map pieces, 24 of them: x_000, x_999, 21 chosen, x_000
int32_t Generator::map_step() {
    std::string name;
    int32_t kind = kPieceKind[piece_];
    if (kind == -1) {
        int32_t num;
        if (mode_ == 0) num = int32_t((uint32_t(artist()[size_t(ai_)]) + title()[size_t(ti_)]) % 60) + 1;   // 0x822454B8
        else num = int32_t(rand() % 60) + 1;                                                              // 0x82243F50
        if (num == 0x1B) num = 0x3D;
        if (letter_ > 4) num = 1;
        char b[24];
        std::snprintf(b, sizeof b, "%c_%03d.map", 'a' + letter_, num);
        name = b;
    } else {
        static const char* const kEnds[3] = {"_000.map", "_000.map", "_999.map"};
        name = std::string(1, char('a' + letter_)) + kEnds[kind];
    }
    if (!out.three_d) {
        map_piece(name);
    } else {   // 0x820ED7B8 / 0x820ED880: the 3D background's pieces, top down
        int32_t i = 0x17 - piece_;
        out.bg3d_names[size_t(i)] = name[0] > '`' && name[0] < 'f' ? "a" + name.substr(2, 3) : "notuse";   // ("a" and the number)
        out.bg3d_seed = f804_ < 0 ? -1 : f804_;
    }
    if (++piece_ < 24) {
        if (mode_ == 0) {   // 0x82245578
            if (++ti_ >= int32_t(title().size())) {
                ti_ = 0;
                add_ = add_ + 1 < 0x200 ? add_ + 1 : 0;
            }
            if (--ai_ < 0) {
                int32_t n = int32_t(artist().size());
                ai_ = n < 1 ? 0 : n - 1;
            }
        }
        return 2;
    }
    return 0;
}

int32_t Generator::step() {
    if (phase_ == 0) {
        if (script_step() != 2) choose_letter();
    } else if (phase_ == 1) {
        if (map_step() != 2) phase_ = 2;
    }
    if (phase_ == 2) out.ready = true;
    return phase_;
}

void draw_generate_wait(DrawList& d, const TextSource& tx) {
    const char* kName = "STR_GENERATE_WAIT";
    int32_t n = tx.count(kName);
    constexpr int32_t kLine = 42;   // 0x8202578C
    for (int32_t i = 0; i < n; i++) {
        const char* s = tx.get(kName, i);
        if (!s) continue;
        int32_t y = kLine * i - int32_t(uint32_t(kLine * n) >> 1) + 0x168;
        draw_text(d, s, 0x280, y, 3, 1, 0, -1, 100);
    }
}

}  // namespace game
