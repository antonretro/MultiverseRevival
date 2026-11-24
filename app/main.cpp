// Multiverse Revival — entry point.
// Current milestone: level viewer. Loads every level from a user-supplied copy of the game and draws it.
//
// Usage: MultiverseRevival <game data folder> [more data folders…] [--snapshot <folder>] [--pan <px>]
//   Each folder is an original game's root (the one containing Resources/). Several can be combined, e.g. Demo 2.1
//   first (newest engine data) and the 2019 package second (its 34 game styles and ~290 levels). MVR_DATA may hold
//   the same list separated by ';'. Original assets are never bundled with this project.
// Starts on the title screen ("PRESS ANY KEY TO START", then NEW GAME / LEVELS / Editor / OPTIONS /
// See credits / Close game). A level starts with the stage intro card; deaths, TIME UP and GAME OVER follow the
// original states. The editor edits and play-tests the same level (game/editor/Editor.h has its controls).
// Keys in menus: arrows, Enter/Z/Space confirm, Esc/X back. In a level (rebindable in Options > Controls, saved to
// config.json next to the exe): arrows move, Z/Space jump, X/Shift run, R respawn, Tab = play / free camera,
// PageUp/PageDown = previous/next level, Esc/Enter = pause menu.
// Game pads (engine/platform/GamePad.h; hot-plug, any pad SDL maps, plus gamecontrollerdb.txt next to the exe): like
// the original, pad input becomes the game's keys. Menus: d-pad / left stick move, A or Start confirm, B or Back go
// back (Start resumes from pause). Play (rebindable in Controls > GAMEPAD): d-pad / stick move, A jump, X or B run,
// Start or Back pause. Editor: left stick moves a cursor, A draws (left click), B erases (right click), LB/RB switch
// ribbon tabs, d-pad / right stick scroll, Y play-tests, Start opens the editor menu.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>
#include "engine/audio/Audio.h"
#include "engine/core/GameLoop.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/TouchControls.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/levels/LevelThumbnails.h"
#include "game/levels/PlayModes.h"
#include "game/levels/StageService.h"
#include "game/states/LevelViewer.h"
#include "game/states/RoadmapHub.h"
#include "engine/platform/Vfs.h"
#include "game/states/LevelsHub.h"
#include "game/editor/PixelArtEditor.h"
#include "game/profile/Profile.h"
#include "game/states/GameConfig.h"
#include "game/levels/OnlineStageService.h"
#include "game/levels/ClearReplay.h"
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/OnlineProbe.h"
#include "game/levels/OnlineUploader.h"
#include <random>
#include "game/states/MenuScreens.h"
#include "game/states/PlayModeScreens.h"
#include "game/ui/Hud.h"
#include "game/ui/SceneTransition.h"
#include "app/Version.h"
#ifdef MVR_HAVE_BUILD_H
#include "mvr_build.h"  // MVR_BUILD, written by CMake from git
#endif

int main(int argc, char** argv) {
#ifdef __WIIU__
    mkdir("fs:/vol/external01/wiiu", 0777);
    mkdir("fs:/vol/external01/wiiu/apps", 0777);
    mkdir("fs:/vol/external01/wiiu/apps/multiverse", 0777);
    freopen("fs:/vol/external01/wiiu/apps/multiverse/log.txt", "w", stderr);
    setvbuf(stderr, nullptr, _IOLBF, 0);
#endif
#ifdef __ANDROID__
    // TV box: Back comes to us as a key (Esc below) instead of closing the app; landscape only.
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");  // pads through Android input: no USB permission pop-up
#endif
    // Touch screens: taps reach the menus as mouse clicks (touch -> mouse), and the mouse never makes fake fingers.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    // The single-file build: game data appended to this exe is read in place of loose folders (engine/platform/Vfs.h).
    mvr::vfs::mountSelf();
    std::vector<std::string> dataDirs;
    std::string snapshotDir;
    bool startInEditor = false;  // --editor: skip the title (testing)
    int startInLevels = -1;      // --levels <0..2>: open LEVELS on that tab (testing / screenshots)
    double snapshotPan = mvr::Window::kVirtualWidth;  // --pan: where the second snapshot view is (pixels right of the start)
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--snapshot" && i + 1 < argc) snapshotDir = argv[++i];
        else if (a == "--pan" && i + 1 < argc) snapshotPan = std::atof(argv[++i]);
        else if (a == "--editor") startInEditor = true;
        else if (a == "--levels" && i + 1 < argc) startInLevels = std::atoi(argv[++i]);
        else dataDirs.push_back(a);
    }
    if (dataDirs.empty())
        if (const char* env = std::getenv("MVR_DATA")) {
            std::string list = env;
            for (size_t start = 0, end; start <= list.size(); start = end + 1) {
                end = list.find(';', start);
                if (end == std::string::npos) end = list.size();
                if (end > start) dataDirs.push_back(list.substr(start, end - start));
            }
        }
    // Double-click play: without arguments, read data_folders.txt next to the exe (one game folder per line,
    // '#' starts a comment). The first folder is the primary one, like on the command line.
    if (dataDirs.empty())
        if (const std::string base = mvr::vfs::baseDir(); !base.empty()) {
            if (std::string text; mvr::vfs::readText(base + "data_folders.txt", text)) {
                for (size_t start = 0, end; start < text.size(); start = end + 1) {
                    end = text.find('\n', start);
                    if (end == std::string::npos) end = text.size();
                    std::string line = text.substr(start, end - start);
                    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                    if (line.empty() || line.front() == '#') continue;
                    std::filesystem::path dir(line);
                    if (dir.is_relative()) dir = std::filesystem::path(base) / dir;
                    dataDirs.push_back(dir.string());
                }
            }
        }
    if (snapshotDir.empty())
        if (const char* env = std::getenv("MVR_SNAPSHOT")) snapshotDir = env;

    mvr::Window window;
    if (!window.open("Multiverse Revival", 3, /*vsync=*/true)) return 1;
    IMG_Init(IMG_INIT_PNG);

    if (dataDirs.empty()) {
#ifndef __WIIU__
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Multiverse Revival",
                                 "Point me at your copy of the game:\n\nMultiverseRevival.exe \"C:\\path\\to\\game folder\"\n\n"
                                 "(the folder that contains Resources). Or list the folders in data_folders.txt next to the exe, or set MVR_DATA.", nullptr);
#else
        SDL_Log("No dataDirs found! Check data_folders.txt in sd:/wiiu/apps/multiverse/");
