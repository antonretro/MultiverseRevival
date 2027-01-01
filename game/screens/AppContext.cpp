// AppContext: what main() used to own, and the shared helpers that were its lambdas (D1b, docs/screens_refactor.md).
#include "game/editor/BotSwitch.h"
#include <SDL.h>
#include <SDL_image.h>
#include "engine/ui/Loading.h"
#include "game/ui/PackProgress.h"
#include "engine/assets/StyleCatalog.h"
#include "game/packs/LevelNeeds.h"
#include "engine/assets/LevelFormat.h"
#include "engine/platform/Relaunch.h"
#include "game/abilities/AbilityCards.h"
#include <algorithm>
#include <thread>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <new>
#include <filesystem>
#include <functional>
#include <memory>
#include <random>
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
#include "engine/ui/Lang.h"
#include "engine/platform/OpenLink.h"
#include "game/player/Costume.h"
#include "engine/platform/FileDialog.h"
#include "game/levels/ImportOld.h"
#include "game/levels/LevelLibrary.h"
#include "game/states/KitDemo.h"
#include "game/ui/OptionsPreview.h"
#include "game/states/StatsScreen.h"
#include "game/states/NavReturn.h"
#include "game/profile/Stats.h"
#include "game/editor/Editor.h"
#include "game/levels/LevelThumbnails.h"
#include "game/levels/PlayModes.h"
#include "game/levels/WorldLabel.h"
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
#include "game/levels/NeoarcStageService.h"
#include "game/levels/ServerList.h"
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
#include "game/screens/Screens.h"  // ThemePacks::startList (the editor's "Get more styles...")
#include "game/ui/TitleLogos.h"
#include "game/levels/Adventure.h"
#include "game/levels/Tutorial.h"
#include "game/states/AdventureScreens.h"
#include "game/states/WorldMapScreen.h"
#include "game/states/AvatarScreens.h"
#include "game/ui/Changelog.h"
#include "game/ui/Hud.h"
#include "game/ui/SceneTransition.h"
#include "app/Version.h"
#include "game/screens/BugReport.h"
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#include "platform/3ds/N3dsSystem.h"
#endif
#ifdef MVR_HAVE_BUILD_H
#include "mvr_build.h"  // MVR_BUILD, written by CMake from git
#endif
#include "game/screens/AppContext.h"
#include "game/packs/PackDownload.h"
#include "game/packs/PackMount.h"
#include "game/packs/PackHandoff.h"
#include "game/packs/WelcomeBack.h"
#include "game/player/Character.h"
#include "game/screens/Boot.h"

namespace mvr {

namespace fs = std::filesystem;

namespace {
std::unique_ptr<TextureCache> makeMenuTextures(SDL_Renderer* r, const std::string& spriteDir) {
    auto tex = std::make_unique<TextureCache>(r);
    tex->setSearchPaths({spriteDir});
    tex->setHd(true);  // load @2x partners where a menu sheet has one: only drawUiPicture(hd = true) uses them (an HD style's intro art), the rest stays 1x
    return tex;
}

// b6-loadfix (Anthony: "the game just crashed", no Windows error report): an uncaught C++ exception (std::bad_alloc when the
// PC runs out of memory) ends a MinGW program through std::terminate -> abort, which Windows does not report. Now it leaves a
// line in crash_log.txt next to config.json and, on a desktop, a message box saying what happened, before it ends.
#ifndef __WII__
// Everything the handler needs is set up front in fixed buffers: it may run after std::bad_alloc, so it allocates nothing
// (no std::string, no concatenation); the log line is written first, the message box (which may allocate inside SDL) last.
char g_crashLog[1024] = "";
bool g_crashBox = false;
[[noreturn]] void crashNote() {
    const char* what = "unknown error";
    bool oom = false;
    if (std::exception_ptr e = std::current_exception()) {
        try {
            std::rethrow_exception(e);
        } catch (const std::bad_alloc&) {
            what = "out of memory (std::bad_alloc)";
            oom = true;
        } catch (const std::exception& ex) {
            what = ex.what();
        } catch (...) {
        }
    }
    const std::time_t now = std::time(nullptr);
    std::tm tmv{};
    char when[32] = "?";
#ifdef _WIN32
    if (localtime_s(&tmv, &now) == 0) std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tmv);
#else
    if (localtime_r(&now, &tmv)) std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tmv);
#endif
    if (g_crashLog[0])
        if (FILE* f = std::fopen(g_crashLog, "a")) {
            std::fprintf(f, "%s build %s: the game stopped: %s\n", when, MVR_VERSION, what);
            std::fclose(f);
        }
    std::fprintf(stderr, "Fatal: %s\n", what);
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__) && !defined(__ANDROID__)
    if (g_crashBox) {
        static char msg[768];
        if (oom)
            std::snprintf(msg, sizeof msg, "Multiverse Revival ran out of memory and has to close.\n\nClose other programs and start it again.");
        else
            std::snprintf(msg, sizeof msg, "Multiverse Revival hit an error and has to close:\n\n%s", what);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Multiverse Revival", msg, nullptr);
    }
#endif
    std::abort();
}
#endif

void installCrashNote(const std::string& logPath, bool messageBox) {
#ifndef __WII__  // the Wii has its own terminate hook (platform/wii/WiiDebug.h)
    std::snprintf(g_crashLog, sizeof g_crashLog, "%s", logPath.size() < sizeof g_crashLog ? logPath.c_str() : "crash_log.txt");
    g_crashBox = messageBox;
    std::set_terminate(crashNote);
#else
    (void)logPath; (void)messageBox;
#endif
}
}  // namespace

// The old boot steps of main(), in order (boot.frame(50 ... 100) at the same points).
AppContext::AppContext(LaunchArgs launch, Window& w, LevelViewer& v, BootScreen& b)
    : args(std::move(launch)), window(w), viewer(v), boot(b),
      // Menus use the primary folder's shared sprites. The title logo comes from the first folder whose Etc sheet is the
      // three-part release logo (a 2019 package), else the primary one (Demo 2.1's single-frame logo).
      spriteDir((fs::path(args.dataDirs.front()) / "Resources" / "Sprite").string()),
      menuTex(makeMenuTextures(window.renderer(), spriteDir)),
      skin(UiSkin::load(*menuTex, spriteDir)),
      workshop(viewer, args.dataDirs) {
    statsScreen.load(spriteDir);
    if (args.profileLayout == "single") statsScreen.setLayout(mvr::StatsScreen::Layout::Single);
    else if (args.profileLayout == "portrait") statsScreen.setLayout(mvr::StatsScreen::Layout::Portrait);
    else if (args.profileLayout == "top") statsScreen.setLayout(mvr::StatsScreen::Layout::Top);
    else if (args.profileLayout == "bottom") statsScreen.setLayout(mvr::StatsScreen::Layout::Bottom);
    hud = mvr::Hud::load(spriteDir);
    boot.frame(50);
    title = std::make_unique<mvr::TitleScreen>();
    title->load(spriteDir);
    for (size_t i = 1; i < args.dataDirs.size() && !title->releaseLogo(); ++i) {
        const fs::path logoDir = fs::path(args.dataDirs[i]) / "Resources" / "Sprite";
        if (mvr::vfs::exists(logoDir / "Etc.sprite")) title->load(spriteDir, logoDir.string());
    }
    if (!title->releaseLogo()) title->load(spriteDir);
    // Our title logos (Options > Logo, game/ui/TitleLogos.h: TitleLogo.png = Revival, TitleLogoClassic.png ...) and the
    // Editor card (EditorCard.png) replace the sheet logo / drawn card. First found wins: next to the exe (an override),
    // then Ours next to the exe (packed releases), ../data/ours (build\), data/ours, then any data folder named "ours".
    // The logo itself is picked in applyLogo(), once config.json is read.
    {
        logoDirs = mvr::titlelogo::pictureDirs(args.dataDirs);
        { std::vector<std::string> sd; for (const fs::path& d : logoDirs) sd.push_back(d.generic_string()); statsScreen.setArtDirs(sd); }  // D3: Profile/stat_*.png
        bool card = false;
        // Prefer complete sets so an old loose EditorCard from a previous release cannot mask the new art.
        for (const fs::path& d : logoDirs)
            if (!card && vfs::exists(d / "MenuCards.png")) card = title->loadEditorCard((d / "EditorCard.png").string());
        for (const fs::path& d : logoDirs)
            if (!card) card = title->loadEditorCard((d / "EditorCard.png").string());
    }
    mvr::bugreport::installLogRing();  // the last 200 log lines for Report a bug (game/screens/BugReport.h)
#ifdef MVR_BUILD
    title->setVersion("Revival " MVR_VERSION MVR_PRERELEASE " (build " MVR_BUILD ")");
#else
    title->setVersion("Revival " MVR_VERSION MVR_PRERELEASE);
#endif
    // The editor saves into MyLevels next to the exe (never over the original files); those levels join the list.
    // Writable files go to vfs::userDir(): the exe's folder, or %APPDATA%\MultiverseRevival when that is read-only.
    saveDir = "MyLevels";
    if (const std::string user = mvr::vfs::userDir(); !user.empty()) saveDir = (fs::path(user) / "MyLevels").string();
    { std::error_code ec; fs::create_directories(saveDir, ec); }
    if (fs::exists(saveDir)) {
        std::vector<std::string> mine;  // .mmr too; a legacy file with an .mmr of the same name is its old copy (#122)
        for (const auto& f : fs::directory_iterator(saveDir))
            if (mvr::levelfile::isLevelPath(f.path())) mine.push_back(f.path().string());
        mvr::levelfile::dropLegacyTwins(mine, [](const std::string& s) { return fs::path(s); });
        for (const std::string& f : mine) viewer.addLevelFile(f);
    }
    boot.frame(60);
    editor = std::make_unique<mvr::Editor>(window.renderer(), viewer, skin, saveDir);
    // Editor size (Beta 6.5 #1): one number, GameConfig "EditorScalePercent", shared by Options > Editor size and the editor's buttons.
    // The old Small / Medium / Large carry-over runs after config.load() below: saved here it wrote a default config over
    // the player's settings (HUD style, device key, profile...) on the first run after Beta 6 (N-4).
    editor->setEditorSizeHooks([this] { return config.editorScalePercent; },
                               [this](int pct) {
                                   config.editorScalePercent = pct;
                                   if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
                               });
    editor->setCharacterHooks([this] { return config.character; },
                              [this](const std::string& name) {  // the START marker's Character row = Options > Character
                                  config.character = name;
                                  viewer.setCharacter(name);
                                  if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
                              });
    boot.frame(70);
    // LEVELS hub (title menu): MyLevels, every game level by pack, and online levels (OnlineStageService).
    // ONLINE tab: the level server named in config.json ("OnlineServer"). Not live yet, so it shows "server offline".
    onlineCfgPath = mvr::vfs::userDir().empty() ? std::string("config.json") : mvr::vfs::userDir() + "config.json";
    // No settings file before this run = the first launch (the welcome screen). Checked here: the device key below saves one.
    hadConfig = fs::exists(onlineCfgPath);
    onlineCfg.load(onlineCfgPath);
    if (onlineCfg.deviceKey.size() < 16) {  // first run: a random id for this install (likes and reports count once per install)
        std::random_device rd;
        std::string key;
        for (int i = 0; i < 32; ++i) key += "0123456789abcdef"[rd() % 16];
        onlineCfg.deviceKey = key;
        onlineCfg.save(onlineCfgPath);
    }
    // Test hook: MVR_ONLINE_SERVER=<url> points the Revival list at another address (e.g. a dead one, to see the Discord fallback).
    const char* testUrl = std::getenv("MVR_ONLINE_SERVER");
    onlineService = std::make_shared<mvr::OnlineStageService>(testUrl && *testUrl ? std::string(testUrl) : onlineCfg.onlineServer, onlineCfg.deviceKey, 4000, (fs::path(saveDir) / ".online-pictures").string());
    levelsHub = std::make_unique<mvr::LevelsHub>(saveDir, args.dataDirs, onlineService);
    mvr::setFileDialogBackgroundHook([this] { enterBackground(); });  // Android's file picker: save as when leaving the game
    onlineStore = std::make_shared<mvr::OnlineLevelStore>((fs::path(saveDir) / ".online.json").string());
    levelsHub->setOnlineStore(onlineStore);
    // neoarc's server (docs/neoarc_server.md): ONLINE's second source, read-only; address from servers.json "NeoarcServer".
    neoarcService = std::make_shared<mvr::NeoarcStageService>(mvr::loadNeoarcServer(mvr::changelog::searchDirs(), mvr::vfs::userDir()),
                                                              (fs::path(saveDir) / ".neoarc").string());
    levelsHub->setNeoarcService(neoarcService);
    uploader = std::make_unique<mvr::OnlineUploader>(onlineService, onlineStore);
    {
        std::vector<std::string> spriteDirs;
        for (const std::string& d : args.dataDirs) spriteDirs.push_back((fs::path(d) / "Resources" / "Sprite").string());
        levelsHub->loadArt(window.renderer(), spriteDirs);
    }
    // Level pictures for the hub: made lazily by a viewer of their own (created on first use), cached as PNGs in
    // MyLevels/.thumbs.
    thumbs = std::make_unique<mvr::LevelThumbnails>(window.renderer(), (fs::path(saveDir) / ".thumbs").string());
    levelsHub->setThumbnails(thumbs.get());
    neoThumbs = std::make_unique<mvr::LevelThumbnails>(window.renderer(), (fs::path(saveDir) / ".neoarc" / "generated").string());
    levelsHub->setNeoarcThumbnails(neoThumbs.get());
    editor->setThumbnails(thumbs.get());  // the Open list's detail pane shows level pictures too
    // File > Upload level online: the picture is the hub's card picture for the same file, if it has been made.
    editor->setMorePacksHook([this] {  // the style picker's "Get more styles...": Theme Packs, Back returns to the editor
        static_cast<mvr::screens::ThemePacks*>(screens.get(ScreenId::ThemePacks))->startList();
        packsReturn = ScreenId::Editor;
        packsRestartAtOpen = packsNeedRestart;
        screen = ScreenId::ThemePacks;
    });
    // The style picker's "Not installed" group (review item a): every style the cached signed list offers whose folder this
    // copy lacks (SMB -> MarioCore), with the whole download's size. No list cached yet = no group (nothing is fetched here).
    editor->setNotInstalledHooks(
        [this] {
            std::vector<mvr::Editor::MissingStyle> out;
            const std::vector<fs::path> dirs = mvr::packs::themePacksDirs();
            mvr::packs::PackList list;
            if (dirs.empty() || !mvr::packs::cachedPackList(dirs.front() / ".list", list)) return out;
            const fs::path icons = dirs.front() / ".list" / "icons";  // Theme Packs' picture cache (<id>-<version>.png)
            for (const mvr::packs::ListEntry& e : list.packs) {
                if (e.kind != "style" && e.kind != "core") continue;
                // Installed this run but its style not readable yet (a data folder the next start reads): still listed,
                // as "Installed - restart to use" (review), so it never vanishes from both groups.
                const bool installed = missingPacks({e.id}).empty();
                const std::vector<std::string> styles = e.styles.empty() ? std::vector<std::string>{e.id} : e.styles;
                for (const std::string& st : styles) {
                    if (!mvr::StyleCatalog::styleFolders(args.dataDirs, st).empty()) continue;
                    if (std::any_of(out.begin(), out.end(), [&](const mvr::Editor::MissingStyle& m) { return m.style == st; })) continue;
                    mvr::Editor::MissingStyle m;
                    m.style = st;
                    m.packId = e.id;
                    m.restart = installed;
                    if (const uint64_t bytes = installed ? 0 : packDownloadBytes(list, {e.id})) m.size = mvr::packs::sizeText(bytes);
                    // The pack's own title for a one-style pack ("Creeper's NSMBU"); a core pack's style by its name
                    // (MarioCore -> "Super Mario Bros.", not "Mario Core (shared sounds...)").
                    m.title = styles.size() == 1 && e.kind == "style" && !e.name.empty() ? e.name : mvr::StyleCatalog::displayName(st);
                    std::error_code ec;
                    if (const fs::path ic = icons / (e.id + "-" + e.version + ".png"); fs::is_regular_file(ic, ec)) m.iconPath = ic.string();
                    out.push_back(std::move(m));
                }
            }
            std::sort(out.begin(), out.end(), [](const mvr::Editor::MissingStyle& a, const mvr::Editor::MissingStyle& b) { return a.title < b.title; });
            return out;
        },
        [this](const std::string& packId) {  // the player pressed Download: the pack and its requires (PackFetch order)
            if (packFetch.start({packId})) {
                editor->showMessage("Downloading... a message says when it is ready.");
                return true;
            }
            editor->showMessage("Another download is running. Try again when it is done.");
            return false;
        });
    editor->setUploadHook([this, saveDir = saveDir](const std::string& levelKey, const std::string& code) {
        const std::string path = (fs::path(saveDir) / levelKey).string();
        uploader->start(levelKey, code, thumbs ? thumbs->cachePath(mvr::levelInfoFor(path, mvr::LevelSource::Mine, "")) : std::string());
    });
    profileScreen.load(spriteDir);
    profileScreen.setStats(&statsScreen);
    profileScreen.setDataDirs(args.dataDirs);
    // Avatars that are never blank (ours): the character's face when none is painted, and ready-made picks on the profile
    // screen, made from the loaded sprites (game/profile/AvatarPresets.h).
    for (const std::string& d : args.dataDirs) avatarDirs.push_back((fs::path(d) / "Resources" / "Sprite").string());
    for (auto& p : mvr::profile::avatarPresets(avatarDirs)) avatarIcons.emplace_back(p.name, p.bitmap);
    profileScreen.setAvatarPresets(avatarIcons);
    {
        // Message stamps 9-36 are our profile icons (Beta 7): their pictures, by name.
        std::vector<std::pair<std::string, mvr::pixelart::Bitmap>> pics;
        for (auto& p : mvr::profile::profileIcons(avatarDirs)) pics.emplace_back(p.name, p.bitmap);
        socialScreen.setStampPictures(std::move(pics));
    }
    if (onlineCfg.checkUpdates) updateChecker.start(onlineCfg.onlineServer, MVR_VERSION);
    intro.load(spriteDir); { SpriteSheet cards; if (mvr::abilities::loadImprovedSheet(args.dataDirs, cards)) intro.setCards(std::move(cards)); }  // improved Demo ability cartridges in every mode
    changes = mvr::changelog::load(mvr::changelog::searchDirs());
    // Settings: config.json next to the exe (Demo 2.1 field names, see game/states/GameConfig.h).
    if (const std::string user = mvr::vfs::userDir(); !user.empty()) configPath = user + "config.json";
    installCrashNote((fs::path(configPath).parent_path() / "crash_log.txt").string(), args.padScript.empty());
    if (const std::string base = mvr::vfs::baseDir(); !base.empty()) padMappings = base + "gamecontrollerdb.txt";
    config.load(configPath);
    // Once (review of #1): a config from before the percent has no EditorScalePercent: the editor's old Small / Medium /
    // Large carries over as 85 / 100 / 120% instead of everyone dropping to 100%. Only after the load above (N-4).
    if (!config.editorScaleSaved && editor->legacyEditorPercent() > 0) {
        config.editorScalePercent = editor->legacyEditorPercent();
        config.editorScaleSaved = true;
        if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
    }
    // LEVELS: the "Only show ready levels" switch is gone (TV box test), so a saved "OnlyReadyLevels" no longer filters anything.
    // #110's "Show stages with missing themes" switch is gone (TV box test): stages that need a missing style are always
    // listed, and Play offers the pack (config "ShowMissingThemes" is no longer read for the hub).
    levelsHub->setPackHooks([this](const auto& styles, const auto& costumes) { return packOfferFor(styles, costumes); },
                            [this](const std::vector<std::string>& ids) {
                                return packFetch.start(ids);
                            });
    applyLogo();  // Options > Logo: title + credits
    options.backdrop3dAtLaunch = config.backdrop3dMode();  // app/main.cpp read the same file before the window opened
    mvr::relaunch::captureLaunch();  // Options > Wonder 3D backgrounds > Restart now: this exe, these arguments, this folder
    mvr::kit::setFontSearchDirs(args.dataDirs);  // Mario / Mario Maker header fonts (Beta 5.1 row 46)
    {   // UI language (engine/ui/Lang.h): <ours>/lang/<code>.json
        const std::string ours = mvr::costume::oursDir();
        mvr::lang::setDirectory((fs::path(ours.empty() ? std::string("data/ours") : ours) / "lang").string());
        mvr::lang::set(config.language);
    }
    applyPackNotice();  // after the language: Mario Core's notice in it (title footer + credits)
    mvr::links::setFallback([this](const std::string& url) { linkPanel.open(url); });  // N-21: no browser -> link + QR code
    if (neoarcService) neoarcService->setPicturesEnabled(config.neoarcPictures);
    records.load((fs::path(configPath).parent_path() / "challenge_records.json").string());  // local leaderboard
    stageRecords.load((fs::path(configPath).parent_path() / "stage_records.json").string());  // STAGE CLEAR best time / score
    saves.setDir(fs::path(configPath).parent_path().string());  // Classic Adventure saves, next to config.json
    if (!args.padScript.empty() && !padScript.load(args.padScript)) SDL_Log("pad script: cannot read %s", args.padScript.c_str());
    padScript.setProbe([this](const std::string& what) -> std::string {  // "remember" / "same" (b6-exithang)
        if (what == "level") return viewer.currentFile();
        if (what == "mario")  // b6-inputlock: where the player is (whole pixels)
            return std::to_string(static_cast<int>(std::lround(viewer.playerX()))) + "," + std::to_string(static_cast<int>(std::lround(viewer.playerY())));
        if (what == "mariox") return std::to_string(static_cast<int>(std::lround(viewer.playerX())));
        if (what == "character") return viewer.character();
        // "bgm", "bgm_<anything>": the music asked for (#119; a second name keeps the first remembered one)
        if (what.rfind("bgm", 0) == 0) return audio.bgm().empty() ? std::string("(silence)") : audio.bgm();
        if (what == "hubfocus" && levelsHub) {
            if (const mvr::LevelInfo* lv = levelsHub->focusedLevel()) return lv->path;
            if (const mvr::StageMeta* s = levelsHub->focusedStage()) return "online:" + s->id;
            return "(none)";
        }
        return "?";
    });
    pads.init(padMappings);
#ifdef __WII__
    wiiInput.init();
    pads.setStyle(mvr::PadStyle::WiiRemote);
#endif
    pads.useAxis = config.padAxis;
    // Sound: SE + BGM channels at the config's volumes (0 = off). Without a device the game runs silent.
    boot.frame(80);
    audio.init();
    boot.frame(95);
    title->preload(window.renderer());  // the mode tiles' pictures, behind the boot bar (not on the first menu frame)
    audio.setVolumes(config.volumeBGM, config.volumeSE);
    mvr::levelBotUiOn() = config.experimentalLevelBot;  // Options > Experimental: Level Bot (#85)
    applyWindow();
    boot.frame(100);
    boot.done();
    makeScreens(*this, screens);
}

