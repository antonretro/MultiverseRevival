#pragma once

namespace mvr {

// No game data found at start. PC only: looks for MultiverseRevival.pak (the Graphics Pack) in Downloads, Desktop and
// Documents (and one folder deep); if found, asks to move it next to the exe, moves it and mounts it. True = mounted
// (read the launch arguments again).
bool offerFoundPak();

// Still no data: a pop-up that explains the Graphics Pack (MultiverseRevival.pak next to the exe) with buttons to open
// the download page and the game's folder.
void showNoDataHelp();

}  // namespace mvr
