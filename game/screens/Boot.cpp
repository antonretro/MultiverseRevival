// The boot loading screen and snapshot mode (D1b: were in main() in app/main.cpp).
#include "game/screens/Boot.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/screens/LaunchArgs.h"
#include "game/states/LevelViewer.h"
#include "game/ui/Hud.h"

namespace mvr {

BootScreen::BootScreen(Window& w, const std::vector<std::string>& dirs) : window(w), dataDirs(dirs) {}
BootScreen::~BootScreen() = default;

void BootScreen::frame(int pct) {
#if !defined(__3DS__) && !defined(__WII__)  // consoles: the loading screen at once (CLAUDE.md)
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
}

void BootScreen::done() {
    if (bootShownAt)
        while (SDL_GetTicks() - bootShownAt < 300) { frame(100); SDL_Delay(16); }  // min 0.3 s once shown (ours)
    bootSkin.reset();
    bootTex.reset();
}

int runSnapshots(Window& window, std::unique_ptr<LevelViewer>& viewerPtr, const LaunchArgs& args) {
    LevelViewer& viewer = *viewerPtr;
    const std::string& snapshotDir = args.snapshotDir;
    const double snapshotPan = args.snapshotPan;
    const char* snap = snapshotDir.c_str();
    SDL_Renderer* r = window.renderer();
    std::string index;
    // The world is drawn into the world target and the top-left 416x240 is read back (one pixel per game pixel). Only
    // that rectangle: the target can be bigger than the surface now (HD / taller views), and reading all of it
    // (nullptr) wrote past the surface - heap corruption 0xC0000374 / access violation in --snapshot (ship 67).
    auto renderWorld = [&](SDL_Surface* s) {
        window.beginWorld();
        viewer.render(1.0);
        const SDL_Rect area{0, 0, s->w, s->h};
        SDL_RenderReadPixels(r, &area, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        window.endWorld();
    };
    // Proof shots (dev, Beta 5.1): MVR_SHOT_LEVEL=<level file> plays that level as MVR_SHOT_CHAR (default the config's) for
    // MVR_SHOT_TICKS ticks (holding Right for the first MVR_SHOT_RIGHT of them) and saves <snapshot dir>/shot_<tick>.bmp at
    // each tick listed in MVR_SHOT_AT (comma list; default the last tick). The real play loop and renderer, no window needed.
    if (const char* lv = std::getenv("MVR_SHOT_LEVEL")) {
        const size_t idx = viewer.addLevelFile(lv);
        if (const char* ch = std::getenv("MVR_SHOT_CHAR")) viewer.setCharacter(ch);
        viewer.openLevel(idx);
        viewer.startPlaytest();
        const int ticks = std::getenv("MVR_SHOT_TICKS") ? std::atoi(std::getenv("MVR_SHOT_TICKS")) : 60;
        const int right = std::getenv("MVR_SHOT_RIGHT") ? std::atoi(std::getenv("MVR_SHOT_RIGHT")) : 0;
        std::string at = std::getenv("MVR_SHOT_AT") ? std::getenv("MVR_SHOT_AT") : std::to_string(ticks);
        at = "," + at + ",";
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, mvr::Window::kVirtualWidth, mvr::Window::kVirtualHeight, 32, SDL_PIXELFORMAT_ARGB8888);
        for (int t = 1; t <= ticks; ++t) {
            PlayerInput in;
            in.right = t <= right;
            viewer.setTestInput(in);
            viewer.tick();
            if (at.find("," + std::to_string(t) + ",") != std::string::npos) {
                renderWorld(s);
                SDL_SaveBMP(s, (std::string(snap) + "/shot_" + std::to_string(t) + ".bmp").c_str());
                index += "shot_" + std::to_string(t) + "  " + viewer.character() + "  " + viewer.status() + "\n";
            }
        }
        SDL_FreeSurface(s);
        if (SDL_RWops* f = SDL_RWFromFile((std::string(snap) + "/index.txt").c_str(), "wb")) {
            SDL_RWwrite(f, index.data(), 1, index.size());
            SDL_RWclose(f);
        }
        viewerPtr.reset();
        IMG_Quit();
        window.close();
        return 0;
    }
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

}  // namespace mvr
