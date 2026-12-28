#pragma once
// The app's screens (D1b, docs/screens_refactor.md): one class per ScreenId, each in game/screens/<Name>.cpp.
// Hooks (AppScreen.h): earlyEvent / event / key / pad / touch (input), update / music / menu (tick), drawWorld / drawUi.
#include "game/screens/AppScreen.h"

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "game/levels/OnlineStageService.h"
#include "game/states/PlayModeScreens.h"

namespace mvr::screens {

// The jukebox (title > Music icon).
class Music : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;  // LT / RT seek
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Chat / Friends (title icon row): the "online coming soon" screens.
class Social : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The Shop (title Shop icon): coins buy extras (the name change coupon; Beta 7: costumes are free Packs downloads).
class Shop : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Screenshots (title Screenshots icon, was the Gallery): the pictures F12 took.
class Gallery : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Help (the title's ? icon): pages for controls, how to play, the editor and tips. Options is a separate screen.
class Help : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Mail (title icon row): the local inbox.
class Mail : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// STAGE CLEAR result card after a free-play clear (game/states/StageClearScreen.h): Back / Retry / Edit level.
class StageClear : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// MY LEVELS (title > Create): the player's levels as cards; Edit / Play / Duplicate / Rename / Delete.
class MyLevels : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;  // also I = Import
    bool pad(const PadEvent& p) override;  // Y = Import
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;

private:
    void importOld();  // Import from an older version (pick the old Mario.exe, copy its levels)
};

// Credits (title > Credits).
class Credits : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// "Update available" (the title notice: U key or a click / tap on it).
class Update : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Stage select (the old level list; LEVELS replaced it on the title).
class StageSelect : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Options > Server: pick or type the level server, test the connection.
class Server : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Options > Controls: key and pad bindings.
class Controls : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;
    bool touch(const TouchEdge& t) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Options (from the title or the pause menu): the kit window over the live game (D1).
class Options : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool earlyEvent(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;  // Y: search
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Options > Profile (R6, ours): name, flag, avatar, icon colour.
class Profile : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool pad(const PadEvent& p) override;  // LT / RT page the Stats tab's list
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    // no menu(): the ProfileHub plays its own cues (anim::cue), it is not a MenuScreenBase
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The avatar painter (R6, ours), opened from the icon picker: Save keeps the picture, Esc / Cancel goes back.
class Avatar : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;
    bool touch(const TouchEdge& t) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The avatar icon picker (Options > Profile > Avatar, and once on the first launch): presets, saved slots, Paint.
class PickIcon : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The name screen (Options > Profile > Name, and once on the first launch): on-screen keyboard and typing.
class Name : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;  // Start OK, X delete, Y space
private:
    bool nameOskShown_ = false;  // the shared keyboard was shown for this visit
public:
    void update(const UiInput& in) override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// What's new / welcome (game/ui/Changelog.h): at start after an update or on the first launch, or from Options.
class Changelog : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// A yes / no question over the current screen (delete a save, the tutorial offer, the castle save prompt).
class Ask : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Stage Pack: the pack list (title > Stage Pack); a pack is played as a run.
class StagePack : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;

private:
    // Beta 7: "Find a stage pack". The levels server is asked on a worker thread (never the frame loop); the worker writes
    // here under the lock and update() picks it up. Shared, so a worker that outlives the screen writes into its own copy.
    struct Online {
        std::mutex mu;
        bool listReady = false, installDone = false, installOk = false;
        std::vector<OnlineStageService::OnlinePack> list;
        std::string error, installDir;
        int done = 0, total = 0;
        int installing = 0;  // the pack id being installed, 0 = none
        bool uploading = false, uploadDone = false, uploadOk = false;  // Edit pack > Upload
        std::string uploadMsg;
        int uploadId = 0;
    };
    std::shared_ptr<Online> online_ = std::make_shared<Online>();
    void startList();
    void startInstall(int id);
    void showList();
    // Edit pack (Beta 7, game/levels/PackMaker.h): the player's own pack being edited.
    std::string editDir_;
    void openEdit(const std::string& dir, int focus);
    void makerCommand();
    void startUpload();
};

// Theme Packs (Beta 7): install styles, costumes, music and stages from themes.antonretro.com (title top bar > Packs).
class ThemePacks : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
    void startList();  // fetches the signed list on a worker thread (the screen shows "Loading..." meanwhile)

private:
    struct List {
        std::mutex mu;
        bool ready = false;
        std::vector<ThemePackRow> rows;
        bool copying = false;
        std::string copied, copyError;
        std::vector<ThemePacksScreen::Tab> tabs;
        std::string error;
        std::vector<std::pair<std::string, std::string>> icons;  // pack id, picture file: fetched after the list shows
    };
    std::shared_ptr<List> list_ = std::make_shared<List>();
};

