#pragma once
// Classic Adventure (1.0 Beta 4): the title's first card. A campaign over the default stage pack (Classic) with three
// save slots, worlds and autosave. Logic only, no SDL: screens in game/states/AdventureScreens.h, driven by app/main.cpp.
//
// Evidence. [C] = confirmed from the decomp / data, [I] = inferred, ours = not in the original.
//   [C] The 2019 title has "CONTINUE (%s)" (a profile's name) and keeps local profiles in slots: UserProfile saves
//       "Name", "SpecialCodes", "ClearedSingleStages", "LikedStages", 4 slots (docs/object_index.md, UserProfile.c).
//   [C] StagePackRecord saves "LastStage", "Life", "Coin", "Score", "Shape" (power-up) for a pack run.
//   [C] Classic's stages are named "<world>-<level>" (1-1 .. 8-4) and chained by NextStageName.
//   ours: three slots (not four), the file format below, worlds grouped by the "<world>-<level>" names, time played,
//       last played, the backup file, the world select list and the map-node fields kept for a later world map.
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/levels/PlayModes.h"
#include "game/levels/WorldMap.h"
#include "game/profile/Profile.h"

namespace mvr::adventure {

constexpr int kSlots = 3;           // ours (the 2019 profile list has 4 [C])
constexpr int kSaveVersion = 2;     // "Version" in the file. 1 = the first Beta 4 draft (flat "World"/"Level" only).
constexpr int kStartLives = 3;      // LevelViewer::newGame

// One course on the adventure path ("1-1"). mapX / mapY: a node on a future world map (-1 = not placed; ours).
struct Course {
    std::string path;   // the level file
    std::string stem;   // "1-1"
    std::string label;  // shown: "1-1", or the file name for packs without numbered stages
    int world = 1;      // 1-based
    int level = 1;      // 1-based inside its world
    int mapX = -1, mapY = -1;
};
struct World {
    int number = 1;
    std::string name;            // "World 1"
    std::vector<int> courses;    // indexes into Path::courses
    int mapTheme = -1;           // later: a map picture / theme per world (ours, unused for now)
};
struct Path {
    std::string packName, packDir;
    std::vector<Course> courses;  // play order
    std::vector<World> worlds;
    int indexOf(const std::string& stem) const;  // -1 when missing
};

// "<world>-<level>" stems ("1-1", "8-4") in world / level order, grouped by world. Sub-areas ("4-2Sky"), bonus rooms
// and other files are left out: the level itself reaches them by its pipes. A pack without numbered stages becomes
// one world holding its stages from the first stage on (file-name order).
Path buildPath(const StagePackInfo& pack);
// Splits "3-2" into (3, 2); false for anything else.
bool parseCourseStem(const std::string& stem, int& world, int& level);

// One save slot.
struct Slot {
    bool used = false;
    std::string name = profile::kDefaultName;  // the profile's name when the slot was made
    pixelart::Bitmap avatar{profile::kAvatarSide, profile::kAvatarSide};
    int avatarBg = 0;  // profile::kAvatarBgs index
    std::string pack;            // pack name the slot plays ("Classic")
    std::string course;          // the course to play next ("1-1"): Continue starts here [C: StagePackRecord LastStage]
    std::vector<std::string> cleared;  // courses cleared at least once (stems) [I: like ClearedSingleStages]
    int lives = kStartLives;     // [C] Life
    int coins = 0;               // [C] Coin
    int score = 0;               // [C] Score
    bool big = false;            // [C] Shape: big or small ...
    int form = 0;                // ... and the power-up form (powerup::Form value, 0 = none)
    int64_t playSeconds = 0;     // time played (ours)
    int64_t lastPlayed = 0;      // unix seconds (ours)
    bool finished = false;       // the last course was cleared (ours)
    worldmap::Progress map;      // where Mario stands on the world map, revealed paths, done nodes ("Map", ours)
    // The world map Shop (ours, 1.0 Beta 5.1, game/levels/MapShop.h): coins banked from cleared courses (the HUD coin counter
    // wraps at 100 into a life, so the shop keeps its own), the ability cards bought (bit -> count, single use) and the card
    // picked for the next course (0 = none).
    int bank = 0;                // "ShopCoins"
    std::map<int, int> cards;    // "ShopCards"
    int armedCard = 0;           // "ArmedCard"

    bool hasCleared(const std::string& stem) const;
    void markCleared(const std::string& stem);
    // World / level of `course` ("" -> 1-1): for the slot card.
    std::string progressText(const Path& path) const;
};

// A new slot for the current profile, at the path's first course.
Slot newSlot(const profile::Profile& who, const Path& path);
// Clearing course `index`: marks it, moves `course` on (or sets finished on the last one).
void clearCourse(Slot& s, const Path& path, int index);
// Worlds the slot may pick in world select: every world up to the one holding `course` (all when finished).
int unlockedWorlds(const Slot& s, const Path& path);

// "H:MM:SS" / "M:SS".
std::string formatPlayTime(int64_t seconds);

// The save file: {"Version": 2, "Slots": [ {...} x3 ]}. Unknown keys are kept off, bad fields keep defaults.
nlohmann::json toJson(const std::vector<Slot>& slots);
// Reads any version this build knows (1 or 2) and moves it up to kSaveVersion. Always returns kSlots slots.
// `fromVersion` (optional) gets the version that was read (0 = no "Version" key).
std::vector<Slot> fromJson(const nlohmann::json& j, int* fromVersion = nullptr);

// The slots on disk: <dir>/adventure_saves.json, the copy before each save in adventure_saves.bak.json.
class SaveStore {
public:
    explicit SaveStore(std::string dir = {});
    void setDir(std::string dir) { dir_ = std::move(dir); }
    std::string file() const;
    std::string backupFile() const;
    // Loads the file; a damaged or missing main file falls back to the backup. False when neither loads (empty slots).
    bool load();
    // Copies the current file to the backup, then writes all slots (temp file + rename). False on a write error.
    bool save();
    Slot& slot(int i) { return slots_[static_cast<size_t>(i)]; }
    const Slot& slot(int i) const { return slots_[static_cast<size_t>(i)]; }
    const std::vector<Slot>& slots() const { return slots_; }
    // Empties slot i and saves.
    bool erase(int i);
    bool fromBackup() const { return fromBackup_; }  // the last load() used the backup
    int loadedVersion() const { return loadedVersion_; }
    // The used slot played last, or -1.
    int lastPlayedSlot() const;

private:
    std::string dir_;
    std::vector<Slot> slots_ = std::vector<Slot>(kSlots);
    bool fromBackup_ = false;
    int loadedVersion_ = 0;
};

}  // namespace mvr::adventure
