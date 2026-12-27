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
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>
#include "engine/audio/Audio.h"
#include "engine/render/TexturePrefetch.h"
#include "engine/platform/Relaunch.h"
#include "engine/platform/Vfs.h"
#include "engine/platform/Window.h"
#include "engine/platform/Teardown.h"
#include "game/screens/AppContext.h"
#include "game/screens/Boot.h"
#include "game/screens/LaunchArgs.h"
#include "game/states/GameConfig.h"
#include "game/states/LevelViewer.h"
#ifdef __3DS__
#include "platform/3ds/N3dsSystem.h"
#endif
#ifdef __WII__
#include <ogc/system.h>
#include "platform/wii/WiiDebug.h"
#endif

// The app itself lives in game/screens/ (D1b, docs/screens_refactor.md): LaunchArgs (command line), Boot (the loading
// screen, snapshot mode), AppContext (everything the screens share), AppInput / AppFrame (the loop).
int main(int argc, char** argv) {
#ifdef __WIIU__
    mkdir("fs:/vol/external01/wiiu", 0777);
    mkdir("fs:/vol/external01/wiiu/apps", 0777);
    mkdir("fs:/vol/external01/wiiu/apps/multiverse", 0777);
    freopen("fs:/vol/external01/wiiu/apps/multiverse/log.txt", "w", stderr);
    setvbuf(stderr, nullptr, _IOLBF, 0);
#endif
#ifdef __WII__
    mvr::wii::installTerminateHook();
    mvr::wii::mark("main");  // the debug UART (Dolphin: OSREPORT log), before anything can fail
    // Wii (Homebrew Channel): SDL2main already mounted SD / USB (fatInitDefault) and started the Wii Remotes. The app's
    // folder comes from argv[0]; a log goes next to boot.dol.
    mvr::vfs::setWiiAppDir(argc > 0 ? argv[0] : nullptr);
    if (FILE* t = std::fopen((mvr::vfs::baseDir() + "wii_script.txt").c_str(), "r")) {
        std::fclose(t);  // emulator test (platform/wii/WiiScript.h): the log goes to the debug UART (Dolphin's OSREPORT log)
        SYS_STDIO_Report(true);
    } else {
        freopen((mvr::vfs::baseDir() + "log.txt").c_str(), "w", stderr);
        setvbuf(stderr, nullptr, _IOLBF, 0);
    }
    SDL_Log("Wii: argv0=%s base=%s", argc > 0 && argv[0] ? argv[0] : "-", mvr::vfs::baseDir().c_str());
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
    SDL_Log("vfs: pack %s, %d files", mvr::vfs::mounted() ? "mounted" : "NOT mounted", static_cast<int>(mvr::vfs::packFileCount()));
#ifdef __WII__
    SYS_Report("MVR: mounted=%d\n", mvr::vfs::mounted() ? 1 : 0);
#endif
    mvr::LaunchArgs args = mvr::parseLaunchArgs(argc, argv);
    if (args.handedOff) return 0;  // a .mvrpack double-clicked while the game is open: that game installs it
    const std::vector<std::string>& dataDirs = args.dataDirs;

    mvr::Window window;
    // --pad-script (tests): never on anyone's screen. A window that is never shown, software drawing (the shots read it
    // back), no vsync; tools/padwalk.ps1 also starts the game on a never-shown desktop.
    if (!args.padScript.empty()) {
        mvr::Window::startHidden = true;
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    }
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    // The live 3D backgrounds draw with their own OpenGL shaders. Options > 3D backgrounds, read here because the renderer is picked
    // before the window opens: Stickman's own world (config.json "Stickman3D") and the other styles' packs ("Backdrop3DAll") are both on
    // by default. Only when an allowed style has a world (an Overworld or Mushroom .mvb3 in a data folder) does the desktop use
    // the OpenGL renderer; everyone else keeps SDL's default (Direct3D 11). If OpenGL does not come up (or is GL 1.1 / software), Window::open()
    // falls back to SDL's pick and the 2D layers draw.
    {
        mvr::GameConfig startCfg;
        const std::string user = mvr::vfs::userDir();
        startCfg.load(user.empty() ? std::string("config.json") : user + "config.json");
        mvr::Backdrop3D::allow(startCfg.stickman3d, startCfg.wonder3d);
        if (startCfg.backdrop3dMode() > 0) {
            for (const std::string& d : dataDirs) {
                for (const auto& style : mvr::vfs::list(std::filesystem::path(d) / "Resources" / "GameThemes")) {
                    if (!mvr::Backdrop3D::allowed(style.path().filename().string())) continue;
                    const std::filesystem::path pack = style.path() / "Backdrop3D";
                    for (const auto& world : mvr::vfs::list(pack))
                        if (world.path().extension() == ".mvb3") { mvr::Window::preferOpenGl = true; break; }  // any world: Mario 64's have course names
                    if (mvr::Window::preferOpenGl) break;
                }
                if (mvr::Window::preferOpenGl) break;
            }
        }
    }
#endif
    if (std::getenv("MVR_SHOT_HIDDEN")) mvr::Window::startHidden = true;  // dev proof shots (--snapshot / MVR_SHOT_*): never show a window, keep the real renderer
    if (!window.open("Multiverse Revival", 3, /*vsync=*/args.padScript.empty())) return 1;
    IMG_Init(IMG_INIT_PNG);
#ifdef __WII__
    mvr::wii::mark("window open");
#endif

    if (dataDirs.empty()) {
#if !defined(__WIIU__) && !defined(__WII__)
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
    mvr::BootScreen boot(window, dataDirs);
    boot.frame(0);

    auto viewerPtr = std::make_unique<mvr::LevelViewer>(window.renderer(), dataDirs);  // destroyed before the window (owns textures)
    mvr::LevelViewer& viewer = *viewerPtr;
    boot.frame(40);
#ifdef __WII__
    mvr::wii::mark("levels loaded");
#endif
    SDL_Log("%s", viewer.status().c_str());

    // Snapshot mode (testing): --snapshot <folder> (or MVR_SNAPSHOT) renders every level once at its start
    // position, saves <folder>/NNN.bmp plus index.txt (one status line per level), then exits.
#ifdef __3DS__
    if (mvr::n3ds::benchRequested()) return mvr::n3ds::runBench(window, viewer);  // perf_run.txt on the SD card
#endif
    if (!args.snapshotDir.empty()) {
        // Snapshot mode skips AppContext. Release boot textures before the renderer closes.
        boot.done();
        return mvr::runSnapshots(window, viewerPtr, args);
    }

#ifdef __WII__
    mvr::wii::mark("before app");
#endif
    auto app = std::make_unique<mvr::AppContext>(args, window, viewer, boot);
#ifdef __WII__
    mvr::wii::mark("app made");
#endif
    app->start();
#ifdef __WII__
    mvr::wii::mark("app started");
#endif
    app->runLoop();
    app->shutdown();  // pads, workshop, editor, hub, thumbnails, title, UI kit, menu textures (in that order)
    // Everything that owns SDL textures goes BEFORE window.close() (SDL_DestroyRenderer + SDL_Quit). ~AppContext used to run
    // at the end of main(), after window.close(): its screens' kit::Layer / TextureCache members then called SDL_DestroyTexture
    // on the dead renderer (B6: 0xC0000005 in SDL_render.c on quit).
    app.reset();
    viewerPtr.reset();
    mvr::shutdownBeforeRenderer();  // audio threads, prefetch workers, the UI kit's fonts / icons / tooltip layer (Teardown.h)
    IMG_Quit();
    window.close();
#ifdef __ANDROID__
    // N-14 "Restart now": the activity starts the app again shortly; end this process after the clean quit, so the new
    // activity gets fresh native state instead of this run's statics (engine/platform/Relaunch.cpp).
    if (mvr::relaunch::exitAfterQuit()) std::_Exit(0);  // after the clean quit (saved): no static destructors on a dying VM (review)
#endif
    return 0;
}