// Challenge mode: difficulty and lives, then random planets (title > Challenge).
class Challenge : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// A challenge run's next planet (stage): Go, Skip or Quit.
class Planet : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// A run's summary card (stage pack / adventure / tutorial clear, challenge over).
class Summary : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Classic Adventure (1.0 Beta 4, ours): the three save slots.
class Adventure : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Classic Adventure: a slot's world select.
class Worlds : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;  // also E = Edit (Open in Editor)
    bool pad(const PadEvent& p) override;  // X = Edit
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Classic Adventure: the world map (SMW rules, SMB Deluxe look).
class Map : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// LEVELS hub (title > Levels): My levels, game levels by pack, online levels.
class Levels : public AppScreen {
    void textField(int i);  // the text window's field i on the shared on-screen keyboard
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;
    bool touch(const TouchEdge& t) override;
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The title screen (D2): PRESS ANY KEY TO START, then the kit home screen over the attract stage.
class FriendPlay;
class Title : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;  // Y update notice, X stats, Back workshop (keys U, F8, F6)
    std::shared_ptr<FriendPlay> friends;
    static bool lanAvailable();
    void challengeRace(std::vector<std::string> pool, std::vector<std::string> personal);
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The stage intro card (world name and lives) before a stage; the world pass is black.
class Intro : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;  // a click / tap on the hero's arrows
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawWorld(double alpha) override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// TIME UP / GAME OVER banners; the world pass is black.
class Result : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;  // a click / tap skips, like confirm
    void update(const UiInput& in) override;
    void music() override;
    const MenuScreenBase* menu() override;
    void drawWorld(double alpha) override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// Pause > Restart Stage: "ARE YOU SURE TO RESTART ?!?".
class Confirm : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// The pause menu (Continue, Restart Stage, Give up 1 life, Options, Go to Title); the stage music is held.
class Pause : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    void update(const UiInput& in) override;
    const MenuScreenBase* menu() override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

// A stage being played (the level viewer), with the tutorial tips; pause, death, time up, game over and the goal.
class Play : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;  // a click / tap presses a waiting dialogue box
    void key(SDL_Event& e, int action) override;
    bool pad(const PadEvent& p) override;
    bool touch(const TouchEdge& t) override;
    void update(const UiInput& in) override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
private:
    int hintStart_ = 0, hintForm_ = -1, hintMode_ = -1, hintFlags_ = -1;
};

// The level editor (game/editor/Editor.h): first-time tips, the pad cursor, play-test In game, exit to the title / LEVELS.
class Editor : public AppScreen {
public:
    using AppScreen::AppScreen;
    bool event(SDL_Event& e) override;
    bool pad(const PadEvent& p) override;
    bool touch(const TouchEdge& t) override;
    void update(const UiInput& in) override;
    void music() override;
    void drawWorld(double alpha) override;
    void drawUi(SDL_Renderer* r, int uw, int uh) override;
};

}  // namespace mvr::screens
