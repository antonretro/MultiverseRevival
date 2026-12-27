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
    hiddenObjects_ = json::object();  // saved->level holds them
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
    hiddenObjects_ = json::object();  // the open level's: kept in preview_, not in the sample
    pristineTiles_.clear();
    setupLevel();
    playing_ = false;
    camX_ = prevCamX_ = 0;
    camStepX_ = 0;
    camY_ = prevCamY_ = 0;
}

std::vector<std::string> LevelViewer::previewThemes(const std::string& style) {
    // The catalog knows a style's themes: no sample stage (setupLevel loads sheets and costs tens of ms) just for a list.
    std::vector<std::string> names;
    try {
        names = catalog_.choices(style);
    } catch (...) {  // #107: a style whose settings file is bad lists the standard four, never crashes the picker
    }
    if (names.empty()) names = {"Overworld", "Underground", "Castle", "Underwater"};  // as themeNames()
    return names;
}

namespace {
std::string lowerName(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
// The sprite sheets of styles (the style, its BaseTheme) a switch / a sample stage of theme `th` will load.
// switchSet: the big ones a style switch waits for (layers, backgrounds, tiles, Mario). Otherwise the sample stage's set
// (b6-pickerperf): also its item, enemy and object sheets, and the Overworld sheets findThemed falls back to.
std::vector<fs::path> pickSprites(const std::vector<std::string>& dataDirs, const std::vector<std::string>& styles,
                                  const std::string& th, bool switchSet, size_t maxFiles, uintmax_t maxBytes) {
    struct Pick { uintmax_t size; fs::path path; };
    std::vector<Pick> picks;
    const std::string themeName = lowerName(th);
    auto starts = [](const std::string& s, const char* p) { return s.rfind(p, 0) == 0; };
    for (auto it = styles.begin(); it != styles.end(); ++it) {
        const auto& st = *it;
        // A style can name itself as its base. Scanning the same folder
        // twice also charges every selected sheet to the budget twice.
        if (st.empty() || std::find(styles.begin(), it, st) != it) continue;
        const auto folders = StyleCatalog::styleFolders(dataDirs, st);
        // The base style in the original data and Core lives in Resources/Sprite.
        // Without it the most common preview requests warm zero files.
        if (st == "SMB") {
            // Do not enumerate thousands of shared files on every hover. Request
            // only the sheets specific to this sample, in renderer search order.
            for (const char* prefix : {"Tile", "Layer", "FarBackground", "Enemy", "Item"}) {
                if (th.empty() || th.find_first_of("/\\:") != std::string::npos) continue;
                for (const auto& root : dataDirs) {
                    const auto path = fs::path(root) / "Resources" / "Sprite" / (prefix + th + ".png");
                    const auto size = vfs::fileSize(path);
                    if (size <= 0) continue;
                    picks.push_back({static_cast<uintmax_t>(size), path});
                    break;
                }
            }
        }
        for (const fs::path& f : folders) {
            const std::string dir = (f / "Sprite").string();  // spelled as setupLevel's spriteDirs_, so the keys match
            if (!vfs::exists(dir)) continue;
            for (const auto& e : vfs::list(dir)) {
                const fs::path ep = e.path();
                if (lowerName(ep.extension().string()) != ".png") continue;
                const std::string stem = lowerName(ep.stem().string());
                if (stem.find('@') != std::string::npos) continue;
                bool want = false;
                if (switchSet) {
                    const bool always = starts(stem, "background") || stem == "mariosmall" || stem == "mariobig";
                    const bool themed = (starts(stem, "layer") || starts(stem, "farbackground") || starts(stem, "tile")) &&
                                        !th.empty() && stem.find(themeName) != std::string::npos;
                    want = always || themed;
                } else {
                    const bool always = starts(stem, "background") || stem == "mariosmall" || stem == "mariobig" ||
                                        stem == "mapobject" || stem == "vehicle" || stem == "bullet" || stem == "helmet" ||
                                        stem == "pipe" || stem == "e_goomba";
                    const bool sheet = starts(stem, "layer") || starts(stem, "farbackground") || starts(stem, "tile") ||
                                       starts(stem, "item") || starts(stem, "enemy");
                    const bool named = (!th.empty() && stem.find(themeName) != std::string::npos) ||
                                       (!starts(stem, "layer") && !starts(stem, "farbackground") && stem.find("overworld") != std::string::npos);
                    want = always || (sheet && named);
                }
                if (want) picks.push_back({static_cast<uintmax_t>(e.file_size()), fs::path(dir) / ep.filename()});
            }
        }
    }
    std::sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.size > b.size; });  // biggest decode first
    std::vector<fs::path> files;
    uintmax_t total = 0;
    for (const Pick& p : picks) {
        if (files.size() >= maxFiles) break;
        // Largest first: a sheet that does not fit must not starve
        // smaller tiles and item sheets still waiting in the list.
        if (p.size > maxBytes - total) continue;
        files.push_back(p.path);
        total += p.size;
    }
    return files;
}
}  // namespace

