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
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/states/KitDemo.h"
#include "game/ui/OptionsPreview.h"
#include "game/states/StatsScreen.h"
#include "game/states/NavReturn.h"
#include "game/profile/Stats.h"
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
#include "game/profile/AvatarPresets.h"
#include "game/states/GameConfig.h"
#include "game/levels/OnlineStageService.h"
#include "game/levels/ClearReplay.h"
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/OnlineProbe.h"
#include "game/states/ServerScreen.h"
#include "game/states/UpdateScreen.h"
#include "game/levels/ServerList.h"
#include "game/ui/Changelog.h"
#include "game/update/UpdateCheck.h"
#include "game/levels/OnlineUploader.h"
#include <random>
#include "game/states/MenuScreens.h"
#include "game/states/PlayModeScreens.h"
#include "game/levels/Adventure.h"
#include "game/levels/Tutorial.h"
#include "game/states/AdventureScreens.h"
#include "game/states/WorldMapScreen.h"
#include "game/states/AvatarScreens.h"
#include "game/ui/Changelog.h"
#include "game/ui/Hud.h"
#include "game/ui/SceneTransition.h"
#include "app/Version.h"
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#include "platform/3ds/N3dsSystem.h"
#endif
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
    std::string editorStyle;     // --editor-style <SMW>: the opened level in that style (screenshot checks)
    int startInLevels = -1;      // --levels <0..2>: open LEVELS on that tab (testing / screenshots)
    bool startInProfile = false;  // --profile [--profile-style SMW]: the stats screen (D3, screenshots)
    std::string profileStyle;
    std::string profileLayout;  // single | portrait | top | bottom (screenshots of the other devices' layouts)
    bool startInOptions = false, startInKitDemo = false;  // --options / --kit-demo (testing / screenshots, D1)
    std::string attractStyle;  // --attract-style SMW: the title's attract stage is the first level of that style (screenshots)
    int forceW = 0, forceH = 0;  // --size WxH: window size (screenshots at 720p / 1080p / 400x240)
    double snapshotPan = mvr::Window::kVirtualWidth;  // --pan: where the second snapshot view is (pixels right of the start)
    std::vector<std::string> args(argc > 1 ? argv + 1 : argv, argc > 1 ? argv + argc : argv);  // a 3dsx can start with argc 0
#ifdef __3DS__
    for (const std::string& a : mvr::n3ds::sdArgs()) args.push_back(a);  // args.txt on the SD card (no command line there)
#endif
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--snapshot" && i + 1 < args.size()) snapshotDir = args[++i];
        else if (a == "--pan" && i + 1 < args.size()) snapshotPan = std::atof(args[++i].c_str());
        else if (a == "--editor") startInEditor = true;
        else if (a == "--editor-style" && i + 1 < args.size()) { startInEditor = true; editorStyle = args[++i]; }
        else if (a == "--levels" && i + 1 < args.size()) startInLevels = std::atoi(args[++i].c_str());
        else if (a == "--options") startInOptions = true;
        else if (a == "--attract-style" && i + 1 < args.size()) attractStyle = args[++i];
        else if (a == "--kit-demo") startInKitDemo = true;
        else if (a == "--profile") startInProfile = true;
        else if (a == "--profile-layout" && i + 1 < args.size()) profileLayout = args[++i];
        else if (a == "--profile-style" && i + 1 < args.size()) profileStyle = args[++i];
        else if (a == "--anim-slow") mvr::anim::setTimeScale(0.25f);  // UI animation at 1/4 speed (section 17.4)
        else if (a == "--size" && i + 1 < args.size()) {
            const std::string v = args[++i];
            const size_t xpos = v.find('x');
            if (xpos != std::string::npos) { forceW = std::atoi(v.c_str()); forceH = std::atoi(v.c_str() + xpos + 1); }
        }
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
    // A "Styles" line (a folder of community style packs) is not a game folder: hand it to the style catalog.
    for (auto it = dataDirs.begin(); it != dataDirs.end();)
        if (mvr::StyleCatalog::looksLikePackDir(*it)) { mvr::StyleCatalog::addPackDir(*it); it = dataDirs.erase(it); }
        else ++it;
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
#ifndef __3DS__
        if (!bootShownAt && SDL_GetTicks() - bootStart < 100) return;
#endif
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
        const int clamped = std::clamp(pct, 0, 100);
        const std::string text = clamped <= 0 ? std::string("Loading...") : "Loading... " + std::to_string(clamped) + "%";
        bootSkin->text(r, text, mvr::Hud::kScreenW / 2 - 48, 108);
        // Progress bar under the loading text (immediate visual feedback on slow SD/boot).
        const int barW = 160, barH = 8, barX = (mvr::Hud::kScreenW - barW) / 2, barY = 126;
        SDL_SetRenderDrawColor(r, 70, 80, 105, 255);
        SDL_Rect frame{barX - 1, barY - 1, barW + 2, barH + 2};
        SDL_RenderDrawRect(r, &frame);
        SDL_SetRenderDrawColor(r, 24, 28, 42, 255);
        SDL_Rect bg{barX, barY, barW, barH};
        SDL_RenderFillRect(r, &bg);
        const int fillW = (barW * clamped) / 100;
        if (fillW > 0) {
            SDL_SetRenderDrawColor(r, 250, 200, 50, 255);
            SDL_Rect fill{barX, barY, fillW, barH};
            SDL_RenderFillRect(r, &fill);
        }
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
#ifdef __3DS__
    if (mvr::n3ds::benchRequested()) return mvr::n3ds::runBench(window, viewer);  // perf_run.txt on the SD card
