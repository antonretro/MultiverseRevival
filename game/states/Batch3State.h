#pragma once
#include <vector>
#include "game/objects/EnemyGenerator.h"
#include "game/objects/LoopFlag.h"
#include "game/objects/LoopHandler.h"

namespace mvr {

// The objects of "batch 3": Enemy Generator 6012, Grinder V1 3027 (placed like the V2 saw, see LevelViewerObjects.cpp),
// Loop Handler 6014 and Loop Flag 6015. Rules live in game/objects/*; game/states/LevelViewerBatch3.cpp places and runs them.
struct Batch3State {
    std::vector<EnemyGenerator> generators;
    std::vector<LoopHandler> handlers;
    std::vector<LoopFlag> flags;
    int loops = 0;  // how many times a maze loop has sent Mario back (tests)
    void reset() { generators.clear(); handlers.clear(); flags.clear(); loops = 0; }
};

}  // namespace mvr
