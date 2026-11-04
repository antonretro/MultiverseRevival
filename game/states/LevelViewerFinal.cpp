// LevelViewer: the last object batch: Vine item (2017), Sky Exit (1015), Frozen Ice (6036), Loop Resetter (6060).
// Behaviour and its evidence labels live in game/objects/{GrowingVine,SkyExit,FrozenIce,LoopResetter}.h.
#include <SDL.h>
#include <algorithm>
#include <cmath>

#include "engine/audio/Audio.h"
#include "engine/platform/Window.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

bool LevelViewer::isFinalObject(const std::string& group, int type) {
    return (group == "MapObject" && type == 1015) || (group == "EventObject" && (type == 6036 || type == 6060));
}

void LevelViewer::spawnFinal() {
    fin_.reset();
    auto each = [this](const char* key, auto&& fn) {
        auto it = level_.raw.find(key);
        if (it == level_.raw.end() || !it->is_array()) return;
        for (const auto& o : *it)
            if (o.is_object()) fn(o.value("Type", 0), static_cast<float>(o.value("X", 0.0)), static_cast<float>(o.value("Y", 0.0)));
    };
    each("MapObject", [this](int type, float x, float) {
        if (type == 1015) { fin_.hasSkyExit = true; fin_.skyExit = SkyExit::fromObject(x); }
    });
    each("EventObject", [this](int type, float x, float y) {
        if (type == 6036) fin_.ices.emplace_back(x, y);
        else if (type == 6060) fin_.resetters.emplace_back(x, y);
    });
}

// A block that held item 2017 was hit: a vine grows out of its top.
void LevelViewer::growVine(int tx, int ty) {
    const float x = tx * T + T / 2.0f, y = static_cast<float>(ty * T);
    const int maxTiles = std::min(GrowingVine::kDefaultTiles, std::max(1, ty));
    b1_.vines.emplace_back(x, y, 1);
    fin_.growing.push_back({GrowingVine(x, y, maxTiles), b1_.vines.size() - 1});
    playSE("Vine");
}

void LevelViewer::updateFinal() {
    for (auto& g : fin_.growing)
        if (g.vine.tick() && g.index < b1_.vines.size()) b1_.vines[g.index] = VineLadder(g.vine.x(), g.vine.y(), g.vine.tiles());
    if (dyingTicks_ > 0) return;
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    const float ml = px - Player::kHalfWidth, mr = px + Player::kHalfWidth, mt = py - ph, mb = py;

    for (FrozenIce& ice : fin_.ices) {
        if (ice.gone()) continue;
        if (ice.tick()) { playSE("FrozenBlockBreak"); continue; }
        if (!ice.touches(ml, mt, mr, mb)) continue;
        const FrozenIce::Touch t = ice.touch(giantTicks_ > 0);
        if (t == FrozenIce::Touch::Shatter) { playSE("FrozenBlockBreak"); ++fin_.iceBreaks; }
        else if (t == FrozenIce::Touch::Freeze && starTicks_ <= 0 && invincibleTicks_ <= 0) frozenTicks_ = 120;
    }
    for (LoopResetter& r : fin_.resetters) {
        if (!r.tick(r.touches(ml, mt, mr, mb))) continue;
        for (LoopHandler& h : b3_.handlers) h.clearFlags();
        ++fin_.mazeResets;
    }
}

// Fell out of the bottom of a stage with a Sky Exit: back at the exit column, no life lost. True when it handled the fall.
bool LevelViewer::skyExitFall() {
    if (!fin_.hasSkyExit) return false;
    player_.spawn(fin_.skyExit.exitX, SkyExit::kReturnY);
    const double maxCam = std::max(0.0, static_cast<double>(level_.widthTiles * T - screenLayout().worldW));
    camX_ = prevCamX_ = std::clamp(static_cast<double>(fin_.skyExit.cameraX()), 0.0, maxCam);
    ++fin_.skyReturns;
    return true;
}

void LevelViewer::drawFinal(int cx, int cy) {
    if (!playing_) return;  // in the editor the generic object marker is shown
    for (const FrozenIce& ice : fin_.ices) {
        if (ice.gone()) continue;
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        const bool blink = ice.life() < 90 && (ice.life() / 4) % 2 == 0;  // about to melt: blinks (ours)
        SDL_SetRenderDrawColor(renderer_, 150, 220, 255, blink ? 90 : 170);
        SDL_Rect r{static_cast<int>(ice.x()) - 16 - cx, static_cast<int>(ice.y()) - 32 - cy, 32, 32};
        SDL_RenderFillRect(renderer_, &r);
        SDL_SetRenderDrawColor(renderer_, 230, 250, 255, 255);
        SDL_RenderDrawRect(renderer_, &r);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }
}

}  // namespace mvr
