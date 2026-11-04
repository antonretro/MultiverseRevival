#pragma once
#include <cstddef>
#include <vector>

#include "game/objects/FrozenIce.h"
#include "game/objects/GrowingVine.h"
#include "game/objects/LoopResetter.h"
#include "game/objects/SkyExit.h"
#include "game/objects/YoshiEgg.h"

namespace mvr {

// State of the last object batch (game/states/LevelViewerFinal.cpp): 2017 Vine item, 1015 Sky Exit, 6036 Frozen Ice,
// 6060 Loop Resetter.
struct FinalObjectsState {
    struct Growing { GrowingVine vine; size_t index; };  // index into Batch1State::vines (the placed copy it replaces)
    std::vector<Growing> growing;
    std::vector<FrozenIce> ices;
    std::vector<LoopResetter> resetters;
    std::vector<YoshiEgg> eggs;
    int eggsHatched = 0;
    bool hasSkyExit = false;
    SkyExit skyExit;
    int skyReturns = 0, iceBreaks = 0, mazeResets = 0;  // counters for tests
    void reset() { growing.clear(); ices.clear(); resetters.clear(); eggs.clear(); eggsHatched = 0; hasSkyExit = false; skyReturns = iceBreaks = mazeResets = 0; }
};

}  // namespace mvr
