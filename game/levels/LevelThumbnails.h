#pragma once
#include <cstdint>
#include <list>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "game/levels/LevelLibrary.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class LevelViewer;

// Card pictures for the LEVELS hub, made lazily: a card asks get() while it is on screen; a cached PNG
// (MyLevels/.thumbs/<hash>.png) is loaded, otherwise the level is queued and work() renders it later with a
// LevelViewer kept only for thumbnails. Only what is on screen is ever made, so 600+ levels cost nothing until they are
// scrolled to. The PNGs are renders of the player's own data: they stay next to the exe and never go into git. Ours (the
// original's stage lists show no level pictures).
// Size (Anthony: the 104x60 pictures were "so pixelated and super low res"): the start view is rendered at 2x (832x480,
// with the style's @2x art where it has it) and box-shrunk exactly 2:1 to 416x240, drawn with smooth scaling, so a card
// at 1080p (about 320 px wide) shows a sharp picture. The 3DS keeps the old 104x60 (memory, a 400x240 screen).
class LevelThumbnails {
public:
#ifdef __3DS__
    static constexpr int kRenderScale = 1, kW = 104, kH = 60;  // 416x240 / 4
    static constexpr size_t kMaxTextures = 120;                // kept in video memory (LRU)
#else
    static constexpr int kRenderScale = 2, kW = 416, kH = 240;  // 832x480 / 2
    static constexpr size_t kMaxTextures = 48;                  // 400 KB each, kept in video memory (LRU)
#endif
    // Part of every cache key: a new picture size makes new files, so old small pictures are made again.
    static constexpr int kCacheVersion = 2;
    static constexpr int kLoadsPerFrame = 6;     // PNG loads per frame (keeps scrolling smooth)

    LevelThumbnails(SDL_Renderer* r, std::string cacheDir);
    ~LevelThumbnails();
    LevelThumbnails(const LevelThumbnails&) = delete;
    LevelThumbnails& operator=(const LevelThumbnails&) = delete;

    // The picture if ready, else nullptr (and the level is queued). Call once per visible card per frame.
    // `maxLoads`: PNG loads allowed this frame (the hub lowers it while the list scrolls).
    SDL_Texture* get(const LevelInfo& lv, int maxLoads = kLoadsPerFrame);
    // True when rendering this level failed (the card shows a plain box).
    bool failed(const LevelInfo& lv) const { return failed_.count(key(lv)) != 0; }
    // Renders the most recently asked-for queued level (at most `count`). Changes the render target and restores
    // nothing: call before Window::beginWorld. Drops queue entries no card asked for since the last call.
    void work(LevelViewer& viewer, int count = 1);
    bool busy() const { return !queue_.empty(); }
    void beginFrame() { loadsThisFrame_ = 0; }
    int loadsThisFrame() const { return loadsThisFrame_; }  // PNG loads so far this frame (the hub counts them in its budget)

    // Where this level's picture is (or will be) cached: <cacheDir>/<key>.png. Exists once a card has shown the level.
    std::string cachePath(const LevelInfo& lv) const;
    // Cache file name: hash of path + size + time ("3fa2c1d0e5b7a964.png"), so an edited level gets a new picture.
    static std::string key(const LevelInfo& lv);
    // Box-filter shrink of an ARGB8888 image (tests use it directly).
    static void downscale(const uint32_t* src, int sw, int sh, uint32_t* dst, int dw, int dh);

private:
    SDL_Texture* touch(const std::string& k);
    void insert(const std::string& k, SDL_Texture* t);

    SDL_Renderer* r_;
    std::string dir_;
    SDL_Texture* target_ = nullptr;  // 416x240 render target
    std::unordered_map<std::string, std::pair<SDL_Texture*, std::list<std::string>::iterator>> tex_;
    std::list<std::string> lru_;  // front = most recent
    std::vector<std::pair<std::string, std::string>> queue_;  // (key, level path), in the order cards asked
    std::unordered_set<std::string> asked_;                   // keys asked for since the last work()
    std::unordered_set<std::string> failed_;
    int loadsThisFrame_ = 0;
};

}  // namespace mvr
