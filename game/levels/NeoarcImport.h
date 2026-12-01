#pragma once
#include <string>
#include <nlohmann/json.hpp>

namespace mvr {

// "These are mine" for a level from neoarc's server (docs/neoarc_server.md, Anthony / neoarc 2026-12-01): the player says they
// made it (their profile name matches the forum author; nothing is verified, everything stays local).
//   1. the downloaded file is copied into MyLevels as the player's own level, with "Creator" set and "MvrImportedFrom":
//      "neoarc:<thread_id>" (so a later upload to the Revival server is not treated as someone else's remix);
//   2. its custom enemies ("CustomEnemyTemplate") and pixel art ("Texture") are added to the player's library,
//      MyLevels/Library/custom_enemies.json and pixel_art.json: {"Items": [{"Source", "Level", "Entry"}]}, no duplicates
//      (same entry already there = skipped).
// The editor reading that library is a later step; the levels themselves keep their enemies and art either way.
struct NeoarcImportResult {
    bool ok = false;
    std::string error;          // readable reason when !ok
    std::string levelPath;      // the new MyLevels file
    int enemies = 0, pictures = 0;  // entries newly added to the library
};

// True when the profile name and the forum author name are the same, ignoring case and surrounding spaces.
bool sameCreator(const std::string& profileName, const std::string& authorName);

NeoarcImportResult importAsMine(const std::string& downloadedPath, const std::string& myDir, const std::string& threadId,
                                const std::string& playerName);

// Adds `entries` (a JSON array) to the library file at `file`, skipping ones already there. Returns how many were added.
int addToLibrary(const std::string& file, const nlohmann::json& entries, const std::string& source, const std::string& level);

}  // namespace mvr
