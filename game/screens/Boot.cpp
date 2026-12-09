// The boot loading screen and snapshot mode (D1b: were in main() in app/main.cpp).
#include "game/screens/Boot.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include "engine/assets/Sprite.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "engine/platform/Vfs.h"
#include "game/editor/EditorLook.h"
#include "game/states/GameConfig.h"
#include "game/ui/DialogueBox.h"
#include "game/screens/LaunchArgs.h"
#include "game/states/LevelViewer.h"
#include "game/ui/Hud.h"
#include "game/ui/TitleLogos.h"

namespace mvr {

BootScreen::BootScreen(Window& w, const std::vector<std::string>& dirs) : window(w), dataDirs(dirs) {
    // The player's UI theme (Options > UI theme) from the very first frame, so a light theme gets a light page with dark ink
    // (the loop applies it again each frame: AppFrame). One small file; MVR_UI_THEME=<n> overrides it for proof shots.
    GameConfig cfg;
    const std::string user = vfs::userDir();
    cfg.load(user.empty() ? std::string("config.json") : user + "config.json");
    int theme = cfg.uiTheme;
    if (const char* th = std::getenv("MVR_UI_THEME")) theme = std::atoi(th);
    edlook::applyToKit(std::clamp(theme, 0, static_cast<int>(edlook::Count) - 1));
    logoSetting = cfg.logo;
    if (const char* lg = std::getenv("MVR_LOGO")) logoSetting = lg;  // proof shots: MVR_LOGO=Christmas ...
}
BootScreen::~BootScreen() {
    if (logoTex) SDL_DestroyTexture(logoTex);
}

// The logo picture for Options > Logo (today's on Auto). Small enough to load at once on PC; the 3DS loads it from the
// second boot frame on, so frame(0) is never held back (CLAUDE.md rule 1).
void BootScreen::loadLogo() {
    if (logoTried) return;
    logoTried = true;
    const std::string png = titlelogo::findPicture(titlelogo::pictureDirs(dataDirs), logoSetting, titlelogo::today());
    if (png.empty()) return;
    logoTex = vfs::loadTexture(window.renderer(), png);
    logoScale = titlelogo::pictureScale(png);
    if (logoTex) SDL_SetTextureScaleMode(logoTex, SDL_ScaleModeLinear);  // smooth at any size (4x on PC, 1x on consoles)
}

void BootScreen::loadAssets() {
    if (assetsTried || dataDirs.empty()) return;
    assetsTried = true;
    const std::string sd = (std::filesystem::path(dataDirs.front()) / "Resources" / "Sprite").string();
    try {
        bootTex = std::make_unique<TextureCache>(window.renderer());
        bootTex->setSearchPaths({sd});
    } catch (const std::exception&) {
        bootTex.reset();
        return;  // nothing to draw with: the bar and the page colour only
    }
    try {
        bootSkin = std::make_unique<UiSkin>(UiSkin::load(*bootTex, sd));
    } catch (const std::exception&) {
        bootSkin.reset();  // no font yet: the screen draws without text
    }
    try {  // Mario's real run frames (the shared SMB MarioSmall sheet); no sheet = no Mario, never a stand-in
        auto sheet = std::make_unique<SpriteSheet>(loadSprite(sd, "MarioSmall"));
        const SpriteAnimation* run = sheet->animation("Run");
        bool ok = run && !run->frames.empty();
        if (ok)
            for (int f : run->frames) ok = ok && f >= 0 && f < static_cast<int>(sheet->frames.size());
        if (ok) runTex = bootTex->get(sheet->image.empty() ? std::string("MarioSmall") : sheet->image);
        if (ok && runTex) {
            SDL_SetTextureScaleMode(runTex, SDL_ScaleModeNearest);  // sharp pixels at any whole scale
            runSheet = std::move(sheet);
        } else {
            runTex = nullptr;
        }
    } catch (const std::exception&) {
        runTex = nullptr;
    }
}

void BootScreen::drawCard(SDL_Renderer* r, int pct, float runSec) {
    const int clamped = std::clamp(pct, 0, 100);
    const kit::Canvas cv = kit::begin(r);
    const UiSkin* prevFont = kit::pixelFont();  // borrowed for this frame only (the skin dies in done())
    kit::setPixelFont(bootSkin.get());
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, L.bg);
    const float cx = cv.w / 2, cy = cv.h / 2;
    // Options > Logo: the title logo above the headline, at its design size (shrunk to fit a small screen).
    if (logoTex) {
        int w = 0, h = 0;
        SDL_QueryTexture(logoTex, nullptr, nullptr, &w, &h);
        const float k = static_cast<float>(std::max(1, logoScale));
        const float dw = w / k, dh = h / k, top = 8, bottom = cy - 36;
        const float s = std::min({1.0f, (bottom - top) / std::max(1.0f, dh), (cv.w - 24) / std::max(1.0f, dw)});
        if (s > 0) {
            const SDL_FRect dst{cx - dw * s / 2, (top + bottom) / 2 - dh * s / 2, dw * s, dh * s};
            SDL_RenderCopyF(r, logoTex, nullptr, &dst);
        }
    }
    // The in-game headline treatment (the game's pixel font, outline + shadow), like PAUSE / STAGE CLEAR.
    // A light UI theme: the kit's light-page colours (dark letters, light outline); white on pale grey hardly showed.
    if (bootSkin) kit::headline(r, "LOADING", cx, cy - 30, 16, cv.w - 32, kit::headlineColoursOnPage(L.bg));
    // The bar: a pill track, its fill the striped header look (area colour + slow darker diagonal stripes) in Mario red.
    const float barW = std::min(240.0f, cv.w - 48), barH = 10, pad = 2;
    const kit::FRect track{std::round(cx - barW / 2), std::round(cy + 2), barW, barH};
    kit::roundFill(r, track, barH / 2, L.panel);
    kit::roundFrame(r, track, barH / 2, 1.0f / cv.scale, L.border);
    const kit::FRect inner{track.x + pad, track.y + pad, track.w - 2 * pad, track.h - 2 * pad};
    const float fillW = inner.w * static_cast<float>(clamped) / 100.0f;
    if (fillW > 0) kit::stripedHeader(r, {inner.x, inner.y, fillW, inner.h}, kit::argb(kit::areaRgb(kit::Area::Adventure)), 0);
    // "Loading... 40%" under the bar (the original's words: "Loading..." then "Loading... %d" [C]).
    const std::string label = clamped <= 0 ? std::string("Loading...") : "Loading... " + std::to_string(clamped) + "%";
    if (bootSkin || kit::smoothTextAvailable()) kit::text(r, label, cx, track.b() + 6, 8, L.textDim, kit::Align::Center);
    // Mario runs on the bar at its fill edge: whole device pixels per sprite pixel (crisp), feet on the track's top.
    if (runSheet && runTex) {
        const SpriteAnimation& run = *runSheet->animation("Run");
        const int delay = run.delay > 0 ? run.delay : 4;  // ticks per frame; the sheet gives none here [I]
        const int idx = static_cast<int>(runSec * 60.0f / static_cast<float>(delay)) % static_cast<int>(run.frames.size());
        const SpriteFrame& f = runSheet->frames[static_cast<size_t>(run.frames[static_cast<size_t>(idx)])];
        const float s = cv.scale;
        const float k = std::max(1.0f, std::floor(s + 0.01f));
        const float half = f.w * k / s / 2;
        const float footX = std::clamp(inner.x + fillW, track.x + half, track.r() - half);
        const float dx = std::round(footX * s - f.ox * k), dy = std::round(track.y * s - f.oy * k);
        const SDL_Rect src{f.x, f.y, f.w, f.h};
        const SDL_FRect dst{dx / s, dy / s, f.w * k / s, f.h * k / s};
        SDL_RenderCopyF(r, runTex, &src, &dst);
    }
    kit::setPixelFont(prevFont);
    kit::end(r);
}

