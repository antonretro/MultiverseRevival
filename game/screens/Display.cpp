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
        constexpr bool android = true;
#else
        constexpr bool android = false;
#endif
        if (mvr::touchOverlayVisible(android, a.config.touchControls, a.touch.hasTouched(), a.touch.lastTouchMs(), SDL_GetTicks()))
            mvr::drawTouchOverlay(r, a.touch, ow, oh, [&](int cx, int cy, const char* text) {
                a.skin.text(r, text, cx - static_cast<int>(std::string_view(text).size()) * 4, cy - 4);
            });
    }
}

#ifdef __3DS__
n3ds::TouchMap Display::touchMap() const {
    // Options and the stats cards draw on the bottom screen at 1:1 and take bottom-screen pixels (D17); the play HUD has
    // nothing to tap. Anything else: 1:1 too until a screen draws there.
    return {};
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
        a.skin.text(r, mvr::n3ds::statsLine(), 2, 226);
        a.window.endBottom();
        SDL_RenderFlush(r);
        mvr::n3ds::mark(3);
    }
#endif
}

}  // namespace mvr
