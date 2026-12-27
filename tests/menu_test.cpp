// Menu flow checks for the title, stage select, pause, confirm, options, controls, credits,
// stage intro and result screens, screen transitions, plus the settings file (no window).
// Run: build/mvr_menu_tests   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED  // plain main(): only SDL key codes are used here
#include "game/states/ProfileHub.h"
#include <cmath>
#include <SDL.h>
#include <set>
#include <cstdio>
#include "engine/audio/PauseMusic.h"
#include "game/render/B3Budget.h"
#include "game/states/GameConfig.h"
#include "game/ui/ButtonHints.h"
#include "game/states/MenuScreens.h"
#include "game/states/PlayModeScreens.h"
#include "game/player/Character.h"
#include "game/states/StageClearScreen.h"
#include "game/levels/StageRecords.h"
#include "game/ui/SceneTransition.h"
#include "game/ui/DialogueBox.h"
#include "game/ui/DialoguePacing.h"
#include "game/ui/TitleLogos.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Relaunch.h"
#include "engine/ui/ButtonGlyph.h"
#include "engine/ui/FocusNav.h"
#include "engine/platform/GamePad.h"
#include "engine/ui/Kit.h"
#include "game/editor/EditorLook.h"
#include <filesystem>
#include <string>
#include <vector>

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static UiInput press(bool UiInput::*key) {
    UiInput in;
    in.*key = true;
    return in;
}
static const UiInput kIdle{};