ScreenFlags AppContext::flags() const {
    NavState nav;
    nav.optionsReturn = optionsReturn;
    nav.changelogReturn = changelogReturn;
    nav.viewerPlaying = viewer.playing();
    nav.editorPlaytesting = editor && editor->playtesting();
    nav.editorPicking = editor && editor->picking();
    nav.askOverMap = askOverMap;
    nav.askOverPause = askOverPause;
    nav.packsOverEditor = packsReturn == ScreenId::Editor;
    nav.askOverHub = askOverHub && screen == ScreenId::Ask;
    return flagsFor(screen, nav);
}

// The old steps between boot and the loop: the attract stage, the testing starts, the welcome / What's new screen.
void AppContext::start() {
    if (!args.attractStyle.empty())  // --attract-style: the first level of that style
        for (size_t i = 0; i < viewer.levelCount() && i < 600; ++i) {
            viewer.openLevel(i);
            if (viewer.styleName() == args.attractStyle) { kAttractLevel = i; break; }
        }
    openAttract();
    if (args.startInEditor) {  // --editor: a fresh level of the player's, never the attract level (someone else's)
        viewer.newLevel(levelsHub->newLevelName());
        editor->open();
        if (!args.editorStyle.empty()) editor->switchStyle(args.editorStyle);
        editor->setZoom(editor->comfortZoom(), false);
        screen = ScreenId::Editor;
    }
    else if (args.startInLevels >= 0) {
        levelsHub->open();
        levelsHub->setTab(static_cast<mvr::LevelsHub::Tab>(std::min(args.startInLevels, mvr::LevelsHub::kTabCount - 1)));
        if (args.startOnDiscord) levelsHub->setOnlineSource(true);
        screen = ScreenId::Levels;
    }
    else transition(Fx::FadeIn, 40, nullptr);  // ours: the title fades in from black
    // Options > LIVE PREVIEW: the real game. The attract (or paused) stage the world pass just drew is copied into the box
    // at a whole number of screen pixels per game pixel (1:1 at 720p, 2:1 at 1080p), so Pixel grid / Smooth, HD textures
    // and the view all show exactly as they will; Window size / View rows show the whole view to see its shape; Pixel grid
    // zooms in to show the pixels. The real HUD is drawn on top at the live UI-to-world size ratio (UI size).
    options.setPreviewDrawer([&](SDL_Renderer* r, const SDL_Rect& box, int item) {
        mvr::drawOptionsPreview(r, window.worldTarget(), viewer, box, item);
    });
    // --classic-menus is a temporary preview. Never persist it in the player profile.
    if (!args.startDialogueShot.empty()) {  // --dialogue-shot <level>: beside its first NPC / sign / Message Block, the box open
        if (openLevelOrToast(viewer.addLevelFile(args.startDialogueShot)) && viewer.showFirstDialogueForShots()) screen = ScreenId::Play;
    }
    // A missing / unreadable level file below: an error toast over the title, never a crash (b6-polish3).
    if (!args.startIntro.empty() && openLevelOrToast(viewer.addLevelFile(args.startIntro))) {  // --intro <level>: its stage intro card (screenshots)
        viewer.setPlaying(true);
        viewer.releaseInput();
        showIntro();
    }
    if (!args.editorLevel.empty() && openLevelOrToast(viewer.addLevelFile(args.editorLevel))) {  // --editor-level <level>: that level open in the editor (screenshots)
        editor->open();
        editor->setZoom(editor->comfortZoom(), false);
        screen = ScreenId::Editor;
    }
    if (!args.playLevel.empty() && openLevelOrToast(viewer.addLevelFile(args.playLevel))) {  // --play-level <level>: that level playing at once (screenshots)
        applyWorldPlace();  // N-29: the same WORLD as from the levels list
        viewer.startPlaytest();
        // Proof shots: MVR_SHOT_FORM=<n> starts in that power-up form (1 = Fire, powerup::Form), MVR_SHOT_BIG=1 just big.
        if (const char* f = std::getenv("MVR_SHOT_FORM")) viewer.setPowerState(true, std::atoi(f));
        else if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);
        screen = ScreenId::Play;
    }
    if (!args.startStageClear.empty() && openLevelOrToast(viewer.addLevelFile(args.startStageClear))) {  // --stage-clear <level>: its STAGE CLEAR card, 6:24.98 played (screenshots)
        viewer.setPlaying(false);
        stageFrames = 23099;
        viewer.setRunStats(viewer.lives(), viewer.coins(), 57970);
        openStageClear();
    }
    if (!args.startGameOver.empty() && openLevelOrToast(viewer.addLevelFile(args.startGameOver))) {  // --game-over <level>: its free-play GAME OVER (Continue / Back to My Levels; screenshots)
        viewer.setPlaying(false);
        playFrom = PlayFrom::MyLevels;
        result.open(mvr::ResultBanner::Kind::GameOver, gameOverExit());
        screen = ScreenId::Result;
    }
    if (args.startInMyLevels) {  // --my-levels: straight to MY LEVELS over the title (screenshots)
        title->showMenu();
        openMyLevels();
    }
    if (args.startInOptions) {  // --options: straight to Options over the title (screenshots, D1)
        title->showMenu();
        openOptions(ScreenId::Title);
    }
    if (args.startInKitDemo) kitDemo.open();  // --kit-demo
    if (!args.forceHudStyle.empty()) viewer.setPerGameHud(args.forceHudStyle != "multiverse");  // --hud-style (screenshots)
    if (!args.startPlayStyle.empty()) {  // --play <style>: straight into the first level of that style (screenshots)
        // Hitbox proof shots: MVR_SHOT_CHARACTER=Luigi / Toad / YellowToad picks the character, MVR_SHOT_BIG=1 starts big.
        if (const char* c = std::getenv("MVR_SHOT_CHARACTER")) viewer.setCharacter(c);
        const bool sampleTest = std::getenv("MVR_SAMPLE_TEST") != nullptr;  // screenshot checks: the sample stage, always
        for (size_t li = 0; !sampleTest && li < viewer.levelCount(); ++li) {
            viewer.openLevel(li);
            if (viewer.level().gameTheme == args.startPlayStyle) { viewer.startPlaytest(); screen = ScreenId::Play; break; }
        }
        if (screen != ScreenId::Play) {  // a style with no level of its own (a style pack): the small sample stage in that style
            viewer.openStyleSample(args.startPlayStyle);
            if (sampleTest && std::getenv("MVR_SAMPLE_CHAR")) viewer.setCharacter(std::getenv("MVR_SAMPLE_CHAR"));
            viewer.startPlaytest();
            if (sampleTest) viewer.addPreviewItem(Item::Kind::Star, 5, 11, 0, 2005);  // a bouncing Super Star
            screen = ScreenId::Play;
        }
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);
    }
    if (args.startInProfile) openStats();  // --profile
    syncCreator();
    // What's new (1.0 Beta 4, ours): a welcome screen on the first launch, "What's new in <version>" once after an update
    // (config "LastVersionSeen"; a config from before Beta 4 counts as Beta 3). Options > What's new shows it all.
    {
        // Classic data unlocks save slots in Stage Pack, never a different title card.
        bool classic = false;
        for (const std::string& d : args.dataDirs) {
            const std::filesystem::path p = std::filesystem::path(d) / "Resources" / "Map" / "Classic";
            classic = classic || mvr::vfs::isFile(p / "StagePack.json") || mvr::vfs::isFile(p / "StagePack.sfmb_stagepack");
        }
        mvr::TitleScreen::setAdventureAvailable(classic);
    }
    // A .mvrpack opened with the game (double-click / "Open with"): installed in parseLaunchArgs, said here.
    for (const std::string& note : args.packFileNotes) gameToasts.push(note, note.rfind("Could not", 0) == 0);
    if (screen == ScreenId::Title) {
        // Welcome back (game/packs/WelcomeBack.h): the first start after Beta 6 or older offers the styles of their own levels.
        // "WelcomeBackPending" (review): LastVersionSeen moves on below, so an offline first start keeps the offer for the
        // next one; it is cleared once the list has arrived (asked, or nothing to offer).
        if (mvr::packs::offerWelcomeBack(config.lastVersionSeen, hadConfig, MVR_VERSION)) config.welcomeBackPending = true;
        if (config.welcomeBackPending || std::getenv("MVR_WELCOME_BACK")) startWelcomeBack();
        using mvr::changelog::Show;
        const Show show = mvr::changelog::decide(config.lastVersionSeen, hadConfig, MVR_VERSION);
        if (show != Show::None) {
            const std::string seen = config.lastVersionSeen.empty() ? std::string(mvr::changelog::kBeforeTracking) : config.lastVersionSeen;
            const auto news = mvr::changelog::since(changes, show == Show::Welcome ? std::string() : seen, MVR_VERSION);
            if (show == Show::Welcome || !news.empty()) {
                // The very first run gets the welcome and the how-to tips only: no "what's new" entries (there is nothing new to a new player).
                changelogScreen.open(show == Show::Welcome ? mvr::ChangelogScreen::Mode::Welcome : mvr::ChangelogScreen::Mode::WhatsNew,
                                     MVR_VERSION, show == Show::Welcome ? std::vector<mvr::changelog::Entry>{} : news);
                changelogReturn = ScreenId::Title;
                screen = ScreenId::Changelog;
            }
            config.lastVersionSeen = MVR_VERSION;
            saveConfig();
        }
    }
}

