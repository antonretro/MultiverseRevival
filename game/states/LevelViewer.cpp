#include "game/states/LevelViewer.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/assets/GroundAutoTile.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"

namespace mvr {

namespace fs = std::filesystem;
static constexpr int T = Level::kTileSize;

LevelViewer::LevelViewer(SDL_Renderer* r, std::string dataDir)
    : renderer_(r), dataDir_(std::move(dataDir)), textures_(std::make_unique<TextureCache>(r)) {
    fs::path mapDir = fs::path(dataDir_) / "Resources" / "Map";
    if (fs::exists(mapDir))
        for (const auto& e : fs::recursive_directory_iterator(mapDir)) {
            auto ext = e.path().extension().string();
            if (e.is_regular_file() && (ext == ".sfmb_map" || ext == ".map")) levelFiles_.push_back(e.path().string());
        }
    std::sort(levelFiles_.begin(), levelFiles_.end());

    try {
        mario_ = loadSprite((fs::path(dataDir_) / "Resources" / "Sprite").string(), "MarioSmall");
    } catch (const std::exception& ex) {
        SDL_Log("MarioSmall.sprite not loaded: %s", ex.what());
    }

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

    // Theme folder first, then SMB as the base style, then the shared sprite folder.
    textures_ = std::make_unique<TextureCache>(renderer_);
    textures_->setSearchPaths({(styleDir / "Sprite").string(),
                               (fs::path(dataDir_) / "Resources" / "GameThemes" / "SMB" / "Sprite").string(),
                               (fs::path(dataDir_) / "Resources" / "Sprite").string()});

    stageGravity_ = level_.raw.value("Gravity", 0.33f);
    if (stageGravity_ <= 0) stageGravity_ = 0.33f;

    // Start point: MapObject 1003 (present exactly once in 91 of 94 demo levels; tile coordinates),
    // else the editor's "Design.PlayBot" position (pixels, feet), else the left edge.
    spawnX_ = 24;
    spawnY_ = static_cast<float>(level_.heightTiles * T - 3 * T);
    bool found = false;
    for (const PlacedObject& o : level_.objects)
        if (o.group == "MapObject" && o.type == 1003) {
            spawnX_ = static_cast<float>(o.x * T + T / 2);
            spawnY_ = static_cast<float>((o.y + 1) * T);
            found = true;
            break;
        }
    if (!found)
        if (auto d = level_.raw.find("Design"); d != level_.raw.end() && d->is_object())
            if (auto p = d->find("PlayBot"); p != d->end() && p->is_object()) {
                spawnX_ = p->value("X", spawnX_);
                spawnY_ = p->value("Y", spawnY_) + 1.0f;
            }
    respawn();

    std::string title = "Multiverse Revival — " + status();
    SDL_SetWindowTitle(SDL_RenderGetWindow(renderer_), title.c_str());
}

void LevelViewer::respawn() {
    player_.spawn(spawnX_, spawnY_);
    prevPX_ = player_.x();
    prevPY_ = player_.y();
    followCamera();
    prevCamX_ = camX_;
    prevCamY_ = camY_;
}

std::string LevelViewer::status() const {
    if (levelFiles_.empty()) return error_;
    std::string name = fs::path(levelFiles_[current_]).filename().string();
    if (!error_.empty()) return "[" + std::to_string(current_ + 1) + "/" + std::to_string(levelFiles_.size()) + "] " + name + " — ERROR: " + error_;
    return "[" + std::to_string(current_ + 1) + "/" + std::to_string(levelFiles_.size()) + "] " +
           (level_.title.empty() ? name : level_.title) + " (" + (level_.gameTheme.empty() ? "SMB" : level_.gameTheme) + "/" +
           theme_.name + ", " + std::to_string(level_.widthTiles) + "x" + std::to_string(level_.heightTiles) + " tiles)";
}

// Status: inferred — every non-empty tile is solid for now. The original has per-tile collision types
// (semi-solids, slopes, hidden blocks, decoration); those come next.
bool LevelViewer::isSolid(int tx, int ty) const {
    if (tx < 0 || tx >= level_.widthTiles) return true;  // level edges are walls
    if (ty < 0 || ty >= level_.heightTiles) return false;
    return level_.tileAt(tx, ty) != 0;
}

void LevelViewer::handleEvent(const SDL_Event& e) {
    if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) return;
    const bool down = e.type == SDL_KEYDOWN;
    switch (e.key.keysym.sym) {
        case SDLK_LEFT: input_.left = down; scrollX_ = down ? -1 : (scrollX_ < 0 ? 0 : scrollX_); break;
        case SDLK_RIGHT: input_.right = down; scrollX_ = down ? 1 : (scrollX_ > 0 ? 0 : scrollX_); break;
        case SDLK_UP: scrollY_ = down ? -1 : 0; break;
        case SDLK_DOWN: scrollY_ = down ? 1 : 0; break;
        case SDLK_z: case SDLK_SPACE: input_.jump = down; break;
        case SDLK_x: case SDLK_LSHIFT: case SDLK_RSHIFT: input_.run = down; break;
        case SDLK_TAB: if (down) playing_ = !playing_; break;
        case SDLK_r: if (down) respawn(); break;
        case SDLK_PAGEDOWN: if (down && !levelFiles_.empty()) openLevel((current_ + 1) % levelFiles_.size()); break;
        case SDLK_PAGEUP: if (down && !levelFiles_.empty()) openLevel((current_ + levelFiles_.size() - 1) % levelFiles_.size()); break;
        default: break;
    }
}

