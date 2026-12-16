#pragma once
// "Open .mvrpack files with Multiverse Revival" (Beta 7, docs/BETA7_MODULAR_PLAN.md section 1b / step 3b).
// Windows: a per-user file type under HKCU\Software\Classes (no admin), pointing at this exe with "%1"; the game then
// installs the file at start (packs::installPackFile, called from parseLaunchArgs). Set only when the player presses the
// Options button, never silently. Other platforms: false (Android uses its intent filter instead).
#include <string>

namespace mvr::packs {

// True when the file type now opens this exe. `error`: one short line for a toast when false.
bool registerPackFileType(std::string& error);

// Undo ("Stop opening .mvrpack files"): removes only our keys (HKCU\Software\Classes\MultiverseRevival.ThemePack, and
// .mvrpack's default value when it still names that ProgID), and only when the open command still points at THIS exe.
// Another app's choice, or another copy of the game, is left alone (false + error).
bool unregisterPackFileType(std::string& error);

// True when Explorer has a per-user "always open .mvrpack with" choice (FileExts\.mvrpack\UserChoice) for another program:
// that choice wins over ours, so the Options button says how to change it (Open with > Always).
bool packFileTypeOverridden();

}  // namespace mvr::packs