void AppContext::startWelcomeBack() {
    welcomeStyles.clear();
    // scanMyLevels lists files only; the style comes from the file (loadMeta). Once, on the upgrade's first start.
    for (mvr::LevelInfo& lv : mvr::scanMyLevels(saveDir)) {
        if (!lv.metaLoaded) mvr::loadMeta(lv);
        if (!lv.broken) welcomeStyles.push_back(lv.style);
    }
    const std::vector<std::filesystem::path> dirs = mvr::packs::themePacksDirs();
    if (welcomeStyles.empty() || dirs.empty()) {  // no saved levels: nothing of theirs to bring back, now or later
        if (config.welcomeBackPending) { config.welcomeBackPending = false; saveConfig(); }
        return;
    }
    auto st = std::make_shared<WelcomeBackFetch>();
    welcomeFetch = st;
    const std::filesystem::path cache = dirs.front() / ".list";
    // Detached: a slow network never holds up the game or its shutdown; the shared state outlives either side.
    std::thread([st, cache] {
        mvr::packs::PackList list;
        std::string error;
        const bool ok = mvr::packs::fetchPackList(mvr::packs::defaultListUrl(), cache, list, error);
        if (!ok) SDL_Log("Welcome back: no pack list (%s)", error.c_str());
        std::lock_guard<std::mutex> lock(st->mu);
        st->list = std::move(list);
        st->ok = ok;
        st->done = true;
    }).detach();
}

// The packs in `needs` that are not in use now (installed and usable at start, or downloaded / installed since).
uint64_t AppContext::packDownloadBytes(const mvr::packs::PackList& list, const std::vector<std::string>& ids) const {
    uint64_t bytes = 0;
    std::vector<std::string> counted;
    std::function<void(const std::string&)> add = [&](const std::string& id) {
        if (std::find(counted.begin(), counted.end(), id) != counted.end() || missingPacks({id}).empty()) return;
        counted.push_back(id);
        if (const mvr::packs::ListEntry* e = list.find(id)) {
            bytes += e->size;
            for (const std::string& r : e->requires_) add(r);
        }
    };
    for (const std::string& id : ids) add(id);
    return bytes;
}

