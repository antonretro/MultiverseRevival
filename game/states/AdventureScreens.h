#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/levels/Adventure.h"
#include "game/states/MenuScreens.h"
#include "game/ui/Changelog.h"

struct SDL_Renderer;

namespace mvr {

// Screens for 1.0 Beta 4's player experience, drawn with the D1 UI kit (engine/ui/Kit.h; 1.0 list D13, group D):
//   AdventureSlotScreen  Classic Adventure's three save files as cards: Continue / New game, Worlds, Delete.
//   WorldSelectScreen    the slot's worlds as cards (progress, locks) with the focused world's courses beside them.
//   ChangelogScreen      Welcome (first launch), What's new in <version> (once after an update), full history: a reader.
//   drawTipBox           the tutorial / editor tip pop-up.
// Keys / pad through UiInput; mouse and touch through pointer() in menu-area units (hover focuses, a click activates).
// Everything is laid out in design units (the kit canvas), so it reads the same at 400x240, 720p and 1080p.

// Shared by the group-D screens (and the world map's menu).
namespace advui {
// A menu-area point (what pointer() gets, the menu area's own origin taken off) in kit units.
void toKit(int x, int y, float& kx, float& ky);
// Word wrap by the kit's measured width (smooth or pixel font); '\n' breaks a line.
std::vector<std::string> wrapKit(std::string_view text, float size, float maxW, kit::Weight w = kit::Weight::Regular);
std::string withCommas(long long v);

// The window every screen of the group sits in: a scrim over the game, a window with a header strip (back arrow, icon,
// title, right-hand label) and a footer strip, springing open (scale 0.94 -> 1 + fade).
struct Frame {
    kit::FRect win, head, body, foot, back;
};
class Shell {
public:
    Shell();
    ~Shell();
    Shell(Shell&&) noexcept;
    Shell& operator=(Shell&&) noexcept;
    void open();  // restarts the open motion (call from the screen's open())
    float since() const;
    // Draws the scrim and the window shell; the caller draws into frame.body / frame.foot, then calls end().
    Frame begin(SDL_Renderer* r, const kit::Canvas& cv, std::string_view title, kit::Icon icon, std::string_view chip,
                float maxW, float maxH, bool backHover);
    void end(SDL_Renderer* r);

private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};
}  // namespace advui

class AdventureSlotScreen : public MenuScreenBase {
public:
    enum class Action { None, Continue, NewGame, Worlds, Delete, Back };
    enum Column { kPlay, kWorlds, kDelete, kColumns };
    void open(const adventure::SaveStore& store, const adventure::Path& path, int focusSlot);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // Options > Menu look: Classic draws the Beta 4 orange-box pixel version (AdventureScreensClassic.cpp) inside the menu area.
    void setClassic(bool on) { classic_ = on; }
    void drawClassic(SDL_Renderer* r, const UiSkin& skin) const;
    int slot() const;  // the slot of the focused button (-1 = Back)
    // Shown for a file whose avatar was never painted: the player's character face (game/profile/AvatarPresets.h).
    void setFallbackAvatar(pixelart::Bitmap face) { fallback_ = std::move(face); }
    const UiMenu& menu() const { return menu_; }

private:
    struct Hits {
        bool valid = false;
        kit::FRect back, card[adventure::kSlots], act[adventure::kSlots][kColumns];
    };
    Action actionOf(int item) const;
    const adventure::SaveStore* store_ = nullptr;
    const adventure::Path* path_ = nullptr;
    pixelart::Bitmap fallback_;
    UiMenu menu_;  // kSlots * kColumns buttons, then Back
    int clicked_ = -1;
    int lastX_ = -1, lastY_ = -1;
    float ptrX_ = -1, ptrY_ = -1;  // the pointer in kit units (hover washes)
    std::string hoverSound_;  // set by pointer(), played once by update()
    void pointerClassic(int x, int y, bool click);  // the Classic hit boxes (menu-area units)
    bool classic_ = false;
    mutable advui::Shell shell_;
    mutable kit::FocusRim rim_;
    mutable Hits hits_;
};

class WorldSelectScreen : public MenuScreenBase {
public:
    enum class Action { None, Play, Back, Edit };
    // Open in Editor (ours, 1.0): the Edit button, key E or pad X; the next update returns Edit for an unlocked world.
    void requestEdit() { editRequested_ = true; }
    void open(const adventure::Slot& slot, const adventure::Path& path);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // Options > Menu look: Classic draws the Beta 4 orange-box pixel version (AdventureScreensClassic.cpp) inside the menu area.
    void setClassic(bool on) { classic_ = on; }
    void drawClassic(SDL_Renderer* r, const UiSkin& skin) const;
    // The course to start: the slot's course when it is in the chosen world, else the world's first course.
    int course() const;

private:
    struct Hits {
        bool valid = false;
        kit::FRect back, play, edit, list;
        std::vector<kit::FRect> rows;  // per world, as drawn (scrolled)
    };
    const adventure::Slot* slot_ = nullptr;
    const adventure::Path* path_ = nullptr;
    ListView list_;  // the world rows' text and focus (up / down wrap, left / right page)
    int unlocked_ = 1;
    bool clicked_ = false, backClicked_ = false;
    bool editRequested_ = false;
    int lastX_ = -1, lastY_ = -1;
    float ptrX_ = -1, ptrY_ = -1;
    mutable float scroll_ = 0;  // rows scrolled off the top, in u
    mutable int scrolledFor_ = -1;  // the focus the list was last scrolled to (the wheel scrolls freely until it changes)
    std::string hoverSound_;  // set by pointer(), played once by update()
    void pointerClassic(int x, int y, bool click);  // the Classic hit boxes (menu-area units)
    bool classic_ = false;
    mutable advui::Shell shell_;
    mutable kit::FocusRim rim_;
    mutable Hits hits_;
};

// What's new / Welcome / the full history (D13, kit look): a kit window with a smooth-scrolling list of versions (accent version,
// title, date chip, dotted changes). Up / Down / the wheel / Left / Right scroll; Confirm, Back or the footer button leave; a
// click outside the window leaves too. Pointer coordinates are window-UI units (menu-area units + the menu offset).
class ChangelogScreen : public MenuScreenBase {
public:
    enum class Mode { Welcome, WhatsNew, History };
    // Language: the welcome's language button / Left / Right / L / R switched the UI language (lang::current()); the caller saves it.
    enum class Action { None, Done, Language };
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
    int frame_ = 0, pendingWheel_ = 0, pendingLang_ = 0;
    bool pendingDone_ = false, dragBar_ = false;
    mutable pane::Chrome chrome_;
    mutable anim::SpringValue pos_;
    mutable std::vector<Block> blocks_;
    mutable float laidW_ = -1, totalH_ = 0, maxScroll_ = 100000, viewH_ = 100;
    mutable bool laidPixel_ = false;
    struct Hits {
        bool valid = false;
        kit::FRect win, view, track, done, lang;  // lang: the welcome's language button
    };
    mutable Hits hits_;
    mutable float px_ = -1, py_ = -1;
};
// A tip pop-up near the top of the screen: accent title, text wrapped to the card, an optional hint line.
// `y` is in menu-area units (the callers draw inside the menu area); drawn with the kit over the whole canvas.
void drawTipBox(SDL_Renderer* r, const UiSkin& skin, const std::string& title, const std::string& text,
                const std::string& hint = "", int y = 22);
// Wraps text to lines of at most `maxChars` characters (at spaces).
std::vector<std::string> wrapText(const std::string& text, size_t maxChars);
// A 16 x 16 avatar at (x, y), `scale` screen pixels per avatar pixel; a dim outline when it is blank.
void drawAvatarAt(SDL_Renderer* r, const pixelart::Bitmap& avatar, int x, int y, int scale);

}  // namespace mvr
