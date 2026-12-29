// Stage scripts (script.bin: level1_stage1.dat ...): the timed event list of each stage.
// Decompiled from the Xbox program; verified against it by bench/tests/stage_script.cpp.
//
// File layout: u8 version (1), s16 count (big endian), then count commands:
//   u8 n, then n big-endian 16-bit words: word 0 = time, word 1 = command code, then arguments.
// Every frame the game runs each command whose time has come (0x822163F0), handing it to
// 0x821B3460 and 0x822157F0 (codes 0x6E..0xCE; 200..206 go to 0x82212180).
#pragma once
#include <cstdint>
#include <vector>

namespace game {

constexpr int kStageCount = 75;   // 1..30 main levels, 31..75 the five extra sets of 9

// 0x821A76B8 (the name it chooses): stage 1..75; the trial version plays its own stage 25
const char* stage_script_name(int stage, bool trial);
const char* map_name(int id);   // 0x821A7678's names (0x8203B1A4)

// 0x82212888 Invinf_LoadScript (the unpacking; it refuses stage 0 and stages over 174 only): the commands' words one after another, and where
// each command starts in them. count is the file's count as stored (negative = no commands).
// Command lengths must be 0..127 (the original walks backwards on a negative length).
struct StageScript {
    int32_t count = 0;
    std::vector<uint16_t> words;
    std::vector<int32_t> starts;
};
StageScript unpack_stage_script(const uint8_t* dat);

}  // namespace game
