// Layer order audit: no background drawing may cover the tiles. For every stage of every level (sub-stages too), views
// over the whole stage are drawn three ways: everything; only the tile layer (twice, on two clear colours: pixels that
// match are opaque tile pixels); everything except the background group (backdrop layers, ground decorations,
// background pixel art). On an opaque tile pixel the full frame and the frame without the background group must agree;
// a difference is a background drawn in front of the tiles (e.g. a cave picture over the ground).
// Run: build/mvr_layer_order_audit <report.md> <game data folder>... [--only <style>] [--shots <folder>]
//   Exit 1 when any level has such pixels. --shots saves the full frame of each flagged stage (original art: keep local).
//   --selftest <dir>: a made-up stage with a background picture (6040 Pixel Art, IsFront off) over the ground; prints
//   its count (must be 0) and saves <dir>/layer_selftest.png.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include "engine/assets/Codec.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;
using Layer = LevelViewer::SceneLayer;

namespace {
constexpr int W = 416, H = 240;
std::vector<uint32_t> grab(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, int clear, const std::vector<Layer>& off,
                           bool onlyTiles) {
    for (int l = 0; l < static_cast<int>(Layer::Count); ++l) {
        const Layer layer = static_cast<Layer>(l);
        const bool hidden = onlyTiles ? layer != Layer::Tiles : std::find(off.begin(), off.end(), layer) != off.end();
        v.setSceneLayerVisible(layer, !hidden);
    }
    v.setClearColorOverride(clear);
    std::vector<uint32_t> px(static_cast<size_t>(W) * H);
    SDL_SetRenderTarget(r, target);
    v.render(1.0);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), W * 4);
    SDL_SetRenderTarget(r, nullptr);
    for (int l = 0; l < static_cast<int>(Layer::Count); ++l) v.setSceneLayerVisible(static_cast<Layer>(l), true);
    v.setClearColorOverride(-1);
    return px;
}
std::string safe(std::string s) {
    for (char& c : s) if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) c = '_';
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string report, only, shots, selftest, playShots;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (a == "--shots" && i + 1 < argc) shots = argv[++i];
        else if (a == "--selftest" && i + 1 < argc) selftest = argv[++i];
        else if (a == "--play-shots" && i + 1 < argc) playShots = argv[++i];
        else if (report.empty()) report = a;
        else dirs.push_back(a);
    }
    if (report.empty() || dirs.empty()) { std::printf("usage: mvr_layer_order_audit <report.md> <data folder>... [--only <style>] [--shots <dir>]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("layer order audit", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    LevelViewer v(r, dirs);
    v.setPlaying(false);
    if (!selftest.empty()) {
        v.newLevel("Layer self-test");
        const int top = v.level().heightTiles - 3;
        std::vector<uint8_t> rgba(64 * 32 * 4);
        for (size_t k = 0; k < rgba.size(); k += 4) { rgba[k] = 90; rgba[k + 1] = 40; rgba[k + 2] = 120; rgba[k + 3] = 255; }
        v.levelData()["Texture"] = nlohmann::json::array({{{"ID", "cave"}, {"Width", 64}, {"Height", 32}, {"DataType", "ZippedBase64"},
                                                          {"Data", codec::base64Encode(codec::zlibDeflate(rgba))}}});
        v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6040}, {"X", 32}, {"Y", (top - 3) * 16}, {"PixelArtID", "cave"},
                                                             {"IsFront", false}, {"Scale", 4}}});
        v.applySettings();
        v.setCamera(0, 1e9);
        const auto t1 = grab(r, target, v, 0xFF00FF, {}, true), t2 = grab(r, target, v, 0x00FF00, {}, true);
        const auto full = grab(r, target, v, 0xFF00FF, {}, false), noBg = grab(r, target, v, 0xFF00FF, {Layer::Background, Layer::Decorations}, false);
        long n = 0;
        for (size_t k = 0; k < full.size(); ++k) if (t1[k] == t2[k] && full[k] != noBg[k]) ++n;
        auto shot = grab(r, target, v, -1, {}, false);
        SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(shot.data(), W, H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
        fs::create_directories(selftest);
        IMG_SavePNG(sf, (fs::path(selftest) / "layer_selftest.png").string().c_str());
        SDL_FreeSurface(sf);
        std::printf("self-test: %ld tile pixels covered by the background picture\n", n);
        std::fflush(stdout);
        std::_Exit(n ? 1 : 0);
    }

    if (!playShots.empty()) {  // play view of every stage (through the stage switch pipes use), for eyeballing
        fs::create_directories(playShots);
        size_t n = 0;
        for (size_t i = 0; i < v.levelCount(); ++i) {
            v.openLevel(i);
            if (!only.empty() && v.themeReport().style != only) continue;
            for (int s = 0; s < LevelViewer::kStageCount; ++s) {
                if (s > 0 && !v.stageExists(s)) continue;
                if (s > 0) v.switchStage(s);  // what a pipe to "SubN" does (goToSubStage)
                v.startPlaytest();
                for (int k = 0; k < 90; ++k) v.tick();
                const auto px = grab(r, target, v, -1, {}, false);
                SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(px.data()), W, H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
                IMG_SavePNG(sf, (fs::path(playShots) / (safe(v.levelLabel(i)) + "_" + LevelViewer::stageName(s) + ".png")).string().c_str());
                SDL_FreeSurface(sf);
                v.stopPlaytest();
                if (s > 0) v.switchStage(0);
                ++n;
            }
        }
        std::printf("%zu play shots\n", n);
        std::fflush(stdout);
        std::_Exit(0);
    }
    struct Bad { std::string level, stage, theme; long pixels; };
    std::vector<Bad> bad;
    std::map<std::string, int> perStyle;
    size_t stagesRun = 0;
    const std::vector<Layer> background = {Layer::Background, Layer::Decorations};
    for (size_t i = 0; i < v.levelCount(); ++i) {
        v.openLevel(i);
        const std::string style = v.themeReport().style;
        if (!only.empty() && style != only) continue;
        for (int s = 0; s < LevelViewer::kStageCount; ++s) {
            if (s > 0 && !v.stageExists(s)) continue;
            if (s > 0) v.switchStage(s);
            ++stagesRun;
            const int lw = v.level().widthTiles * Level::kTileSize, lh = v.level().heightTiles * Level::kTileSize;
            long pixels = 0;
            std::vector<uint32_t> worst;
            for (int y = 0; y < std::max(1, lh - H + 1); y += H)
                for (int x = 0; x < std::max(1, lw - W + 1); x += W) {
                    v.setCamera(x, y);
                    const auto t1 = grab(r, target, v, 0xFF00FF, {}, true), t2 = grab(r, target, v, 0x00FF00, {}, true);
                    const auto full = grab(r, target, v, 0xFF00FF, {}, false), noBg = grab(r, target, v, 0xFF00FF, background, false);
                    long n = 0;
                    for (size_t k = 0; k < full.size(); ++k)
                        if (t1[k] == t2[k] && full[k] != noBg[k]) ++n;
                    if (n > pixels) worst = full;
                    pixels += n;
                }
            if (pixels > 32) {
                const LevelViewer::ThemeReport rep = v.themeReport();
                bad.push_back({v.levelLabel(i), LevelViewer::stageName(s), rep.style + "/" + rep.theme, pixels});
                ++perStyle[rep.style];
                if (!shots.empty() && !worst.empty()) {
                    SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(worst.data(), W, H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
                    fs::create_directories(shots);
                    IMG_SavePNG(sf, (fs::path(shots) / (safe(v.levelLabel(i) + "_" + LevelViewer::stageName(s)) + ".png")).string().c_str());
                    SDL_FreeSurface(sf);
                }
            }
            if (s > 0) v.switchStage(0);
        }
        if (i % 50 == 0) { std::printf("%zu/%zu levels, %zu stages flagged\n", i, v.levelCount(), bad.size()); std::fflush(stdout); }
    }
    std::ofstream out(report);
    out << "# Layer order audit\n\nEvery stage of every level (sub-stages too), drawn over its whole area: on an opaque tile "
           "pixel the frame with and without the background group (backdrop layers, ground decorations, background "
           "pixel art) must be the same; a difference means a background is drawn in front of the tiles. Tool: "
           "`tests/layer_order_audit.cpp`.\n\n"
        << stagesRun << " stages; " << bad.size() << " with a background in front of the tiles.\n";
    if (!bad.empty()) {
        out << "\n| style | stages |\n|---|---|\n";
        for (const auto& [s, n] : perStyle) out << "| " << s << " | " << n << " |\n";
        out << "\n| level | stage | style / theme | pixels |\n|---|---|---|---|\n";
        for (const Bad& b : bad) out << "| " << b.level << " | " << b.stage << " | " << b.theme << " | " << b.pixels << " |\n";
    }
    std::printf("%zu stages, %zu with a background in front of the tiles\n", stagesRun, bad.size());
    std::fflush(stdout);
    std::_Exit(bad.empty() ? 0 : 1);
}
