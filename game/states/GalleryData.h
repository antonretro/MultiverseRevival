#pragma once
// What the Gallery lists (title Screenshots icon, ours): the PNGs the game took with F12, newest first. Only one folder is
// scanned (no data folders), so the screen opens at once. Plain scan through the Vfs, no drawing, so tests need no window.
#include <cstdint>
#include <string>
#include <vector>

namespace mvr::gallery {

struct ShotEntry {
    std::string path, file;
    int64_t size = 0;
};

// PNG files of a folder, newest name first (the file names carry the time).
std::vector<ShotEntry> scanShots(const std::string& dir);
// <user dir>/Screenshots
std::string shotsDir();

}  // namespace mvr::gallery
