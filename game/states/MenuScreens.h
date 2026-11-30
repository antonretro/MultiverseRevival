#pragma once
#include <functional>
#include <string>
#include <SDL_keycode.h>
#include <array>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/ui/BitmapFont.h"
#include "engine/ui/UiKit.h"
#include "engine/ui/Kit.h"
#include "game/editor/PixelArtEditor.h"
#include "game/states/GameConfig.h"

struct SDL_Renderer;
struct SDL_Rect;
struct SDL_Texture;

namespace mvr {

class Hud;

// The game's menu screens: title + main menu, stage select, pause, confirm pop-up, options,
// controls, credits, stage intro card and the GAME OVER / TIME UP banners. Each screen is a
// small state machine: feed it one UiInput per 60 Hz frame with update(), act on the returned
// enum, and play sound() if it is not empty (Resources/Sound/<name>.wav). draw() only draws.
// Nothing here knows about levels or players: the caller owns those and swaps screens.
// Screen size is the original 416x240. Labels in quotes below are strings from Demo 2.1's
// Mario.exe (confirmed as text; which screen and order they belong to is inferred from where
// they sit in the string pool). Findings and status: docs/ui_assets.md "Menu screens".

namespace MenuSound {
constexpr const char* Move = "MenuTok";     // focus moved (UIContainer::vfunction19/20, confirmed)
constexpr const char* Confirm = "MenuTak";  // button activated (confirmed)
constexpr const char* Pause = "Pause";      // GameStatePause::vfunction3 @ 0x004D9950 (confirmed)
}

// Shared by every screen: the last update's sound cue.
class MenuScreenBase {
public:
    const std::string& sound() const { return sound_; }

protected:
    // Turns a UiMenu event into the matching sound cue.
    void cue(UiMenu::Event e);
    std::string sound_;
};

// Title screen: "PRESS ANY KEY TO START", then the main menu, over the attract stage (the caller
// scrolls the level behind it).
// Original (2019 build): GameStateTitle draws the logo from the "Etc" sprite at x = W/2
// (vfunction5 @ 0x004E5040) and the credit line in the fixed font at (16, H-20); its Init loads a
// stage named "Title" and plays BGM "Title" (inferred from the string args; no "Title" stage
// ships in Demo 2.1, v5.22 or v7.8). Two logo layouts exist:
//   Release builds (v0.1.0 .. v7.8): Etc frames 0, 1, 2 = "MARIO" / "Multiverse" / "Super
//     Fanmade Mario Bros.", anchored top-centre, drawn at y = 24, 66, 99. Confirmed.
//   Demo 2.1: Etc frame 0 is the whole "Mario Singleverse" logo (205x85, anchor bottom-centre);
//     its position here is placed by eye.
// Menu labels are Demo 2.1's title strings: "PRESS ANY KEY TO START", "NEW GAME",
// "CONTINUE (%s)", "STAGE SELECT", "Stage Pack", "Challenge", "OPTIONS", "See credits",
// "Close game". "Editor" is ours. CONTINUE (profiles) is a stub (disabled) until saves exist; Stage Pack
// and Challenge open game/states/PlayModeScreens.h, NEW GAME plays the default stage pack. The STAGE SELECT row is labelled "LEVELS" and
// opens the LEVELS hub (ours, game/states/LevelsHub.h).
// Ours (not traced, kept small and in the game's pixel style): the logo drop-in with one bounce,
// the 1 px idle bob and the shine sweep; the PRESS ANY KEY pulse and its flash; the menu sliding
// up on a Navy panel; the sliding focus bar with the Mario-head cursor (Hud frame 25); the hint
// line; the footer layout. Everything moves in whole UI pixels.
class TitleScreen : public MenuScreenBase {
public:
    enum class Action { None, NewGame, Continue, StageSelect, StagePack, Challenge, Editor, Options, Credits, Quit };
    enum Item { kNewGame, kContinue, kStageSelect, kStagePack, kChallenge, kEditor, kOptions, kCredits, kQuit, kItemCount };