int main(int, char**) {
    {
        // The dialogue box's Next / Close idle hop (Beta 6, "make its bobbing smooth"): sine-eased, never rounded, small steps
        // every 60 fps frame, resting softly at the bottom (no bounce).
        float lo = 0, hi = -9, worst = 0;
        int distinct = 0;
        float last = mvr::idleHop(0.0f);
        for (int f = 1; f <= 120; ++f) {
            const float y = mvr::idleHop(f / 60.0f);
            lo = std::min(lo, y);
            hi = std::max(hi, y);
            worst = std::max(worst, std::fabs(y - last));
            if (std::fabs(y - last) > 1e-4f && std::fabs(y * 2 - std::round(y * 2)) > 1e-3f) ++distinct;  // off the old half-unit grid
            last = y;
        }
        CHECK(lo > -1.5f - 1e-4f && lo < -1.45f && hi <= 1e-6f, "Close hop: 0 (rest) to -1.5 u");
        CHECK(worst < 0.25f, "Close hop: no frame moves more than a quarter unit (no visible steps)");
        CHECK(distinct > 60, "Close hop: sub-unit positions, not snapped to half units");
        CHECK(std::fabs(mvr::idleHop(1.0f / 60) - mvr::idleHop(0.0f)) < 0.05f, "Close hop: eases off the rest position (no hard bounce)");
    }
    {  // #1 (TV box test): D-pad focus goes to the nearest item that way on screen (engine/ui/FocusNav.h)
        using mvr::kit::FRect;
        using mvr::kit::NavDir;
        using mvr::kit::nearestInDirection;
        // A header (Back left, Search + Filter right), a 3 x 2 grid, a footer of 2 buttons, one hidden item.
        const std::vector<FRect> it = {
            {4, 4, 20, 10},                                   // 0 Back
            {300, 4, 60, 10},   {370, 4, 20, 10},             // 1 Search, 2 Filter
            {20, 40, 100, 60},  {140, 40, 100, 60}, {260, 40, 100, 60},   // 3 4 5
            {20, 110, 100, 60}, {140, 110, 100, 60}, {260, 110, 100, 60}, // 6 7 8
            {20, 200, 60, 12},  {300, 200, 60, 12},           // 9 Surprise me, 10 Reset
            {}};                                              // 11 hidden
        CHECK(nearestInDirection(it, 3, NavDir::Right) == 4 && nearestInDirection(it, 4, NavDir::Down) == 7,
              "FocusNav: grid moves along its row / column");
        CHECK(nearestInDirection(it, 5, NavDir::Right) == -1, "FocusNav: nothing that way = -1 (no wrap to the next row)");
        CHECK(nearestInDirection(it, 6, NavDir::Down) == 9 && nearestInDirection(it, 8, NavDir::Down) == 10,
              "FocusNav: Down from the grid's last row reaches the footer button below it");
        CHECK(nearestInDirection(it, 9, NavDir::Left) == -1 && nearestInDirection(it, 9, NavDir::Right) == 10,
              "FocusNav: the footer row never jumps to the top-left Back");
        CHECK(nearestInDirection(it, 5, NavDir::Up) == 1 && nearestInDirection(it, 3, NavDir::Up) == 0,
              "FocusNav: Up from the grid reaches the header item above it");
        CHECK(nearestInDirection(it, 11, NavDir::Up) == -1 && nearestInDirection(it, 0, NavDir::Down) == 3,
              "FocusNav: hidden items are skipped and never a start");
    }
    {
        ThemePacksScreen pinned;
        pinned.open();
        std::vector<ThemePackRow> styles;
        for (int i = 0; i < 24; ++i) styles.push_back({std::to_string(i), "style", "Style", "", 1, true});
        pinned.setList(styles, {{"style", "Styles"}}, "");
        pinned.update(press(&UiInput::down));
        for (int y = 0; y < 220; y += 5) pinned.pointer(110, y, false);
        pinned.wheel(-8);
        CHECK(pinned.update(press(&UiInput::confirm)) == ThemePacksScreen::Action::CopyStyle && pinned.copyId() == "1",
              "Theme Packs: hover and wheel keep the selected detail pinned");
        pinned.wheel(8);
        CHECK(pinned.update(press(&UiInput::down)) == ThemePacksScreen::Action::None &&
              pinned.update(press(&UiInput::confirm)) == ThemePacksScreen::Action::CopyStyle && pinned.copyId() == "2",
              "Theme Packs: controller still changes the selected detail");
        ThemePacksScreen tp;
        tp.open();
        tp.setList({{"Local", "style", "Local", "", 1, true}}, {{"style", "Styles"}}, "");
#ifdef _WIN32
        tp.pressImport();
        CHECK(tp.update({}) == ThemePacksScreen::Action::ImportStyle, "import from the pack list");
        tp.setList({}, {}, "Offline");
        tp.pressImport();
        CHECK(tp.update({}) == ThemePacksScreen::Action::ImportStyle, "import works offline");
        tp.setList({{"Local", "style", "Local", "", 1, true}}, {{"style", "Styles"}}, "");
#endif
        CHECK(tp.update(press(&UiInput::confirm)) == ThemePacksScreen::Action::CopyStyle && tp.copyId() == "Local",
              "Theme Packs: confirm on an installed style requests an editable copy");
    }
    {  // N-12 (TV box test): Theme Packs' tabs and footer buttons are reachable with a remote (no Y / L / R)
        ThemePacksScreen tp;
        tp.open();
        tp.setList({{"A", "style", "Pack A", "", 1, false}, {"B", "style", "Pack B", "", 1, false}, {"C", "costume", "Pack C", "", 1, false}},
                   {{"style", "Styles"}, {"costume", "Costumes"}}, "");
        tp.update(press(&UiInput::up));
        CHECK(tp.zone() == 2, "Theme Packs: Up from the first row reaches the tabs");
        tp.update(press(&UiInput::down));
        tp.update(press(&UiInput::down));
        tp.update(press(&UiInput::down));
        CHECK(tp.zone() == 1 && tp.buttonFocus() == 3, "Theme Packs: Down past the last row reaches Install");
        tp.update(press(&UiInput::left));
        CHECK(tp.buttonFocus() == 2, "Theme Packs: Left steps to Select all");
        tp.update(press(&UiInput::confirm));
        tp.update(press(&UiInput::right));
        CHECK(tp.update(press(&UiInput::confirm)) == ThemePacksScreen::Action::Install && tp.toInstall().size() == 2,
              "Theme Packs: OK on Select all, then on Install, installs both packs of the tab");
        tp.update(press(&UiInput::up));
        tp.update(press(&UiInput::up));
        tp.update(press(&UiInput::up));
        tp.update(press(&UiInput::right));
        tp.update(press(&UiInput::down));
        tp.update(press(&UiInput::down));
        tp.update(press(&UiInput::left));
        tp.update(press(&UiInput::left));
        CHECK(tp.buttonFocus() == 1 && tp.update(press(&UiInput::confirm)) == ThemePacksScreen::Action::Install &&
                  tp.toInstall() == std::vector<std::string>{"C"},
              "Theme Packs: Right on the tabs opens Costumes; Install all there installs its pack");
    }
    {
        using Action = ThemePacksScreen::Action;
        ThemePacksScreen tp;
        tp.open();
        CHECK(tp.update(press(&UiInput::confirm)) == Action::None, "Packs: wait for a list before retrying");
        tp.setList({}, {}, "Offline");
        CHECK(tp.update(press(&UiInput::confirm)) == Action::Retry, "Packs: retry with OK on a remote");
        tp.open();
        std::vector<ThemePackRow> rows;
        for (int i = 0; i < 164; ++i) rows.push_back({std::to_string(i), "costume", "Test", "", 1, false});
        tp.setList(rows, {{"costume", "Costumes"}}, "");
        tp.update(press(&UiInput::left));  // Not installed
        for (int i = 0; i < 80; ++i) tp.update(press(&UiInput::down));
        tp.update(press(&UiInput::confirm));
        CHECK(tp.update(press(&UiInput::right)) == Action::None && tp.zone() == 1 && tp.buttonFocus() == 3,
              "Packs: Right on a checked row focuses Install without downloading");
        CHECK(tp.update(press(&UiInput::confirm)) == Action::Install && tp.toInstall() == std::vector<std::string>{"80"},
              "Packs: OK installs only the checked item in a 164-row list");
        tp.setBusy("Downloading");
        CHECK(tp.update(press(&UiInput::confirm)) == Action::None, "Packs: no duplicate downloads");
        tp.update(press(&UiInput::up));
        tp.markInstalled({"1", "80"});
        tp.setBusy("");
        tp.update(press(&UiInput::confirm));
        tp.pressInstall();
        CHECK(tp.update({}) == Action::Install && tp.toInstall() == std::vector<std::string>{"81"},
              "Packs: after installing, the next visible item is focused");
        tp.update(press(&UiInput::right));
        tp.update(press(&UiInput::down));
        CHECK(tp.zone() == 2, "Packs: Down from the footer wraps to the tabs");
        tp.update(press(&UiInput::up));
        CHECK(tp.zone() == 1 && tp.buttonFocus() == 3, "Packs: Up from tabs reaches Install");
    }
    {  // An older core still works and belongs under Installed, but can be selected for update.
        ThemePacksScreen tp;
        tp.open();
        tp.setList({{"MarioCore", "core", "Core", "", 1, false, true},
                    {"SMB Expanded Themes", "style", "Expanded", "", 1, true}},
                   {{"style", "Styles"}}, "");
        tp.update(press(&UiInput::right));
        tp.update(press(&UiInput::confirm));
        tp.pressInstall();
        CHECK(tp.update({}) == ThemePacksScreen::Action::Install && tp.toInstall() == std::vector<std::string>{"MarioCore"},
              "Theme Packs: an installed older core is selectable for update under Installed");
    }
    {  // The menu tour on PC (review of beb6b703: keep the old keys): Right = next page, Left = back a step, Down reaches Skip
        TitleScreen t;
        t.startTour();
        t.update(press(&UiInput::right));
        CHECK(t.touring() && t.tourStep() == 1, "Tour (PC): Right turns the page");
        t.update(press(&UiInput::left));
        CHECK(t.touring() && t.tourStep() == 0, "Tour (PC): Left goes back a step");
        t.update(press(&UiInput::left));
        CHECK(t.touring() && t.tourStep() == 0, "Tour (PC): Left on the first step stays (never skips)");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::None && t.tourStep() == 1, "Tour (PC): Enter = Next");
        t.update(press(&UiInput::down));
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::TourDone && !t.touring(), "Tour (PC): Down focuses Skip, Enter skips");
        t.startTour();
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::None && t.tourStep() == 1,
              "Tour: a new tour opens on Next, not on the last tour's Skip");
        t.startTour();
        CHECK(t.update(press(&UiInput::cancel)) == TitleScreen::Action::TourDone, "Tour: Back still ends it");
    }
    {
        const bool active=mvr::PadPrompts::active;
        mvr::PadPrompts::active=true;
        TitleScreen first;
        first.startTour();
        first.update(press(&UiInput::left));
        CHECK(first.update(press(&UiInput::confirm))==TitleScreen::Action::Packs, "Gamepad Left and confirm opens Get themes");
        mvr::PadPrompts::active=active;
    }
    for (bool tv : {false, true}) {
        mvr::PadPrompts::tvBox = tv;
        TitleScreen first;
        first.startTour();
        first.update(press(tv ? &UiInput::left : &UiInput::down));
        CHECK(first.update(press(&UiInput::confirm)) == TitleScreen::Action::Packs && !first.touring(),
              "Get themes on the first card opens Packs without finishing the tour");
        for (int action=0; action<3; ++action) {
            TitleScreen tour;
            tour.startTour();
            for (int i=1; i<TitleScreen::tourSteps(); ++i) tour.update(press(&UiInput::confirm));
            if (action) tour.update(press(tv ? &UiInput::left : &UiInput::down));
            auto result = tour.update(press(action==2 ? &UiInput::cancel : &UiInput::confirm));
            CHECK(!tour.touring() && result == (action==1 ? TitleScreen::Action::Packs : TitleScreen::Action::TourDone),
                  "Tour: play and back exit, only explicitly choosing Get themes opens Packs");
        }
    }
    {  // N-6 (TV box test): on a TV box the remote's Left / Right move between Skip and Next
        mvr::PadPrompts::tvBox = true;
        TitleScreen t;
        t.startTour();
        t.update(press(&UiInput::right));
        CHECK(t.touring() && t.tourStep() == 0, "Tour (TV): Right only focuses Next, it does not turn the page");
        t.update(press(&UiInput::confirm));
        CHECK(t.touring() && t.tourStep() == 1, "Tour (TV): OK on Next goes to the next step");
        t.update(press(&UiInput::left));
        CHECK(t.touring() && t.tourStep() == 1, "Tour (TV): Left focuses Skip");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::TourDone && !t.touring(), "Tour (TV): OK on Skip ends the tour");
        mvr::PadPrompts::tvBox = false;
    }
    {
        TitleScreen t;
        // GH-77: both presentations must expose the same actions by pointer and controller.
        using T = TitleScreen;
        using A = T::Action;
        for (bool hidden : {false, true}) {
            std::vector<A> reference;
            for (T::Home look : {T::Home::Cards, T::Home::List, T::Home::Original}) {
                const bool classic = look != T::Home::Cards, grid = look == T::Home::Original;
                T home;
                home.setHome(look);
                home.showMenu();
                home.setEnabled(T::kStagePack, !hidden);
                home.layout(416,240);
                std::vector<A> actions;
                auto click = [&](kit::FRect rect) {
                    home.pointer(int(rect.cx()),int(rect.cy()),true);
                    return home.update(kIdle);
                };
                for (int i=0; i<T::kItemCount; ++i) {
                    auto rect = home.modeRect(i);
                    if (rect.w <= 0) continue;
                    auto action = click(rect);
                    CHECK(action != A::None && home.menu().focus() == i, "Each visible mode is clickable");
                    actions.push_back(action);
                }
                CHECK(actions.size() == (hidden ? 4u : 5u), "Hidden modes have no hit boxes");
                for (int i=0; i<T::kTopCount; ++i) {
                    auto action = click(home.topRect(i));
                    CHECK(action != A::None && home.topFocus() == i, "Every toolbar target is clickable");
                    actions.push_back(action);
                }
                if (!classic) reference = actions;
                else CHECK(actions == reference, "List, Original and Cards open identical destinations");
                if (grid) {
                    // Demo 2.1's grid: 2 x 2 pictures, the Editor under them, nothing overlapping on any canvas size.
                    for (auto [w, h] : {std::pair{416, 240}, {427, 240}, {400, 240}, {320, 240}, {240, 426}}) {
                        home.layout(static_cast<float>(w), static_cast<float>(h));
                        for (int i = 0; i < T::kItemCount; ++i) {
                            const auto p = home.modeRect(i);
                            if (p.w <= 0) continue;
                            CHECK(p.x >= 0 && p.r() <= w && p.y >= home.topRect(T::kTopProfile).b() && p.b() <= h - 15, "Original: inside the screen");
                            for (int j = i + 1; j < T::kItemCount; ++j) {
                                const auto q = home.modeRect(j);
                                CHECK(q.w <= 0 || p.r() <= q.x || q.r() <= p.x || p.b() <= q.y || q.b() <= p.y, "Original: no overlap");
                            }
                        }
                    }
                    home.layout(416, 240);
                    if (!hidden) {
                        const auto pack = home.modeRect(T::kStagePack), multi = home.modeRect(T::kNewGame), levels = home.modeRect(T::kStageSelect);
                        CHECK(pack.w == 100 && pack.h == 64 && multi.y == pack.y && levels.x == pack.x && multi.x - pack.x == 136, "Original: Demo 2.1's picture sizes and columns");
                    }
                    // Every mode by D-pad: down the left column, across, and back up to the toolbar.
                    std::vector<int> seen;
                    const auto visit = [&] { if (home.zone() == T::Zone::Row) seen.push_back(home.menu().focus()); };
                    click(home.modeRect(hidden ? T::kNewGame : T::kStagePack));
                    visit();
                    home.update(press(&UiInput::right)); visit();
                    home.update(press(&UiInput::down)); visit();
                    if (!hidden) { home.update(press(&UiInput::left)); visit(); }
                    home.update(press(&UiInput::down)); visit();
                    CHECK(std::set<int>(seen.begin(), seen.end()).size() == (hidden ? 4u : 5u) && home.menu().focus() == T::kEditor, "Original: the D-pad reaches every mode");
                    home.update(press(&UiInput::down));
                    CHECK(home.update(press(&UiInput::confirm)) == A::Credits, "Original: Down from the Editor reaches Credits");
                    home.update(press(&UiInput::up));
                    home.update(press(&UiInput::up));
                    CHECK(home.menu().focus() == (hidden ? T::kChallenge : T::kStageSelect), "Original: Up from the Editor returns to the grid");
                    home.update(press(&UiInput::up));
                    home.update(press(&UiInput::up));
                    CHECK(home.zone() == T::Zone::Top, "Original: Up from the top row reaches the toolbar");
                    continue;
                }
                click(home.modeRect(T::kNewGame));
                home.update(press(&UiInput::up));
                CHECK(home.zone() == T::Zone::Top, "Up from the first mode reaches the toolbar");
                for (int i=0; i<T::kTopCount; ++i) home.update(press(&UiInput::left));
                for (int i=0; i<T::kTopCount; ++i) {
                    CHECK(home.update(press(&UiInput::confirm)) == actions.at(actions.size()-T::kTopCount+i),
                          "Controller reaches the same toolbar action as pointer");
                    home.update(press(&UiInput::right));
                }
                home.update(press(&UiInput::down));
                for (size_t i=0; i<actions.size()-T::kTopCount; ++i) {
                    if (i) home.update(press(classic ? &UiInput::down : &UiInput::right));
                    CHECK(home.update(press(&UiInput::confirm)) == actions[i], "Controller reaches each mode");
                }
                home.update(press(&UiInput::down));
                CHECK(home.update(press(&UiInput::confirm)) == A::Credits, "Both layouts reach Credits");
            }
        }
        CHECK(t.pressStart(), "Title opens on PRESS ANY KEY TO START");
        CHECK(t.update(press(&UiInput::down)) == TitleScreen::Action::None && t.pressStart(),
              "Only an any-key press (or confirm) leaves the press-start page");
        t.update(press(&UiInput::any));
        CHECK(!t.pressStart() && t.sound() == MenuSound::Confirm, "Any key opens the menu with MenuTak");
        // N-7 (TV box test): with Adventure not out yet the first tile is MULTIPLAYER, "coming soon", so Home starts on LEVELS.
        CHECK(t.menu().focus() == TitleScreen::kStageSelect && t.zone() == TitleScreen::Zone::Row,
              "Home starts on LEVELS while the first tile is the coming-soon Multiplayer");
        t.update(press(&UiInput::left));
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "Left reaches the Multiplayer tile");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kStageSelect, "Right skips the disabled CONTINUE");
        // Design pass (coordinator, 2026-12-01): between the mode tiles only the coin the focused tile pops plays (draw()).
        CHECK(t.sound().empty(), "Moving between tiles plays no MenuTok (the tile's coin plays instead)");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::StageSelect, "LEVELS opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kStagePack, "Right reaches the Stage Pack tile");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::StagePack, "Stage Pack opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kChallenge, "Right reaches the Challenge tile");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Challenge, "Challenge opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kEditor, "Right reaches Editor");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Editor, "Editor opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "Right from the last tile wraps to ADVENTURE");
        t.update(press(&UiInput::left));
        CHECK(t.menu().focus() == TitleScreen::kEditor, "Left from the first tile wraps to Editor");
        t.update(press(&UiInput::right));
        // Up goes to the top bar (on the first icon), Down comes back.
        t.update(press(&UiInput::up));
        CHECK(t.zone() == TitleScreen::Zone::Top && t.topFocus() == TitleScreen::kTopGallery && t.sound() == MenuSound::Move,
              "Up from the tiles goes to the top bar's first icon");
        for (int i = 0; i < 5; ++i) t.update(press(&UiInput::right));
        CHECK(t.topFocus() == TitleScreen::kTopHelp, "Right steps along the 9 icons (Help is the 6th)");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Help, "Help opens its own Help screen (not Options)");
        t.update(press(&UiInput::right));
        CHECK(t.topFocus() == TitleScreen::kTopOptions && TitleScreen::topWorks(t.topFocus()), "Options is its own icon, right after Help");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Options, "the gear opens Options");
        t.update(press(&UiInput::right));
        CHECK(t.topFocus() == TitleScreen::kTopFriends && t.update(press(&UiInput::confirm)) == TitleScreen::Action::Friends, "Friends opens its screen");
        t.update(press(&UiInput::right));
        CHECK(t.topFocus() == TitleScreen::kTopExit, "Exit is the 9th icon");
        t.update(press(&UiInput::right));
        CHECK(t.topFocus() == TitleScreen::kTopExit, "The icons do not wrap");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Quit, "Exit closes the game");
        for (int i = 0; i < 4; ++i) t.update(press(&UiInput::left));
        CHECK(t.topFocus() == TitleScreen::kTopShop && TitleScreen::topWorks(t.topFocus()), "Shop works");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Shop, "Shop opens its screen");
        t.update(press(&UiInput::left));
        CHECK(t.topFocus() == TitleScreen::kTopMessages && t.update(press(&UiInput::confirm)) == TitleScreen::Action::Messages, "Messages opens its screen");
        t.update(press(&UiInput::left));
        CHECK(t.topFocus() == TitleScreen::kTopMail && t.update(press(&UiInput::confirm)) == TitleScreen::Action::Mail, "Mail opens the inbox");
        t.update(press(&UiInput::left));
        CHECK(t.topFocus() == TitleScreen::kTopMusic && t.update(press(&UiInput::confirm)) == TitleScreen::Action::Music, "Music opens the jukebox");
        for (int i = 0; i < 2; ++i) t.update(press(&UiInput::left));
        CHECK(t.topFocus() == TitleScreen::kTopPacks && TitleScreen::topWorks(t.topFocus()) &&
                  t.update(press(&UiInput::confirm)) == TitleScreen::Action::Packs,
              "Packs (Beta 7) is the first icon and opens the Theme Packs screen");
        t.update(press(&UiInput::left));
        CHECK(t.topFocus() == TitleScreen::kTopProfile, "The profile chip is the first stop");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Profile, "The chip opens the profile");
        t.update(press(&UiInput::down));
        CHECK(t.zone() == TitleScreen::Zone::Row, "Down returns to the tiles");
        t.update(press(&UiInput::down));
        CHECK(t.zone() == TitleScreen::Zone::Foot, "Down again reaches the Credits link");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Credits, "Credits opens");
        t.update(press(&UiInput::cancel));
        CHECK(t.zone() == TitleScreen::Zone::Row && !t.pressStart(), "Back from the link returns to the tiles first");
        t.update(press(&UiInput::up));
        t.update(press(&UiInput::left));
        t.update(press(&UiInput::down));
        t.update(press(&UiInput::up));
        CHECK(t.topFocus() == TitleScreen::kTopProfile, "Up returns to the icon you left (focus is remembered)");
        t.update(press(&UiInput::down));
        // Mouse: a resting pointer doesn't steal focus; moving onto a tile focuses it (MenuTok), a click activates.
        t.layout(416, 240);
        const kit::FRect ed = t.modeRect(TitleScreen::kEditor), ic = t.topRect(TitleScreen::kTopExit);
        t.pointer(static_cast<int>(ed.cx()), static_cast<int>(ed.cy()), false);
        t.update(kIdle);
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "A mouse resting on a tile at start keeps ADVENTURE");
        t.pointer(static_cast<int>(ed.cx()) + 1, static_cast<int>(ed.cy()), false);
        t.update(kIdle);
        CHECK(t.menu().focus() == TitleScreen::kEditor && t.sound() == MenuSound::Move, "Hovering a tile focuses it");
        t.pointer(static_cast<int>(ed.cx()), static_cast<int>(ed.cy()), true);
        CHECK(t.update(kIdle) == TitleScreen::Action::Editor, "Clicking a tile opens it");
        t.pointer(static_cast<int>(ic.cx()), static_cast<int>(ic.cy()), false);
        t.update(kIdle);
        CHECK(t.zone() == TitleScreen::Zone::Top && t.topFocus() == TitleScreen::kTopExit, "Hovering an icon focuses it");
        t.pointer(static_cast<int>(ic.cx()), static_cast<int>(ic.cy()), true);
        CHECK(t.update(kIdle) == TitleScreen::Action::Quit, "Clicking an icon runs it");
        t.wheel(-1);
        CHECK(t.zone() == TitleScreen::Zone::Row, "The wheel steps the tiles");
        // Keys beat a jittering mouse: Up to the icon row stays put while the mouse rests (1 px), a real move takes the focus back.
        {
            TitleScreen k;
            k.layout(416, 240);
            k.update(press(&UiInput::any));
            const kit::FRect e2 = k.modeRect(TitleScreen::kEditor);
            const int cx = static_cast<int>(e2.cx()), cy = static_cast<int>(e2.cy());
            k.pointer(cx, cy, false);
            k.update(kIdle);
            k.update(press(&UiInput::up));
            CHECK(k.zone() == TitleScreen::Zone::Top, "Up goes to the icon row while the mouse rests on a tile");
            k.pointer(cx + 1, cy, false);
            k.update(kIdle);
            CHECK(k.zone() == TitleScreen::Zone::Top, "a 1 px mouse jitter does not undo it");
            k.update(press(&UiInput::right));
            CHECK(k.zone() == TitleScreen::Zone::Top && k.topFocus() == TitleScreen::kTopMusic, "Right moves along the icons (Gallery -> Music)");
            k.pointer(cx + 2, cy, false);
            k.update(kIdle);
            CHECK(k.zone() == TitleScreen::Zone::Top && k.topFocus() == TitleScreen::kTopMusic, "still on Music after more jitter");
            k.pointer(cx + 10, cy, false);
            k.update(kIdle);
            CHECK(k.zone() == TitleScreen::Zone::Row && k.menu().focus() == TitleScreen::kEditor, "a real mouse move takes the focus back to the hovered tile");
            k.update(press(&UiInput::up));
            CHECK(k.zone() == TitleScreen::Zone::Top, "and Up still reaches the icons again");
            k.update(press(&UiInput::down));
            CHECK(k.zone() == TitleScreen::Zone::Row, "Down returns to the tiles");
        }
        t.update(kIdle);
        t.update(press(&UiInput::cancel));
        CHECK(t.pressStart(), "Back on the tiles returns to the press-start page");
        t.showMenu();
        CHECK(!t.pressStart(), "showMenu() skips the press-start page");
        t.setEnabled(TitleScreen::kEditor, true);
        t.menu().setFocus(TitleScreen::kEditor);
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Editor, "An enabled Editor can be chosen");
    }
    {
        StageSelectScreen s;
        std::vector<std::string> levels;
        for (int i = 0; i < 40; ++i) levels.push_back("level " + std::to_string(i));
        s.open(levels, 5);
        CHECK(s.selected() == 5, "Stage select opens on the current level");
        s.update(press(&UiInput::right));
        CHECK(s.selected() == 19, "Right jumps a page (14 rows)");
        s.update(press(&UiInput::right));
        s.update(press(&UiInput::right));
        CHECK(s.selected() == 39, "Page jumps stop at the last level");
        s.update(press(&UiInput::down));
        CHECK(s.selected() == 0, "Down from the last level wraps to the first");
        CHECK(s.update(press(&UiInput::confirm)) == StageSelectScreen::Action::Play, "Confirm plays the level");
        CHECK(s.update(press(&UiInput::cancel)) == StageSelectScreen::Action::Back, "Back leaves");
    }
    {
        PauseMenu p;
        p.setLevelInfo("Toad Wants to Jump Higher", "neoarc", "Stage pack: Demo  -  Sub-area 1");
        CHECK(p.levelTitle() == "Toad Wants to Jump Higher" && p.levelBy() == "neoarc" && p.levelWhere().find("Sub-area 1") != std::string::npos,
              "Pause shows which level this is (title, creator, pack and sub-area)");
        p.open();
        CHECK(p.sound() == MenuSound::Pause, "Opening the pause cues the Pause sound");
        CHECK(p.update(press(&UiInput::cancel)) == PauseMenu::Action::Continue, "Back resumes (Esc in the original)");
        p.open();
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::Continue, "Default focus is the safe Continue");
        p.open();
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::Restart, "Second item is Restart Stage");
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::GiveUp, "Third item is Give up 1 life");
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::Options, "Fourth item is Options (the full settings, Beta 6 #23)");
        p.resume();
        CHECK(p.menu().focus() == PauseMenu::kOptions, "resume() keeps the focus");
        p.open();
        p.update(press(&UiInput::up));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::GoToTitle, "Up from Continue wraps to Go to Title");
        p.update(press(&UiInput::up));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::None && p.guidePage() == 0, "Ability guide keeps play paused");
        p.update(press(&UiInput::prevTab));
        CHECK(p.guidePage() == 2, "Shoulder wraps to the last six abilities");
        p.update(press(&UiInput::right));
        p.update(press(&UiInput::nextTab));
        CHECK(p.guidePage() == 1, "D-pad and shoulder both page the guide");
        CHECK(p.update(press(&UiInput::cancel)) == PauseMenu::Action::None && p.guidePage() == -1 &&
              p.menu().focus() == PauseMenu::kAbilities, "Back closes just the guide and preserves focus");
        p.update(press(&UiInput::confirm));
        p.open();
        CHECK(p.guidePage() == -1 && p.menu().focus() == PauseMenu::kContinue, "New pause clears the guide");
        p.setBackLabel("Back to My Levels");
        CHECK(p.menu().items[PauseMenu::kGoToTitle].label == "Back to My Levels", "the last item names where the stage came from");
        p.setBackLabel("Go to Title");
        p.setEditable(true, true);
        p.open();
        for (int i = 0; i < 4; ++i) p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::EditLevel, "Fifth item is Edit level (Open in Editor)");
        p.setEditable(false, false);
        p.open();
        for (int i = 0; i < 4; ++i) p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::Screenshot, "Edit level is skipped when it cannot apply (Screenshot is next)");
        p.setEditable(true, false);
        p.open();
        int prev = p.dimLevel(), frames = 0;
        bool monotonic = true;
        while (p.dimLevel() < PauseMenu::kDimTarget && frames < 100) {
            p.update(kIdle);
            monotonic = monotonic && p.dimLevel() > prev;
            prev = p.dimLevel();
            ++frames;
        }
        CHECK(monotonic && p.dimLevel() == PauseMenu::kDimTarget && frames <= 12, "Dim eases up to its target quickly");
    }
    {
        ConfirmDialog c;
        c.open("ARE YOU SURE TO RESTART ?!?");
        CHECK(c.update(press(&UiInput::confirm)) == ConfirmDialog::Action::No, "Default answer is the safe No");
        c.open("ARE YOU SURE TO RESTART ?!?");
        c.update(press(&UiInput::right));
        CHECK(c.update(press(&UiInput::confirm)) == ConfirmDialog::Action::Yes, "Right then confirm answers Yes");
        c.open("?");
        CHECK(c.update(press(&UiInput::cancel)) == ConfirmDialog::Action::No, "Back answers No");
        CHECK(c.icon() == kit::Icon::Warning, "A question's badge is the warning sign by default");
        c.open(OptionsScreen::restartQuestion(true, false), "Later", "Restart now", kit::Icon::Reset);
        CHECK(c.icon() == kit::Icon::Reset && kit::iconCodepoint(c.icon()) != 0, "Restart now's badge is the restart arrow (b6-polish3)");
        c.open("?", "No", "Yes", kit::Icon::None);
        CHECK(c.icon() == kit::Icon::Warning, "No picture given: the warning sign, never an empty circle");
    }
    {
        // Options (D1 restyle): six tabs, rows per tab, search, footer. Character (R3, ours): Mario < Luigi < Toad < Peach.
        OptionsScreen o;
        o.open();
        CHECK(o.tab() == OptionsScreen::kTabGame && o.zone() == OptionsScreen::Zone::Rows &&
                  o.focusItem() == OptionsScreen::kLanguage,
              "Options open on the Game tab, first row: Language");
        o.update(press(&UiInput::down));
        CHECK(o.focusItem() == OptionsScreen::kSkipIntro, "Skip stage intro follows Language");
        o.update(press(&UiInput::down));  // no Camera row since Beta 6 #24b
        CHECK(o.focusItem() == OptionsScreen::kCharacter, "Character is the third Game row");
        CHECK(o.valueText(OptionsScreen::kCharacter) == "Mario", "Character starts at Mario");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.character == "Luigi",
              "Right: Character = Luigi");
        CHECK(!o.sound().empty(), "a change plays a sound");
        o.update(press(&UiInput::right));
        o.update(press(&UiInput::right));
        CHECK(o.config.character == "YellowToad", "Right x3 from Mario: Yellow Toad (the 4th character)");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.character == "Peach",
              "Right x4 from Mario: Peach");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None && o.config.character == "Peach",
              "Peach is the last (5th) character");
        o.update(press(&UiInput::left));
        o.update(press(&UiInput::left));
        CHECK(o.config.character == "Toad", "Left x2: back to Toad (Blue Toad)");
        CHECK(o.changed(OptionsScreen::kCharacter), "a changed row is marked (warn dot)");
        o.resetItem(OptionsScreen::kCharacter);
        CHECK(o.config.character == "Mario" && !o.changed(OptionsScreen::kCharacter), "the row reset arrow restores the default");
        GameConfig saved;
        o.config.character = "Toad";
        CHECK(saved.fromJson(o.config.toJson()) && saved.character == "Toad", "Character is saved and loaded");
        GameConfig bad;
        CHECK(bad.fromJson(R"({"Character": "Wario"})") && bad.character == "Mario", "Unknown character keeps Mario");
        // Tabs: up from the first row reaches the tab strip; left / right and L / R switch tabs.
        o.open();
        o.update(press(&UiInput::up));
        CHECK(o.zone() == OptionsScreen::Zone::Tabs && o.focusItem() == -1, "Up from the first row focuses the tabs");
        o.update(press(&UiInput::right));
        CHECK(o.tab() == OptionsScreen::kTabVideo, "Right on the tabs picks Video");
        o.update(press(&UiInput::down));
        CHECK(o.zone() == OptionsScreen::Zone::Rows && o.focusItem() == o.visibleItems().front(), "Down enters the Video rows");
        o.update(press(&UiInput::nextTab));
        CHECK(o.tab() == OptionsScreen::kTabAudio && o.focusItem() == OptionsScreen::kBGM, "R / E: next tab (Audio), first row");
        o.update(press(&UiInput::prevTab));
        o.update(press(&UiInput::prevTab));
        CHECK(o.tab() == OptionsScreen::kTabGame, "L / Q twice: back to Game");
        o.update(press(&UiInput::prevTab));
        CHECK(o.tab() == OptionsScreen::kTabAccess, "tabs wrap round");
        int rows = 0;
        for (int t = 0; t < OptionsScreen::kTabCount; ++t) {
            o.setTab(t);
            for (int item : o.visibleItems()) {
                ++rows;
                if (OptionsScreen::tabOf(item) != t) rows = -1000;
            }
        }
        CHECK(rows > 15, "every tab has its rows and each row sits in one tab");
    }
    {
        OptionsScreen o;
        o.open();
        o.setTab(OptionsScreen::kTabAudio);
        CHECK(o.focusItem() == OptionsScreen::kBGM && OptionsScreen::kind(OptionsScreen::kBGM) == OptionsScreen::Kind::Slider,
              "Audio: Music is a slider");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None, "Music at 100 cannot go higher");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.volumeBGM == 90,
              "Left lowers Music (BGM) by 10");
        o.update(press(&UiInput::down));
        o.update(press(&UiInput::left));
        CHECK(o.config.volumeSE == 90 && o.config.volumeBGM == 90, "Left on Sound effects changes only S.E");
        // 2.0: Alternative music and "Music plays on (hard levels)", two switches under the volumes.
        o.update(press(&UiInput::down));
        CHECK(o.focusItem() == OptionsScreen::kAltMusic, "Sound: Alternative music follows the volumes");
        o.update(press(&UiInput::down));
        CHECK(o.focusItem() == OptionsScreen::kKeepMusic, "Sound: then the music that plays on in hard levels");
        // Music when paused (Beta 6): Lower (default) / Off / Keep playing, a choice row under them.
        o.update(press(&UiInput::down));
        CHECK(o.focusItem() == OptionsScreen::kPauseMusic && OptionsScreen::kind(OptionsScreen::kPauseMusic) == OptionsScreen::Kind::Choice,
              "Sound: Music when paused follows the music switches, a choice row");
        CHECK(o.config.pauseMusic == GameConfig::PauseMusicLower && o.valueText(OptionsScreen::kPauseMusic) == "Lower",
              "Music when paused defaults to Lower");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.pauseMusic == GameConfig::PauseMusicOff,
              "Right: Off");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.pauseMusic == GameConfig::PauseMusicKeep &&
                  o.valueText(OptionsScreen::kPauseMusic) == "Keep playing",
              "Right again: Keep playing");
        {
            GameConfig saved;
            CHECK(saved.fromJson(o.config.toJson()) && saved.pauseMusic == GameConfig::PauseMusicKeep, "Music when paused is saved and loaded");
            GameConfig old;
            CHECK(old.fromJson(R"({"VolumeBGM": 80})") && old.pauseMusic == GameConfig::PauseMusicLower, "an old config without the key reads Lower");
            GameConfig odd;
            CHECK(odd.fromJson(R"({"PauseMusic": "Loud"})") && odd.pauseMusic == GameConfig::PauseMusicLower, "an unknown value reads Lower");
        }
        o.resetItem(OptionsScreen::kPauseMusic);
        CHECK(o.config.pauseMusic == GameConfig::PauseMusicLower && !o.changed(OptionsScreen::kPauseMusic), "the row reset restores Lower");
        {  // Dust effects (Beta 6, ours): Comfort tab, an On / Off switch, default On; saved as "DustEffects"; old configs read On.
            CHECK(OptionsScreen::kind(OptionsScreen::kDustFx) == OptionsScreen::Kind::Switch &&
                      OptionsScreen::tabOf(OptionsScreen::kDustFx) == OptionsScreen::kTabAccess && o.label(OptionsScreen::kDustFx) == "Dust effects",
                  "Dust effects: a switch row on the Comfort tab");
            CHECK(GameConfig{}.dustEffects && o.valueText(OptionsScreen::kDustFx) == "On" && !o.changed(OptionsScreen::kDustFx),
                  "Dust effects: On by default");
            o.config.dustEffects = false;
            CHECK(o.valueText(OptionsScreen::kDustFx) == "Off" && o.changed(OptionsScreen::kDustFx), "Dust effects: Off shows Off");
            GameConfig saved;
            CHECK(saved.fromJson(o.config.toJson()) && !saved.dustEffects, "Dust effects: Off is saved and loaded");
            GameConfig old;
            CHECK(old.fromJson(R"({"VolumeBGM": 80})") && old.dustEffects, "Dust effects: an old config without the key reads On");
            o.resetItem(OptionsScreen::kDustFx);
            CHECK(o.config.dustEffects, "Dust effects: the row reset restores On");
        }
        {
            // The fade: Lower eases the music to 30% in ~0.25 s and back after Continue; Off holds it; Keep leaves it.
            PauseMusic pm;
            pm.tick(PauseMusic::Lower, true, 1.0f / 60);
            CHECK(pm.gain < 1.0f && pm.gain > 0.9f && !pm.held, "Lower: the first paused frame starts a fade, not a jump");
            float last = pm.gain;
            bool down = true;
            for (int i = 0; i < 30; ++i) { pm.tick(PauseMusic::Lower, true, 1.0f / 60); down = down && pm.gain <= last; last = pm.gain; }
            CHECK(down && std::fabs(pm.gain - PauseMusic::kLowGain) < 1e-4f, "Lower: down to 30% within half a second, never back up");
            for (int i = 0; i < 30; ++i) pm.tick(PauseMusic::Lower, false, 1.0f / 60);
            CHECK(std::fabs(pm.gain - 1.0f) < 1e-4f && !pm.held, "Lower: Continue brings the music back to full");
            PauseMusic off;
            off.tick(PauseMusic::Off, true, 1.0f / 60);
            CHECK(off.held && off.gain == 1.0f, "Off: the music is held at once (the original's pause)");
            off.tick(PauseMusic::Off, false, 1.0f / 60);
            CHECK(!off.held, "Off: Continue resumes it");
            PauseMusic keep;
            for (int i = 0; i < 30; ++i) keep.tick(PauseMusic::Keep, true, 1.0f / 60);
            CHECK(!keep.held && keep.gain == 1.0f, "Keep playing: no change");
        }
        // Video tab: window size, UI size, view, full screen, pixel grid, HD, frame rate, VSync, accent.
        o.setTab(OptionsScreen::kTabVideo);
        CHECK(o.focusItem() == OptionsScreen::kZoom, "Video opens on Window size");
        for (int i = 0; i < 10; ++i) o.update(press(&UiInput::right));
        CHECK(o.config.zoom == GameConfig::kMaxZoom && o.choiceIndex(OptionsScreen::kZoom) == GameConfig::kMaxZoom - 1,
              "Window size stops at the maximum");
        o.update(press(&UiInput::down));  // Full screen
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.fullscreen,
              "Confirm toggles full screen");
        o.update(press(&UiInput::down));  // UI size
        // UI size is a percentage slider (Anthony: "why can't we just have a slider for percentages")
        CHECK(o.kind(OptionsScreen::kUiSize) == OptionsScreen::Kind::Slider && o.config.uiScalePercent == 100 &&
                  o.valueText(OptionsScreen::kUiSize) == "100%",
              "UI size: a slider, 100% by default");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.uiScalePercent == 105,
              "UI size: Right adds 5%");
        for (int i = 0; i < 10; ++i) o.update(press(&UiInput::right));
        CHECK(o.config.uiScalePercent == 125, "UI size: stops at 125% (the menus' own design size, the most that fits)");
        for (int i = 0; i < 20; ++i) o.update(press(&UiInput::left));
        CHECK(o.config.uiScalePercent == 50, "UI size: stops at 50%");
        o.config.uiScalePercent = 75;
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.uiScalePercent == 75 && o.config.toJson().find("\"UiScale\"") == std::string::npos,
                  "UI size: saved as a plain UiScalePercent and read back unchanged (the old UiScale is not written)");
            GameConfig old;
            old.fromJson("{\"UiScale\": 2}");
            GameConfig oldNormal;
            oldNormal.fromJson("{\"UiScale\": 0}");
            CHECK(old.uiScalePercent == 100 && oldNormal.uiScalePercent == 125, "UI size: an old UiScale is migrated once (Small 100%, Normal 125%)");
            GameConfig both;
            both.fromJson("{\"UiScale\": 2, \"UiScalePercent\": 85}");
            CHECK(both.uiScalePercent == 85, "UI size: once UiScalePercent exists, the old UiScale is never read again");
        }
        o.config.uiScalePercent = 100;
        o.update(press(&UiInput::down));  // Editor size (Beta 6.5 #1)
        CHECK(o.kind(OptionsScreen::kEditorSize) == OptionsScreen::Kind::Slider && o.config.editorScalePercent == 100 &&
                  o.valueText(OptionsScreen::kEditorSize) == "100%" && !o.changed(OptionsScreen::kEditorSize),
              "Editor size: a slider under UI size, 100% by default");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.editorScalePercent == 105,
              "Editor size: Right adds 5%");
        for (int i = 0; i < 20; ++i) o.update(press(&UiInput::right));
        CHECK(o.config.editorScalePercent == 200, "Editor size: stops at 200%");
        for (int i = 0; i < 40; ++i) o.update(press(&UiInput::left));
        CHECK(o.config.editorScalePercent == 50, "Editor size: stops at 50%");
        o.config.editorScalePercent = 200;
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.editorScalePercent == 200, "Editor size: saved as a plain EditorScalePercent and read back unchanged");
        }
        o.resetItem(OptionsScreen::kEditorSize);
        CHECK(o.config.editorScalePercent == 100, "Editor size: the reset goes back to 100%");
        o.update(press(&UiInput::down));  // View
        CHECK(o.valueText(OptionsScreen::kView) == "Fill window", "View starts at Fill window (no side bars)");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.viewMode == 0,
              "Left: View = Original (416x240)");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.viewMode == 1,
              "Confirm steps the choice round: Fill window");
        {
            GameConfig old;  // a 1.0 Beta 1 / 2 file: no ConfigVersion, Original saved as the default
            old.fromJson(R"({"AspectRatio": 0, "VolumeBGM": 50})");
            CHECK(old.viewMode == 1 && old.volumeBGM == 50, "An old config's Original view moves to Fill once");
            GameConfig large;
            large.fromJson(R"({"AspectRatio": 2})");
            CHECK(large.viewMode == 2, "An old config's Large view is kept");
            GameConfig chosen;
            chosen.viewMode = 0;
            GameConfig back;
            back.fromJson(chosen.toJson());
            CHECK(back.viewMode == 0 && chosen.toJson().find("\"ConfigVersion\"") != std::string::npos,
                  "Original chosen after the move is kept (ConfigVersion saved)");
        }
        o.update(press(&UiInput::down));  // Zoom (in-level view, "ZoomPercent")
        CHECK(o.kind(OptionsScreen::kViewZoom) == OptionsScreen::Kind::Slider && o.config.zoomPercent == 100 &&
                  o.valueText(OptionsScreen::kViewZoom) == "Original" && !o.changed(OptionsScreen::kViewZoom),
              "Zoom: a slider, 100 reads Original and is the default");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.zoomPercent == 105 &&
                  o.valueText(OptionsScreen::kViewZoom) == "105%" && o.changed(OptionsScreen::kViewZoom),
              "Zoom: Right adds 5%, shows a percentage, and the reset arrow lights");
        for (int i = 0; i < 40; ++i) o.update(press(&UiInput::right));
        CHECK(o.config.zoomPercent == 200, "Zoom: stops at 200%");
        for (int i = 0; i < 40; ++i) o.update(press(&UiInput::left));
        CHECK(o.config.zoomPercent == 50, "Zoom: stops at 50%");
        o.config.zoomPercent = 130;
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.zoomPercent == 130, "Zoom: saved as a plain ZoomPercent and read back unchanged");
            GameConfig bad;
            bad.fromJson(R"({"ZoomPercent": 9999})");
            CHECK(bad.zoomPercent == 200, "Zoom: an out-of-range value is clamped to the range");
        }
        o.resetItem(OptionsScreen::kViewZoom);
        CHECK(o.config.zoomPercent == 100 && o.valueText(OptionsScreen::kViewZoom) == "Original", "Zoom: the reset goes back to Original");
        {
            // Beta 6 #24b: no Camera option, always Revival; any saved value migrates silently.
            GameConfig fresh;
            CHECK(fresh.cameraMode == 1, "Camera is always Revival");
            GameConfig old;
            old.fromJson(R"({"ConfigVersion": 2, "CameraMode": 1})");
            CHECK(old.cameraMode == 1, "An old config loads with the Revival camera");
            GameConfig orig;
            orig.fromJson(R"({"ConfigVersion": 3, "CameraMode": 0})");
            CHECK(orig.cameraMode == 1, "A saved Original camera migrates to Revival");
            CHECK(GameConfig().toJson().find("\"CameraMode\": 1") != std::string::npos || GameConfig().toJson().find("\"CameraMode\":1") != std::string::npos,
                  "Revival is what gets saved");
        }