#endif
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
    mvr::KitDemo kitDemo;  // F7: the UI kit demo (D1)
    mvr::StatsScreen statsScreen;  // F8: the profile / stats screen (D3)
    statsScreen.load(spriteDir);
    if (profileLayout == "single") statsScreen.setLayout(mvr::StatsScreen::Layout::Single);
    else if (profileLayout == "portrait") statsScreen.setLayout(mvr::StatsScreen::Layout::Portrait);
    else if (profileLayout == "top") statsScreen.setLayout(mvr::StatsScreen::Layout::Top);
    else if (profileLayout == "bottom") statsScreen.setLayout(mvr::StatsScreen::Layout::Bottom);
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
        { std::vector<std::string> sd; for (const fs::path& d : picDirs) sd.push_back(d.generic_string()); statsScreen.setArtDirs(sd); }  // D3: Profile/stat_*.png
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
    // No settings file before this run = the first launch (the welcome screen). Checked here: the device key below saves one.
    const bool hadConfig = fs::exists(onlineCfgPath);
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
    editor->setThumbnails(thumbs.get());  // the Open list's detail pane shows level pictures too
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
    // Avatars that are never blank (ours): the character's face when none is painted, and ready-made picks on the profile
    // screen, made from the loaded sprites (game/profile/AvatarPresets.h).
    std::vector<std::string> avatarDirs;
    for (const std::string& d : dataDirs) avatarDirs.push_back((fs::path(d) / "Resources" / "Sprite").string());
    std::vector<std::pair<std::string, mvr::pixelart::Bitmap>> avatarIcons;
    for (auto& p : mvr::profile::avatarPresets(avatarDirs)) avatarIcons.emplace_back(p.name, p.bitmap);
    profileScreen.setAvatarPresets(avatarIcons);
    // The icon picker and the name screen (game/states/AvatarScreens.h): from Options > Profile, and once on the first launch.
    mvr::AvatarPickScreen avatarPick;
    mvr::NamePromptScreen namePrompt;
    bool firstRunSetup = false;
    int paintSlot = -1;  // C1b: the avatar slot the painter is editing (-1 = a new slot)
    mvr::pixelart::Bitmap avatarFace(16, 16);
    std::string avatarFaceOf;
    mvr::StageSelectScreen stageSelect;
    mvr::CreditsScreen credits;
    // Update check (game/update/UpdateCheck.h): one silent background ask at startup; a newer version puts a notice on the title.
    mvr::UpdateScreen updateScreen;
    mvr::ServerScreen serverScreen;  // Options > Server: pick or type the level server
    mvr::update::Checker updateChecker;
    mvr::update::Info updateInfo;
    bool updateAvailable = false;
    if (onlineCfg.checkUpdates) updateChecker.start(onlineCfg.onlineServer, MVR_VERSION);
    mvr::StageIntroCard intro;
    mvr::ResultBanner result;
    intro.load(spriteDir);
    // Stage Pack / Challenge runs (title cards; game/levels/PlayModes.h, game/states/PlayModeScreens.h).
    enum class Run { None, Pack, Challenge, Adventure, Tutorial };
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
    // Classic Adventure (1.0 Beta 4, ours): three save slots over the default stage pack (game/levels/Adventure.h), saved
    // next to the config (adventure_saves.json + .bak.json), and the screens for it (game/states/AdventureScreens.h).
    mvr::adventure::SaveStore saves;
    mvr::adventure::Path advPath;
    bool advPathBuilt = false;
    int advSlot = -1, advCourse = -1;
    int64_t advFrames = 0;  // play frames since the slot's time was last saved
    mvr::AdventureSlotScreen slotScreen;
    mvr::WorldSelectScreen worldScreen;
    // The world map (SMW rules, SMB Deluxe look): game/levels/WorldMap.h, Ours/WorldMap/classic.json.
    mvr::worldmap::Map worldMap;
    bool worldMapTried = false, askOverMap = false, castlePrompt = false;
    mvr::WorldMapScreen mapScreen;
    // What's new / welcome (game/ui/Changelog.h) and a yes / no question with a follow-up (delete a save, the tutorial offer).
    std::vector<mvr::changelog::Entry> changes = mvr::changelog::load(mvr::changelog::searchDirs());
    mvr::ChangelogScreen changelogScreen;
    mvr::ConfirmDialog ask;
    std::function<void(bool)> askThen;
    // First-time tutorial (game/levels/Tutorial.h): its tips by Mario's column; the editor's first-time tips.
    mvr::tutorial::Script tutScript;
    std::string tutPath;
    bool tutTried = false, tutLoaded = false;
    mvr::tutorial::Tracker tutTracker;
    int tutTip = -1, editorTip = -1;
    std::function<void()> afterTutorial;

    // Settings: config.json next to the exe (Demo 2.1 field names, see game/states/GameConfig.h).
    std::string configPath = "config.json";
    std::string padMappings = "gamecontrollerdb.txt";
    if (const std::string user = mvr::vfs::userDir(); !user.empty()) configPath = user + "config.json";
    if (const std::string base = mvr::vfs::baseDir(); !base.empty()) padMappings = base + "gamecontrollerdb.txt";
    mvr::GameConfig config;
    auto openStats = [&] {  // D3: the default face follows Options > Character, like the title's corner
        if (avatarFaceOf != config.character) {
            avatarFaceOf = config.character;
            avatarFace = mvr::profile::characterFace(avatarDirs, config.character);
            profileScreen.setFallbackAvatar(avatarFace);
        }
        statsScreen.setFallbackAvatar(avatarFace);
        statsScreen.open();
    };
    config.load(configPath);
    records.load((fs::path(configPath).parent_path() / "challenge_records.json").string());  // local leaderboard
    saves.setDir(fs::path(configPath).parent_path().string());  // Classic Adventure saves, next to config.json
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
    mvr::GameLoop loop;  // fixed 60 Hz logic; Options > Frame rate sets how often it draws (applyWindow)
    auto applyWindow = [&] {
        mvr::screenLayout().uiSize = config.uiSize;
        mvr::screenLayout().viewMode = config.viewMode;  // Options > View (Original / Fill / Large)
        window.setHdWorld(config.hdTextures);  // Options > HD textures: 2x world target + @2x pictures
        editor->setReduceMotion(config.reduceMotion);  // Options > Reduce motion: no editor style-switch sweep
        mvr::anim::setReduceMotion(config.reduceMotion);  // and the UI kit's springs / tweens snap (D1)
        kitDemo.setBaseReduceMotion(config.reduceMotion);
#ifdef __3DS__
        mvr::anim::setLight(true);  // New 3DS budget: 1-rect shadows, stagger cap 5 (section 17.5)
#endif
        viewer.setReduceMotion(config.reduceMotion);  // and no pop-in on level message boxes
        mvr::BitmapFont::setOutlineEnabled(config.textOutline != 2);  // Options > Text outline (Auto: the HUD decides per style)
        viewer.setTextOutlineMode(config.textOutline);
        viewer.setHdTextures(config.hdTextures);
        mvr::screenLayout().pixelPerfect = config.pixelPerfect;  // Options > Pixel grid (off = Smooth: free rendering)
        // Options > Frame rate: 60 = one frame per tick; Monitor = vsync at the screen's rate with frames between ticks
        // interpolated; Unlimited = no vsync. The logic stays 60 Hz either way.
        // Options > Display > VSync: on = the screen paces frames; off = a frame limiter at the Frame rate (applied live,
        // SDL_RenderSetVSync). 3DS / Wii U keep their VSync.
        loop.setOneFramePerTick(config.frameRate == mvr::GameConfig::Fps60);
#if !defined(__3DS__) && !defined(__WIIU__)
        const bool vsyncOn = config.vsync && window.setVSync(true);
        if (!config.vsync) window.setVSync(false);
        loop.setFrameCap(vsyncOn ? 0
                         : config.frameRate == mvr::GameConfig::Fps60     ? 60
                         : config.frameRate == mvr::GameConfig::FpsMonitor ? window.refreshRate()
                                                                           : 0);
#endif
        viewer.setWallJumpOption(config.wallJump);
        viewer.setSpentBlocksVanish(config.spentBlocksVanish);
        viewer.setPerGameHud(config.perGameHud);               // Options > Display > HUD style
        viewer.setCameraMode(config.cameraMode);                 // Options > Camera (Original / Revival)
        viewer.setCharacter(config.character);                   // Options > Character (Mario / Luigi / Toad / Peach)
        SDL_Window* w = SDL_RenderGetWindow(window.renderer());
        if (!w) return;
#ifdef __ANDROID__
        return;  // always full screen
#endif
        SDL_SetWindowFullscreen(w, config.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        if (forceW > 0 && forceH > 0) {  // --size WxH (screenshots)
            SDL_SetWindowFullscreen(w, 0);
            SDL_SetWindowSize(w, forceW, forceH);
            SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        } else if (!config.fullscreen) {
            SDL_SetWindowSize(w, mvr::Window::kVirtualWidth * config.zoom, mvr::Window::kVirtualHeight * config.zoom);
            SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    };
    applyWindow();
    bootFrame(100);
    bootDone();
    const auto defaultKeys = mvr::GameConfig::defaultKeys();

    enum class Screen { Title, StageSelect, Levels, Options, Controls, Credits, Intro, Play, Pause, Confirm, Result, Editor,
                        StagePack, Challenge, Planet, Summary, Profile, Avatar, Adventure, Worlds, Changelog, Ask, Update, Map, PickIcon, Name, Server };
    Screen screen = Screen::Title;
    Screen optionsReturn = Screen::Title;  // Options opens from the title or from the pause menu
    NavReturn<Screen> profileNav(Screen::Options);  // where the profile screen was opened from: Back returns there
    auto openUpdate = [&] {  // the "Update available" screen (title notice: U key or a click / tap on it)
#ifdef __WIIU__
        constexpr bool canOpenLink = false;  // no browser on the Wii U: the link is shown as text
#else
        constexpr bool canOpenLink = true;
#endif
        updateScreen.open(updateInfo, mvr::update::linkFor(updateInfo, mvr::update::platformName()), canOpenLink);
        screen = Screen::Update;
    };
    Screen changelogReturn = Screen::Title;  // What's new opens at start (title) or from Options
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
    // Title card -> its screen (ours, 1.0 Beta 4, Mario Maker style): the circle closes on the demo Mario and opens on the
    // next screen; a plain fade with Reduce motion.
    auto irisThrough = [&](std::function<void()> then) {
        if (config.reduceMotion) { fadeThrough(then); return; }
        transition(Fx::CircleClose, 24, [&, then] {
            then();
            if (!fx.active()) fx.start(Fx::CircleOpen, 24);
        });
        const mvr::ScreenLayout& sl = mvr::screenLayout();
        const double fx0 = (viewer.playerX() - viewer.cameraX()) / std::max(1, sl.worldW);
        const double fy0 = (viewer.playerY() - 12 - viewer.cameraY()) / std::max(1, sl.worldH);
        if (viewer.demo() && fx0 > 0 && fx0 < 1 && fy0 > 0 && fy0 < 1) fx.setCentre(fx0, fy0);
    };
    // Title -> editor: the editor opens on the same level zoomed out and eases in to 100 % (ours; none with Reduce motion).
    int editorZoomIn = 0;
    constexpr int kEditorZoomFrames = 40, kEditorZoomFrom = 55;

    // Attract stage behind the title. The original loads a stage named "Title" (GameStateTitle Init); none ships
    // in Demo 2.1, v5.22 or v7.8, so the title shows the first level and scrolls the camera slowly to the right,
    // fading to black and back to the start at the end (ours: speed, loop, fade). The fade covers only the world.
    constexpr double kAttractSpeed = 0.5;  // px per frame; ours
    size_t kAttractLevel = 0;
    if (!attractStyle.empty())  // --attract-style: the first level of that style
        for (size_t i = 0; i < viewer.levelCount() && i < 600; ++i) {
            viewer.openLevel(i);
            if (viewer.styleName() == attractStyle) { kAttractLevel = i; break; }
        }
    size_t attractIdx = 0;  // D2: the title cycles through the first stages: each scrolls past, fades out, the next fades in
    mvr::SceneTransition attractFx;
    double attractX = 0;
    size_t lastPlayed = 0;  // stage select opens on the last stage played
    // Live title (ours, 1.0 Beta 4, Mario Maker style): the attract stage is really played by a demo Mario who walks right
    // and jumps when something stops him or now and then; sound effects muted and the stage music left to the menu. A death,
    // the goal or the time running out fades back to the start. Falls back to the slow pan if the level has no start.
    int demoTick = 0, demoStuck = 0, demoJump = 0;
    float demoLastX = 0;
    auto openAttract = [&] {
        viewer.openLevel(!attractStyle.empty() ? kAttractLevel : attractIdx % std::max<size_t>(1, std::min<size_t>(viewer.levelCount(), 8)));
        viewer.newGame();
        viewer.setPlaying(false);  // peaceful camera pan on the title screen (Mario does not auto-walk or die)
        viewer.setDemo(false);
        demoTick = demoStuck = demoJump = 0;
        demoLastX = viewer.playerX();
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
                if (viewer.demo()) openAttract();  // the demo starts over
                else { if (attractStyle.empty()) ++attractIdx; openAttract(); }  // next stage (a forced --attract-style stays)
                attractFx.start(Fx::FadeIn, 40);
            }
            return;
        }
        // The attract stage is always the demo while it is behind a menu: a screen that is not "over the title" may have
        // turned the demo off, and a non-demo stage here would play its own music and sounds over the title's.
        if (viewer.playing() && !viewer.demo()) viewer.setDemo(true);
        if (viewer.playing() && viewer.demo()) {
            ++demoTick;
            // Stuck (no progress for 12 ticks) or every 3 s: a jump held for 22 ticks; a short calm walk otherwise.
            if (viewer.playerX() > demoLastX + 0.5f) { demoStuck = 0; demoLastX = viewer.playerX(); }
            else ++demoStuck;
            if (demoJump > 0) --demoJump;
            else if (demoStuck > 12 || demoTick % 180 == 90) { demoJump = 22; demoStuck = 0; }
            mvr::PlayerInput in;
            in.right = true;
            in.run = (demoTick / 240) % 2 == 1;  // walk, then run a while
            in.jump = demoJump > 4;
            viewer.setTestInput(in);
            mvr::Audio::get().setSeMuted(true);
            viewer.tick();
            mvr::Audio::get().setSeMuted(false);
            const auto ev = viewer.takeEvent();
            if ((ev != mvr::LevelViewer::Event::None || demoTick > 60 * 90) && !attractFx.active()) attractFx.start(Fx::FadeOut, 40);
            return;
        }
        viewer.tick();
        const double maxX = std::max(0, viewer.level().widthTiles * 16 - mvr::screenLayout().worldW);
        attractX = std::min(attractX + kAttractSpeed, maxX);
        viewer.setCamera(attractX, viewer.cameraY());
        if (attractX >= maxX && !attractFx.active()) attractFx.start(Fx::FadeOut, 40);
    };
    openAttract();
    if (startInEditor) {
        if (!editorStyle.empty()) { viewer.levelData()["GameTheme"] = editorStyle; viewer.levelData()["Theme"] = ""; viewer.applySettings(); }
        editor->open();
        editor->setZoom(editor->comfortZoom(), false);
        screen = Screen::Editor;
    }
    else if (startInLevels >= 0) {
        levelsHub->open();
        levelsHub->setTab(static_cast<mvr::LevelsHub::Tab>(std::min(startInLevels, mvr::LevelsHub::kTabCount - 1)));
        screen = Screen::Levels;
    }
    else transition(Fx::FadeIn, 40, nullptr);  // ours: the title fades in from black

    auto showIntro = [&] {
        intro.open(viewer.worldTitle(), viewer.lives());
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
        if (run == Run::Adventure && advSlot >= 0) {  // leaving an adventure: keep the time played
            mvr::adventure::Slot& s = saves.slot(advSlot);
            s.playSeconds += advFrames / 60;
            s.lastPlayed = std::time(nullptr);
            advFrames = 0;
            if (!saves.save()) SDL_Log("Could not save %s", saves.file().c_str());
        }
        tutTip = -1;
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
    // --- Classic Adventure (1.0 Beta 4, ours) ---
    auto ensureAdvPath = [&] {
        if (advPathBuilt) return;
        ensurePacks();
        if (!packs.empty()) advPath = mvr::adventure::buildPath(packs[mvr::defaultStagePack(packs)]);
        advPathBuilt = true;
    };
    auto openSlots = [&] {
        ensureAdvPath();
        if (advPath.courses.empty()) { startFromTitle(0); return; }  // no Classic pack in the data: the old NEW GAME
        saves.load();
        const int last = saves.lastPlayedSlot();
        slotScreen.open(saves, advPath, last >= 0 ? last : 0);
        screen = Screen::Adventure;
    };
    // Autosave: the slot takes the viewer's lives, coins, score and power-up (takeStats) and the time played.
    auto saveAdventure = [&](bool takeStats) {
        if (advSlot < 0) return;
        mvr::adventure::Slot& s = saves.slot(advSlot);
        if (takeStats) {
            s.lives = std::max(0, viewer.lives());
            s.coins = viewer.coins();
            s.score = viewer.score();
            s.big = viewer.playerBig();
            s.form = viewer.playerForm();
        }
        s.playSeconds += advFrames / 60;
        advFrames %= 60;
        s.lastPlayed = std::time(nullptr);
        if (!saves.save()) SDL_Log("Could not save %s", saves.file().c_str());
    };
    // Starts course `course` of the open slot with the slot's lives, coins, score and power-up.
    auto playCourse = [&](int course) {
        if (advSlot < 0 || course < 0 || course >= static_cast<int>(advPath.courses.size())) return;
        const mvr::adventure::Slot s = saves.slot(advSlot);
        const std::string path = advPath.courses[static_cast<size_t>(course)].path;
        run = Run::Adventure;
        fromHub = false;
        advCourse = course;
        advFrames = 0;
        viewer.setTimePercent(100);
        transition(Fx::CircleClose, 30, [&, path, s] {
            viewer.newGame();
            viewer.setRunStats(s.lives, s.coins, s.score);
            openRunStage(path, false);
            viewer.setPowerState(s.big, s.form);
        });
    };
    // The slot's world map: cleared courses re-sync the revealed paths (older saves), Mario on his saved node.
    auto openMap = [&] {
        if (!worldMapTried) {
            worldMapTried = true;
            if (!mvr::worldmap::load(mvr::changelog::searchDirs(), "classic.json", worldMap))
                SDL_Log("World map not found (Ours/WorldMap/classic.json): playing courses in order");
            mapScreen.loadArt(window.renderer(), mvr::changelog::searchDirs());
            mapScreen.loadMario(spriteDir);
            mapScreen.setPreview([&](const std::string& stem) {
                const int i = advPath.indexOf(stem);
                if (i < 0) return stem;
                mvr::LevelInfo li = mvr::levelInfoFor(advPath.courses[static_cast<size_t>(i)].path, mvr::LevelSource::Game, "");
                mvr::loadMeta(li);
                std::string t = stem;
                if (!li.title.empty() && li.title != stem) t += "  " + li.title;
                if (!li.creator.empty()) t += "  by " + li.creator;
                return t;
            });
        }
        if (advSlot < 0) return;
        mvr::adventure::Slot& s = saves.slot(advSlot);
        if (worldMap.areas.empty()) { playCourse(std::max(0, advPath.indexOf(s.course))); return; }
        mvr::worldmap::syncFromCleared(worldMap, s.cleared, s.map);
        run = Run::None;
        mapScreen.open(worldMap, s.map, {"MARIO", s.lives, s.coins, s.score});
        screen = Screen::Map;
    };
    // A yes / no question over the current screen; `then` gets the answer (the screen it sets is the next one).
    auto askYesNo = [&](const std::string& q, const std::string& no, const std::string& yes, std::function<void(bool)> then) {
        ask.open(q, no, yes);
        askThen = std::move(then);
        screen = Screen::Ask;
    };
    auto tutorialReady = [&] {
        if (!tutTried) {
            tutTried = true;
            tutLoaded = mvr::tutorial::load(mvr::changelog::searchDirs(), tutScript, tutPath);
            if (!tutLoaded) SDL_Log("Tutorial level not found (Ours/Tutorial/tutorial.json)");
        }
        return tutLoaded;
    };
    // The tutorial level as a run of its own; `then` runs when it ends (cleared, game over or Go to Title = skipped).
    auto startTutorial = [&](std::function<void()> then) {
        if (!tutorialReady()) { if (then) then(); return; }
        endRun();
        afterTutorial = std::move(then);
        run = Run::Tutorial;
        fromHub = false;
        tutTracker.reset();
        tutTip = -1;
        viewer.setTimePercent(100);
        transition(Fx::CircleClose, 30, [&] { viewer.newGame(); openRunStage(tutPath, false); });
    };
    // The first time Adventure or LEVELS is picked: offer the tutorial once (config "TutorialOffered").
    auto offerTutorial = [&](std::function<void()> then) {
        if (config.tutorialOffered || !tutorialReady()) { then(); return; }
        config.tutorialOffered = true;
        if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
        askYesNo("First time here? Play the short tutorial?", "No, skip it", "Yes, show me!", [&, then](bool yes) {
            if (yes) startTutorial(then);
            else then();
        });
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
        else if (was == Run::Adventure) { if (advSlot >= 0) openMap(); else openSlots(); }
        else if (was == Run::Tutorial) {
            auto then = std::move(afterTutorial);
            afterTutorial = nullptr;
            title->showMenu();
            screen = Screen::Title;
            if (then) then();
        } else openPackPicker();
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
    // Options > LIVE PREVIEW: the real game. The attract (or paused) stage the world pass just drew is copied into the box
    // at a whole number of screen pixels per game pixel (1:1 at 720p, 2:1 at 1080p), so Pixel grid / Smooth, HD textures
    // and the view all show exactly as they will; Window size / View rows show the whole view to see its shape; Pixel grid
    // zooms in to show the pixels. The real HUD is drawn on top at the live UI-to-world size ratio (UI size).
    options.setPreviewDrawer([&](SDL_Renderer* r, const SDL_Rect& box, int item) {
        mvr::drawOptionsPreview(r, window.worldTarget(), viewer, box, item);
    });
    if (startInOptions) {  // --options: straight to Options over the title (screenshots, D1)
        title->showMenu();
        openOptions(Screen::Title);
    }
    if (startInKitDemo) kitDemo.open();  // --kit-demo
    if (startInProfile) openStats();  // --profile
    // The profile icon every online upload carries (empty icon = a blank, unpainted avatar: none is sent).
    auto syncCreator = [&] {
        const mvr::profile::Profile& pr = mvr::profile::current();
        bool painted = false;
        for (int i = 0; i < pr.avatar.w * pr.avatar.h && !painted; ++i)
            painted = mvr::pixelart::channel(pr.avatar.get(i % pr.avatar.w, i / pr.avatar.w), 3) != 0;
        onlineService->setCreator(painted ? mvr::pixelart::encode(pr.avatar) : std::string(), mvr::profile::avatarBgArgb(pr.avatarBg));
    };
    auto saveConfig = [&] {
        if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
        syncCreator();  // the profile (name, icon) may have changed
    };
    syncCreator();
    // A server was chosen (known list or typed): remember it, point the online code at it, forget the old server's list.
    auto useServer = [&](const std::string& url) {
        config.onlineServer = url;
        options.config.onlineServer = url;
        onlineCfg.onlineServer = url;
        saveConfig();
        onlineService->setBase(url);
        levelsHub->onlineServerChanged();
        serverScreen.setCurrent(url);
        serverScreen.setStatus(mvr::serverIsSecure(url) ? "Saved. Press Test connection." : "Saved. This address is not encrypted (http). Press Test connection.");
        options.setOnlineStatus("tap to test", "");
    };
    auto openServerScreen = [&] {
        serverScreen.open(mvr::loadKnownServers(mvr::changelog::searchDirs(), mvr::vfs::userDir()), onlineCfg.onlineServer);
        screen = Screen::Server;
    };
    // Avatar painter (R6, ours): Save keeps the picture as the profile's avatar and returns to the profile screen;
    // Esc / Cancel returns without saving.
    auto handleAvatar = [&](const SDL_Event& e) {
        switch (avatarPaint.handleEvent(e)) {
            case mvr::PixelArtEditor::Result::Save: {  // C1b: into its slot (a new one, or the one being edited); it becomes the avatar
                mvr::profile::Profile p = mvr::profile::current();
                int idx = paintSlot;
                if (idx >= 0) mvr::profile::setSlot(p, idx, avatarPaint.bitmap());
                else idx = mvr::profile::addSlot(p, avatarPaint.bitmap());
                if (idx >= 0) mvr::profile::useSlot(p, idx);
                else { p.avatar = avatarPaint.bitmap(); p.activeSlot = -1; }  // no free slot: still the current avatar
                mvr::profile::setCurrent(p);
                saveConfig();
                avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
                screen = Screen::PickIcon;
                break;
            }
            case mvr::PixelArtEditor::Result::Cancel:
                avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
                screen = Screen::PickIcon;
                break;
            case mvr::PixelArtEditor::Result::None: break;
        }
    };

    auto openPaint = [&](int slot) {  // C1b: open the painter on slot slot (-1 = a new one, starting from the current avatar)
        paintSlot = slot;
        nlohmann::json pictures = nlohmann::json::array();
        const mvr::profile::Profile& cur = mvr::profile::current();
        pictures.push_back(mvr::pixelart::makeEntry("Avatar", slot >= 0 && slot < static_cast<int>(cur.slots.size()) ? cur.slots[static_cast<size_t>(slot)] : cur.avatar));
        if (avatarPaint.open(pictures, 0)) screen = Screen::Avatar;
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
            case LeftShoulder: ui.prevTab = true; break;  // tabbed screens (Options, D1)
            case RightShoulder: ui.nextTab = true; break;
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

    // What's new (1.0 Beta 4, ours): a welcome screen on the first launch, "What's new in <version>" once after an update
    // (config "LastVersionSeen"; a config from before Beta 4 counts as Beta 3). Options > What's new shows it all.
    if (screen == Screen::Title) {
        using mvr::changelog::Show;
        const Show show = mvr::changelog::decide(config.lastVersionSeen, hadConfig, MVR_VERSION);
        if (show != Show::None) {
            const std::string seen = config.lastVersionSeen.empty() ? std::string(mvr::changelog::kBeforeTracking) : config.lastVersionSeen;
            const auto news = mvr::changelog::since(changes, show == Show::Welcome ? std::string() : seen, MVR_VERSION);
            if (show == Show::Welcome || !news.empty()) {
                std::vector<mvr::changelog::Entry> first(news.begin(), news.begin() + std::min<size_t>(news.size(), 1));
                changelogScreen.open(show == Show::Welcome ? mvr::ChangelogScreen::Mode::Welcome : mvr::ChangelogScreen::Mode::WhatsNew,
                                     MVR_VERSION, show == Show::Welcome ? first : news);
                changelogReturn = Screen::Title;
                screen = Screen::Changelog;
            }
            config.lastVersionSeen = MVR_VERSION;
            saveConfig();
        }
    }

    loop.run({
        .pollEvents = [&] {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) return false;
#ifndef __ANDROID__
                // F11 or Alt+Enter: toggle full screen anywhere, saved like Options > Full screen (Anthony, 2026-11-29).
                if (e.type == SDL_KEYDOWN && !e.key.repeat &&
                    (e.key.keysym.sym == SDLK_F11 ||
                     ((e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) && (e.key.keysym.mod & KMOD_ALT)))) {
                    config.fullscreen = !config.fullscreen;
                    applyWindow();
                    saveConfig();
                    continue;
                }
#endif
                if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F7 && !fx.blocksInput() && !workshop.active() &&
                    screen != Screen::Play && screen != Screen::Editor) {  // UI kit demo (D1)
                    if (kitDemo.active()) kitDemo.key(SDLK_F7);
                    else kitDemo.open();
                    continue;
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F8 && !fx.blocksInput() && !workshop.active() && !kitDemo.active() &&
                    screen != Screen::Play && screen != Screen::Editor && !statsScreen.active()) {  // profile / stats screen (D3)
                    openStats();
                    continue;
                }
                if (statsScreen.active()) {
                    if (e.type == SDL_KEYDOWN && !e.key.repeat) statsScreen.key(e.key.keysym.sym);
                    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                        SDL_Event h = e;
                        window.toUi(h);
                        const bool motion = e.type == SDL_MOUSEMOTION;
                        statsScreen.pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y,
                                            e.type == SDL_MOUSEBUTTONDOWN, e.type == SDL_MOUSEBUTTONUP);
                    }
                    if (e.type == SDL_MOUSEWHEEL) statsScreen.wheel(e.wheel.y);
                    if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                        switch (e.cbutton.button) {
                            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: statsScreen.key(SDLK_LEFT); break;
                            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: statsScreen.key(SDLK_RIGHT); break;
                            case SDL_CONTROLLER_BUTTON_DPAD_UP: statsScreen.key(SDLK_UP); break;
                            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: statsScreen.key(SDLK_DOWN); break;
                            case SDL_CONTROLLER_BUTTON_A: statsScreen.key(SDLK_RETURN); break;
                            case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_BACK: statsScreen.key(SDLK_ESCAPE); break;
                            default: break;
                        }
                    }
                    continue;
                }
                if (kitDemo.active()) {
                    if (e.type == SDL_KEYDOWN && !e.key.repeat) kitDemo.key(e.key.keysym.sym);
                    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                        SDL_Event h = e;
                        window.toUi(h);
                        const bool motion = e.type == SDL_MOUSEMOTION;
                        kitDemo.pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y,
                                        e.type == SDL_MOUSEBUTTONDOWN, e.type == SDL_MOUSEBUTTONUP);
                    }
                    if (e.type == SDL_CONTROLLERBUTTONDOWN &&
                        (e.cbutton.button == SDL_CONTROLLER_BUTTON_B || e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK))
                        kitDemo.key(SDLK_ESCAPE);
                    continue;
                }
                if (screen == Screen::Options && e.type == SDL_TEXTINPUT && options.typeText(e.text.text)) continue;
                if (screen == Screen::Options && e.type == SDL_KEYDOWN && !fx.blocksInput() &&
                    options.typeKey(e.key.keysym.sym, (SDL_GetModState() & KMOD_CTRL) != 0))
                    continue;
                if(e.type==SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym==SDLK_F6 && !fx.blocksInput()){
                    if(workshop.active())workshop.key(SDLK_F6);
                    else if(screen==Screen::Title||screen==Screen::Levels||screen==Screen::Play||screen==Screen::Pause||(screen==Screen::Editor&&!editor->playtesting()))workshop.open();
                    continue;
                }
                if(workshop.active()){
                    if(e.type==SDL_KEYDOWN&&!e.key.repeat)workshop.key(e.key.keysym.sym);
                    if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN){SDL_Event h=e;window.toUi(h);const bool mo=e.type==SDL_MOUSEMOTION;workshop.pointer(mo?h.motion.x:h.button.x,mo?h.motion.y:h.button.y,!mo&&h.button.button==SDL_BUTTON_LEFT);}  // D13
                    if(e.type==SDL_MOUSEWHEEL)workshop.wheel(e.wheel.y);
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
#ifdef __3DS__
                // 3DS editor: the stylus on the bottom screen's copy of the top screen is the mouse (platform/3ds/N3dsSystem.h).
                if (screen == Screen::Editor && mvr::n3ds::stylusToMouse(e) && e.type == SDL_FIRSTEVENT) continue;