    static constexpr const char* kBgm = "Title";  // BGM name GameStateTitle plays (inferred)
    static constexpr int kLogoY[3] = {24, 66, 99};  // release layout, confirmed
    static constexpr int kLogoBottom = 104;  // Demo 2.1 single-frame logo / TitleLogo.png; placed by eye
    // Picture menu (Title.ui of v5.22, confirmed): 100x64 ImageButtons on sheet "Etc" at y = 128, x = 40 / 150 / 260.
    static constexpr int kCardW = 100, kCardH = 64, kCardY = 128, kCardPitch = 110;
    static constexpr int kSmallW = 80, kSmallH = 12;  // small text buttons in a row under the cards (ours)
    static constexpr int kPressStartY = 156; // placed by eye
    // Animation lengths in 60 Hz frames (ours).
    static constexpr int kLogoDropFrames = 28, kLogoBounceFrames = 14;
    static constexpr int kLeaveFrames = 14;  // PRESS ANY KEY flicker + flash after a press
    static constexpr int kMenuSlideFrames = 16;
    static constexpr int kMenuLift = 10;  // the menu block sits this much higher once it is up (ours, 1.0 Beta 4)
    static constexpr int kShinePeriod = 360, kShineFrames = 48;

    TitleScreen();
    ~TitleScreen();
    TitleScreen(const TitleScreen&) = delete;
    TitleScreen& operator=(const TitleScreen&) = delete;
    // Loads the logo from <logoDir>/Etc.sprite + Etc.png (e.g. a v5.22 / v7.8 Resources/Sprite
    // for the "Mario Multiverse" logo); with an empty logoDir it uses spriteDir. The logo gets its
    // own texture, so a different build's Etc.png never clashes with the game's in TextureCache.
    // Also loads Hud.sprite from spriteDir for the cursor. Without a logo draw() shows a text title.
    void load(const std::string& spriteDir, const std::string& logoDir = "");
    // A whole-picture logo (TitleLogo.png next to the exe, e.g. the newer "Mario Multiverse" logo): drawn centred
    // with its bottom at kLogoBottom, in place of the Etc sheet. False if the file does not exist.
    bool loadImageLogo(const std::string& pngPath);
    // The Editor card's picture (EditorCard.png next to the exe, 100x64, the user's own art). Without it the card is
    // drawn by code. False if the file does not exist.
    bool loadEditorCard(const std::string& pngPath);
    // True when the loaded logo is the three-part release logo.
    bool releaseLogo() const;
    // Mouse: (x, y) in menu-area units (0..415, 0..239). Hover focuses a card / button; a click
    // activates it (or leaves the press-start page). Applied on the next update().
    void pointer(int x, int y, bool click);
    // Footer text, e.g. "Revival build 214 (1212af9)".
    void setVersion(std::string v) { version_ = std::move(v); }
    // "Update available: <version>" bottom-left above the version line, in yellow ("" = none). hitNotice: a click at this point
    // (UI pixels of the whole screen) is on it. Set by the update check (game/update/UpdateCheck.h).
    void setUpdateNotice(std::string text) { notice_ = std::move(text); }
    bool hasUpdateNotice() const { return !notice_.empty(); }
    bool hitNotice(int x, int y) const { return !notice_.empty() && x >= noticeRect_.x && x < noticeRect_.x + noticeRect_.w && y >= noticeRect_.y && y < noticeRect_.y + noticeRect_.h; }
    // The local profile's name and avatar, shown top-left (R6, ours). Called by the caller when it changes.
    void setProfile(std::string name, pixelart::Bitmap avatar) {
        profileName_ = std::move(name);
        profileAvatar_ = std::move(avatar);
    }
    // Top-left corner of the menu area: the avatar (16 x 16, 1 px per avatar pixel) and the name. Call after draw().
    // The player's avatar + name in the top-right corner of the whole UI canvas (w wide; drawn outside the menu area).
    void drawProfile(SDL_Renderer* r, const UiSkin& skin, int w) const;

    // Back to the "PRESS ANY KEY" page (game start, after a game over); replays the logo drop.
    void reset();
    // Back to the menu without the press-start page (returning from a sub-screen); no animation.
    void showMenu();
    bool pressStart() const { return pressStart_; }
    void setEnabled(Item item, bool on);
    Action update(const UiInput& in);
    // Logo, press-start / menu: in the 416x240 menu area.
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // Version and credits along the bottom of the whole UI canvas (w x h UI units), and the
    // press flash over it.
    void drawFooter(SDL_Renderer* r, const UiSkin& skin, int w, int h) const;