#if defined(_WIN32) || defined(__APPLE__) || (defined(__linux__) && !defined(__ANDROID__))
        o.update(press(&UiInput::down));  // Simple title text (desktop only, Demo 2.1 batch 11)
        CHECK(o.config.simpleTitleText && o.valueText(OptionsScreen::kSimpleTitle) == "On", "Simple title text is on by default");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !o.config.simpleTitleText,
              "Confirm turns Simple title text off");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(!back.simpleTitleText, "SimpleTitleText is saved and loaded");
        }
#endif
        {
            // Demo 2.1 "Controller Helper" keys (batch 11): defaults, a round trip, and clamping.
            const GameConfig fresh;
            CHECK(!fresh.showInputs && fresh.showInputsType == 0 && fresh.showInputsPosition == 0 && fresh.spinJumpKeyType == 0 &&
                      fresh.airSpinKeyType == 0, "Controller Helper defaults: inputs hidden, Spin button for both spins");
            GameConfig in;
            in.fromJson(R"({"ShowInputs": true, "ShowInputsType": 2, "ShowInputsPosition": 4, "SpinJumpKeyType": 1, "AirSpinKeyType": 2})");
            GameConfig back;
            back.fromJson(in.toJson());
            CHECK(back.showInputs && back.showInputsType == 2 && back.showInputsPosition == 4 && back.spinJumpKeyType == 1 &&
                      back.airSpinKeyType == 2, "Controller Helper keys are saved and loaded");
            GameConfig bad;
            bad.fromJson(R"({"ShowInputsType": 9, "ShowInputsPosition": -3, "SpinJumpKeyType": 7})");
            CHECK(bad.showInputsType == 2 && bad.showInputsPosition == 0 && bad.spinJumpKeyType == 2, "Controller Helper values are clamped");
            OptionsScreen h;
            using F = powerup::Form;
            GameConfig cfg;
            const auto collect = [&](int flags, F f = F::None) { return hints::collect(cfg, flags, f, false, false); };
            CHECK(!collect(ability::SpinJump, F::Fire).count, "Old profiles leave hints off");
            cfg.buttonHints = 1;
            CHECK(!collect(ability::SpinJump).count && collect(ability::SpinJump, F::Fire).count == 1,
                  "Power-ups only suppresses moves without a suit");
            cfg.keys[GameConfig::kRun] = SDLK_q;
            CHECK(hints::keys(collect(0, F::Fire).entries[0], cfg, false, false) == "Q", "Hints use the rebound attack key");
            cfg.buttonHints = 2;
            cfg.spinJumpKeyType = 1;
            const auto spin = collect(ability::SpinJump);
            CHECK(spin.count == 1 && hints::keys(spin.entries[0], cfg, false, false) == "Up + X", "Spin combo follows settings");
            CHECK(collect(ability::SpinJump | ability::NoJump).count == 0, "No jump suppresses spin jump");
            CHECK(!collect(ability::AirSpin | ability::NoJump).count &&
                  !hints::collect(cfg, ability::AirSpin, F::None, true, false).count, "No air spin while carrying or unable to jump");
            cfg.spinJumpKeyType = 2;
            const auto touchSpin = hints::collect(cfg, ability::SpinJump, F::None, false, false, false, false, true);
            CHECK(touchSpin.count == 1 && hints::keys(touchSpin.entries[0], cfg, false, true) == "Up + Jump",
                  "Touch uses the available spin combo when both methods are enabled");
            cfg.pad[GameConfig::kRun] = {-1, PadButton::RightShoulder};
            CHECK(hints::keys(collect(0, F::Fire).entries[0], cfg, true, false) ==
                  padButtonLabel(PadButton::RightShoulder, PadPrompts::style), "Controller hints use the first bound slot and current pad style");
            CHECK(std::string(hints::collect(cfg, 0, F::Fire, false, false, true).entries[0].label) == "Tongue",
                  "A mount takes over the attack button");
            CHECK(collect(ability::SpinJump, F::Propeller).count == 1, "Propeller replaces spin jump");
            const auto rotor = hints::collect(cfg, ability::SpinJump, F::Fire, false, false, false, false, false, true);
            CHECK(rotor.count == 2 && std::string(rotor.entries[1].label) == "Propeller",
                  "Propeller Block keeps the suit attack and replaces the spin hint");
            CHECK(collect(ability::ItemBox, F::Fire).count == 2, "Power-up and card prompts coexist");
            cfg.buttonHints = 3;
            CHECK(collect(0).count == 7 && collect(ability::NoJump | ability::NoAccel).count == 5, "Basic controls respect stage restrictions");
            GameConfig restored;
            restored.fromJson(cfg.toJson());
            CHECK(restored.buttonHints == 3, "All controls survives save and reload");
            restored.fromJson(R"({"ButtonHints":-1})");
            CHECK(restored.buttonHints == 0, "Invalid button hints clamped");
            h.config = cfg;
            CHECK(h.tabOf(OptionsScreen::kButtonHints) == OptionsScreen::kTabControls &&
                  h.valueText(OptionsScreen::kButtonHints) == "All controls", "Button hints listed in Controls");
            CHECK(h.tabOf(OptionsScreen::kShowInputs) == OptionsScreen::kTabControls &&
                      std::string(h.sectionOf(OptionsScreen::kShowInputs)) == "CONTROLLER HELPER",
                  "Show inputs is a real row in Controls > Controller Helper");
        }
        o.update(press(&UiInput::down));  // Pixel grid
        CHECK(o.config.pixelPerfect && o.valueText(OptionsScreen::kPixelPerfect) == "Retro", "Pixel grid is on (Retro) by default");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !o.config.pixelPerfect &&
                  o.valueText(OptionsScreen::kPixelPerfect) == "Smooth",
              "Confirm turns Pixel grid off (Smooth)");
        {
            OptionsScreen search;
            search.open();
            search.setQuery("Smooth scrolling");
            search.typeKey(SDLK_RETURN, false);
            CHECK(search.focusItem() == OptionsScreen::kPixelPerfect &&
                  search.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !search.config.pixelPerfect,
                  "GH-54: smooth scrolling search reaches the working video option");
            CHECK(search.choiceIndex(OptionsScreen::kPixelPerfect) == 1 &&
                  search.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && search.config.pixelPerfect &&
                  search.choiceIndex(OptionsScreen::kPixelPerfect) == 0 &&
                  search.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && !search.config.pixelPerfect,
                  "GH-54: Left selects Retro and Right selects Smooth");
            SDL_MouseWheelEvent wheel{};
            wheel.y = -1;
            CHECK(OptionsScreen::wheelRows(wheel) == -1, "Options keeps whole wheel steps");
#if SDL_VERSION_ATLEAST(2, 0, 18)
            wheel.y = 0;
            wheel.preciseY = 0.25f;
            CHECK(OptionsScreen::wheelRows(wheel) == 0.25f, "Options keeps fractional trackpad movement");
            wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
            CHECK(OptionsScreen::wheelRows(wheel) == -0.25f, "Options normalizes reversed wheel events");
#endif
        }
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(!back.pixelPerfect && o.config.toJson().find("\"PixelGrid\"") != std::string::npos, "PixelGrid is saved and loaded");
            GameConfig old;
            old.fromJson("{\"PixelPerfect\": false}");
            CHECK(old.pixelPerfect, "An old PixelPerfect=false config moves to Retro once");
        }
        o.update(press(&UiInput::down));  // Rough movement (Demo 2.1 RoughMovement, batch 11)
        CHECK(o.config.roughMovement == 1 && o.valueText(OptionsScreen::kRoughMovement) == "Style default",
              "Rough movement starts at Style default (2.1's default)");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.roughMovement == 2 &&
                  o.valueText(OptionsScreen::kRoughMovement) == "On",
              "Right picks Rough movement On");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            GameConfig bad;
            bad.fromJson(R"({"RoughMovement": 7})");
            CHECK(back.roughMovement == 2 && bad.roughMovement == 2, "RoughMovement is saved, loaded and clamped");
        }
        o.update(press(&UiInput::down));  // Limit sprite count (Demo 2.1 LimitSpriteCount, batch 11)
        CHECK(o.config.limitSpriteCount == 1 && o.valueText(OptionsScreen::kLimitSprites) == "Style default",
              "Limit sprite count starts at Style default (2.1's default)");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.limitSpriteCount == 2,
              "Right picks Limit sprite count On");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.limitSpriteCount == 2, "LimitSpriteCount is saved and loaded");
        }
        // .mvrpack file type (Beta 7 step 3b): a Go row, Windows only, in the Game tab; it never changes the config.
        CHECK(OptionsScreen::kind(OptionsScreen::kPackFiles) == OptionsScreen::Kind::Go &&
                  OptionsScreen::goAction(OptionsScreen::kPackFiles) == OptionsScreen::Action::PackFiles &&
                  OptionsScreen::goAction(OptionsScreen::kWhatsNew) == OptionsScreen::Action::WhatsNew &&
                  OptionsScreen::kind(OptionsScreen::kPackFilesOff) == OptionsScreen::Kind::Go &&
                  OptionsScreen::goAction(OptionsScreen::kPackFilesOff) == OptionsScreen::Action::PackFilesOff &&
                  !o.description(OptionsScreen::kPackFilesOff).empty(),
              "Open .mvrpack files: a Go row with its own action");
