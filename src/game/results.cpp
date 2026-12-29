#include "game/results.h"
#include "game/hit_tables.h"
#include <cstdio>
#include <cstring>
#include <string>

namespace game {

namespace {
constexpr int32_t kCharW = 18;   // 0x82025780
int32_t gene_need(uint32_t level) { return hit_tables::at(0x8202B3C0u + 4 * level); }
const char* str(const TextSource& tx, const char* name, int32_t i) { const char* s = tx.get(name, i); return s ? s : ""; }
std::string fmt_d(const char* f, int64_t v) {   // the text's formats: %d, %lld
    std::string out;
    for (const char* p = f; *p; p++) {
        if (p[0] == '%' && p[1] == 'd') { out += std::to_string(int32_t(v)); p++; }
        else if (p[0] == '%' && p[1] == 'l' && p[2] == 'l' && p[3] == 'd') { out += std::to_string(v); p += 3; }
        else if (p[0] == '%' && p[1] == '%') { out += '%'; p++; }
        else out += *p;
    }
    return out;
}
}  // namespace

void results_records(GameObj& g, const ResultsInputs& in) {
    bool keep = g.i32(0x988) == 3 && g.i32(0x98C) != 0 && in.player_210 == 0;
    int32_t stage = g.i32(0x968);
    if (stage == 9999) {
        g.set64(0x1D48, 0);
        g.set64(0x1D40, g.i64(0xAB0));
        g.set32(0x1D50, g.i32(0xAC4));
        g.set32(0x1D54, g.i32(0xAC8));
        if (keep) {
            if (g.i64(0xAB0) < in.score) g.set64(0xAB0, in.score);
            if (g.i32(0xAC4) < in.chain) g.set32(0xAC4, in.chain);
            if (g.i32(0xAC8) < in.nagoya) g.set32(0xAC8, in.nagoya);
        }
        int32_t n = g.i32(0x99C) + 1;
        g.set32(0x99C, n);
        int32_t most = hit_tables::at(0x820223CCu);
        if (most < n) g.set32(0x99C, most);
        return;
    }
    g.set64(0x1D90, in.total);
    if (g.i32(0x1D98) < in.chain) g.set32(0x1D98, in.chain);
    if (g.i32(0x1D9C) < in.nagoya) g.set32(0x1D9C, in.nagoya);
    uint32_t r = uint32_t(stage) * 0x18;
    if (g.i32(0x1D88) == 0) g.set32(r + 0xADC, 1);
    g.set64(0x1D40, g.i64(r + 0xAD0));
    g.set64(0x1D48, g.i64(r + 0xAD8));
    g.set64(0x1D50, g.i64(r + 0xAE0));
    if (keep) {
        if (g.i64(r + 0xAD0) < in.score) g.set64(r + 0xAD0, in.score);
        if (g.i32(r + 0xAE0) < in.chain) g.set32(r + 0xAE0, in.chain);   // ((stage + 0x74) * 0x18 = r + 0xAE0)
        if (g.i32(r + 0xAE4) < in.nagoya) g.set32(r + 0xAE4, in.nagoya);
    }
}

int32_t results_update(GameObj& g, uint32_t pressed, const ResultsInputs& in, ResultsSound& snd,
                       const std::function<int32_t(int32_t)>& evolve) {
    int32_t f = g.i32(4);
    if (f < 0x79) {
        if (pressed & 0x10) g.set32(4, 0x96), f = 0x96;   // (the sounds look again)
        if (f == 0x1E || f == 0x3C || f == 0x5A || f == 0x78) snd.sound(0x85);
        return -1;
    }
    if (f < 0xD3) {
        if (pressed & 0x10) g.set32(4, 0xD3);
        if (g.u32(0x9A0) >= 0x36) g.set32(4, 0xD3);
        return -1;
    }
    if ((pressed & 0x1FFF0) == 0) return -1;
    if (g.i32(0x1D88) != 0) g.set8(0x1D59, 0);
    uint32_t level = g.u32(0x9A0);
    if (level < 0x36) {
        int64_t need = gene_need(level), pts = need;
        if (in.score < need) pts = in.score + g.i64(0x9A8);
        g.set64(0x9A8, pts);
    }
    if (evolve(8) == -1) {
        if (g.i32(0x1D88) != 0) return g.i32(0x968) == 9999 ? 5 : 10;
        if (evolve(9) == -1) return 0x100;
        int32_t gene = g.i32(0x1DEC);
        if (!(gene == 0x3A || gene == 0x3B || gene == 0x3C)) {   // 0x8217C520
            snd.sound(0x86);
            g.set32(0xAF0 + uint32_t(g.i32(0x968)) * 0x18, 1);
            return 9;
        }
    }
    snd.sound(0x86);
    return 8;
}

int32_t results_next(GameObj& g, ResultsNext& out) {   // 0x82188AB8
    int32_t n = g.i32(0x968);
    if (n >= 0 && n <= 0x1E) {   // the game's stages
        if (n == 0x1E) return 10;
        g.set32(0x968, n + 1);
        g.set32(0x978, n + 1);   // (0x8256E150 = 0x8256E140: the game object's own words)
        g.set32(0x9B4, n + 1);
        out.stop_sounds = true;
        return 2;
    }
    if (n >= 0x1F && n <= 0x4B) {   // the extra levels' stages
        int32_t k = g.i32(0x96C);   // (0x8256E144)
        int32_t played = 0;   // 0x8217EFE8: the level's stages played
        for (int32_t i = 0; i < hit_tables::at(0x82023EF4 + 4 * uint32_t(k)); i++)
            if (g.i32(0xAD8 + 0x18 * uint32_t(hit_tables::at(0x82023F08 + 4 * uint32_t(k)) + i)) != 0) played++;
        int32_t gap = hit_tables::at(0x82023F30);
        bool done = false;
        for (int32_t lv = 0, first = 0x1F, last = gap + 0x21; lv < 5; lv++) {
            if (first <= n && n <= last &&
                (n - first == played - 1 || n == 0x24 || n == 0x2D || n == 0x36 || n == 0x3F || n == 0x48))
                done = true;
            first = last + 1;
            last = first + gap + 2;
        }
        if (done) return 10;
        g.set32(0x968, n + 1);
        g.set32(0x978, n + 1);
        g.set32(0x9BC + 4 * uint32_t(k), n + 1 - hit_tables::at(0x82023F08 + 4 * uint32_t(k)));   // 0x8217F048
        out.stop_sounds = true;
        return 2;
    }
    if (n == 9999) {   // the music mode: back to the game menu
        out.stop_sounds = true;
        out.sound = 0x14;
        out.wipe_to_menu = true;
        return 0x29;
    }
    if (n >= 0x4C && n <= 0xAE) {   // the challenge's stages
        if (n == 0xAE) return 0x27;
        g.set32(0x968, n + 1);
        g.set32(0x978, n + 1);
        g.set32(0x9B8, n + 1 - 0x4C);   // (and 0x82243800(1), 0x82243820(n + 1 - 0x4C): scene 0xB reads +0x9B8)
        out.stop_sounds = true;
        return 0xB;
    }
    out.stop_sounds = true;
    out.sound = 0x14;
    return 0xD;
}

void draw_results(DrawList& d, const TextSource& tx, const GameObj& g, const ResultsInputs& in) {
    int32_t frames = g.i32(4);
    bool newrec = g.i32(0x988) == 3 && g.i32(0x98C) != 0 && in.player_210 == 0 && (uint32_t(frames) & 1) != 0;
    bool music = g.u8(0x1E2C) == 1, challenge = g.u8(0x1E2D) == 1;
    int32_t stage = g.i32(0x968);
    if (frames > 0x1D) {
        const char* t = music ? str(tx, "STR_MUSIC_RESULT", 0) : challenge ? str(tx, "STR_CHALLENGE_RESULT", 0) : str(tx, "STR_STAGE_RESULT", stage);
        draw_text(d, t, 0x280, 0x77, 2, 1, 0, -1, 100);
        d.rect({0x60, 0xAA, 0x49F, 0xAC, 0, 0xFFFFFF, 0}, 1, 0);
    }
    if (frames > 0x3B) {
        draw_text(d, str(tx, "STR_RESULT", 0), 0x280, 0xCA, 1, 1, 0, -1, 100);
        draw_text(d, fmt_d("%d", in.chain).c_str(), 0x280, 0xEC, 1, 1, 0, -1, 100);
        if (newrec && g.i32(0x1D50) < in.chain) draw_text(d, str(tx, "STR_NEW_RECORD", 0), 0x280, 0x10E, 0, 1, 0, -1, 100);
    }
    if (frames > 0x59) {
        draw_text(d, str(tx, "STR_RESULT", 1), 0x280, 0x14F, 1, 1, 0, -1, 100);
        draw_text(d, fmt_d("%d", in.nagoya).c_str(), 0x280, 0x171, 1, 1, 0, -1, 100);
        if (newrec && g.i32(0x1D54) < in.nagoya) draw_text(d, str(tx, "STR_NEW_RECORD", 0), 0x280, 0x193, 0, 1, 0, -1, 100);
    }
    if (frames >= 0x78) {
        const char* t = music ? str(tx, "STR_MUSIC_SCORE", 0) : challenge ? str(tx, "STR_CHALLENGE_SCORE", 0) : str(tx, "STR_STAGE_SCORE", stage);
        draw_text(d, t, 0x280, 0x1E1, 1, 1, 0, -1, 100);
        if (frames < 0x96) draw_text(d, fmt_d("%lld", in.score).c_str(), 0x280, 0x203, 1, 1, 0, -1, 100);
        if (newrec && g.i64(0x1D40) < in.score) draw_text(d, str(tx, "STR_NEW_RECORD", 0), 0x280, 0x225, 0, 1, 0, -1, 100);
    }
    // the bottom and top lines
    const char* info0 = str(tx, "STR_GAME_INFO", 0);
    draw_text(d, info0, 0x60, 0x28A, 0, 0, 0, -1, 100);
    int32_t len0 = int32_t(strlen(info0));
    draw_text(d, fmt_d(str(tx, "STR_GAME_INFO", 1), in.lives).c_str(), kCharW * len0 + 0x6A, 0x285, 1, 0, 0, -1, 100);
    draw_text(d, str(tx, "STR_GAME_INFO", 2), 0x340, 0x3F, 0, 0, 0, -1, 100);
    draw_text(d, fmt_d("%lld", in.total).c_str(), 0x49F, 0x3A, 1, 2, 0, -1, 100);
    if (in.rank != 0) draw_text(d, str(tx, "STR_GAME_INFO", 8), 0x60, 0x3F, 0, 0, 0, -1, 100);
    int32_t x = int32_t(strlen(str(tx, "STR_GAME_INFO", 8))) * kCharW + 0x6A;
    if (in.rank == -2) draw_text(d, "------", x, 0x3A, 1, 0, 0, -1, 100);
    else if (in.rank == -1) draw_text(d, str(tx, "STR_REAL_TIME_RANKING", 2), x, 0x3A, in.language != 5 ? 1 : 0, 0, 0, -1, 100);
    else if (in.rank != 0) draw_text(d, fmt_d(str(tx, "STR_GAME_INFO", 9), in.rank).c_str(), x, 0x3A, 1, 0, 0, -1, 100);
    if (frames > 0x95) {
        uint32_t level = g.u32(0x9A0);
        int32_t t = frames - 0x96;
        if (level < 0x36) {
            int64_t pts = g.i64(0x9A8), need = gene_need(level);
            int32_t filled = int32_t((pts * 0x3F2) / need), add;
            int64_t shown;
            if (pts + in.score < need) {
                add = int32_t((in.score * 0x3F2) / need);
                shown = in.score;
            } else {
                add = 0x3F2 - filled;
                shown = int64_t(gene_need(level)) - g.i64(0x9A8);
            }
            if (t < 0x3C) {
                add = (add * t) / 0x3C;
                shown = (int64_t(t) * shown) / 0x3C;
            }
            d.rect({0xAD, 0x256, add + filled + 0xAD, 0x264, 10, 0xE2, 0}, 1, 0);
            d.rect({0xAD, 0x256, 0x49F, 600, 0, 0xFFFFFF, 0}, 1, 0);
            d.rect({0x49D, 0x256, 0x49F, 0x264, 0, 0xFFFFFF, 0}, 1, 0);
            d.rect({0xAD, 0x262, 0x49F, 0x264, 0, 0xFFFFFF, 0}, 1, 0);
            d.rect({0xAD, 0x256, 0xAF, 0x264, 0, 0xFFFFFF, 0}, 1, 0);
            draw_text(d, str(tx, "STR_GENE", 0), 0x60, 0x253, 0, 0, 0, -1, 100);
            draw_text(d, fmt_d("%lld", in.score - shown).c_str(), 0x280, 0x203, 1, 1, 0, -1, 100);
        } else {
            draw_text(d, fmt_d("%lld", in.score).c_str(), 0x280, 0x203, 1, 1, 0, -1, 100);
        }
        if (frames % 30 < 15) draw_text(d, str(tx, "STR_PRESS_ANY_BUTTON", 0), 0x280, 0x28A, 0, 1, 0, -1, 100);
    }
}

}  // namespace game
