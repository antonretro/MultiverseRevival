#pragma once
// STAGE CLEAR result card (1.0; Anthony: the original's clear screen, "the Revival must have it", readable this time).
// Content and order from 7.8 GameStateSingleStageClear [C]: "STAGE CLEAR!" at once, then CLEAR TIME (frame 63), BEST TIME
// (frame 87), BEST SCORE (frame 111), a "NEW!" beside a record. The original's dark grey text over the dimmed stage, its
// clipped title ticker and its two bare icon buttons with a tooltip are replaced [ours]: a solid card in the area colour, big
// text, the stage title shrunk to fit then wrapped to two lines (kit::fitTitle), labelled pill buttons (Back to title /
// Levels, Retry, Edit level), the shared Back. Confirm before the rows are in shows them all; Left / Right pick a button;
// Back leaves. The clear jingle and the goal timing are the stage's own (nothing here plays music).
#include <cstdint>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/levels/StageRecords.h"
#include "game/ui/ClearConditionUi.h"
#include "game/states/MenuScreens.h"

struct SDL_Renderer;

namespace mvr {

class StageClearScreen : public MenuScreenBase {
public:
    enum class Action { None, Back, Retry, Edit };
    static constexpr int kTimeAt = 63, kBestTimeAt = 87, kBestScoreAt = 111;  // frames, 7.8 [C]
    static constexpr int kRowFade = 8;  // frames a row takes to fade in (ours)

    // backLabel: "Back to title" / "Back to Levels" / "Back to My Levels"; canEdit: show Edit level.
    void open(std::string title, int64_t clearMs, int score, const StageRecords::Result& rec, std::string backLabel, bool canEdit);
    void pointer(int x, int y, bool click);  // window-UI coordinates (menu-area units + the menu offset)
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // The level's clear conditions and how they went (ours, MM2): one row each after BEST SCORE, kCondStep frames apart.
    void setConditionRows(std::vector<clearui::ResultRow> rows) { condRows_ = std::move(rows); }
    static constexpr int kCondStep = 12;
    int lastRowAt() const { return kBestScoreAt + kCondStep * static_cast<int>(condRows_.size()); }
    bool allShown() const { return frame_ >= lastRowAt(); }
    int buttonCount() const { return static_cast<int>(buttons_.size()); }
    int focus() const { return focus_; }

private:
    struct Btn { std::string label; kit::Icon icon; Action act; };
    std::string title_, backLabel_;
    int64_t clearMs_ = 0;
    int score_ = 0;
    StageRecords::Result rec_;
    std::vector<Btn> buttons_;
    std::vector<clearui::ResultRow> condRows_;
    int focus_ = 0, frame_ = 0;
    bool pendingClick_ = false, pendingMove_ = false;
    int ptrX_ = -1, ptrY_ = -1;
    mutable float px_ = -1, py_ = -1;
    mutable std::vector<kit::FRect> hit_;
    mutable kit::FocusRim rim_;
    mutable pane::Chrome chrome_;
};

}  // namespace mvr
