// The boot loading screen and snapshot mode (D1b: were in main() in app/main.cpp).
#include "engine/platform/Teardown.h"
#include "engine/render/RenderTarget.h"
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
    edlook::applyToKit(edlook::menuThemeFor(std::clamp(theme, 0, static_cast<int>(edlook::Count) - 1), false));  // Classic: editor only
    // Options > UI size (%) from the first frame too, so the boot card is laid out at the player's size and does not jump
    // when AppContext applies it at 50-100 % (MVR_UI_PERCENT=<n> overrides it for proof shots).
    int uiPct = cfg.uiScalePercent;
    if (const char* up = std::getenv("MVR_UI_PERCENT")) uiPct = std::atoi(up);
    kit::setUiPercent(uiPct);
    logoSetting = cfg.logo;
    if (const char* lg = std::getenv("MVR_LOGO")) logoSetting = lg;  // proof shots: MVR_LOGO=Christmas ...
}
BootScreen::~BootScreen() {
    if (logoTex) SDL_DestroyTexture(logoTex);
    if (backdropTex) SDL_DestroyTexture(backdropTex);
}

// The backdrop: SMB's Overworld far background (the shared 2019 picture: clouds and green hills, 512 x 512, transparent sky).
// One PNG, loaded with the logo (so on the 3DS from the second boot frame on). Not found: the softened sky alone.
void BootScreen::loadBackdrop() {
    if (backdropTried) return;
    backdropTried = true;
    for (const std::string& d : dataDirs) {
        const std::filesystem::path res = std::filesystem::path(d) / "Resources";
        for (const std::filesystem::path& p : {res / "Sprite" / "FarBackgroundOverworld.png",
                                               res / "GameThemes" / "SMB" / "Sprite" / "FarBackgroundOverworld.png"}) {
            if (!vfs::isFile(p)) continue;
            backdropTex = vfs::loadTexture(window.renderer(), p);
            if (backdropTex) return;
        }
    }
}

// SMB's sky (the NES Overworld blue, 0x5C94FC) with the far background tiled along the bottom, drifting left slowly, then
// softened under the kit's page colour so the logo, the headline and the bar stay the clear front layer.
void BootScreen::drawBackdrop(SDL_Renderer* r, float runSec) {
    const kit::Canvas cv = kit::canvas();
    const kit::Look& L = kit::look();
    constexpr kit::Argb kSky = kit::argb(0x5C94FC);
    kit::fill(r, {0, 0, cv.w, cv.h}, kSky);
    if (backdropTex) {
        int w = 0, h = 0;
        SDL_QueryTexture(backdropTex, nullptr, nullptr, &w, &h);
        if (w > 0 && h > 0) {
            // Whole device pixels per picture pixel (crisp), about one unit per picture pixel like the game's own view.
            const float cs = std::max(0.01f, cv.scale);
            const bool crisp = cs >= 1.5f;
            SDL_SetTextureScaleMode(backdropTex, crisp ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
            const float px = crisp ? std::max(1.0f, std::round(cs)) / cs : 1.0f;
            const float tw = w * px, th = h * px;
            const float drift = std::fmod(std::max(0.0f, runSec) * 6.0f, tw);  // 6 u a second (Reduce motion: still)
            const float x0 = std::round((-(anim::reduceMotion() ? 0.0f : drift)) * cs) / cs;
            const float y0 = std::round((cv.h - th) * cs) / cs;  // hills on the bottom edge
            for (float x = x0; x < cv.w; x += tw) {
                const SDL_FRect dst{x, y0, tw, th};
                SDL_RenderCopyF(r, backdropTex, nullptr, &dst);
            }
        }
    }
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.55f));  // softened: the page colour over it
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
    runner = runbar::load(*bootTex, sd);  // Mario's real run frames (the shared SMB MarioSmall sheet); none = no Mario
}