std::vector<fs::path> LevelViewer::previewSpriteFiles(const std::string& style, const std::string& theme) {
    if (hdTextures_) return {};  // HD textures load through their own path (TextureCache::get never takes these)
    const StyleCatalog::Pair real = catalog_.real(style, theme);
    const nlohmann::json& raw = catalog_.settings(real.style).raw();
    const std::string base = raw.is_object() ? catalog_.settings(real.style).rawValue("BaseTheme", std::string()) : std::string();  // A-86: a non-string BaseTheme no longer throws
    return pickSprites(dataDirs_, {real.style, base}, real.theme, false, 40, 64u << 20);
}

void LevelViewer::prefetchStyle(const std::string& style, const std::string& theme) {
    const StyleCatalog::Pair real = catalog_.real(style, theme);
    const std::string base = catalog_.settings(real.style).raw().is_object()
                                 ? catalog_.settings(real.style).rawValue("BaseTheme", std::string()) : std::string();
    // (HD textures load through their own path: an empty request, which still cancels an older one's queued files)
    prefetch::request(hdTextures_ ? std::vector<fs::path>{} : pickSprites(dataDirs_, {real.style, base}, real.theme, true, 24, 24u << 20));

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
    // A scope guard puts it all back on a throw too (the theme picker catches a bad theme's throw, #107).
    struct Restore {
        SDL_Renderer* r;
        ScreenLayout& s;
        int ww, wh;
        SDL_Texture* oldTarget;
        float sx = 1, sy = 1;
        SDL_Rect vp{};
        Restore(SDL_Renderer* rr, ScreenLayout& ss)
            : r(rr), s(ss), ww(ss.worldW), wh(ss.worldH), oldTarget(SDL_GetRenderTarget(rr)) {
            SDL_RenderGetScale(r, &sx, &sy);
            SDL_RenderGetViewport(r, &vp);
        }
        ~Restore() {
            SDL_SetRenderTarget(r, oldTarget);
            SDL_RenderSetScale(r, sx, sy);
            SDL_RenderSetViewport(r, oldTarget || vp.w > 0 ? &vp : nullptr);
            s.worldW = ww;
            s.worldH = wh;
        }
        Restore(const Restore&) = delete;
        Restore& operator=(const Restore&) = delete;
    } restore(renderer_, screenLayout());
    ScreenLayout& s = screenLayout();
    s.worldW = ScreenLayout::kWorldW;
    s.worldH = ScreenLayout::kWorldH;
    if (SDL_SetRenderTarget(renderer_, target) != 0) return false;
    SDL_RenderSetScale(renderer_, 1, 1);
    SDL_RenderSetViewport(renderer_, nullptr);
    render(1.0);
    return true;
}

}  // namespace mvr
