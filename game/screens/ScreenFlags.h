#pragma once
// Per-screen flags (D1b): what the old hand-kept screen lists in app/main.cpp said, in one table.
// tests/screen_flags_test.cpp checks every flag against the old expressions for every screen and NavState.
#include "game/screens/ScreenId.h"

namespace mvr {

// What the old lists looked at besides the screen itself.
struct NavState {
    ScreenId optionsReturn = ScreenId::Title;    // where Options goes back to (the title or the pause menu)
    ScreenId changelogReturn = ScreenId::Title;  // where What's new goes back to (the title or Options)
    bool viewerPlaying = false;      // a level is being played (Summary after a run vs over the title)
    bool editorPlaytesting = false;  // the editor is play-testing
    bool editorPicking = false;      // the editor's Open list (level pictures) is up
    bool askOverMap = false;         // the yes / no question is over the world map
    bool askOverPause = false;       // the yes / no question is over a paused stage (Pause > Options > Restart now)
    bool packsOverEditor = false;    // Theme Packs was opened from the editor's style picker: the edit level is behind it
    bool askOverHub = false;         // the missing-pack question over the Levels hub / My Levels (the level is opened, not playing)
};

struct ScreenFlags {
    bool overTitle = false;          // the title's demo stage keeps playing behind (tickAttract)
    bool attractFade = false;        // the attract loop's fade is drawn over the world
    bool kitAccent = false;          // the UI kit accent follows the stage behind (kit::setStyle before drawing)
    bool inOptions = false;          // Options and its sub-screens (music follows where Options was opened from)
    bool pausesMusic = false;        // the stage music is held (pause menu and what opens from it)
    bool allowsWorkshop = false;     // F6 opens the workshop
    bool allowsDevOverlays = false;  // F7 kit demo / F8 stats
    bool touchOverlay = false;       // touch fingers drive the on-screen controls, which are drawn
    bool savesStats = false;         // the stats counters are saved between stages
    bool makesThumbs = false;        // level pictures are made before the world pass
    bool startCancels = false;       // pad / touch Start acts as Back
    bool playBottom = false;         // 3DS: the HUD on the bottom screen
    bool modal = false;              // a pop-up question: the top layer (a closing menu's fade is drawn under it, AppFrame.cpp)
};

ScreenFlags flagsFor(ScreenId s, const NavState& nav);

// b6-inputlock: the app's half of THE level-start input gate (LevelViewer::setInputLock, set once a tick in AppContext::tick).
// True while nothing the player presses may reach the stage: any screen transition is running (fade out / in, circle close /
// open: every way into a stage, menus, packs, challenge, adventure, retry, editor "In game", online, passes one) or the stage
// intro card is the screen. The title's attract demo (attractDemo) drives its own Mario and is never gated.
bool stageInputGated(ScreenId s, bool transitionActive, bool attractDemo);

}  // namespace mvr