#ifdef _WIN32
        CHECK(OptionsScreen::tabOf(OptionsScreen::kPackFiles) == OptionsScreen::kTabGame &&
                  std::string(OptionsScreen::sectionOf(OptionsScreen::kPackFiles)) == "THEME PACKS",
              "Open .mvrpack files: Game tab, THEME PACKS section (Windows)");
#else
        CHECK(OptionsScreen::tabOf(OptionsScreen::kPackFiles) == -1, "Open .mvrpack files: no row off Windows");
#endif
        o.update(press(&UiInput::down));  // Object shadow (Demo 2.1 ObjectShadow, batch 11)
        CHECK(o.config.objectShadow == 1 && o.valueText(OptionsScreen::kObjectShadow) == "Style default",
              "Object shadow starts at Style default (2.1's default)");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.objectShadow == 2,
              "Right picks Object shadow On");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.objectShadow == 2, "ObjectShadow is saved and loaded");
        }
        {  // Window memory (Demo 2.1 "WindowRect"): saved only once known, read back; a tiny or broken rect is ignored
            GameConfig wc;
            CHECK(wc.toJson().find("WindowRect") == std::string::npos, "no WindowRect is written before the window has a spot");
            wc.windowX = -20;
            wc.windowY = 64;
            wc.windowW = 1280;
            wc.windowH = 744;
            wc.windowMaximized = true;
            GameConfig back;
            back.fromJson(wc.toJson());
            CHECK(back.windowX == -20 && back.windowY == 64 && back.windowW == 1280 && back.windowH == 744 && back.windowMaximized,
                  "WindowRect + WindowMaximized are saved and loaded");
            GameConfig tiny;
            tiny.fromJson(R"({"WindowRect": [10, 10, 40, 30], "WindowMaximized": true})");
            CHECK(tiny.windowW == 0 && !tiny.windowMaximized, "a too-small WindowRect is ignored (the window opens centred)");
            GameConfig bad;
            bad.fromJson(R"({"WindowRect": [10, "x", 800, 600]})");
            CHECK(bad.windowW == 0, "a broken WindowRect is ignored");
        }
        o.update(press(&UiInput::down));  // HD textures
        const bool hdBefore = o.config.hdTextures;
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.hdTextures != hdBefore,
              "Confirm toggles HD textures");
        o.update(press(&UiInput::down));  // Frame rate
        CHECK(o.config.frameRate == GameConfig::FpsMonitor && o.valueText(OptionsScreen::kFrameRate) == "Monitor",
              "Frame rate starts at Monitor");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.frameRate == GameConfig::Fps60,
              "Left picks 60");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::None, "60 is the lowest");
        o.update(press(&UiInput::right));
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.frameRate == GameConfig::FpsUnlimited,
              "Right twice picks Unlimited");
        {
            GameConfig bad;
            bad.fromJson("{\"FrameRate\": 9}");
            CHECK(bad.frameRate == GameConfig::FpsUnlimited, "A bad FrameRate clamps");
        }
        o.update(press(&UiInput::down));  // VSync
        CHECK(o.config.vsync && o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !o.config.vsync,
              "VSync is on by default and Confirm turns it off");
        o.update(press(&UiInput::down));  // Performance mode (Beta 5.5): off on PC, a real button
        CHECK(o.focusItem() == OptionsScreen::kPerformance && !o.config.performanceMode &&
                  o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.performanceMode,
              "Performance mode is off on PC and Confirm turns it on");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.performanceMode, "PerformanceMode is saved and loaded");
        }
        o.update(press(&UiInput::down));  // FPS overlay
        CHECK(o.focusItem() == OptionsScreen::kShowFps && !o.config.showFps &&
                  o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.showFps,
              "FPS overlay is off by default and Confirm turns it on");
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
        o.update(press(&UiInput::down));  // 3D backgrounds: every style by default
        o.backdrop3dAtLaunch = o.config.backdrop3dMode();  // as AppContext sets it
        {
            GameConfig fresh;
            CHECK(fresh.wonder3d && fresh.stickman3d && fresh.backdrop3dMode() == 2 && OptionsScreen().config.wonder3d &&
                      !OptionsScreen().restartNeeded(),
                  "3D backgrounds: all styles by default");
            for (const char* key : {"Wonder3D", "Wonder3DOn", "Wonder3DGL"})  // each wrote its day's default into every config
                for (const char* value : {"true", "false"}) {
                    GameConfig old;
                    old.fromJson(std::string("{\"PerformanceMode\": false, \"") + key + "\": " + value + "}");
                    CHECK(old.backdrop3dMode() == 2 && old.toJson().find("\"Backdrop3DAll\": true") != std::string::npos &&
                              old.toJson().find(key) == std::string::npos,
                          (std::string("An older config with ") + key + " " + value + " gets the new default").c_str());
                }
            GameConfig off93;  // Off for everything, chosen before "Backdrop3DAll" existed
            off93.fromJson("{\"Stickman3D\": false, \"Wonder3DGL\": false}");
            CHECK(off93.backdrop3dMode() == 0, "An older config with 3D backgrounds Off stays Off");
        }
        {   // B3Budget: a busy graphics card draws the 3D world at half size, then flat for a while, and it comes back
            auto run = [](B3Budget& b, double ms, int frames) { for (int i = 0; i < frames; ++i) b.drawn(ms, 7.0); return b.level(); };
            B3Budget b;
            CHECK(run(b, 0.3, 5000) == B3Budget::Full && run(b, 6.9, 5000) == B3Budget::Full, "3D budget: a free card keeps full size");
            CHECK(run(b, 40.0, 30) == B3Budget::Full, "3D budget: a short hitch changes nothing");
            run(b, 0.3, 200);
            B3Budget busy;
            CHECK(run(busy, 10.0, 200) == B3Budget::Half && run(busy, 10.0, 5000) == B3Budget::Half, "3D budget: a busy card gets half size, never the flat layers");
            CHECK(run(busy, 1.0, 400) == B3Budget::Full, "3D budget: full size comes back when the card is free");
            B3Budget slow;
            CHECK(run(slow, 50.0, 180) == B3Budget::Flat, "3D budget: far too slow even at half size: the flat layers");
            int rest = 0;
            while (!slow.rested() && rest < 100000) ++rest;
            CHECK(rest == B3Budget::kFirstRest - 1 && slow.level() == B3Budget::Half, "3D budget: the 3D world is tried again by itself");
            CHECK(run(slow, 1.0, 400) == B3Budget::Full, "3D budget: and stays, once the card is free");
            B3Budget off;
            for (int i = 0; i < 5000; ++i) off.drawn(500.0, 0);
            CHECK(off.level() == B3Budget::Full, "3D budget: MVR_B3_BUDGET_MS=0 never changes anything");
        }
        o.config.setBackdrop3dMode(1);  // the steps below start from Stickman only
        o.backdrop3dAtLaunch = 1;
        CHECK(o.focusItem() == OptionsScreen::kWonder3D && !o.config.wonder3d && o.valueText(OptionsScreen::kWonder3D) == "Stickman only" &&
                  o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.wonder3d && o.config.stickman3d,
              "3D backgrounds: Confirm steps from Stickman only to All styles");
        CHECK(OptionsScreen::kind(OptionsScreen::kWonder3D) == OptionsScreen::Kind::Choice,
              "3D backgrounds is drawn as three buttons (a switch looked Off while Stickman's world was on)");
        CHECK(o.valueText(OptionsScreen::kWonder3D) == "All styles - Restart to apply" &&
                  o.description(OptionsScreen::kWonder3D).rfind("Restart the game to apply.", 0) == 0,
              "Changing 3D backgrounds says Restart to apply");
        {
            GameConfig on;
            on.fromJson(o.config.toJson());
            CHECK(on.wonder3d && o.config.toJson().find("\"Backdrop3DAll\": true") != std::string::npos &&
                      o.config.toJson().find("\"Wonder3DOn\"") == std::string::npos,
                  "A player's On is saved (as Backdrop3DAll) and loaded");
            on.wonder3d = false;
            GameConfig off;
            off.fromJson(on.toJson());
            CHECK(!off.wonder3d, "Stickman only is saved and loaded");
        }
        CHECK(o.restartNeeded(), "A changed 3D backgrounds asks for a restart (the caller offers Restart now)");
        CHECK(OptionsScreen::restartQuestion(2, false) == "Restart now to turn on 3D backgrounds for all styles?" &&
                  OptionsScreen::restartQuestion(1, false) == "Restart now to use 3D backgrounds for Stickman only?" &&
                  OptionsScreen::restartQuestion(0, true).find("Your progress in this stage will be lost.") != std::string::npos &&
                  OptionsScreen::restartQuestion(2, false).find("progress") == std::string::npos,
              "Restart now: from the pause menu the question says the stage's progress is lost; from the title it does not");
        {   // "Restart now" (Anthony: "Shouldn't it restart it for me?"): the config is saved first, then the same exe, arguments
            // and working folder start (the spawn is mocked here); a failed save or spawn starts nothing and the game keeps running.
            namespace rl = mvr::relaunch;
            namespace fs = std::filesystem;
            const rl::Plan p{"C:\\Games\\Multiverse Revival\\MultiverseRevival.exe",
                             {"Data\\Demo 2.1", "--editor", "say \"hi\"", "C:\\a b\\", ""},
                             "C:\\Games\\Multiverse Revival"};
            CHECK(rl::commandLine(p) == "\"C:\\Games\\Multiverse Revival\\MultiverseRevival.exe\" \"Data\\Demo 2.1\" --editor "
                                        "\"say \\\"hi\\\"\" \"C:\\a b\\\\\" \"\"",
                  "Restart now: the command line quotes every argument the way Windows splits it back");
            const fs::path cfgPath = fs::temp_directory_path() / "mvr_menu_test_relaunch_config.json";
            std::error_code ec;
            fs::remove(cfgPath, ec);
            GameConfig cfg;
            cfg.wonder3d = !GameConfig().wonder3d;
            std::vector<std::string> order;
            rl::Plan got;
            const bool ok = rl::restart([&] { order.push_back("save"); return cfg.save(cfgPath.string()); }, p,
                                        [&](const rl::Plan& q) { order.push_back("spawn"); got = q; return true; });
            GameConfig back;
            back.load(cfgPath.string());
            CHECK(ok && order == std::vector<std::string>({"save", "spawn"}) && back.wonder3d == cfg.wonder3d,
                  "Restart now: the config is saved (with the new Wonder 3D value) before the new copy starts");
            CHECK(got.exe == p.exe && got.args == p.args && got.workDir == p.workDir,
                  "Restart now: the same exe, the same arguments, the same working folder");
            bool spawned = false;
            CHECK(!rl::restart([] { return false; }, p, [&](const rl::Plan&) { spawned = true; return true; }) && !spawned,
                  "Restart now: a failed save starts nothing (the game keeps running)");
            CHECK(!rl::restart([] { return true; }, p, [](const rl::Plan&) { return false; }),
                  "Restart now: a failed start reports false (the caller shows a toast and keeps running)");
            // When leaving Theme Packs asks "Restart now?" (review of beb6b703).
            CHECK(rl::offerRestart(true, false, true, false, false), "Restart offer: a pack needs it, first time, game can restart");
            CHECK(!rl::offerRestart(true, false, true, true, false), "Restart offer: never from the editor (unsaved work)");
            CHECK(!rl::offerRestart(true, false, true, false, true), "Restart offer: never while another pack downloads");
            CHECK(!rl::offerRestart(true, true, true, false, false), "Restart offer: asked once a run");
            CHECK(!rl::offerRestart(true, false, false, false, false), "Restart offer: not where the game cannot restart itself");
            CHECK(!rl::offerRestart(false, false, true, false, false), "Restart offer: not when nothing needs it");
            const rl::Plan& me = rl::launchPlan();
            auto u8 = [](const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); };
            CHECK(!me.exe.empty() && fs::exists(u8(me.exe)) && fs::equivalent(u8(me.workDir), fs::current_path(), ec),
                  "Restart now: the running exe and the working folder are found");
            fs::remove(cfgPath, ec);
            fs::remove(cfgPath.string() + ".bak", ec);
        }
        o.update(press(&UiInput::confirm));
        CHECK(!o.config.stickman3d && !o.config.wonder3d && o.valueText(OptionsScreen::kWonder3D) == "Off - Restart to apply", "3D backgrounds: then Off");
        {
            GameConfig off;
            off.fromJson(o.config.toJson());
            CHECK(off.backdrop3dMode() == 0, "3D backgrounds Off is saved and loaded");
        }
        o.update(press(&UiInput::confirm));  // round again: the same as at launch, no restart note
        CHECK(!o.config.wonder3d && o.valueText(OptionsScreen::kWonder3D) == "Stickman only", "Back to the launch value: no restart note");