    // One-line help for a menu item (ours).
    static const char* hint(int item);
    // Logo offset from its resting place this frame (drop, bounce, bob). Public for tests.
    int logoOffsetY() const;
    const UiMenu& menu() const { return menu_; }
    UiMenu& menu() { return menu_; }

private:
    void relayout();
    bool isCard(int item) const;
    // Demo / v7.8 Etc frame holding the card picture of an item, or -1 (ours: drawn by code).
    int cardFrame(int item) const;
    void drawCard(SDL_Renderer* r, const UiSkin& skin, int item, int dx, int dy, double glow) const;
    UiMenu menu_;
    bool pressStart_ = true;
    int frame_ = 0;                  // frames since reset()
    int lastCard_ = kNewGame;        // the card focus returns to from the small buttons
    bool pendingAny_ = false, pendingClick_ = false, pendingMove_ = false;  // from pointer()
    int ptrX_ = -1, ptrY_ = -1;  // last pointer spot; -1 = none since the menu opened (a resting mouse doesn't steal focus)
    double glow_[kItemCount] = {};   // 0..1 focus ease per item
    SpriteSheet cards_;              // the Demo's Etc sheet (spriteDir), for the card pictures
    std::string cardsPng_;
    mutable SDL_Texture* cardsTex_ = nullptr;
    std::string editorPng_;                       // EditorCard.png, "" = draw the Editor card by code
    mutable SDL_Texture* editorTex_ = nullptr;
    int leave_ = kLeaveFrames;       // frames since the press-start page was left
    int slide_ = kMenuSlideFrames + 8;   // frames since the menu started sliding in
    SpriteSheet etc_, hud_;
    std::string logoPng_, version_;
    std::string notice_;  // the update notice (setUpdateNotice)
    mutable UiRect noticeRect_{0, 0, 0, 0};
    std::string profileName_;
    pixelart::Bitmap profileAvatar_;
    bool imageLogo_ = false;  // logoPng_ is a whole picture, not an Etc sheet
    mutable SDL_Texture* logoTex_ = nullptr;  // created on first draw (needs the renderer)
    BitmapFont fixed_ = BitmapFont::fixedGrid();
};

// A scrolling list of text rows with one focused row: stage select, credits. Up/down move,
// left/right jump a page. Status: the look (UIList box colour, 8 px scrollbar) follows the
// confirmed UIList defaults; rows, pitch and the yellow focus are placed by eye.
class ListView {
public:
    std::vector<std::string> rows;
    std::vector<unsigned> colours;  // per row (0 = default white); optional
    int visible = 12;
    bool selectable = true;         // false: up/down scroll the view instead of moving a focus

    int focus() const { return focus_; }
    int first() const { return first_; }
    void setFocus(int i);
    // Returns true if the focus or the view moved.
    bool update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin, UiRect area, int pitch = 11) const;

private:
    void clampView();
    int focus_ = 0, first_ = 0;
};

// "STAGE SELECT": pick one level from the loaded data folders.
// Original: Demo 2.1 title strings "STAGE SELECT" and "%d-%d" (world-level numbering). Labels here
// are the caller's (level file names), so the "%d-%d" form is not used. Layout placed by eye.
class StageSelectScreen : public MenuScreenBase {
public:
    enum class Action { None, Play, Back };

    void open(std::vector<std::string> levels, int current);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    int selected() const { return list_.focus(); }

private:
    ListView list_;
    int ptrX_ = -1, ptrY_ = -1, pendingWheel_ = 0;
    bool pendingMove_ = false, pendingClick_ = false, pendingCancel_ = false;
};

// Yes / No pop-up. Default focus is the safe answer (No). Back = No.
// Original: Demo 2.1 strings "ARE YOU SURE TO RESTART ?!?", "No, It's mistake!", "Yes, Please!".
// The pop-up look (UIPopup dim 0x70000000) is confirmed; layout placed by eye.
class ConfirmDialog : public MenuScreenBase {
public:
    enum class Action { None, Yes, No };

    void open(std::string question, std::string no = "No, It's mistake!", std::string yes = "Yes, Please!");
    void pointer(int x, int y, bool click);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

private:
    std::string question_;
    int ptrX_ = -1, ptrY_ = -1;
    bool pendingMove_ = false, pendingClick_ = false;
    UiMenu menu_;
};