namespace {
// What the next boot step loads (the steps between boot.frame() calls: app/main.cpp, AppContext::AppContext).
const char* bootStatus(int pct) {
    if (pct >= 100) return "Ready!";
    if (pct >= 95) return "Loading the title screen";
    if (pct >= 80) return "Loading sounds";
    if (pct >= 70) return "Loading settings";
    if (pct >= 60) return "Loading the editor";
    if (pct >= 50) return "Loading your levels";
    if (pct >= 40) return "Loading menus";
    return "Loading levels";
}
}  // namespace

void BootScreen::drawCard(SDL_Renderer* r, int pct, float runSec) {
    const int clamped = std::clamp(pct, 0, 100);
    // The game's pixel font for every line here (Anthony: "Loading... 100%" came out in the smooth system-looking font once
    // the menus had loaded it, late in the boot). Held on Pixel for this card only, the player's choice restored after.
    const int prevMenuFont = kit::menuFont();
    kit::setMenuFont(2);
    const kit::Canvas cv = kit::begin(r);
    const UiSkin* prevFont = kit::pixelFont();  // borrowed for this frame only (the skin dies in done())
    kit::setPixelFont(bootSkin.get());
    const kit::Look& L = kit::look();
    drawBackdrop(r, runSec);
    const float cx = cv.w / 2, cs = std::max(0.01f, cv.scale);
    auto snapY = [cs](float v) { return std::round(v * cs) / cs; };
    // One group, centred on the screen: logo, gap, LOADING, room for Mario, the bar, gap, the status line.
    constexpr float kHead = 16, kGapLogo = 8, kMarioRoom = 20, kBarH = 12, kGapStatus = 7, kStatusH = 13;
    // The logo (Options > Logo), as the title draws it (Kit fix, Anthony 2026-12-09 "make them like pixel nice"): pixel art at
    // a whole number of screen pixels per logo pixel, nearest-neighbour, on whole screen pixels; never over its design size.
    // Small canvases (under 1.5 px per unit: the 3DS, UI 50 %) draw it smaller than 1:1 and smooth.
    float logoW = 0, logoH = 0, logoS = 0;
    int texW = 0, texH = 0;
    if (logoTex) {
        SDL_QueryTexture(logoTex, nullptr, nullptr, &texW, &texH);
        const float k = static_cast<float>(std::max(1, logoScale));
        const float dw = texW / k, dh = texH / k;
        const float rest = kGapLogo + kHead + kMarioRoom + kBarH + kGapStatus + kStatusH;
        const float maxH = std::max(0.0f, std::min(cv.h * 0.46f, cv.h - 16 - rest));
        const float fit = std::min({1.0f, maxH / std::max(1.0f, dh), (cv.w - 24) / std::max(1.0f, dw)});
        const bool crisp = cs >= 1.5f;
        SDL_SetTextureScaleMode(logoTex, crisp ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
        // Crisp: the largest whole number of screen pixels per logo pixel, up to 12 % over the space rather than a big shrink
        // (the title's rule; plain floor() halved the logo at UI 50 %, where a unit is 1.8 px).
        logoS = crisp ? std::max(1.0f, std::floor(fit * cs * 1.12f)) / cs : fit;
        logoW = dw * logoS;
        logoH = dh * logoS;
    }
    const float total = (logoH > 0 ? logoH + kGapLogo : 0) + kHead + kMarioRoom + kBarH + kGapStatus + kStatusH;
    float y = snapY((cv.h - total) / 2);
    if (logoH > 0) {
        const float x0 = std::round((cx - logoW / 2) * cs) / cs;
        const SDL_FRect dst{x0, y, std::round(logoW * cs) / cs, std::round(logoH * cs) / cs};
        SDL_RenderCopyF(r, logoTex, nullptr, &dst);
        y += logoH + kGapLogo;
    }
    // The in-game headline treatment (the game's pixel font, outline + shadow), like PAUSE / STAGE CLEAR; its colours from
    // the softened backdrop's brightness (a light UI theme: dark letters, light outline).
    const kit::Argb page = kit::mix(kit::argb(0x5C94FC), L.bg | 0xFF000000u, 0.55f);
    if (bootSkin) kit::headline(r, "LOADING", cx, y + kHead / 2, kHead, cv.w - 32, kit::headlineColoursOnPage(page));
    y += kHead + kMarioRoom;
    // The running-Mario pill bar (shared with the level-load screen: game/ui/RunBar.h).
    const float barW = std::min(240.0f, cv.w - 48);
    runbar::draw(r, {std::round(cx - barW / 2), y, barW, kBarH}, clamped / 100.0f, runSec, runner);
    y += kBarH + kGapStatus;
    // What is loading now, in a small kit pill (the page's panel colour) so it reads on the backdrop.
    if (bootSkin) {
        const char* label = bootStatus(clamped);
        const float tw = kit::textW(label, 8);
        const kit::FRect chip{std::round(cx - tw / 2 - 8), y, std::round(tw + 16), kStatusH};
        kit::roundFill(r, chip, chip.h / 2, kit::withAlpha(L.panel, 0.88f));
        kit::textMid(r, label, cx, chip.y, chip.h, 8, L.text, kit::Align::Center);
    }
    kit::setPixelFont(prevFont);
    kit::end(r);
    kit::setMenuFont(prevMenuFont);
}

void BootScreen::saveProofShots() {
    const char* dir = std::getenv("MVR_BOOT_SHOT");
    if (!dir || !*dir) return;
    int w = 1280, h = 720;
    if (const char* sz = std::getenv("MVR_BOOT_SIZE")) std::sscanf(sz, "%dx%d", &w, &h);
    if (w <= 0 || h <= 0) return;
    SDL_Renderer* r = window.renderer();
    SDL_Texture* prev = SDL_GetRenderTarget(r);
    SDL_Texture* t = SDL_CreateTexture(r, mvr::kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, w, h);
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
        if (std::getenv("MVR_BOOT_SHOT")) { loadAssets(); loadLogo(); loadBackdrop(); saveProofShots(); }
    }
#if !defined(__3DS__) && !defined(__WII__)  // consoles: the loading screen at once (CLAUDE.md)
    if (!bootShownAt && SDL_GetTicks() - bootStart < 100) return;
#endif
    SDL_PumpEvents();  // keeps the window responsive (not "not responding") while loading
    loadAssets();      // once; small (the font sheet + MarioSmall), and a failure only leaves parts out
#ifdef __3DS__
    if (pct > 0) { loadLogo(); loadBackdrop(); }  // the 3DS's first frame shows at once (sky only); logo + picture join next
#else
    loadLogo();
#ifdef __WII__
    if (pct > 0) loadBackdrop();  // Wii: no extra picture decode before the first frame shows
#else
    loadBackdrop();
#endif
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
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
    // Dev: MVR_BOOT_HOLD=<seconds> keeps the real window on the 40 % frame (screenshots of the screen mid-load).
    static bool holding = false;
    if (pct == 40 && !holding) {
        if (const char* hold = std::getenv("MVR_BOOT_HOLD")) {
            holding = true;
            const Uint32 until = SDL_GetTicks() + static_cast<Uint32>(std::max(0.0, std::atof(hold)) * 1000.0);
            while (SDL_GetTicks() < until) { SDL_Delay(16); frame(40); }
        }
    }
#endif
}

