#pragma once
#include <string>
#include <unordered_map>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

// Loads PNGs once and keeps them. Looks through a list of folders in order, so a theme
// folder can override the shared Resources/Sprite folder.
class TextureCache {
public:
    explicit TextureCache(SDL_Renderer* r) : renderer_(r) {}
    ~TextureCache();

    void setSearchPaths(std::vector<std::string> dirs) { dirs_ = std::move(dirs); }
    // name without extension, e.g. "TileOverworld". Returns nullptr if not found.
    SDL_Texture* get(const std::string& name);

private:
    SDL_Renderer* renderer_;
    std::vector<std::string> dirs_;
    std::unordered_map<std::string, SDL_Texture*> cache_;
};

}  // namespace mvr
