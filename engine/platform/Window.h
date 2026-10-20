#pragma once
#include <string>

struct SDL_Window;
struct SDL_Renderer;

namespace mvr {

// The original renders to a 416x240 virtual screen (seen in v7.8 logs:
// "RenderManager::InitLightOverlay 416 x 240"). We keep that and scale it up with
// integer-sharp pixels, letterboxing as needed.
class Window {
public:
    static constexpr int kVirtualWidth = 416;
    static constexpr int kVirtualHeight = 240;

    bool open(const std::string& title, int scale, bool vsync);
    void close();
    SDL_Renderer* renderer() const { return renderer_; }

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
};

}  // namespace mvr
