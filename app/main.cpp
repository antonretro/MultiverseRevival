// Multiverse Revival — entry point.
// Current milestone: level viewer. Loads every level from a user-supplied copy of the game and draws it.
//
// Usage: MultiverseRevival <game data folder> [more data folders…] [--snapshot <folder>] [--pan <px>]
//   Each folder is an original game's root (the one containing Resources/). Several can be combined, e.g. Demo 2.1
//   first (newest engine data) and the 2019 package second (its 34 game styles and ~290 levels). MVR_DATA may hold
//   the same list separated by ';'. Original assets are never bundled with this project.
// Starts on the title screen ("PRESS ANY KEY TO START", then NEW GAME / STAGE SELECT / Editor / OPTIONS /
// See credits / Close game). A level starts with the stage intro card; deaths, TIME UP and GAME OVER follow the
// original states. The editor edits and play-tests the same level (game/editor/Editor.h has its controls).
// Keys in menus: arrows, Enter/Z/Space confirm, Esc/X back. In a level (rebindable in Options > Controls, saved to
// config.json next to the exe): arrows move, Z/Space jump, X/Shift run, R respawn, Tab = play / free camera,
// PageUp/PageDown = previous/next level, Esc/Enter = pause menu.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "engine/audio/Audio.h"
#include "engine/core/GameLoop.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/states/LevelViewer.h"
#include "game/states/GameConfig.h"
#include "game/states/MenuScreens.h"
#include "game/ui/Hud.h"