std::vector<std::string> AppContext::missingPacks(const std::vector<std::string>& needs) const {
    std::vector<std::string> have;
    for (const auto& iv : packFetch.installedVersions()) have.push_back(iv.first);
    std::vector<std::string> out;
    for (const std::string& id : needs) {
        const bool got = std::any_of(have.begin(), have.end(), [&](const std::string& h) {
            return h.size() == id.size() && std::equal(h.begin(), h.end(), id.begin(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        });
        if (!got) out.push_back(id);
    }
    return out;
}

// A pack installed from a file needs packs that are not here (a style without MarioCore): "Download it now (N MB)?"
// through the normal PackFetch path, which fetches what those need first. Without the signed list (never online) or
// with an id the list does not have: a toast naming the pack and the Theme Packs screen. False when nothing was asked.
bool AppContext::askPackNeeds(const LaunchArgs::PackNeeds& n) {
    const std::vector<std::string> missing = missingPacks(n.needs);
    if (missing.empty()) return false;
    mvr::packs::PackList list;
    const std::vector<std::filesystem::path> dirs = mvr::packs::themePacksDirs();
    const bool haveList = !dirs.empty() && mvr::packs::cachedPackList(dirs.front() / ".list", list);
    std::string names;
    bool allListed = haveList;
    for (size_t i = 0; i < missing.size(); ++i) {
        const mvr::packs::ListEntry* e = haveList ? list.find(missing[i]) : nullptr;
        if (!e) allListed = false;
        if (i) names += i + 1 == missing.size() ? " and " : ", ";
        names += e && !e->name.empty() ? e->name : missing[i];
    }
    if (!allListed) {
        gameToasts.push(n.name + " also needs " + names + ". Get it in Theme Packs.", false);
        return false;
    }
    std::vector<std::string> have;
    for (const auto& iv : packFetch.installedVersions()) have.push_back(iv.first);
    uint64_t bytes = 0;
    for (const std::string& id : mvr::packs::downloadOrder(list, missing, have))  // with what those need in turn
        if (const mvr::packs::ListEntry* e = list.find(id)) bytes += e->size;
    char size[32];
    std::snprintf(size, sizeof size, "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    askYesNo(n.name + " also needs " + names + ".\nDownload it now (" + size + ")?", "Later", "Download",
             [this, missing, names](bool yes) {
                 if (yes && !packFetch.start(missing))
                     gameToasts.push("A download is already running. Get " + names + " in Theme Packs.", false);
                 screen = ScreenId::Title;
             }, mvr::kit::Icon::Import, /*yesFirst*/ true);
    return true;
}

// A download finished: the packs installed from a file that waited for it (a style waiting for Mario Core) are mounted
// now when all they need is in use, so they work without a restart. What is said about them, for the download's toast:
// " Super Mario Bros. 3 is ready to use too." or " Restart the game to use Super Mario Bros. 3." ("" when none waited).
std::string AppContext::mountPacksAwaitingNeeds() {
    std::vector<std::string> ready, restart;
    for (auto it = packsAwaitingNeeds.begin(); it != packsAwaitingNeeds.end();) {
        if (!missingPacks(it->needs).empty()) { ++it; continue; }  // still waiting (another download may bring it)
        if (missingPacks({it->id}).empty()) { it = packsAwaitingNeeds.erase(it); continue; }  // in use already (downloaded)
        // A data folder the needs brought that was missing at start is read only from the next start (packsNeedRestart).
        if (!packsNeedRestart && packFetch.mountFile(it->dest, it->id, it->version)) {
            ready.push_back(it->name);
            if (it->id == "MarioCore") applyPackNotice();
        }
        else restart.push_back(it->name);
        it = packsAwaitingNeeds.erase(it);
    }
    const auto join = [](const std::vector<std::string>& v) {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i) s += (i ? (i + 1 == v.size() ? " and " : ", ") : "") + v[i];
        return s;
    };
    std::string out;
    if (!ready.empty()) out += " " + join(ready) + (ready.size() == 1 ? " is" : " are") + " ready to use too.";
    // Always named (review): with packsNeedRestart the title's mount (tickPackFileAsk) has no download toast saying it.
    if (!restart.empty()) out += " Restart the game to use " + join(restart) + ".";
    return out;
}

void AppContext::tickPackFileAsk() {
    if (screen != ScreenId::Title) return;
    if (args.packFilesToConfirm.empty()) {  // the replace questions first, then what installed packs still need
        while (!args.packFileNeeds.empty()) {
            const LaunchArgs::PackNeeds n = args.packFileNeeds.front();
            args.packFileNeeds.erase(args.packFileNeeds.begin());
            // Kept until a download (this question's, or one from the Theme Packs screen) brings what it needs.
            if (!n.dest.empty() && !missingPacks(n.needs).empty() &&
                std::none_of(packsAwaitingNeeds.begin(), packsAwaitingNeeds.end(),
                             [&](const LaunchArgs::PackNeeds& w) { return w.dest == n.dest; }))
                packsAwaitingNeeds.push_back(n);
            if (missingPacks(n.needs).empty()) {  // its needs came meanwhile (a download elsewhere): mount it now if it waits
                const std::string said = mountPacksAwaitingNeeds();
                if (said.size() > 1) gameToasts.push(said.substr(1), false);
                continue;
            }
            if (askPackNeeds(n)) return;  // one question at a time; the next one on a later tick
        }
        return;
    }
    const LaunchArgs::PackFileAsk ask = args.packFilesToConfirm.front();
    args.packFilesToConfirm.erase(args.packFilesToConfirm.begin());
    const std::string file = mvr::packs::pathText(ask.file.filename());
    // "Official" only when the signed list (cached by the last fetch) has this pack; else it was dropped in by hand.
    bool official = false;
    {
        const std::vector<std::filesystem::path> dirs = mvr::packs::themePacksDirs();
        mvr::packs::PackList list;
        if (!dirs.empty() && mvr::packs::cachedPackList(dirs.front() / ".list", list))
            for (const mvr::packs::ListEntry& e : list.packs)
                if (e.id == ask.id) official = true;
    }
    askYesNo(ask.name + (official ? " is installed from the official theme server." : " is already installed.") +
                 "\nReplace it with the pack in \"" + file + "\"?",
             official ? "Keep the official one" : "Keep the installed one", "Replace with the file",
             [this, ask](bool yes) {
                 if (yes) startPackFileInstall(ask.file, /*replaceOk*/ true);
                 screen = ScreenId::Title;
             }, mvr::kit::Icon::Import);
}

// While the game runs (the Ask above, a file handed over by a second start): the copy and checks run on a worker
// (up to 1 GiB), one at a time; tickPackFileJobs mounts the result on this thread and says what happened.
void AppContext::startPackFileInstall(const std::filesystem::path& file, bool replaceOk) {
    std::vector<std::filesystem::path> dirs = mvr::packs::themePacksDirs();
    if (dirs.empty()) dirs.push_back(std::filesystem::path(mvr::vfs::userDir()) / "ThemePacks");
    mvr::packs::ScanOptions opt;
    opt.gameVersion = MVR_VERSION;
    std::vector<std::string> inUse = mvr::packs::lastMount().mountedIds;  // open since the start...
    for (const std::string& id : packFetch.mountedIds()) inUse.push_back(id);  // ...and since (downloads, earlier files)
    gameToasts.push("Installing " + mvr::packs::pathText(file.filename()) + "...", false);
    auto jobs = packFileJobs;
    {
        std::lock_guard<std::mutex> lock(jobs->mu);
        ++jobs->running;
    }
    std::thread([jobs, file, dirs, inUse, opt, replaceOk] {
        mvr::packs::FileInstall r;
        try {
            std::lock_guard<std::mutex> one(jobs->oneAtATime);  // shared with the jobs: never destroyed under this thread
            if (!jobs->cancel) r = mvr::packs::installPackFile(file, dirs, inUse, opt, replaceOk, mvr::packs::kMaxPackFileBytes,
                                                               &jobs->cancel);
        } catch (const std::exception& e) {
            r.error = e.what();
        }
        std::lock_guard<std::mutex> lock(jobs->mu);
        jobs->done.emplace_back(file, std::move(r));
        --jobs->running;
    }).detach();
}

void AppContext::tickPackFileJobs() {
    // A .mvrpack double-clicked while the game is open (Windows: the second start handed it over), once a second.
    static int wait = 0;
    if (++wait >= 60) {
        wait = 0;
        // Only the mutex owner takes them (a restarted game takes over once the old one is gone); each path is checked
        // like a command-line file first.
        for (const std::filesystem::path& f : mvr::packs::takeHandedOffFiles()) {
            if (mvr::packs::isPackFileArg(f)) startPackFileInstall(f, false);
            else SDL_Log("packs: hand-off %s is not a theme pack file, ignored", mvr::packs::pathText(f.filename()).c_str());
        }
    }
    std::vector<std::pair<std::filesystem::path, mvr::packs::FileInstall>> done;
    {
        std::lock_guard<std::mutex> lock(packFileJobs->mu);
        done.swap(packFileJobs->done);
    }
    for (auto& [file, r] : done) {
        if (r.needsConfirm) { args.packFilesToConfirm.push_back({file, r.id, r.name}); continue; }  // asked at the title
        if (!r.ok) { gameToasts.push("Could not install " + mvr::packs::pathText(file.filename()) + ": " + r.error, true); continue; }
        if (r.alreadyThere) { gameToasts.push(r.name + " is already installed.", false); continue; }
        // A pack whose needs are missing (a style without MarioCore) is not mounted now: it would draw without them. The
        // title offers what it needs, and the pack is mounted when that download finishes (mountPacksAwaitingNeeds).
        const bool complete = missingPacks(r.needs).empty();
        if (!complete) {
            const LaunchArgs::PackNeeds n{r.name, r.needs, r.waiting ? std::filesystem::path() : r.dest, r.id, r.version};
            args.packFileNeeds.push_back(n);
            // Waiting from now, not only once the title asks (review): a download made on the Theme Packs screen before
            // going back mounts it too (mountPacksAwaitingNeeds), instead of the title finding the needs met and dropping it.
            if (!n.dest.empty() && std::none_of(packsAwaitingNeeds.begin(), packsAwaitingNeeds.end(),
                                                [&](const LaunchArgs::PackNeeds& w) { return w.dest == n.dest; }))
                packsAwaitingNeeds.push_back(n);
            gameToasts.push("Installed " + r.name + " from file.", false);
            continue;
        }
        if (!r.waiting && packFetch.mountFile(r.dest, r.id, r.version)) {
            if (r.id == "MarioCore") applyPackNotice();
            gameToasts.push("Installed " + r.name + " from file! It is ready to use.", false);
            continue;
        }
        gameToasts.push("Installed " + r.name + " from file. Restart the game to use it.", false);
    }
}

void AppContext::tickWelcomeBack() {
    if (!welcomeFetch || screen != ScreenId::Title) return;  // asked at the title only (after What's new, name, icon)
    mvr::packs::PackList list;
    bool gotList = false;
    {
        std::lock_guard<std::mutex> lock(welcomeFetch->mu);
        if (!welcomeFetch->done) return;
        gotList = welcomeFetch->ok;
        if (gotList) list = welcomeFetch->list;
    }
    welcomeFetch.reset();  // once per start
    if (!gotList) return;  // offline: "WelcomeBackPending" stays, the next start asks
    if (config.welcomeBackPending) { config.welcomeBackPending = false; saveConfig(); }  // asked now (or nothing to offer)
    const std::vector<std::string> have = mvr::packs::upToDate(list, packFetch.installedVersions());
    const mvr::packs::WelcomeBackOffer offer = mvr::packs::welcomeBackOffer(
        list, welcomeStyles, have, [this](const std::string& s) { return !mvr::StyleCatalog::styleFolders(args.dataDirs, s).empty(); });
    if (offer.empty()) return;
    askYesNo(mvr::packs::welcomeBackQuestion(offer), "Not now", "Download all (" + mvr::packs::sizeText(offer.bytes) + ")",
             [this, ids = offer.ids](bool yes) {
                 if (yes) {
                     if (packFetch.start(ids)) gameToasts.push("Downloading your styles... you can keep playing.", false);
                     else gameToasts.push("A download is already running.", false);
                 }
                 screen = ScreenId::Title;
             }, mvr::kit::Icon::Cloud, /*yesFirst*/ true);  // "Download all" is the primary button; Back still = Not now
}

// While packs download (Welcome back, the missing-pack prompt, the Theme Packs screen): a pill at the top with the pack's
// name and a bar, over every screen, so the player can keep playing and still see it.
void AppContext::drawDownloadProgress(SDL_Renderer* r) {
    mvr::packs::drawPackProgress(r, packFetch.display());
}

void AppContext::runLoop() {
    loop.run({
        .pollEvents = [this] { return pollEvents(); },
        .tick = [this] { tick(); },
        .render = [this](double alpha) { render(alpha); },
    });
}

void AppContext::shutdown() {
    // A .mvrpack install still copying (review): stop it and wait for the worker, so it never runs into exit-time
    // teardown. It stops within one 1 MiB chunk; the cap only covers a stuck disk, and even then only its own dot-named
    // ".file.part" is left (never a half pack in place; the next start sweeps it).
    packFileJobs->cancel = true;
    for (int waited = 0; waited < 300; ++waited) {
        {
            std::lock_guard<std::mutex> lock(packFileJobs->mu);
            if (packFileJobs->running == 0) break;
        }
        SDL_Delay(10);
    }
    // Window memory: the last spot / size goes to the config file (only if it changed; the profile sync is not needed here).
    if (windowSpotDirty && !config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
    mvr::loading::setPresenter({});  // the presenter captures this AppContext; nothing may call it after app.reset() (review)
    pads.shutdown();
    workshop.shutdown();
    editor.reset();
    mvr::setFileDialogBackgroundHook({});
    levelsHub.reset();  // saves the level info cache
    thumbs.reset();
    thumbViewer.reset();
    title.reset();  // menu textures go before the renderer
    mvr::kit::shutdown();  // and the UI kit's font / icon textures
    packUiSkin.reset();  // before the textures it draws from, which go before the renderer
    packUiTex.reset();
    menuTex.reset();
}

void AppContext::openProfile(int tab) {  // the default face follows Options > Character, like the title's corner
    if (avatarFaceOf != config.character) {
        avatarFaceOf = config.character;
        avatarFace = mvr::profile::characterFace(avatarDirs, config.character);
        profileScreen.setFallbackAvatar(avatarFace);
    }
    statsScreen.setFallbackAvatar(avatarFace);
    profileScreen.setStats(&statsScreen);
    openOptions(ScreenId::Title);
    profileNav.enter(ScreenId::Title);  // Back returns to the title, not to Options
    profileScreen.open(tab);
    screen = ScreenId::Profile;
}

void AppContext::openStats() { openProfile(ProfileHub::kStats); }

// Options > Logo (game/ui/TitleLogos.h): the title and the credits show the chosen (or, on Auto, today's) logo picture.
// No picture found keeps the Etc sheet logo on the title and the text hero on the credits.
void AppContext::applyPackNotice() {
    const std::string langCode = mvr::lang::current();
    packNoticeLang = langCode;
    std::vector<std::string> ids = mvr::packs::lastMount().mountedIds;  // open since the start...
    for (const std::string& id : packFetch.mountedIds()) ids.push_back(id);  // ...and downloaded since
    if (title) {
        const bool core = std::find(ids.begin(), ids.end(), "MarioCore") != ids.end();
        std::string root = mvr::vfs::baseDir();
        if (!root.empty() && root.back() != '/' && root.back() != '\\') root += '/';
        for (const auto& p : mvr::packs::lastMount().packs)
            if (!p.isPak && p.usable() && p.manifest.id == "MarioCore") root = p.path.generic_string() + "/";
        title->setCoreCards(window.renderer(), core, root);
    }
    std::vector<std::string> notices;
    std::vector<std::string> seen;
    for (const std::string& id : ids) {
        if (std::find(seen.begin(), seen.end(), id) != seen.end()) continue;
        seen.push_back(id);
        mvr::packs::Manifest m;
        bool have = false;
        for (const mvr::packs::Installed& p : mvr::packs::lastMount().packs)
            if (p.manifest.id == id && p.usable()) { m = p.manifest; have = true; break; }
        if (!have) {  // mounted while running: its pack.json is in the virtual file system now
            std::string text, err;
            have = mvr::vfs::readText(fs::path("ThemePacks") / id / "pack.json", text) && mvr::packs::parseManifest(text, m, err);
        }
        if (!have) continue;
        const std::string n = mvr::packs::noticeFor(m, langCode);
        if (!n.empty() && std::find(notices.begin(), notices.end(), n) == notices.end()) notices.push_back(n);
    }
    // Review: every Nintendo style pack requires Mario Core (make_theme_packs.py), so its notice covers them. Nintendo data
    // added as loose folders instead (data_folders.txt: Demo 2.1 / 2019 Resources) has no pack.json: the same line then.
    if (notices.empty())
        for (const std::string& d : args.dataDirs)
            if (mvr::vfs::exists(fs::path(d) / "Resources" / "GameThemes" / "SMB") || mvr::vfs::exists(fs::path(d) / "Resources" / "Sprite")) {
                notices.push_back(mvr::lang::tr(mvr::packs::kNintendoNotice));
                break;
            }
    std::string all;
    for (const std::string& n : notices) all += (all.empty() ? "" : " ") + n;
    if (title) title->setPackNotice(all);
    credits.setPackNotice(all);
}

void AppContext::applyLogo() {
    const char* shot = std::getenv("MVR_LOGO");  // proof shots: MVR_LOGO=Christmas ... (not saved)
    const mvr::titlelogo::Date today = mvr::titlelogo::today();
    const std::string setting = shot ? std::string(shot) : config.logo;
    // Every Options change calls this: the folders are searched only when the logo to show is a different one.
    const std::string want = mvr::titlelogo::resolve(setting, today);
    if (want == appliedLogo) return;
    appliedLogo = want;
    const std::string png = mvr::titlelogo::findPicture(logoDirs, setting, today);
    if (!png.empty()) title->loadImageLogo(png);
    credits.setLogo(png);
}

void AppContext::refreshAlwaysRun() {
    // Untouched (alwaysRun -1), Always run is on for a TV box with no pad: its remote has no Run button (N-25).
#ifdef __ANDROID__
    // The one TV box check (Window.cpp sets PadPrompts::tvBox: leanback, and with beta7's c10e0901 also the MXQ's "mbx"
    // characteristics / MultiverseActivity.isTvDevice); the box remote (aml_keypad...) is no pad.
    config.autoAlwaysRun = mvr::PadPrompts::tvBox && pads.realPadCount() == 0;
#else
    config.autoAlwaysRun = false;
#endif
    // N-28: during a clear check Always run stays what the check started with (a pad plugged in on a TV box, the automatic
    // default, an options change): the proof's replay holds one value for the whole run.
    viewer.setAlwaysRun(clearCheck ? clearAlwaysRun : config.runsAlways());
}

void AppContext::applyWindow() {
    mvr::screenLayout().uiPercent = config.uiScalePercent;  // Options > UI size (%): HUD / pixel menus
    mvr::kit::setUiPercent(config.uiScalePercent);           // ...and the kit menus, live while the slider moves
    mvr::screenLayout().viewMode = config.viewMode;  // Options > View (Original / Fill / Large)
    mvr::screenLayout().playZoomPct = config.zoomPercent;  // Options > Display > Zoom (100 = Original)
    window.setHdWorld(config.hdTextures && !config.performanceMode);  // Options > HD textures: 2x world target + @2x pictures
    editor->setReduceMotion(config.reduceMotion);  // Options > Reduce motion: no editor style-switch sweep
    mvr::anim::setReduceMotion(config.reduceMotion);  // and the UI kit's springs / tweens snap (D1)
    kitDemo.setBaseReduceMotion(config.reduceMotion);
#if defined(__3DS__) || defined(__WII__)
    mvr::anim::setLight(true);  // New 3DS budget: 1-rect shadows, stagger cap 5 (section 17.5)
#endif
    viewer.setMusicOptions(config.altMusic, config.keepMusicHard);  // Options > Audio
    viewer.setReduceMotion(config.reduceMotion);  // and no pop-in on level message boxes
    mvr::BitmapFont::setOutlineEnabled(config.textOutline == 1);  // Options > Text outline (Off by default: 2.1 draws none)
    viewer.setTextOutlineMode(config.textOutline == 1 ? 1 : 2);
    viewer.setHdTextures(config.hdTextures && !config.performanceMode);
    viewer.setPerformanceMode(config.performanceMode);  // Options > Performance mode: no ground decorations
    mvr::screenLayout().pixelPerfect = config.pixelPerfect;  // Options > Pixel grid (off = Smooth: free rendering)
    // Options > Frame rate: 60 = one frame per tick; Monitor = vsync at the screen's rate with frames between ticks
    // interpolated; Unlimited = no vsync. The logic stays 60 Hz either way.
    // Options > Display > VSync: on = the screen paces frames; off = a frame limiter at the Frame rate (applied live,
    // SDL_RenderSetVSync). 3DS / Wii U keep their VSync.
    loop.setOneFramePerTick(config.frameRate == mvr::GameConfig::Fps60);
    // A scripted press and release must never share an event poll. During a slow
    // software-rendered frame several simulation ticks could otherwise consume both.
    loop.setLockstep(!args.recordFile.empty() || padScript.active());
#if !defined(__3DS__) && !defined(__WIIU__) && !defined(__WII__)
    const bool vsyncOn = config.vsync && window.setVSync(true);
    if (!config.vsync) window.setVSync(false);
    loop.setFrameCap(vsyncOn ? 0
                     : config.frameRate == mvr::GameConfig::Fps60     ? 60
                     : config.frameRate == mvr::GameConfig::FpsMonitor ? window.refreshRate()
                                                                       : 0);
    if (std::getenv("MVR_UNCAPPED")) { window.setVSync(false); loop.setFrameCap(0); }  // dev (render backend / frame time checks): no vsync, no limiter
#endif
    viewer.setWallJumpOption(config.wallJump);
    viewer.setSpentBlocksVanish(config.spentBlocksVanish);
    viewer.setShowHitboxes(config.showHitboxes);
    viewer.setPanAfterWarps(config.panAfterWarps);         // Options > Pan camera after warps (b6, default off = a cut)
    viewer.setShowRealtimeTimer(config.showRealtimeTimer);  // Options > Show realtime timer
    viewer.setShakeStrength(config.screenShakeStrength);     // Options > Screen shake
    viewer.setShowInputs(config.showInputs, config.showInputsType, config.showInputsPosition);  // Options > Controls > Show inputs (Demo 2.1)
    viewer.setSpinKeyTypes(config.spinJumpKeyType, config.airSpinKeyType);  // Options > Controls > Spin-jump / Mid-air spin key (Demo 2.1)
    viewer.setRoughMovement(config.roughMovement);  // Options > Video > Rough movement (Demo 2.1)
    refreshAlwaysRun();  // Options > Controls > Always run (N-25)
    viewer.setLimitSprites(config.limitSpriteCount);  // Options > Video > Limit sprite count (Demo 2.1)
    viewer.setObjectShadow(config.objectShadow);      // Options > Video > Object shadow (Demo 2.1)
    viewer.setWindowTitle(config.simpleTitleText, "Multiverse Revival " MVR_VERSION);  // Options > Video > Simple title text (Demo 2.1)
    viewer.setDustEffects(config.dustEffects);               // Options > Comfort > Dust effects (ours)
    viewer.setRunSpeedMeter(config.runSpeedMeter);           // Options > Video > Run speed meter (ours, #118)
    mvr::StyleCatalog::setShortNames(config.shortStyleNames); // Options > Look > Short style names (ours, row 109)
    viewer.setPerGameHud(config.perGameHud);               // Options > Display > HUD style
    mvr::kit::setMenuFont(config.menuFont);                // Options > Video > Menu text (b55)
    mvr::anim::setMenuAnimations(config.menuAnimations);   // Options > Comfort > Menu animations (b55)
    mvr::kit::setHeaderFont(config.headerFont);           // Options > Video > Header font (Beta 5.1 row 46)
    viewer.setCameraMode(config.cameraMode);                 // always Revival (Beta 6 #24b: no Camera row; GameConfig forces 1)
    const char* shotCharacter = std::getenv("MVR_SHOT_CHARACTER");  // hitbox proof shots (see --play)
    viewer.setCharacter(shotCharacter ? shotCharacter : config.character);  // Options > Character (Mario / Luigi / Toad / Peach)
    SDL_Window* w = SDL_RenderGetWindow(window.renderer());
    if (!w) return;
#if defined(__ANDROID__) || defined(__WII__)
    return;  // always full screen (Wii: the TV mode libogc picked, 640x480 / 640x528)
#endif
    SDL_SetWindowFullscreen(w, config.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if (args.forceW > 0 && args.forceH > 0) {  // --size WxH (screenshots)
        SDL_SetWindowFullscreen(w, 0);
        SDL_SetWindowSize(w, args.forceW, args.forceH);
        SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        if (args.hidden) SDL_HideWindow(w);  // --hidden: a screenshot run does not show a window on the desktop
        windowPlaced = true;  // (noteWindowSpot ignores --size runs anyway)
        windowZoomApplied = config.zoom;
    } else if (!config.fullscreen) {
        // Window memory (Demo 2.1 "WindowRect"): at start the window opens where it was closed, if that spot is still on a
        // screen (its top 40 px at least 100 x 20 px inside a display's usable area; too big = cut to that display).
        // Afterwards an Options change keeps the window where the player put it; only a new Zoom sizes it again (ours:
        // before, every Options change snapped the window back to the zoom size, centred).
        bool placed = false;
#if defined(__3DS__) || defined(__WIIU__)
        constexpr bool kRememberSpot = false;  // a console screen has one fixed window
#else
        constexpr bool kRememberSpot = true;
#endif
        if (kRememberSpot && !windowPlaced && !args.hidden && config.windowW > 0 && config.windowH > 0) {
            for (int d = 0, n = SDL_GetNumVideoDisplays(); d < n && !placed; ++d) {
                SDL_Rect b{}, hit{};
                if (SDL_GetDisplayUsableBounds(d, &b) != 0) continue;
                const SDL_Rect top{config.windowX, config.windowY, config.windowW, 40};
                if (!SDL_IntersectRect(&top, &b, &hit) || hit.w < 100 || hit.h < 20) continue;
                SDL_SetWindowSize(w, std::min(config.windowW, b.w), std::min(config.windowH, b.h));
                SDL_SetWindowPosition(w, config.windowX, config.windowY);
                if (config.windowMaximized) SDL_MaximizeWindow(w);
                placed = true;
            }
        }
        if (!placed && (!windowPlaced || config.zoom != windowZoomApplied)) {
            SDL_SetWindowSize(w, mvr::Window::kVirtualWidth * config.zoom, mvr::Window::kVirtualHeight * config.zoom);
            SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
        // Only here (review): a game started borderless has placed nothing yet, so leaving full screen later still opens the
        // saved spot, and the exit save never writes the unplaced creation spot over it.
        windowPlaced = true;
        windowZoomApplied = config.zoom;
    }
}

void AppContext::noteWindowSpot(unsigned char ev) {
#if !defined(__ANDROID__) && !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
    if (!windowPlaced || args.hidden || args.forceW > 0 || config.fullscreen) return;  // shots / tests never move the saved spot
    SDL_Window* w = window.sdlWindow();
    if (!w) return;
    const Uint32 f = SDL_GetWindowFlags(w);
    if (f & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) return;
    if (ev == SDL_WINDOWEVENT_MAXIMIZED || ev == SDL_WINDOWEVENT_RESTORED) {
        const bool maxed = (f & SDL_WINDOW_MAXIMIZED) != 0;
        if (maxed != config.windowMaximized) windowSpotDirty = true;
        config.windowMaximized = maxed;
    }
    if (f & SDL_WINDOW_MAXIMIZED) return;  // keep the normal size and spot to come back to
    if (ev != SDL_WINDOWEVENT_MOVED && ev != SDL_WINDOWEVENT_SIZE_CHANGED && ev != SDL_WINDOWEVENT_RESTORED) return;
    int x = 0, y = 0, ww = 0, wh = 0;
    SDL_GetWindowPosition(w, &x, &y);
    SDL_GetWindowSize(w, &ww, &wh);
    if (ww < 200 || wh < 150) return;
    if (x != config.windowX || y != config.windowY || ww != config.windowW || wh != config.windowH) windowSpotDirty = true;
    config.windowX = x;
    config.windowY = y;
    config.windowW = ww;
    config.windowH = wh;
#else
    (void)ev;
#endif
}

void AppContext::openUpdate() {  // the "Update available" screen (title notice: U key or a click / tap on it)
#ifdef __WIIU__
    constexpr bool canOpenLink = false;  // no browser on the Wii U: the link is shown as text
#else
    constexpr bool canOpenLink = true;
#endif
    updateScreen.open(updateInfo, mvr::update::linkFor(updateInfo, mvr::update::platformName()), canOpenLink);
    screen = ScreenId::Update;
}

void AppContext::transition(Fx kind, int frames, std::function<void()> then) {
    fx.start(kind, frames);
    afterFx = std::move(then);
}
// Fade out, switch, fade in (ours: screen changes the original has no traced effect for, e.g. the editor).
void AppContext::fadeThrough(std::function<void()> then) {
    transition(Fx::FadeOut, 20, [&, then] {
        then();
        if (!fx.active()) fx.start(Fx::FadeIn, 20);  // unless the new screen started its own (stage intro)
    });
}
// Title card -> its screen (ours, 1.0 Beta 4, Mario Maker style): the circle closes on the demo Mario and opens on the
// next screen; a plain fade with Reduce motion.
void AppContext::irisThrough(std::function<void()> then) {
    if (config.reduceMotion) { fadeThrough(then); return; }
    transition(Fx::CircleClose, 24, [&, then] {
        then();
        if (!fx.active()) fx.start(Fx::CircleOpen, 24);
    });
    const mvr::ScreenLayout& sl = mvr::screenLayout();
    const double fx0 = (viewer.playerX() - viewer.cameraX()) / std::max(1, sl.worldW);
    const double fy0 = (viewer.playerY() - 12 - viewer.cameraY()) / std::max(1, sl.worldH);
    if (viewer.demo() && fx0 > 0 && fx0 < 1 && fy0 > 0 && fy0 < 1) fx.setCentre(fx0, fy0);
}

const std::string& AppContext::titleBgm() {
    if (!activeTitleMusic.empty()) return activeTitleMusic;
    activeTitleMusic = mvr::TitleScreen::kBgm;
    if (config.titleMusic.empty()) return activeTitleMusic;
    if (config.titleMusic != "shuffle") {
        if (mvr::vfs::exists(config.titleMusic)) activeTitleMusic = config.titleMusic;
        return activeTitleMusic;
    }
    if (musicScreen.groups().empty()) musicScreen.scan(args.dataDirs);
    std::vector<std::string> all, featured(8, mvr::TitleScreen::kBgm);
    for (const auto& group : musicScreen.groups())
        for (const auto& track : group.tracks) {
            const std::string path = track.dir + "/" + track.file;
            all.push_back(path);
            if (group.title == "Construct SMW" && track.name == "Sunset") featured.insert(featured.end(), 6, path);
            if (group.title == "Menus and general" && (track.name == "Overworld" || track.name == "Athletic" || track.name == "Bonus"))
                featured.insert(featured.end(), 2, path);
        }
    static std::mt19937 rng(std::random_device{}());
    const auto& pool = !all.empty() && std::uniform_int_distribution<int>(0, 3)(rng) == 0 ? all : featured;
    activeTitleMusic = pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng)];
    return activeTitleMusic;
}

void AppContext::playTitleBgm() {
    const bool shuffle = config.titleMusic == "shuffle";
    const std::string& track = titleBgm();
    if (shuffle && audio.bgm() == track && audio.bgmLengthMs() > 0 && audio.bgmFinished()) {
        const std::string previous = track;
        activeTitleMusic.clear();
        const std::string& next = titleBgm();
        if (next == previous) audio.restartBGM(next, false);
        else audio.playBGMAsync(next, false);
        return;
    }
    audio.playBGMAsync(track, !shuffle);
}

void AppContext::setTitleBgm(std::string choice) {
    config.titleMusic = std::move(choice);
    activeTitleMusic.clear();
    saveConfig();
}

void AppContext::openAttract() {
    static const bool timing = std::getenv("MVR_TIMING") != nullptr;
    const Uint64 started = timing ? SDL_GetPerformanceCounter() : 0;
    attractStale = false;
    size_t pick = kAttractLevel;
    if (args.attractStyle.empty()) {
        if (attractPool.empty()) {
            const size_t n = viewer.levelCount();
            for (size_t i = 0; i < n; ++i) attractPool.push_back(i);
            for (const auto& lv : mvr::scanMyLevels(saveDir))
                if (lv.source == mvr::LevelSource::Mine) attractPool.push_back(viewer.addLevelFile(lv.path));
            static std::mt19937 rng(std::random_device{}());
            std::shuffle(attractPool.begin(), attractPool.end(), rng);
            if (attractPool.size() > 1 && attractPool.back() == lastAttractLevel)
                std::swap(attractPool.back(), attractPool.front());
            // Beta 7 (Anthony): Candy Nights 1-1 (Abacta's CandyArcade stage pack, built into the base game) is shown first
            // at start-up; the rotation is random after it (it stays peaceful: openAttract pans, nobody plays).
            static bool firstPool = true;
            if (firstPool) {
                firstPool = false;
                for (size_t& i : attractPool)
                    if (i < n && fs::path(viewer.levelPath(i)).filename() == "1-1.map" &&
                        fs::path(viewer.levelPath(i)).parent_path().filename() == "CandyNights") {
                        std::swap(i, attractPool.back());
                        break;
                    }
            }
        }
        if (!attractPool.empty()) {
            pick = attractPool.back();
            attractPool.pop_back();
            lastAttractLevel = pick;
        }
    }
    viewer.setCleanLoadBackdrop(false);  // the title's attract rotation keeps its own look (its backdrop is the last picture)
    const Uint64 picked = timing ? SDL_GetPerformanceCounter() : 0;
    {
        // A menu backdrop: fade to blank and back in on the new theme, no loading card or bar. A guard, so an exception in the
        // load can never leave the quiet flag on for the next real level load.
        struct QuietLoadGuard {
            LevelViewer& v;
            explicit QuietLoadGuard(LevelViewer& viewerRef) : v(viewerRef) { v.setQuietLoad(true); }
            ~QuietLoadGuard() { v.setQuietLoad(false); }
        } quiet(viewer);
        // A damaged / vanished level in the pool: the next few picks instead, then the first level (never an empty title stage).
        for (int tries = 0; !viewer.openLevel(pick) && tries < 4; ++tries) {
            if (!attractPool.empty()) { pick = attractPool.back(); attractPool.pop_back(); }
            else pick = kAttractLevel;
        }
    }
    viewer.setCleanLoadBackdrop(true);
    const Uint64 opened = timing ? SDL_GetPerformanceCounter() : 0;
    viewer.newGame();
    viewer.setPlaying(false);  // peaceful camera pan on the title screen (Mario does not auto-walk or die)
    viewer.setDemo(false);
    if (title) {  // #90: "<name> by <author>" in the title's footer (the title ellipsises it)
        const std::string who = viewer.level().creator;
        title->setStageName(viewer.worldTitle() + (who.empty() ? std::string() : " by " + who));
    }
    demoTick = demoStuck = demoJump = 0;
    demoLastX = viewer.playerX();
    viewer.releaseInput();
    attractX = 0;
    viewer.setCamera(0, viewer.cameraY());
    // A living background (Anthony: "enemies and stuff should move like they do in the game, and things should animate"):
    // the world ticks exactly as in play with no player at all (LevelViewer::setScenery: Mario parked off the level, never
    // drawn, never hit, no input, no deaths, no music). Still not the demo: playing() stays false and nobody walks.
    viewer.setScenery(true);
    // No outline boxes for objects without art behind the title (the editor sets its own drawer on open).
    viewer.setPlaceholderDrawer([](const mvr::PlacedObject&, int, int) { return true; });
    if (timing) {
        const double ms = 1000.0 / SDL_GetPerformanceFrequency();
        SDL_Log("attract: pick=%.1f open=%.1f scenery=%.1f ms", (picked - started) * ms, (opened - picked) * ms,
                (SDL_GetPerformanceCounter() - opened) * ms);
    }
}

void AppContext::tickAttract() {
    attractFx.tick();
    if (attractFx.kind() == Fx::FadeOut && attractFx.finished()) {
        attractX = 0;
        if (viewer.demo()) openAttract();  // the demo starts over
        else { if (args.attractStyle.empty()) ++attractIdx; openAttract(); }  // next stage (a forced --attract-style stays)
        attractFx.start(Fx::FadeIn, 40);
        return;
    }
    // While the fade-out runs the world keeps ticking (the same demo input / muted tick / pan as before it), so the stage
    // never freezes into the black (A-87b); both FadeOut starts below are guarded by !attractFx.active(), so it runs once.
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
    mvr::Audio::get().setSeMuted(true);  // the world's sounds stay off behind the title
    viewer.tick();
    mvr::Audio::get().setSeMuted(false);
    viewer.takeEvent();  // nothing should come out of the scenery; never let one reach play
    const double maxX = std::max(0, viewer.level().widthTiles * 16 - mvr::screenLayout().worldW);
    attractX = std::min(attractX + kAttractSpeed, maxX);
    // panCamera keeps last tick's position, so the frames between ticks are interpolated: a sub-pixel pan in smooth (free)
    // rendering, whole pixels only in pixel mode (LevelViewer::render). setCamera reset both and stepped 1 px every 2 ticks.
    if (viewer.scenery()) viewer.panCamera(attractX, viewer.cameraY());
    else viewer.setCamera(attractX, viewer.cameraY());
    if ((attractX >= maxX || ++demoTick >= 60 * 20) && !attractFx.active()) attractFx.start(Fx::FadeOut, 40);
}

void AppContext::showIntro(bool afterDeath) {
    bool selecting = false;
    {  // the row of heroes uses the playing style's own sheets (the ones the level draws them with)
        SpriteSheet heads[5];
        for (size_t i = 0; i < character::kNames.size(); ++i) heads[i] = viewer.characterHead(character::kNames[i]);
        // Demo 2.1's character select (character::introPlan / introRoster [C]): a stage listing 2+ playable heroes gets the
        // blocking select, the first listed one highlighted; a stage listing nobody keeps the non-blocking card with every
        // playable hero and the Options choice (the roster rule, ours). After a death / time-up the hero is kept (flag +0x24).
        // Skip Stage Intro: no select and no forced first hero (the Options hero plays when the stage lists it).
        const character::IntroPlan plan = character::introPlan(
            viewer.stageListedCharacters(),
            [&](const std::string& who) { return viewer.characterAvailable(who) && viewer.styleRules().characterAllowed(who); },
            viewer.character(), afterDeath, config.skipStageIntro);
        const std::vector<int>& roster = plan.roster;
        selecting = plan.selecting;
        if (!plan.startAs.empty()) viewer.setCharacter(plan.startAs);  // 2.1 highlights (and starts as) the first listed hero
        intro.setRoster(roster);
        // The chosen hero can't play here: say so on the card instead of a silent swap (Beta 5.1), with the real reason (#10:
        // before, the note only showed when one hero was left and always blamed the level, so a style-locked Toad - NSMBU,
        // NSMBW, SMBLL... 13 styles - could swap with no word). Not while selecting: there the player picks.
        {
            const std::string chosen = character::normalize(config.character);
            std::string note;
            if (!afterDeath && !selecting && chosen != viewer.character())
                note = viewer.stageAllowsCharacter(chosen)
                           ? std::string(character::displayName(chosen)) + " is not in this style: playing as " + character::displayName(viewer.character())
                           : std::string("This level: ") + character::displayName(viewer.character()) + " only";
            intro.setForcedNote(note);
        }
        {  // a style with its own hero list (SMB1 Reimagined: Mario only): the others greyed under the hero, with the note
            std::vector<int> locked;
            if (!viewer.styleCharacterNote().empty())
                for (size_t i = 0; i < character::kNames.size(); ++i) {
                    const std::string who(character::kNames[i]);
                    if (viewer.characterAvailable(who) && !viewer.styleRules().characterAllowed(who)) locked.push_back(static_cast<int>(i));
                }
            intro.setStyleLocked(locked, locked.empty() ? std::string() : viewer.styleCharacterNote());
        }
        intro.setHeads(heads, viewer.textures());
    }
    intro.setHd(StyleCatalog::isHdStyle(viewer.dataDirs(), viewer.styleName()));  // HD style: the character art is smooth (hd-ui-art)
    const std::string credited = viewer.currentFile().empty() ? std::string() : creditedCreator(viewer.currentFile());  // a Discord level: its forum author
    intro.open(viewer.worldTitle(), viewer.lives(), viewer.infiniteLives(), credited.empty() ? viewer.level().creator : credited, viewer.character());
    intro.setSelecting(selecting);  // waits for the pick (StageIntroCard::setSelecting)
    // "WORLD 1-3" in the top strip: a run's place in it; a single stage only when its own file is numbered (as before #118)
    intro.setWorldLabel(mvr::StageIntroCard::worldLabelFor(run == Run::None ? viewer.worldName() : viewer.hudWorldName(), viewer.worldTitle()));
    intro.setAbilities(viewer.abilityFlags());  // ability cards along the bottom (GameStateStageIntro FUN_005e6c30)
    intro.setClearConditions(viewer.clearConditions());  // the clear condition card above them (ours, MM2)
    // A level made with a style pack this game does not have (Beta 6, "why are all levels just smb1"): say which built-in
    // style stands in for it (StyleCatalog::canonical picks the nearest one). Once per level open: this intro also runs after
    // every death and time-up, the note does not (LevelViewer::takeMissingPackNote).
    if (const std::string note = viewer.takeMissingPackNote(); !note.empty()) gameToasts.push(note);
    // A style marked as hard on the eyes says so once, before the level starts (ours: 2.1 has the setting, no reader found).
    if (!afterDeath && viewer.styleWarning() == 2) gameToasts.push("This style has very bright colours that can hurt your eyes");
    // Skip Stage Intro hides the card that says why another hero plays (the level's list or the style's own hero list, e.g.
    // NSMBU: "Mario,Costume"): say it in a toast instead of a silent swap (Beta 6.5, GitHub #10 "picking Toad plays as Mario").
    if (config.skipStageIntro && !afterDeath && character::normalize(config.character) != viewer.character())
        gameToasts.push(std::string("Playing as ") + character::displayName(viewer.character()) + ": " +
                        character::displayName(character::normalize(config.character)) +
                        (viewer.stageAllowsCharacter(character::normalize(config.character)) ? " is not in this style" : " is not in this level"));
    screen = config.skipStageIntro ? ScreenId::Play : ScreenId::Intro;
    // StageIntro starts with a 40-frame fade in (GameStateTitle.c:293, confirmed).
    if (screen == ScreenId::Intro) fx.start(Fx::FadeIn, 40);
    else fx.clear();
}

void AppContext::applyWorldPlace() {
    if (run != Run::None) return;  // a run sets its own place (openRunStage)
    const std::string file = viewer.currentFile();
    const std::string key = fs::path(file).lexically_normal().generic_string();
    ensurePacks();
    if (auto hit = worldPlaces.find(key); hit != worldPlaces.end()) {  // a retry: no rereading of the earlier stages
        viewer.setHudWorldLabel(hit->second.empty() ? std::string() : file, hit->second);
        return;
    }
    std::string label;
    for (const auto& p : packs)
        if (std::any_of(p.stages.begin(), p.stages.end(), [&](const std::string& s) { return fs::path(s).lexically_normal().generic_string() == key; })) {
            const int at = mvr::worldlabel::packPosition(p, file, [](const std::string& f) {
                try { return mvr::loadLevel(f).raw.value("NextStageName", std::string()); } catch (...) { return std::string(); }
            });
            label = mvr::worldlabel::packLabel(fs::path(file).stem().string(), at);
            break;
        }
    worldPlaces[key] = label;
    viewer.setHudWorldLabel(label.empty() ? std::string() : file, label);
}

void AppContext::startLevel(size_t index) {
    lastPlayed = index;
    stageFrames = 0;  // CLEAR TIME counts from here (a death keeps counting, as the run goes on)
    if (clearCheck) { clearRec.clear(); clearAlwaysRun = viewer.alwaysRun(); viewer.setInputRecorder(&clearRec); viewer.setStopAtGoal(true); }
    else viewer.setInputRecorder(nullptr);
    if (!clearCheck && run == Run::None) viewer.setStopAtGoal(false);  // a stop-at-goal left by the editor playtest must not leak into free play
    viewer.setPlaceholderDrawer(nullptr);
    if (!openLevelOrToast(index)) { backFromFailedLoad(); return; }  // missing / damaged file: a toast, back to the list
    loop.discardBacklog();  // N-32: the load time is not played as ticks (the clock / enemies never move unseen)
    applyWorldPlace();
    if (clearCheck) { beginLevelPlay(); return; }
    mvr::packs::PackList list;
    const auto dirs = mvr::packs::themePacksDirs();
    const bool haveList = !dirs.empty() && mvr::packs::cachedPackList(dirs.front() / ".list", list);
    const auto needs = mvr::packs::levelNeeds(viewer, args.dataDirs, haveList ? &list : nullptr);
    const bool styleMissing = !needs.styles.empty();
    const auto& missing = needs.costumes;
    const auto& ids = needs.ids;
    auto styleNames = [](const std::vector<std::string>& styles) {
        std::string names = mvr::StyleCatalog::displayName(styles.front());
        if (styles.size() == 2) names += " and " + mvr::StyleCatalog::displayName(styles.back());
        else if (styles.size() > 2) names += " and " + std::to_string(styles.size() - 1) + " more";
        return names;
    };
    std::string unavailable;
    if (!needs.unavailable.empty())
        unavailable = styleNames(needs.unavailable) + (haveList ? " unavailable in Theme Packs." : " missing. Check Theme Packs when online.");
    if (styleMissing || (!missing.empty() && costumeAsked.insert(viewer.currentFile()).second)) {
        // The whole download, as Welcome back and the needs question show it: each pack and what it requires, once.
        const uint64_t bytes = haveList ? packDownloadBytes(list, ids) : 0;
        const std::string size = bytes ? " (" + mvr::packs::sizeText(bytes) + ")" : std::string();
        std::string q;
        if (styleMissing) {
            q = "This level needs " + styleNames(needs.styles) + ".";
            if (!missing.empty()) q += "\nIts costumes too (optional: you can play without them).";
        } else {
            q = missing.size() == 1 ? "This level uses the " + std::string(mvr::costume::name(missing[0])) + " costume, which you don't have."
                                    : "This level uses " + std::to_string(missing.size()) + " costumes you don't have.";
            q += "\nYou can play without them.";
        }
        if (!unavailable.empty()) q += "\n" + unavailable;
        q += "\nDownload " + std::string(ids.size() == 1 ? "it" : "them") + " now" + size + "?";
        // Never a dead end (Beta 7 review): "Play anyway" plays it as it loaded (the fallback look); Download (the first,
        // main button, like Welcome back) fetches the packs, and with a style missing goes back to the list until it arrives.
        askYesNo(q, "Play anyway", "Download" + size, [this, ids, styleMissing](bool yes) {
            askOverHub = false;
            if (yes) {
                if (packFetch.start(ids)) gameToasts.push("Downloading...", false);
                else gameToasts.push("Another download is running. Try again when it finishes.", true);
            }
            if (yes && styleMissing) { backFromFailedLoad(); return; }  // its style comes first: back to the list meanwhile
            beginLevelPlay();
        }, mvr::kit::Icon::Cloud, /*yesFirst*/ true);
        // Over the list it was opened from (review: not a bare level background): the hub / My Levels stays drawn behind.
        // Set after askYesNo, which clears it for every other question.
        askOverHub = levelsHub && (playFrom == PlayFrom::Levels || playFrom == PlayFrom::MyLevels);
        return;
    }
    if (!unavailable.empty()) gameToasts.push(unavailable, true);
    beginLevelPlay();
}

void AppContext::beginLevelPlay() {
    viewer.setPlaying(true);
    viewer.releaseInput();
    attractFx.clear();
    showIntro();
}

// A stage that could not be opened (the caller already put up the toast): nothing playing, back where play was started
// from, with leavePlay's routing: a run (adventure / pack / challenge / tutorial) to its map or picker, the editor's
// play-test back into the editor when its file opens, the LEVELS hub tab, MY LEVELS, else the title.
void AppContext::backFromFailedLoad() {
    clearCheck = false;
    viewer.setInputRecorder(nullptr);
    viewer.setStopAtGoal(false);
    viewer.setPlaying(false);
    viewer.setDemo(false);
    viewer.releaseInput();
    attractStale = true;
    const PlayFrom from = playFrom;
    if (run == Run::Adventure && worldMap.areas.empty()) {  // no world map: openMap would replay this course at once (a loop)
        playFrom = PlayFrom::Title;
        endRun();
        openAttract();
        fx.start(Fx::FadeIn, 40);
        openSlots();
        return;
    }
    if (run != Run::None) { playFrom = PlayFrom::Title; runToPicker(); return; }  // endRun, then its map / picker
    endRun();
    if (from == PlayFrom::Editor) {
        const std::string file = viewer.currentFile();
        const bool toMine = editorToMyLevels;
        if (!file.empty() && mvr::LevelViewer::canOpen(file) && openInEditor(file, fromHub)) { editorToMyLevels = toMine; return; }
    }
    playFrom = PlayFrom::Title;
    if (levelsHub && from == PlayFrom::Levels) { levelsHub->resume(); screen = ScreenId::Levels; }
    else if (levelsHub && from == PlayFrom::MyLevels) openMyLevels();
    else { toTitle(false); return; }
    fx.start(Fx::FadeIn, 20);
}
// Title -> StageIntro: circle closing on the screen centre, 30 frames (FUN_004E46F0, confirmed).
void AppContext::startFromTitle(size_t index) {
    transition(Fx::CircleClose, 30, [&, index] { viewer.newGame(); startLevel(index); });
}
// During a clear check: restart on a failure, finish on the goal. Returns Event::None once it has handled the event.
mvr::LevelViewer::Event AppContext::clearCheckEvent(mvr::LevelViewer::Event ev) {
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
            if (!mvr::levelFileToCode(file, code, err, mvr::kLatestLevelCodeVersion, mvr::profile::uploadName())) {
                msg = "Clear check passed, but the level could not be read: " + err;
            } else {
                mvr::ClearProof proof;
                proof.frames = static_cast<int>(rec.size());
                proof.fps = mvr::kClearFps;
                proof.clearMs = static_cast<int>(rec.size() * 1000 / mvr::kClearFps);
                // The game re-plays its own recording first: only a replay that really clears goes to the server.
                // Always run (N-28): the recording has the raw buttons; the replay plays with the option as it was at the start.
                const bool alwaysRun = clearAlwaysRun;
                const bool replays = mvr::verifyReplay(viewer, idx, rec, why, alwaysRun);
                if (replays) { proof.replay = mvr::encodeReplay(rec); proof.alwaysRun = alwaysRun; }
                onlineStore->saveProof(mvr::levelCodeCrc(code), proof);
                char t[32];
                std::snprintf(t, sizeof t, "%.1f", proof.clearMs / 1000.0);
                msg = std::string("Clear check passed in ") + t + " s. You can upload it now." +
                      (replays ? "" : " (replay not checked: " + why + ")");
            }
            viewer.setPlaying(false);
            levelsHub->resume();
            levelsHub->notify(msg);
            screen = ScreenId::Levels;
            fromHub = false;
        });
        return E::None;
    }
    // Died, TimeUp or GameOver: start the check again from the beginning.
    transition(Fx::FadeOut, 20, [&] { viewer.newGame(); startLevel(lastPlayed); });
    return E::None;
}
// --- Stage Pack / Challenge runs ---
void AppContext::ensurePacks() {
    if (levelsHub && levelsHub->packImports() != packImportsSeen) {  // a .zip imported in Levels
        packImportsSeen = levelsHub->packImports();
        packsScanned = false;
    }
    if (packsScanned) return;
    packs = mvr::scanStagePacks(args.dataDirs, saveDir);
    worldPlaces.clear();  // pack places follow the packs now installed
    packsScanned = true;
}

