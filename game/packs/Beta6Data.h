#pragma once
// Upgrading from Beta 6 (Anthony, Dec 16: "do the styles they had come back automatically on boot?"; design by the
// coordinator, approved): Beta 6 carried every style inside the game (MultiverseRevival.exe with its data appended, or
// MultiverseRevival.pak). Beta 7's base game has none, so when the old data is still where the game can find it, it keeps
// using it: no download, nothing deleted, nothing copied.
//  - Where: the game folder itself and every sibling folder whose name starts with "Multiverse Revival" (the old copy next
//    to the new one), any MultiverseRevival*.exe / MultiverseRevival*.pak there that is not the running game, not one of
//    the known add-ons (MultiverseRevival.Wonder.pak, mounted already) and holds a pack (MVRPACK1) with Data/ files.
//  - How: vfs::mount with onlyPrefix "Data/": its Data/<X> folders join (data_folders.txt lists them, "packs-fill");
//    its Ours/ never lays itself over the new game's files. Mounted before the theme packs, so a downloaded pack wins.
//    Fill-only (review): a path the game's own pack has, or a Data/<X> folder loose on disk, keeps the newer copy; and
//    when the game has a Data folder of its own (a full play copy) the old data is not mounted at all.
//  - Never "MultiverseRevival.running-<date>.exe" (tools/ship.ps1's moved-aside copy of the running game).
// Desktop only: on the consoles and Android the update replaces the one data file, so there is nothing left to find.
#include <filesystem>
#include <string>
#include <vector>

namespace mvr::packs {

// True when `file` ends in an MVRPACK1 pack whose index has at least one "Data/" entry (case folded). Reads the footer
// and the index only.
bool hasOldData(const std::filesystem::path& file);

// The Beta 6 data files to use, best first (the game folder's own, then sibling folders by name). `gameDir`: the game
// folder; `skip`: files already mounted (vfs::mountedFiles(): the running game, its add-ons).
std::vector<std::filesystem::path> findBeta6Data(const std::filesystem::path& gameDir, const std::vector<std::string>& skip);

// Finds and mounts them over `gameDir` (Data/ only). Returns the files mounted. Main thread, before mountInstalled.
std::vector<std::filesystem::path> mountBeta6Data(const std::filesystem::path& gameDir);
const std::vector<std::filesystem::path>& beta6DataMounted();  // what mountBeta6Data mounted (empty before / none found)

}  // namespace mvr::packs