int main(int argc, char** argv) {
    std::vector<std::string> dataDirs;
    std::string snapshotDir;
    bool startInEditor = false;  // --editor: skip the title (testing)
    double snapshotPan = mvr::Window::kVirtualWidth;  // --pan: where the second snapshot view is (pixels right of the start)
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--snapshot" && i + 1 < argc) snapshotDir = argv[++i];
        else if (a == "--pan" && i + 1 < argc) snapshotPan = std::atof(argv[++i]);
        else if (a == "--editor") startInEditor = true;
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
        if (char* base = SDL_GetBasePath()) {
            if (SDL_RWops* f = SDL_RWFromFile((std::string(base) + "data_folders.txt").c_str(), "rb")) {
                std::string text(static_cast<size_t>(SDL_RWsize(f)), '\0');
                SDL_RWread(f, text.data(), 1, text.size());
                SDL_RWclose(f);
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
            SDL_free(base);
        }
    if (snapshotDir.empty())
        if (const char* env = std::getenv("MVR_SNAPSHOT")) snapshotDir = env;

    mvr::Window window;
    if (!window.open("Multiverse Revival", 3, /*vsync=*/true)) return 1;
    IMG_Init(IMG_INIT_PNG);

    if (dataDirs.empty()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Multiverse Revival",
                                 "Point me at your copy of the game:\n\nMultiverseRevival.exe \"C:\\path\\to\\game folder\"\n\n"
                                 "(the folder that contains Resources). Or list the folders in data_folders.txt next to the exe, or set MVR_DATA.", nullptr);
        window.close();
        return 0;
    }

    auto viewerPtr = std::make_unique<mvr::LevelViewer>(window.renderer(), dataDirs);  // destroyed before the window (owns textures)
    mvr::LevelViewer& viewer = *viewerPtr;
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
    mvr::Hud hud = mvr::Hud::load(spriteDir);
    auto title = std::make_unique<mvr::TitleScreen>();
    title->load(spriteDir);
    for (size_t i = 1; i < dataDirs.size() && !title->releaseLogo(); ++i) {
        const fs::path logoDir = fs::path(dataDirs[i]) / "Resources" / "Sprite";
        if (fs::exists(logoDir / "Etc.sprite")) title->load(spriteDir, logoDir.string());
    }
    if (!title->releaseLogo()) title->load(spriteDir);
    // A TitleLogo.png next to the exe (the play folder's own logo picture) replaces the sheet logo.
    if (char* base = SDL_GetBasePath()) {
        title->loadImageLogo((fs::path(base) / "TitleLogo.png").string());
        SDL_free(base);
    }
    // The editor saves into MyLevels next to the exe (never over the original files); those levels join the list.
    std::string saveDir = "MyLevels";
    if (char* base = SDL_GetBasePath()) { saveDir = (fs::path(base) / "MyLevels").string(); SDL_free(base); }
    if (fs::exists(saveDir))
        for (const auto& f : fs::directory_iterator(saveDir))
            if (f.path().extension() == ".sfmb_map" || f.path().extension() == ".map") viewer.addLevelFile(f.path().string());
    auto editor = std::make_unique<mvr::Editor>(window.renderer(), viewer, skin, saveDir);
    mvr::PauseMenu pause;
    mvr::ConfirmDialog confirm;
    mvr::OptionsScreen options;
    mvr::ControlsScreen controls;
    mvr::StageSelectScreen stageSelect;
    mvr::CreditsScreen credits;
    mvr::StageIntroCard intro;
    mvr::ResultBanner result;
    intro.load(spriteDir);

    // Settings: config.json next to the exe (Demo 2.1 field names, see game/states/GameConfig.h).
    std::string configPath = "config.json";
    if (char* base = SDL_GetBasePath()) {
        configPath = std::string(base) + "config.json";
        SDL_free(base);
    }
    mvr::GameConfig config;
    config.load(configPath);
    // Sound: SE + BGM channels at the config's volumes (0 = off). Without a device the game runs silent.
    mvr::Audio& audio = mvr::Audio::get();
    audio.init();
    audio.setVolumes(config.volumeBGM, config.volumeSE);
    auto applyWindow = [&] {
        mvr::screenLayout().uiSize = config.uiSize;
        SDL_Window* w = SDL_RenderGetWindow(window.renderer());
        if (!w) return;
        SDL_SetWindowFullscreen(w, config.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        if (!config.fullscreen) {
            SDL_SetWindowSize(w, mvr::Window::kVirtualWidth * config.zoom, mvr::Window::kVirtualHeight * config.zoom);
            SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    };
    applyWindow();
    const auto defaultKeys = mvr::GameConfig::defaultKeys();

    enum class Screen { Title, StageSelect, Options, Controls, Credits, Intro, Play, Pause, Confirm, Result, Editor };
    Screen screen = Screen::Title;
    Screen optionsReturn = Screen::Title;  // Options opens from the title or from the pause menu
    viewer.setPlaying(false);  // the title shows the first level behind the menu (the original runs a "Title" stage)
    mvr::UiInput ui;           // menu presses this frame (key-down edges)
    if (startInEditor) { editor->open(); screen = Screen::Editor; }
    bool quit = false;
    auto showIntro = [&] {
        intro.open(viewer.worldName(), viewer.lives());
        screen = config.skipStageIntro ? Screen::Play : Screen::Intro;
    };
    auto startLevel = [&](size_t index) {
        viewer.openLevel(index);
        viewer.setPlaying(true);
        viewer.releaseInput();
        showIntro();
    };
    auto toTitle = [&](bool pressStart) {
        viewer.openLevel(viewer.currentLevel());
        viewer.setPlaying(false);
        if (pressStart) title->reset();
        else title->showMenu();
        screen = Screen::Title;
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

    mvr::GameLoop loop;
    loop.run({
        .pollEvents = [&] {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) return false;
                if (screen == Screen::Editor) {
                    window.toUi(e);
                    editor->handleEvent(e);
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
                        viewer.releaseInput();
                        pause.open();
                        mvr::playSE(pause.sound());  // "Pause" (GameStatePause::vfunction3, confirmed)
                        screen = Screen::Pause;
                        ui = {};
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
            const mvr::UiInput in = ui;
            const Screen ticked = screen;  // the screen that gets this frame's update (its sound cue is read below)
            ui = {};
            switch (screen) {
                case Screen::Title:
                    switch (title->update(in)) {
                        case mvr::TitleScreen::Action::NewGame: viewer.newGame(); startLevel(0); break;
                        case mvr::TitleScreen::Action::StageSelect: {
                            std::vector<std::string> labels;
                            for (size_t i = 0; i < viewer.levelCount(); ++i)
                                labels.push_back(std::to_string(i + 1) + ". " + viewer.levelLabel(i));
                            stageSelect.open(std::move(labels), static_cast<int>(viewer.currentLevel()));
                            screen = Screen::StageSelect;
                            break;
                        }
                        case mvr::TitleScreen::Action::Options: openOptions(Screen::Title); break;
                        case mvr::TitleScreen::Action::Credits: credits.open(); screen = Screen::Credits; break;
                        case mvr::TitleScreen::Action::Editor: editor->open(); screen = Screen::Editor; break;
                        case mvr::TitleScreen::Action::Quit: quit = true; break;
                        default: break;
                    }
                    break;
                case Screen::StageSelect:
                    switch (stageSelect.update(in)) {
                        case mvr::StageSelectScreen::Action::Play:
                            viewer.newGame();
                            startLevel(static_cast<size_t>(stageSelect.selected()));
                            break;
                        case mvr::StageSelectScreen::Action::Back: title->showMenu(); screen = Screen::Title; break;
                        default: break;
                    }
                    break;
                case Screen::Options:
                    switch (options.update(in)) {
                        case mvr::OptionsScreen::Action::Changed:
                            config = options.config;
                            saveConfig();
                            applyWindow();
                            audio.setVolumes(config.volumeBGM, config.volumeSE);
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
                    if (intro.update(in) == mvr::StageIntroCard::Action::Done) screen = Screen::Play;
                    break;
                case Screen::Play:
                    viewer.tick();
                    switch (viewer.takeEvent()) {
                        case mvr::LevelViewer::Event::Died: viewer.continueAfterDeath(); showIntro(); break;
                        case mvr::LevelViewer::Event::TimeUp:
                            result.open(mvr::ResultBanner::Kind::TimeUp);
                            screen = Screen::Result;
                            break;
                        case mvr::LevelViewer::Event::GameOver:
                            result.open(mvr::ResultBanner::Kind::GameOver);
                            screen = Screen::Result;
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
                        } else {
                            viewer.newGame();  // GameStateGameOver -> Title
                            toTitle(true);
                        }
                    }
                    break;
                case Screen::Editor:
                    if (editor->tick() == mvr::Editor::Action::Exit) {
                        viewer.setPlaying(false);
                        title->showMenu();
                        screen = Screen::Title;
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
                        case mvr::PauseMenu::Action::GoToTitle: toTitle(false); break;
                        default: break;
                    }
                    break;
                case Screen::Confirm:
                    switch (confirm.update(in)) {
                        case mvr::ConfirmDialog::Action::Yes: startLevel(viewer.currentLevel()); break;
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
                case Screen::Options: menu = &options; break;
                case Screen::Controls: menu = &controls; break;
                case Screen::Credits: menu = &credits; break;
                case Screen::Intro: menu = &intro; break;
                case Screen::Pause: menu = &pause; break;
                case Screen::Confirm: menu = &confirm; break;
                case Screen::Result: menu = &result; break;
                default: break;
            }
            if (menu && !menu->sound().empty()) mvr::playSE(menu->sound());
            // Menu music (the play state picks its own in LevelViewer::updateMusic). Names confirmed from the v7.8
            // states: GameStateTitle "Title", GameStateWorldStage "StageList", GameStateCredits "CreditsMenu",
            // GameStateGameOver "GameOver". The stage intro card is silent (inferred).
            const bool inOptions = screen == Screen::Options || screen == Screen::Controls;
            if (screen == Screen::Title || (inOptions && optionsReturn == Screen::Title)) audio.playBGM("Title");
            else if (screen == Screen::StageSelect) audio.playBGM("StageList");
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
            window.beginWorld();
            switch (screen) {
                case Screen::Intro: case Screen::Result: break;  // black
                case Screen::Editor: editor->renderWorld(alpha); break;
                default: viewer.render(alpha); break;
            }
            window.endWorld();

            window.beginUi();
            const int uw = mvr::screenLayout().uiW, uh = mvr::screenLayout().uiH;
            auto menuArea = [&](auto&& draw) {
                window.beginMenuArea();
                draw();
                window.endMenuArea();
            };
            switch (screen) {
                case Screen::Title: menuArea([&] { title->draw(r, skin); }); break;
                case Screen::StageSelect: skin.dim(r, uw, uh); menuArea([&] { stageSelect.draw(r, skin); }); break;
                case Screen::Credits: skin.dim(r, uw, uh); menuArea([&] { credits.draw(r, skin); }); break;
                case Screen::Options:
                case Screen::Controls:
                    skin.dim(r, uw, uh);
                    menuArea([&] {
                        if (screen == Screen::Options) options.draw(r, skin);
                        else controls.draw(r, skin);
                    });
                    break;
                case Screen::Intro: menuArea([&] { intro.draw(r, skin); }); break;
                case Screen::Play: viewer.renderHud(); break;
                case Screen::Editor: editor->renderUi(); break;
                case Screen::Pause: viewer.renderHud(); menuArea([&] { pause.draw(r, skin); }); break;
                case Screen::Confirm:
                    viewer.renderHud();
                    menuArea([&] { pause.draw(r, skin); confirm.draw(r, skin); });
                    break;
                case Screen::Result: menuArea([&] { result.draw(r, skin, hud); }); break;
            }
            window.endUi();
            window.present();
        },
    });

    editor.reset();
    title.reset();  // menu textures go before the renderer
    menuTex.reset();
    viewerPtr.reset();
    audio.shutdown();
    IMG_Quit();
    window.close();
    return 0;
}
