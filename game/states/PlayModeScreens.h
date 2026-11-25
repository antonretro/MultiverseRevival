#pragma once
#include <string>
#include <vector>
#include "engine/ui/UiKit.h"
#include "game/levels/PlayModes.h"
#include "game/states/MenuScreens.h"

struct SDL_Renderer;

namespace mvr {

// Screens for the title's "Stage Pack" and "Challenge" cards (logic in game/levels/PlayModes.h). Keys / pad through
// UiInput; mouse through pointer() (menu-area units: hover focuses, left click activates) and wheel().
// Strings in quotes are the original's: "Select Stage Pack" (Demo 2.1 / 2019), "Next:", "by %s",
// "I feel bad.\nLet's just pass this planet.", "Your progress will be lost if you quit, continue?",
// "No, I'll continue challenge.", "Yes, I'll quit.", "Warning!", "[LeaderBoard]", "To be continued...",
// "EASY" / "NORMAL" / "HARD" / "HELL" (v7.8 GameStateChallengeMode). The layouts are ours (placed by eye in the
// game's window style): the original's rocket / planet map is not rebuilt.

// "Select Stage Pack": one row per pack.
class StagePackScreen : public MenuScreenBase {
public:
    enum class Action { None, Play, Back };
    void open(const std::vector<StagePackInfo>& packs, int focus);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    int selected() const { return list_.focus(); }

private:
    UiRect listArea() const;
    ListView list_;
    std::vector<std::string> info_;  // per row: group / creator / stages
    bool clicked_ = false;
    int lastX_ = -1, lastY_ = -1;
    std::string hoverSound_;  // a hover / wheel cue from pointer(), played once by update()
};

// Challenge setup: difficulty, life mode, the local leaderboard, Start.
class ChallengeScreen : public MenuScreenBase {
public:
    enum class Action { None, Start, Back };
    enum Row { kDifficulty, kLifeMode, kStart, kBack };
    void open(const ChallengeRecords* records);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    ChallengeDifficulty difficulty() const { return diff_; }
    ChallengeLifeMode lifeMode() const { return mode_; }
    void setChoice(ChallengeDifficulty d, ChallengeLifeMode m) { diff_ = d; mode_ = m; relabel(); }
    const UiMenu& menu() const { return menu_; }

private:
    void relabel();
    void change(int row, int dir);
    UiMenu menu_;
    const ChallengeRecords* records_ = nullptr;
    ChallengeDifficulty diff_ = ChallengeDifficulty::Normal;
    ChallengeLifeMode mode_ = ChallengeLifeMode::Lives;
    int clicked_ = -1;
    int lastX_ = -1, lastY_ = -1;
    std::string hoverSound_;  // a hover / wheel cue from pointer(), played once by update()
};

// Between planets: "Next:" stage, Go / pass this planet / quit (with the original's warning).
class ChallengePlanetScreen : public MenuScreenBase {
public:
    enum class Action { None, Go, Skip, Quit };
    void open(const ChallengeRun& run, std::string title, std::string creator);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    bool warning() const { return warning_; }

private:
    void build();
    UiMenu menu_;
    std::string title_, creator_, head_;
    int cleared_ = 0, skips_ = 0, planet_ = 1;
    bool warning_ = false;
    int clicked_ = -1;
    int lastX_ = -1, lastY_ = -1;
    std::string hoverSound_;  // a hover / wheel cue from pointer(), played once by update()
};

// End of a run: "STAGE PACK CLEAR!", the challenge summary, "To be continued...". Confirm / click closes it.
class RunSummaryScreen : public MenuScreenBase {
public:
    enum class Action { None, Done };
    void open(std::string title, std::vector<std::string> lines);
    Action update(const UiInput& in);
    void click() { clicked_ = true; }
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    const std::string& title() const { return title_; }

private:
    std::string title_;
    std::vector<std::string> lines_;
    int frame_ = 0;
    bool clicked_ = false;
};

}  // namespace mvr