void AppContext::endRun() {
    viewer.setHudWorldLabel("", "");  // the pack's "1-3" ends with the run: the same file opened later reads "1-1" (#118)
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
}
std::string AppContext::levelSourceId(const std::string& path) const {
    const fs::path p(path);
    if (mvr::isInFolder(path, (fs::path(saveDir) / "Downloaded").string())) {
        const std::string stem = p.stem().string();  // "<Title> [<ID>]" (LevelsHub keeps that name for ONLINE)
        const size_t a = stem.rfind('['), b = stem.rfind(']');
        if (a != std::string::npos && b != std::string::npos && b > a + 1) return "online:" + stem.substr(a + 1, b - a - 1);
        return "online:" + stem;
    }
    std::error_code ec;
    const fs::path full = fs::weakly_canonical(p, ec);
    for (const std::string& d : args.dataDirs) {
        const fs::path root = fs::weakly_canonical(fs::path(d), ec);
        const fs::path rel = full.lexically_relative(root);
        if (!rel.empty() && *rel.begin() != "..")
            return "official:" + (root.filename() / rel).generic_string();
    }
    return "official:" + p.filename().generic_string();
}

void AppContext::openStageClear() {
    const std::string file = viewer.currentFile();
    const int64_t ms = static_cast<int64_t>(stageFrames) * 1000 / 60;  // the game runs 60 ticks a second
    StageRecords::Result rec;
    if (!file.empty()) {
        char day[16] = "";
        const std::time_t now = std::time(nullptr);
        if (const std::tm* t = std::localtime(&now)) std::strftime(day, sizeof day, "%Y-%m-%d", t);
        rec = stageRecords.add(StageRecords::keyFor(file), ms, viewer.score(), character::displayName(viewer.character()), day);
        if (!stageRecords.save()) SDL_Log("Could not save the stage records");
    } else {
        rec.best = {ms, viewer.score(), {}};  // a new, unsaved level: shown, not kept
    }
    // The level's own name, never the downloaded file's "[online id]" (displayNameFor via worldTitle; Anthony, Beta 6).
    const std::string title = viewer.worldTitle();
    const std::string back = backLabel();  // where the stage was started from (Anthony)
    stageClear.open(title, ms, viewer.score(), rec, back, !file.empty());
    {  // the clear conditions' results ("Collect 50 coins   50 / 50"), as Mario was at the goal (ours, MM2)
        std::vector<mvr::clearui::ResultRow> rows;
        for (const mvr::clearcond::Condition& c : viewer.clearConditions())
            rows.push_back(mvr::clearui::resultRow(c, viewer.clearProgress(), viewer.clearGoalLive()));
        stageClear.setConditionRows(std::move(rows));
    }
    screen = ScreenId::StageClear;
}

