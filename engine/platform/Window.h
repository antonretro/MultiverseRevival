#pragma once
#include <string>
#include "engine/platform/Screen.h"

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;
union SDL_Event;

namespace mvr {

// The original renders to a 416x240 virtual screen (seen in v7.8 logs:
// "RenderManager::InitLightOverlay 416 x 240"). We keep that for the game world and scale it up with
// integer-sharp pixels, letterboxing as needed. The UI is drawn after it at the window's real resolution
// (engine/platform/Screen.h). A frame:
//   beginWorld()  … draw the world at 416x240 …  endWorld()
//   beginUi()     … draw HUD / menus / editor in UI units (screenLayout().uiW x uiH) …  endUi()
//   present()
class Window {
public:
    static constexpr int kVirtualWidth = ScreenLayout::kWorldW;
    static constexpr int kVirtualHeight = ScreenLayout::kWorldH;

    bool open(const std::string& title, int scale, bool vsync);
    void close();
    SDL_Renderer* renderer() const { return renderer_; }

    void beginWorld();
    void endWorld();     // updates screenLayout() and puts the world on the window
    void beginUi();
    void beginMenuArea();  // draw a 416x240 menu centred on the UI canvas
    void endMenuArea();
    void endUi();
    void present();
    SDL_Texture* worldTarget() const { return world_; }
    // Mouse events arrive in window coordinates: turn them into UI units.
    void toUi(SDL_Event& e) const;

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* world_ = nullptr;
};

}  // namespace mvr
