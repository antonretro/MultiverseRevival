#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "game/levels/LevelLibrary.h"

namespace mvr {

// Stage Pack and Challenge runs (title cards "Stage Pack" / "Challenge"). Logic only, no SDL: the screens are in
// game/states/PlayModeScreens.h and app/main.cpp drives the stages.
//
// Stage packs. [C] = confirmed from the data / decomp, [I] = inferred, ours = not in the original.
//   [C] A pack is a folder under Resources/Map with a pack file: "StagePack.json" in v5.22 / v7.8 (plain JSON,
//       path "%ls\%ls\StagePack.json"), "StagePack.sfmb_stagepack" in Demo 2.1 (encrypted JSON). Keys "Name",
//       "Creator", "InitialStage" (StagePack ctor, 2019 / v7.8; values from the shipped packs).
//   [C] The run starts on InitialStage (a file name without extension in the folder) and goes on by each stage's
//       "NextStageName" (Classic 1-1 -> 1-2, 1-4 -> 2-1; SMB4 1-3 -> 1-F -> 1-4). An empty NextStageName ends it
//       (Classic 8-4).
//   [C] Lives, coins and score carry over (StagePackRecord saves "LastStage", "Life", "Coin", "Score", "Shape").
//   [I] Game over goes back to the pack list; the "pack clear" screen after the last stage is ours.
//   ours: a folder with levels but no pack file (MY LEVELS sub-folders) is a pack too, named after the folder,
//       played in file-name order when a stage has no NextStageName.
struct StagePackInfo {
    std::string dir;           // the pack folder
    std::string name, creator; // from the pack file (folder name / "" without one)
    std::string group;         // "Demo 2.1", "v7.8", "My levels" (where it came from)
    std::string initialStage;  // file stem, "" = first file
    std::vector<std::string> stages;  // every level file in the folder, by name
    bool hasPackFile = false;
    LevelSource source = LevelSource::Game;
    // ours (Beta 7): "Stages" in the pack file, the play order by file stem. A pack installed from the levels server has it
    // (its files are named by the server, so the levels' own NextStageName no longer finds them); the original ignores it.
    std::vector<std::string> order;
    int serverId = 0;  // ours: "ServerPackId", the levels server's pack it was installed from (0 = none)
};

// Reads one folder (pack file if any + its level files). Empty `stages` when the folder has none.
StagePackInfo loadStagePack(const std::string& dir, const std::string& group, LevelSource source);
// Every pack: the Resources/Map sub-folders of each data folder (in data folder order), then MyLevels sub-folders
// (not Downloaded or dot folders). Folders without levels are left out.
std::vector<StagePackInfo> scanStagePacks(const std::vector<std::string>& dataDirs, const std::string& myDir);
// The pack NEW GAME plays: the first "Classic" pack with a pack file, else the first pack with one, else 0.
size_t defaultStagePack(const std::vector<StagePackInfo>& packs);
// The first stage's path ("" when the pack has no stages).
std::string firstStage(const StagePackInfo& pack);
// The stage after clearing `current` whose NextStageName is `next`. "" = the pack is cleared.
std::string nextStage(const StagePackInfo& pack, const std::string& current, const std::string& next);

// Challenge mode (v7.7+; GameStateChallengeMode / ChallengeSummary / ChallengeModeLeaderBoardData in v7.8).
//   [C] A rocket flies from planet to planet; each planet is one stage. Difficulty "EASY" / "NORMAL" / "HARD" /
//       "HELL", BGM "ChallengeEasy" / "ChallengeNormal" / "ChallengeHard" / "ChallengeHell", menu BGM "Challenge".
//   [C] The original's stages: Stage World uploads rated 5+ that match the difficulty, no #Broken / #Buggy /
//       #Automatic tag, randomly shuffled. Online only, so here (ours): every game / MY LEVELS level, shuffled.
//   [C] "I feel bad.\nLet's just pass this planet." skips the stage. [I] The skip count per difficulty is ours.
//   [C] Leaderboard rows: "difficulty", "lifeMode", "cleared", "date"; the score is the stages cleared.
//       Local only here (never a server).
//   [C] Quitting asks "Your progress will be lost if you quit, continue?". "To be continued..." when the list ends.
//   [I] "lifeMode": two modes, Lives (3 lives, 1UPs count) and One life; the values are not traced.
//   ours: the lives per difficulty, the timer rule (HARD 3/4 of the stage time, HELL 1/2) and no power-ups kept
//       between planets on HELL.
enum class ChallengeDifficulty { Easy, Normal, Hard, Hell };
enum class ChallengeLifeMode { Lives, OneLife };
constexpr int kChallengeDifficulties = 4;
const char* challengeDifficultyName(ChallengeDifficulty d);  // "EASY".. [C]
const char* challengeBgm(ChallengeDifficulty d);            // "ChallengeEasy".. [C]
const char* challengeLifeModeName(ChallengeLifeMode m);      // ours

struct ChallengeRules {
    int startLives = 3;     // LevelViewer lives (game over when they drop below 0)
    int skips = 0;          // planets you may pass
    int timePercent = 100;  // stage time limit, % of the level's own
    bool keepPower = true;  // power-up carried to the next planet
};
ChallengeRules challengeRules(ChallengeDifficulty d, ChallengeLifeMode m);
// The stage time under the rules (at least 1).
int challengeTime(int levelTime, const ChallengeRules& r);

class ChallengeRun {
public:
    void start(std::vector<std::string> pool, ChallengeDifficulty d, ChallengeLifeMode m, uint32_t seed);
    bool active() const { return active_; }
    const std::string& current() const;   // the planet's stage ("" when the list ran out)
    bool finished() const { return at_ >= pool_.size(); }  // "To be continued..."
    void cleared();                       // stage cleared: +1, next planet
    bool skip();                          // pass this planet; false when no skips are left
    void end() { active_ = false; }
    int clearedCount() const { return cleared_; }
    int skipsLeft() const { return skipsLeft_; }
    int planet() const { return static_cast<int>(at_) + 1; }
    size_t poolSize() const { return pool_.size(); }
    ChallengeDifficulty difficulty() const { return diff_; }
    ChallengeLifeMode lifeMode() const { return mode_; }
    ChallengeRules rules() const { return challengeRules(diff_, mode_); }

private:
    std::vector<std::string> pool_;
    size_t at_ = 0;
    int cleared_ = 0, skipsLeft_ = 0;
    bool active_ = false;
    ChallengeDifficulty diff_ = ChallengeDifficulty::Normal;
    ChallengeLifeMode mode_ = ChallengeLifeMode::Lives;
};

// The local leaderboard: best "cleared" per difficulty and life mode, with its date. JSON file next to the config.
struct ChallengeRecord { int cleared = 0; std::string date; };
class ChallengeRecords {
public:
    void load(const std::string& file);
    bool save() const;
    // Keeps the run when it beats the record; true when it did (a new best).
    bool submit(ChallengeDifficulty d, ChallengeLifeMode m, int cleared, const std::string& date);
    const ChallengeRecord& best(ChallengeDifficulty d, ChallengeLifeMode m) const { return best_[int(d)][int(m)]; }

private:
    std::string file_;
    ChallengeRecord best_[kChallengeDifficulties][2];
};

}  // namespace mvr
