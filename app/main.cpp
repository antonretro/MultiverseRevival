// Multiverse Revival — entry point.
// Current milestone: level viewer. Loads every level from a user-supplied copy of the game and draws it.
//
// Usage: MultiverseRevival <game data folder> [more data folders…] [--snapshot <folder>] [--pan <px>]
//   Each folder is an original game's root (the one containing Resources/). Several can be combined, e.g. Demo 2.1
//   first (newest engine data) and the 2019 package second (its 34 game styles and ~290 levels). MVR_DATA may hold
//   the same list separated by ';'. Original assets are never bundled with this project.
// Keys: arrows move, Z/Space jump, X/Shift run, R respawn, Tab = play / free camera,
//       PageUp/PageDown = previous/next level, Esc = quit.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "engine/core/GameLoop.h"
#include "engine/platform/Window.h"
#include "game/states/LevelViewer.h"

int main(int argc, char** argv) {
    std::vector<std::string> dataDirs;
    std::string snapshotDir;
    double snapshotPan = mvr::Window::kVirtualWidth;  // --pan: where the second snapshot view is (pixels right of the start)
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--snapshot" && i + 1 < argc) snapshotDir = argv[++i];
        else if (a == "--pan" && i + 1 < argc) snapshotPan = std::atof(argv[++i]);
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
    if (snapshotDir.empty())
        if (const char* env = std::getenv("MVR_SNAPSHOT")) snapshotDir = env;

    mvr::Window window;
    if (!window.open("Multiverse Revival", 3, /*vsync=*/true)) return 1;
    IMG_Init(IMG_INIT_PNG);

    if (dataDirs.empty()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Multiverse Revival",
                                 "Point me at your copy of the game:\n\nMultiverseRevival.exe \"C:\\path\\to\\game folder\"\n\n"
                                 "(the folder that contains Resources). Or set MVR_DATA.", nullptr);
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

    mvr::GameLoop loop;
    loop.run({
        .pollEvents = [&] {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) return false;
                if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) return false;
                viewer.handleEvent(e);
            }
            return true;
        },
        .tick = [&] { viewer.tick(); },
        .render = [&](double alpha) {
            viewer.render(alpha);
            SDL_RenderPresent(window.renderer());
        },
    });

    viewerPtr.reset();
    IMG_Quit();
    window.close();
    return 0;
}
