// Theme previews for the editor's Theme menu: a small sample stage drawn in any style / theme ("like taking photos").
// The sample's layout is ours (ground, a row of bricks with a ? block, a pipe, a Goomba).
#include <SDL.h>
#include "engine/assets/GroundAutoTile.h"
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

namespace mvr {

using nlohmann::json;
static constexpr int T = Level::kTileSize;

struct LevelViewer::PreviewSave {
    Level level;
    double camX = 0, camY = 0;
    bool playing = false;
};

void LevelViewer::beginPreview() {
    if (preview_) return;
    preview_ = std::make_shared<PreviewSave>();
    preview_->level = openStageLevel();
    preview_->camX = camX_;
    preview_->camY = camY_;
    preview_->playing = playing_;
}

void LevelViewer::endPreview() {
    if (!preview_) return;
    const auto saved = preview_;
    preview_.reset();
    level_ = saved->level;
    pristineTiles_.clear();
    setupLevel();
    playing_ = saved->playing;
    setCamera(saved->camX, saved->camY);
}

void LevelViewer::loadPreviewStage(const std::string& style, const std::string& theme) {
    Level lv;
    lv.widthTiles = 2 * Level::kPageTiles;
    lv.heightTiles = Level::kPageTiles;
    lv.tiles.assign(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
    auto set = [&](int x, int y, uint16_t id) { lv.tiles[static_cast<size_t>(y) * lv.widthTiles + x] = id; };
    for (int y = lv.heightTiles - 3; y < lv.heightTiles; ++y)
        for (int x = 0; x < lv.widthTiles; ++x) set(x, y, GroundAutoTile::kGround);
    for (int x = 7; x <= 11; ++x) set(x, 9, x == 9 ? 2 : 1);  // bricks with a ? block
    set(3, 9, 2);
    lv.gameTheme = style;
    lv.theme = theme;
    lv.raw = {{"GameTheme", style}, {"Theme", theme}, {"MaxPage", 2}, {"MaxVerticalPage", 1},
              {"MapObject", json::array({{{"Type", 1003}, {"X", 2}, {"Y", 12}},
                                         {{"Type", 1001}, {"X", 19}, {"Y", 11}, {"Length", 2}, {"Direction", 0}}})},
              {"Enemy", json::array({{{"Type", 3001}, {"X", 14 * T + 8.0}, {"Y", 13.0 * T}}})}};
    refreshObjects(lv);
    level_ = std::move(lv);
    pristineTiles_.clear();
    setupLevel();
    playing_ = false;
    camX_ = prevCamX_ = 0;
    camY_ = prevCamY_ = 0;
}

std::vector<std::string> LevelViewer::previewThemes(const std::string& style) {
    // The catalog knows a style's themes: no sample stage (setupLevel loads sheets and costs tens of ms) just for a list.
    std::vector<std::string> names = catalog_.themes(style);
    if (names.empty()) names = {"Overworld", "Underground", "Castle", "Underwater"};  // as themeNames()
    return names;
}

bool LevelViewer::renderPreview(const std::string& style, const std::string& theme, SDL_Texture* target) {
    if (!target) return false;
    if (!preview_) beginPreview();
    loadPreviewStage(style, theme);
    if (!error_.empty()) return false;
    // Draw at the original 416x240 whatever the window's view / zoom is, then put the renderer back.
    ScreenLayout& s = screenLayout();
    const int ww = s.worldW, wh = s.worldH;
    s.worldW = ScreenLayout::kWorldW;
    s.worldH = ScreenLayout::kWorldH;
    SDL_Texture* oldTarget = SDL_GetRenderTarget(renderer_);
    float sx = 1, sy = 1;
    SDL_RenderGetScale(renderer_, &sx, &sy);
    SDL_Rect vp;
    SDL_RenderGetViewport(renderer_, &vp);
    SDL_SetRenderTarget(renderer_, target);
    SDL_RenderSetScale(renderer_, 1, 1);
    SDL_RenderSetViewport(renderer_, nullptr);
    render(1.0);
    SDL_SetRenderTarget(renderer_, oldTarget);
    SDL_RenderSetScale(renderer_, sx, sy);
    SDL_RenderSetViewport(renderer_, oldTarget || vp.w > 0 ? &vp : nullptr);
    s.worldW = ww;
    s.worldH = wh;
    return true;
}

}  // namespace mvr