void BootScreen::saveProofShots() {
    const char* dir = std::getenv("MVR_BOOT_SHOT");
    if (!dir || !*dir) return;
    int w = 1280, h = 720;
    if (const char* sz = std::getenv("MVR_BOOT_SIZE")) std::sscanf(sz, "%dx%d", &w, &h);
    if (w <= 0 || h <= 0) return;
    SDL_Renderer* r = window.renderer();
    SDL_Texture* prev = SDL_GetRenderTarget(r);
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (t && s) {
        for (int i = 0; i <= 10; ++i) {
            anim::tick(1.0f / 15);  // the stripes drift between shots
            SDL_SetRenderTarget(r, t);
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            drawCard(r, i * 10, static_cast<float>(i) / 15.0f);  // one run frame further each shot
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            const std::string file = std::string(dir) + "/boot_" + std::to_string(w) + "x" + std::to_string(h) + "_" +
                                     std::to_string(i * 10) + ".bmp";
            SDL_SaveBMP(s, file.c_str());
        }
    }
    SDL_SetRenderTarget(r, prev);
    if (s) SDL_FreeSurface(s);
    if (t) SDL_DestroyTexture(t);
}

void BootScreen::frame(int pct) {
    static bool shotsDone = false;  // dev proof shots, once, before the 100 ms gate
    if (!shotsDone) {
        shotsDone = true;
        if (std::getenv("MVR_BOOT_SHOT")) { loadAssets(); loadLogo(); saveProofShots(); }
    }
#if !defined(__3DS__) && !defined(__WII__)  // consoles: the loading screen at once (CLAUDE.md)
    if (!bootShownAt && SDL_GetTicks() - bootStart < 100) return;
#endif
    SDL_PumpEvents();  // keeps the window responsive (not "not responding") while loading
    loadAssets();      // once; small (the font sheet + MarioSmall), and a failure only leaves parts out
#ifdef __3DS__
    if (pct > 0) loadLogo();  // the 3DS's first frame shows at once; the logo joins on the next one
#else
    loadLogo();
#endif
    const Uint32 now = SDL_GetTicks();
    if (!bootShownAt) bootShownAt = now;
    anim::tick(lastFrameAt ? static_cast<float>(now - lastFrameAt) / 1000.0f : 0.0f);  // the stripes' clock
    lastFrameAt = now;
    SDL_Renderer* r = window.renderer();
    window.beginWorld();
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    window.endWorld();
    window.beginUi();
    drawCard(r, pct, static_cast<float>(now - bootShownAt) / 1000.0f);
    window.endUi();
    window.present();
}

