#pragma once
#include <cstdint>

namespace mvr::lan {
// Display only. Never inject remote controls, inventory or collisions into the local world.
struct Presence {
    float x = 0, y = 0;
    int stage = 0, character = 0, form = 0, frame = 0, height = 16;
    bool left = false, big = false, visible = false, paused = false;
};
} // namespace mvr::lan
