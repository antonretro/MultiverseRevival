#include "game/states/LevelViewer.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/assets/GroundAutoTile.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "game/objects/ObjectSprites.h"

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
    buildStructures();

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

static bool enemyKind(int type, Enemy::Kind& kind) {
    switch (type) {
        case 3001: case 3043: kind = Enemy::Kind::Goomba; return true;      // Goomba, Galoomba
        case 3002: case 3009: kind = Enemy::Kind::GreenKoopa; return true;  // Turtle
        case 3004: case 3005: kind = Enemy::Kind::RedKoopa; return true;    // RedTurtle
        default: return false;
    }
}

void LevelViewer::spawnEnemies() {
    enemies_.clear();
    for (const PlacedObject& o : level_.objects) {
        Enemy::Kind kind;
        if (o.group == "Enemy" && enemyKind(o.type, kind)) {
            enemies_.emplace_back(kind, static_cast<float>(o.x), static_cast<float>(o.y));
            enemies_.back().setLevelBottom(static_cast<float>(level_.heightTiles * T));
        }
    }
}

void LevelViewer::respawn() {
    spawnEnemies();
    dyingTicks_ = 0;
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

// Collision class from the original table (game/physics/TileCollision). Level sides are walls; above/below is open.
TileCollision LevelViewer::collisionAt(int tx, int ty) const {
    if (tx < 0 || tx >= level_.widthTiles) return TileCollision::Solid;
    if (ty < 0 || ty >= level_.heightTiles) return TileCollision::None;
    if (structureSolid_[static_cast<size_t>(ty) * level_.widthTiles + tx]) return TileCollision::Solid;
    return tileCollision(level_.tileAt(tx, ty));
}

void LevelViewer::buildStructures() {
    pipes_.clear();
    structureSolid_.assign(static_cast<size_t>(level_.widthTiles) * level_.heightTiles, 0);
    auto it = level_.raw.find("MapObject");
    if (it == level_.raw.end() || !it->is_array()) return;
    for (const auto& o : *it) {
        if (!o.is_object() || o.value("Type", 0) != 1001) continue;
        Pipe p;
        p.x = o.value("X", 0);
        p.y = o.value("Y", 0);
        p.length = o.value("Length", 0);
        p.direction = o.value("Direction", 0);
        p.color = o.value("Color", 0);
        if (p.direction == 0 && p.length <= 0) {
            // No Length: the pipe runs down from its head until it meets solid ground (World 1-1's pipes: 2, 3, 4, 4 tall).
            int y = p.y + 1;
            while (y < level_.heightTiles && tileCollision(level_.tileAt(p.x, y)) != TileCollision::Solid) ++y;
            p.length = std::max(1, y - p.y);
        }
        if (p.length <= 0) p.length = 2;
        pipes_.push_back(p);
        if (p.direction == 0)
            for (int dy = 0; dy < p.length; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    const int tx = p.x + dx, ty = p.y + dy;
                    if (tx >= 0 && ty >= 0 && tx < level_.widthTiles && ty < level_.heightTiles)
                        structureSolid_[static_cast<size_t>(ty) * level_.widthTiles + tx] = 1;
                }
    }
}

// Green pipes come from the theme's tile sheet (head 14/15, body 30/31); coloured ones from Pipe.png, where each colour
// is a 5-tile-wide block with the vertical pipe in its columns 3–4 (head row 0, body row 1). Status: placed by eye;
// Color 1/2/3 -> orange/blue/red is a guess.
void LevelViewer::drawStructures(int cx, int cy) {
    SDL_Texture* tiles = textures_->get(theme_.tileImage);
    SDL_Texture* coloured = textures_->get("Pipe");
    for (const Pipe& p : pipes_) {
        if (p.direction != 0) {
            SDL_SetRenderDrawColor(renderer_, 40, 180, 60, 255);
            SDL_Rect r{p.x * T - cx, p.y * T - cy, 2 * T, std::max(1, p.length) * T};
            SDL_RenderDrawRect(renderer_, &r);
            continue;
        }
        for (int dy = 0; dy < p.length; ++dy)
            for (int dx = 0; dx < 2; ++dx) {
                SDL_Texture* sheet = tiles;
                int col = 14 + dx, row = dy == 0 ? 0 : 1;  // tiles 14/15 (head), 30/31 (body)
                if (p.color >= 1 && p.color <= 3 && coloured) {
                    sheet = coloured;
                    col = (p.color - 1) * 5 + 3 + dx;
                    row = dy == 0 ? 0 : 1;
                }
                if (!sheet) continue;
                SDL_Rect src{col * T, row * T, T, T};
                SDL_Rect dst{(p.x + dx) * T - cx, (p.y + dy) * T - cy, T, T};
                SDL_RenderCopy(renderer_, sheet, &src, &dst);
            }
    }
}

void LevelViewer::drawObjects(int cx, int cy) {
    const std::string env = theme_.name;
    for (const PlacedObject& o : level_.objects) {
        if (o.group == "MapObject" && (o.type == 1003 || o.type == 1001)) continue;  // start point hidden, pipes drawn above
        if (o.group == "Item") continue;  // items sit inside blocks (Index), revealed when hit
        if (Enemy::Kind k; o.group == "Enemy" && enemyKind(o.type, k)) continue;  // live enemies draw themselves
        const bool tileCoords = o.group == "MapObject";  // MapObject X/Y are tiles; others are pixels (feet). Status: inferred.
        if (const ObjectLook* look = tileCoords ? nullptr : objectLook(o.group, o.type)) {
            const SpriteSheet* sheet = objectSheet(look->sheet);
            SDL_Texture* tex = nullptr;
            if (sheet) {
                if (look->imagePrefix[0]) tex = textures_->get(std::string(look->imagePrefix) + env);
                if (!tex && look->imagePrefix[0]) tex = textures_->get(std::string(look->imagePrefix) + "Overworld");
                if (!tex) tex = textures_->get(sheet->image);
            }
            if (sheet && tex && !look->frames.empty()) {
                const int fi = look->frames[(tick_ / std::max(1, look->ticksPerFrame)) % look->frames.size()];
                if (fi >= 0 && fi < static_cast<int>(sheet->frames.size())) {
                    const SpriteFrame& f = sheet->frames[fi];
                    SDL_Rect src{f.x, f.y, f.w, f.h};
                    SDL_Rect dst{static_cast<int>(o.x - f.ox) - cx, static_cast<int>(o.y - f.oy) - cy, f.w, f.h};
                    SDL_RenderCopy(renderer_, tex, &src, &dst);
                    continue;
                }
            }
        }
        const int px = tileCoords ? static_cast<int>(o.x) * T : static_cast<int>(o.x) - T / 2;
        const int py = tileCoords ? static_cast<int>(o.y) * T : static_cast<int>(o.y) - T;
        SDL_Rect r{px - cx, py - cy, T, T};
        if (r.x + T < 0 || r.y + T < 0 || r.x > Window::kVirtualWidth || r.y > Window::kVirtualHeight) continue;
        if (o.group == "Enemy") SDL_SetRenderDrawColor(renderer_, 220, 40, 40, 255);
        else if (o.group == "MapObject") SDL_SetRenderDrawColor(renderer_, 40, 180, 60, 255);
        else SDL_SetRenderDrawColor(renderer_, 200, 80, 220, 255);
        SDL_RenderDrawRect(renderer_, &r);
    }
}

const SpriteSheet* LevelViewer::objectSheet(const std::string& name) {
    auto it = objectSheets_.find(name);
    if (it != objectSheets_.end()) return it->second.frames.empty() ? nullptr : &it->second;
    SpriteSheet s;
    try {
        s = loadSprite((fs::path(dataDir_) / "Resources" / "Sprite").string(), name);
    } catch (const std::exception& ex) {
        SDL_Log("%s.sprite not loaded: %s", name.c_str(), ex.what());
    }
    auto& slot = objectSheets_[name] = std::move(s);
    return slot.frames.empty() ? nullptr : &slot;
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

void LevelViewer::updateEnemies() {
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    // Wake enemies once they are within a tile of the screen. Status: inferred activation range.
    for (Enemy& e : enemies_)
        if (!e.active() && e.x() > camX_ - T && e.x() < camX_ + Window::kVirtualWidth + T) e.activate();
    for (Enemy& e : enemies_) e.tick(collide, stageGravity_);

    // Sliding shells knock out every other enemy they touch.
    for (Enemy& s : enemies_) {
        if (s.state() != Enemy::State::ShellSliding) continue;
        for (Enemy& e : enemies_) {
            if (&e == &s || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Gone || e.state() == Enemy::State::Squashed) continue;
            if (std::fabs(e.x() - s.x()) < e.halfWidth() + s.halfWidth() && e.y() > s.y() - s.height() && e.y() - e.height() < s.y())
                e.knockAway(s.x());
        }
    }

    // Mario vs enemies. Stomp = falling and feet were above the enemy's top half last tick. Status: inferred.
    const float px = player_.x(), py = player_.y();
    for (Enemy& e : enemies_) {
        if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
        const bool overlapX = std::fabs(e.x() - px) < e.halfWidth() + Player::kHalfWidth;
        const bool overlapY = py > e.y() - e.height() && py - Player::kHeight < e.y();
        if (!overlapX || !overlapY) continue;
        const bool fromAbove = player_.vy() > 0 && prevPY_ <= e.y() - e.height() * 0.5f;
        if (fromAbove) {
            if (e.stomp(px)) player_.bounce(input_.jump);
        } else if (e.state() == Enemy::State::Shell) {
            e.kick(px);
        } else if (e.harmful()) {
            dyingTicks_ = 1;  // small Mario: any hit is fatal
            deathVy_ = -4.0f;
            return;
        }
    }
}

void LevelViewer::drawEnemies(int cx, int cy) {
    const SpriteSheet* sheet = objectSheet("Enemy");
    if (!sheet) return;
    SDL_Texture* tex = textures_->get("Enemy" + theme_.name);
    if (!tex) tex = textures_->get("EnemyOverworld");
    if (!tex) return;
    for (const Enemy& e : enemies_) {
        if (e.state() == Enemy::State::Gone) continue;
        const int fi = e.frame(tick_);
        if (fi < 0 || fi >= static_cast<int>(sheet->frames.size())) continue;
        const SpriteFrame& f = sheet->frames[fi];
        const bool fx = e.flipX(), fy = e.flipY();
        const float ox = fx ? f.w - f.ox : f.ox;
        SDL_Rect src{f.x, f.y, f.w, f.h};
        SDL_Rect dst{static_cast<int>(std::lround(e.x() - ox)) - cx, static_cast<int>(std::lround(e.y() - f.oy)) - cy, f.w, f.h};
        if (dst.x + dst.w < 0 || dst.x > Window::kVirtualWidth || dst.y > Window::kVirtualHeight || dst.y + dst.h < 0) continue;
        const int flip = (fx ? SDL_FLIP_HORIZONTAL : 0) | (fy ? SDL_FLIP_VERTICAL : 0);
        SDL_RenderCopyEx(renderer_, tex, &src, &dst, 0, nullptr, static_cast<SDL_RendererFlip>(flip));
    }
}

void LevelViewer::panCamera(double dx) {
    const double maxX = std::max(0, level_.widthTiles * T - Window::kVirtualWidth);
    camX_ = prevCamX_ = std::clamp(camX_ + dx, 0.0, maxX);
}

void LevelViewer::tick() {
    ++tick_;
    prevCamX_ = camX_;
    prevCamY_ = camY_;
    if (!error_.empty()) return;

    if (playing_) {
        prevPX_ = player_.x();
        prevPY_ = player_.y();
        if (dyingTicks_ > 0) {
            // Death: pause, pop up, fall off the screen, then restart the level. Status: inferred timing.
            ++dyingTicks_;
            if (dyingTicks_ > 30) { deathVy_ = std::min(deathVy_ + stageGravity_, 4.0f); player_.spawn(player_.x(), player_.y() + deathVy_); }
            if (dyingTicks_ > 180) respawn();
            return;
        }
        player_.tick(input_, [this](int tx, int ty) { return collisionAt(tx, ty); }, stageGravity_);
        if (player_.y() > level_.heightTiles * T + 48) respawn();  // fell into a pit
        animClock_ += std::max(0.15f, std::fabs(player_.vx()) * 0.12f);
        updateEnemies();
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
    if (dyingTicks_ > 0) animName = "DieFreeze";
    else if (!player_.onGround()) animName = player_.vy() < 0 ? "Jump" : "JumpDown";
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

    drawStructures(cx, cy);
    drawObjects(cx, cy);
    drawEnemies(cx, cy);
    if (playing_) drawPlayer(cx, cy, alpha);
}

}  // namespace mvr
