#pragma once
// Beta 7 step 3 (docs/BETA7_MODULAR_PLAN.md section 5 "Mounting"): installed theme packs join the game at start.
//  - .mvrpack / .pak files are mounted over the base data with vfs::mount (paths relative to the game folder, like
//    MultiverseRevival.Wonder.pak), in dependency order: core packs first, then each pack after the packs it requires.
//  - Unpacked folder packs (<ThemePacks>/<id>/pack.json + Data/...) add their Data/<X> folders in front of the same data
//    folder from data_folders.txt (withFolderPacks), and their Data/Styles to the style catalog.
//  - Old Data/Styles community folders dropped into ThemePacks (Kind::Legacy) go to StyleCatalog::addPackDir.
// Only usable() packs join; the rest are listed on the Theme Packs screen with their reason.
// Call mountInstalled once, on the main thread, right after vfs::mountSelf() and before parseLaunchArgs (vfs::mount's rule).
#include <filesystem>
#include <string>
#include <vector>

#include "game/packs/ThemePack.h"

namespace mvr::packs {

// Where installed packs live, most important first: <game folder>/ThemePacks, then (when different) userDir()/ThemePacks
// (a read-only game folder), and on Android the app's external files folder (reachable over USB / file managers).
std::vector<std::filesystem::path> themePacksDirs();

struct MountResult {
    std::vector<Installed> packs;                  // every pack found, in every folder (the Theme Packs screen's Installed list)
    std::vector<std::string> mountedIds;           // packs mounted / added, in the order they joined
    std::vector<std::filesystem::path> folderPacks;  // usable unpacked folder packs (withFolderPacks uses them)
    std::vector<std::filesystem::path> legacyDirs; // ThemePacks folders handed to StyleCatalog::addPackDir
};

// Scans `dirs`, mounts the usable pack files over `base`, notes folder packs and hands legacy folders to the style catalog.
// A pack id found in an earlier folder wins over the same id in a later one (scan's duplicate rule runs per folder; across
// folders the first folder wins). Safe to call with folders that do not exist.
MountResult mountInstalled(const std::vector<std::filesystem::path>& dirs, const std::filesystem::path& base,
                           const ScanOptions& opt = {});
const MountResult& lastMount();  // what the last mountInstalled did (empty before)

// dataDirs (data_folders.txt order, newest first) with every folder pack's copy of each folder put just in front of it:
// "<base>/Data/v7.8" -> "<pack>/Data/v7.8", "<base>/Data/v7.8". `base` is the game folder the relative names hang off.
std::vector<std::string> withFolderPacks(const std::vector<std::string>& dataDirs, const std::string& base,
                                         const std::vector<std::filesystem::path>& folderPacks);

// The order packs are mounted in: core packs first, then each pack after everything it requires that is in the list,
// then by id. A requirement cycle cannot happen for usable packs in practice; if it does, the rest go in id order.
std::vector<const Installed*> mountOrder(const std::vector<Installed>& packs);

// Android: PackFileBridge.java copies a .mvrpack opened with the game into the app cache (cache/incoming). Once it is
// installed (or refused) that copy is ours to remove. Any other path (a file on a PC, the player's own file) is never
// touched; other platforms: does nothing.
void removeIncomingCopy(const std::string& path);

}  // namespace mvr::packs
