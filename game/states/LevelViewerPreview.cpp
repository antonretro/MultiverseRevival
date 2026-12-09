// Theme previews for the editor's Theme menu: a small sample stage drawn in any style / theme ("like taking photos").
// The sample's layout is ours (ground, a row of bricks with a ? block, a pipe, a Goomba).
#include <SDL.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <utility>
#include "engine/assets/GroundAutoTile.h"
#include "engine/audio/Audio.h"
#include "engine/audio/SoundLibrary.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TexturePrefetch.h"
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

namespace mvr {

namespace fs = std::filesystem;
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
    if (std::getenv("MVR_SAMPLE_TEST")) {  // screenshot checks (ours): more walkers to see their facing, hearts mode on
        for (const auto& [type, tx] : {std::pair{3043, 17}, std::pair{3022, 20}, std::pair{3002, 23}, std::pair{3004, 26}})
            lv.raw["Enemy"].push_back({{"Type", type}, {"X", tx * T + 8.0}, {"Y", 13.0 * T}});
        lv.raw["AbilityFlag"] = 0x1000;
    }
    refreshObjects(lv);
    level_ = std::move(lv);
    pristineTiles_.clear();
    setupLevel();
    playing_ = false;
    camX_ = prevCamX_ = 0;
    camStepX_ = 0;
    camY_ = prevCamY_ = 0;
}

std::vector<std::string> LevelViewer::previewThemes(const std::string& style) {
    // The catalog knows a style's themes: no sample stage (setupLevel loads sheets and costs tens of ms) just for a list.
    std::vector<std::string> names = catalog_.themes(style);
    if (names.empty()) names = {"Overworld", "Underground", "Castle", "Underwater"};  // as themeNames()
    return names;
}

void LevelViewer::prefetchStyle(const std::string& style, const std::string& theme) {
    const StyleCatalog::Pair real = catalog_.real(style, theme);
    const std::string base = catalog_.settings(real.style).raw().is_object()
                                 ? catalog_.settings(real.style).raw().value("BaseTheme", std::string()) : std::string();
    auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    const std::string th = lower(real.theme);
    struct Pick { uintmax_t size; std::filesystem::path path; };
    std::vector<Pick> picks;
    for (const std::string& st : {real.style, base}) {
        if (st.empty() || hdTextures_) continue;  // HD textures load through their own path (TextureCache::get never takes these)
        for (const fs::path& f : StyleCatalog::styleFolders(dataDirs_, st)) {
            const std::string dir = (f / "Sprite").string();  // spelled as setupLevel's spriteDirs_, so the keys match
            if (!vfs::exists(dir)) continue;
            for (const auto& e : vfs::list(dir)) {
                const fs::path ep = e.path();
                if (ep.extension() != ".png") continue;
                const std::string stem = lower(ep.stem().string());
                if (stem.find('@') != std::string::npos) continue;
                const bool always = stem.rfind("background", 0) == 0 || stem == "mariosmall" || stem == "mariobig";
                const bool themed = (stem.rfind("layer", 0) == 0 || stem.rfind("farbackground", 0) == 0 || stem.rfind("tile", 0) == 0) &&
                                    !th.empty() && stem.find(th) != std::string::npos;
                if (always || themed) picks.push_back({static_cast<uintmax_t>(e.file_size()), fs::path(dir) / ep.filename()});
            }
        }
    }
    std::sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.size > b.size; });  // biggest decode first
    std::vector<fs::path> files;
    uintmax_t total = 0;
    for (const Pick& p : picks) {
        if (files.size() >= 24 || total + p.size > (24u << 20)) break;
        files.push_back(p.path);
        total += p.size;
    }
    prefetch::request(files);

    // The theme's song decodes in the background too (setupLevel's own steps: the theme's BGM, else the closest track).
    ThemeSettings settings = catalog_.settings(real.style);
    if (settings.needsBaseDefinitions())
        for (const std::string& b : {base, std::string("SMB")}) {
            if (b.empty() || b == real.style) continue;
            settings.inheritDefinitions(catalog_.settings(b));
            if (!settings.needsBaseDefinitions()) break;
        }
    const std::vector<std::string> bgmDirs = SoundLibrary::styleDirs(dataDirs_, real.style, base, "BGM");
    SoundLibrary lib;
    const std::string bgm = lib.resolveBgm(settings.resolve(real.theme).bgm, bgmDirs);
    if (!bgm.empty()) Audio::get().prepareFile(Audio::get().findBgmIn(bgm, bgmDirs));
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
