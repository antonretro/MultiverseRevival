#pragma once
// Double-clicking a .mvrpack while the game is already open (Beta 7 review): instead of a second, half-working game, the
// new process hands the file to the running one and quits.
//   - The first game owns a per-user named mutex (Windows: Local\MultiverseRevival.Game). A game that finds it taken
//     closes its handle at once and tries again later (ownsHandoff), so after "Restart now" the new game takes over as
//     soon as the old one is gone.
//   - A later start that has .mvrpack files on its command line and finds the mutex taken writes every path (absolute,
//     UTF-8) into the hand-off folder (%TEMP%\MultiverseRevival-open): all as .tmp first, then renamed to .txt, or
//     none at all. Then it exits.
//   - The owner polls that folder once a second (takeHandedOffFiles): drops older than a minute are dropped with a log
//     line, drop files over 4 KB are never read, stale .tmp files are removed; each path is then checked like a command
//     line file before it is installed on the worker.
// Test / snapshot runs (skipHandoff) never take part. Other platforms: no-ops (Android is single-instance and uses its
// intent; consoles have no second instance).
#include <filesystem>
#include <vector>

namespace mvr::packs {

// Test and tool runs: no mutex, no hand-off (they install command-line files themselves, never poll).
void skipHandoff();

// At start: true when another game owns the mutex (then a start with pack files hands them over).
bool anotherGameRunning();

// The running game: true while this game owns the mutex (taking it over once the owner has quit).
bool ownsHandoff();

// Writes one drop file per pack file, all or none. False when that failed (the caller then installs itself).
bool handOffFiles(const std::vector<std::filesystem::path>& files);

// The owner, main thread: every fresh handed-off file since the last call (oldest first); their drop files are removed.
std::vector<std::filesystem::path> takeHandedOffFiles();

}  // namespace mvr::packs