void AppContext::leaveClearedStage() { leavePlay(); }

std::string AppContext::backLabel() const {
    switch (run) {
        case Run::Adventure: return "Back to World map";
        case Run::Pack: return "Back to Stage Packs";
        case Run::Challenge: return "Back to Challenge";
        case Run::Tutorial: return "Back to title";
        default: break;
    }
    switch (playFrom) {
        case PlayFrom::Levels:
            return levelsHub && levelsHub->tab() == mvr::LevelsHub::Tab::Online ? "Back to Online" : "Back to Levels";
        case PlayFrom::MyLevels: return "Back to My Levels";
        case PlayFrom::Editor: return "Back to editor";
        default: return "Go to Title";  // only a stage started from the title itself (Demo 2.1's "Go to Title")
    }
}

void AppContext::leavePlay() {
    const PlayFrom from = playFrom;
    const std::string file = viewer.currentFile();
    if (run == Run::None && from == PlayFrom::Editor && !file.empty()) {  // back into the editor on the level (its own fade)
        const bool toMine = editorToMyLevels;
        viewer.setStopAtGoal(false);
        openInEditor(file, fromHub);
        editorToMyLevels = toMine;  // leaving the editor still goes where it was opened from
        return;
    }
    transition(Fx::FadeOut, 30, [this, from, file] {
        const Run was = run;
        viewer.setStopAtGoal(false);
        if (was == Run::None && levelsHub && (from == PlayFrom::Levels || from == PlayFrom::MyLevels)) {
            // b6-exithang (Anthony: "died, tried exiting a level, not responding ... it went to another level"): straight
            // back to the list. toTitle() here loaded a random title stage (openAttract: a full blocking level load, seconds
            // for a big Wonder / SM64 one) that the hub then covered. The played stage stays in the viewer, stopped; the
            // title stage loads when a screen that shows it comes up (attractStale, AppContext::tick / Levels Back).
            playFrom = PlayFrom::Title;
            viewer.newGame();
            viewer.setPlaying(false);
            viewer.setDemo(false);
            viewer.releaseInput();
            attractStale = true;
            if (from == PlayFrom::Levels) { levelsHub->resume(); screen = ScreenId::Levels; }  // same tab and row
            else openMyLevels(file);                                                         // on the level just played
            fx.start(Fx::FadeIn, 40);
            return;
        }
        toTitle(false);
        if (was != Run::None) runToPicker();  // its own list (progress lost)
    });
}