#endif
        window.close();
        return 0;
    }

    // Boot loading screen. Original (Game.c, 2019 @ "Loading..." / v7.8 the same): a black screen with "Loading..."
    // at (W/2 - 40, 116) in white [C], then "Loading... %d" redrawn every 500 ms while the load thread runs [C]; its %d
    // counts those half-second ticks [C]. Ours: the load runs in steps on this thread and %d is the % done [I]; the
    // screen only appears when booting takes over 100 ms and then stays at least 0.3 s, so a fast start shows nothing.
    const Uint32 bootStart = SDL_GetTicks();
    Uint32 bootShownAt = 0;
    std::unique_ptr<mvr::TextureCache> bootTex;
    std::unique_ptr<mvr::UiSkin> bootSkin;
    auto bootFrame = [&](int pct) {
        if (!bootShownAt && SDL_GetTicks() - bootStart < 100) return;
        SDL_PumpEvents();  // keeps the window responsive (not "not responding") while loading
        if (!bootSkin) {
            try {
                const std::string sd = (std::filesystem::path(dataDirs.front()) / "Resources" / "Sprite").string();
                bootTex = std::make_unique<mvr::TextureCache>(window.renderer());
                bootTex->setSearchPaths({sd});
                bootSkin = std::make_unique<mvr::UiSkin>(mvr::UiSkin::load(*bootTex, sd));
            } catch (const std::exception&) {
                return;  // no font: stay black
            }
        }
        if (!bootShownAt) bootShownAt = SDL_GetTicks();
        SDL_Renderer* r = window.renderer();
        window.beginWorld();
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        window.endWorld();
        window.beginUi();
        window.beginMenuArea();
        const std::string text = pct <= 0 ? std::string("Loading...") : "Loading... " + std::to_string(std::min(pct, 100));
        bootSkin->text(r, text, mvr::Hud::kScreenW / 2 - 40, 116);
        window.endMenuArea();
        window.endUi();
        window.present();
    };
    auto bootDone = [&] {
        if (bootShownAt)
            while (SDL_GetTicks() - bootShownAt < 300) { bootFrame(100); SDL_Delay(16); }  // min 0.3 s once shown (ours)
        bootSkin.reset();
        bootTex.reset();
    };
    bootFrame(0);

    auto viewerPtr = std::make_unique<mvr::LevelViewer>(window.renderer(), dataDirs);  // destroyed before the window (owns textures)
    mvr::LevelViewer& viewer = *viewerPtr;
    bootFrame(40);
    SDL_Log("%s", viewer.status().c_str());

    // Snapshot mode (testing): --snapshot <folder> (or MVR_SNAPSHOT) renders every level once at its start
    // position, saves <folder>/NNN.bmp plus index.txt (one status line per level), then exits.
    if (!snapshotDir.empty()) {
        const char* snap = snapshotDir.c_str();
        SDL_Renderer* r = window.renderer();
        std::string index;
        // The world is drawn into the 416x240 target and read back from it (one pixel per game pixel).
        auto renderWorld = [&](SDL_Surface* s) {
            window.beginWorld();
            viewer.render(1.0);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            window.endWorld();
        };
        for (size_t i = 0; i < viewer.levelCount(); ++i) {
            viewer.openLevel(i);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, mvr::Window::kVirtualWidth, mvr::Window::kVirtualHeight, 32, SDL_PIXELFORMAT_ARGB8888);
            renderWorld(s);
            char name[32];
            SDL_snprintf(name, sizeof name, "%03d.bmp", static_cast<int>(i + 1));
            SDL_SaveBMP(s, (std::string(snap) + "/" + name).c_str());
            // second view, one screen to the right
            viewer.panCamera(snapshotPan);
            renderWorld(s);
            SDL_snprintf(name, sizeof name, "%03d_b.bmp", static_cast<int>(i + 1));
            SDL_SaveBMP(s, (std::string(snap) + "/" + name).c_str());
            SDL_snprintf(name, sizeof name, "%03d.bmp", static_cast<int>(i + 1));
            SDL_FreeSurface(s);
            SDL_RenderPresent(r);
            index += std::string(name) + "  " + viewer.status() + "\n";
        }
        if (SDL_RWops* f = SDL_RWFromFile((std::string(snap) + "/index.txt").c_str(), "wb")) {
            SDL_RWwrite(f, index.data(), 1, index.size());
            SDL_RWclose(f);
        }
        viewerPtr.reset();
        IMG_Quit();
        window.close();
        return 0;
    }

    // Menus use the primary folder's shared sprites. The title logo comes from the first folder whose Etc sheet is the
    // three-part release logo (a 2019 package), else the primary one (Demo 2.1's single-frame logo).
    namespace fs = std::filesystem;
    const std::string spriteDir = (fs::path(dataDirs.front()) / "Resources" / "Sprite").string();
    auto menuTex = std::make_unique<mvr::TextureCache>(window.renderer());
    menuTex->setSearchPaths({spriteDir});
    mvr::UiSkin skin = mvr::UiSkin::load(*menuTex, spriteDir);
    mvr::RoadmapHub workshop(viewer,dataDirs);
    mvr::Hud hud = mvr::Hud::load(spriteDir);
    bootFrame(50);
    auto title = std::make_unique<mvr::TitleScreen>();
    title->load(spriteDir);
    for (size_t i = 1; i < dataDirs.size() && !title->releaseLogo(); ++i) {
        const fs::path logoDir = fs::path(dataDirs[i]) / "Resources" / "Sprite";
        if (mvr::vfs::exists(logoDir / "Etc.sprite")) title->load(spriteDir, logoDir.string());
    }
    if (!title->releaseLogo()) title->load(spriteDir);
    // Anthony's title logo (TitleLogo.png) and Editor card (EditorCard.png) replace the sheet logo / drawn card. First
    // found wins: next to the exe (an override), then Ours next to the exe (packed releases), ../data/ours (build\),
    // data/ours, then any data folder named "ours" (test folders that list it).
    {
        std::vector<fs::path> picDirs;
        if (const std::string base = mvr::vfs::baseDir(); !base.empty()) {
            picDirs.push_back(fs::path(base));
            picDirs.push_back(fs::path(base) / "Ours");
            picDirs.push_back(fs::path(base) / ".." / "data" / "ours");
        }
        picDirs.push_back(fs::path("data") / "ours");
        for (const std::string& d : dataDirs) {
            std::string leaf = fs::path(d).filename().string();
            for (char& c : leaf) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (leaf == "ours") picDirs.push_back(fs::path(d));
        }
        bool logo = false, card = false;
        for (const fs::path& d : picDirs) {
            if (!logo) logo = title->loadImageLogo((d / "TitleLogo.png").string());
            if (!card) card = title->loadEditorCard((d / "EditorCard.png").string());  // the user's Editor card picture
        }
    }
#ifdef MVR_BUILD
    title->setVersion("Revival " MVR_VERSION " (build " MVR_BUILD ")");
#else
    title->setVersion("Revival " MVR_VERSION);
