#pragma once
// Which exit number a pipe exit has. Demo 2.1 [C]: a stage keeps one list of exits (Stage+0x3b4), filled in object order. A pipe with
// UseAsExitIndex adds itself under that number (FUN_00512090, side pipes FUN_00516ec0); an exit marker (1006, MapObjectPipeExit FUN_00519780) adds
// itself under the number of exits already in the list. GameStateBase::FindPipeExit (FUN_005c9d90) takes the first match.
// Our editor also lets a marker name its number (ExitIndex) [ours]; no Demo 2.1 level has that key on a marker.
#include <nlohmann/json.hpp>

namespace mvr::pipeexits {

// The number of map object `o`, with `before` exits listed ahead of it; -1: not an exit.
inline int number(const nlohmann::json& o, int before) {
    if (!o.is_object()) return -1;
    const auto num = [&](const char* key, int def) {
        const auto it = o.find(key);
        return it != o.end() && it->is_number() ? it->get<int>() : def;
    };
    const int type = num("Type", 0);
    if (type == 1006) return num("ExitIndex", before);
    if (type == 1001 || type == 1009) return num("UseAsExitIndex", -1);
    return -1;
}

}  // namespace mvr::pipeexits