// In-level pause pop-up.
// Original: GameStatePause (state 0x16). Opening plays "Pause" and pauses the music
// (FUN_004CA870(1)); Esc resumes (vfunction4 @ 0x004DB190, key 0x1B -> pop state, music on).
// Control actions: 0xC resume, 9 restart via StageIntro, 6 die (GameStateDie), 1 exit to Title,
// 3 / 4 volumes. Labels and hints are Demo 2.1's pause strings: "Continue", "Restart Stage"
// ("- You'll lose all progress"), "Give up 1 life" ("- Continue from CheckPoint"), "Sound
// settings", "Go to Title". Order inferred from the string pool.
// The dim fades in: v += max(1, (target - v) / 3) each frame, drawn as black with alpha 3*v
// (vfunction5 @ 0x004DB730). The target is not traced; 0x30 here is placed by eye. The
// original also slides two panels in from opposite edges; the remake does not.
class PauseMenu : public MenuScreenBase {
public:
    enum class Action { None, Continue, Restart, GiveUp, SoundSettings, GoToTitle };
    enum Item { kContinue, kRestart, kGiveUp, kSoundSettings, kGoToTitle };

    static constexpr int kDimTarget = 0x30;  // alpha 0x90 at the end; placed by eye

    PauseMenu();
    // Call when the pause opens: resets focus and the fade, cues "Pause".
    void open();
    // Back from a sub-screen (sound settings, the restart question): keeps focus and dim.
    void resume() { sound_.clear(); }
    void pointer(int x, int y, bool click);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    int dimLevel() const { return dim_; }
    const UiMenu& menu() const { return menu_; }

private:
    UiMenu menu_;
    int dim_ = 0;
    int ptrX_ = -1, ptrY_ = -1;
    bool pendingMove_ = false, pendingClick_ = false;
};

// Options (D1 restyle, docs/ui_design_system.md section 18.1, mockup site/mockups/options.html): a wide kit window over
// the live game (35% scrim), six category tabs with a sliding accent pill (Game, Video, Audio, Controls, Online,
// Accessibility; L / R, Q / E or click), a search box (Ctrl+F or click; filters rows across every tab), rows with animated
// switches, sliders, segmented choices and sub-page links, a changed-from-default dot + reset arrow, Reset section, a live
// preview column, and a footer with the focused row's description, Reset tab and Done. Changes apply at once: edits
// `config` in place and returns Changed; the caller saves it and applies the window settings.
// The settings are the original's and ours as before: "BGM" / "S.E" volumes ("Change volume of BGM" / "Change volume of
// Sound-effect" are Demo 2.1 strings, here "Music" / "Sound effects"), "SkipStageIntro" (Demo 2.1), the rest ours (GameConfig).
// The window layout, wording and motion are ours (the D0 design). On the 3DS (400x240) the same window draws with the
// pixel font and without the preview column.
class OptionsScreen : public MenuScreenBase {
public:
    enum class Action { None, Changed, Controls, Profile, TestOnline, WhatsNew, Tutorial, Back };
    // kView: world view size (Original 416x240 / Fill window / Large; v7.8's "AspectRatio" option, labels ours).
    // kPixelPerfect ("Pixel grid") / kFrameRate / kCamera: GameConfig pixelPerfect / frameRate / cameraMode (ours).
    // kCharacter: GameConfig "Character" (ours). kAccent: GameConfig "UiAccent" (ours, D1). kProfile / kOnline /
    // kWhatsNew / kTutorial / kControls open other screens.
    enum Item { kBGM, kSE, kZoom, kUiSize, kView, kFullscreen, kSkipIntro, kHdTextures, kReduceMotion, kPixelPerfect,
                kFrameRate, kVSync, kCamera, kCharacter, kUpdates, kTextOutline, kAccent, kProfile, kOnline, kWhatsNew,
                kTutorial, kControls, kItemCount };
    enum Tab { kTabGame, kTabVideo, kTabAudio, kTabControls, kTabOnline, kTabAccess, kTabCount };
    enum class Kind { Switch, Slider, Choice, Go, Accent };
    enum class Zone { Tabs, Rows, Footer, Search };

    static constexpr int kStep = 10;