#endif
    // The editor saves into MyLevels next to the exe (never over the original files); those levels join the list.
    // Writable files go to vfs::userDir(): the exe's folder, or %APPDATA%\MultiverseRevival when that is read-only.
    std::string saveDir = "MyLevels";
    if (const std::string user = mvr::vfs::userDir(); !user.empty()) saveDir = (fs::path(user) / "MyLevels").string();
    { std::error_code ec; fs::create_directories(saveDir, ec); }
    if (fs::exists(saveDir))
        for (const auto& f : fs::directory_iterator(saveDir))
            if (f.path().extension() == ".sfmb_map" || f.path().extension() == ".map") viewer.addLevelFile(f.path().string());
    bootFrame(60);
    auto editor = std::make_unique<mvr::Editor>(window.renderer(), viewer, skin, saveDir);
    bootFrame(70);
    // LEVELS hub (title menu): MyLevels, every game level by pack, and online levels (OnlineStageService).
    // ONLINE tab: the level server named in config.json ("OnlineServer"). Not live yet, so it shows "server offline".
    mvr::GameConfig onlineCfg;  // the same config.json, read once more here because the hub is built before `config` below
    const std::string onlineCfgPath = mvr::vfs::userDir().empty() ? std::string("config.json") : mvr::vfs::userDir() + "config.json";
    onlineCfg.load(onlineCfgPath);
    if (onlineCfg.deviceKey.size() < 16) {  // first run: a random id for this install (likes and reports count once per install)
        std::random_device rd;
        std::string key;
        for (int i = 0; i < 32; ++i) key += "0123456789abcdef"[rd() % 16];
        onlineCfg.deviceKey = key;
        onlineCfg.save(onlineCfgPath);
    }
    auto onlineService = std::make_shared<mvr::OnlineStageService>(onlineCfg.onlineServer, onlineCfg.deviceKey);
    auto levelsHub = std::make_unique<mvr::LevelsHub>(saveDir, dataDirs, onlineService);
    auto onlineStore = std::make_shared<mvr::OnlineLevelStore>((fs::path(saveDir) / ".online.json").string());
    levelsHub->setOnlineStore(onlineStore);
    mvr::OnlineUploader uploader(onlineService, onlineStore);
    mvr::OnlineProbe onlineProbe;  // Options > Server
    {
        std::vector<std::string> spriteDirs;
        for (const std::string& d : dataDirs) spriteDirs.push_back((fs::path(d) / "Resources" / "Sprite").string());
        levelsHub->loadArt(window.renderer(), spriteDirs);
    }
    // Level pictures for the hub: made lazily by a viewer of their own (created on first use), cached as PNGs in
    // MyLevels/.thumbs.
    auto thumbs = std::make_unique<mvr::LevelThumbnails>(window.renderer(), (fs::path(saveDir) / ".thumbs").string());
    std::unique_ptr<mvr::LevelViewer> thumbViewer;
    levelsHub->setThumbnails(thumbs.get());
    // File > Upload level online: the picture is the hub's card picture for the same file, if it has been made.
    editor->setUploadHook([&uploader, &thumbs, saveDir](const std::string& levelKey, const std::string& code) {
        const std::string path = (fs::path(saveDir) / levelKey).string();
        uploader.start(levelKey, code, thumbs ? thumbs->cachePath(mvr::levelInfoFor(path, mvr::LevelSource::Mine, "")) : std::string());
    });
    bool fromHub = false;  // the level being played / edited was started from LEVELS (going back returns there)
    mvr::PauseMenu pause;
    mvr::ConfirmDialog confirm;
    mvr::OptionsScreen options;
    mvr::ControlsScreen controls;
    mvr::ProfileScreen profileScreen;  // Options > Profile (R6, ours)
    mvr::PixelArtEditor avatarPaint;   // the avatar painter, opened from the profile screen (R6, ours)
    profileScreen.load(spriteDir);
    mvr::StageSelectScreen stageSelect;
    mvr::CreditsScreen credits;
    mvr::StageIntroCard intro;
    mvr::ResultBanner result;
    intro.load(spriteDir);
    // Stage Pack / Challenge runs (title cards; game/levels/PlayModes.h, game/states/PlayModeScreens.h).
    enum class Run { None, Pack, Challenge };
    Run run = Run::None;
    std::vector<mvr::StagePackInfo> packs;
    bool packsScanned = false;
    size_t packIndex = 0;
    std::string runStage;  // the run's stage being played
    mvr::StagePackScreen packScreen;
    mvr::ChallengeScreen challengeScreen;
    mvr::ChallengePlanetScreen planetScreen;
    mvr::RunSummaryScreen summary;
    mvr::ChallengeRun challenge;
    mvr::ChallengeRecords records;

    // Settings: config.json next to the exe (Demo 2.1 field names, see game/states/GameConfig.h).
    std::string configPath = "config.json";
    std::string padMappings = "gamecontrollerdb.txt";
    if (const std::string user = mvr::vfs::userDir(); !user.empty()) configPath = user + "config.json";
    if (const std::string base = mvr::vfs::baseDir(); !base.empty()) padMappings = base + "gamecontrollerdb.txt";
    mvr::GameConfig config;
    config.load(configPath);
    records.load((fs::path(configPath).parent_path() / "challenge_records.json").string());  // local leaderboard
    mvr::GamePad pads;
    pads.init(padMappings);
    pads.useAxis = config.padAxis;
    std::vector<mvr::PadEvent> padEvents;
    // Sound: SE + BGM channels at the config's volumes (0 = off). Without a device the game runs silent.
    bootFrame(80);
    mvr::Audio& audio = mvr::Audio::get();
    audio.init();
    bootFrame(95);
    audio.setVolumes(config.volumeBGM, config.volumeSE);
    auto applyWindow = [&] {
        mvr::screenLayout().uiSize = config.uiSize;
        mvr::screenLayout().viewMode = config.viewMode;  // Options > View (Original / Fill / Large)
        window.setHdWorld(config.hdTextures);  // Options > HD textures: 2x world target + @2x pictures
        editor->setReduceMotion(config.reduceMotion);  // Options > Reduce motion: no editor style-switch sweep
        viewer.setHdTextures(config.hdTextures);
        mvr::screenLayout().pixelPerfect = config.pixelPerfect;  // Options > Pixel-perfect (off = free rendering)
        viewer.setWallJumpOption(config.wallJump);
        viewer.setCameraMode(config.cameraMode);                 // Options > Camera (Original / Revival)
        viewer.setCharacter(config.character);                   // Options > Character (Mario / Luigi / Toad / Peach)
        SDL_Window* w = SDL_RenderGetWindow(window.renderer());
        if (!w) return;
#ifdef __ANDROID__
        return;  // always full screen
#endif
        SDL_SetWindowFullscreen(w, config.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        if (!config.fullscreen) {
            SDL_SetWindowSize(w, mvr::Window::kVirtualWidth * config.zoom, mvr::Window::kVirtualHeight * config.zoom);
            SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    };
    applyWindow();
    bootFrame(100);
    bootDone();
    const auto defaultKeys = mvr::GameConfig::defaultKeys();

    enum class Screen { Title, StageSelect, Levels, Options, Controls, Credits, Intro, Play, Pause, Confirm, Result, Editor,
                        StagePack, Challenge, Planet, Summary, Profile, Avatar };
    Screen screen = Screen::Title;
    Screen optionsReturn = Screen::Title;  // Options opens from the title or from the pause menu
    mvr::UiInput ui;           // menu presses this frame (key-down edges)
    bool quit = false;

    // Screen transitions (game/ui/SceneTransition.h). A fade out / circle close blocks the screen's update, like
    // the original; `afterFx` runs once the screen is covered.
    using Fx = mvr::SceneTransition::Kind;
    mvr::SceneTransition fx;
    std::function<void()> afterFx;
    auto transition = [&](Fx kind, int frames, std::function<void()> then) {
        fx.start(kind, frames);
        afterFx = std::move(then);
    };
    // Fade out, switch, fade in (ours: screen changes the original has no traced effect for, e.g. the editor).
    auto fadeThrough = [&](std::function<void()> then) {
        transition(Fx::FadeOut, 20, [&, then] {
            then();
            if (!fx.active()) fx.start(Fx::FadeIn, 20);  // unless the new screen started its own (stage intro)
        });
    };

    // Attract stage behind the title. The original loads a stage named "Title" (GameStateTitle Init); none ships
    // in Demo 2.1, v5.22 or v7.8, so the title shows the first level and scrolls the camera slowly to the right,
    // fading to black and back to the start at the end (ours: speed, loop, fade). The fade covers only the world.
    constexpr double kAttractSpeed = 0.5;  // px per frame; ours
    constexpr size_t kAttractLevel = 0;
    mvr::SceneTransition attractFx;
    double attractX = 0;
    size_t lastPlayed = 0;  // stage select opens on the last stage played
    auto openAttract = [&] {
        viewer.openLevel(kAttractLevel);
        viewer.setPlaying(false);
        viewer.releaseInput();
        attractX = 0;
        viewer.setCamera(0, viewer.cameraY());
        // No outline boxes for objects without art behind the title (the editor sets its own drawer on open).
        viewer.setPlaceholderDrawer([](const mvr::PlacedObject&, int, int) { return true; });
    };
    auto tickAttract = [&] {
        attractFx.tick();
        if (attractFx.kind() == Fx::FadeOut) {
            if (attractFx.finished()) {
                attractX = 0;
                viewer.setCamera(0, viewer.cameraY());
                attractFx.start(Fx::FadeIn, 40);
            }
            return;
        }
        viewer.tick();
        const double maxX = std::max(0, viewer.level().widthTiles * 16 - mvr::screenLayout().worldW);
        attractX = std::min(attractX + kAttractSpeed, maxX);
        viewer.setCamera(attractX, viewer.cameraY());
        if (attractX >= maxX && !attractFx.active()) attractFx.start(Fx::FadeOut, 40);
    };
    openAttract();
    if (startInEditor) { editor->open(); screen = Screen::Editor; }
    else if (startInLevels >= 0) {
        levelsHub->open();
        levelsHub->setTab(static_cast<mvr::LevelsHub::Tab>(std::min(startInLevels, mvr::LevelsHub::kTabCount - 1)));
        screen = Screen::Levels;
    }
    else transition(Fx::FadeIn, 40, nullptr);  // ours: the title fades in from black

    auto showIntro = [&] {
        intro.open(viewer.worldName(), viewer.lives());
        screen = config.skipStageIntro ? Screen::Play : Screen::Intro;
        // StageIntro starts with a 40-frame fade in (GameStateTitle.c:293, confirmed).
        if (screen == Screen::Intro) fx.start(Fx::FadeIn, 40);
        else fx.clear();
    };
    // Clear check (docs/server_api.md "Clear proof"): the creator plays their level once, start to goal, while every tick's input is
    // recorded. Dying or running out of time restarts it from scratch (a replay must start at the very beginning).
    bool clearCheck = false;
    std::string clearCheckFile;
    std::vector<uint8_t> clearRec;
    auto startLevel = [&](size_t index) {
        lastPlayed = index;
        if (clearCheck) { clearRec.clear(); viewer.setInputRecorder(&clearRec); viewer.setStopAtGoal(true); }
        else viewer.setInputRecorder(nullptr);
        viewer.setPlaceholderDrawer(nullptr);
        viewer.openLevel(index);
        viewer.setPlaying(true);
        viewer.releaseInput();
        attractFx.clear();
        showIntro();
    };
    // Title -> StageIntro: circle closing on the screen centre, 30 frames (FUN_004E46F0, confirmed).
    auto startFromTitle = [&](size_t index) {
        transition(Fx::CircleClose, 30, [&, index] { viewer.newGame(); startLevel(index); });
    };
    // During a clear check: restart on a failure, finish on the goal. Returns Event::None once it has handled the event.
    auto clearCheckEvent = [&](mvr::LevelViewer::Event ev) -> mvr::LevelViewer::Event {
        using E = mvr::LevelViewer::Event;
        if (ev == E::None) return ev;
        if (ev == E::Cleared) {
            const std::vector<uint8_t> rec = clearRec;
            const std::string file = clearCheckFile;
            const size_t idx = lastPlayed;
            clearCheck = false;
            viewer.setInputRecorder(nullptr);
            viewer.setStopAtGoal(false);
            transition(Fx::FadeOut, 30, [&, rec, file, idx] {
                std::string msg, code, err, why;
                if (!mvr::levelFileToCode(file, code, err)) {
                    msg = "Clear check passed, but the level could not be read: " + err;
                } else {
                    mvr::ClearProof proof;
                    proof.frames = static_cast<int>(rec.size());
                    proof.fps = mvr::kClearFps;
                    proof.clearMs = static_cast<int>(rec.size() * 1000 / mvr::kClearFps);
                    // The game re-plays its own recording first: only a replay that really clears goes to the server.
                    const bool replays = mvr::verifyReplay(viewer, idx, rec, why);
                    if (replays) proof.replay = mvr::encodeReplay(rec);
                    onlineStore->saveProof(mvr::levelCodeCrc(code), proof);
                    char t[32];
                    std::snprintf(t, sizeof t, "%.1f", proof.clearMs / 1000.0);
                    msg = std::string("Clear check passed in ") + t + " s. You can upload it now." +
                          (replays ? "" : " (replay not checked: " + why + ")");
                }
                viewer.setPlaying(false);
                levelsHub->resume();
                levelsHub->notify(msg);
                screen = Screen::Levels;
                fromHub = false;
            });
            return E::None;
        }
        // Died, TimeUp or GameOver: start the check again from the beginning.
        transition(Fx::FadeOut, 20, [&] { viewer.newGame(); startLevel(lastPlayed); });
        return E::None;
    };
    // --- Stage Pack / Challenge runs ---
    auto ensurePacks = [&] {
        if (packsScanned) return;
        packs = mvr::scanStagePacks(dataDirs, saveDir);
        packsScanned = true;
    };
    auto endRun = [&] {
        workshop.cancelRun();
        run = Run::None;
        viewer.setStopAtGoal(false);
        viewer.setTimePercent(100);
    };
    // Opens a run's stage (stage intro next). keepPower: Mario's power-up carries over (lives / score always do).
    auto openRunStage = [&](const std::string& path, bool keepPower) {
        runStage = path;
        viewer.setStopAtGoal(true);
        const size_t idx = viewer.addLevelFile(path);
        lastPlayed = idx;
        viewer.setPlaceholderDrawer(nullptr);
        if (keepPower) viewer.openNextStage(idx);
        else viewer.openLevel(idx);
        viewer.setPlaying(true);
        viewer.releaseInput();
        attractFx.clear();
        showIntro();
    };
    auto startPack = [&](size_t i) {
        ensurePacks();
        const std::string first = i < packs.size() ? mvr::firstStage(packs[i]) : std::string();
        if (first.empty()) return false;
        packIndex = i;
        run = Run::Pack;
        fromHub = false;
        viewer.setTimePercent(100);
        transition(Fx::CircleClose, 30, [&, first] { viewer.newGame(); openRunStage(first, false); });
        return true;
    };
    auto openPackPicker = [&] {
        ensurePacks();
        packScreen.open(packs, static_cast<int>(packIndex));
        screen = Screen::StagePack;
    };
    auto openChallenge = [&] {
        challengeScreen.open(&records);
        screen = Screen::Challenge;
    };
    auto openPlanet = [&] {
        mvr::LevelInfo li = mvr::levelInfoFor(challenge.current(), mvr::LevelSource::Game, "");
        mvr::loadMeta(li);
        planetScreen.open(challenge, li.title.empty() ? li.name : li.title, li.creator);
        screen = Screen::Planet;
    };
    // ChallengeSummary: the run's score (stages cleared) goes to the local leaderboard.
    auto finishChallenge = [&](const std::string& head) {
        const int cleared = challenge.clearedCount();
        const bool best = records.submit(challenge.difficulty(), challenge.lifeMode(), cleared, mvr::formatDate(std::time(nullptr)));
        if (best && !records.save()) SDL_Log("Could not save the challenge records");
        summary.open(head, {std::string(mvr::challengeDifficultyName(challenge.difficulty())) + "  " +
                                mvr::challengeLifeModeName(challenge.lifeMode()),
                            "Cleared " + std::to_string(cleared) + (best ? "  New best!" : ""),
                            "Score " + std::to_string(viewer.score())});
        challenge.end();
        screen = Screen::Summary;
    };
    // Back from a run to its picker, the attract stage behind it.
    auto runToPicker = [&] {
        const Run was = run;
        endRun();
        openAttract();
        fx.start(Fx::FadeIn, 40);
        if (was == Run::Challenge) openChallenge();
        else openPackPicker();
    };

    auto toTitle = [&](bool pressStart) {
        openAttract();
        if (pressStart) title->reset();
        else title->showMenu();
        screen = Screen::Title;
        fx.start(Fx::FadeIn, 40);  // ours
    };
    auto openOptions = [&](Screen from) {
        options.config = config;
        options.open();
        optionsReturn = from;
        screen = Screen::Options;
    };
    auto saveConfig = [&] {
        if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
    };
    // Avatar painter (R6, ours): Save keeps the picture as the profile's avatar and returns to the profile screen;
    // Esc / Cancel returns without saving.
    auto handleAvatar = [&](const SDL_Event& e) {
        switch (avatarPaint.handleEvent(e)) {
            case mvr::PixelArtEditor::Result::Save:
                profileScreen.setAvatar(avatarPaint.bitmap());
                saveConfig();
                screen = Screen::Profile;
                break;
            case mvr::PixelArtEditor::Result::Cancel: screen = Screen::Profile; break;
            case mvr::PixelArtEditor::Result::None: break;
        }
    };

    auto openPause = [&] {
        viewer.releaseInput();
        pause.open();
        mvr::playSE(pause.sound());  // "Pause" (GameStatePause::vfunction3, confirmed)
        screen = Screen::Pause;
        ui = {};
    };

    // Game pad -> the game's own keys, like the original's DirectInput joystick (see the top of this file).
    auto keyEvent = [](SDL_Keycode sym, bool down) {
        SDL_Event k{};
        k.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        k.key.state = down ? SDL_PRESSED : SDL_RELEASED;
        k.key.keysym.sym = sym;
        return k;
    };
    // Editor cursor (UI units), moved by the left stick; real mouse motion moves it too.
    double padCursorX = 0, padCursorY = 0;
    auto padMouse = [&](Uint32 type, Uint8 button) {
        SDL_Event m{};
        m.type = type;
        if (type == SDL_MOUSEMOTION) {
            m.motion.x = static_cast<Sint32>(padCursorX);
            m.motion.y = static_cast<Sint32>(padCursorY);
        } else {
            m.button.button = button;
            m.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
            m.button.x = static_cast<Sint32>(padCursorX);
            m.button.y = static_cast<Sint32>(padCursorY);
        }
        editor->handleEvent(m);
    };
    auto padDirKey = [](int button) -> SDL_Keycode {
        switch (button) {
            case mvr::PadButton::DpadLeft: return SDLK_LEFT;
            case mvr::PadButton::DpadRight: return SDLK_RIGHT;
            case mvr::PadButton::DpadUp: return SDLK_UP;
            case mvr::PadButton::DpadDown: return SDLK_DOWN;
            default: return SDLK_UNKNOWN;
        }
    };
    auto onEditorPad = [&](const mvr::PadEvent& p) {
        using namespace mvr::PadButton;
        if (editor->playtesting()) {
            const int action = config.actionForPad(p.button);
            if (action == mvr::GameConfig::kPause) {
                if (p.down) editor->handleEvent(keyEvent(SDLK_ESCAPE, true));
            } else if (action >= 0) {
                editor->handleEvent(keyEvent(defaultKeys[action], p.down));
            }
            return;
        }
        if (!editor->editing()) {  // pop-ups: menu keys
            SDL_Keycode k = padDirKey(p.button);
            if (p.button == A) k = SDLK_RETURN;
            if (p.button == B || p.button == Back || p.button == Start) k = SDLK_ESCAPE;
            if (k != SDLK_UNKNOWN && p.down) editor->handleEvent(keyEvent(k, true));
            return;
        }
        if (SDL_Keycode k = padDirKey(p.button); k != SDLK_UNKNOWN) {  // d-pad scrolls (arrow keys)
            editor->handleEvent(keyEvent(k, p.down));
            return;
        }
        switch (p.button) {
            case A: padMouse(p.down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT); break;
            case B: padMouse(p.down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT); break;
            case LeftShoulder: if (p.down) editor->cycleTab(-1); break;
            case RightShoulder: if (p.down) editor->cycleTab(1); break;
            case Y: if (p.down) editor->handleEvent(keyEvent(SDLK_F5, true)); break;
            case LeftTrigger: case RightTrigger:  // LT zoom out, RT zoom in (ours; wheel scrolls, Ctrl+wheel zooms)
                if (p.down) editor->stepZoom(mvr::editorPadZoom(p.button));
                break;
            case Start: case Back: if (p.down) editor->handleEvent(keyEvent(SDLK_ESCAPE, true)); break;
            default: break;
        }
    };
    auto onPad = [&](const mvr::PadEvent& p) {
        if (!config.usePad) return;
        using namespace mvr::PadButton;
        if (p.down) {
            mvr::PadPrompts::active = true;
            mvr::PadPrompts::style = pads.style();
        }
        if (workshop.active()) {
            if(p.down){SDL_Keycode key=padDirKey(p.button);if(p.button==A)key=SDLK_RETURN;if(p.button==B||p.button==Back)key=SDLK_ESCAPE;if(p.button==LeftShoulder)key=SDLK_1;if(p.button==RightShoulder)key=SDLK_3;if(key!=SDLK_UNKNOWN)workshop.key(key);}return;
        }
        if (screen == Screen::Editor) { onEditorPad(p); return; }
        if (screen == Screen::Play) {
            const int action = config.actionForPad(p.button);
            if (action == mvr::GameConfig::kPause) {
                if (p.down) openPause();
            } else if (action >= 0) {
                SDL_Event k = keyEvent(defaultKeys[action], p.down);
                viewer.handleEvent(k);
            }
            return;
        }
        if (!p.down) return;
        if (screen == Screen::Avatar && (p.button == mvr::PadButton::B || p.button == mvr::PadButton::Back)) {
            handleAvatar(keyEvent(SDLK_ESCAPE, true));
            return;
        }
        if (screen == Screen::Levels && levelsHub->padButton(p.button)) return;
        if (screen == Screen::Controls && controls.waiting()) {
            if (controls.capturePad(p.button) == mvr::ControlsScreen::Action::Changed) {
                config = controls.config;
                saveConfig();
            }
            return;
        }
        ui.any = true;
        switch (p.button) {
            case DpadUp: ui.up = true; break;
            case DpadDown: ui.down = true; break;
            case DpadLeft: ui.left = true; break;
            case DpadRight: ui.right = true; break;
            case A: ui.confirm = true; break;
            case B: case Back: ui.cancel = true; break;
            case Start: (screen == Screen::Pause ? ui.cancel : ui.confirm) = true; break;  // Start resumes, like Esc
            default: break;
        }
    };
    bool rightScroll[4] = {};  // left, right, up, down held through the right stick
    // Once per tick in the editor: the left stick moves the cursor, the right stick scrolls.
    auto tickEditorPad = [&] {
        if (!config.usePad || pads.count() == 0 || !editor->editing()) return;
        const double sx = pads.stickX(0), sy = pads.stickY(0);
        if (sx != 0 || sy != 0) {
            constexpr double kCursorSpeed = 4.0;  // UI px per tick at full tilt; ours
            padCursorX = std::clamp(padCursorX + sx * kCursorSpeed, 0.0, mvr::screenLayout().uiW - 1.0);
            padCursorY = std::clamp(padCursorY + sy * kCursorSpeed, 0.0, mvr::screenLayout().uiH - 1.0);
            padMouse(SDL_MOUSEMOTION, 0);
            mvr::PadPrompts::active = true;
        }
        const float rx = pads.stickX(1), ry = pads.stickY(1);
        const bool want[4] = {rx < -0.5f, rx > 0.5f, ry < -0.5f, ry > 0.5f};
        const SDL_Keycode keys[4] = {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN};
        for (int i = 0; i < 4; ++i)
            if (want[i] != rightScroll[i]) {
                rightScroll[i] = want[i];
                editor->handleEvent(keyEvent(keys[i], want[i]));
            }
    };

    // Touch (engine/platform/TouchControls.h): a finger on the overlay presses the keys a keyboard or pad would. Play:
    // the arrows, Jump and Run go to the level, Start and Back pause. Menus: a press is an arrow, Enter or Esc. Taps on
    // menu rows still arrive as SDL's synthetic mouse clicks (see the hints in main()).
    mvr::TouchControls touch;
    std::vector<mvr::TouchEdge> touchEdges;
    auto onTouch = [&](const mvr::TouchEdge& t) {
        using mvr::TouchButton;
        using mvr::GameConfig;
        if (screen == Screen::Play) {
            switch (t.button) {
                case TouchButton::Left: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kLeft], t.down)); break;
                case TouchButton::Right: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kRight], t.down)); break;
                case TouchButton::Up: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kUp], t.down)); break;
                case TouchButton::Down: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kDown], t.down)); break;
                case TouchButton::Jump: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kJump], t.down)); break;
                case TouchButton::Run: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kRun], t.down)); break;
                case TouchButton::Start:
                case TouchButton::Back: if (t.down) openPause(); break;
                default: break;
            }
            return;
        }
        if (screen == Screen::Editor || (screen == Screen::Controls && controls.waiting()) || !t.down) return;
        using namespace mvr::PadButton;
        if (screen == Screen::Avatar && (t.button == TouchButton::Run || t.button == TouchButton::Back)) {
            handleAvatar(keyEvent(SDLK_ESCAPE, true));
            return;
        }
        if (screen == Screen::Levels) {  // the levels hub takes pad buttons
            int pad = -1;
            switch (t.button) {
                case TouchButton::Left: pad = DpadLeft; break;
                case TouchButton::Right: pad = DpadRight; break;
                case TouchButton::Up: pad = DpadUp; break;
                case TouchButton::Down: pad = DpadDown; break;
                case TouchButton::Jump: pad = A; break;
                case TouchButton::Run:
                case TouchButton::Back: pad = B; break;
                case TouchButton::Start: pad = Start; break;
                default: break;
            }
            if (pad >= 0 && levelsHub->padButton(pad)) return;
        }
        ui.any = true;
        switch (t.button) {
            case TouchButton::Left: ui.left = true; break;
            case TouchButton::Right: ui.right = true; break;
            case TouchButton::Up: ui.up = true; break;
            case TouchButton::Down: ui.down = true; break;
            case TouchButton::Jump: ui.confirm = true; break;
            case TouchButton::Run:
            case TouchButton::Back: ui.cancel = true; break;
            case TouchButton::Start: (screen == Screen::Pause ? ui.cancel : ui.confirm) = true; break;  // like the pad
            default: break;
        }
    };
    auto touchFinger = [&](const SDL_Event& e) {
        const int64_t id = static_cast<int64_t>(e.tfinger.fingerId);
        touchEdges.clear();
        if (e.type == SDL_FINGERDOWN) touch.fingerDown(id, e.tfinger.x, e.tfinger.y, SDL_GetTicks(), touchEdges);
        else if (e.type == SDL_FINGERMOTION) touch.fingerMotion(id, e.tfinger.x, e.tfinger.y, touchEdges);
        else touch.fingerUp(id, touchEdges);
        for (const mvr::TouchEdge& t : touchEdges) onTouch(t);
        touchEdges.clear();
    };

    mvr::GameLoop loop;
    loop.run({
        .pollEvents = [&] {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) return false;
                if(e.type==SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym==SDLK_F6 && !fx.blocksInput()){
                    if(workshop.active())workshop.key(SDLK_F6);
                    else if(screen==Screen::Title||screen==Screen::Levels||screen==Screen::Play||screen==Screen::Pause||(screen==Screen::Editor&&!editor->playtesting()))workshop.open();
                    continue;
                }
                if(workshop.active()){
                    if(e.type==SDL_KEYDOWN&&!e.key.repeat)workshop.key(e.key.keysym.sym);
                    // Keep controller events flowing through the existing pad mapper.
                    if(e.type!=SDL_CONTROLLERBUTTONDOWN&&e.type!=SDL_CONTROLLERBUTTONUP&&e.type!=SDL_CONTROLLERAXISMOTION&&e.type!=SDL_CONTROLLERDEVICEADDED&&e.type!=SDL_CONTROLLERDEVICEREMOVED)continue;
                }
#ifdef __ANDROID__
                // TV remote: Back = Esc; OK (d-pad centre) = Enter in menus, Jump while playing; Menu / Play = Enter.
                if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && e.key.keysym.sym == SDLK_AC_BACK)
                    e.key.keysym.sym = SDLK_ESCAPE, e.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
                if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) &&
                    (e.key.keysym.sym == SDLK_SELECT || e.key.keysym.sym == SDLK_KP_ENTER)) {
                    const bool playing = screen == Screen::Play || (screen == Screen::Editor && editor->playtesting());
                    e.key.keysym.sym = playing ? defaultKeys[mvr::GameConfig::kJump] : SDLK_RETURN;
                    e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
                }
                if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) &&
                    (e.key.keysym.sym == SDLK_MENU || e.key.keysym.sym == SDLK_AUDIOPLAY))
                    e.key.keysym.sym = SDLK_RETURN, e.key.keysym.scancode = SDL_SCANCODE_RETURN;
