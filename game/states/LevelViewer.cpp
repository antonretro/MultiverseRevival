#include "game/states/LevelViewer.h"
#include <SDL.h>
#include <algorithm>
#include <filesystem>
#include "engine/assets/GroundAutoTile.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"

namespace mvr {

namespace fs = std::filesystem;

LevelViewer::LevelViewer(SDL_Renderer* r, std::string dataDir)
    : renderer_(r), dataDir_(std::move(dataDir)), textures_(std::make_unique<TextureCache>(r)) {
    fs::path mapDir = fs::path(dataDir_) / "Resources" / "Map";
    if (fs::exists(mapDir))
        for (const auto& e : fs::recursive_directory_iterator(mapDir)) {
            auto ext = e.path().extension().string();
            if (e.is_regular_file() && (ext == ".sfmb_map" || ext == ".map")) levelFiles_.push_back(e.path().string());
        }
    std::sort(levelFiles_.begin(), levelFiles_.end());
    if (levelFiles_.empty()) error_ = "No levels found in " + mapDir.string();
    else openLevel(0);
}

LevelViewer::~LevelViewer() = default;

void LevelViewer::openLevel(size_t index) {
    current_ = index;
    error_.clear();
    try {
        level_ = loadLevel(levelFiles_[index]);
    } catch (const std::exception& ex) {
        error_ = ex.what();
        level_ = Level{};
        return;
    }
    display_ = GroundAutoTile::shape(level_, level_.raw.value("RandomSeed", 0));

    std::string style = level_.gameTheme.empty() ? "SMB" : level_.gameTheme;
    fs::path styleDir = fs::path(dataDir_) / "Resources" / "GameThemes" / style;
    ThemeSettings settings;
    settings.load(styleDir.string());
    theme_ = settings.resolve(level_.theme);
    if (level_.backgroundColor >= 0) theme_.bgColor = level_.backgroundColor & 0xFFFFFF;

    // Theme folder first, then the shared sprite folder (and SMB as the base style).
    textures_ = std::make_unique<TextureCache>(renderer_);
    textures_->setSearchPaths({(styleDir / "Sprite").string(),
                               (fs::path(dataDir_) / "Resources" / "GameThemes" / "SMB" / "Sprite").string(),
                               (fs::path(dataDir_) / "Resources" / "Sprite").string()});

    // Start where the original's editor camera was, if stored; otherwise bottom-left.
    camX_ = 0;
    camY_ = std::max(0, level_.heightTiles * Level::kTileSize - Window::kVirtualHeight);
    if (auto d = level_.raw.find("Design"); d != level_.raw.end() && d->is_object()) {
        if (auto c = d->find("Camera"); c != d->end() && c->is_object()) {
            camX_ = c->value("X", camX_);
            camY_ = c->value("Y", camY_);
        }
    }
    prevCamX_ = camX_;
    prevCamY_ = camY_;

    std::string title = "Multiverse Revival — " + status();
    SDL_SetWindowTitle(SDL_RenderGetWindow(renderer_), title.c_str());
}

std::string LevelViewer::status() const {
    if (levelFiles_.empty()) return error_;
    std::string name = fs::path(levelFiles_[current_]).filename().string();
    if (!error_.empty()) return "[" + std::to_string(current_ + 1) + "/" + std::to_string(levelFiles_.size()) + "] " + name + " — ERROR: " + error_;
    return "[" + std::to_string(current_ + 1) + "/" + std::to_string(levelFiles_.size()) + "] " +
           (level_.title.empty() ? name : level_.title) + " (" + (level_.gameTheme.empty() ? "SMB" : level_.gameTheme) + "/" +
           theme_.name + ", " + std::to_string(level_.widthTiles) + "x" + std::to_string(level_.heightTiles) + " tiles)";
}

void LevelViewer::handleEvent(const SDL_Event& e) {
    if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) return;
    const bool down = e.type == SDL_KEYDOWN;
    switch (e.key.keysym.sym) {
        case SDLK_LEFT: scrollX_ = down ? -1 : 0; break;
        case SDLK_RIGHT: scrollX_ = down ? 1 : 0; break;
        case SDLK_UP: scrollY_ = down ? -1 : 0; break;
        case SDLK_DOWN: scrollY_ = down ? 1 : 0; break;
        case SDLK_PAGEDOWN: if (down && !levelFiles_.empty()) openLevel((current_ + 1) % levelFiles_.size()); break;
        case SDLK_PAGEUP: if (down && !levelFiles_.empty()) openLevel((current_ + levelFiles_.size() - 1) % levelFiles_.size()); break;
        default: break;
    }
}

