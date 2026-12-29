// The save (save:\gamedata.bin on the Xbox): 0x13B0 bytes, a 16-byte head (0x05140952, 0x13B0, the byte
// sum of the rest, 0) then the game object's +0x980..+0x1D20 (the settings, the stages' records, the
// genes, the ships ...). Decompiled from the Xbox program: 0x82160568 makes it, 0x82160608 checks it,
// 0x82160660 loads it. The PC keeps the same bytes in one file.
#pragma once
#include "game/game_obj.h"
#include <cstdint>
#include <vector>

namespace game {

constexpr uint32_t kSaveSize = 0x13B0, kSaveFrom = 0x980, kSaveLen = 0x13A0, kSaveMagic = 0x05140952;

std::vector<uint8_t> make_save(const GameObj& g);                  // 0x82160568
bool save_valid(const uint8_t* p, size_t n);                       // 0x82160608
bool load_save(GameObj& g, const uint8_t* p, size_t n);            // 0x82160660's copy (the rest: the caller's)

}  // namespace game
