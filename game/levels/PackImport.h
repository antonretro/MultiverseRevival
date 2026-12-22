#pragma once
// "Import level file" with a .zip (#78): a stage pack shared as a zip becomes MyLevels/<pack>/, the shape PackMaker.h and
// PlayModes.cpp already read. Logic only, no SDL. Ours: the original has its packs copied by hand into Resources/Map.
#include <string>
#include <vector>

namespace mvr::packimport {

struct Result {
    std::vector<std::string> packs;   // names of the stage packs added
    std::vector<std::string> levels;  // files of single levels added to MyLevels (a zip with one level and no pack file)
    int packLevels = 0;               // levels inside those packs
    int skipped = 0;                  // level files in the zip that could not be read
    std::string error;                // set when nothing was imported
    bool ok() const { return !packs.empty() || !levels.empty(); }
};

bool isZipPath(const std::string& path);

// Each folder of the zip that holds levels is one pack, named by its StagePack file, else its folder, else the zip. Only
// level files and the StagePack file are taken, every level is opened once to check it, and nothing already in MyLevels is
// replaced (a used name gets " (2)").
Result importZip(const std::string& zipPath, const std::string& myDir);

}  // namespace mvr::packimport
