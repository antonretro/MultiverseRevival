#pragma once
#include <vector>
#include "game/objects/CheckPointFlag.h"
#include "game/objects/DryBone.h"
#include "game/objects/FireBar.h"
#include "game/objects/HammerBro.h"
#include "game/objects/Podoboo.h"
#include "game/objects/Thwomp.h"
#include "game/objects/VineLadder.h"

namespace mvr {

// The objects of "batch 1" (the most-used ones the first rebuild lacked): Fire Bar 3006, Podoboo 3007, Thwomp 3024,
// Dry Bone 3025, Hammer Bro 3015, Checkpoint 6018, Vine 6019, Start Point Sign 6021, Sign 6022. Their rules live in
// game/objects/*; game/states/LevelViewerBatch1.cpp places, runs and draws them. (The 10 / 30 / 50 Coin items are
// Item::Kind::BigCoin.)
struct Batch1State {
    std::vector<FireBar> fireBars;
    std::vector<Podoboo> podoboos;
    std::vector<Thwomp> thwomps;
    std::vector<DryBone> dryBones;
    std::vector<HammerBro> hammerBros;
    std::vector<ThrownHammer> hammers;
    std::vector<CheckPointFlag> flags;
    std::vector<VineLadder> vines;
    std::vector<SignArrow> signs;       // 6022
    std::vector<SignArrow> startSigns;  // 6021
    int vine = -1;                      // index of the vine Mario hangs on, -1 = none
    bool climbMoving = false;
    int regrab = 0;                     // ticks before he can grab a vine again after letting go
};

}  // namespace mvr
