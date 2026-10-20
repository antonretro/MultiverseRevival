#pragma once
#include <string>
#include <unordered_map>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Rect;

namespace mvr {

// Loads PNGs once and keeps them. Looks through a list of folders in order, so a theme
// folder can override the shared Resources/Sprite folder.
class TextureCache {
public:
    explicit TextureCache(SDL_Renderer* r) : renderer_(r) {}
    ~TextureCache();

    void setSearchPaths(std::vector<std::string> dirs) { dirs_ = std::move(dirs); tiers_ = {dirs_}; }
    // Folder groups in the original's order (style, BaseTheme, shared; FUN_00613950 slots 1, 5, 9). get() still
    // searches them all in order.
    void setSearchTiers(std::vector<std::vector<std::string>> tiers);
    // name without extension, e.g. "TileOverworld". Returns nullptr if not found.
    SDL_Texture* get(const std::string& name);
    bool exists(const std::string& name) const;  // a <name>.png in any search folder (no loading)

    // A themed sheet image, the original's way (Demo FUN_00613950 -> FUN_00613c90 / FUN_00613210, confirmed):
    // for each folder group: <base><suffix> for every suffix in order, then <base>Overworld, then <plain> (the sheet's
    // own image, usually <base>). `sep` goes between base and suffix ("_" for E_<Name>_<Theme>). Returns the image name
    // found ("" if none). step (optional): 0.. = index into suffixes, -1 = Overworld, -2 = plain; tier = folder group.
    struct Found { std::string image; int step = -3; int tier = -1; };
    Found findThemed(const std::string& base, const std::vector<std::string>& suffixes, const std::string& plain,
                     const std::string& sep = "") const;

    // HD textures (v7.8 "<name>@2x.png", drawn at 50% scale; official wiki). When on, get() also loads the @2x file
    // next to the one it found, and drawTexture() uses it while the world target is 2x.
    void setHd(bool on) { hd_ = on; }
    int hdCount() const { return hdCount_; }

private:
    SDL_Renderer* renderer_;
    std::vector<std::string> dirs_;
    std::vector<std::vector<std::string>> tiers_;
    std::unordered_map<std::string, SDL_Texture*> cache_;
    mutable std::unordered_map<std::string, bool> exists_;
    bool hd_ = false;
    int hdCount_ = 0;
};

// World drawing scale: 1 = the 416x240 target, 2 = an 832x480 target drawn with SDL_RenderSetScale(2), where a
// texture that has an @2x partner draws from that partner (src rect doubled). Set by Window::beginWorld.
void setWorldHdScale(int scale);
int worldHdScale();
// SDL_RenderCopy / SDL_RenderCopyEx that pick the @2x partner when the world is drawn at 2x. Same arguments.
int drawTexture(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst);
int drawTextureEx(SDL_Renderer* r, SDL_Texture* tex, const SDL_Rect* src, const SDL_Rect* dst, double angle, int flip);

}  // namespace mvr
