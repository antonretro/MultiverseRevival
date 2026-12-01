#pragma once
#include <string>
#include <vector>
#include "engine/ui/UiKit.h"
#include "game/levels/Adventure.h"
#include "game/states/MenuScreens.h"
#include "game/ui/Changelog.h"

struct SDL_Renderer;

namespace mvr {

// Screens for 1.0 Beta 4's player experience (all ours, in the game's window style; layouts placed by eye):
//   AdventureSlotScreen  Classic Adventure's three save slots: Continue / New game, Worlds, Delete.
//   WorldSelectScreen    the slot's worlds as a list (a world map comes later: adventure::World has the fields).
//   ChangelogScreen      Welcome (first launch), What's new in <version> (once after an update), full history.
//   drawTipBox           the tutorial / editor tip pop-up.
// Keys / pad through UiInput; mouse through pointer() in menu-area units (hover focuses, a click activates).

class AdventureSlotScreen : public MenuScreenBase {
public:
    enum class Action { None, Continue, NewGame, Worlds, Delete, Back };
    enum Column { kPlay, kWorlds, kDelete, kColumns };
    void open(const adventure::SaveStore& store, const adventure::Path& path, int focusSlot);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    int slot() const;  // the slot of the focused button (-1 = Back)
    // Shown for a file whose avatar was never painted: the player's character face (game/profile/AvatarPresets.h).
    void setFallbackAvatar(pixelart::Bitmap face) { fallback_ = std::move(face); }
    const UiMenu& menu() const { return menu_; }

private:
    Action actionOf(int item) const;
    const adventure::SaveStore* store_ = nullptr;
    const adventure::Path* path_ = nullptr;
    pixelart::Bitmap fallback_;
    UiMenu menu_;  // kSlots * kColumns buttons, then Back
    int clicked_ = -1;
    int lastX_ = -1, lastY_ = -1;
    std::string hoverSound_;  // set by pointer(), played once by update()
};

class WorldSelectScreen : public MenuScreenBase {
public:
    enum class Action { None, Play, Back, Edit };
    // Open in Editor (ours, 1.0): the Edit button, key E or pad X; the next update returns Edit for an unlocked world.
    void requestEdit() { editRequested_ = true; }
    UiRect editRect() const;
    void open(const adventure::Slot& slot, const adventure::Path& path);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // The course to start: the slot's course when it is in the chosen world, else the world's first course.
    int course() const;

private:
    UiRect listArea() const;
    const adventure::Slot* slot_ = nullptr;
    const adventure::Path* path_ = nullptr;
    ListView list_;
    int unlocked_ = 1;
    bool clicked_ = false;
    bool editRequested_ = false;
    int lastX_ = -1, lastY_ = -1;
    std::string hoverSound_;  // set by pointer(), played once by update()
};

// What's new / Welcome / the full history (D13, kit look): a kit window with a smooth-scrolling list of versions (accent version,
// title, date chip, dotted changes). Up / Down / the wheel / Left / Right scroll; Confirm, Back or the footer button leave; a
// click outside the window leaves too. Pointer coordinates are window-UI units (menu-area units + the menu offset).
class ChangelogScreen : public MenuScreenBase {
public:
    enum class Mode { Welcome, WhatsNew, History };
    enum class Action { None, Done };
    static constexpr int kWinX = 12, kWinY = 10, kVisible = 15, kPitch = 11;
    void open(Mode mode, const std::string& version, const std::vector<changelog::Entry>& entries);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    Mode mode() const { return mode_; }
    const std::string& title() const { return title_; }
    float scrollTarget() const { return target_; }
    // The text box of the old bitmap window (menu-area units); the test wraps every changelog line to its width.
    UiRect textArea() const;
    // Word wrap by the font's measured width; "- " bullets continue with a 2-space hanging indent (tests use it too).
    static std::vector<std::string> wrapToWidth(const BitmapFont& font, const std::string& line, int width);

private:
    struct Block {
        enum Kind { Intro, Heading, Version, Bullet, Feature, Gap } kind = Gap;
        std::vector<std::string> lines;  // wrapped (Bullet) or the single text(s): Version = {version, title, date}; Feature = {label, text}
        float y = 0, h = 0;
    };
    void layout(float cw) const;
    Mode mode_ = Mode::History;
    std::string title_;
    std::vector<std::string> raw_;  // unwrapped lines
    std::vector<bool> heading_;
    size_t intro_ = 0;  // the welcome's own lines before the version entries
    mutable float target_ = 0;
    int frame_ = 0, pendingWheel_ = 0;
    bool pendingDone_ = false, dragBar_ = false;
    mutable pane::Chrome chrome_;
    mutable anim::SpringValue pos_;
    mutable std::vector<Block> blocks_;
    mutable float laidW_ = -1, totalH_ = 0, maxScroll_ = 100000, viewH_ = 100;
    mutable bool laidPixel_ = false;
    struct Hits {
        bool valid = false;
        kit::FRect win, view, track, done;
    };
    mutable Hits hits_;
    mutable float px_ = -1, py_ = -1;
};
// A tip pop-up near the top of the screen: gold title, white text wrapped to the box, an optional hint line.
void drawTipBox(SDL_Renderer* r, const UiSkin& skin, const std::string& title, const std::string& text,
                const std::string& hint = "", int y = 22);
// Wraps text to lines of at most `maxChars` characters (at spaces).
std::vector<std::string> wrapText(const std::string& text, size_t maxChars);
// A 16 x 16 avatar at (x, y), `scale` screen pixels per avatar pixel; a dim outline when it is blank.
void drawAvatarAt(SDL_Renderer* r, const pixelart::Bitmap& avatar, int x, int y, int scale);

}  // namespace mvr
