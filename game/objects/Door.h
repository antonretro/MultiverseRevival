#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include "game/objects/CarryBody.h"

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
    bool endOfStage = false;  // IsEndOfStage (Door +0x150): going through clears the stage
};

// EventObject 6020 P-Switch. PSwitch::vfunction204 @ 0x0059dd20 sets the stage P timer (+0x11c) to 0x2d0 = 720 ticks
// and plays "Cannon" (confirmed). The timer counts down once per tick (FUN_0047fd30 @ 0x0047fd30, confirmed).
// It is a physics object (v7.8 PSwitch): carried like a shell and let go with the same messages as the POW (0x37 kick,
// 0x6c / 0x6d, 0x56 / 0x57; PSwitch::vfunction53 @00456ed0 [C]), falling and bouncing as CarryBody [C]. It is pressed
// by message 0x38 only while its flag this[1]+4 is 0, which the press sets: once per switch [C]; that 0x38 is the stomp
// from above is [I]. A throw does not press it (vfunction131 sends 0x5a / 2, never 0x38) [C].
struct PSwitchInfo : CarryBody {
    bool pressed = false;
    static PSwitchInfo at(float px, float py) { PSwitchInfo s; s.x = px; s.y = py; return s; }
};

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
