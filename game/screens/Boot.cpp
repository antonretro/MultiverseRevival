// The boot loading screen and snapshot mode (D1b: were in main() in app/main.cpp).
#include "game/screens/Boot.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/ui/DialogueBox.h"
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
    std::unique_ptr<TextureCache> shotTex;  // the dialogue box's skin in proof shots (loaded on first use)
    std::unique_ptr<UiSkin> shotSkin;
    // The world is drawn into the world target and the top-left 416x240 is read back (one pixel per game pixel). Only
    // that rectangle: the target can be bigger than the surface now (HD / taller views), and reading all of it
    // (nullptr) wrote past the surface - heap corruption 0xC0000374 / access violation in --snapshot (ship 67).
    auto renderWorld = [&](SDL_Surface*& s) {
        const bool withHud = std::getenv("MVR_SHOT_HUD") != nullptr;
        window.beginWorld();
        viewer.render(1.0);
        if (!withHud) {
            int tw = 0, th = 0;
            if (SDL_Texture* tgt = SDL_GetRenderTarget(r)) SDL_QueryTexture(tgt, nullptr, nullptr, &tw, &th);
            else SDL_GetRendererOutputSize(r, &tw, &th);
            if (tw > 0 && th > 0 && (s->w != tw || s->h != th)) {
                SDL_FreeSurface(s);
                s = SDL_CreateRGBSurfaceWithFormat(0, tw, th, 32, SDL_PIXELFORMAT_ARGB8888);
            }
            const SDL_Rect area{0, 0, s->w, s->h};
            SDL_RenderReadPixels(r, &area, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            window.endWorld();
            return;
        }
        window.endWorld();
        window.beginUi();
        viewer.renderHud();
        // The dialogue box too (Beta 6 #29 proof shots: the typing across ticks; Classic's smooth text), as the play screen draws it.
        if (viewer.dialogue().on || !viewer.classicDialogueText().lines.empty()) {
            if (!shotSkin && !args.dataDirs.empty()) {
                try {
                    const std::string sd = (std::filesystem::path(args.dataDirs.front()) / "Resources" / "Sprite").string();
                    shotTex = std::make_unique<TextureCache>(r);
                    shotTex->setSearchPaths({sd});
                    shotSkin = std::make_unique<UiSkin>(UiSkin::load(*shotTex, sd));
                } catch (const std::exception&) {}
            }
            if (shotSkin) {
                if (viewer.dialogue().on) viewer.setDialogueLayout(drawDialogue(r, *shotSkin, viewer.dialogue(), false));
                drawClassicDialogueText(r, *shotSkin, viewer.classicDialogueText());
            }
        }
        window.endUi();
        int ow = 0, oh = 0;
        SDL_GetRendererOutputSize(r, &ow, &oh);
        if (ow > 0 && oh > 0 && (s->w != ow || s->h != oh)) {
            SDL_FreeSurface(s);
            s = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
        }
        const SDL_Rect area{0, 0, s->w, s->h};
        SDL_RenderReadPixels(r, &area, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    };
    // Proof shots (dev, Beta 5.1): MVR_SHOT_LEVEL=<level file> plays that level as MVR_SHOT_CHAR (default the config's) for
    // MVR_SHOT_TICKS ticks (holding Right for the first MVR_SHOT_RIGHT of them) and saves <snapshot dir>/shot_<tick>.bmp at
    // each tick listed in MVR_SHOT_AT (comma list; default the last tick). The real play loop and renderer, no window needed.
    if (std::getenv("MVR_SHOT_LIST")) {  // dev: list every level with its style (to pick one for MVR_SHOT_INDEX)
        for (size_t i = 0; i < viewer.levelCount(); ++i) { viewer.openLevel(i); SDL_Log("LEVEL %zu %s", i, viewer.status().c_str()); }
        return 0;
    }
    // MVR_SHOT_SAMPLE=<style> plays the small sample stage of that style instead (no level file needed).
    // MVR_SHOT_INDEX=<n> plays level number n of the list.
    if (std::getenv("MVR_SHOT_LEVEL") || std::getenv("MVR_SHOT_SAMPLE") || std::getenv("MVR_SHOT_INDEX")) {
        if (std::getenv("MVR_SHOT_HD")) { window.setHdWorld(true); viewer.setHdTextures(true); }  // dev: Options > HD textures on (2x world + @2x pictures)
        if (const char* ch = std::getenv("MVR_SHOT_CHAR")) viewer.setCharacter(ch);
        if (const char* lv = std::getenv("MVR_SHOT_LEVEL")) viewer.openLevel(viewer.addLevelFile(lv));
        else if (const char* ix = std::getenv("MVR_SHOT_INDEX")) viewer.openLevel(static_cast<size_t>(std::atoi(ix)));
        else viewer.openStyleSample(std::getenv("MVR_SHOT_SAMPLE"), std::getenv("MVR_SHOT_THEME") ? std::getenv("MVR_SHOT_THEME") : "");
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);
        if (std::getenv("MVR_SHOT_PERGAME_HUD")) viewer.setPerGameHud(true);
        viewer.startPlaytest();
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);  // again: starting the playtest made him small (proof shots of big Mario)
        if (const char* co = std::getenv("MVR_SHOT_COSTUME")) viewer.wearCostume(std::atoi(co));  // costume proof shots (e.g. 1002 Yumetaro)
        if (std::getenv("MVR_SHOT_STAR")) viewer.addPreviewItem(Item::Kind::Star, 5, 11, 0, 2005);
        if (std::getenv("MVR_SHOT_NOPLAY")) viewer.setPlaying(false);
        // Dialogue proof shots (Beta 6 #29): MVR_SHOT_DIALOGUE=1 opens the level's first NPC / sign / Message Block at once (with
        // MVR_SHOT_HUD the box is in the shot); MVR_SHOT_CLASSIC=1 = Options > Menu look: Classic; MVR_SHOT_MENUFONT=0/1/2 =
        // Options > Menu text Auto / HD / Pixel.
        if (std::getenv("MVR_SHOT_CLASSIC")) viewer.setClassicDialogue(true);
        if (const char* mf = std::getenv("MVR_SHOT_MENUFONT")) kit::setMenuFont(std::atoi(mf));
        if (std::getenv("MVR_SHOT_DIALOGUE")) viewer.showFirstDialogueForShots();
        const int ticks = std::getenv("MVR_SHOT_TICKS") ? std::atoi(std::getenv("MVR_SHOT_TICKS")) : 60;
        const int right = std::getenv("MVR_SHOT_RIGHT") ? std::atoi(std::getenv("MVR_SHOT_RIGHT")) : 0;
        std::string at = std::getenv("MVR_SHOT_AT") ? std::getenv("MVR_SHOT_AT") : std::to_string(ticks);
        at = "," + at + ",";
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, mvr::Window::kVirtualWidth, mvr::Window::kVirtualHeight, 32, SDL_PIXELFORMAT_ARGB8888);
        for (int t = 1; t <= ticks; ++t) {
            PlayerInput in;
            in.right = t <= right;
            // MVR_SHOT_INPUT="<from>-<to>:<keys>;..." holds keys over a tick range (L R U D J=jump B=run), e.g. "1-40:R;41-60:UJ".
            if (const char* sc = std::getenv("MVR_SHOT_INPUT")) {
                for (const char* p = sc; *p;) {
                    int a = 0, b = 0, used = 0;
                    if (std::sscanf(p, "%d-%d:%n", &a, &b, &used) != 2 || used == 0) break;
                    p += used;
                    for (; *p && *p != ';'; ++p) {
                        if (t < a || t > b) continue;
                        switch (*p) {
                            case 'L': in.left = true; break;
                            case 'R': in.right = true; break;
                            case 'U': in.up = true; break;
                            case 'D': in.down = true; break;
                            case 'J': in.jump = true; break;
                            case 'B': in.run = true; break;
                            default: break;
                        }
                    }
                    if (*p == ';') ++p;
                }
            }
            viewer.setTestInput(in);
            viewer.tick();
            if (t == 1 || t % 60 == 0) SDL_Log("shot t=%d playing=%d px=%.1f py=%.1f cam=%.0f,%.0f lvl=%dx%d", t, viewer.playing() ? 1 : 0, viewer.playerX(), viewer.player().y(), viewer.cameraX(), viewer.cameraY(), viewer.level().widthTiles, viewer.level().heightTiles);
            if (at.find("," + std::to_string(t) + ",") != std::string::npos) {
                if (const char* cx = std::getenv("MVR_SHOT_CAM_X")) viewer.setCamera(std::atof(cx), viewer.cameraY());
                if (std::getenv("MVR_SHOT_WARM")) for (int k = 0; k < 40; ++k) { renderWorld(s); SDL_Delay(50); }  // lazy picture loads finish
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
