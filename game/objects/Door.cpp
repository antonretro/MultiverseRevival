#include "game/objects/Door.h"

namespace mvr {

namespace {

float number(const nlohmann::json& o, const char* key, float def) {
    auto it = o.find(key);
    return it != o.end() && it->is_number() ? it->get<float>() : def;
}

bool boolean(const nlohmann::json& o, const char* key, bool def) {
    auto it = o.find(key);
    return it != o.end() && it->is_boolean() ? it->get<bool>() : def;
}

std::string text(const nlohmann::json& o, const char* key) {
    auto it = o.find(key);
    return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
}

}  // namespace

std::vector<DoorInfo> parseDoors(const nlohmann::json& stage) {
    std::vector<DoorInfo> out;
    auto it = stage.find("EventObject");
    if (it == stage.end() || !it->is_array()) return out;
    for (const auto& o : *it) {
        if (!o.is_object() || o.value("Type", 0) != 6023) continue;
        DoorInfo d;
        d.x = number(o, "X", 0);
        d.y = number(o, "Y", 0);
        d.pair = static_cast<int>(number(o, "PairIndex", 0));
        d.locked = boolean(o, "Locked", false);
        d.resetStage = boolean(o, "ResetStage", false);
        d.pSwitchDoor = boolean(o, "PSwitchDoor", false);
        d.stage = text(o, "StageName");
        d.endOfStage = boolean(o, "IsEndOfStage", false);
        out.push_back(std::move(d));
    }
    return out;
}

std::vector<PSwitchInfo> parsePSwitches(const nlohmann::json& stage) {
    std::vector<PSwitchInfo> out;
    auto it = stage.find("EventObject");
    if (it == stage.end() || !it->is_array()) return out;
    for (const auto& o : *it) {
        if (!o.is_object() || o.value("Type", 0) != 6020) continue;
        out.push_back(PSwitchInfo::at(number(o, "X", 0), number(o, "Y", 0)));
    }
    return out;
}

int findDoorPair(const std::vector<DoorInfo>& doors, size_t index) {
    if (index >= doors.size()) return -1;
    const int pair = doors[index].pair;
    for (size_t i = 0; i < doors.size(); ++i)
        if (i != index && doors[i].pair == pair) return static_cast<int>(i);
    return -1;
}

int ownStageNumber(const std::string& name) {
    if (name == "Main") return 0;
    if (name.size() == 4 && name.rfind("Sub", 0) == 0 && name[3] >= '1' && name[3] <= '4')
        return name[3] - '0';
    return -1;
}

}  // namespace mvr
