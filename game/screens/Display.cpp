// The display layer (D1b, docs/screens_refactor.md): the window's own pixels after the UI pass (the touch overlay) and the
// secondary target (the New 3DS bottom screen; D17 adds the Wii U GamePad here). Was the end of main()'s render.
#include "game/screens/Display.h"
#include <SDL.h>
#include <string>
#include <string_view>
#include "engine/platform/TouchControls.h"
#include "engine/platform/Window.h"
#include "game/screens/AppContext.h"
#include "game/screens/ScreenFlags.h"
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#include "platform/3ds/N3dsSystem.h"
#endif

namespace mvr {

void Display::drawTouchOverlay(SDL_Renderer* r, const ScreenFlags& flags) {
    if (flags.touchOverlay && !hasSecondary()) {  // touch overlay, on the window's pixels (endUi reset the scale)
        int ow = 0, oh = 0;
        SDL_GetRendererOutputSize(r, &ow, &oh);
#ifdef __ANDROID__
        // One APK for every Android device (Beta 5): phones show the overlay; TV boxes (leanback) and devices with no
        // touchscreen show it only after a touch; a connected pad (handhelds, a pad on a phone) hides it until the next
        // touch, and using a pad / remote hides it again (lastPadMs). All read live, so plugging a pad in switches at once.
        const bool android = SDL_IsAndroidTV() != SDL_TRUE && SDL_GetNumTouchDevices() > 0 &&
                             !(a.pads.count() > 0 && !a.touch.hasTouched());
#else
        constexpr bool android = false;
#endif
        if (mvr::touchOverlayVisible(android, a.config.touchControls, a.touch.hasTouched(), a.touch.lastTouchMs(), SDL_GetTicks(),
                                     a.lastPadMs))
            mvr::drawTouchOverlay(r, a.touch, ow, oh, [&](int cx, int cy, const char* text) {
                a.skin.text(r, text, cx - static_cast<int>(std::string_view(text).size()) * 4, cy - 4);
            });
    }
}

#ifdef __3DS__
namespace {
constexpr float kScaledW = 320.0f / ScreenLayout::kWorldW;           // a 416x240 menu shown 320 px wide
constexpr int kScaledH = static_cast<int>(ScreenLayout::kWorldH * kScaledW + 0.5f);
constexpr int kScaledY = (240 - kScaledH) / 2;
}  // namespace

Display::Bottom Display::bottomMode() const {
    if (a.statsScreen.active()) return Bottom::Top;  // the stats cards have their own top / bottom pair
    if (a.osk.active()) return Bottom::Top;          // the on-screen keyboard owns the touch screen; the menu stays on top
    switch (a.screen) {
        case ScreenId::Play: case ScreenId::Intro: case ScreenId::Result: case ScreenId::Map: case ScreenId::Editor:
        case ScreenId::Options:
            return Bottom::Top;
        case ScreenId::Adventure: case ScreenId::Ask: case ScreenId::Levels: case ScreenId::Name: case ScreenId::PickIcon:
        case ScreenId::Profile: case ScreenId::Worlds:
            return Bottom::Scaled;
        default:
            return Bottom::Native;
    }
}

ScreenLayout Display::bottomLayout(Bottom mode) const {
    ScreenLayout l = screenLayout();
    l.uiScale = 1;
    l.uiW = mode == Bottom::Scaled ? ScreenLayout::kWorldW : 320;
    l.uiH = 240;
    l.menuX = (l.uiW - ScreenLayout::kWorldW) / 2;  // Native: a 416 menu area loses 48 px each side (canvas screens ignore it)
    l.menuY = 0;
    l.outW = l.uiW;
    l.outH = l.uiH;
    return l;
}

n3ds::TouchMap Display::touchMap() const {
    // Native menus and Options / the stats cards: bottom-screen pixels. Scaled menus: back to the 416x240 canvas.
    n3ds::TouchMap m;
    if (bottomMode() == Bottom::Scaled) {
        m.scale = kScaledW;
        m.oy = kScaledY;
        m.areaY = kScaledY;
        m.areaH = kScaledH;
    }
    return m;
}
#endif

void Display::drawSecondary([[maybe_unused]] SDL_Renderer* r, [[maybe_unused]] const ScreenFlags& flags) {
#ifdef __3DS__
    {
        static int lastScreen = -1;  // screen changes in log.txt (sdmc:/3ds/MultiverseRevival/), for test runs and bug reports
        if (static_cast<int>(a.screen) != lastScreen) {
            lastScreen = static_cast<int>(a.screen);
            mvr::n3ds::logLine("screen " + std::to_string(lastScreen));
        }
    }
    {  // 3DS bottom screen (ours): the HUD (the console has real buttons); in the editor a touch copy of the top screen at 80%
        const bool inPlay = flags.playBottom;
        mvr::n3ds::frameTick(inPlay ? a.viewer.currentFile() + " " + a.viewer.styleName() + "/" + a.viewer.themeName() : std::string());
        SDL_N3DS_SetStereo(a.config.stereo3d, a.config.stereoDepth / 5.0f);  // Options > 3D effect / 3D depth
        a.window.beginBottom();
        SDL_SetRenderDrawColor(r, 20, 24, 48, 255);
        SDL_RenderClear(r);
        mvr::ScreenLayout& lay = mvr::screenLayout();
        const mvr::ScreenLayout saved = lay;
        if (a.osk.active()) {  // the on-screen keyboard: tap the keys with the stylus
            a.osk.draw(r, a.skin, true);
        } else if (a.screen == ScreenId::Editor) {
            const float k = mvr::n3ds::kMirrorScale;
            SDL_RenderSetScale(r, k, k);
            SDL_Rect top{0, 0, 400, 240};
            SDL_RenderSetViewport(r, &top);
            SDL_Rect dst{lay.worldX, lay.worldY, lay.screenW, lay.screenH};
            SDL_RenderCopy(r, a.window.worldTarget(), nullptr, &dst);
            a.editor->renderUi();
            SDL_RenderSetViewport(r, nullptr);
            SDL_RenderSetScale(r, 1, 1);
            a.skin.text(r, "STYLUS = MOUSE  (TOUCH THE PICTURE)", 8, mvr::n3ds::kMirrorH + 8);
        } else if (menuOnBottom()) {  // Beta 5: the screen's menu on the touch screen, the game on top
            const Bottom mode = bottomMode();
            lay = bottomLayout(mode);
            if (mode == Bottom::Native) {
                a.current().drawUi(r, lay.uiW, lay.uiH);
                a.fx.draw(r, lay.uiW, lay.uiH);
            } else {
                if (!menuCanvas_) {
                    menuCanvas_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, lay.uiW, lay.uiH);
                    if (menuCanvas_) SDL_SetTextureScaleMode(menuCanvas_, SDL_ScaleModeLinear);  // smooth, not uneven pixels
                }
                if (menuCanvas_) {
                    SDL_SetRenderTarget(r, menuCanvas_);
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_SetRenderDrawColor(r, 20, 24, 48, 255);
                    SDL_RenderClear(r);
                    a.current().drawUi(r, lay.uiW, lay.uiH);
                    a.fx.draw(r, lay.uiW, lay.uiH);
                    SDL_SetRenderTarget(r, nullptr);  // back to the bottom screen
                    SDL_RenderSetViewport(r, nullptr);
                    SDL_RenderSetScale(r, 1, 1);
                    const SDL_Rect dst{0, kScaledY, 320, kScaledH};
                    SDL_RenderCopy(r, menuCanvas_, nullptr, &dst);
                }
            }
            lay = saved;
        } else if (a.screen == ScreenId::Options) {  // D17: the Options panel on the touch screen
            a.options.setBottomScreen(320, 240);
            a.options.draw(r, a.skin);
        } else if (a.statsScreen.active()) {  // D3 / D17: the tappable card grid and Back
            lay.uiW = 320, lay.uiH = 240, lay.uiScale = 1;
            a.statsScreen.drawBottom(r, a.skin);
            lay = saved;
        } else if (inPlay) {
            lay.uiW = 320, lay.uiH = 220, lay.uiScale = 1;
            a.viewer.renderHud();
            lay = saved;
        } else {
            a.skin.text(r, "MULTIVERSE REVIVAL", 160 - 18 * 4, 108);
        }
        if (mvr::n3ds::showStats()) a.skin.text(r, mvr::n3ds::statsLine(), 2, 226);  // args.txt --stats
        a.window.endBottom();
        SDL_RenderFlush(r);
        mvr::n3ds::mark(3);
    }
#endif
}

}  // namespace mvr