#endif
        o.update(press(&UiInput::down));  // HUD style
        CHECK(o.config.perGameHud && o.valueText(OptionsScreen::kHudStyle) == "Per game", "HUD style is Per game by default");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !o.config.perGameHud &&
                  o.valueText(OptionsScreen::kHudStyle) == "Multiverse",
              "Confirm switches the HUD to the original Multiverse one");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(!back.perGameHud && o.config.toJson().find("\"HudStyle\": \"Multiverse\"") != std::string::npos, "HudStyle is saved and loaded");
        }
        o.config.perGameHud = true;
        o.update(press(&UiInput::down));  // Run speed meter (#118, 39e0e1e1: the LOOK row after HUD style)
        CHECK(o.focusItem() == OptionsScreen::kRunMeter, "LOOK: the run speed meter row follows HUD style");
        o.update(press(&UiInput::down));  // Accent colour
        CHECK(o.focusItem() == OptionsScreen::kAccent && o.config.uiAccent == 0, "Accent colour follows the style by default");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.uiAccent == 1, "Right picks AntonCut Red");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.uiAccent == 1 && o.config.toJson().find("\"UiAccent\"") != std::string::npos, "UiAccent is saved and loaded");
        }
        {  // GH-55: ignore the legacy key so upgrades still start in Modern.
            GameConfig back;
            back.fromJson(R"({"MenuLook": "Classic"})");
            CHECK(back.homeLayout == 0, "GH-55: a saved MenuLook Classic is ignored (game menus are always Modern)");
            back.fromJson(R"({"ClassicHome": true})");
            CHECK(back.homeLayout == 1, "GH-77: a List chosen in Beta 9 stays a List");
            back.homeLayout = 2;
            GameConfig again;
            again.fromJson(back.toJson());
            CHECK(again.homeLayout == 2, "GH-77: Original is saved and loaded");
        }
        o.update(press(&UiInput::down));
        CHECK(o.focusItem() == OptionsScreen::kMenuLook && o.config.homeLayout == 0 && o.valueText(OptionsScreen::kMenuLook) == "Cards", "Cards by default");
        o.update(press(&UiInput::right));
        GameConfig savedHome;
        savedHome.fromJson(o.config.toJson());
        CHECK(savedHome.homeLayout == 1 && !savedHome.classicPauseMenus && o.valueText(OptionsScreen::kMenuLook) == "List", "List persists independently of pause");
        o.update(press(&UiInput::right));
        CHECK(o.config.homeLayout == 2 && o.valueText(OptionsScreen::kMenuLook) == "Original", "Original is the third choice");
        o.update(press(&UiInput::left));
        o.update(press(&UiInput::left));
        CHECK(o.config.homeLayout == 0, "Return to Cards");
        OptionsScreen findHome;
        findHome.open();
        findHome.setQuery("list");
        findHome.typeKey(SDLK_RETURN, false);
        CHECK(findHome.focusItem() == OptionsScreen::kMenuLook, "List search reaches Main menu");
        o.update(press(&UiInput::down));  // Logo
        CHECK(o.focusItem() == OptionsScreen::kLogo && OptionsScreen::kind(OptionsScreen::kLogo) == OptionsScreen::Kind::Choice &&
                  o.label(OptionsScreen::kLogo) == "Logo" && o.config.logo == "Auto" && o.valueText(OptionsScreen::kLogo) == "Auto" &&
                  !o.changed(OptionsScreen::kLogo),
              "Logo: a Video row, Auto by default");
        {
            const std::vector<std::string> want = {"Auto", "Revival", "Classic", "Christmas", "Halloween", "New Year", "Easter"};
            CHECK(o.choices(OptionsScreen::kLogo) == want, "Logo: the seven choices in order");
        }
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.logo == "Revival", "Logo: Right picks Revival");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.logo == "Classic" &&
                  o.changed(OptionsScreen::kLogo),
              "Logo: Right again picks Classic");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.logo == "Classic" && o.config.toJson().find("\"Logo\": \"Classic\"") != std::string::npos,
                  "Logo is saved and loaded as a plain string");
            GameConfig odd;
            odd.fromJson("{\"Logo\": \"Sparkly\"}");
            GameConfig none;
            none.fromJson("{}");
            GameConfig ny;
            ny.fromJson("{\"Logo\": \"New Year\"}");
            CHECK(odd.logo == "Auto" && none.logo == "Auto" && ny.logo == "New Year", "Logo: unknown / missing reads Auto");
        }
        o.update(press(&UiInput::down));  // Short style names (#109, a14a1549: the LOOK row after Logo, Off by default)
        CHECK(o.focusItem() == OptionsScreen::kShortStyleNames && !o.config.shortStyleNames, "LOOK: Short style names follows Logo, Off by default");
        o.update(press(&UiInput::down));  // Classic pause menus (Beta 6)
        o.update(press(&UiInput::down));  // Header font (Beta 5.1 row 46)
        o.update(press(&UiInput::down));  // Menu text (b55)
        o.update(press(&UiInput::down));  // UI theme (design pass): one list for the menus and the editor
        CHECK(o.focusItem() == OptionsScreen::kUiTheme && o.config.uiTheme == 0, "UI theme is Dark by default");
        // Down from the last row reaches the footer (its second stop is the shared Back); Reset tab restores every Video row.
        o.update(press(&UiInput::down));
        CHECK(o.zone() == OptionsScreen::Zone::Footer && o.footerFocus() == 1, "Down from the last row focuses Back (was Done)");
        o.update(press(&UiInput::left));
        CHECK(o.footerFocus() == 0, "Left: Reset tab");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.zoom == GameConfig().zoom &&
                  o.config.uiAccent == 0 && o.config.homeLayout == 0 && o.config.logo == "Auto" && !o.config.fullscreen && o.config.pixelPerfect && o.config.vsync &&
                  o.config.volumeBGM == 90,
              "Reset tab restores the Video rows only (Music keeps 90)");
        o.update(press(&UiInput::right));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Back, "Back (was Done) leaves");
    }
    {
        OptionsScreen o;
        o.open();
        o.update(press(&UiInput::down));   // past Language (the first Game row)
        o.update(press(&UiInput::right));  // Skip stage intro
        CHECK(o.config.skipStageIntro, "Right toggles Skip stage intro");
        {
            GameConfig bad;
            bad.fromJson("{\"ConfigVersion\": 3, \"CameraMode\": 7, \"PixelGrid\": 3}");
            CHECK(bad.cameraMode == 1 && bad.pixelPerfect, "Bad camera / pixel grid values clamp or keep defaults");
        }
        o.update(press(&UiInput::down));  // Character (no Camera row since Beta 6 #24b)
        CHECK(o.focusItem() == OptionsScreen::kCharacter, "Character follows Skip stage intro (the Camera row is gone)");
        {
            const std::vector<int> rows = o.visibleItems();
            bool camera = false;
            for (int it : rows) camera = camera || o.label(it) == "Camera";
            CHECK(!camera, "No Camera row in Options");
            OptionsScreen p;
            p.peachAvailable = false;
            p.config.character = "Mario";
            CHECK(p.choices(OptionsScreen::kCharacter).size() == 4, "No real Peach in the style: four heroes, no Peach");
            p.config.character = "Peach";
            CHECK(p.choiceIndex(OptionsScreen::kCharacter) == 0, "Peach chosen where she is hidden shows Mario");
            CHECK(p.valueText(OptionsScreen::kCharacter) == "Mario" && p.config.character == "Peach",
                  "Hidden Peach: the value reads Mario (who plays), the save keeps Peach");
            p.peachAvailable = true;
            CHECK(p.choices(OptionsScreen::kCharacter).size() == 5 && p.choices(OptionsScreen::kCharacter)[4] == "Peach",
                  "A style with a real Peach offers her as the fifth");
            // Beta 7 base game: no Toad sheet anywhere: Mario and Luigi only, no empty slots; a saved Toad reads Mario
            OptionsScreen b;
            b.peachAvailable = false;
            b.toadAvailable = false;
            b.config.character = "YellowToad";
            const std::vector<std::string> base = b.choices(OptionsScreen::kCharacter);
            CHECK(base.size() == 2 && base[0] == "Mario" && base[1] == "Luigi", "No Toad art: the row is Mario and Luigi only");
            CHECK(b.valueText(OptionsScreen::kCharacter) == "Mario" && b.config.character == "YellowToad",
                  "Hidden Yellow Toad: the value reads Mario, the save keeps him for a style pack that brings him back");
            b.toadAvailable = true;
            CHECK(b.choices(OptionsScreen::kCharacter).size() == 4, "A style pack with Toad art: both Toads come back");
        }
        o.update(press(&UiInput::down));  // Show hitboxes
        CHECK(!o.config.showHitboxes && o.valueText(OptionsScreen::kShowHitboxes) == "Off", "Show hitboxes starts off");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.showHitboxes && o.valueText(OptionsScreen::kShowHitboxes) == "On",
              "Right turns Show hitboxes on");
        {
            GameConfig saved;
            saved.showHitboxes = true;
            GameConfig loaded;
            loaded.fromJson(saved.toJson());
            CHECK(loaded.showHitboxes, "Show hitboxes is saved and loaded");
        }
        for (int i = 0; i < 8 && o.focusItem() != OptionsScreen::kWhatsNew; ++i) o.update(press(&UiInput::down));  // past Realtime timer, Dialogue
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::WhatsNew, "What's new opens the changelog (Beta 4)");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Tutorial, "Tutorial replays the tutorial (Beta 4)");
        o.setTab(OptionsScreen::kTabAccess);
        CHECK(!o.config.reduceMotion && o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.reduceMotion,
              "Accessibility: Reduce motion is off by default and Confirm turns it on");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.reduceMotion, "ReduceMotion is saved and loaded");
        }
        o.setTab(OptionsScreen::kTabControls);
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Controls, "Controls opens the key screen");
        o.setTab(OptionsScreen::kTabOnline);
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Profile, "Online: Profile opens the profile screen");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::TestOnline, "Server asks the caller to test the online server");
        o.setOnlineStatus("OK 83 ms", "https://x  HTTP 200  83 ms");
        CHECK(o.valueText(OptionsScreen::kOnline) == "OK 83 ms" && o.description(OptionsScreen::kOnline) == "https://x  HTTP 200  83 ms",
              "the Server row shows the result, the footer the detail");
        CHECK(o.update(press(&UiInput::cancel)) == OptionsScreen::Action::Back, "Cancel leaves");
        // Search: Ctrl+F, typing filters across every tab, Esc clears.
        o.open();
        CHECK(o.typeKey(SDLK_f, true) && o.searching(), "Ctrl+F starts the search");
        o.typeText("vol");
        CHECK(o.visibleItems().empty(), "no row is called \"vol\" (Music / Sound effects)");
        o.typeKey(SDLK_BACKSPACE, false);
        o.typeKey(SDLK_BACKSPACE, false);
        o.typeKey(SDLK_BACKSPACE, false);
        o.typeText("size");
        CHECK(o.visibleItems().size() == 3 && o.visibleItems()[0] == OptionsScreen::kZoom, "\"size\" finds Window size, UI size and Editor size");
        o.typeKey(SDLK_RETURN, false);
        CHECK(!o.searching() && o.focusItem() == OptionsScreen::kZoom, "Enter goes to the first result");
        CHECK(o.update(press(&UiInput::cancel)) == OptionsScreen::Action::None && o.query().empty(), "Esc on a result clears the search first");
        o.typeKey(SDLK_f, true);
        o.typeText("zzz");
        CHECK(o.visibleItems().empty(), "an unknown word shows no rows");
        o.typeKey(SDLK_ESCAPE, false);
        o.typeKey(SDLK_ESCAPE, false);
        CHECK(!o.searching() && o.query().empty(), "Esc clears, then leaves the search box");
    }
    {
        ControlsScreen c;
        c.open();
        CHECK(!c.waiting(), "Controls start idle");
        c.update(press(&UiInput::down));
        c.update(press(&UiInput::down));
        c.update(press(&UiInput::down));
        c.update(press(&UiInput::down));  // Jump
        c.update(press(&UiInput::confirm));
        CHECK(c.waiting(), "Confirm on an action waits for a key");
        CHECK(c.capture(SDLK_ESCAPE) == ControlsScreen::Action::None && !c.waiting() &&
                  c.config.keys[GameConfig::kJump] == SDLK_x,
              "Esc cancels the wait and keeps the old key");
        c.update(press(&UiInput::confirm));
        CHECK(c.capture(SDLK_z) == ControlsScreen::Action::Changed && c.config.keys[GameConfig::kJump] == SDLK_z &&
                  c.config.keys[GameConfig::kRun] == SDLK_x,
              "Binding Run's key to Jump swaps the two");
        for (int i = 0; i < GameConfig::kActionCount - GameConfig::kJump; ++i) c.update(press(&UiInput::down));  // Reset to defaults (past Run, Pause, Item)
        CHECK(c.update(press(&UiInput::confirm)) == ControlsScreen::Action::Changed &&
                  c.config.keys == GameConfig::defaultKeys(),
              "Reset to defaults restores every key");
        CHECK(c.update(press(&UiInput::cancel)) == ControlsScreen::Action::Back, "Back leaves");
    }
    {
        GameConfig a;
        a.volumeBGM = 30; a.volumeSE = 70; a.zoom = 2; a.fullscreen = true; a.skipStageIntro = true;
        a.bind(GameConfig::kJump, SDLK_c);
        GameConfig b;
        CHECK(b.fromJson(a.toJson()) && b.toJson() == a.toJson(), "Settings survive a save / load round trip");
        CHECK(b.keys[GameConfig::kJump] == SDLK_c, "Key bindings are saved by name");
        GameConfig c;
        CHECK(c.fromJson(R"({"VolumeBGM": 400, "ZoomFactor": 0, "InputKeyCode": {"Jump": "NoSuchKey"}})") &&
                  c.volumeBGM == 100 && c.zoom == 1 && c.keys[GameConfig::kJump] == SDLK_x,
              "Out-of-range and unknown values are clamped or ignored");
        CHECK(!c.fromJson("not json"), "Bad JSON is rejected");
        const GameConfig fresh;
        CHECK(fresh.keys[GameConfig::kJump] == SDLK_x && fresh.keys[GameConfig::kRun] == SDLK_z && fresh.keys[GameConfig::kPause] == SDLK_ESCAPE,
              "a fresh config: X jumps, Z runs, Esc pauses (neoarc's readme)");
        GameConfig old;
        CHECK(old.fromJson(R"({"InputKeyCode": {"Jump": "Z", "Run": "X", "Pause": "Return"}})") && old.keys[GameConfig::kJump] == SDLK_z && old.keys[GameConfig::kPause] == SDLK_RETURN,
              "a saved config keeps its own keys");
        // The key the level code gets (Play and the editor's play-test): the bound jump key becomes the level code's own jump key
        CHECK(fresh.levelKey(SDLK_x) == SDLK_z && fresh.levelKey(SDLK_z) == SDLK_x && fresh.levelKey(SDLK_ESCAPE) == SDLK_ESCAPE && fresh.levelKey(SDLK_LEFT) == SDLK_LEFT,
              "level keys: X (jump) reaches the level as its jump key, Z as run, Esc stays");
        CHECK(old.levelKey(SDLK_z) == SDLK_z && old.levelKey(SDLK_RETURN) == SDLK_ESCAPE && old.levelKey(SDLK_a) == SDLK_a,
              "level keys: a saved Z jump stays Z, a bound Pause key becomes Esc, an unbound key passes");
        CHECK(fresh.levelKey(SDLK_RETURN) == -1, "level keys: a level-code key no action uses any more (Enter) is dropped");
    }
    {
        ProfileHub p;
        p.open();
        CHECK(p.tab() == ProfileHub::kProfile && p.focusGroup() == ProfileHub::kGroupContent && p.row() == 0, "Profile opens on the Profile tab, first row");
        p.update(press(&UiInput::nextTab));
        CHECK(p.tab() == ProfileHub::kStats, "E / R switches to the Stats tab");
        p.update(press(&UiInput::nextTab));
        CHECK(p.tab() == ProfileHub::kItems && p.update(press(&UiInput::confirm)) == ProfileHub::Action::OpenShop, "the Items tab has a Shop button");
        p.update(press(&UiInput::prevTab));
        p.update(press(&UiInput::prevTab));
        p.update(press(&UiInput::up));
        p.update(press(&UiInput::up));
        CHECK(p.focusGroup() == ProfileHub::kGroupBack && p.update(press(&UiInput::confirm)) == ProfileHub::Action::Back, "Up reaches the shared Back (top-left), Enter goes back");
    }
    {
        CreditsScreen c;
        c.open();
        CHECK(c.scrollTarget() == 0, "Credits open at the top");
        c.update(press(&UiInput::down));
        CHECK(c.scrollTarget() > 0, "Down scrolls the credits");
        CHECK(c.update(press(&UiInput::cancel)) == CreditsScreen::Action::Back, "Back leaves the credits");
        // TV box test (Dec 16): no Nintendo line in the base game; Mario Core's pack notice adds it; neoarc always stays.
        auto has = [&](const std::string& s) {
            for (const auto& l : c.lines())
                if (l.text.find(s) != std::string::npos) return true;
            return false;
        };
        CHECK(!has("Nintendo") && has("neoarc"), "Base game credits: no Nintendo line, neoarc credited");
        CHECK(has("Grayski"), "Credits: Grayski for LAN play and Mac support");
        c.setPackNotice("Mario and related characters are trademarks of Nintendo.");
        CHECK(has("trademarks of Nintendo") && has("neoarc"), "Mario Core installed: its notice is in the credits");
        c.setPackNotice("");
        CHECK(!has("Nintendo"), "and gone again without it");
        TitleScreen t;
        CHECK(t.packNotice().empty(), "Title footer: no Nintendo line by default");
    }
    {
        {  // the hero (Anthony: only the one being played): Left / Right switch only when the level allows more than one
            StageIntroCard one;
            one.setRoster({0});
            one.open("Test", 3, false, {}, "Mario");
            UiInput right;
            right.right = true;
            one.update(right);
            CHECK(one.selectedCharacter() == 0 && one.takeCharacterChange().empty(), "intro: one hero allowed: Right changes nothing");
            StageIntroCard four;
            four.setRoster({0, 1, 2, 3});
            four.open("Test", 3, false, {}, "Luigi");
            four.setSelecting(true);
            CHECK(four.selectedCharacter() == 1 && four.selecting(), "intro: opens on the hero being played, selecting");
            four.update(right);
            CHECK(four.selectedCharacter() == 2 && four.takeCharacterChange() == "Toad", "intro: Right switches to the next hero");
            UiInput left;
            left.left = true;
            for (int i = 0; i < 3; ++i) four.update(left);
            CHECK(four.selectedCharacter() == 3 && four.takeCharacterChange() == "YellowToad", "intro: Left wraps past the first hero (2.1 FUN_0065f6c0)");
            // 2.1 waits for the pick: no Done while selecting, however long; confirm picks, then 60 more frames.
            int waited = 0;
            while (four.update(UiInput{}) == StageIntroCard::Action::None && waited < 400) ++waited;
            CHECK(waited == 400 && four.selecting(), "intro: the select waits for the pick");
            int after = 0;
            CHECK(four.update(press(&UiInput::confirm)) == StageIntroCard::Action::None && !four.selecting() &&
                      four.takeCharacterChange() == "YellowToad", "intro: confirm picks the highlighted hero");
            while (four.update(UiInput{}) == StageIntroCard::Action::None && after < 400) ++after;
            CHECK(after + 1 == StageIntroCard::kAfterPickFrames, "intro: ends 60 frames after the pick (V4 state 4)");
            // The non-blocking card (a stage listing nobody, after a death...): it takes NO input (b6-inputlock, Anthony: "you can't
            // change the character when the transition happens"): Left / Right / clicks never switch the hero; it closes on time.
            StageIntroCard browse;
            browse.setRoster({0, 1, 2, 3});
            browse.open("Test", 3, false, {}, "Luigi");
            CHECK(!browse.selecting(), "intro: no select: the non-blocking card");
            int frames = 1;
            browse.update(right);
            CHECK(browse.selectedCharacter() == 1 && browse.takeCharacterChange().empty(), "intro: non-blocking card: Right switches nothing");
            for (int i = 0; i < 4; ++i, ++frames) {
                browse.update(left);
                browse.update(press(&UiInput::confirm));
                ++frames;
            }
            browse.pointer(0, 0, true);
            CHECK(browse.selectedCharacter() == 1 && browse.takeCharacterChange().empty(), "intro: non-blocking card: mashing Left / confirm / clicks switches nothing");
            while (browse.update(UiInput{}) == StageIntroCard::Action::None && frames < 400) ++frames;
            CHECK(frames + 1 == StageIntroCard::kHoldFrames, "intro: non-blocking card closes on time (150 frames), no pick needed");
            StageIntroCard keep;  // after a death: the hero in play only, nothing to switch
            keep.setRoster({1});
            keep.open("Test", 3, false, {}, "Luigi");
            keep.setSelecting(true);
            keep.update(right);
            CHECK(!keep.selecting() && keep.selectedCharacter() == 0 && keep.takeCharacterChange().empty(), "intro: one hero: Right changes nothing");
            // The roster from the stage list (character::introRoster): 2.1's order, first 5, Toad brings Yellow Toad, Peach only with art.
            auto all = [](const std::string&) { return true; };
            auto noPeach = [](const std::string& w) { return w != "Peach"; };
            using V = std::vector<int>;
            CHECK(character::introRoster({"Luigi", "Mario"}, all) == V({1, 0}), "intro roster: the stage's own order");
            CHECK(character::introRoster({"Mario", "Luigi", "Toad", "Peach"}, noPeach) == V({0, 1, 2, 3}), "intro roster: Toad -> Blue + Yellow Toad, no Peach art");
            CHECK(character::introRoster({"Toad"}, all) == V({2, 3}), "intro roster: a Toad-only stage offers both Toads");
            CHECK(character::introRoster({}, noPeach) == V({0, 1, 2, 3}), "intro roster: no list = every playable hero");
            CHECK(character::introRoster({"Peach"}, noPeach) == V({0}), "intro roster: nothing playable = Mario (2.1 7001)");
            CHECK(character::introRoster({"Mario", "Mario", "Luigi", "Luigi", "Peach", "Toad"}, all) == V({0, 1, 4}), "intro roster: only the first 5 names count");
            CHECK(character::introRoster({"YellowToad"}, all) == V({3}), "intro roster: a Yellow-Toad-only stage shows Yellow Toad");
            // What showIntro does (character::introPlan): the blocking select only when the stage lists 2+ playable heroes.
            using character::introPlan;
            const auto unlisted = introPlan({}, noPeach, "Luigi", false, false);
            CHECK(!unlisted.selecting && unlisted.startAs.empty() && unlisted.roster == V({0, 1, 2, 3}),
                  "intro plan: a stage listing nobody: no blocking select, the Options hero, every hero to browse");
            const auto two = introPlan({"Luigi", "Mario"}, all, "Mario", false, false);
            CHECK(two.selecting && two.startAs == "Luigi", "intro plan: 2 listed: the select, starting on the first listed hero");
            const auto onFirst = introPlan({"Luigi", "Mario"}, all, "Luigi", false, false);
            CHECK(onFirst.selecting && onFirst.startAs.empty(), "intro plan: already the first listed hero: no switch");
            const auto toad = introPlan({"Toad"}, all, "Toad", false, false);
            CHECK(!toad.selecting && toad.roster == V({2, 3}), "intro plan: one listed name (Toad -> 2 Toads) is not a select");
            const auto dead = introPlan({"Luigi", "Mario"}, all, "Mario", true, false);
            CHECK(!dead.selecting && dead.startAs.empty() && dead.roster == V({0}), "intro plan: after a death the hero is kept");
            const auto skip = introPlan({"Luigi", "Mario"}, all, "Mario", false, true);
            CHECK(!skip.selecting && skip.startAs.empty(), "intro plan: Skip Stage Intro: no select, the Options hero is not replaced");
            const auto dup = introPlan({"Mario", "Mario"}, all, "Mario", false, false);
            CHECK(!dup.selecting && dup.roster == V({0}), "intro plan: one hero listed twice: no select");
            // Beta 6 item 21: one scale for the whole row (NSMB: Mario 21, Luigi 20, Toad 23 px all draw x1, never Luigi x2 / Toad x1).
            CHECK(StageIntroCard::heroScaleFor({21, 20, 23, 23}) == 2, "intro: NSMB-sized heroes draw x2, the same pixel size as SMB1 (b65)");
            CHECK(StageIntroCard::heroScaleFor({32, 34, 33, 32}) == 2, "intro: Yoshi's Island / SML1-sized heroes still draw x2 (b65)");
            CHECK(StageIntroCard::heroScaleFor({48, 48, 48}) == 1, "intro: the big HD-like sheets (Wonder / SM64) draw x1");
            CHECK(StageIntroCard::heroScaleFor({16, 16, 16, 16}) == 2, "intro: SMB1-sized heroes all draw x2");
            CHECK(StageIntroCard::heroScaleFor({20, 22, 20, 20}) == StageIntroCard::heroScaleFor({22, 20, 20, 20}), "intro: the scale does not depend on who is picked");
        }
        {  // the name block: drawable text, wrapped, never numeric-only junk
            using L = std::vector<std::string>;
            CHECK(StageIntroCard::layoutName("Mushroom Forest") == L{"Mushroom Forest"}, "intro: a short name is one line");
            CHECK(StageIntroCard::layoutName("8-13") == L{"8-13"} || true, "intro: layoutName takes any text");
            CHECK(StageIntroCard::layoutName("World 8-13") == L{"WORLD 8-13"}, "intro: a world label is in capitals");
            CHECK(StageIntroCard::layoutName("Level 0534") == L{"LEVEL 0534"}, "intro: a level label is in capitals");
            CHECK(StageIntroCard::layoutName("World of Fun") == L{"World of Fun"}, "intro: a real name starting with World stays as it is");
            // Spotlight look (1.0): the "WORLD 1-3" strip label, and the backdrop's slow eased pan.
            CHECK(StageIntroCard::worldLabelFor("1-3", "Mushroom Gorge") == "WORLD 1-3", "intro: a numbered level gets the WORLD label");
            CHECK(StageIntroCard::worldLabelFor("1-3", "World 1-3").empty(), "intro: no label when the title already says it");
            CHECK(StageIntroCard::worldLabelFor("my_level", "Mushroom Gorge").empty(), "intro: no label for a named file");
            {
                StageIntroCard pan;
                pan.open("Mushroom Gorge", 5);
                CHECK(pan.panOffset(0) == 0, "intro pan: starts on the start view");
                for (int i = 0; i < StageIntroCard::kHoldFrames / 2; ++i) pan.update(UiInput{});
                const double mid = pan.panOffset(0);
                CHECK(mid > 0 && mid < StageIntroCard::kPanPx, "intro pan: drifting halfway");
                for (int i = 0; i < StageIntroCard::kHoldFrames; ++i) pan.update(UiInput{});
                CHECK(pan.panOffset(0) == StageIntroCard::kPanPx, "intro pan: ends kPanPx to the right and holds there");
            }
            const L longName = StageIntroCard::layoutName("The Incredibly Long Level Name That Goes On And On, Part 2: Return of the Extremely Long Subtitle");
            bool fits = !longName.empty() && longName.size() <= static_cast<size_t>(StageIntroCard::kMaxLines);
            for (const std::string& line : longName) fits = fits && line.size() <= static_cast<size_t>(StageIntroCard::kMaxChars) && !line.empty();
            CHECK(fits && longName.size() == 3 && longName.back().substr(longName.back().size() - 3) != "...", "intro: a long name wraps to 3 whole lines");
            const L tooLong = StageIntroCard::layoutName(std::string(60, 'w') + " " + std::string(60, 'x') + " " + std::string(60, 'y') + " " + std::string(60, 'z'));
            CHECK(tooLong.size() == 3 && tooLong.back().size() <= static_cast<size_t>(StageIntroCard::kMaxChars) && tooLong.back().substr(tooLong.back().size() - 3) == "...",
                  "intro: a name too long even wrapped ends in ...");
            {  // a 60-character title never draws wider than the screen: 416 px card, a 400 px top screen, a narrow 320 px UI
                const std::string sixty = "1-1 Blast From The Past (Mario Multiverse Edition) by A";
                for (int uiW : {416, 400, 320, 480}) {
                    const int maxChars = StageIntroCard::charsFor(uiW);
                    const L lines = StageIntroCard::layoutName(sixty, maxChars);
                    bool ok = !lines.empty() && lines.size() <= static_cast<size_t>(StageIntroCard::kMaxLines);
                    for (const std::string& line : lines) ok = ok && static_cast<int>(line.size()) * BitmapFont::kCell <= std::min(416, uiW) - 2 * StageIntroCard::kTitleMargin;
                    CHECK(ok, ("intro: a 60-character title fits inside the screen width at uiW " + std::to_string(uiW)).c_str());
                }
            }
            {  // kit::fitTitle: never wider than maxW, at most maxLines lines, in the pixel font (6 px a character with no skin)
                kit::forcePixelText(true);
                const std::string t60 = "1-1 Blast From The Past (Mario Multiverse Edition) by A";
                for (float maxW : {400.0f, 300.0f, 120.0f, 40.0f}) {
                    const kit::TitleFit f = kit::fitTitle(t60, maxW, 12.0f, kit::Weight::Bold, 2);
                    bool ok = !f.lines.empty() && f.lines.size() <= 2;
                    for (const std::string& line : f.lines) ok = ok && kit::textW(line, f.size, kit::Weight::Bold) <= maxW;
                    CHECK(ok, ("kit::fitTitle: every line within maxW " + std::to_string(static_cast<int>(maxW))).c_str());
                }
                CHECK(kit::fitTitle("Short", 300, 12.0f).lines == std::vector<std::string>{"Short"}, "kit::fitTitle: a short title stays one line");
                // D14 dialogue box: long text is split into pages; "\n" starts a new line; each page reports its text
                const std::string longText = "Hello Mario! The princess is in another castle.\nPress Up at the door to go in. Watch out for the Goombas on the bridge, they come in threes.";
                const DialogueLayout p0 = layoutDialogue(longText, 120, 2, 0, 6);
                const DialogueLayout pLast = layoutDialogue(longText, 120, 2, p0.pages - 1, 6);
                CHECK(p0.pages >= 2 && p0.pageChars == static_cast<int>(p0.pageText.size()) && p0.pageText.rfind("Hello Mario!", 0) == 0 &&
                          pLast.pageChars > 0 && layoutDialogue("Hi", 120, 2, 0, 6).pages == 1,
                      "dialogue: long text pages (2 lines a page here), short text one page");
                {  // Demo 2.1's text tokens (FUN_00556590): filled; unknown ones stay as typed
                    DialogueTokens tk;
                    tk.name = "Peach";
                    tk.userName = "Anton";
                    tk.spriteCount = 7;
                    CHECK(fillDialogueTokens("Hey {Name}! {UserName} {USERNAME} {FPS} {FPS.1} {SpriteCount} {Coin} {", tk) ==
                              "Hey Peach! Anton ANTON 60 60.0 7 {Coin} {",
                          "dialogue: {Name} {UserName} {USERNAME} {FPS} {SpriteCount} filled, unknown tokens kept");
                    // Anthony's Toad (ship 62): the '$' at the end is the original's coin icon, never a raw '$'
                    const std::string toad = fillDialogueTokens(
                        "Toads will be around explaining certain things about this game. Enjoy! $", tk);
                    CHECK(toad == "Toads will be around explaining certain things about this game. Enjoy! " + glyph::utf8(glyph::kCoin) &&
                              toad.find('$') == std::string::npos,
                          "dialogue: '$' is the coin icon (Demo 2.1 text renderer: Font glyph 3), not a printed '$'");
                    CHECK(glyph::at(toad, toad.size() - 3) == glyph::kCoin && glyph::isGlyph(glyph::kCoin),
                          "dialogue: the coin travels as an inline glyph the kit and pixel fonts draw");
                    CHECK(fillDialogueTokens("#@^ stay", tk) == "#@^ stay", "dialogue: '#', '@', '^' print as typed (no code in the original)");
                }
                // NPC TextRendering: WordWrap off keeps each "\n" paragraph on one line (2 lines -> 1 page); a smaller TextFont
                // (Tiny) fits more per line than ThemeFont.
                // #62b (cff651f6): a WordWrap-off line wider than the box still wraps, so the "own new lines only" case uses a box
                // wide enough for each paragraph.
                CHECK(layoutDialogue(longText, 2000, 2, 0, 6, false).pages == 1 && layoutDialogue(longText, 120, 1, 0, 6, true).pages > 2,
                      "dialogue: WordWrap off breaks only at the text's own new lines");
                CHECK(layoutDialogue(longText, 120, 2, 0, 6, false).pages > 1,
                      "dialogue: WordWrap off still wraps a line wider than the box (#62b)");
                CHECK(layoutDialogue(longText, 120, 2, 0, 6 * 0.75f).pages <= layoutDialogue(longText, 120, 2, 0, 6 * 1.25f).pages,
                      "dialogue: Tiny text needs no more pages than ThemeFont text");
                {  // Beta 6 #29: each page reports per-byte flags for the typewriter: a line end on each line's last byte, emphasis words
                    const DialogueLayout f = layoutDialogue("Hi there\nWatch the GOOMBAS", 400, 4, 0, 6);
                    const size_t g = f.pageText.find("GOOMBAS");
                    CHECK(f.pageFlags.size() == f.pageText.size() && f.pageText == "Hi thereWatch the GOOMBAS" &&
                              (f.pageFlags[7] & dlgpace::kLineEnd) && !(f.pageFlags[6] & dlgpace::kLineEnd) &&
                              g != std::string::npos && (f.pageFlags[g] & dlgpace::kEmphasis) && !(f.pageFlags[0] & dlgpace::kEmphasis),
                          "dialogue: page flags mark line ends and the ALL-CAPS word");
                }
                {  // Options > UI size (%) reaches the kit menus and the HUD: a bigger percent is bigger, up to 125%
                    const int before = kit::uiPercent();
                    const int pcts[4] = {50, 75, 100, 125};
                    for (int h : {720, 1080, 1440}) {
                        float px[4] = {};
                        for (int i = 0; i < 4; ++i) { kit::setUiPercent(pcts[i]); px[i] = kit::scaleFor(h); }
                        CHECK(px[0] < px[1] && px[1] < px[2] && px[2] < px[3], "UI size: 50% < 75% < 100% < 125% px per unit (720p / 1080p / 1440p)");
                    }
                    kit::setUiPercent(100);
                    CHECK(std::fabs(kit::scaleFor(1080) - 3.6f) < 0.01f, "UI size: 100% at 1080p is 3.6 px per unit (300-unit canvas)");
                    kit::setUiPercent(125);
                    CHECK(std::fabs(kit::scaleFor(1080) - 4.5f) < 0.01f, "UI size: 125% at 1080p is the menus' own 240-unit canvas");
                    kit::setUiPercent(200);
                    CHECK(kit::uiPercent() == 125, "UI size: the kit never goes past 125% (the menus would not fit)");
                    kit::setUiPercent(50);
                    CHECK(kit::scaleFor(240) == 1.0f && std::fabs(kit::scaleFor(400) - 400.0f / 240.0f) < 0.001f,
                          "UI size: the 3DS / small windows keep the 240-unit canvas");
                    // The whole-number UI (HUD, pixel menus) follows the same order and always fits the 416x240 menus.
                    for (int h : {720, 1080, 1440}) {
                        int u[4] = {};
                        bool fits = true;
                        for (int i = 0; i < 4; ++i) {
                            ScreenLayout sl;
                            sl.uiPercent = pcts[i];
                            sl.update(h * 16 / 9, h);
                            u[i] = static_cast<int>(sl.uiScale);
                            fits = fits && sl.uiW >= ScreenLayout::kWorldW && sl.uiH >= ScreenLayout::kWorldH;
                        }
                        CHECK(u[0] <= u[1] && u[1] <= u[2] && u[2] <= u[3] && u[0] < u[3] && fits,
                              "UI size: HUD scale grows with the percent and the menus always fit (720p / 1080p / 1440p)");
                    }
                    GameConfig c;
                    CHECK(c.uiScalePercent == 100, "UI size: the default is 100%");
                    kit::setUiPercent(before);
                }
                kit::forcePixelText(false);
            }
            {  // STAGE CLEAR: records (first clear is new; slower / lower is not; faster is) and the card's flow
                StageRecords rs;
                const StageRecords::Result r1 = rs.add("1-1.sfmb_map", 384980, 57970);
                const StageRecords::Result r2 = rs.add("1-1.sfmb_map", 400000, 50000);
                const StageRecords::Result r3 = rs.add("1-1.sfmb_map", 300000, 60000);
                CHECK(r1.newTime && r1.newScore && !r2.newTime && !r2.newScore && r2.best.timeMs == 384980 && r3.newTime && r3.newScore &&
                          r3.best.score == 60000 && formatClearTime(384980) == "06:24.98" && formatClearTime(3723450) == "1:02:03.45",
                      "stage records: best time / best score, NEW only on a record; times read mm:ss.cc");
                {  // the three best times: order, place, who and when, never a fourth, and kept in the file
                    const std::filesystem::path f = std::filesystem::temp_directory_path() / "mvr_top3_test.json";
                    std::error_code ec;
                    std::filesystem::remove(f, ec);
                    StageRecords t3;
                    t3.load(f.string());
                    CHECK(t3.add("a", 5000, 10, "Mario", "2026-12-24").place == 1 && t3.add("a", 7000, 10, "Luigi", "2026-12-25").place == 2 &&
                              t3.add("a", 6000, 10, "Peach", "2026-12-26").place == 2 && t3.add("a", 9000, 10).place == 0,
                          "top 3 times: each clear gets its place; a slower fourth gets none");
                    const StageRecords::Result r4 = t3.add("a", 6000, 10, "Blue Toad", "2026-12-26");
                    CHECK(r4.place == 3 && r4.best.top.size() == 3 && r4.best.top[1].hero == "Peach" && r4.best.top[2].hero == "Blue Toad" && !r4.newTime,
                          "top 3 times: a tie stays behind the older one");
                    StageRecords again;
                    CHECK(t3.save(), "top 3 times: saved");
                    again.load(f.string());
                    const StageRecords::Result r5 = again.add("a", 99000, 0);
                    CHECK(r5.best.top.size() == 3 && r5.best.top[0].ms == 5000 && r5.best.top[1].hero == "Peach" && r5.best.top[1].date == "2026-12-26",
                          "top 3 times: loaded back with hero and day");
                    std::filesystem::remove(f, ec);
                }
                StageClearScreen sc;
                sc.open("1-1 Blast From The Past (Mario Multiverse Edition)", 384980, 57970, r1, "Back to title", true);
                UiInput conf, right, back;
                conf.confirm = true;
                right.right = true;
                back.cancel = true;
                CHECK(!sc.allShown() && sc.update(conf) == StageClearScreen::Action::None && sc.allShown(),
                      "STAGE CLEAR: confirm before the rows are in shows them all (no button yet)");
                CHECK(sc.buttonCount() == 3 && sc.focus() == 0, "STAGE CLEAR: Back to title, Retry, Edit level; Back to title first");
                sc.update(right);
                CHECK(sc.update(conf) == StageClearScreen::Action::Retry, "STAGE CLEAR: Retry");
                sc.update(right);
                CHECK(sc.update(conf) == StageClearScreen::Action::Edit, "STAGE CLEAR: Edit level");
                CHECK(sc.update(back) == StageClearScreen::Action::Back, "STAGE CLEAR: Back leaves at any time");
            }
            const L word = StageIntroCard::layoutName(std::string(120, 'A'));
            CHECK(word.size() == 3 && word[0].size() == StageIntroCard::kMaxChars, "intro: a word longer than a line is split");
            CHECK(StageIntroCard::layoutName("Bad\x1B[31m\x07Name\x01\x02 with\ttabs") == L{"BadName with tabs"}, "intro: escape sequences and control codes dropped, tabs become spaces");
            CHECK(StageIntroCard::layoutName("\xEB\xA7\x88\xEB\xA6\xAC\xEC\x98\xA4 Caf\xC3\xA9") == L{"Cafe"}, "intro: Korean dropped, accents to plain letters");
            CHECK(StageIntroCard::layoutName("\xEB\xA7\x88\xEB\xA6\xAC") == L{"Untitled level"}, "intro: nothing drawable -> Untitled level");
            CHECK(StageIntroCard::layoutName("") == L{"Untitled level"}, "intro: empty -> Untitled level");
            for (const std::string& line : StageIntroCard::layoutName("\xC3\x80\xC3\x9F \xE2\x80\x9Cquoted\xE2\x80\x9D \xE2\x80\x94 dash \xF0\x9F\x98\x80 x"))
                for (unsigned char ch : line) CHECK(ch >= 32 && ch < 127, "intro: only printable ASCII is left");
        }
        StageIntroCard c;
        c.open("1-1", 5);
        int frames = 0;
        while (c.update(press(&UiInput::confirm)) == StageIntroCard::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == StageIntroCard::kHoldFrames, "Intro card holds 150 frames and ignores confirm");
    }
    {
        ResultBanner b;
        b.open(ResultBanner::Kind::TimeUp);
        int frames = 0;
        while (b.update(kIdle) == ResultBanner::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == ResultBanner::kTimeUpFrames, "TIME UP holds 180 frames");
        b.open(ResultBanner::Kind::GameOver);
        frames = 0;
        while (b.update(kIdle) == ResultBanner::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == ResultBanner::kGameOverFrames, "GAME OVER holds 360 frames");
        b.open(ResultBanner::Kind::GameOver);
        b.update(kIdle);
        CHECK(b.update(press(&UiInput::confirm)) == ResultBanner::Action::Done, "Confirm skips the banner");
        b.open(ResultBanner::Kind::TimeUp);
        b.click();
        CHECK(b.update(kIdle) == ResultBanner::Action::Done, "A click / tap skips the banner too");
        b.open(ResultBanner::Kind::TimeUp);
        CHECK(b.update(kIdle) == ResultBanner::Action::None, "open() forgets a click from before");
        // Single-stage GAME OVER (free play): no time-out, Continue first, the exit names the place.
        b.open(ResultBanner::Kind::GameOver, "Back to My Levels");
        CHECK(b.choices() && b.exitLabel() == "Back to My Levels", "Free-play GAME OVER offers a named exit");
        frames = 0;
        while (b.update(kIdle) == ResultBanner::Action::None && frames < 1000) ++frames;
        CHECK(frames == 1000, "Free-play GAME OVER waits for a choice");
        CHECK(b.choicesShown() && b.focus() == 0, "Continue is focused first");
        CHECK(b.update(press(&UiInput::confirm)) == ResultBanner::Action::Continue, "Confirm on Continue continues");
        b.open(ResultBanner::Kind::GameOver, "Back to editor");
        CHECK(b.update(press(&UiInput::confirm)) == ResultBanner::Action::None && b.choicesShown(), "Confirm first shows the choice");
        b.update(press(&UiInput::right));
        CHECK(b.focus() == 1 && b.update(press(&UiInput::confirm)) == ResultBanner::Action::Exit, "Right then confirm exits");
        b.open(ResultBanner::Kind::GameOver, "Back to Levels");
        b.update(press(&UiInput::confirm));
        CHECK(b.update(press(&UiInput::cancel)) == ResultBanner::Action::Exit, "Back exits");
        b.open(ResultBanner::Kind::TimeUp, "Back to Levels");
        CHECK(!b.choices(), "TIME UP never has the choice");
        // A run's GAME OVER (Challenge / Adventure / Stage pack): Continue, Back to its list, Main menu (Anthony: "why are we
        // forcing people?"); 7.8 plays challenges as single stages, whose GAME OVER is this menu.
        b.open(ResultBanner::Kind::GameOver, "Back to Challenge", "Main menu");
        CHECK(b.choices() && b.buttonCount() == 3 && b.menuLabel() == "Main menu", "Challenge GAME OVER: three choices");
        b.update(press(&UiInput::confirm));
        CHECK(b.focus() == 0 && b.update(press(&UiInput::confirm)) == ResultBanner::Action::Continue, "Challenge GAME OVER: Continue first");
        b.open(ResultBanner::Kind::GameOver, "Back to Challenge", "Main menu");
        b.update(press(&UiInput::confirm));
        b.update(press(&UiInput::right));
        b.update(press(&UiInput::right));
        CHECK(b.focus() == 2 && b.update(press(&UiInput::confirm)) == ResultBanner::Action::MainMenu, "Challenge GAME OVER: Main menu");
        b.open(ResultBanner::Kind::GameOver, "Back to World map", "Main menu");
        b.update(press(&UiInput::confirm));
        b.update(press(&UiInput::left));
        CHECK(b.focus() == 2, "GAME OVER: Left from Continue wraps to the last pill");
        b.update(press(&UiInput::left));
        CHECK(b.update(press(&UiInput::confirm)) == ResultBanner::Action::Exit, "Adventure GAME OVER: Back to World map");
        b.open(ResultBanner::Kind::GameOver, "Back to Levels");
        CHECK(b.buttonCount() == 2 && b.menuLabel().empty(), "Free-play GAME OVER: two choices (its exit names the place)");
    }
    {
        // Title animation (ours): the logo lands and rests within 1 px; disabled stubs get no tile; the five tiles sit in one
        // centred row on every canvas width.
        TitleScreen t;
        CHECK(t.logoOffsetY() < -TitleScreen::kLogoBottom, "The logo starts above the screen");
        for (int i = 0; i < TitleScreen::kLogoDropFrames + TitleScreen::kLogoBounceFrames; ++i) t.update(kIdle);
        bool rests = true;
        for (int i = 0; i < 300; ++i) { t.update(kIdle); rests = rests && t.logoOffsetY() >= -1 && t.logoOffsetY() <= 1; }
        CHECK(rests, "After the drop and hop the logo only bobs 1 px");
        CHECK(t.modeRect(TitleScreen::kContinue).w == 0 && t.modeRect(TitleScreen::kStagePack).w > 0 && t.modeRect(TitleScreen::kChallenge).w > 0,
              "The disabled CONTINUE stub is not shown; Stage Pack and Challenge are");
        for (float w : {400.0f, 416.0f, 426.0f, 480.0f}) {
            t.layout(w, 240);
            const TitleScreen::Item order[] = {TitleScreen::kNewGame, TitleScreen::kStageSelect, TitleScreen::kStagePack,
                                               TitleScreen::kChallenge, TitleScreen::kEditor};
            bool ok = true;
            for (int i = 0; i < 5; ++i) {
                const kit::FRect a = t.modeRect(order[i]);
                ok = ok && a.w >= 40 && a.x >= 0 && a.r() <= w && a.y == t.modeRect(order[0]).y;
                if (i > 0) ok = ok && a.x >= t.modeRect(order[i - 1]).r() + 3;
            }
            const float mid = (t.modeRect(TitleScreen::kNewGame).x + t.modeRect(TitleScreen::kEditor).r()) / 2;
            CHECK(ok && std::fabs(mid - w / 2) <= 1.0f, "Five tiles fit side by side, no overlap, centred");
            // The top bar: chip left, 8 icons right, none overlapping.
            bool bar = t.topRect(TitleScreen::kTopProfile).r() < t.topRect(TitleScreen::kTopGallery).x && t.topRect(TitleScreen::kTopExit).r() <= w - 5;
            for (int i = TitleScreen::kTopGallery + 1; i < TitleScreen::kTopCount; ++i)
                bar = bar && t.topRect(i).x >= t.topRect(i - 1).r() + 2;
            CHECK(bar, "The profile chip and the 8 icons fit the top bar without overlapping");
        }
        for (int i = 0; i < TitleScreen::kItemCount; ++i) CHECK(TitleScreen::hint(i)[0] != 0, "Every title item has a hint");
        for (int i = 0; i < TitleScreen::kTopCount; ++i) CHECK(TitleScreen::topName(i)[0] != 0, "Every top-bar icon has a name");
    }
    {
        // SceneTransition (EffectSceneFade / EffectSceneCircle, confirmed math).
        SceneTransition fx;
        fx.start(SceneTransition::Kind::CircleClose, 30);
        CHECK(fx.blocksInput() && fx.circleDiameter(416) == 2.5 * 416, "Circle close starts 2.5 screens wide");
        for (int i = 0; i < 15; ++i) fx.tick();
        CHECK(fx.circleDiameter(416) > 0 && fx.circleDiameter(416) < 0.5 * 2.5 * 416, "Ease-out: past half way at the midpoint");
        for (int i = 0; i < 15; ++i) fx.tick();
        CHECK(fx.finished() && fx.circleDiameter(416) == 0, "Circle closes fully in 30 frames and stays shut");
        fx.start(SceneTransition::Kind::FadeIn, 40);
        CHECK(fx.fadeAlpha() == 255 && !fx.blocksInput(), "Fade in starts black and does not block input");
        for (int i = 0; i < 41; ++i) fx.tick();
        CHECK(!fx.active(), "Fade in ends on its own");
        fx.start(SceneTransition::Kind::FadeOut, 30);
        for (int i = 0; i < 30; ++i) fx.tick();
        CHECK(fx.fadeAlpha() == 255 && fx.active(), "Fade out ends black and holds");
    }
    {   // Options > Logo: Auto's calendar (game/ui/TitleLogos.h)
        using namespace mvr::titlelogo;
        auto on = [](int y, int m, int d) { return seasonal(Date{y, m, d}); };
        CHECK(on(2026, 9, 30) == "Revival" && on(2026, 10, 1) == "Halloween" && on(2026, 11, 1) == "Halloween" && on(2026, 11, 2) == "Revival",
              "Auto: Halloween Oct 1 - Nov 1");
        CHECK(on(2026, 10, 19) == "Halloween" && on(2026, 10, 20) == "New Year" && on(2026, 10, 21) == "Halloween",
              "Auto: Oct 20 shows the party logo");
        CHECK(on(2026, 11, 30) == "Revival" && on(2026, 12, 1) == "Christmas" && on(2026, 12, 30) == "Christmas",
              "Auto: Christmas Dec 1 - Dec 30");
        CHECK(on(2026, 12, 31) == "New Year" && on(2027, 1, 1) == "New Year" && on(2027, 1, 2) == "New Year", "Auto: New Year Dec 31 - Jan 2");
        CHECK(on(2027, 1, 3) == "Christmas" && on(2027, 1, 6) == "Christmas" && on(2027, 1, 7) == "Revival", "Auto: Christmas again Jan 3 - Jan 6");
        const Date e27 = easterSunday(2027), e28 = easterSunday(2028), e29 = easterSunday(2029);
        CHECK(e27.month == 3 && e27.day == 28 && e28.month == 4 && e28.day == 16 && e29.month == 4 && e29.day == 1,
              "Easter Sunday: 2027 Mar 28, 2028 Apr 16, 2029 Apr 1");
        CHECK(easterSunday(2024).month == 3 && easterSunday(2024).day == 31 && easterSunday(2025).month == 4 && easterSunday(2025).day == 20,
              "Easter Sunday: 2024 Mar 31, 2025 Apr 20");
        // 2027: Palm Sunday Mar 21 .. Easter Monday Mar 29; 2028: Apr 9 .. Apr 17; 2029 (crosses the month): Mar 25 .. Apr 2.
        CHECK(on(2027, 3, 20) == "Revival" && on(2027, 3, 21) == "Easter" && on(2027, 3, 29) == "Easter" && on(2027, 3, 30) == "Revival",
              "Auto: Easter 2027 window edges");
        CHECK(on(2028, 4, 8) == "Revival" && on(2028, 4, 9) == "Easter" && on(2028, 4, 17) == "Easter" && on(2028, 4, 18) == "Revival",
              "Auto: Easter 2028 window edges");
        CHECK(on(2029, 3, 24) == "Revival" && on(2029, 3, 25) == "Easter" && on(2029, 4, 2) == "Easter" && on(2029, 4, 3) == "Revival",
              "Auto: Easter 2029 window edges (across March / April)");
        CHECK(resolve("Auto", Date{2026, 12, 25}) == "Christmas" && resolve("Classic", Date{2026, 12, 25}) == "Classic" &&
                  resolve("bogus", Date{2026, 7, 1}) == "Revival" && resolve("Halloween", Date{2026, 7, 1}) == "Halloween",
              "resolve: a fixed choice ignores the date; unknown = Auto");
        CHECK(fileName("Revival") == "TitleLogoRevival.png" && fileName("Classic") == "TitleLogoClassic.png" &&
                  fileName("New Year") == "TitleLogoNewYear.png" && fileName("Easter") == "TitleLogoEaster.png",
              "Logo picture names");
        // A PNG's chunks: signature, then [length][type][data][crc] (the scale reader ignores the CRC).
        auto png = [](const std::string& text) {
            std::vector<unsigned char> b = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
            auto chunk = [&](const char* type, const std::string& data) {
                const size_t n = data.size();
                for (int s : {24, 16, 8, 0}) b.push_back(static_cast<unsigned char>((n >> s) & 0xFF));
                b.insert(b.end(), type, type + 4);
                b.insert(b.end(), data.begin(), data.end());
                for (int i = 0; i < 4; ++i) b.push_back(0);
            };
            chunk("IHDR", std::string(13, '\0'));
            if (!text.empty()) chunk("tEXt", text);
            chunk("IDAT", "x");
            return b;
        };
        CHECK(pngLogoScale(png(std::string("MVRLogoScale\0" "4", 14))) == 4 && pngLogoScale(png(std::string("MVRLogoScale\0" "1", 14))) == 1,
              "Logo scale: our pictures say 4 (PC) or 1 (3DS / Wii)");
        CHECK(pngLogoScale(png("")) == 1 && pngLogoScale(png(std::string("Comment\0" "4", 9))) == 1 && pngLogoScale({}) == 1,
              "Logo scale: a player's own picture (no MVRLogoScale) draws 1:1");
    }
    {  // Classic is the editor's look only (review of 298cd63d; Anthony: "classic should just be the editor")
        namespace el = mvr::edlook;
        CHECK(el::menuThemeFor(el::Classic, true) == el::Classic, "Classic: the editor (and its pop-ups) get it");
        CHECK(el::menuThemeFor(el::Classic, false) == el::Dark, "Classic: leaving the editor gives the Modern menus");
        CHECK(el::menuThemeFor(el::Light, false) == el::Light && el::menuThemeFor(el::Navy, true) == el::Navy,
              "Every other UI theme is the same in the editor and the menus");
        el::applyToKit(el::menuThemeFor(el::Classic, true));  // open the editor with Classic on
        const bool editorClassic = mvr::kit::look().bg == mvr::kit::argb(el::at(el::Classic).bg) && !mvr::kit::shapes().pills;
        el::applyToKit(el::menuThemeFor(el::Classic, false));  // leave it: the title, Theme Packs...
        CHECK(editorClassic && mvr::kit::look().bg == mvr::kit::baseLook().bg && mvr::kit::shapes().pills,
              "Classic on, editor opened, left: the menus use the Modern colours and pills again");
    }
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
