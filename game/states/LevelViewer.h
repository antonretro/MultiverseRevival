#pragma once
#include <memory>
#include <string>
#include <vector>
#include "engine/assets/Level.h"
#include "engine/assets/Theme.h"

struct SDL_Renderer;
union SDL_Event;

namespace mvr {

class TextureCache;

// First milestone: load real levels and draw them (tiles + object markers), scroll with the
// arrow keys, PageUp/PageDown to switch level. No gameplay yet.
class LevelViewer {
public:
    LevelViewer(SDL_Renderer* r, std::string dataDir);
    ~LevelViewer();

    void handleEvent(const SDL_Event& e);
    void tick();
    void render(double alpha);
    std::string status() const;

    size_t levelCount() const { return levelFiles_.size(); }
    void openLevel(size_t index);

private:
    SDL_Renderer* renderer_;
    std::string dataDir_;
    std::unique_ptr<TextureCache> textures_;
    std::vector<std::string> levelFiles_;
    size_t current_ = 0;
    Level level_;
    std::vector<uint16_t> display_;  // level_.tiles with ground shapes applied
    ResolvedTheme theme_;
    std::string error_;
    double camX_ = 0, camY_ = 0, prevCamX_ = 0, prevCamY_ = 0;
    int scrollX_ = 0, scrollY_ = 0;
};

}  // namespace mvr