void BootScreen::done() {
    if (bootShownAt)
        while (SDL_GetTicks() - bootShownAt < 300) { frame(100); SDL_Delay(16); }  // min 0.3 s once shown (ours)
    runner = runbar::Runner{};
    if (backdropTex) SDL_DestroyTexture(backdropTex);
    backdropTex = nullptr;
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
    auto finishShots = [&](int status) {
        shotSkin.reset();
        shotTex.reset();
        viewerPtr.reset();
        shutdownBeforeRenderer();
        IMG_Quit();
        window.close();
        return status;
    };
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
                // MVR_SHOT_STILL=1: drawn as with Reduce motion (no pop-in fade): a still of the open box at any tick.
                if (viewer.dialogue().on) {
                    DialogueView dv = viewer.dialogue();
                    const bool still = std::getenv("MVR_SHOT_STILL") != nullptr;
                    if (still) { dv.reveal = 1 << 20; dv.openTicks = 1 << 10; dv.pageTicks = dv.idleTicks = 1 << 20; }  // the page fully typed
                    viewer.setDialogueLayout(drawDialogue(r, *shotSkin, dv, still));
                }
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
        return finishShots(0);
    }
    // MVR_SHOT_SAMPLE=<style> plays the small sample stage of that style instead (no level file needed).
    // MVR_SHOT_INDEX=<n> plays level number n of the list.
    if (std::getenv("MVR_SHOT_LEVEL") || std::getenv("MVR_SHOT_SAMPLE") || std::getenv("MVR_SHOT_INDEX")) {
        if (std::getenv("MVR_SHOT_HD")) { window.setHdWorld(true); viewer.setHdTextures(true); }  // dev: Options > HD textures on (2x world + @2x pictures)
        // MVR_SHOT_WINDOW=<w>x<h>: the shot window's size (HUD layout checks at 1280x720, 1024x768, a narrow window...; #118).
        if (const char* ws = std::getenv("MVR_SHOT_WINDOW")) {
            int ww = 0, wh = 0;
            if (std::sscanf(ws, "%dx%d", &ww, &wh) == 2 && ww > 0 && wh > 0) SDL_SetWindowSize(window.sdlWindow(), ww, wh);
        }
        if (std::getenv("MVR_SHOT_NO_PMETER")) viewer.setRunSpeedMeter(false);  // Options > Run speed meter Off (#118)
        if (const char* ch = std::getenv("MVR_SHOT_CHAR")) viewer.setCharacter(ch);
        bool opened = true;
        if (const char* lv = std::getenv("MVR_SHOT_LEVEL")) opened = viewer.openLevel(viewer.addLevelFile(lv));
        else if (const char* ix = std::getenv("MVR_SHOT_INDEX")) opened = viewer.openLevel(static_cast<size_t>(std::atoi(ix)));
        else viewer.openStyleSample(std::getenv("MVR_SHOT_SAMPLE"), std::getenv("MVR_SHOT_THEME") ? std::getenv("MVR_SHOT_THEME") : "");
        if (!opened) {  // b6-polish3: a missing / unreadable level was a hard crash (json type_error.306) further on
            const char* lv = std::getenv("MVR_SHOT_LEVEL");
            SDL_Log("Proof shot: %s (%s)", LevelViewer::openErrorText(lv ? lv : "").c_str(), viewer.loadError().c_str());
            return finishShots(2);
        }
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);
        if (std::getenv("MVR_SHOT_PERGAME_HUD")) viewer.setPerGameHud(true);
        viewer.startPlaytest();
        if (std::getenv("MVR_SHOT_BIG")) viewer.setPowerState(true, 0);  // again: starting the playtest made him small (proof shots of big Mario)
        if (const char* f = std::getenv("MVR_SHOT_FORM")) viewer.setPowerState(true, std::atoi(f));  // 1 = Fire (powerup::Form), as with --play
        if (const char* co = std::getenv("MVR_SHOT_COSTUME")) viewer.wearCostume(std::atoi(co));  // costume proof shots (e.g. 1002 Yumetaro)
        if (std::getenv("MVR_SHOT_STAR")) viewer.addPreviewItem(Item::Kind::Star, 5, 11, 0, 2005);
        if (std::getenv("MVR_SHOT_CLOCK")) viewer.addPreviewItem(Item::Kind::Clock, 4, 12, 0, 2028);  // dev: a Clock (0x7ec) to walk into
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
            // MVR_SHOT_INPUT="<from>-<to>:<keys>;..." holds keys over a tick range (L R U D J=jump B=run S=spin), e.g. "1-40:R;41-60:UJ".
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
                            case 'S': in.spin = true; break;
                            default: break;
                        }
                    }
                    if (*p == ';') ++p;
                }
            }
            if (scenery) in = {};
            viewer.setTestInput(in);
            if (const char* hit = std::getenv("MVR_SHOT_HIT")) { if (t == std::atoi(hit)) viewer.testHit(); }  // dev: hurt Mario at that tick (proof of the shrink path)
            if (const char* kill = std::getenv("MVR_SHOT_KILL")) {  // dev: kill every walking enemy at that tick (Goombas squashed, the rest knocked away)
                if (t == std::atoi(kill)) viewer.beatDryBowsersForTest();
                if (t == std::atoi(kill))
                    for (Enemy& e : viewer.enemiesForTest()) {
                        if (!e.active() || e.state() != Enemy::State::Walk) continue;
                        if (e.kind() == Enemy::Kind::Goomba) e.stomp(e.x());
                        else e.knockAway(e.x() - 10.0f);
                    }
            }
            if (const char* bc = std::getenv("MVR_SHOT_BREAK_CRATES")) {  // dev: break every crate at that tick (NPC fall / debris proof, Beta 6)
                if (t == std::atoi(bc))
                    for (size_t i = 0; i < viewer.batch3().gizmos.size(); ++i)
                        if (viewer.batch3().gizmos[i].type == 6065 && viewer.batch3().gizmos[i].active) viewer.damageCrate(i, 99);
            }
            viewer.tick();
            if (std::getenv("MVR_TRACE")) {  // dev: per-tick Mario numbers (speed, animation frame) for A/B runs
                const auto mp = viewer.marioPose();
                SDL_Log("trace t=%d x=%.2f vx=%.3f big=%d shape=%d anim=%s slot=%d/%d delay=%d", t, viewer.playerX(), viewer.player().vx(),
                        viewer.player().big() ? 1 : 0, viewer.shapeChanging() ? 1 : 0, mp.anim.c_str(), mp.slot, mp.frames, mp.delay);
            if (std::getenv("MVR_TRACE_ENEMIES")) {
                SDL_Log("trace-mario t=%d y=%.2f vy=%.2f", t, viewer.player().y(), viewer.player().vy());
                int n = 0;
                for (const Enemy& e : viewer.enemies())
                    SDL_Log("trace-enemy t=%d #%d type=%d state=%d x=%.2f y=%.2f vx=%.2f", t, n++, e.type(), static_cast<int>(e.state()), e.x(), e.y(), e.vx());
            }
            }
            if (scenery) {
                viewer.panCamera(t * 0.5, viewer.cameraY());
                SDL_Log("attract cam t=%d x=%.2f", t, viewer.cameraX());
            }
            static const int posEvery = std::getenv("MVR_SHOT_POS") ? 1 : 60;  // MVR_SHOT_POS=1: a line for every tick
            if (t == 1 || t % posEvery == 0) SDL_Log("shot t=%d playing=%d px=%.1f py=%.1f cam=%.0f,%.0f lvl=%dx%d", t, viewer.playing() ? 1 : 0, viewer.playerX(), viewer.player().y(), viewer.cameraX(), viewer.cameraY(), viewer.level().widthTiles, viewer.level().heightTiles);
            if (at.find("," + std::to_string(t) + ",") != std::string::npos) {
                if (const char* cx = std::getenv("MVR_SHOT_CAM_X")) viewer.setCamera(std::atof(cx), viewer.cameraY());
                if (const char* cy = std::getenv("MVR_SHOT_CAM_Y")) viewer.setCamera(viewer.cameraX(), std::atof(cy));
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
        return finishShots(0);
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
    return finishShots(0);
}

}  // namespace mvr