    OptionsScreen();
    void open();
    void resume() { sound_.clear(); }
    // Pointer in UI-canvas units (the whole canvas, not the 416x240 menu area).
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    // Search typing: typeText for SDL_TEXTINPUT while searching(); typeKey for key-downs (Ctrl+F, '/', Backspace,
    // Enter, Esc, Down). Both return true when they used the key.
    bool searching() const { return zone_ == Zone::Search; }
    bool typeText(const char* utf8);
    bool typeKey(SDL_Keycode key, bool ctrl);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    GameConfig config;
    int tab() const { return tab_; }
    void setTab(int t);
    Zone zone() const { return zone_; }
    const std::string& query() const { return query_; }
    // The rows on show (current tab, or the search results), as Items in order.
    std::vector<int> visibleItems() const;
    int focusItem() const;  // -1 when the focus is on the tabs, the search box or the footer
    int footerFocus() const { return footer_; }  // 0 Reset tab, 1 Done
    static Kind kind(int item);
    static int tabOf(int item);
    static const char* sectionOf(int item);
    static const char* tabName(int tab);
    const std::string& label(int item) const { return labels_[static_cast<size_t>(item)]; }
    std::string valueText(int item) const;
    static std::string valueTextOf(const GameConfig& c, int item);
    std::vector<std::string> choices(int item) const;
    int choiceIndex(int item) const;
    bool changed(int item) const;  // differs from GameConfig's default
    void resetItem(int item);
    std::string description(int item) const;
    // The "Server" row: tapping it asks the caller (Action::TestOnline) to check <server>/api/health; the caller then
    // shows the outcome here: a short row value ("OK 83 ms", "offline") and a longer line in the description footer.
    void setOnlineStatus(const std::string& rowText, const std::string& detail);
    const std::string& onlineStatus() const { return onlineStatus_; }
    // The LIVE PREVIEW picture: the caller draws the real game into `box` (device pixels, whole) for the focused row's
    // Item. It may change the renderer's scale, viewport and clip; the screen resets them after. Without a drawer the box
    // stays empty (tests).
    using PreviewDrawer = std::function<void(SDL_Renderer* r, const SDL_Rect& box, int item)>;
    void setPreviewDrawer(PreviewDrawer d) { previewDrawer_ = std::move(d); }
    // New 3DS (D17): the panel fills the bottom touch screen (w x h, 24 u touch rows, icon tabs, no search box) while
    // the top screen shows the real game with drawTopInfo's card (the focused row, its value and description).
    void setBottomScreen(int w, int h) { canvasW_ = w; canvasH_ = h; }
    bool bottomScreen() const { return canvasW_ > 0; }
    void drawTopInfo(SDL_Renderer* r, const UiSkin& skin) const;

private:
    bool adjust(int item, int dir, bool confirm);  // left / right / confirm on a value row; true when config changed
    void resetTab();
    void focusRow(int index, bool quiet = false);
    void setSound(UiSfx s);
    float kitScale() const;
    // Hit areas from the last draw (kit units); used by pointer().
    struct RowHit {
        int item = -1;
        kit::FRect rc, control, reset;
        std::vector<kit::FRect> options;
    };
    struct Hits {
        std::vector<kit::FRect> tabs;
        std::vector<RowHit> rows;
        std::vector<std::pair<kit::FRect, std::string>> sectionResets;
        kit::FRect search, resetTab, done, rowsArea, window;
        bool valid = false;
    };
    mutable Hits hits_;
    mutable kit::FocusRim rim_;
    mutable kit::Layer layer_;
    mutable float scroll_ = 0, contentH_ = 0, viewH_ = 0;
    mutable bool scrollToFocus_ = true;
    int tab_ = kTabGame, row_ = 0, footer_ = 1;
    Zone zone_ = Zone::Rows;
    std::string query_;
    float openAt_ = -10, tabAt_ = -10;
    int hoverRow_ = -1, hoverTab_ = -1, hoverFooter_ = -1;
    bool hoverSearch_ = false;
    float ptrX_ = -1, ptrY_ = -1;  // kit units
    int dragItem_ = -1;
    bool pendingChanged_ = false;
    Action pendingAction_ = Action::None;
    UiSfx pendingSfx_ = UiSfx::None;
    std::array<std::string, kItemCount> labels_;
    std::string onlineStatus_ = "Tap to test", onlineDetail_;
    PreviewDrawer previewDrawer_;
    int canvasW_ = 0, canvasH_ = 0;
};

