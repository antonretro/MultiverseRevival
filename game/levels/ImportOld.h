#pragma once
// Import from an older version (1.0 B3d, ours): copies the player's own levels out of an old Mario Multiverse install
// (Demo 1 / Demo 2 / Demo 2.1 / 7.x: <game>\Resources\Map) into MyLevels, and its downloaded online levels
// (Resources\Map\Download) into MyLevels\Downloaded. The old install is only read, never changed.
// Skipped: the levels the game itself ships (a file of the same name in one of our data folders' Resources\Map, e.g.
// "[DEMO] 1-1 ..."), the pack sub-folders (official stage packs), the editor's .AutoSave backups, and files already
// imported (same name, same bytes). UserData is not imported: its Config.json holds a Discord token and its Log folder
// the old PC's name (docs/data_collection_2019.md); settings start fresh.
#include <string>
#include <vector>

namespace mvr::importold {

struct Result {
    std::string root;      // the old install folder (holds Resources\Map); empty when none was found
    int levels = 0;        // own levels copied into MyLevels
    int downloaded = 0;    // online levels copied into MyLevels\Downloaded
    int builtIn = 0;       // skipped: shipped with the game
    int already = 0;       // skipped: already in MyLevels (same name and bytes)
    int failed = 0;        // could not be copied
    std::string summary() const;  // "Imported 3 levels and 2 downloaded levels from ..." / "Nothing new to import ..."
};

// From a picked file or folder (Mario.exe, a level, the game folder or Resources\Map), the folder that holds
// Resources\Map: the folder itself or up to 3 parents. Empty when there is none.
std::string findRoot(const std::string& picked);
// Copies as described above. `dataDirs`: our game data folders (their Resources\Map names are "shipped").
Result importLevels(const std::string& root, const std::string& myDir, const std::vector<std::string>& dataDirs);

}  // namespace mvr::importold
