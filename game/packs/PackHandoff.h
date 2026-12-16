#pragma once
// Double-clicking a .mvrpack while the game is already open (Beta 7 review): instead of a second, half-working game, the
// new process hands the file to the running one and quits.
//   - The first game takes a per-user named mutex (Windows: Local\MultiverseRevival.Game) at start.
//   - A later start that has .mvrpack files on its command line and finds the mutex taken writes each path into the
//     hand-off folder (%TEMP%\MultiverseRevival-open\<n>.txt, UTF-8, written as .tmp then renamed) and exits.
//   - The running game polls that folder once a second (takeHandedOffFiles), installs each file on its worker and
//     deletes the .txt (its own drop file; the pack file itself is never touched).
// Starts without a pack file are not affected (several games may run, e.g. the test tools). Other platforms: no-ops
// (Android is single-instance and uses its intent; consoles have no second instance).
#include <filesystem>
#include <vector>

namespace mvr::packs {

// Takes the mutex once per process. True when another game already held it.
bool anotherGameRunning();

// Writes one drop file per pack file. False when the folder could not be written (the caller then installs itself).
bool handOffFiles(const std::vector<std::filesystem::path>& files);

// The running game, main thread: every handed-off file since the last call (oldest first); their drop files are removed.
std::vector<std::filesystem::path> takeHandedOffFiles();

}  // namespace mvr::packs
