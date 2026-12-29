#include "game/stage_script.h"

namespace game {

namespace {
// the name table at 0x8203B2E0 (75 entries)
const char* const kNames[kStageCount] = {
    "level1_stage1.dat", "level1_stage2.dat", "level1_stage3.dat", "level1_stage4.dat", "level1_stage5.dat", "level1_stage6.dat",
    "level2_stage1.dat", "level2_stage2.dat", "level2_stage3.dat", "level2_stage4.dat", "level2_stage5.dat", "level2_stage6.dat",
    "level3_stage1.dat", "level3_stage2.dat", "level3_stage3.dat", "level3_stage4.dat", "level3_stage5.dat", "level3_stage6.dat",
    "level4_stage1.dat", "level4_stage2.dat", "level4_stage3.dat", "level4_stage4.dat", "level4_stage5.dat", "level4_stage6.dat",
    "level5_stage1.dat", "level5_stage2.dat", "level5_stage3.dat", "level5_stage4.dat", "level5_stage5.dat", "level5_stage6.dat",
    "extra1_stage1.dat", "extra1_stage2.dat", "extra1_stage3.dat", "extra1_stage4.dat", "extra1_stage5.dat",
    "extra1_stage6.dat", "extra1_stage7.dat", "extra1_stage8.dat", "extra1_stage9.dat",
    "extra2_stage1.dat", "extra2_stage2.dat", "extra2_stage3.dat", "extra2_stage4.dat", "extra2_stage5.dat",
    "extra2_stage6.dat", "extra2_stage7.dat", "extra2_stage8.dat", "extra2_stage9.dat",
    "extra3_stage1.dat", "extra3_stage2.dat", "extra3_stage3.dat", "extra3_stage4.dat", "extra3_stage5.dat",
    "extra3_stage6.dat", "extra3_stage7.dat", "extra3_stage8.dat", "extra3_stage9.dat",
    "extra4_stage1.dat", "extra4_stage2.dat", "extra4_stage3.dat", "extra4_stage4.dat", "extra4_stage5.dat",
    "extra4_stage6.dat", "extra4_stage7.dat", "extra4_stage8.dat", "extra4_stage9.dat",
    "extra5_stage1.dat", "extra5_stage2.dat", "extra5_stage3.dat", "extra5_stage4.dat", "extra5_stage5.dat",
    "extra5_stage6.dat", "extra5_stage7.dat", "extra5_stage8.dat", "extra5_stage9.dat",
};
}  // namespace

const char* stage_script_name(int stage, bool trial) {
    if (stage < 1 || stage > kStageCount) return nullptr;
    if (trial && stage - 1 == 24) return "trial_level5_stage1.dat";   // 0x82245A08 / 0x82245A20
    return kNames[stage - 1];                                         // 0x822459F0
}


namespace {
// 0x8203B1A4: map list id -> map.bin record (0 none; 1-75 the stages; 76 the boss, 77 its EX)
const char* const kMapNames[78] = {
    nullptr, "level1_stage1.map", "level1_stage2.map", "level1_stage3.map", "level1_stage4.map",
    "level1_stage5.map", "level1_stage6.map", "level2_stage1.map", "level2_stage2.map", "level2_stage3.map",
    "level2_stage4.map", "level2_stage5.map", "level2_stage6.map", "level3_stage1.map", "level3_stage2.map",
    "level3_stage3.map", "level3_stage4.map", "level3_stage5.map", "level3_stage6.map", "level4_stage1.map",
    "level4_stage2.map", "level4_stage3.map", "level4_stage4.map", "level4_stage5.map", "level4_stage6.map",
    "level5_stage1.map", "level5_stage2.map", "level5_stage3.map", "level5_stage4.map", "level5_stage5.map",
    "level5_stage6.map", "level4_stage1EX.map", "level4_stage2EX.map", "level4_stage3EX.map",
    "level4_stage4EX.map", "level4_stage5EX.map", "level4_stage6EX.map", "level1_stage1.map",
    "level1_stage1.map", "level1_stage1.map", "level5_stage1EX.map", "level5_stage2EX.map",
    "level5_stage3EX.map", "level5_stage4EX.map", "level5_stage5EX.map", "level5_stage6EX.map",
    "level1_stage1.map", "level1_stage1.map", "level1_stage1.map", "level7_stage1EX.map", "level7_stage2EX.map",
    "level7_stage3EX.map", "level7_stage4EX.map", "level7_stage5EX.map", "level7_stage6EX.map",
    "level1_stage1.map", "level1_stage1.map", "level1_stage1.map", "level7_stage7EX.map", "level7_stage8EX.map",
    "level1_stage3EX.map", "level1_stage4EX.map", "level1_stage5EX.map", "level1_stage6EX.map",
    "level1_stage1.map", "level1_stage1.map", "level1_stage1.map", "level2_stage1EX.map", "level2_stage2EX.map",
    "level2_stage3EX.map", "level2_stage4EX.map", "level2_stage5EX.map", "level2_stage6EX.map",
    "level1_stage1.map", "level1_stage1.map", "level1_stage1.map", "level0_stage0.map", "level0_stage0EX.map"
};
}  // namespace

const char* map_name(int id) { return id >= 0 && id < 78 ? kMapNames[id] : nullptr; }

StageScript unpack_stage_script(const uint8_t* dat) {
    StageScript s;
    s.count = int16_t(dat[1] << 8 | dat[2]);
    const uint8_t* p = dat + 3;
    for (int32_t i = 0; i < s.count; i++) {
        int n = int8_t(*p++);
        s.starts.push_back(int32_t(s.words.size()));
        for (int k = 0; k < n; k++, p += 2) s.words.push_back(uint16_t(p[0] << 8 | p[1]));
    }
    return s;
}

}  // namespace game