// Profile (R6, ours): name (typed on the keyboard), country flag (WorldFlag frame, left / right) and avatar (opens the
// pixel art editor, PaintAvatar). Edits go straight to profile::current(); the caller saves the config on Changed.
// Labels are ours. The 2019 build keeps the profile in a local slot (Name) and the country / avatar on the server:
// see game/profile/Profile.h. Layout placed by eye.
class ProfileScreen : public MenuScreenBase {
public:
    enum class Action { None, Changed, PaintAvatar, EditName, Back };  // EditName: the name screen (ours)
    enum Item { kName, kFlag, kAvatar, kAvatarBg, kBack, kItemCount };  // kAvatarBg: the icon colour (ours)

    ProfileScreen();
    // WorldFlag.sprite + WorldFlag.png from spriteDir for the flag picture. Without them the flag row shows its number.
    void load(const std::string& spriteDir);
    // Starts the screen (focus on Name, not editing).
    void open();
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    Action update(const UiInput& in);
    // True while the name is being typed: pass every key-down to typeKey() first.
    bool editingName() const { return editing_; }
    // Name typing: letters, digits and space; Backspace deletes; Enter or Escape ends editing. Changed when the name did.
    Action typeKey(SDL_Keycode key, bool shift);
    // Ready-made avatars (game/profile/AvatarPresets.h) for left / right on the Avatar row, and the face shown while the
    // profile has none painted (ours, 1.0 Beta 4).
    void setAvatarPresets(std::vector<std::pair<std::string, pixelart::Bitmap>> presets) { presets_ = std::move(presets); }
    void setFallbackAvatar(pixelart::Bitmap face) { fallback_ = std::move(face); }
    // The painter saved a new avatar (16 x 16): stores it in profile::current().
    void setAvatar(const pixelart::Bitmap& avatar);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    const UiMenu& menu() const { return menu_; }

private:
    UiMenu menu_;
    bool editing_ = false;
    std::string nameDraft_;  // the name while it is typed (raw; the stored name is cleaned)
    std::vector<std::pair<std::string, pixelart::Bitmap>> presets_;
    pixelart::Bitmap fallback_;
    int preset_ = -1;  // the preset picked last (-1 = painted / none)
    SpriteSheet flags_;
    int ptrX_ = -1, ptrY_ = -1, pendingDir_ = 0;
    bool pendingMove_ = false, pendingClick_ = false;
};

// Controls: two tabs, KEYBOARD and GAMEPAD (left/right switch). One row per action with its key or
// pad buttons; confirm on a row waits for the next key / pad button (Esc or the pad's Back cancels),
// "Reset to defaults" (this tab only), Back. Demo 2.1 has a rebindable config ("InputKeyCode",
// "InputJoyCode", "Joypad.ButtonMap", confirmed field names) but no traced screen: this layout is ours.
class ControlsScreen : public MenuScreenBase {
public:
    enum class Action { None, Changed, Back };

    ControlsScreen();
    void open();
    // True while waiting for a key: the caller passes the next key-down to capture() and the next
    // pad button to capturePad() instead of filling UiInput.
    bool waiting() const { return waiting_; }
    void pointer(int x, int y, bool click);
    Action capture(int keycode);    // SDL_Keycode; Escape cancels (keyboard tab binds it)
    Action capturePad(int button);  // PadButton id; Back cancels (gamepad tab binds it)
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    bool padTab() const { return padTab_; }

    GameConfig config;
    const UiMenu& menu() const { return menu_; }
    std::string valueText(int action) const;  // "Z" / "X / B" (pad labels follow PadPrompts::style)

private:
    UiMenu menu_;
    bool waiting_ = false;
    bool padTab_ = false;
    int ptrX_ = -1, ptrY_ = -1;
    bool pendingMove_ = false, pendingClick_ = false, pendingTab_ = false;
};

// "See credits": a scrolling credits page in a window. Content from Demo 2.1's credit strings
// (names confirmed; their grouping into sections is inferred from the string pool order), plus a
// short section for this remake. Up/down scroll; confirm or back leaves.
class CreditsScreen : public MenuScreenBase {
public:
    enum class Action { None, Back };

