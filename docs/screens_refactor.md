# D1b: `app/main.cpp` split into screens (design)

Status: design for 1.0 item D1b (docs/RELEASE_1_0.md). Branch `claude/d1b-main-split`.
Rule: a PURE refactor. Nothing a player can see, hear or press changes. CLAUDE.md rules stay: the 3DS boot screen and
`bootFrame(0)` come at once, and the title's attract stage stays a peaceful camera pan (`openAttract`).

## Why

`app/main.cpp` was about 2,500 lines: one `main()` holding about 80 local objects, 47 lambdas that capture all of them,
a 27-value `Screen` enum and about 90 `screen == Screen::X` checks spread over the event loop, the tick and the frame.
Each new screen meant edits in 6 to 10 places in that one function, so every branch collided there.

## Target layout

```
app/main.cpp                    about 100 lines: platform hints, args, window, boot screen, viewer, snapshot mode,
                                AppContext, loop, shutdown
game/screens/LaunchArgs.*       command line, MVR_DATA, data_folders.txt, style pack folders
game/screens/Boot.*             BootScreen (the "Loading... N%" screen + bar) and snapshot mode (--snapshot)
game/screens/ScreenId.h         the 27 screen ids (the old `Screen` enum, same order)
game/screens/ScreenFlags.*      per-screen flags (pure, tested): replaces the hand-kept screen lists
game/screens/AppContext.*       everything main() used to own, plus the shared helpers (the old lambdas)
game/screens/AppInput.cpp       the event loop: global keys and overlays, pads, touch, then the screen's own input
game/screens/AppFrame.cpp       the tick (transitions, attract stage, the screen's update, sound cue, music) and the frame
game/screens/Display.*          the display layer: primary target (the window) and secondary target (3DS bottom screen)
game/screens/AppScreen.h        the screen base class and the registry (`ScreenStack`)
game/screens/Screens.h / .cpp   the 27 screen classes (declarations), `makeScreens()`, the AppScreen defaults
game/screens/<Name>.cpp         one file per screen: Title.cpp, Play.cpp, Options.cpp, ...
```

`game/screens/*.cpp` builds into the app target (CMake `MVR_APP_SOURCES`; the 3DS and Wii U scripts glob `game/**`).
`ScreenFlags.cpp` is pure (no SDL) and is also compiled straight into `mvr_screen_tests`.

## A screen class

Each screen keeps every piece of its behaviour in one file, under the same names, so later branches find their lines:

```cpp
class Options : public AppScreen {
    bool earlyEvent(SDL_Event& e) override;   // before the F6 / overlay keys (Options' text boxes)
    bool event(SDL_Event& e) override;        // mouse, typing; true = used (the event loop stops there)
    bool pad(const PadEvent& p) override;     // before the generic pad -> menu mapping; true = used
    bool touch(const TouchEdge& t) override;  // before the generic touch -> menu mapping; true = used
    void key(SDL_Event& e, int action) override;  // after the key -> menu mapping (Play: pause, keys to the level)
    void update(const UiInput& in) override;  // the old `case Screen::Options:` of the tick
    void music() override;                    // the old menu-music branch for this screen
    const MenuScreenBase* menu() override;    // whose sound cue plays after update
    void drawWorld(double alpha) override;    // default: the level (viewer.render); Intro / Result: black; Editor: its own
    void drawUi(SDL_Renderer* r, int uw, int uh) override;  // the old `case Screen::Options:` of the frame
};
```

The base class holds `AppContext& a`. Screens change screen with `a.screen = ScreenId::X` and use the shared helpers
(`a.transition`, `a.fadeThrough`, `a.openOptions`, `a.startLevel`, ...). The order of every check is kept: the event loop
runs the global steps first (F11, F7 kit demo, F8 stats, Options' early text, F6 workshop, Android remote keys, 3DS
stylus, touch fingers, pads), then `screen.event()`, then the generic key -> `UiInput` mapping, then `screen.key()`.
Each old per-screen block guarded by `screen == X` moves into X's `event()` in its old order, so the result is the same.

## ScreenStack

`ScreenStack` owns one object per `ScreenId` and gives the current one. The current id stays one field
(`AppContext::screen`) and the "where Back goes" fields stay as they were (`optionsReturn`, `changelogReturn`,
`profileNav`): turning them into real push / pop would change some Back paths (for example Name -> Profile reopens the
profile), so that is left for D4-D6, which redo those menus anyway. Transitions stay the existing `SceneTransition`
(`fx`, `afterFx`, `transition`, `fadeThrough`, `irisThrough`), now members of AppContext.

## Flags instead of screen lists

`ScreenFlags flagsFor(ScreenId, const NavState&)` (pure). `NavState` carries what the old lists looked at: where Options and
What's new return to, whether a level is being played, whether the editor is play-testing or picking a level, and whether
a question is shown over the world map. `tests/screen_flags_test.cpp` keeps the OLD expressions word for word and checks
every screen x every NavState gives the same answer.