// The title's Create tile and the editor's way back (Beta 5, Anthony: the separate MY LEVELS screen had no Back and "felt
// weird"): the LEVELS hub's MY LEVELS tab, one screen and one code path with LEVELS > My levels. Its Back pill goes to the
// title, where both ways in start.
void AppContext::openMyLevels(const std::string& focusPath) {
    if (!levelsHub) return;
    levelsHub->openMine(focusPath);
    fromHub = true;
    screen = ScreenId::Levels;
}

bool AppContext::openInEditor(const std::string& path, bool backToHub) {
    editorToMyLevels = false;  // MY LEVELS sets it again after this call
    if (path.empty()) return false;
    std::string target = path;
    bool copied = false;
    if (!mvr::isInFolder(path, saveDir)) {  // not the player's own: edit a marked copy, never the shipped file
        const mvr::FileResult r = mvr::copyForEditing(path, saveDir, levelSourceId(path));
        if (!r.ok) {
            SDL_Log("Open in Editor: %s", r.error.c_str());
            return false;
        }
        target = r.path;
        copied = true;
        if (levelsHub) levelsHub->rescanMine();
    }
    fadeThrough([this, target, copied, backToHub] {
        endRun();
        clearCheck = false;
        fromHub = backToHub;
        viewer.setPlaying(false);
        if (!openLevelOrToast(viewer.addLevelFile(target))) {  // missing / damaged: a toast, the editor never opens on nothing
            if (backToHub && levelsHub) { levelsHub->resume(); screen = ScreenId::Levels; }
            else { title->showMenu(); screen = ScreenId::Title; }
            return;
        }
        editor->open();
        if (copied) editor->notice("Editing a copy: " + fs::path(target).stem().string());
        screen = ScreenId::Editor;
    });
    return true;
}

// Opens a run's stage (stage intro next). keepPower: Mario's power-up carries over (lives / score always do).
// The HUD's world label of a run's stage (#118): the pack's own numbering when the file is named like "1-3", else its place
// in the run ("1-<n>": a pack is one world); an adventure course its world-course; challenge / tutorial stages "1-1".
std::string AppContext::runStageLabel(const std::string& path) const {
    if (run == Run::Adventure && advCourse >= 0 && advCourse < static_cast<int>(advPath.courses.size())) {
        const auto& c = advPath.courses[static_cast<size_t>(advCourse)];
        return std::to_string(c.world) + "-" + std::to_string(c.level);
    }
    if (run != Run::Pack) return {};
    const std::string stem = fs::path(path).stem().string();
    const bool numbered = !stem.empty() && stem.size() <= 5 && std::isdigit(static_cast<unsigned char>(stem.front())) &&
                          std::all_of(stem.begin(), stem.end(), [](char ch) { return std::isdigit(static_cast<unsigned char>(ch)) || ch == '-'; });
    return numbered ? stem : "1-" + std::to_string(std::max(1, packStageNo));
}

void AppContext::openRunStage(const std::string& path, bool keepPower) {
    if (run == Run::Pack && path != runStage) ++packStageNo;  // a retry after a death keeps the number
    runStage = path;
    viewer.setStopAtGoal(true);
    const size_t idx = viewer.addLevelFile(path);
    lastPlayed = idx;
    viewer.setPlaceholderDrawer(nullptr);
    if (keepPower) viewer.openNextStage(idx);
    else viewer.openLevel(idx);
    viewer.setHudWorldLabel(viewer.currentFile(), runStageLabel(path));  // the HUD's "1-3" (#118)
    if (viewer.loadFailed()) {  // a pack / adventure / tutorial stage file missing or damaged: a toast, never a crash
        gameToasts.push(viewer.loadError() == mvr::LevelViewer::kOutOfMemoryError ? viewer.loadError()
                                                                                    : mvr::LevelViewer::openErrorText(path), true);
        backFromFailedLoad();
        return;
    }
    viewer.setPlaying(true);
    viewer.releaseInput();
    attractFx.clear();
    showIntro();
}

bool AppContext::startPack(size_t i) {
    ensurePacks();
    const std::string first = i < packs.size() ? mvr::firstStage(packs[i]) : std::string();
    if (first.empty()) return false;
    packIndex = i;
    run = Run::Pack;
    runStage.clear();
    packStageNo = 0;  // openRunStage counts the stages of this run (the HUD's "1-<n>", #118)
    fromHub = false;
    viewer.setTimePercent(100);
    transition(Fx::CircleClose, 30, [&, first] { viewer.newGame(); openRunStage(first, false); });
    return true;
}

void AppContext::openPackPicker() {
    ensurePacks();
    packScreen.open(packs, static_cast<int>(packIndex));
    screen = ScreenId::StagePack;
}

void AppContext::openChallenge() {
    // Mario Core can be installed after launch. Resolve its optional sheet on entry.
    for (const auto& dir : args.dataDirs) {
        const auto sprites = fs::path(dir) / "Resources" / "Sprite";
        if (mvr::vfs::exists(sprites / "ChallengeMode.png")) {
            menuTex->pin("ChallengeMode", sprites.generic_string());
            break;
        }
    }
    challengeScreen.open(&records, config.challengeNoHd, screens::Title::lanAvailable());
    screen = ScreenId::Challenge;
}
// --- Classic Adventure (1.0 Beta 4, ours) ---
void AppContext::ensureAdvPath() {
    if (advPathBuilt) return;
    ensurePacks();
    // Only the real Classic pack (Beta 7 review): the base game's default pack is Candy Nights, whose stages are also named
    // 1-1.., and Adventure is Classic's campaign.
    for (const mvr::StagePackInfo& p : packs)
        if (p.hasPackFile && std::filesystem::path(p.dir).filename() == "Classic") { advPath = mvr::adventure::buildPath(p); break; }
    advPathBuilt = true;
}

void AppContext::openSlots() {
    ensureAdvPath();
    if (advPath.courses.empty()) { startFromTitle(0); return; }  // no Classic pack in the data: the old NEW GAME
    saves.load();
    const int last = saves.lastPlayedSlot();
    slotScreen.open(saves, advPath, last >= 0 ? last : 0);
    screen = ScreenId::Adventure;
}
// Autosave: the slot takes the viewer's lives, coins, score and power-up (takeStats) and the time played.
void AppContext::saveAdventure(bool takeStats) {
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
}
// Starts course `course` of the open slot with the slot's lives, coins, score and power-up.
void AppContext::playCourse(int course) {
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
        if (run != Run::Adventure) return;  // the course file failed (toast, back to the map): the armed card and the save stay
        viewer.setPowerState(s.big, s.form);
        // The Shop card picked on the map (ours): used up here when this course allows it, else it stays in the inventory.
        mvr::adventure::Slot& live = saves.slot(advSlot);
        if (live.armedCard &&
            mvr::mapshop::cardUsable(live.armedCard, viewer.abilitiesRestricted(), !viewer.clearConditions().empty(), viewer.abilityFlags())) {
            viewer.grantAbility(mvr::mapshop::useArmed(live));
            intro.setAbilities(viewer.abilityFlags());  // the intro's cartridge row shows the card too
            saveAdventure(false);
        }
    });
}
// The slot's world map: cleared courses re-sync the revealed paths (older saves), Mario on his saved node.
void AppContext::openMap() {
    if (!worldMapTried) {
        worldMapTried = true;
        // The data-driven map first: Super Mario Bros. Deluxe's world map, ripped from the player's own ROM into a game data
        // folder (WorldMaps/smbdx/map.json, tools/worldmap/smbdx_rip); else our own classic map. Later a stage pack names its own.
        if (!mvr::worldmap::loadById(args.dataDirs, "smbdx", worldMap) &&
            !mvr::worldmap::load(mvr::changelog::searchDirs(), "classic.json", worldMap))
            SDL_Log("World map not found (WorldMaps/smbdx or Ours/WorldMap/classic.json): playing courses in order");
        mapScreen.loadArt(window.renderer(), mvr::changelog::searchDirs());
        mapScreen.loadMario(spriteDir);
        { SpriteSheet cards; if (mvr::abilities::loadImprovedSheet(args.dataDirs, cards)) mapScreen.setCards(std::move(cards)); }  // the Shop's card pictures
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
    mapScreen.setShop(&s);  // the Shop spends this slot's banked coins (game/levels/MapShop.h)
    screen = ScreenId::Map;
}
// A yes / no question over the current screen; `then` gets the answer (the screen it sets is the next one).
void AppContext::importOldLevels() {
    static const char kFilter[] = "Mario Multiverse (Mario.exe or a level)\0*.exe;*.mmr;*.sfmb_map;*.map\0All files\0*.*\0";
#ifdef __ANDROID__  // the picker hands over single files, and this needs the old game's whole folder
    const std::string picked;
    (void)kFilter;
#else
    const std::string picked = mvr::openFileDialog("Import from an older version: pick its Mario.exe",
                                                   std::string(kFilter, sizeof kFilter), "");
#endif
    if (picked.empty()) {
#ifdef _WIN32
        levelsHub->notify("Import: nothing picked");
#else
        levelsHub->notify("Import: copy the old game's Resources/Map levels into MyLevels (no file picker here)");
#endif
        return;
    }
    const mvr::importold::Result res = mvr::importold::importLevels(mvr::importold::findRoot(picked), saveDir, args.dataDirs);
    if (res.levels + res.downloaded > 0) levelsHub->resume();
    levelsHub->notify(res.summary());
}

void AppContext::askYesNo(const std::string& q, const std::string& no, const std::string& yes, std::function<void(bool)> then,
                          mvr::kit::Icon icon, bool yesFirst) {
    ask.open(q, no, yes, icon, yesFirst);
    askOverHub = false;  // only the missing-pack question is drawn over the hub (startLevel sets it after this call)
    askThen = std::move(then);
    screen = ScreenId::Ask;
}

bool AppContext::openLevelOrToast(size_t index) {
    if (viewer.openLevel(index)) return true;
    const std::string path = index < viewer.levelCount() ? viewer.levelPath(index) : std::string();
    gameToasts.push(viewer.loadError() == mvr::LevelViewer::kOutOfMemoryError ? viewer.loadError()
                                                                                : mvr::LevelViewer::openErrorText(path), true);
    attractStale = true;  // the viewer holds an empty stage now: the title stage loads again where a screen shows it
    return false;
}

bool AppContext::tutorialReady() {
    if (!tutTried) {
        tutTried = true;
        tutLoaded = mvr::tutorial::load(mvr::changelog::searchDirs(), tutScript, tutPath);
        if (!tutLoaded) SDL_Log("Tutorial level not found (Ours/Tutorial/tutorial.json)");
    }
    return tutLoaded;
}
// The tutorial level as a run of its own; `then` runs when it ends (cleared, game over or Go to Title = skipped).
void AppContext::startTutorial(std::function<void()> then) {
    if (!tutorialReady()) { if (then) then(); return; }
    endRun();
    afterTutorial = std::move(then);
    run = Run::Tutorial;
    fromHub = false;
    tutTracker.reset();
    tutTip = -1;
    viewer.setTimePercent(100);
    transition(Fx::CircleClose, 30, [&] { viewer.newGame(); openRunStage(tutPath, false); });
}
// The first time Adventure or LEVELS is picked: offer the tutorial once (config "TutorialOffered").
void AppContext::offerTutorial(std::function<void()> then) {
    if (config.tutorialOffered || !tutorialReady()) { then(); return; }
    config.tutorialOffered = true;
    if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
    askYesNo("First time here? Play the short tutorial?", "No, skip it", "Yes, show me!", [&, then](bool yes) {
        if (yes) startTutorial(then);
        else then();
    });
}

void AppContext::openPlanet(bool won) {
    planetScreen.open(challenge, won);
    screen = ScreenId::Planet;
}
// ChallengeSummary: the run's score (stages cleared) goes to the local leaderboard.
void AppContext::finishChallenge(const std::string& head) {
    const int cleared = challenge.clearedCount();
    const bool best = records.submit(challenge.difficulty(), challenge.lifeMode(), cleared, mvr::formatDate(std::time(nullptr)));
    if (best && !records.save()) SDL_Log("Could not save the challenge records");
    summary.open(head, {std::string(mvr::challengeDifficultyName(challenge.difficulty())) + "  " +
                            mvr::challengeLifeModeName(challenge.lifeMode()),
                        "Cleared " + std::to_string(cleared) + (best ? "  New best!" : ""),
                        "Score " + std::to_string(viewer.score())},
                 std::max(1, challenge.planet() - int(challenge.finished())), int(challenge.difficulty()));
    challenge.end();
    screen = ScreenId::Summary;
}
// Back from a run to its picker, the attract stage behind it.
void AppContext::runToPicker() {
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
        screen = ScreenId::Title;
        if (then) then();
    } else openPackPicker();
}

