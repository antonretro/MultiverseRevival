#pragma once
#include <algorithm>
#include <nlohmann/json.hpp>

namespace mvr {

// Where a Piranha Plant stands on a pipe. A pipe is two tiles wide and the plant's X is its middle, so on an upright pipe the
// spot is the mouth's middle: pipe X * 16 + 16. Every one of the ~294 plants on object pipes in the shipped levels is there
// (+16; five are 1-2 px off) [C]. Our editor snapped to one tile's middle (+8 / +24), half a pipe to the side.
inline bool isPipePlant(int type) { return type == 3003 || type == 3026 || type == 3051 || type == 3084; }

namespace pipeplant {
// An upright MapObject pipe (1001, mouth on top). Direction 0 / absent is the old UpToDown key.
inline bool upright(const nlohmann::json& o) {
    if (!o.is_object() || o.value("Type", 0) != 1001) return false;
    const int dir = o.value("Direction", 0);
    return dir == 1 || (dir == 0 && o.value("UpToDown", true));
}

// A sideways pipe (1009) with "LeftToRight" false: its mouth, at (X, Y), looks right and the body runs left (Demo 2.1
// FUN_00516ec0: mouth 13 / 29, body cells X-1 .. X-16 until one is taken [C]). Absent = true: mouth on the left.
inline bool runsLeft(const nlohmann::json& o) {
    if (!o.is_object() || o.value("Type", 0) != 1009) return false;
    const auto it = o.find("LeftToRight");
    return it != o.end() && it->is_boolean() && !it->get<bool>();
}

// The editor puts a plant down on tile (tx, ty): the tile above a mouth, or any tile of the pipe itself, means that pipe.
// False: no upright pipe there.
inline bool spotFor(const nlohmann::json& stage, int tx, int ty, double& x, double& y) {
    const auto it = stage.find("MapObject");
    if (it == stage.end() || !it->is_array()) return false;
    for (const auto& p : *it) {
        if (!upright(p)) continue;
        const int px = p.value("X", 0), py = p.value("Y", 0), len = std::max(1, p.value("Length", 0) > 0 ? p.value("Length", 0) : 2);
        if (tx < px || tx > px + 1 || ty < py - 1 || ty >= py + len) continue;
        x = px * 16.0 + 16.0;
        y = py * 16.0;
        return true;
    }
    return false;
}

// Levels already saved with a plant on one half of the mouth: the X to show and play it at (the file is not changed). Only when
// it stands exactly on the mouth at a tile's middle and is alone on that pipe, so two plants side by side stay as designed.
inline double centredX(const nlohmann::json& stage, const nlohmann::json& plant) {
    const double x = plant.value("X", 0.0), y = plant.value("Y", 0.0);
    if (!isPipePlant(plant.value("Type", 0)) || plant.value("Direction", 0) != 0) return x;
    const auto it = stage.find("MapObject");
    const auto en = stage.find("Enemy");
    if (it == stage.end() || !it->is_array() || en == stage.end() || !en->is_array()) return x;
    for (const auto& p : *it) {
        if (!upright(p)) continue;
        const double left = p.value("X", 0) * 16.0;
        if (y != p.value("Y", 0) * 16.0 || (x != left + 8.0 && x != left + 24.0)) continue;
        int here = 0;
        for (const auto& e : *en)
            if (e.is_object() && isPipePlant(e.value("Type", 0)) && e.value("Y", 0.0) == y && e.value("X", 0.0) >= left &&
                e.value("X", 0.0) <= left + 32.0)
                ++here;
        return here == 1 ? left + 16.0 : x;
    }
    return x;
}
}  // namespace pipeplant

}  // namespace mvr
