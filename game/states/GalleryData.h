#pragma once
// What the Gallery lists (title Gallery icon, ours): the styles the installed data folders ship, the stage packs and your own
// stages, and the screenshots the game took (F12). Plain scans through the Vfs (pack and disk), no drawing, so tests need no
// window. A style is a folder of Resources/GameThemes/<Style>; a stage pack is a folder of Resources/Map/<Pack> holding .map /
// .sfmb_map stages; screenshots are PNGs in <user dir>/Screenshots.
#include <cstdint>
#include <string>
#include <vector>

namespace mvr::gallery {

struct StyleEntry {
    std::string name;
    int bgmTracks = 0;                  // music files in <style>/BGM (all data folders, same names counted once)
    int spriteFiles = 0;                // .png files in <style>/Sprite
    std::vector<std::string> foundIn;   // the data folders (their last path part) that have the style
};

struct PackEntry {
    std::string name;                   // the pack's folder name, or "My stages"
    std::vector<std::string> stages;    // stage names without extension, in natural order (1-1, 1-2, ..., 1-10)
    bool mine = false;                  // the player's own stages (MyLevels)
};

struct ShotEntry {
    std::string path, file;
    int64_t size = 0;
};

// Styles from every data folder, merged by name, sorted by name (case-insensitive).
std::vector<StyleEntry> scanStyles(const std::vector<std::string>& dataDirs);
// Stage packs from every data folder's Resources/Map (same-named packs merge, stages listed once), then "My stages" last when
// myStagesDir has any (.sfmb_map / .map files).
std::vector<PackEntry> scanPacks(const std::vector<std::string>& dataDirs, const std::string& myStagesDir);
// PNG files of a folder, newest name first (the file names carry the time).
std::vector<ShotEntry> scanShots(const std::string& dir);
// <user dir>/Screenshots
std::string shotsDir();

// "1-2" < "1-10" < "2-1": digits compare as numbers, the rest case-insensitively.
bool naturalLess(const std::string& a, const std::string& b);

}  // namespace mvr::gallery