void AppContext::toTitle(bool pressStart) {
    playFrom = PlayFrom::Title;
    openAttract();
    if (pressStart) title->reset();
    else title->showMenu();
    screen = ScreenId::Title;
    fx.start(Fx::FadeIn, 40);  // ours
}

void AppContext::openOptions(ScreenId from) {
    options.config = config;
    options.alwaysRunLocked = clearCheck;  // N-28: the clear check's replay keeps the Always run it started with
    // Beta 6 #24a (roster rule): in a level (the pause menu) Peach is offered only where that style has a real Peach sheet;
    // from the title / main menu, when any installed style ships one (she is then played only in those styles).
    if (from == ScreenId::Pause) {
        options.peachAvailable = viewer.characterAvailable("Peach") && viewer.styleRules().characterAllowed("Peach");
        options.yellowToadAvailable = viewer.characterAvailable("YellowToad");
        options.toadAvailable = viewer.characterAvailable("Toad");
    } else {
        options.yellowToadAvailable = true;  // from the title: he plays in every style with his art
        // Beta 7 base game: no installed style has a Toad sheet (CandyArcade ships without them) until a style pack brings one.
        // Not cached, so the Toads come back right after a pack install; the first sheet found ends the look.
        // Where LevelViewer's roster lift looks too: each style's own sheets (a borrowed hero folder, NSMBWii for NSMBW, is a
        // style of its own here) and the shared Resources/Sprite of every data folder (SMBLL borrows from it).
        bool toadAny = false;
        for (const std::string& root : args.dataDirs)
            if (mvr::vfs::exists(fs::path(root) / "Resources" / "Sprite" / "ToadSmall.sprite")) { toadAny = true; break; }
        if (!toadAny) {
            const StyleCatalog& cat = viewer.catalog();
            for (const std::string& style : cat.styles()) {
                for (const std::string& dir : cat.spriteDirs(style))
                    if (mvr::vfs::exists(fs::path(dir) / "ToadSmall.sprite")) { toadAny = true; break; }
                if (toadAny) break;
            }
        }
        options.toadAvailable = toadAny;
        if (peachInAnyStyle < 0) {
            peachInAnyStyle = 0;
            const StyleCatalog& cat = viewer.catalog();
            for (const std::string& style : cat.styles()) {
                for (const std::string& dir : cat.spriteDirs(style))
                    if (mvr::vfs::exists(fs::path(dir) / "PeachSmall.sprite")) { peachInAnyStyle = 1; break; }
                if (peachInAnyStyle) break;
            }
        }
        options.peachAvailable = peachInAnyStyle == 1;
    }
    options.open();
    optionsReturn = from;
    screen = ScreenId::Options;
}
// The profile icon every online upload carries (empty icon = a blank, unpainted avatar: none is sent).
void AppContext::syncCreator() {
    const mvr::profile::Profile& pr = mvr::profile::current();
    bool painted = false;
    for (int i = 0; i < pr.avatar.w * pr.avatar.h && !painted; ++i)
        painted = mvr::pixelart::channel(pr.avatar.get(i % pr.avatar.w, i / pr.avatar.w), 3) != 0;
    onlineService->setCreator(painted ? mvr::pixelart::encode(pr.avatar) : std::string(), mvr::profile::avatarBgArgb(pr.avatarBg),
                             mvr::profile::uploadName());
}

void AppContext::saveConfig() {
    if (!config.save(configPath)) SDL_Log("Could not save %s", configPath.c_str());
    syncCreator();  // the profile (name, icon) may have changed
}
bool AppContext::useDataDirsNow(const std::vector<std::string>& arrived) {
    std::vector<std::string> dirs = args.dataDirs;
    for (const std::string& d : arrived)
        if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);  // after the others: the primary stays first
    if (dirs == args.dataDirs) return false;
    args.dataDirs = dirs;
    viewer.setDataDirs(dirs);
    if (levelsHub) levelsHub->setDataDirs(dirs);
    thumbViewer.reset();  // made again from args.dataDirs when a picture is next needed
    for (const std::string& d : arrived) SDL_Log("Data folder added while running: %s", d.c_str());
    return true;
}

std::optional<mvr::LevelsHub::PackOffer> AppContext::packOfferFor(const std::vector<std::string>& styles, const std::vector<int>& costumes) const {
    if (styles.empty() && costumes.empty()) return std::nullopt;
    const auto dirs = mvr::packs::themePacksDirs();
    if (dirs.empty()) return std::nullopt;
    const auto cache = dirs.front() / ".list";
    mvr::packs::PackList list;
    mvr::LevelsHub::PackOffer o;
    if (!mvr::packs::cachedPackList(cache, list)) {
        o.packId = mvr::LevelsHub::kCheckCatalog;
        o.title = styles.empty() ? "Check for optional costumes?" : "Check for required styles?";
        for (const auto& style : styles) o.names.push_back(mvr::StyleCatalog::displayName(style));
        for (int n : costumes) o.costumeNames.push_back(mvr::costume::name(n));
        return o;
    }
    auto icon = [&](const mvr::packs::ListEntry& entry) {
        std::error_code ec;
        const auto path = cache / "icons" / (entry.id + "-" + entry.version + ".png");
        return fs::is_regular_file(path, ec) ? path.string() : std::string();
    };
    // A pack's short name: "Mario Core (shared sounds, music and SMB)" -> "Mario Core".
    auto shortName = [](const mvr::packs::ListEntry& p) {
        const std::string n = p.name.empty() ? p.id : p.name;
        const size_t cut = n.find(" (");
        return cut == std::string::npos ? n : n.substr(0, cut);
    };
    if (!styles.empty()) {
        // A downloadable main style cannot make a stage playable if an
        // area requires an unlisted style. Report that exact dependency.
        for (const auto& style : styles) {
            if (list.findStyle(style)) continue;
            o.title = style;  // no packId: manual import required
            return o;
        }
        const auto* first = list.findStyle(styles.front());
        o.packId = first->id;
        o.title = shortName(*first);
        o.styleIcon = icon(*first);
    }
    // Every pack the download brings (the pack, then what it requires that is not installed), as the prompt lists them.
    std::vector<std::string> seen;
    std::function<void(const std::string&)> add = [&](const std::string& id) {
        if (std::find(seen.begin(), seen.end(), id) != seen.end() || missingPacks({id}).empty()) return;
        seen.push_back(id);
        if (const mvr::packs::ListEntry* p = list.find(id)) {
            o.names.push_back(shortName(*p));
            for (const std::string& r : p->requires_) add(r);
        }
    };
    for (const auto& s : styles) {
        const auto* entry = list.findStyle(s);
        if (!entry || std::find(o.ids.begin(), o.ids.end(), entry->id) != o.ids.end()) continue;
        if (missingPacks({entry->id}).empty()) continue;
        o.ids.push_back(entry->id);
        add(entry->id);
    }
    if (o.ids.size() > 1) o.title = std::to_string(o.ids.size()) + " style packs";
    // A main pack waiting for restart must not hide a missing subarea pack.
    // Offer all remaining downloads before asking for a restart.
    if (!styles.empty() && o.ids.empty()) {
        o.restart = true;
        return o;
    }
    if (!o.ids.empty() && o.packId != o.ids.front()) {
        const auto* next = list.find(o.ids.front());
        o.packId = o.ids.front();
        if (next) {
            if (o.ids.size() == 1) o.title = shortName(*next);
            o.styleIcon = icon(*next);
        }
    }
    const uint64_t requiredBytes = packDownloadBytes(list, o.ids);
    if (requiredBytes) o.requiredSize = mvr::packs::sizeText(requiredBytes);
    auto all = o.ids;
    for (int n : costumes) {
        const auto id = mvr::costume::packId(n);
        const auto* e = list.find(id);
        if (!e || e->kind != "costume" || missingPacks({id}).empty()) continue;
        if (o.costumeIcon.empty()) o.costumeIcon = icon(*e);
        o.optionalIds.push_back(id);
        o.costumeNames.push_back(mvr::costume::name(n));
        all.push_back(id);
    }
    if (all.empty()) return std::nullopt;
    if (o.packId.empty()) o.packId = all.front();
    if (!o.optionalIds.empty()) o.title = o.ids.empty() ? "Costumes" : "Extra content";
    if (const uint64_t bytes = packDownloadBytes(list, all)) {
        o.size = mvr::packs::sizeText(bytes);
        // Two totals rounded to tenths of a megabyte often look identical for small costume packs.
        if (bytes > requiredBytes && o.size == o.requiredSize) {
            o.size += " (includes " + mvr::packs::sizeText(bytes - requiredBytes) + " of costumes)";
            o.requiredSize.clear();
        }
    }
    return o;
}

// Options > Wonder 3D backgrounds > "Restart now" (Anthony: "Shouldn't it restart it for me?"): save the config, start a
// new copy (same exe, arguments and working folder), then quit the normal way. If it fails the game keeps running.
bool AppContext::restartGame() {
    mvr::relaunch::Plan plan = mvr::relaunch::launchPlan();
    plan.args = mvr::packs::withoutPackFiles(plan.args, launchValueFlags());  // a game opened by double-clicking a .mvrpack: restart without it (review)
    const bool started = mvr::relaunch::restart([this] {
        const bool ok = config.save(configPath);
        if (!ok) SDL_Log("Could not save %s", configPath.c_str());
        return ok;
    }, plan);
    if (started) quit = true;
    else gameToasts.push("Could not restart the game. Close it and start it again to apply.", true);
    return started;
}
// A server was chosen (known list or typed): remember it, point the online code at it, forget the old server's list.
void AppContext::useServer(const std::string& url) {
    config.onlineServer = url;
    options.config.onlineServer = url;
    onlineCfg.onlineServer = url;
    saveConfig();
    onlineService->setBase(url);
    levelsHub->onlineServerChanged();
    serverScreen.setCurrent(url);
    serverScreen.setStatus(mvr::serverIsSecure(url) ? "Saved. Press Test connection." : "Saved. This address is not encrypted (http). Press Test connection.");
    options.setOnlineStatus("tap to test", "");
}

void AppContext::openServerScreen() {
    serverScreen.open(mvr::loadKnownServers(mvr::changelog::searchDirs(), mvr::vfs::userDir()), onlineCfg.onlineServer);
    screen = ScreenId::Server;
}
// Avatar painter (R6, ours): Save keeps the picture as the profile's avatar and returns to the profile screen;
// Esc / Cancel returns without saving.
void AppContext::handleAvatar(const SDL_Event& e) { avatarResult(avatarPaint.handleEvent(e)); }

void AppContext::avatarResult(mvr::PixelArtEditor::Result r) {
    switch (r) {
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
            screen = ScreenId::PickIcon;
            break;
        }
        case mvr::PixelArtEditor::Result::Cancel:
            avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
            screen = ScreenId::PickIcon;
            break;
        case mvr::PixelArtEditor::Result::None: break;
    }
}

void AppContext::openPaint(int slot) {  // C1b: open the painter on slot slot (-1 = a new one, starting from the current avatar)
    paintSlot = slot;
    nlohmann::json pictures = nlohmann::json::array();
    const mvr::profile::Profile& cur = mvr::profile::current();
    pictures.push_back(mvr::pixelart::makeEntry("Avatar", slot >= 0 && slot < static_cast<int>(cur.slots.size()) ? cur.slots[static_cast<size_t>(slot)] : cur.avatar));
    if (avatarPaint.open(pictures, 0)) screen = ScreenId::Avatar;
}

void AppContext::openPause() {
    viewer.releaseInput();
    {  // Edit level (Open in Editor): not in a Challenge (a scored run), not for a stage that has no file
        const std::string file = viewer.currentFile();
        pause.setEditable(!file.empty() && run != Run::Challenge, !file.empty() && !mvr::isInFolder(file, saveDir));
        pause.setBackLabel(backLabel());  // "Back to Levels" / "Back to My Levels" / ... / "Go to Title"
        // The level card under PAUSE (which level this is): title, creator, where it is from and the sub-area Mario is in.
        // Its own saved name, else the file name without a downloaded level's " [online id]" (displayNameFor via worldTitle, the
        // same as the intro card, the clear screen, the hub and the editor; Anthony: "random ass code shouldn't show").
        const std::string title = viewer.worldTitle();
        const std::string credited = file.empty() ? std::string() : creditedCreator(file);  // a Discord level: its forum author
        std::string where;
        if (run == Run::Pack && packIndex < packs.size()) where = "Stage pack: " + packs[packIndex].name;
        else if (run == Run::Adventure) where = "Adventure: " + advPath.packName;
        else if (run == Run::Challenge) where = "Challenge";
        else if (run == Run::Tutorial) where = "Tutorial";
        else if (!file.empty() && mvr::isInFolder(file, (fs::path(saveDir) / "Downloaded").string())) where = "Online level";
        else if (playFrom == PlayFrom::MyLevels) where = "My Levels";
        if (viewer.stage() > 0) where += (where.empty() ? "" : "  -  ") + std::string("Sub-area ") + std::to_string(viewer.stage());
        pause.setLevelInfo(title, credited.empty() ? viewer.level().creator : credited, where);
    }
    pause.open();
    mvr::playSE(pause.sound());  // "Pause" (GameStatePause::vfunction3, confirmed)
    screen = ScreenId::Pause;
    ui = {};
}

UiSkin& AppContext::playSkin() {
    const std::string key = viewer.styleName();
    if (key != packUiKey) {  // the file lookup runs once per style, not every frame
        packUiKey = key;
        packUiWant.clear();
        for (const std::string& d : viewer.styleSpriteDirs())
            if (vfs::exists(fs::path(d) / "UIElement.sprite")) { packUiWant = d; break; }
    }
    const std::string& dir = packUiWant;
    if (dir.empty()) { packUiSkin.reset(); packUiTex.reset(); packUiDir.clear(); return skin; }
    if (dir != packUiDir) {
        packUiDir = dir;
        packUiSkin.reset();
        try {
            packUiTex = std::make_unique<TextureCache>(window.renderer());
            packUiTex->setSearchPaths({dir, spriteDir});
            const bool packHd = vfs::exists(fs::path(dir) / "UIElement@2x.png");  // an HD pack skin: native, smooth
            if (packHd) packUiTex->setHd(true);
            BitmapFont font = vfs::exists(fs::path(dir) / "FontPP.sprite") ? BitmapFont::load(dir) : BitmapFont::load(spriteDir);
            packUiSkin = std::make_unique<UiSkin>(*packUiTex, loadSprite(dir, "UIElement"), std::move(font));
            packUiSkin->setHd(vfs::exists(fs::path(dir) / "UIElement@2x.png"));
        } catch (const std::exception& ex) {
            SDL_Log("style UI skin %s: %s", dir.c_str(), ex.what());
        }
    }
    return packUiSkin ? *packUiSkin : skin;
}

}  // namespace mvr
