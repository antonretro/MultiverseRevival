// Multiverse Revival — entry point.
// Current milestone: level viewer. Loads every level from a user-supplied copy of the game and draws it.
//
// Usage: MultiverseRevival <game data folder> [more data folders…] [--snapshot <folder>] [--pan <px>]
//   Each folder is an original game's root (the one containing Resources/). Several can be combined, e.g. Demo 2.1
//   first (newest engine data) and the 2019 package second (its 34 game styles and ~290 levels). MVR_DATA may hold
//   the same list separated by ';'. Original assets are never bundled with this project.
// Starts on the title screen (Play / Editor / Options / Quit). The editor edits and play-tests the same level
// (game/editor/Editor.h has its controls). Play shows the stage intro card, then the level.
// Keys in menus: arrows, Enter/Z/Space confirm, Esc/X back. In a level: arrows move, Z/Space jump, X/Shift run,
//       R respawn, Tab = play / free camera, PageUp/PageDown = previous/next level, Esc/Enter = pause menu.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "engine/core/GameLoop.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"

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
        for (size_t i = 0; i < viewer.levelCount(); ++i) {
            viewer.openLevel(i);
            viewer.render(1.0);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, mvr::Window::kVirtualWidth * 3, mvr::Window::kVirtualHeight * 3, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            char name[32];
            SDL_snprintf(name, sizeof name, "%03d.bmp", static_cast<int>(i + 1));
            SDL_SaveBMP(s, (std::string(snap) + "/" + name).c_str());
            // second view, one screen to the right
            viewer.panCamera(snapshotPan);
            viewer.render(1.0);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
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
    auto title = std::make_unique<mvr::TitleScreen>();
    title->load(spriteDir);
    for (size_t i = 1; i < dataDirs.size() && !title->releaseLogo(); ++i) {
        const fs::path logoDir = fs::path(dataDirs[i]) / "Resources" / "Sprite";
        if (fs::exists(logoDir / "Etc.sprite")) title->load(spriteDir, logoDir.string());
    }
    if (!title->releaseLogo()) title->load(spriteDir);
    // The editor saves into MyLevels next to the exe (never over the original files); those levels join the list.
    std::string saveDir = "MyLevels";
    if (char* base = SDL_GetBasePath()) { saveDir = (fs::path(base) / "MyLevels").string(); SDL_free(base); }
    if (fs::exists(saveDir))
        for (const auto& f : fs::directory_iterator(saveDir))
            if (f.path().extension() == ".sfmb_map" || f.path().extension() == ".map") viewer.addLevelFile(f.path().string());
    auto editor = std::make_unique<mvr::Editor>(window.renderer(), viewer, skin, saveDir);
    mvr::PauseMenu pause;
    mvr::OptionsScreen options;
    mvr::StageIntroCard intro;
    intro.load(spriteDir);

    enum class Screen { Title, Options, Intro, Play, Pause, Editor } screen = Screen::Title;
    viewer.setPlaying(false);  // the title shows the first level behind the menu (the original runs a "Title" stage)
    mvr::UiInput ui;           // menu presses this frame (key-down edges)
    if (startInEditor) { editor->open(); screen = Screen::Editor; }
    bool quit = false;
    auto startLevel = [&](size_t index) {
        viewer.openLevel(index);
        viewer.setPlaying(true);
        viewer.releaseInput();
        intro.open(viewer.worldName(), viewer.lives());
        screen = Screen::Intro;
    };

    mvr::GameLoop loop;
    loop.run({
        .pollEvents = [&] {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) return false;
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    switch (e.key.keysym.sym) {
                        case SDLK_UP: ui.up = true; break;
                        case SDLK_DOWN: ui.down = true; break;
                        case SDLK_LEFT: ui.left = true; break;
                        case SDLK_RIGHT: ui.right = true; break;
                        case SDLK_RETURN: case SDLK_z: case SDLK_SPACE: ui.confirm = true; break;
                        case SDLK_ESCAPE: case SDLK_x: ui.cancel = true; break;
                        default: break;
                    }
                    if (screen == Screen::Play && (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_RETURN)) {
                        viewer.releaseInput();
                        pause.open();
                        screen = Screen::Pause;
                        ui = {};
                        continue;
                    }
                }
                if (screen == Screen::Play) viewer.handleEvent(e);
                else if (screen == Screen::Editor) editor->handleEvent(e);
            }
            return !quit;
        },
        .tick = [&] {
            const mvr::UiInput in = ui;
            ui = {};
            switch (screen) {
                case Screen::Title:
                    switch (title->update(in)) {
                        case mvr::TitleScreen::Action::Play: startLevel(viewer.currentLevel()); break;
                        case mvr::TitleScreen::Action::Options: options.open(); screen = Screen::Options; break;
                        case mvr::TitleScreen::Action::Editor: editor->open(); screen = Screen::Editor; break;
                        case mvr::TitleScreen::Action::Quit: quit = true; break;
                        default: break;
                    }
                    break;
                case Screen::Options:
                    if (options.update(in) == mvr::OptionsScreen::Action::Back) screen = Screen::Title;
                    break;
                case Screen::Intro:
                    if (intro.update(in) == mvr::StageIntroCard::Action::Done) screen = Screen::Play;
                    break;
                case Screen::Play:
                    viewer.tick();
                    break;
                case Screen::Editor:
                    if (editor->tick() == mvr::Editor::Action::Exit) {
                        viewer.setPlaying(false);
                        screen = Screen::Title;
                    }
                    break;
                case Screen::Pause:
                    switch (pause.update(in)) {
                        case mvr::PauseMenu::Action::Continue: screen = Screen::Play; break;
                        case mvr::PauseMenu::Action::Retry: startLevel(viewer.currentLevel()); break;
                        case mvr::PauseMenu::Action::ExitLevel:
                            viewer.openLevel(viewer.currentLevel());
                            viewer.setPlaying(false);
                            screen = Screen::Title;
                            break;
                        default: break;
                    }
                    break;
            }
        },
        .render = [&](double alpha) {
            SDL_Renderer* r = window.renderer();
            switch (screen) {
                case Screen::Title: viewer.render(alpha); title->draw(r, skin); break;
                case Screen::Options:
                    viewer.render(alpha);
                    skin.dim(r, mvr::Window::kVirtualWidth, mvr::Window::kVirtualHeight);
                    options.draw(r, skin);
                    break;
                case Screen::Intro: intro.draw(r, skin); break;
                case Screen::Play: viewer.render(alpha); break;
                case Screen::Editor: editor->render(alpha); break;
                case Screen::Pause: viewer.render(alpha); pause.draw(r, skin); break;
            }
            SDL_RenderPresent(r);
        },
    });

    editor.reset();
    title.reset();  // menu textures go before the renderer
    menuTex.reset();
    viewerPtr.reset();
    IMG_Quit();
    window.close();
    return 0;
}
