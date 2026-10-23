#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace mvr {

// EventObject 6023 Door (v5.22 Door.c). Placed at pixel X/Y (feet, bottom centre).
// Properties: Locked (+0xf4), PairIndex (+0xfc), ResetStage (+0x100), PSwitchDoor (+0x101), StageName.
// Pairing is by equal PairIndex on the stage: FUN_00468fb0 walks the stage's event list and takes the first other
// door with the same PairIndex. A StageName sends the other end to that sub-stage (confirmed as data; confirmed
// pairing rule from the decomp). Status: spatial pairing inferred to be the first match, like the original.
struct DoorInfo {
    float x = 0, y = 0;
    int pair = 0;
    bool locked = false, resetStage = false, pSwitchDoor = false;
    std::string stage;
};

// EventObject 6020 P-Switch. PSwitch::vfunction204 @ 0x0059dd20 sets the stage P timer (+0x11c) to 0x2d0 = 720 ticks
// and plays "Cannon" (confirmed). The timer counts down once per tick (FUN_0047fd30 @ 0x0047fd30, confirmed).
struct PSwitchInfo { float x = 0, y = 0; };

std::vector<DoorInfo> parseDoors(const nlohmann::json& stage);
std::vector<PSwitchInfo> parsePSwitches(const nlohmann::json& stage);

// The first other door with the same PairIndex, or -1. PairIndex values are compared exactly (negative values exist
// in the data and pair the same way; the original only special-cases -1 for the opening animation).
int findDoorPair(const std::vector<DoorInfo>& doors, size_t index);

// "Main" -> 0, "Sub1".."Sub4" -> 1..4, anything else -> -1 (no stage-existence check).
int ownStageNumber(const std::string& name);

// Shared by the renderer/editor: these objects draw themselves in LevelViewerDoors.cpp.
inline bool isDoorObject(const std::string& group, int type) {
    return group == "EventObject" && (type == 6023 || type == 6020);
}

}  // namespace mvr
