#pragma once
// F12: saves the window's current frame (what the player sees, menus and all) as
// <user dir>/Screenshots/MultiverseRevival_YYYYMMDD_HHMMSS.png (a number is added when two fall in the same second). The Gallery
// lists them. Returns the file path, or "" when it could not be saved.
#include <string>

struct SDL_Renderer;

namespace mvr {

std::string saveScreenshot(SDL_Renderer* r);
// The file name for a moment: "MultiverseRevival_20261130_193047.png" (tests).
std::string screenshotFileName(long long unixSeconds);

}  // namespace mvr
