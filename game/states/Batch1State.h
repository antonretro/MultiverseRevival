#pragma once
#include <vector>
#include "game/objects/AngrySun.h"
#include "game/objects/Blooper.h"
#include "game/objects/Boomerang.h"
#include "game/objects/BoomerangBrothers.h"
#include "game/objects/CheckPointFlag.h"
#include "game/objects/CheepCheep.h"
#include "game/objects/DryBone.h"
#include "game/objects/FireBar.h"
#include "game/objects/Fireball.h"
#include "game/objects/FireBrothers.h"
#include "game/objects/HammerBro.h"
#include "game/objects/HeavyBrothers.h"
#include "game/objects/Lakitu.h"
#include "game/objects/Podoboo.h"
#include "game/objects/SledgeBrothers.h"
#include "game/objects/SpinySpike.h"
#include "game/objects/Thwomp.h"
#include "game/objects/VineLadder.h"

namespace mvr {

// The objects of "batch 1" and expanded enemies/vehicles.
// Their rules live in game/objects/*; game/states/LevelViewerBatch1.cpp places, runs and draws them.
struct Batch1State {
    std::vector<FireBar> fireBars;
    std::vector<Podoboo> podoboos;
    std::vector<Thwomp> thwomps;
    std::vector<DryBone> dryBones;
    std::vector<HammerBro> hammerBros;
    std::vector<ThrownHammer> hammers;
    std::vector<SpinySpike> spinySpikes;
    std::vector<FireBrothers> fireBros;
    std::vector<Fireball> fireBalls;
    std::vector<BoomerangBrothers> boomerangBros;
    std::vector<Boomerang> boomerangs;
    std::vector<SledgeBrothers> sledgeBros;
    std::vector<HeavyBrothers> heavyBros;  // 3077 / 3078 / 3079
    std::vector<Blooper> bloopers;
    std::vector<CheepCheep> cheepCheeps;
    std::vector<Lakitu> lakitus;
    std::vector<LakituCloud> clouds;
    std::vector<AngrySun> suns;  // 3061
    std::vector<CheckPointFlag> flags;
    std::vector<VineLadder> vines;
    std::vector<SignArrow> signs;       // 6022
    std::vector<SignArrow> startSigns;  // 6021
    int vine = -1;                      // index of the vine Mario hangs on, -1 = none
    bool climbMoving = false;
    int regrab = 0;                     // ticks before he can grab a vine again after letting go
};

}  // namespace mvr