void BootScreen::done() {
    if (bootShownAt)
        while (SDL_GetTicks() - bootShownAt < 300) { frame(100); SDL_Delay(16); }  // min 0.3 s once shown (ours)
    runSheet.reset();
    runTex = nullptr;
    bootSkin.reset();
    bootTex.reset();
    if (logoTex) SDL_DestroyTexture(logoTex);
    logoTex = nullptr;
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
        bool opened = true;
        if (const char* lv = std::getenv("MVR_SHOT_LEVEL")) opened = viewer.openLevel(viewer.addLevelFile(lv));
        else if (const char* ix = std::getenv("MVR_SHOT_INDEX")) opened = viewer.openLevel(static_cast<size_t>(std::atoi(ix)));
        else viewer.openStyleSample(std::getenv("MVR_SHOT_SAMPLE"), std::getenv("MVR_SHOT_THEME") ? std::getenv("MVR_SHOT_THEME") : "");
        if (!opened) {  // b6-polish3: a missing / unreadable level was a hard crash (json type_error.306) further on
            const char* lv = std::getenv("MVR_SHOT_LEVEL");
            SDL_Log("Proof shot: %s (%s)", LevelViewer::openErrorText(lv ? lv : "").c_str(), viewer.loadError().c_str());
            return 2;
        }
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);
        if (std::getenv("MVR_SHOT_PERGAME_HUD")) viewer.setPerGameHud(true);
        viewer.startPlaytest();
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);  // again: starting the playtest made him small (proof shots of big Mario)
        if (const char* co = std::getenv("MVR_SHOT_COSTUME")) viewer.wearCostume(std::atoi(co));  // costume proof shots (e.g. 1002 Yumetaro)
        if (std::getenv("MVR_SHOT_STAR")) viewer.addPreviewItem(Item::Kind::Star, 5, 11, 0, 2005);
        if (std::getenv("MVR_SHOT_NOPLAY")) viewer.setPlaying(false);
        // MVR_SHOT_SCENERY=1: the title's living background (openAttract): no player, the world ticks, the camera pans 0.5 px a
        // tick (AppContext::kAttractSpeed) through panCamera; every tick's camera x goes to the log ("attract cam").
        const bool scenery = std::getenv("MVR_SHOT_SCENERY") != nullptr;
        if (scenery) {
            viewer.setPlaying(false);
            viewer.setCamera(0, viewer.cameraY());
            viewer.setScenery(true);
        }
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
            if (scenery) in = {};
            viewer.setTestInput(in);
            viewer.tick();
            if (scenery) {
                viewer.panCamera(t * 0.5, viewer.cameraY());
                SDL_Log("attract cam t=%d x=%.2f", t, viewer.cameraX());
            }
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