#endif
                // Touch: fingers drive the overlay. SDL's synthetic mouse events from a finger that is on a control are
                // dropped, so one press is not also a click (a tap elsewhere still clicks a menu row).
                if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP) {
                    if (screen != Screen::Editor) touchFinger(e);
                    continue;
                }
                if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEMOTION) &&
                    e.button.which == SDL_TOUCH_MOUSEID && touch.controlFingers() > 0)
                    continue;
                if (pads.handleEvent(e, padEvents)) {
                    for (const mvr::PadEvent& p : padEvents) onPad(p);
                    padEvents.clear();
                    continue;
                }
                if (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN) mvr::PadPrompts::active = false;
                if (screen == Screen::Editor) {
                    window.toUi(e);
                    if (e.type == SDL_MOUSEMOTION) { padCursorX = e.motion.x; padCursorY = e.motion.y; }
                    editor->handleEvent(e);
                    continue;
                }
                if (screen == Screen::Levels) {  // mouse, typing and hot keys; the rest becomes menu input below
                    SDL_Event h = e;
                    window.toUi(h);
                    if (levelsHub->handleEvent(h) || levelsHub->wantsText()) continue;
                }
                if ((screen == Screen::StagePack || screen == Screen::Challenge || screen == Screen::Planet || screen == Screen::Summary) &&
                    (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
                    if (e.type == SDL_MOUSEWHEEL) {
                        if (screen == Screen::StagePack) packScreen.wheel(e.wheel.y);
                        continue;
                    }
                    SDL_Event h = e;  // run screens: hover focuses, left click activates
                    window.toUi(h);
                    const bool motion = e.type == SDL_MOUSEMOTION;
                    const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
                    const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
                    const bool click = !motion && h.button.button == SDL_BUTTON_LEFT;
                    if (screen == Screen::StagePack) packScreen.pointer(mx, my, click);
                    else if (screen == Screen::Challenge) challengeScreen.pointer(mx, my, click);
                    else if (screen == Screen::Planet) planetScreen.pointer(mx, my, click);
                    else if (click) summary.click();
                    continue;
                }
                if (screen == Screen::Avatar && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN ||
                                                  e.type == SDL_MOUSEBUTTONUP)) {
                    // The painter takes menu-area coordinates: the window offset is taken off here.
                    SDL_Event h = e;
                    window.toUi(h);
                    const bool motion = e.type == SDL_MOUSEMOTION;
                    const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
                    const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
                    if (motion) { h.motion.x = mx; h.motion.y = my; }
                    else { h.button.x = mx; h.button.y = my; }
                    handleAvatar(h);
                    continue;
                }
                if ((screen == Screen::Pause || screen == Screen::Confirm || screen == Screen::Options ||
                     screen == Screen::Controls || screen == Screen::StageSelect || screen == Screen::Credits || screen == Screen::Profile) &&
                    (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
                    if (e.type == SDL_MOUSEWHEEL) {
                        if (screen == Screen::Options) options.wheel(e.wheel.y); else if (screen == Screen::Profile) profileScreen.wheel(e.wheel.y);
                        else if (screen == Screen::StageSelect) stageSelect.wheel(e.wheel.y);
                        else if (screen == Screen::Credits) credits.wheel(e.wheel.y);
                        continue;
                    }
                    SDL_Event h = e;
                    window.toUi(h);
                    const bool motion = e.type == SDL_MOUSEMOTION;
                    const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
                    const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
                    const bool click = !motion && h.button.button == SDL_BUTTON_LEFT;
                    if (screen == Screen::Pause) pause.pointer(mx, my, click);
                    else if (screen == Screen::Confirm) confirm.pointer(mx, my, click);
                    else if (screen == Screen::Options) options.pointer(mx, my, click);
                    else if (screen == Screen::Controls) controls.pointer(mx, my, click);
                    else if (screen == Screen::Profile) profileScreen.pointer(mx, my, click);
                    else if (screen == Screen::StageSelect) stageSelect.pointer(mx, my, click);
                    else if (screen == Screen::Credits) credits.pointer(mx, my, click);
                    continue;
                }
                if (screen == Screen::Title && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN)) {
                    SDL_Event h = e;  // title picture menu: hover focuses, left click activates
                    window.toUi(h);
                    const bool motion = e.type == SDL_MOUSEMOTION;
                    title->pointer((motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX,
                                   (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY,
                                   !motion && h.button.button == SDL_BUTTON_LEFT);
                    continue;
                }
                if (screen == Screen::Avatar && e.type == SDL_KEYDOWN) { handleAvatar(e); continue; }
                if (screen == Screen::Profile && profileScreen.editingName() && e.type == SDL_KEYDOWN) {
                    if (profileScreen.typeKey(e.key.keysym.sym, (SDL_GetModState() & KMOD_SHIFT) != 0) ==
                        mvr::ProfileScreen::Action::Changed)
                        saveConfig();
                    continue;
                }
                if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue;
                const SDL_Keycode sym = e.key.keysym.sym;
                const int action = config.actionForKey(sym);
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    if (screen == Screen::Controls && controls.waiting()) {
                        if (controls.capture(sym) == mvr::ControlsScreen::Action::Changed) {
                            config = controls.config;
                            saveConfig();
                        }
                        continue;
                    }
                    ui.any = true;
                    if (sym == SDLK_UP || action == mvr::GameConfig::kUp) ui.up = true;
                    if (sym == SDLK_DOWN || action == mvr::GameConfig::kDown) ui.down = true;
                    if (sym == SDLK_LEFT || action == mvr::GameConfig::kLeft) ui.left = true;
                    if (sym == SDLK_RIGHT || action == mvr::GameConfig::kRight) ui.right = true;
                    if (sym == SDLK_RETURN || sym == SDLK_z || sym == SDLK_SPACE || action == mvr::GameConfig::kJump)
                        ui.confirm = true;
                    if (sym == SDLK_ESCAPE || sym == SDLK_x || sym == SDLK_BACKSPACE) ui.cancel = true;
                    if (screen == Screen::Play && (sym == SDLK_ESCAPE || action == mvr::GameConfig::kPause)) {
                        openPause();
                        continue;
                    }
                }
                if (screen != Screen::Play) continue;
                // Key rebinding: the level code reads its default keys, so a bound key is passed on as the
                // default key of its action, and a default key that no action uses any more is dropped.
                if (action >= 0 && action != mvr::GameConfig::kPause) {
                    e.key.keysym.sym = defaultKeys[action];
                } else if (std::find(defaultKeys.begin(), defaultKeys.end(), sym) != defaultKeys.end()) {
                    continue;
                }
                viewer.handleEvent(e);
            }
            return !quit;
        },
        .tick = [&] {
            if(int launch=workshop.takeLaunch();launch>=0){
                endRun();run=Run::None;fromHub=false;viewer.newGame();viewer.openLevel((size_t)launch);workshop.started();viewer.setStopAtGoal(true);viewer.setPlaying(true);viewer.releaseInput();screen=Screen::Play;ui={};return;
            }
            if(workshop.active()){ui={};return;}

            const mvr::UiInput in = ui;
            const Screen ticked = screen;  // the screen that gets this frame's update (its sound cue is read below)
            ui = {};
            if (fx.blocksInput() && fx.finished()) {  // covered: switch screens (no fade in follows unless asked)
                auto then = std::move(afterFx);
                afterFx = nullptr;
                fx.clear();
                if (then) then();
            }
            fx.tick();
            if (fx.blocksInput()) return;
            const bool overTitle = screen == Screen::Title || screen == Screen::StageSelect || screen == Screen::Levels ||
                                   screen == Screen::Credits || screen == Screen::StagePack || screen == Screen::Challenge ||
                                   screen == Screen::Planet || (screen == Screen::Summary && !viewer.playing()) ||
                                   ((screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar) && optionsReturn == Screen::Title);
            if (overTitle) tickAttract();
            switch (screen) {
                case Screen::Title:
                    switch (title->update(in)) {
                        case mvr::TitleScreen::Action::NewGame:  // ROADMAP: NEW GAME plays the default stage pack
                            endRun();
                            fromHub = false;
                            ensurePacks();
                            if (!startPack(mvr::defaultStagePack(packs))) startFromTitle(0);
                            break;
                        case mvr::TitleScreen::Action::StagePack: endRun(); openPackPicker(); break;
                        case mvr::TitleScreen::Action::Challenge: endRun(); openChallenge(); break;
                        case mvr::TitleScreen::Action::StageSelect:  // the "LEVELS" row
                            endRun();
                            levelsHub->open();
                            screen = Screen::Levels;
                            break;
                        case mvr::TitleScreen::Action::Options: openOptions(Screen::Title); break;
                        case mvr::TitleScreen::Action::Credits: credits.open(); screen = Screen::Credits; break;
                        case mvr::TitleScreen::Action::Editor:
                            fadeThrough([&] { endRun(); fromHub = false; editor->open(); screen = Screen::Editor; });
                            break;
                        case mvr::TitleScreen::Action::Quit: quit = true; break;
                        default: break;
                    }
                    break;
                case Screen::StagePack:
                    switch (packScreen.update(in)) {
                        case mvr::StagePackScreen::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        case mvr::StagePackScreen::Action::Play: startPack(static_cast<size_t>(packScreen.selected())); break;
                        default: break;
                    }
                    break;
                case Screen::Challenge:
                    switch (challengeScreen.update(in)) {
                        case mvr::ChallengeScreen::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        case mvr::ChallengeScreen::Action::Start: {
                            // Planets: the single stages of every data folder (files straight in Map/) and MY LEVELS
                            // (ours: the original drew rated Stage World uploads).
                            std::vector<std::string> pool;
                            for (const mvr::LevelInfo& lv : mvr::scanGameLevels(dataDirs))
                                if (lv.group.size() >= 13 && lv.group.compare(lv.group.size() - 13, 13, "Single stages") == 0) pool.push_back(lv.path);
                            for (const mvr::LevelInfo& lv : mvr::scanMyLevels(saveDir)) pool.push_back(lv.path);
                            if (pool.empty()) break;
                            challenge.start(std::move(pool), challengeScreen.difficulty(), challengeScreen.lifeMode(), SDL_GetTicks() ^ static_cast<uint32_t>(std::time(nullptr)));
                            const mvr::ChallengeRules rules = challenge.rules();
                            run = Run::Challenge;
                            fromHub = false;
                            viewer.newGame();
                            viewer.setRunStats(rules.startLives, 0, 0);
                            viewer.setTimePercent(rules.timePercent);
                            openPlanet();
                            break;
                        }
                        default: break;
                    }
                    break;
                case Screen::Planet:
                    switch (planetScreen.update(in)) {
                        case mvr::ChallengePlanetScreen::Action::Go: {
                            const std::string path = challenge.current();
                            const bool keep = challenge.rules().keepPower;
                            transition(Fx::CircleClose, 30, [&, path, keep] { openRunStage(path, keep); });
                            break;
                        }
                        case mvr::ChallengePlanetScreen::Action::Skip:
                            if (challenge.skip()) {
                                if (challenge.finished()) finishChallenge("To be continued...");
                                else openPlanet();
                            }
                            break;
                        case mvr::ChallengePlanetScreen::Action::Quit: endRun(); challenge.end(); openChallenge(); break;
                        default: break;
                    }
                    break;
                case Screen::Summary:
                    if (summary.update(in) == mvr::RunSummaryScreen::Action::Done) runToPicker();
                    break;
                case Screen::Levels:
                    switch (levelsHub->update(in)) {
                        case mvr::LevelsHub::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        case mvr::LevelsHub::Action::ClearCheck:
                            fromHub = true;
                            clearCheck = true;
                            clearCheckFile = fs::path(levelsHub->chosenPath()).string();
                            startFromTitle(viewer.addLevelFile(levelsHub->chosenPath()));
                            break;
                        case mvr::LevelsHub::Action::Play:
                            fromHub = true;
                            clearCheck = false;
                            startFromTitle(viewer.addLevelFile(levelsHub->chosenPath()));
                            break;
                        case mvr::LevelsHub::Action::Edit:
                            fadeThrough([&] {
                                fromHub = true;
                                viewer.openLevel(viewer.addLevelFile(levelsHub->chosenPath()));
                                editor->open();
                                screen = Screen::Editor;
                            });
                            break;
                        case mvr::LevelsHub::Action::NewLevel:
                            fadeThrough([&] {
                                fromHub = true;
                                viewer.newLevel(levelsHub->newLevelName());
                                editor->open();
                                screen = Screen::Editor;
                            });
                            break;
                        default: break;
                    }
                    break;
                case Screen::StageSelect:
                    switch (stageSelect.update(in)) {
                        case mvr::StageSelectScreen::Action::Play:
                            startFromTitle(static_cast<size_t>(stageSelect.selected()));
                            break;
                        case mvr::StageSelectScreen::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        default: break;
                    }
                    break;
                case Screen::Options:
                    if (mvr::ProbeResult probe; onlineProbe.poll(probe))
                        options.setOnlineStatus(probe.ok ? "OK " + std::to_string(probe.ms) + " ms" : probe.status ? "not ready" : "offline", probe.detail);
                    switch (options.update(in)) {
                        case mvr::OptionsScreen::Action::TestOnline:
                            if (onlineProbe.start(onlineCfg.onlineServer)) options.setOnlineStatus("checking...", "Asking " + onlineCfg.onlineServer + " ...");
                            break;
                        case mvr::OptionsScreen::Action::Changed:
                            config = options.config;
                            saveConfig();
                            applyWindow();
                            audio.setVolumes(config.volumeBGM, config.volumeSE);
                            break;
                        case mvr::OptionsScreen::Action::Profile:
                            profileScreen.open();
                            screen = Screen::Profile;
                            break;
                        case mvr::OptionsScreen::Action::Controls:
                            controls.config = config;
                            controls.open();
                            screen = Screen::Controls;
                            break;
                        case mvr::OptionsScreen::Action::Back:
                            screen = optionsReturn;
                            if (screen == Screen::Title) title->showMenu();
                            else pause.resume();
                            break;
                        default: break;
                    }
                    break;
                case Screen::Profile:
                    switch (profileScreen.update(in)) {
                        case mvr::ProfileScreen::Action::Changed: saveConfig(); break;
                        case mvr::ProfileScreen::Action::PaintAvatar: {
                            nlohmann::json pictures = nlohmann::json::array();
                            pictures.push_back(mvr::pixelart::makeEntry("Avatar", mvr::profile::current().avatar));
                            if (avatarPaint.open(pictures, 0)) screen = Screen::Avatar;
                            break;
                        }
                        case mvr::ProfileScreen::Action::Back:
                            options.config = config;
                            options.resume();
                            screen = Screen::Options;
                            break;
                        default: break;
                    }
                    break;
                case Screen::Avatar: break;  // the painter takes its events from the event loop
                case Screen::Controls:
                    switch (controls.update(in)) {
                        case mvr::ControlsScreen::Action::Changed: config = controls.config; saveConfig(); break;
                        case mvr::ControlsScreen::Action::Back:
                            options.config = config;
                            options.resume();
                            screen = Screen::Options;
                            break;
                        default: break;
                    }
                    break;
                case Screen::Credits:
                    if (credits.update(in) == mvr::CreditsScreen::Action::Back) {
                        title->showMenu();
                        screen = Screen::Title;
                    }
                    break;
                case Screen::Intro:
                    // StageIntro -> Play: 30-frame fade out, then a cut (FUN_004EDBE0, confirmed).
                    if (intro.update(in) == mvr::StageIntroCard::Action::Done)
                        transition(Fx::FadeOut, mvr::StageIntroCard::kTransitionFrames, [&] { screen = Screen::Play; });
                    break;
                case Screen::Play:
                    viewer.tick();
                    switch (clearCheck ? clearCheckEvent(viewer.takeEvent()) : viewer.takeEvent()) {
                        case mvr::LevelViewer::Event::Died:  // GameStateDie: 20-frame fade out (confirmed)
                            transition(Fx::FadeOut, 20, [&] { viewer.continueAfterDeath(); showIntro(); });
                            break;
                        case mvr::LevelViewer::Event::TimeUp:
                            result.open(mvr::ResultBanner::Kind::TimeUp);
                            screen = Screen::Result;
                            break;
                        case mvr::LevelViewer::Event::GameOver:
                            result.open(mvr::ResultBanner::Kind::GameOver);
                            screen = Screen::Result;
                            break;
                        case mvr::LevelViewer::Event::Cleared:
                            if(workshop.cleared()){viewer.setPlaying(false);screen=Screen::Title;title->showMenu();break;}
                            if (run == Run::Pack && packIndex < packs.size()) {
                                const std::string next = mvr::nextStage(packs[packIndex], runStage, viewer.clearedNext());
                                if (next.empty()) {
                                    transition(Fx::FadeOut, 30, [&] {
                                        const mvr::StagePackInfo& p = packs[packIndex];
                                        summary.open("STAGE PACK CLEAR!", {p.name, "Score " + std::to_string(viewer.score()),
                                                                           "Coins " + std::to_string(viewer.coins()) + "   Lives " + std::to_string(viewer.lives())});
                                        screen = Screen::Summary;
                                    });
                                } else {
                                    transition(Fx::FadeOut, 20, [&, next] { openRunStage(next, true); });
                                }
                            } else if (run == Run::Challenge) {
                                challenge.cleared();
                                mvr::playSE("ClapLong");  // GameStateChallengeMode (name confirmed; when it plays: inferred)
                                transition(Fx::FadeOut, 30, [&] {
                                    if (challenge.finished()) { finishChallenge("To be continued..."); return; }
                                    openAttract();
                                    openPlanet();
                                });
                            }
                            break;
                        default: break;
                    }
                    break;
                case Screen::Result:
                    if (result.update(in) == mvr::ResultBanner::Action::Done) {
                        if (result.kind() == mvr::ResultBanner::Kind::TimeUp && viewer.lives() < 0) {
                            result.open(mvr::ResultBanner::Kind::GameOver);  // GameStateTimeUp -> GameOver
                        } else if (result.kind() == mvr::ResultBanner::Kind::TimeUp) {
                            viewer.continueAfterDeath();  // GameStateTimeUp -> StageIntro
                            showIntro();
                        } else if (run == Run::Pack) {
                            viewer.newGame();  // a pack's game over goes back to the pack list (inferred)
                            runToPicker();
                        } else if (run == Run::Challenge) {
                            openAttract();
                            finishChallenge("Challenge over");  // GameStateChallengeSummary
                        } else {
                            viewer.newGame();  // GameStateGameOver -> Title
                            toTitle(true);
                        }
                    }
                    break;
                case Screen::Editor:
                    if (std::string upMsg, upCode; uploader.poll(upMsg, &upCode)) {
                        if (!upCode.empty()) { SDL_SetClipboardText(upCode.c_str()); upMsg += " (code copied)"; }
                        editor->showMessage(upMsg);
                    }  // "Upload level online" finished
                    tickEditorPad();
                    if (const auto act = editor->tick(); act == mvr::Editor::Action::PlayInGame) {
                        // Editor "In game": the saved level in the normal game flow (stage intro, HUD, lives).
                        const size_t idx = editor->playLevelIndex();
                        transition(Fx::CircleClose, 30, [&, idx] { viewer.newGame(); startLevel(idx); });
                    } else if (act == mvr::Editor::Action::Exit && fromHub) {  // back to LEVELS, attract stage behind it
                        fadeThrough([&] {
                            openAttract();
                            levelsHub->resume();
                            screen = Screen::Levels;
                        });
                    } else if (act == mvr::Editor::Action::Exit) {
                        fadeThrough([&] {
                            viewer.setPlaying(false);
                            attractX = viewer.cameraX();  // the attract scroll carries on from where the editor was
                            viewer.setPlaceholderDrawer([](const mvr::PlacedObject&, int, int) { return true; });
                            title->showMenu();
                            screen = Screen::Title;
                        });
                    }
                    break;
                case Screen::Pause:
                    switch (pause.update(in)) {
                        case mvr::PauseMenu::Action::Continue: screen = Screen::Play; break;
                        case mvr::PauseMenu::Action::Restart:
                            confirm.open("ARE YOU SURE TO RESTART ?!?");
                            screen = Screen::Confirm;
                            break;
                        case mvr::PauseMenu::Action::GiveUp: viewer.giveUpLife(); screen = Screen::Play; break;
                        case mvr::PauseMenu::Action::SoundSettings: openOptions(Screen::Pause); break;
                        case mvr::PauseMenu::Action::GoToTitle:
                            transition(Fx::FadeOut, 30, [&] {  // ours
                                toTitle(false);
                                if (fromHub) { levelsHub->resume(); screen = Screen::Levels; }  // a LEVELS stage goes back there
                                else if (run != Run::None) runToPicker();  // a run goes back to its list (progress lost)
                            });
                            break;
                        default: break;
                    }
                    break;
                case Screen::Confirm:
                    switch (confirm.update(in)) {
                        case mvr::ConfirmDialog::Action::Yes:
                            transition(Fx::FadeOut, 20, [&] { startLevel(viewer.currentLevel()); });  // stage intro fades in
                            break;
                        case mvr::ConfirmDialog::Action::No: pause.resume(); screen = Screen::Pause; break;
                        default: break;
                    }
                    break;
            }
            // Menu sound cues: the screen updated this frame says which (MenuTok / MenuTak / ...).
            const mvr::MenuScreenBase* menu = nullptr;
            switch (ticked) {
                case Screen::Title: menu = title.get(); break;
                case Screen::StageSelect: menu = &stageSelect; break;
                case Screen::Levels: menu = levelsHub.get(); break;
                case Screen::Options: menu = &options; break;
                case Screen::Controls: menu = &controls; break;
                case Screen::Profile: menu = &profileScreen; break;
                case Screen::Credits: menu = &credits; break;
                case Screen::Intro: menu = &intro; break;
                case Screen::Pause: menu = &pause; break;
                case Screen::Confirm: menu = &confirm; break;
                case Screen::Result: menu = &result; break;
                case Screen::StagePack: menu = &packScreen; break;
                case Screen::Challenge: menu = &challengeScreen; break;
                case Screen::Planet: menu = &planetScreen; break;
                case Screen::Summary: menu = &summary; break;
                default: break;
            }
            if (menu && !menu->sound().empty()) mvr::playSE(menu->sound());
            // Menu music (the play state picks its own in LevelViewer::updateMusic). Names confirmed from the v7.8
            // states: GameStateTitle "Title", GameStateWorldStage "StageList", GameStateCredits "CreditsMenu",
            // GameStateGameOver "GameOver". The stage intro card is silent (inferred).
            const bool inOptions = screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar;
            if (screen == Screen::Title || (inOptions && optionsReturn == Screen::Title)) audio.playBGM(mvr::TitleScreen::kBgm);
            else if (screen == Screen::StageSelect || screen == Screen::Levels || screen == Screen::StagePack) audio.playBGM(mvr::LevelsHub::kBgm);
            else if (screen == Screen::Challenge) audio.playBGM("Challenge");  // GameStateChallengeMode menu BGM (confirmed)
            else if (screen == Screen::Planet) audio.playBGM(mvr::challengeBgm(challenge.difficulty()));  // confirmed names
            else if (screen == Screen::Credits) audio.playBGM("CreditsMenu");
            else if (screen == Screen::Intro) audio.stopBGM();
            else if (screen == Screen::Result && result.kind() == mvr::ResultBanner::Kind::GameOver) audio.playBGM("GameOver", false);
            else if (screen == Screen::Editor && !viewer.playing()) audio.stopBGM();  // music only while play-testing
            // Pause holds the stage music where it is (FMOD Channel::setPaused, confirmed).
            audio.pauseBGM(screen == Screen::Pause || screen == Screen::Confirm || (inOptions && optionsReturn == Screen::Pause));
        },
        // A frame: the world at 416x240 (scaled up whole-number sharp), then HUD / menus / editor on the UI canvas
        // (engine/platform/Screen.h). Menus are laid out for 416x240 and drawn in the centred menu area; dims cover
        // the whole canvas.
        .render = [&](double alpha) {
            SDL_Renderer* r = window.renderer();
            if (screen == Screen::Levels && thumbs->busy()) {  // one level picture per frame, before the world pass
                if (!thumbViewer) thumbViewer = std::make_unique<mvr::LevelViewer>(r, dataDirs);
                thumbs->work(*thumbViewer, 1);
            }
            window.beginWorld();
            switch (screen) {
                case Screen::Intro: case Screen::Result: break;  // black
                case Screen::Editor: editor->renderWorld(alpha); break;
                default: viewer.render(alpha); break;
            }
            if (screen == Screen::Title || screen == Screen::StageSelect || screen == Screen::Levels ||
                screen == Screen::Credits || screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar ||
                screen == Screen::StagePack || screen == Screen::Challenge || screen == Screen::Planet)
                attractFx.draw(r, mvr::screenLayout().worldW, mvr::screenLayout().worldH);  // attract loop fade (world only)
            window.endWorld();

            window.beginUi();
            const int uw = mvr::screenLayout().uiW, uh = mvr::screenLayout().uiH;
            auto menuArea = [&](auto&& draw) {
                window.beginMenuArea();
                draw();
                window.endMenuArea();
            };
            switch (screen) {
                case Screen::Title:
                    title->setProfile(mvr::profile::current().name, mvr::profile::current().avatar);
                    menuArea([&] { title->draw(r, skin); });
                    title->drawProfile(r, skin, uw);  // top-right corner of the whole screen
                    title->drawFooter(r, skin, uw, uh);
                    skin.text(r, "F6: Revival workshop", 8, 8, mvr::UiColor::Text, mvr::BitmapFont::Align::Left, mvr::BitmapFont::Style::Outline);
                    break;
                case Screen::StageSelect: skin.dim(r, uw, uh); menuArea([&] { stageSelect.draw(r, skin); }); break;
                case Screen::Levels:
                    levelsHub->drawBackground(r, skin, uw, uh);
                    menuArea([&] { levelsHub->draw(r, skin); });
                    break;
                case Screen::Credits: skin.dim(r, uw, uh); menuArea([&] { credits.draw(r, skin); }); break;
                case Screen::Options:
                case Screen::Controls:
                    skin.dim(r, uw, uh);
                    menuArea([&] {
                        if (screen == Screen::Options) options.draw(r, skin);
                        else controls.draw(r, skin);
                    });
                    break;
                case Screen::Profile:
                    skin.dim(r, uw, uh);
                    menuArea([&] { profileScreen.draw(r, skin); });
                    break;
                case Screen::Avatar:
                    skin.dim(r, uw, uh);
                    menuArea([&] { avatarPaint.draw(r, skin); });
                    break;
                case Screen::Intro: menuArea([&] { intro.draw(r, skin); }); break;
                case Screen::Play: viewer.renderHud(); break;
                case Screen::Editor:
                    editor->renderUi();
                    if (mvr::PadPrompts::active && editor->editing()) {  // pad cursor: a small white cross, dark outline
                        const int cx = static_cast<int>(padCursorX), cy = static_cast<int>(padCursorY);
                        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                        SDL_Rect o1{cx - 4, cy - 1, 9, 3}, o2{cx - 1, cy - 4, 3, 9};
                        SDL_RenderFillRect(r, &o1);
                        SDL_RenderFillRect(r, &o2);
                        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
                        SDL_RenderDrawLine(r, cx - 3, cy, cx + 3, cy);
                        SDL_RenderDrawLine(r, cx, cy - 3, cx, cy + 3);
                    }
                    break;
                case Screen::Pause: viewer.renderHud(); menuArea([&] { pause.draw(r, skin); }); break;
                case Screen::Confirm:
                    viewer.renderHud();
                    menuArea([&] { pause.draw(r, skin); confirm.draw(r, skin); });
                    break;
                case Screen::Result: menuArea([&] { result.draw(r, skin, hud); }); break;
                case Screen::StagePack: skin.dim(r, uw, uh); menuArea([&] { packScreen.draw(r, skin); }); break;
                case Screen::Challenge: skin.dim(r, uw, uh); menuArea([&] { challengeScreen.draw(r, skin); }); break;
                case Screen::Planet: skin.dim(r, uw, uh); menuArea([&] { planetScreen.draw(r, skin); }); break;
                case Screen::Summary: menuArea([&] { summary.draw(r, skin); }); break;
            }
            fx.draw(r, uw, uh);  // transitions cover the whole canvas, menus included
            if(workshop.active())menuArea([&]{workshop.draw(r,skin);});
            window.endUi();
            if (screen != Screen::Editor) {  // touch overlay, on the window's pixels (endUi reset the scale)
                int ow = 0, oh = 0;
                SDL_GetRendererOutputSize(r, &ow, &oh);
#ifdef __ANDROID__
                constexpr bool android = true;
#else
                constexpr bool android = false;
#endif
                if (mvr::touchOverlayVisible(android, config.touchControls, touch.hasTouched(), touch.lastTouchMs(), SDL_GetTicks()))
                    mvr::drawTouchOverlay(r, touch, ow, oh, [&](int cx, int cy, const char* text) {
                        skin.text(r, text, cx - static_cast<int>(std::string_view(text).size()) * 4, cy - 4);
                    });
            }
            window.present();
        },
    });

    pads.shutdown();
    workshop.shutdown();
    editor.reset();
    levelsHub.reset();  // saves the level info cache
    thumbs.reset();
    thumbViewer.reset();
    title.reset();  // menu textures go before the renderer
    menuTex.reset();
    viewerPtr.reset();
    audio.shutdown();
    IMG_Quit();
    window.close();
    return 0;
}