#endif
                // Touch: fingers drive the overlay. SDL's synthetic mouse events from a finger that is on a control are
                // dropped, so one press is not also a click (a tap elsewhere still clicks a menu row).
                if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP) {
                    if (screen != Screen::Editor && !mvr::Window::hasBottomScreen()) touchFinger(e);  // 3DS: real buttons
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
                if (screen == Screen::Editor && editorTip >= 0 && (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN)) {
                    // First-time editor tips: any key or click shows the next one, Esc skips the rest.
                    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) editorTip = -1;
                    else if (++editorTip >= static_cast<int>(mvr::tutorial::editorTips().size())) editorTip = -1;
                    mvr::playSE(mvr::MenuSound::Confirm);
                    continue;
                }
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
                if ((screen == Screen::StagePack || screen == Screen::Challenge || screen == Screen::Planet || screen == Screen::Summary ||
                     screen == Screen::Adventure || screen == Screen::Worlds || screen == Screen::Changelog || screen == Screen::Ask ||
                     screen == Screen::Map || screen == Screen::PickIcon || screen == Screen::Name) &&
                    (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
                    if (e.type == SDL_MOUSEWHEEL) {
                        if (screen == Screen::StagePack) packScreen.wheel(e.wheel.y);
                        else if (screen == Screen::Changelog) changelogScreen.wheel(e.wheel.y);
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
                    else if (screen == Screen::Adventure) slotScreen.pointer(mx, my, click);
                    else if (screen == Screen::Worlds) worldScreen.pointer(mx, my, click);
                    else if (screen == Screen::Changelog) changelogScreen.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    else if (screen == Screen::Ask) ask.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    else if (screen == Screen::Map) mapScreen.pointer(mx, my, click);
                    else if (screen == Screen::PickIcon) avatarPick.pointer(mx, my, click);
                    else if (screen == Screen::Name) namePrompt.pointer(mx, my, click);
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
                     screen == Screen::Controls || screen == Screen::StageSelect || screen == Screen::Credits || screen == Screen::Server || screen == Screen::Profile || screen == Screen::Update) &&
                    (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
                    if (e.type == SDL_MOUSEWHEEL) {
                        if (screen == Screen::Options) options.wheel(e.wheel.y); else if (screen == Screen::Profile) profileScreen.wheel(e.wheel.y);
                        else if (screen == Screen::StageSelect) stageSelect.wheel(e.wheel.y);
                        else if (screen == Screen::Credits) credits.wheel(e.wheel.y);
                        else if (screen == Screen::Update) updateScreen.wheel(e.wheel.y);
                        continue;
                    }
                    SDL_Event h = e;
                    window.toUi(h);
                    const bool motion = e.type == SDL_MOUSEMOTION;
                    const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
                    const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
                    const bool click = !motion && h.button.button == SDL_BUTTON_LEFT;
                    if (screen == Screen::Pause) pause.pointer(mx, my, click);
                    else if (screen == Screen::Confirm) confirm.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
#ifdef __3DS__
                    else if (screen == Screen::Options) options.pointer(motion ? e.motion.x : e.button.x, motion ? e.motion.y : e.button.y, click);  // touch screen pixels
#else
                    else if (screen == Screen::Options) options.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
#endif
                    else if (screen == Screen::Controls) controls.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    else if (screen == Screen::Profile) profileScreen.pointer(mx, my, click);
                    else if (screen == Screen::StageSelect) stageSelect.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    else if (screen == Screen::Credits) credits.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    else if (screen == Screen::Server) serverScreen.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    else if (screen == Screen::Update) updateScreen.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
                    continue;
                }
                if (screen == Screen::Title && e.type == SDL_MOUSEWHEEL) { title->wheel(e.wheel.y > 0 ? -1 : 1); continue; }  // D2: wheel steps the tiles
                if (screen == Screen::Title && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN)) {
                    SDL_Event h = e;  // title picture menu: hover focuses, left click activates
                    window.toUi(h);
                                        const bool motion = e.type == SDL_MOUSEMOTION;
                    if (!motion && updateAvailable && h.button.button == SDL_BUTTON_LEFT && title->hitNotice(h.button.x, h.button.y)) { openUpdate(); continue; }
                    title->pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y, !motion && h.button.button == SDL_BUTTON_LEFT);
                    continue;
                }
                if (screen == Screen::Title && updateAvailable && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_u) { openUpdate(); continue; }
                if (screen == Screen::Server && serverScreen.editing() && (e.type == SDL_TEXTINPUT || e.type == SDL_KEYDOWN || e.type == SDL_KEYUP)) {
                    if (e.type == SDL_TEXTINPUT) serverScreen.typeText(e.text.text);
                    else if (e.type == SDL_KEYDOWN) {
                        const SDL_Keycode k = e.key.keysym.sym;
                        if (k == SDLK_BACKSPACE) serverScreen.backspace();
                        else if (k == SDLK_ESCAPE) serverScreen.cancelEdit();
                        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { if (serverScreen.submitEdit() == mvr::ServerScreen::Action::Use) useServer(serverScreen.chosen()); }
                        else if (k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) {
                            char* clip = SDL_GetClipboardText();
                            if (clip) { serverScreen.typeText(clip); SDL_free(clip); }
                        }
                    }
                    continue;
                }
                if (screen == Screen::PickIcon && e.type == SDL_KEYDOWN && !e.key.repeat) avatarPick.key(e.key.keysym.sym);  // E / D / Del on a slot (C1b)
                if (screen == Screen::Avatar && e.type == SDL_KEYDOWN) { handleAvatar(e); continue; }
                if (screen == Screen::Name && e.type == SDL_KEYDOWN) {  // typing; arrows still move the on-screen keyboard
                    const SDL_Keycode k = e.key.keysym.sym;
                    if ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_SPACE || k == SDLK_BACKSPACE ||
                        k == SDLK_MINUS || k == SDLK_PERIOD || k == SDLK_RETURN || k == SDLK_ESCAPE) {
                        namePrompt.typeKey(k, (SDL_GetModState() & KMOD_SHIFT) != 0);  // Enter / Esc finish on the next update
                        continue;
                    }
                }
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
                    if (sym == SDLK_q || sym == SDLK_PAGEUP) ui.prevTab = true;  // tabbed screens (Options, D1)
                    if (sym == SDLK_e || sym == SDLK_PAGEDOWN) ui.nextTab = true;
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
                                   screen == Screen::Credits || screen == Screen::Update || screen == Screen::StagePack || screen == Screen::Challenge ||
                                   screen == Screen::Planet || (screen == Screen::Summary && !viewer.playing()) ||
                                   ((screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar) && optionsReturn == Screen::Title) ||
                                   screen == Screen::Adventure || screen == Screen::Worlds || screen == Screen::Ask ||
                                   screen == Screen::PickIcon || screen == Screen::Name ||  // the demo keeps playing behind them
                                   (screen == Screen::Changelog && (changelogReturn == Screen::Title || optionsReturn == Screen::Title));
            if (!overTitle && viewer.demo()) {  // a real stage / the editor took the viewer over: drop the demo's held keys
                viewer.setDemo(false);
                viewer.releaseInput();
            }
            if (overTitle) tickAttract();
            if (mvr::update::Info found; updateChecker.poll(found)) {  // a newer version exists: say so on the title
                updateInfo = found;
                updateAvailable = true;
                title->setUpdateNotice("Update available: " + found.version + "  (U / tap)");
            }
            switch (screen) {
                case Screen::Title:
                    switch (title->update(in)) {
                        case mvr::TitleScreen::Action::NewGame:  // Classic Adventure (1.0 Beta 4): save slots over the Classic pack
                            endRun();
                            fromHub = false;
                            irisThrough([&] { offerTutorial([&] { openSlots(); }); });
                            break;
                        case mvr::TitleScreen::Action::StagePack: endRun(); irisThrough([&] { openPackPicker(); }); break;
                        case mvr::TitleScreen::Action::Challenge: endRun(); irisThrough([&] { openChallenge(); }); break;
                        case mvr::TitleScreen::Action::StageSelect:  // the "LEVELS" row
                            endRun();
                            irisThrough([&] { offerTutorial([&] { levelsHub->open(); screen = Screen::Levels; }); });
                            break;
                        case mvr::TitleScreen::Action::Options: openOptions(Screen::Title); break;
                        case mvr::TitleScreen::Action::Profile:  // the chip: Options > Profile (name, icon, flag)
                            openOptions(Screen::Title);
                            profileNav.enter(Screen::Title);  // Back returns to the title, not to Options
                            profileScreen.open();
                            screen = Screen::Profile;
                            break;
                        case mvr::TitleScreen::Action::Credits: credits.open(); screen = Screen::Credits; break;
                        case mvr::TitleScreen::Action::Editor:
                            fadeThrough([&] {
                                endRun();
                                fromHub = false;
                                editor->open();
                                screen = Screen::Editor;
                                if (!config.reduceMotion) {
                                    editor->setZoom(kEditorZoomFrom, false);
                                    editorZoomIn = kEditorZoomFrames;
                                }
                            });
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
                        case mvr::OptionsScreen::Action::TestOnline: openServerScreen(); break;  // the screen has the list, the address box and the test
                        case mvr::OptionsScreen::Action::Changed:
                            config = options.config;
                            saveConfig();
                            applyWindow();
                            audio.setVolumes(config.volumeBGM, config.volumeSE);
                            break;
                        case mvr::OptionsScreen::Action::Profile:
                            profileNav.enter(Screen::Options);
                            profileScreen.open();
                            screen = Screen::Profile;
                            break;
                        case mvr::OptionsScreen::Action::Controls:
                            controls.config = config;
                            controls.open();
                            screen = Screen::Controls;
                            break;
                        case mvr::OptionsScreen::Action::WhatsNew:
                            changelogScreen.open(mvr::ChangelogScreen::Mode::History, MVR_VERSION, changes);
                            changelogReturn = Screen::Options;
                            screen = Screen::Changelog;
                            break;
                        case mvr::OptionsScreen::Action::Tutorial:
                            if (optionsReturn == Screen::Title) startTutorial(nullptr);  // not from the pause menu (a stage is open)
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
                        case mvr::ProfileScreen::Action::PaintAvatar:  // the icon grid; "Paint my own" opens the painter
                            avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
                            screen = Screen::PickIcon;
                            break;
                        case mvr::ProfileScreen::Action::EditName:
                            namePrompt.open(mvr::profile::current().name, false);
                            screen = Screen::Name;
                            break;
                        case mvr::ProfileScreen::Action::Back:
                            if (profileNav.leave() == Screen::Title) {  // opened from the title's chip: back to the title
                                screen = Screen::Title;
                                title->showMenu();
                            } else {
                                options.config = config;
                                options.resume();
                                screen = Screen::Options;
                            }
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
                case Screen::Update:
                    switch (updateScreen.update(in)) {
                        case mvr::UpdateScreen::Action::OpenLink:
                            if (mvr::update::allowedUrl(updateScreen.link())) SDL_OpenURL(updateScreen.link().c_str());  // https, allow-listed hosts only
                            break;
                        case mvr::UpdateScreen::Action::TurnOff:
                            config.checkUpdates = false;
                            options.config.checkUpdates = false;
                            saveConfig();
                            updateAvailable = false;
                            title->setUpdateNotice("");
                            title->showMenu();
                            screen = Screen::Title;
                            break;
                        case mvr::UpdateScreen::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        default: break;
                    }
                    break;
                case Screen::Server:
                    if (mvr::ProbeResult probe; onlineProbe.poll(probe)) {
                        const std::string why = probe.ok ? std::string() : mvr::tlsProblemMessage(probe.detail);
                        serverScreen.setStatus(probe.ok ? "OK: the server answered in " + std::to_string(probe.ms) + " ms." : why.empty() ? probe.detail : why);
                        options.setOnlineStatus(probe.ok ? "OK " + std::to_string(probe.ms) + " ms" : probe.status ? "not ready" : "offline", probe.detail);
                    }
                    switch (serverScreen.update(in)) {
                        case mvr::ServerScreen::Action::Use: useServer(serverScreen.chosen()); break;
                        case mvr::ServerScreen::Action::Test:
                            if (onlineProbe.start(onlineCfg.onlineServer)) serverScreen.setStatus("Asking " + mvr::serverHost(onlineCfg.onlineServer) + " ...");
                            break;
                        case mvr::ServerScreen::Action::Back: screen = Screen::Options; break;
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
                    if (run == Run::Adventure) ++advFrames;
                    if (run == Run::Tutorial)  // tip boxes by Mario's column, main stage only (the pipe room has none)
                        tutTip = viewer.stage() == 0 ? tutTracker.update(tutScript, static_cast<int>(viewer.playerX()) / 16) : -1;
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
                            } else if (run == Run::Adventure && advSlot >= 0) {
                                // Autosave after each cleared course; the map's event reveals the paths it opens.
                                mvr::adventure::Slot& slot = saves.slot(advSlot);
                                mvr::adventure::clearCourse(slot, advPath, advCourse);
                                std::vector<std::string> opened;
                                bool castle = false;
                                if (int area = 0, node = 0; advCourse >= 0 &&
                                    worldMap.findCourse(advPath.courses[static_cast<size_t>(advCourse)].stem, area, node)) {
                                    const mvr::worldmap::Node& n = worldMap.areas[static_cast<size_t>(area)].nodes[static_cast<size_t>(node)];
                                    // A secret exit: the goal's NextStageName is not the course after this one (ours).
                                    const std::string natural = advCourse + 1 < static_cast<int>(advPath.courses.size())
                                                                    ? advPath.courses[static_cast<size_t>(advCourse) + 1].stem : std::string();
                                    const bool secret = n.secret && !viewer.clearedNext().empty() && viewer.clearedNext() != natural;
                                    slot.map.area = area;
                                    slot.map.node = n.id;
                                    opened = mvr::worldmap::clearNode(worldMap, area, n.id, secret ? "Secret" : "Normal", slot.map);
                                    castle = n.type == mvr::worldmap::NodeType::Castle;
                                }
                                saveAdventure(true);
                                const int next = advCourse + 1;
                                if (!worldMap.areas.empty() && next < static_cast<int>(advPath.courses.size())) {
                                    transition(Fx::FadeOut, 30, [&, opened, castle] {
                                        endRun();
                                        openAttract();
                                        openMap();
                                        mapScreen.reveal(opened);
                                        castlePrompt = castle;
                                        fx.start(Fx::FadeIn, 30);
                                    });
                                } else if (next >= static_cast<int>(advPath.courses.size())) {
                                    transition(Fx::FadeOut, 30, [&] {
                                        const mvr::adventure::Slot& s = saves.slot(advSlot);
                                        summary.open("ADVENTURE CLEAR!", {advPath.packName + " is cleared. Well done, " + s.name + "!",
                                                                          "Score " + std::to_string(s.score) + "   Lives " + std::to_string(s.lives),
                                                                          "Time " + mvr::adventure::formatPlayTime(s.playSeconds)});
                                        screen = Screen::Summary;
                                    });
                                } else {
                                    advCourse = next;
                                    const std::string path = advPath.courses[static_cast<size_t>(next)].path;
                                    transition(Fx::FadeOut, 20, [&, path] { openRunStage(path, true); });
                                }
                            } else if (run == Run::Tutorial) {
                                transition(Fx::FadeOut, 30, [&] {
                                    tutTip = -1;
                                    summary.open("TUTORIAL CLEAR!", {"You know the basics now.", "Walk, run, jump, stomp, blocks,",
                                                                     "power-ups, pipes and the flag.", "Have fun!"});
                                    screen = Screen::Summary;
                                });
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
                        } else if (run == Run::Adventure) {
                            // Game over: the slot keeps its course and score; lives back to the start, power-up gone (ours).
                            if (advSlot >= 0) {
                                mvr::adventure::Slot& s = saves.slot(advSlot);
                                s.lives = mvr::adventure::kStartLives;
                                s.big = false;
                                s.form = 0;
                                saveAdventure(false);
                            }
                            viewer.newGame();
                            runToPicker();
                        } else if (run == Run::Tutorial) {
                            viewer.newGame();
                            runToPicker();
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
                    if (editorZoomIn > 0) {  // the title -> editor zoom-in (ease-out)
                        --editorZoomIn;
                        const double t = 1.0 - static_cast<double>(editorZoomIn) / kEditorZoomFrames, e = 1.0 - (1.0 - t) * (1.0 - t);
                        editor->setZoom(static_cast<int>(std::lround(kEditorZoomFrom + (editor->comfortZoom() - kEditorZoomFrom) * e)), false);
                    }
                    if (!config.editorTipsShown && editor->editing()) {  // the first time the editor opens: its tips (ours)
                        config.editorTipsShown = true;
                        saveConfig();
                        editorTip = 0;
                    }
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
                case Screen::Map:
                    ++advFrames;
                    if (castlePrompt && !mapScreen.revealing()) {  // SMW: a save prompt after a castle
                        castlePrompt = false;
                        askOverMap = true;
                        askYesNo("Castle cleared! Save your game?", "Not now", "Yes, save", [&](bool yes) {
                            askOverMap = false;
                            if (yes) { saveAdventure(false); mvr::playSE(mvr::MenuSound::Confirm); }
                            screen = Screen::Map;
                        });
                        break;
                    }
                    switch (mapScreen.update(in)) {
                        case mvr::WorldMapScreen::Action::Play: {
                            const int i = advPath.indexOf(mapScreen.course());
                            if (i >= 0) playCourse(i);
                            break;
                        }
                        case mvr::WorldMapScreen::Action::Warp:
                            saveAdventure(false);
                            fadeThrough([&] { openMap(); });
                            break;
                        case mvr::WorldMapScreen::Action::ToadHouse: {  // ours: a free 1UP, once
                            mvr::adventure::Slot& s = saves.slot(advSlot);
                            s.lives = std::min(99, s.lives + 1);
                            mvr::worldmap::clearNode(worldMap, s.map.area, s.map.node, "Normal", s.map);
                            saveAdventure(false);
                            mapScreen.setHud({"MARIO", s.lives, s.coins, s.score});
                            mvr::playSE("1UP");
                            break;
                        }
                        case mvr::WorldMapScreen::Action::Save:
                            saveAdventure(false);
                            mvr::playSE(mvr::MenuSound::Confirm);
                            break;
                        case mvr::WorldMapScreen::Action::Quit:
                            saveAdventure(false);
                            openSlots();
                            break;
                        default: break;
                    }
                    break;
                case Screen::Adventure:
                    switch (slotScreen.update(in)) {
                        case mvr::AdventureSlotScreen::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        case mvr::AdventureSlotScreen::Action::Continue:
                            advSlot = slotScreen.slot();
                            advFrames = 0;
                            fadeThrough([&] { openMap(); });
                            break;
                        case mvr::AdventureSlotScreen::Action::NewGame:
                            advSlot = slotScreen.slot();
                            saves.slot(advSlot) = mvr::adventure::newSlot(mvr::profile::current(), advPath);
                            advFrames = 0;
                            saveAdventure(false);
                            fadeThrough([&] { openMap(); });
                            break;
                        case mvr::AdventureSlotScreen::Action::Worlds:
                            advSlot = slotScreen.slot();
                            worldScreen.open(saves.slot(advSlot), advPath);
                            screen = Screen::Worlds;
                            break;
                        case mvr::AdventureSlotScreen::Action::Delete: {
                            const int i = slotScreen.slot();
                            askYesNo("Delete save " + std::to_string(i + 1) + " (" + saves.slot(i).name + ")? It can't be undone.",
                                     "No, keep it", "Yes, delete it", [&, i](bool yes) {
                                         if (yes && !saves.erase(i)) SDL_Log("Could not save %s", saves.file().c_str());
                                         slotScreen.open(saves, advPath, i);
                                         screen = Screen::Adventure;
                                     });
                            break;
                        }
                        default: break;
                    }
                    break;
                case Screen::Worlds:
                    switch (worldScreen.update(in)) {
                        case mvr::WorldSelectScreen::Action::Back: slotScreen.open(saves, advPath, advSlot); screen = Screen::Adventure; break;
                        case mvr::WorldSelectScreen::Action::Play: {
                            // Onto the map at the chosen world's island (its start); without a map, play its course.
                            int area = 0, node = 0;
                            const int c = worldScreen.course();
                            if (advSlot >= 0 && c >= 0 && c < static_cast<int>(advPath.courses.size()) &&
                                worldMap.findCourse(advPath.courses[static_cast<size_t>(c)].stem, area, node)) {
                                mvr::adventure::Slot& s = saves.slot(advSlot);
                                s.map.area = area;
                                s.map.node = worldMap.areas[static_cast<size_t>(area)].nodes[static_cast<size_t>(node)].id;
                                fadeThrough([&] { openMap(); });
                            } else {
                                playCourse(c);
                            }
                            break;
                        }
                        default: break;
                    }
                    break;
                case Screen::Changelog:
                    if (changelogScreen.update(in) == mvr::ChangelogScreen::Action::Done) {
                        if (changelogReturn == Screen::Options) { options.resume(); screen = Screen::Options; }
                        else if (changelogScreen.mode() == mvr::ChangelogScreen::Mode::Welcome) {  // first launch: name, then icon
                            firstRunSetup = true;
                            namePrompt.open(mvr::profile::current().name, true);
                            screen = Screen::Name;
                        } else screen = Screen::Title;
                    }
                    break;
                case Screen::Name:
                    if (const auto a = namePrompt.update(in); a != mvr::NamePromptScreen::Action::None) {
                        if (a == mvr::NamePromptScreen::Action::Done && !namePrompt.name().empty()) {
                            mvr::profile::Profile p = mvr::profile::current();
                            p.name = mvr::profile::cleanName(namePrompt.name());
                            mvr::profile::setCurrent(p);
                            saveConfig();
                        }
                        if (firstRunSetup) {
                            avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
                            screen = Screen::PickIcon;
                        } else {
                            profileScreen.open();
                            screen = Screen::Profile;
                        }
                    }
                    break;
                case Screen::PickIcon:
                    switch (const auto act = avatarPick.update(in); act) {
                        case mvr::AvatarPickScreen::Action::Pick: {
                            mvr::profile::Profile p = mvr::profile::current();
                            p.avatar = avatarPick.picked();
                            p.activeSlot = -1;  // a built-in icon, not one of the slots
                            mvr::profile::setCurrent(p);
                            saveConfig();
                            if (firstRunSetup) { firstRunSetup = false; screen = Screen::Title; }
                            else { profileScreen.open(); screen = Screen::Profile; }
                            break;
                        }
                        case mvr::AvatarPickScreen::Action::PickSlot: {  // C1b: a saved avatar becomes the current one
                            mvr::profile::Profile p = mvr::profile::current();
                            mvr::profile::useSlot(p, avatarPick.slot());
                            mvr::profile::setCurrent(p);
                            saveConfig();
                            if (firstRunSetup) { firstRunSetup = false; screen = Screen::Title; }
                            else { profileScreen.open(); screen = Screen::Profile; }
                            break;
                        }
                        case mvr::AvatarPickScreen::Action::Paint: firstRunSetup = false; openPaint(-1); break;
                        case mvr::AvatarPickScreen::Action::EditSlot: openPaint(avatarPick.slot()); break;
                        case mvr::AvatarPickScreen::Action::DuplicateSlot:
                        case mvr::AvatarPickScreen::Action::DeleteSlot: {
                            mvr::profile::Profile p = mvr::profile::current();
                            if (avatarPick.slot() >= 0) {
                                if (act == mvr::AvatarPickScreen::Action::DuplicateSlot) mvr::profile::duplicateSlot(p, avatarPick.slot());
                                else mvr::profile::deleteSlot(p, avatarPick.slot());
                            }
                            mvr::profile::setCurrent(p);
                            saveConfig();
                            avatarPick.setSlots(mvr::profile::current().slots, mvr::profile::current().activeSlot);
                            break;
                        }
                        case mvr::AvatarPickScreen::Action::Back:
                            if (firstRunSetup) { firstRunSetup = false; screen = Screen::Title; }
                            else { profileScreen.open(); screen = Screen::Profile; }
                            break;
                        default: break;
                    }
                    break;
                case Screen::Ask:
                    if (const auto a = ask.update(in); a != mvr::ConfirmDialog::Action::None) {
                        auto then = std::move(askThen);
                        askThen = nullptr;
                        if (then) then(a == mvr::ConfirmDialog::Action::Yes);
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
                case Screen::Server: menu = &serverScreen; break;
                case Screen::Update: menu = &updateScreen; break;
                case Screen::Intro: menu = &intro; break;
                case Screen::Pause: menu = &pause; break;
                case Screen::Confirm: menu = &confirm; break;
                case Screen::Result: menu = &result; break;
                case Screen::StagePack: menu = &packScreen; break;
                case Screen::Challenge: menu = &challengeScreen; break;
                case Screen::Planet: menu = &planetScreen; break;
                case Screen::Summary: menu = &summary; break;
                case Screen::Adventure: menu = &slotScreen; break;
                case Screen::Worlds: menu = &worldScreen; break;
                case Screen::Changelog: menu = &changelogScreen; break;
                case Screen::Ask: menu = &ask; break;
                case Screen::Map: menu = &mapScreen; break;
                case Screen::PickIcon: menu = &avatarPick; break;
                case Screen::Name: menu = &namePrompt; break;
                default: break;
            }
            if (menu && !menu->sound().empty()) mvr::playSE(menu->sound());
            // Menu music (the play state picks its own in LevelViewer::updateMusic). Names confirmed from the v7.8
            // states: GameStateTitle "Title", GameStateWorldStage "StageList", GameStateCredits "CreditsMenu",
            // GameStateGameOver "GameOver". The stage intro card is silent (inferred).
            const bool inOptions = screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar ||
                                   (screen == Screen::Changelog && changelogReturn == Screen::Options);
            if (screen == Screen::Title || screen == Screen::Update || (screen == Screen::Ask && !askOverMap) || (screen == Screen::Changelog && changelogReturn == Screen::Title) ||
                (inOptions && optionsReturn == Screen::Title))
                audio.playBGM(mvr::TitleScreen::kBgm);
            else if (screen == Screen::StageSelect || screen == Screen::Levels || screen == Screen::StagePack || screen == Screen::Adventure ||
                     screen == Screen::Worlds || screen == Screen::Map || (screen == Screen::Ask && askOverMap))
                audio.playBGM(mvr::LevelsHub::kBgm);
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
            {  // the UI motion clock (engine/ui/Anim.h): once per drawn frame, frame-rate independent
                static uint64_t lastCount = SDL_GetPerformanceCounter();
                const uint64_t count = SDL_GetPerformanceCounter();
                mvr::anim::tick(static_cast<float>(static_cast<double>(count - lastCount) / SDL_GetPerformanceFrequency()));
                lastCount = count;
            }
#ifdef __3DS__
            mvr::n3ds::mark(0);
#endif
            if ((screen == Screen::Levels || (screen == Screen::Editor && editor->picking())) && thumbs->busy()) {  // one level picture per frame, before the world pass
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
                screen == Screen::StagePack || screen == Screen::Challenge || screen == Screen::Planet || screen == Screen::Adventure ||
                screen == Screen::Worlds || screen == Screen::Changelog || screen == Screen::Ask)
                attractFx.draw(r, mvr::screenLayout().worldW, mvr::screenLayout().worldH);  // attract loop fade (world only)
            window.endWorld();
#ifdef __3DS__
            mvr::n3ds::mark(1);
#endif

            window.beginUi();
            const int uw = mvr::screenLayout().uiW, uh = mvr::screenLayout().uiH;
            auto menuArea = [&](auto&& draw) {
                window.beginMenuArea();
                draw();
                window.endMenuArea();
            };
            if (screen == Screen::StageSelect || screen == Screen::Credits || screen == Screen::Controls || screen == Screen::Confirm || screen == Screen::Ask ||
                screen == Screen::Server || screen == Screen::Update || screen == Screen::Changelog)
                mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent);  // D13 kit screens: the accent follows the stage behind
            switch (screen) {
                case Screen::Title:
                    if (avatarFaceOf != config.character) {  // the default face follows Options > Character
                        avatarFaceOf = config.character;
                        avatarFace = mvr::profile::characterFace(avatarDirs, config.character);
                        profileScreen.setFallbackAvatar(avatarFace);
                        slotScreen.setFallbackAvatar(avatarFace);
                    }
                    title->setProfile(mvr::profile::current().name, mvr::profile::shownAvatar(mvr::profile::current().avatar, avatarFace),
                                      mvr::profile::current().flag, mvr::profile::current().avatarBg);
                    mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent);  // the accent follows the stage behind
                    title->draw(r, skin);  // D2: the kit home screen over the whole UI canvas (top bar, tiles, footer)
                    break;
                case Screen::StageSelect: stageSelect.draw(r, skin); break;  // D13: the kit windows draw their own scrim
                case Screen::Levels:
                    levelsHub->drawBackground(r, skin, uw, uh);
                    menuArea([&] { levelsHub->draw(r, skin); });
                    break;
                case Screen::Credits: credits.draw(r, skin); break;
                case Screen::Server: serverScreen.draw(r, skin); break;
                case Screen::Update: updateScreen.draw(r, skin); break;
                case Screen::Options:  // the kit window over the live game (D1); it draws its own 35% scrim
                    mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent);
                    if (mvr::Window::hasBottomScreen()) {  // New 3DS (D17): the real game + HUD + the row's card up here
                        viewer.renderHudPreview(uw);
                        options.drawTopInfo(r, skin);
                    } else {
                        options.draw(r, skin);
                    }
                    break;
                case Screen::Controls:
                    controls.draw(r, skin);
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
                case Screen::Play:
                    if (!mvr::Window::hasBottomScreen()) viewer.renderHud();  // 3DS: on the bottom screen
                    if (run == Run::Tutorial && tutTip >= 0 && tutTip < static_cast<int>(tutScript.tips.size())) {
                        const mvr::tutorial::Tip& tip = tutScript.tips[static_cast<size_t>(tutTip)];
                        const std::string text = mvr::tutorial::fillKeys(tip.text, [&](const std::string& a) {
                            for (int i = 0; i < mvr::GameConfig::kActionCount; ++i)
                                if (a == mvr::GameConfig::actionName(i)) return std::string(SDL_GetKeyName(config.keys[static_cast<size_t>(i)]));
                            return std::string();
                        });
                        menuArea([&] { mvr::drawTipBox(r, skin, tip.title, text, "Tutorial " + std::to_string(tutTip + 1) + "/" + std::to_string(tutScript.tips.size()), 34); });
                    }
                    break;
                case Screen::Editor:
                    editor->renderUi();
                    if (editorTip >= 0 && editorTip < static_cast<int>(mvr::tutorial::editorTips().size())) {  // first-time tips (ours)
                        const auto& tip = mvr::tutorial::editorTips()[static_cast<size_t>(editorTip)];
                        menuArea([&] {
                            mvr::drawTipBox(r, skin, tip.title, tip.text, "Tip " + std::to_string(editorTip + 1) + "/" +
                                            std::to_string(mvr::tutorial::editorTips().size()) + "   any key: next   Esc: skip", 70);
                        });
                    }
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
                case Screen::Pause: if (!mvr::Window::hasBottomScreen()) viewer.renderHud(); menuArea([&] { pause.draw(r, skin); }); break;
                case Screen::Confirm:
                    if (!mvr::Window::hasBottomScreen()) viewer.renderHud();
                    menuArea([&] { pause.draw(r, skin); });
                    confirm.draw(r, skin);
                    break;
                case Screen::Result: menuArea([&] { result.draw(r, skin, hud); }); break;
                case Screen::StagePack: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); packScreen.draw(r, skin); break;  // D13: kit screen
                case Screen::Challenge: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); challengeScreen.draw(r, skin); break;  // D13: kit screen
                case Screen::Planet: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); planetScreen.draw(r, skin); break;  // D13: kit screen
                case Screen::Summary: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); summary.draw(r, skin); break;  // D13: kit screen
                case Screen::Adventure: skin.dim(r, uw, uh); menuArea([&] { slotScreen.draw(r, skin); }); break;
                case Screen::Worlds: skin.dim(r, uw, uh); menuArea([&] { worldScreen.draw(r, skin); }); break;
                case Screen::Changelog: changelogScreen.draw(r, skin); break;
                case Screen::Ask:
                    if (askOverMap) {
                        mapScreen.drawSea(r, uw, uh, mvr::screenLayout().menuX, mvr::screenLayout().menuY);
                        menuArea([&] { mapScreen.draw(r, skin); });
                    }
                    ask.draw(r, skin);
                    break;
                case Screen::PickIcon: skin.dim(r, uw, uh); menuArea([&] { avatarPick.draw(r, skin); }); break;
                case Screen::Name: skin.dim(r, uw, uh); menuArea([&] { namePrompt.draw(r, skin); }); break;
                case Screen::Map:
                    mapScreen.drawSea(r, uw, uh, mvr::screenLayout().menuX, mvr::screenLayout().menuY);  // the sea on wide screens
                    menuArea([&] { mapScreen.draw(r, skin); });
                    break;
            }
            fx.draw(r, uw, uh);  // transitions cover the whole canvas, menus included
            if(workshop.active()){mvr::kit::setStyle(viewer.styleName(),0,config.uiAccent);workshop.draw(r,skin);}  // D13: kit screen
            if (kitDemo.active()) kitDemo.draw(r, skin);
            if (statsScreen.active()) {
                mvr::kit::setStyle(profileStyle.empty() ? viewer.styleName() : profileStyle, 0, config.uiAccent);
                if (mvr::Window::hasBottomScreen()) statsScreen.drawTop(r, skin);  // 3DS: the bottom screen is drawn below
                else statsScreen.draw(r, skin);
            }
            if (screen != Screen::Play && mvr::stats::takeDirty()) saveConfig();  // the counters are saved between stages (D3)
            window.endUi();