| Flag | Old list (main.cpp) | True for |
|---|---|---|
| `overTitle` (the demo stage plays behind) | `overTitle` in the tick | Title, StageSelect, Levels, Credits, Update, StagePack, Challenge, Planet, Adventure, Worlds, Ask, PickIcon, Name; Summary when no level is playing; Options / Controls / Profile / Avatar opened from the title; Changelog from the title or from Options-over-title |
| `attractFade` | the `attractFx.draw` list in the frame | Title, StageSelect, Levels, Credits, Options, Controls, Profile, Avatar, StagePack, Challenge, Planet, Adventure, Worlds, Changelog, Ask |
| `kitAccent` (accent follows the stage behind) | the `kit::setStyle` list before the draw switch | StageSelect, Credits, Controls, Confirm, Ask, Server, Update, Changelog |
| `pausesMusic` | `audio.pauseBGM(...)` | Pause, Confirm; Options / Controls / Profile / Avatar / Changelog-from-Options opened from the pause menu |
| `inOptions` | `inOptions` in the music code | Options, Controls, Profile, Avatar; Changelog opened from Options |
| `allowsWorkshop` (F6) | the F6 key | Title, Levels, Play, Pause; Editor when not play-testing |
| `allowsDevOverlays` (F7 / F8) | the F7 / F8 keys | every screen but Play and Editor |
| `touchOverlay` | touch fingers + the overlay draw | every screen but Editor |
| `savesStats` | `mvr::stats::takeDirty()` | every screen but Play |
| `makesThumbs` | the level-picture work before the world pass | Levels; Editor while its Open list is up |
| `startCancels` (pad / touch Start = Back) | `screen == Pause ? cancel : confirm` | Pause |
| `playBottom` (3DS HUD on the bottom screen) | `inPlay` in the 3DS block | Play, Pause, Confirm |

## AppContext

`struct AppContext` is main()'s old locals, declared in the same order (so they are built and destroyed in the same order),
built by its constructor in the same steps with the same `boot.frame(50 / 60 / 70 / 80 / 95 / 100)` calls between them.
The old lambdas are member functions with the same names and bodies (`openAttract`, `tickAttract`, `startLevel`,
`showIntro`, `endRun`, `openRunStage`, `openMap`, `askYesNo`, `offerTutorial`, `toTitle`, `openOptions`, `saveConfig`,
`applyWindow`, ...). `shutdown()` runs the old end-of-main resets in the old order; main() then closes audio, SDL_image
and the window as before.

## Display layer (for D17)

`Display` wraps the window's targets: `primary` is the window's UI canvas (beginUi / menu area / endUi), `secondary` is
the 3DS bottom screen (beginBottom / endBottom; `hasSecondary()` is false elsewhere). The old 3DS bottom-screen block
moves there unchanged (`Display::drawSecondary`), and the touch overlay draw (window pixels after endUi) too. D17 adds
the Wii U GamePad as another secondary target and lets a screen draw to it (`AppScreen::drawSecondary`, default: the
current 3DS behaviour).

## Commit plan

1. This design.
2. AppContext: main()'s state and lambdas move into `game/screens/` (LaunchArgs, Boot, ScreenId, AppContext, AppInput,
   AppFrame). Screen code is still one switch in AppFrame / AppInput. main() about 100 lines.
3. AppScreen + ScreenStack + ScreenFlags (+ `mvr_screen_tests`) + Display. The tick / frame / event loop call the screen
   object when one is registered, else the old switch.
4. One commit per screen: its `case`s, event blocks, pad / touch bits, music branch and sound cue move into
   `game/screens/<Name>.cpp`. The old switch shrinks each time and is gone after the last one.
5. Cleanup: every ScreenId has its screen, so the loop calls `AppContext::current()` (no fallback switches left).

Note for review: the Levels commit (329c870) also removed the shared Pause / Confirm mouse block by mistake (a block
cut ran one block too far); hover / click on the pause menu and the restart question was missing in the four commits
329c870..4cfcdb2 and comes back in the Confirm / Pause commits through their own `event()`. The final tree has it.

Each commit builds `MultiverseRevival` (+ `mvr_screen_tests` from step 3) through `tools/build_lock.ps1 -j 6`. At the end
every `mvr_*` test runs and a screenshot sweep of every screen (SMB / SMW / NSMB attract stage at 1280x720, 1920x1080
and 400x240) is compared with the one taken before step 2.

## For the branches that rebase onto this

- A screen's drawing: `game/screens/<Name>.cpp`, `drawUi()` (`drawWorld()` for the world pass).
- A screen's menu input: `update()`; mouse / typing: `event()`; pad / touch extras: `pad()` / `touch()`.
- Opening a screen from another: the helper in AppContext (`openOptions`, `openSlots`, ...) or `a.screen = ScreenId::X`.
- A new screen: add the id to `ScreenId.h`, the class to `Screens.h`, a file, and its line in `makeScreens()`; set its
  flags in `ScreenFlags.cpp` (and the test's expected table).