    CreditsScreen();
    void open();
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    const ListView& list() const { return list_; }
    void pointer(int x, int y, bool click);
    void wheel(int dy);

private:
    ListView list_;
    int ptrX_ = -1, ptrY_ = -1, pendingWheel_ = 0;
    bool pendingMove_ = false, pendingClick_ = false, pendingCancel_ = false;
};

// Stage intro card: "WORLD <name>" and the character with "* <lives>" on black.
// Original: GameStateStageIntro::vfunction5 @ 0x004EE5D0, classic branch (Game+0x60 == 0):
//   "WORLD %ls" at x = W/2 - 40, "*" at (W/2 - 8, 111), "%d" lives at (W/2 + 15, 111), fixed
//   font, white; then the HUD. The card holds 150 frames (FUN_004EC550: timer == 0x96) and then
//   starts a 30-frame transition. Confirmed. Not traced: the y of the WORLD line (80 here,
//   placed by eye) and where the character is drawn (left of "*", placed by eye).
//   The modern branch (character select, blinking lives) is not reproduced.
class StageIntroCard : public MenuScreenBase {
public:
    enum class Action { None, Done };

    static constexpr int kHoldFrames = 150;    // confirmed
    static constexpr int kTransitionFrames = 30;  // confirmed (FUN_004C6410(7, 1, ..., 0x1E))
    static constexpr int kWorldY = 80;         // placed by eye
    static constexpr int kLivesY = 111;        // confirmed (float 111.0 @ 0x007A5CEC)

    // `character` is a player sprite name (e.g. "MarioSmall"); frame 0 is drawn if found.
    void load(const std::string& spriteDir, const std::string& character = "MarioSmall");
    void open(std::string worldName, int lives);
    // Input is ignored: the original card cannot be skipped.
    Action update(const UiInput& in);
    // Draws the card. The caller draws the HUD on top if wanted (the original does).
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    int frame() const { return frame_; }
    // The name as drawn: cleaned for the font (printable ASCII), "WORLD 8-13" style labels in capitals, wrapped to at most kMaxLines
    // lines of kMaxChars characters (an over-long name ends in "..."), each line centred by its own measured width.
    const std::vector<std::string>& lines() const { return lines_; }
    static constexpr int kMaxChars = 46;  // (416 - 2 * 24) / 8
    static constexpr int kMaxLines = 3;
    static std::vector<std::string> layoutName(const std::string& name);

private:
    std::vector<std::string> lines_;
    SpriteSheet character_;
    BitmapFont fixed_ = BitmapFont::fixedGrid();
    std::string world_;
    int lives_ = 0;
    int frame_ = 0;
};

// GAME OVER / TIME UP banner on a black screen.
// Original: GameStateTimeUp (0x29) draws the HUD and Hud frame 30 at (W/2, 120) with a 0x90000000
//   shadow (vfunction5 @ 0x004EF7E0), or the text "TIME UP" at (W/2 - 32, 128) when the Hud sheet
//   is missing; it holds 180 frames, or jumps to the end on a jump / confirm press, then goes to
//   StageIntro (lives left) or GameOver. GameStateGameOver (0x2A) draws "GAME OVER" as text at
//   (W/2 - 40, 128), plays BGM "GameOver" and holds 360 frames (skippable), then goes to the
//   Title. Confirmed. The remake draws both with Hud::drawBanner (frames 29 / 30), without the
//   shadow; the black background is inferred (no backdrop draw in either state).
class ResultBanner : public MenuScreenBase {
public:
    enum class Kind { GameOver, TimeUp };
    enum class Action { None, Done };

    static constexpr int kTimeUpFrames = 180;   // confirmed (0xB4)
    static constexpr int kGameOverFrames = 360;  // confirmed (0x168)
    static constexpr int kBottomY = 120;         // banner bottom edge (anchor), confirmed

    void open(Kind k);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin, const Hud& hud) const;

    Kind kind() const { return kind_; }
    int holdFrames() const { return kind_ == Kind::GameOver ? kGameOverFrames : kTimeUpFrames; }

private:
    Kind kind_ = Kind::GameOver;
    int frame_ = 0;
    bool done_ = false;
};

}  // namespace mvr
