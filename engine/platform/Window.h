#pragma once
#include <string>
#include "engine/platform/Screen.h"

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;
union SDL_Event;

namespace mvr {

// The original renders to a 416x240 virtual screen (seen in v7.8 logs:
// "RenderManager::InitLightOverlay 416 x 240"). That is the default world view; Options > View can widen it
// (Fill / Large) and the editor can zoom out (engine/platform/Screen.h). The world target is scaled up with
// integer-sharp pixels, letterboxing as needed. The UI is drawn after it at the window's real resolution. A frame:
//   beginWorld()  … draw the world at screenLayout().worldW x worldH …  endWorld()
//   beginUi()     … draw HUD / menus / editor in UI units (screenLayout().uiW x uiH) …  endUi()
//   present()
class Window {
public:
    // The original's screen. Code that draws the world uses the runtime size: screenLayout().worldW / worldH.
    static constexpr int kVirtualWidth = ScreenLayout::kWorldW;
    static constexpr int kVirtualHeight = ScreenLayout::kWorldH;

    bool open(const std::string& title, int scale, bool vsync);
    void close();
    SDL_Renderer* renderer() const { return renderer_; }
    SDL_Window* sdlWindow() const { return window_; }
    static inline bool preferOpenGl = false;  // set before open() (desktop): the OpenGL renderer, for the Wonder 3D backgrounds; else SDL's own pick
    static inline bool startHidden = false;  // set before open(): the window is never shown (tests: --pad-script)

    void beginWorld();   // updates screenLayout() (and resizes the world target to match)
    void endWorld();     // puts the world on the window
    void repeatWorld();  // puts the last finished world on the window again (a "Loading" frame while the main thread is busy)
    void beginUi();
    void beginMenuArea();  // draw a 416x240 menu centred on the UI canvas
    void endMenuArea();
    void endUi();
    void present();
    // Options > Frame rate (ours): vsync on = frames wait for the screen (60 or the monitor's own rate); off = Unlimited.
    // False when the renderer refused (the old setting stays).
    bool setVSync(bool on);
    bool vsync() const { return vsync_; }
    int refreshRate() const;  // the window's monitor, Hz (60 when SDL cannot tell)
    // 3DS: draw the bottom touch screen (320x240, 1:1, no world target) between beginBottom and endBottom, after endUi.
    // Elsewhere they do nothing and hasBottomScreen() is false.
    void beginBottom();
    void endBottom();
    static constexpr bool hasBottomScreen() {
#ifdef __3DS__
        return true;
#else
        return false;
#endif
    }
    SDL_Texture* worldTarget() const { return world_; }
    // HD textures: draw the world into a 2x target (when the window is big enough) so @2x pictures keep detail.
    void setHdWorld(bool on) { hdWorld_ = on; }
    // Mouse events arrive in window coordinates: turn them into UI units.
    void toUi(SDL_Event& e) const;

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* world_ = nullptr;
    bool hdWorld_ = false;
    bool vsync_ = false;
    int worldW_ = 0, worldH_ = 0;
};

}  // namespace mvr