void LevelViewer::followCamera() {
    const double maxX = std::max(0, level_.widthTiles * T - Window::kVirtualWidth);
    const double maxY = std::max(0, level_.heightTiles * T - Window::kVirtualHeight);
    camX_ = std::clamp(static_cast<double>(player_.x()) - Window::kVirtualWidth / 2.0, 0.0, maxX);
    // Keep Mario in the lower part of the screen, like the original's single-row levels.
    camY_ = std::clamp(static_cast<double>(player_.y()) - Window::kVirtualHeight * 0.65, 0.0, maxY);
}

void LevelViewer::tick() {
    prevCamX_ = camX_;
    prevCamY_ = camY_;
    if (!error_.empty()) return;

    if (playing_) {
        prevPX_ = player_.x();
        prevPY_ = player_.y();
        player_.tick(input_, [this](int tx, int ty) { return isSolid(tx, ty); }, stageGravity_);
        if (player_.y() > level_.heightTiles * T + 48) respawn();  // fell into a pit
        animClock_ += std::max(0.15f, std::fabs(player_.vx()) * 0.12f);
        followCamera();
    } else {
        const bool fast = SDL_GetModState() & KMOD_SHIFT;
        camX_ += scrollX_ * (fast ? 12.0 : 4.0);
        camY_ += scrollY_ * (fast ? 12.0 : 4.0);
        const double maxX = std::max(0, level_.widthTiles * T - Window::kVirtualWidth);
        const double maxY = std::max(0, level_.heightTiles * T - Window::kVirtualHeight);
        camX_ = std::clamp(camX_, 0.0, maxX);
        camY_ = std::clamp(camY_, 0.0, maxY);
    }
}

void LevelViewer::drawPlayer(int cx, int cy, double alpha) {
    if (mario_.frames.empty()) return;
    SDL_Texture* sheet = textures_->get(mario_.image);
    if (!sheet) return;

    const char* animName = "Idle";
    if (!player_.onGround()) animName = player_.vy() < 0 ? "Jump" : "JumpDown";
    else if (player_.skidding()) animName = "Skid";
    else if (std::fabs(player_.vx()) > 2.9f) animName = "RunMax";
    else if (std::fabs(player_.vx()) > 0.05f) animName = "Run";
    const SpriteAnimation* anim = mario_.animation(animName);
    if (!anim || anim->frames.empty()) anim = mario_.animation("Idle");
    if (!anim || anim->frames.empty()) return;
    const int frameIndex = anim->frames[static_cast<size_t>(animClock_) % anim->frames.size()];
    if (frameIndex < 0 || frameIndex >= static_cast<int>(mario_.frames.size())) return;
    const SpriteFrame& f = mario_.frames[frameIndex];

    const double px = prevPX_ + (player_.x() - prevPX_) * alpha;
    const double py = prevPY_ + (player_.y() - prevPY_) * alpha;
    const bool flip = player_.facing() < 0;
    const float ox = flip ? f.w - f.ox : f.ox;
    SDL_Rect src{f.x, f.y, f.w, f.h};
    SDL_Rect dst{static_cast<int>(std::lround(px - ox)) - cx, static_cast<int>(std::lround(py - f.oy)) - cy, f.w, f.h};
    SDL_RenderCopyEx(renderer_, sheet, &src, &dst, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void LevelViewer::render(double alpha) {
    const int bg = theme_.bgColor;
    SDL_SetRenderDrawColor(renderer_, (bg >> 16) & 0xff, (bg >> 8) & 0xff, bg & 0xff, 255);
    SDL_RenderClear(renderer_);
    if (!error_.empty()) return;

    const int cx = static_cast<int>(prevCamX_ + (camX_ - prevCamX_) * alpha);
    const int cy = static_cast<int>(prevCamY_ + (camY_ - prevCamY_) * alpha);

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

    // Objects: coloured outlines until each object type gets its real sprite. Start point (1003) is hidden.
    for (const PlacedObject& o : level_.objects) {
        if (o.group == "MapObject" && o.type == 1003) continue;
        const bool tileCoords = o.group == "MapObject";  // MapObject X/Y are tiles; others are pixels (feet). Status: inferred.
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

    if (playing_) drawPlayer(cx, cy, alpha);
}

}  // namespace mvr
