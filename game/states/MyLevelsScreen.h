#pragma once
// MY LEVELS (Anthony, 1.0: "a My Levels screen like Mario Maker's Coursebot"; ours). A kit window with a grid of cards, one
// per level in MyLevels (the player's own and their "(copy)" levels), newest first, after a "+ New level" card. A card shows
// the level's start picture (LevelThumbnails cache), its title, style and last-edited date. Opening a card shows big Edit
// (straight into the editor) and Play buttons and small Duplicate / Rename / Delete (Delete asks first, kit ConfirmDialog,
// default No). Opened from the title's Create (Editor) tile. Arrows / pad move, Confirm opens, Back goes back; hover,
// click, tap and the wheel work; Rename types with the keyboard (the system keyboard on touch / consoles).
#include <cstdint>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/levels/LevelLibrary.h"
#include "game/states/MenuScreens.h"
#include "game/ui/MenuPane.h"

struct SDL_Renderer;

namespace mvr {

class LevelThumbnails;

class MyLevelsScreen : public MenuScreenBase {
public:
    enum class Action { None, Back, NewLevel, Edit, Play, Import };

    // Lists MyLevels (own levels only: the Downloaded folder is the LEVELS hub's). `focusPath` = the card to start on.
    void open(const std::string& myDir, const std::string& focusPath = {});
    void setThumbnails(LevelThumbnails* t) { thumbs_ = t; }
    // Window-UI coordinates (menu-area units + the menu offset), like ConfirmDialog.
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    // Import from an older version (B3d): the header's Import button, key I or pad Y; the caller picks the old folder,
    // copies (game/levels/ImportOld.h), then calls rescan via open() and shows the result with setStatus().
    void requestImport() { importRequested_ = true; }
    void setStatus(std::string s) { status_ = std::move(s); }
    // Rename typing: true when the key / text was used.
    bool key(int sdlKey);
    bool text(const std::string& utf8);
    bool typing() const { return mode_ == Mode::Rename; }
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    // After Edit / Play: the level file.
    const std::string& chosenPath() const { return chosen_; }
    // A free "New level N" name in MyLevels (as the LEVELS hub).
    std::string newLevelName() const;
    size_t levelCount() const { return levels_.size(); }

private:
    enum class Mode { Grid, Actions, Rename, Delete };
    enum Btn { kEdit, kPlay, kDuplicate, kRename, kDelete, kBack, kBtnCount };
    void rescan(const std::string& focusPath);
    void openActions();
    Action runButton(int b);
    int cardCount() const { return static_cast<int>(levels_.size()) + 1; }  // + the New card
    void follow();  // keeps the focused card's row on the page

    std::string myDir_, chosen_, status_;
    bool importRequested_ = false;
    mutable kit::FRect importRect_{};
    std::vector<LevelInfo> levels_;
    LevelThumbnails* thumbs_ = nullptr;
    Mode mode_ = Mode::Grid;
    int focus_ = 0, btnFocus_ = kEdit, scrollRow_ = 0;
    std::string renameText_;
    ConfirmDialog confirm_;
    bool pendingClick_ = false, pendingMove_ = false;
    int ptrX_ = -1, ptrY_ = -1;
    int wheel_ = 0;
    mutable float px_ = -1, py_ = -1;
    // Layout of the last draw (kit units), used by pointer().
    mutable int cols_ = 1, rows_ = 1;
    mutable std::vector<kit::FRect> cardRects_;  // visible cards, index = card - scrollRow_ * cols_
    mutable kit::FRect btnRects_[kBtnCount]{};
    mutable kit::FRect renameOk_{}, popupRect_{};
    mutable pane::Chrome chrome_;
    mutable kit::FocusRim rim_;
};

}  // namespace mvr
