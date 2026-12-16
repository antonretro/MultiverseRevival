#pragma once
// D-pad focus by screen position (#1, TV box test: "the remote jumps to odd places"): from the focused item, the arrow
// goes to the nearest item that lies in that direction on screen, never to the next one in code order. Left / Right
// only move along the row (items overlapping it); Up / Down prefer the same column, else the nearest one sideways.
// Ties go to reading order (the lower index).
// Screens pass their hit rects (kit units); an empty rect (w or h <= 0) is a hidden item and is skipped.
#include <vector>

#include "engine/ui/Kit.h"

namespace mvr::kit {

enum class NavDir { Left, Right, Up, Down };

// The index to move to, or -1 when nothing lies that way (the caller keeps the focus, or leaves the zone).
int nearestInDirection(const std::vector<FRect>& items, int from, NavDir dir);

}  // namespace mvr::kit