#ifdef __3DS__
            mvr::n3ds::mark(2);
#endif
            if (screen != Screen::Editor && !mvr::Window::hasBottomScreen()) {  // touch overlay, on the window's pixels (endUi reset the scale)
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
#ifdef __3DS__
            {  // 3DS bottom screen (ours): the HUD (the console has real buttons); in the editor a touch copy of the top screen at 80%
                const bool inPlay = screen == Screen::Play || screen == Screen::Pause || screen == Screen::Confirm;
                mvr::n3ds::frameTick(inPlay ? viewer.currentFile() + " " + viewer.styleName() + "/" + viewer.themeName() : std::string());
                SDL_N3DS_SetStereo(config.stereo3d, config.stereoDepth / 5.0f);  // Options > 3D effect / 3D depth
                window.beginBottom();
                SDL_SetRenderDrawColor(r, 20, 24, 48, 255);
                SDL_RenderClear(r);
                mvr::ScreenLayout& lay = mvr::screenLayout();
                const mvr::ScreenLayout saved = lay;
                if (screen == Screen::Editor) {
                    const float k = mvr::n3ds::kMirrorScale;
                    SDL_RenderSetScale(r, k, k);
                    SDL_Rect top{0, 0, 400, 240};
                    SDL_RenderSetViewport(r, &top);
                    SDL_Rect dst{lay.worldX, lay.worldY, lay.screenW, lay.screenH};
                    SDL_RenderCopy(r, window.worldTarget(), nullptr, &dst);
                    editor->renderUi();
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_RenderSetScale(r, 1, 1);
                    skin.text(r, "STYLUS = MOUSE  (TOUCH THE PICTURE)", 8, mvr::n3ds::kMirrorH + 8);
                } else if (screen == Screen::Options) {  // D17: the Options panel on the touch screen
                    options.setBottomScreen(320, 240);
                    options.draw(r, skin);
                } else if (statsScreen.active()) {  // D3 / D17: the tappable card grid and Back
                    lay.uiW = 320, lay.uiH = 240, lay.uiScale = 1;
                    statsScreen.drawBottom(r, skin);
                    lay = saved;
                } else if (inPlay) {
                    lay.uiW = 320, lay.uiH = 220, lay.uiScale = 1;
                    viewer.renderHud();
                    lay = saved;
                } else {
                    skin.text(r, "MULTIVERSE REVIVAL", 160 - 18 * 4, 108);
                }
                skin.text(r, mvr::n3ds::statsLine(), 2, 226);
                window.endBottom();
                SDL_RenderFlush(r);
                mvr::n3ds::mark(3);
            }
#endif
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
    mvr::kit::shutdown();  // and the UI kit's font / icon textures
    menuTex.reset();
    viewerPtr.reset();
    audio.shutdown();
    IMG_Quit();
    window.close();
    return 0;
}