void LevelViewer::tick() {
    prevCamX_ = camX_;
    prevCamY_ = camY_;
    const bool fast = SDL_GetModState() & KMOD_SHIFT;
    camX_ += scrollX_ * (fast ? 12.0 : 4.0);
    camY_ += scrollY_ * (fast ? 12.0 : 4.0);
    const double maxX = std::max(0, level_.widthTiles * Level::kTileSize - Window::kVirtualWidth);
    const double maxY = std::max(0, level_.heightTiles * Level::kTileSize - Window::kVirtualHeight);
    camX_ = std::clamp(camX_, 0.0, maxX);
    camY_ = std::clamp(camY_, 0.0, maxY);
}

void LevelViewer::render(double alpha) {
    const int bg = theme_.bgColor;
    SDL_SetRenderDrawColor(renderer_, (bg >> 16) & 0xff, (bg >> 8) & 0xff, bg & 0xff, 255);
    SDL_RenderClear(renderer_);
    if (!error_.empty()) return;

    const int cx = static_cast<int>(prevCamX_ + (camX_ - prevCamX_) * alpha);
    const int cy = static_cast<int>(prevCamY_ + (camY_ - prevCamY_) * alpha);
    constexpr int T = Level::kTileSize;

    // Tiles: id n -> frame n in the 16-wide tile sheet (16x16 px each).
    if (SDL_Texture* sheet = textures_->get(theme_.tileImage)) {
        int sheetW = 0, sheetH = 0;
        SDL_QueryTexture(sheet, nullptr, nullptr, &sheetW, &sheetH);
        const int perRow = std::max(1, sheetW / T);
        const int maxId = perRow * (sheetH / T);
        for (int ty = cy / T; ty <= (cy + Window::kVirtualHeight) / T; ++ty)
            for (int tx = cx / T; tx <= (cx + Window::kVirtualWidth) / T; ++tx) {
                if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) continue;
                const int id = display_[static_cast<size_t>(ty) * level_.widthTiles + tx];
                if (id == 0 || id >= maxId) continue;
                SDL_Rect src{(id % perRow) * T, (id / perRow) * T, T, T};
                SDL_Rect dst{tx * T - cx, ty * T - cy, T, T};
                SDL_RenderCopy(renderer_, sheet, &src, &dst);
            }
    }

    // Objects: coloured markers until each object type gets its real sprite.
    for (const PlacedObject& o : level_.objects) {
        // MapObject coordinates are in tiles; everything else is in pixels (bottom-centre anchor). Status: inferred.
        const bool tileCoords = o.group == "MapObject";
        const int px = tileCoords ? static_cast<int>(o.x) * T : static_cast<int>(o.x) - T / 2;
        const int py = tileCoords ? static_cast<int>(o.y) * T : static_cast<int>(o.y) - T;
        SDL_Rect r{px - cx, py - cy, T, T};
        if (r.x + T < 0 || r.y + T < 0 || r.x > Window::kVirtualWidth || r.y > Window::kVirtualHeight) continue;
        if (o.group == "Enemy") SDL_SetRenderDrawColor(renderer_, 220, 40, 40, 255);
        else if (o.group == "Item") SDL_SetRenderDrawColor(renderer_, 250, 200, 40, 255);
        else if (o.group == "MapObject") SDL_SetRenderDrawColor(renderer_, 40, 180, 60, 255);
        else SDL_SetRenderDrawColor(renderer_, 200, 80, 220, 255);
        SDL_RenderDrawRect(renderer_, &r);
    }
}

}  // namespace mvr
