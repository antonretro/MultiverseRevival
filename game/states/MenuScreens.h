#pragma once
#include <string>
#include "engine/assets/Sprite.h"
#include "engine/ui/BitmapFont.h"
#include "engine/ui/UiKit.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class Hud;

// The game's menu screens: title + main menu, pause, options, stage intro card and the
// GAME OVER / TIME UP banners. Each screen is a small state machine: feed it one UiInput per
// 60 Hz frame with update(), act on the returned enum, and play sound() if it is not empty
// (sound names are Resources/Sound/<name>.wav). draw() only draws; it never changes state.
// Nothing here knows about levels or players: the caller owns those and swaps screens.
// Screen size is the original 416x240. Findings and status: docs/ui_assets.md "Menu screens".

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

// Title screen + main menu.
// Original (2019 build): GameStateTitle draws the logo from the "Etc" sprite at x = W/2
// (vfunction5 @ 0x004E5040) and the credit line in the fixed font at (16, H-20); the menu
// itself is a .ui file ("Title Menu") that does not ship. Two logo layouts exist:
//   Release builds (v0.1.0 .. v7.8): Etc frames 0, 1, 2 = "MARIO" / "Multiverse" / "Super
//     Fanmade Mario Bros.", anchored top-centre, drawn at y = 24, 66, 99. Confirmed (the 2019
//     code and the v5.22 sheet agree).
//   Demo 2.1: Etc frame 0 is the whole "Mario Singleverse" logo (205x85, anchor bottom-centre);
//     its position here is placed by eye.
// Menu items and their position are
// ours (placed by eye); the background is the caller's (the original runs a stage named
// "Title" behind it and plays BGM "Title").
class TitleScreen : public MenuScreenBase {
public:
    enum class Action { None, Play, Editor, Options, Quit };
    enum Item { kPlay, kEditor, kOptions, kQuit };

    static constexpr int kLogoY[3] = {24, 66, 99};  // release layout, confirmed
    static constexpr int kLogoBottom = 104;  // Demo 2.1 single-frame logo; placed by eye
    static constexpr int kMenuTop = 124;     // placed by eye

    TitleScreen();
    ~TitleScreen();
    TitleScreen(const TitleScreen&) = delete;
    TitleScreen& operator=(const TitleScreen&) = delete;
    // Loads the logo from <logoDir>/Etc.sprite + Etc.png (e.g. a v5.22 / v7.8 Resources/Sprite
    // for the "Mario Multiverse" logo); with an empty logoDir it uses spriteDir. The logo gets its
    // own texture, so a different build's Etc.png never clashes with the game's in TextureCache.
    // Without a logo draw() shows a text title.
    void load(const std::string& spriteDir, const std::string& logoDir = "");
    // True when the loaded logo is the three-part release layout.
    bool releaseLogo() const;

    void setEditorEnabled(bool on);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    const UiMenu& menu() const { return menu_; }
    UiMenu& menu() { return menu_; }

private:
    UiMenu menu_;
    SpriteSheet etc_;
    std::string logoPng_;
    mutable SDL_Texture* logoTex_ = nullptr;  // created on first draw (needs the renderer)
    BitmapFont fixed_ = BitmapFont::fixedGrid();
};

// In-level pause pop-up: Continue / Retry / Exit level.
// Original: GameStatePause (state 0x16). Opening plays "Pause" and pauses the music
// (FUN_004CA870(1)); Esc resumes (vfunction4 @ 0x004DB190, key 0x1B -> pop state, music on).
// Control actions: 0xC resume, 9 restart via StageIntro, 6 die (GameStateDie), 1 exit to Title.
// The dim fades in: v += max(1, (target - v) / 3) each frame, drawn as black with alpha 3*v
// (vfunction5 @ 0x004DB730). The target is not traced; 0x30 here is placed by eye. The
// original also slides two panels in from opposite edges; the remake does not.
class PauseMenu : public MenuScreenBase {
public:
    enum class Action { None, Continue, Retry, ExitLevel };
    enum Item { kContinue, kRetry, kExitLevel };

    static constexpr int kDimTarget = 0x30;  // alpha 0x90 at the end; placed by eye

    PauseMenu();
    // Call when the pause opens: resets focus and the fade, cues "Pause".
    void open();
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    int dimLevel() const { return dim_; }
    const UiMenu& menu() const { return menu_; }

private:
    UiMenu menu_;
    int dim_ = 0;
};

// Options stub: music and sound volume (0..100, step 10) and Back.
// Original: the 2019 pause screen has two volume controls (vfunction4 cases 3 and 4) clamped to
// 0..100, saved to the profile and applied as value / 100. Layout and step size are ours.
class OptionsScreen : public MenuScreenBase {
public:
    enum class Action { None, Changed, Back };
    enum Item { kMusic, kSound, kBack };

    static constexpr int kStep = 10;

    OptionsScreen();
    void open();
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    int musicVolume = 100;
    int soundVolume = 100;
    const UiMenu& menu() const { return menu_; }

private:
    UiMenu menu_;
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

private:
    SpriteSheet character_;
    BitmapFont fixed_ = BitmapFont::fixedGrid();
    std::string world_;
    int lives_ = 0;
    int frame_ = 0;
};

// GAME OVER / TIME UP banner over the frozen level.
// Original: GameStateTimeUp (0x29) draws Hud frame 30 at (W/2, 120) with a 0x90000000 shadow
//   (vfunction5 @ 0x004EF7E0), or the text "TIME UP" at (W/2 - 32, 128) when the Hud sheet is
//   missing; it holds 180 frames, or jumps to the end on a jump / confirm press.
//   GameStateGameOver (0x2A) draws "GAME OVER" as text at (W/2 - 40, 128), plays BGM
//   "GameOver" and holds 360 frames (skippable), then goes to the Title. Confirmed.
//   The remake draws both with Hud::drawBanner (frames 29 / 30), without the shadow.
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
