// Platform art = palette icon (Anthony's rule, final: every platform type must look in game exactly like its icon in the
// editor palette; the icon is the correct art). For each style and each platform type of the palette's Platforms group
// (1027 Solid, 1021 Semi Solid, 1013 Island, 1019 Mushroom Island, 6003 Lift, 6010 Sky Lift, 1016 River Bridge, 6005 Boss
// Bridge) the object is placed alone in a blank stage, played for a few ticks and rendered; the pixels it adds to the
// frame are the art the game draws. They are checked against the icon the editor shows for that type (the DesignPalette
// cell; for Island / Mushroom Island the platform's own tiles, cellIcon below):
//   - colours: most of the drawn pixels have a colour the icon has, and most of the icon's pixels a colour that was drawn
//     (a wrong texture, e.g. brick for a tree top, fails this)
//   - shape: each 8x8 piece of the icon that is fully opaque is found, pixel for pixel, in the drawn art (the icons are
//     cut from the same tiles / frames), when the icon is made of game art at all
// A type the style hides (no art, Super Mario Maker rule) or whose icon cell is empty is skipped, like the palette does.
//
// Run: build/mvr_platicon_tests [game data folders...] [--styles SMB,SMB3,...|all] [--out <folder>] [--level <name part>]
//   with no folders: the play copy's (Downloads/Multiverse Revival/data_folders.txt: what Anthony plays), else
//   %USERPROFILE%/Downloads/SFMB-DEMO2.1 and recovery/data/v5.22.
//   --out writes icon_<style>_<type>.png and game_<style>_<type>.png (tools/platform_icon_sheet.py makes the contact
//   sheets); --level also shoots every Island / Lift / Sky Lift of the levels whose label contains <name part>.
// The PNGs show the original art: keep them local.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "engine/assets/Codec.h"
#include "engine/assets/GroundAutoTile.h"
#include "engine/audio/Audio.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TexturePrefetch.h"
#include "game/objects/Platforms.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

namespace {

struct Img {
    int w = 0, h = 0;
    std::vector<uint32_t> px;  // ARGB8888
    uint32_t at(int x, int y) const { return px[static_cast<size_t>(y) * w + x]; }
};
inline int A(uint32_t c) { return static_cast<int>(c >> 24); }
inline int R(uint32_t c) { return static_cast<int>((c >> 16) & 255); }
inline int G(uint32_t c) { return static_cast<int>((c >> 8) & 255); }
inline int B(uint32_t c) { return static_cast<int>(c & 255); }
inline int dist(uint32_t a, uint32_t b) { return std::abs(R(a) - R(b)) + std::abs(G(a) - G(b)) + std::abs(B(a) - B(b)); }

constexpr int kW = 416, kH = 240;

Img grab(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v) {
    SDL_SetRenderTarget(r, target);
    v.render(1.0);
    Img img;
    img.w = kW;
    img.h = kH;
    img.px.resize(static_cast<size_t>(kW) * kH);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, img.px.data(), kW * 4);
    SDL_SetRenderTarget(r, nullptr);
    return img;
}

bool savePng(const Img& img, const fs::path& p) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, img.w, img.h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return false;
    for (int y = 0; y < img.h; ++y) std::memcpy(static_cast<uint8_t*>(s->pixels) + y * s->pitch, &img.px[static_cast<size_t>(y) * img.w], static_cast<size_t>(img.w) * 4);
    const bool ok = IMG_SavePNG(s, p.string().c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}

// The editor's palette sheet (Editor::paletteSheet): DesignPalette<Theme>.png, else DesignPalette.png, from the style's
// own Sprite folders first, then the shared ones. Cells painted on an opaque square have that colour made transparent.
bool paletteIcon(LevelViewer& v, int icon, Img& out) {
    std::vector<std::string> dirs = v.styleSpriteDirs();
    for (const auto& d : v.spriteDirs())
        if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);
    for (const std::string name : {"DesignPalette" + v.themeName(), std::string("DesignPalette")}) {
        if (name == "DesignPalette" + v.themeName() && v.themeName().empty()) continue;
        for (const auto& d : dirs) {
            const fs::path p = fs::path(d) / (name + ".png");
            if (!vfs::isFile(p)) continue;
            SDL_Surface* raw = vfs::loadSurface(p);
            if (!raw) return false;
            SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
            SDL_FreeSurface(raw);
            if (!s) return false;
            const int cols = s->w / 32;
            const int cx = (icon % 16) * 32, cy = (icon / 16) * 32;
            const bool ok = cols == 16 && cy + 32 <= s->h;
            const auto* all = static_cast<uint32_t*>(s->pixels);
            const int pitch = s->pitch / 4;
            int drawn = 0, boxed = 0;  // Editor::paletteSheet: only a sheet with most icons on squares is cleaned
            for (int y0 = 0; y0 + 32 <= s->h; y0 += 32)
                for (int x0 = 0; x0 + 32 <= s->w; x0 += 32) {
                    bool any = false;
                    for (int y = y0; y < y0 + 32 && !any; y += 2)
                        for (int x = x0; x < x0 + 32 && !any; x += 2) any = A(all[y * pitch + x]) > 8;
                    const uint32_t c = all[y0 * pitch + x0];
                    drawn += any;
                    boxed += any && A(c) == 255 && all[y0 * pitch + x0 + 31] == c && all[(y0 + 31) * pitch + x0] == c && all[(y0 + 31) * pitch + x0 + 31] == c;
                }
            const bool boxedSheet = drawn > 0 && boxed * 2 >= drawn;
            if (ok) {
                out.w = out.h = 32;
                out.px.assign(32 * 32, 0);
                for (int y = 0; y < 32; ++y)
                    for (int x = 0; x < 32; ++x)
                        out.px[static_cast<size_t>(y) * 32 + x] = static_cast<uint32_t*>(s->pixels)[(cy + y) * (s->pitch / 4) + cx + x];
                const uint32_t c = out.at(0, 0);
                if (boxedSheet && A(c) == 255 && out.at(31, 0) == c && out.at(0, 31) == c && out.at(31, 31) == c)
                    for (uint32_t& p2 : out.px)
                        if (p2 == c) p2 = 0;
            }
            SDL_FreeSurface(s);
            return ok;
        }
        if (name != "DesignPalette") continue;
    }
    return false;
}

struct Kind { int type; const char* name; int icon; const char* group; };

// The palette's sprite-frame icon (Editor::drawEntryIconAt -> LevelViewer::typeIconFrame), read back at 1x.
bool frameIcon(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, int type, Img& out) {
    SDL_Texture* tex = nullptr;
    SDL_Rect src{};
    if (!v.typeIconFrame(type, tex, src) || !tex || src.w <= 0 || src.h <= 0) return false;
    SDL_SetRenderTarget(r, target);
    SDL_RenderSetViewport(r, nullptr);  // the viewer leaves its own viewport / clip / scale: the clear must cover the frame
    SDL_RenderSetClipRect(r, nullptr);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    const SDL_Rect dst{0, 0, src.w, src.h};
    SDL_RenderCopy(r, tex, &src, &dst);
    out.w = src.w;
    out.h = src.h;
    out.px.resize(static_cast<size_t>(src.w) * src.h);
    SDL_RenderReadPixels(r, &dst, SDL_PIXELFORMAT_ARGB8888, out.px.data(), src.w * 4);
    SDL_SetRenderTarget(r, nullptr);
    return true;
}
// Island 1013 / Mushroom Island 1019 (Beta 6.5 row 154): the editor's icon is the platform's own tiles from the level's
// sheet (EditorDock.cpp: LevelViewer::platformIconCells, a 3 x 2 sample on a blank grid), not the DesignPalette cell.
// Drawn here the same way at 1x and read back; false when the style gives no cells (the palette cell is the fallback).
bool cellIcon(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, int type, Img& out) {
    const std::vector<PlatformCell> cells = v.platformIconCells(type);
    if (cells.empty()) return false;
    int x0 = cells[0].tx, x1 = x0, y0 = cells[0].ty, y1 = y0;
    for (const PlatformCell& c : cells) {
        x0 = std::min(x0, c.tx); x1 = std::max(x1, c.tx);
        y0 = std::min(y0, c.ty); y1 = std::max(y1, c.ty);
    }
    const int w = (x1 - x0 + 1) * 16, h = (y1 - y0 + 1) * 16;
    if (w > kW || h > kH) return false;
    SDL_SetRenderTarget(r, target);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetClipRect(r, nullptr);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    bool any = false;
    for (const PlatformCell& c : cells)
        if (c.tile > 0) any = v.drawTile(static_cast<uint16_t>(c.tile), (c.tx - x0) * 16, (c.ty - y0) * 16) || any;
    if (any) {
        const SDL_Rect box{0, 0, w, h};
        out.w = w;
        out.h = h;
        out.px.resize(static_cast<size_t>(w) * h);
        SDL_RenderReadPixels(r, &box, SDL_PIXELFORMAT_ARGB8888, out.px.data(), w * 4);
    }
    SDL_SetRenderTarget(r, nullptr);
    return any;
}

// Row 159: Lift / Sky Lift / Boss Bridge whose palette cell shows other art than the style draws: the editor's icon is the
// MapObject frames (LevelViewer::drawPlatformArtIcon), drawn here at 1x and read back.
bool artIcon(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, int type, Img& out) {
    SDL_SetRenderTarget(r, target);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetClipRect(r, nullptr);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    const bool ok = v.drawPlatformArtIcon(type, 0, 0, 0.0f);  // at 1x from the corner: the pixels the game draws
    if (ok) {
        constexpr int BW = 256, BH = 128;  // the drawn pieces' box is read back from this corner area
        std::vector<uint32_t> all(static_cast<size_t>(BW) * BH);
        const SDL_Rect box{0, 0, BW, BH};
        SDL_RenderReadPixels(r, &box, SDL_PIXELFORMAT_ARGB8888, all.data(), BW * 4);
        int x0 = BW, y0 = BH, x1 = -1, y1 = -1;
        for (int y = 0; y < BH; ++y)
            for (int x = 0; x < BW; ++x)
                if ((all[static_cast<size_t>(y) * BW + x] >> 24) > 8) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
        if (x1 >= 0) {
            out.w = x1 - x0 + 1;
            out.h = y1 - y0 + 1;
            out.px.resize(static_cast<size_t>(out.w) * out.h);
            for (int y = 0; y < out.h; ++y)
                for (int x = 0; x < out.w; ++x) out.px[static_cast<size_t>(y) * out.w + x] = all[static_cast<size_t>(y0 + y) * BW + x0 + x];
        }
        SDL_SetRenderTarget(r, nullptr);
        return x1 >= 0;
    }
    SDL_SetRenderTarget(r, nullptr);
    return false;
}

const Kind kKinds[] = {
    {1027, "Solid", 195, "MapObject"},      {1021, "Semi Solid", 27, "MapObject"},  {1013, "Island", 19, "MapObject"},
    {1019, "Mushroom Island", 25, "MapObject"}, {6003, "Lift", 89, "EventObject"},  {6010, "Sky Lift", 90, "EventObject"},
    {1016, "River Bridge", 22, "MapObject"}, {6005, "Boss Bridge", 92, "EventObject"},
    // Gizmos with no original art: drawn as their palette icon on their own cell (Anthony's stray white squares).
    {6059, "Magnet", 194, "EventObject"},   {6061, "Music Tuner", 196, "EventObject"}, {6062, "On/Off Button", 199, "EventObject"},
    // icon -1: the palette shows the object's own sprite frame (LevelViewer::typeIconFrame), not a DesignPalette cell.
    {9500, "Pumpkin Helmet", -1, "Helmet"},
};
bool isGizmo(int type) { return type == 6059 || type == 6061 || type == 6062; }

// The stage with only this object (camera at the left: the object stands at x 160..): `edit` = the editor canvas
// (not playing), the return value = in play after 3 ticks.
constexpr double kLiftX = 10 * 16 + 24.0;  // event objects (lifts) are placed centred here, Length 3 (default)
int gEditCamX = 0, gEditCamY = 0;  // the editor camera of the last shot (world px)
// `shift` = the play camera minus the editor camera (world px), to cut the same spot from both frames.
Img shot(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& style, const std::string& theme, const Kind* k, Img* edit = nullptr,
         int* shiftX = nullptr, int* shiftY = nullptr) {
    v.newLevel("Platform icon test");
    v.levelData()["GameTheme"] = style;
    v.levelData()["Theme"] = theme;
    v.applySettings();
    if (k) {
        const int ground = v.level().heightTiles - 3;  // top ground row
        nlohmann::json o = {{"Type", k->type}};
        if (std::string(k->group) == "MapObject") {
            o["X"] = 10;
            o["Y"] = ground - 4;
            if (k->type == 1016) { o["Y"] = ground - 2; o["Width"] = 4; }
            if (k->type == 1021) o["SubType"] = v.semiSolidIconSubType();  // as the editor places it (Editor.cpp)
        } else {
            o["X"] = kLiftX;
            o["Y"] = (k->type == 9500 ? ground : ground - 3) * 16.0;  // a helmet falls when nothing is under it: on the floor
        }
        v.levelData()[k->group].push_back(o);
        v.objectsChanged();
    }
    v.setCamera(0, 1e9);
    if (edit) {  // the backdrop animates by a global tick: hidden here so the frames compare
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, false);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, false);
        *edit = grab(r, target, v);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, true);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, true);
    }
    const double ex = v.cameraX(), ey = v.cameraY();
    gEditCamX = static_cast<int>(std::lround(ex));
    gEditCamY = static_cast<int>(std::lround(ey));
    v.startPlaytest();
    for (int t = 0; t < 3; ++t) v.tick();
    Img img = grab(r, target, v);
    if (shiftX) *shiftX = static_cast<int>(std::lround(v.cameraX() - ex));
    if (shiftY) *shiftY = static_cast<int>(std::lround(v.cameraY() - ey));
    v.stopPlaytest();
    return img;
}

}  // namespace

// Two Semi Solids overlapping (Anthony's shot): a wide one placed first, low, and a narrow one placed after it, higher,
// whose stem runs down behind the wide one. Inside the wide one's body the frame must equal the wide one alone: the lower
// platform is in front. Returns failures; writes overlap_<style>.png with --out.
int overlapCheck(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& style, const std::string& theme, const std::string& outDir) {
    auto stage = [&](bool withNarrow) {
        v.newLevel("Overlap test");
        v.levelData()["GameTheme"] = style;
        v.levelData()["Theme"] = theme;
        v.applySettings();
        const int ground = v.level().heightTiles - 3;
        v.levelData()["MapObject"].push_back({{"Type", 1021}, {"X", 8}, {"Y", ground - 4}, {"Width", 8}, {"SubType", 0}});
        if (withNarrow) v.levelData()["MapObject"].push_back({{"Type", 1021}, {"X", 10}, {"Y", ground - 9}, {"Width", 4}, {"SubType", 0}});
        v.objectsChanged();
        v.setCamera(0, 1e9);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, false);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, false);
        Img img = grab(r, target, v);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, true);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, true);
        gEditCamX = static_cast<int>(std::lround(v.cameraX()));
        gEditCamY = static_cast<int>(std::lround(v.cameraY()));
        return img;
    };
    stage(false);  // warm-up
    const Img alone = stage(false);
    const Img both = stage(true);
    const int ground = v.level().heightTiles - 3;
    // the wide one's body: tiles x 8..15, rows ground-3 .. ground-1 (below its top row)
    const int x0 = 8 * 16 - gEditCamX, x1 = 16 * 16 - gEditCamX, y0 = (ground - 3) * 16 - gEditCamY, y1 = ground * 16 - gEditCamY;
    int diff = 0;
    for (int y = std::max(0, y0); y < std::min(kH, y1); ++y)
        for (int x = std::max(0, x0); x < std::min(kW, x1); ++x)
            if (dist(alone.at(x, y), both.at(x, y)) > 6) ++diff;
    if (!outDir.empty()) savePng(both, fs::path(outDir) / ("overlap_" + style + ".png"));
    std::printf("%-10s %-16s %s  %d px of the front platform's body changed by the one behind\n", style.c_str(), "Semi overlap",
                diff == 0 ? "ok  " : "FAIL", diff);
    return diff == 0 ? 0 : 1;
}

// Things that go behind the ground (Anthony): a pipe sunk 3 tiles into the ground (placed after the ground, and with the
// ground painted again after it), and an Animated Pixel Art 6044 waterfall (no IsFront) crossing the ground. Inside the
// ground rows the frame must equal the ground alone. Writes behind_<style>_<case>.png with --out. Returns failures.
int behindGroundCheck(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& style, const std::string& theme, const std::string& outDir) {
    // a 16 x 16 bright magenta picture, ZippedBase64 RGBA like the level files
    std::vector<uint8_t> rgba(16 * 16 * 4);
    for (size_t i = 0; i < rgba.size(); i += 4) { rgba[i] = 255; rgba[i + 1] = 0; rgba[i + 2] = 255; rgba[i + 3] = 255; }
    const std::string pic = mvr::codec::base64Encode(mvr::codec::zlibDeflate(rgba));
    int failed = 0;
    // 0 pipe in the ground, 2 waterfall. (1, the ground painted again after the pipe, is the same data: the tile layer and
    // the pipe objects are separate, so the drawing does not depend on the order; repainting by setTile left holes.)
    // 3: a pipe buried whole in the ground (stays in front), 4: a sunk pipe on Layer 2 "In front of the ground": both must
    // show. 5: the buried pipe on Layer 1 "Behind the ground": hidden. 6: a Semi Solid on Layer 2 over a ground column.
    for (int which : {0, 2, 3, 4, 5, 6}) {
        auto stage = [&](bool withThing) {
            v.newLevel("Behind test");
            v.levelData()["GameTheme"] = style;
            v.levelData()["Theme"] = theme;
            if (withThing && which == 2)
                v.levelData()["Texture"] = nlohmann::json::array({{{"ID", "Fall"}, {"Width", 16}, {"Height", 16}, {"DataType", "ZippedBase64"}, {"Data", pic}}});
            v.applySettings();
            const int ground = v.level().heightTiles - 3;
            if (withThing && which < 2) v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 10}, {"Y", ground - 2}, {"Length", 5}});
            if (withThing && which == 3) v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 10}, {"Y", ground}, {"Length", 2}});
            if (withThing && which == 4)
                v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 10}, {"Y", ground - 2}, {"Length", 5}, {"Layer", 2}});
            if (withThing && which == 5)
                v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 10}, {"Y", ground}, {"Length", 2}, {"Layer", 1}});
            if (withThing && which == 6)
                v.levelData()["MapObject"].push_back({{"Type", 1021}, {"X", 9}, {"Y", ground}, {"Width", 4}, {"Height", 2}, {"Layer", 2}});
            if (withThing && which == 2) {
                for (int k = 0; k < 6; ++k)
                    v.levelData()["EventObject"].push_back({{"Type", 6044}, {"X", 10 * 16}, {"Y", (ground - 3 + k) * 16}, {"PixelArtID", "Fall"}, {"Behavior", 4}, {"Scale", 1}});
            }
            v.objectsChanged();
            if (withThing && which == 1)  // the ground painted again over the pipe's cells (the editor's other order)
                for (int ty = ground; ty < v.level().heightTiles; ++ty)
                    for (int tx = 9; tx <= 12; ++tx) v.setTileForTests(tx, ty, mvr::GroundAutoTile::kGround);
            if (withThing && which == 1) v.objectsChanged();  // shapes and structures rebuilt after the paint
            v.setCamera(0, 1e9);
            v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, false);
            v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, false);
            Img edit = grab(r, target, v);
            gEditCamX = static_cast<int>(std::lround(v.cameraX()));
            gEditCamY = static_cast<int>(std::lround(v.cameraY()));
            v.startPlaytest();
            for (int t = 0; t < 3; ++t) v.tick();
            v.setCamera(0, 1e9);
            Img play = grab(r, target, v);
            v.stopPlaytest();
            v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, true);
            v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, true);
            return std::make_pair(edit, play);
        };
        stage(false);  // warm-up
        const auto alone = stage(false);
        const auto both = stage(true);
        const int ground = v.level().heightTiles - 3;
        const int x0 = 9 * 16 - gEditCamX, x1 = 13 * 16 - gEditCamX, y0 = ground * 16 - gEditCamY, y1 = (ground + 2) * 16 - gEditCamY;
        int diffEdit = 0;
        for (int y = std::max(0, y0); y < std::min(kH, y1); ++y)
            for (int x = std::max(0, x0); x < std::min(kW, x1); ++x)
                if (dist(alone.first.at(x, y), both.first.at(x, y)) > 6) ++diffEdit;
        const char* names[] = {"pipe in ground", "pipe, then ground", "waterfall", "buried pipe shows", "Layer 2 pipe shows",
                               "Layer 1 pipe hidden", "Layer 2 platform shows"};
        const bool mustShow = which == 3 || which == 4 || which == 6;
        if (!outDir.empty()) savePng(both.first, fs::path(outDir) / ("behind_" + style + "_" + std::to_string(which) + ".png"));
        const bool ok = mustShow ? diffEdit > 0 : diffEdit == 0;
        std::printf("%-10s %-18s %s  %d px of the ground covered (editor)\n", style.c_str(), names[which], ok ? "ok  " : "FAIL", diffEdit);
        failed += ok ? 0 : 1;
    }
    return failed;
}

// A pipe starting inside a platform's body, under its top row (a mushroom stem), stays in front of it (2.1: pipe 45 over
// body 14); one coming from above the top row sinks into the platform. Returns failures.
int pipeStemCheck(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& style, const std::string& theme,
                  const std::string& outDir) {
    // bricks: a brick row under the body at top + 4 .. top + 5 (columns 10-11); sideways: a pipe facing left in the air at
    // top + 4 right under the body (row 170 review: neither may count as the pipe coming out into the air).
    auto stage = [&](int pipeDy, int length = 5, bool bricks = false, bool sideways = false) {  // pipeDy -100 = no pipe
        v.newLevel("Pipe stem test");
        v.levelData()["GameTheme"] = style;
        v.levelData()["Theme"] = theme;
        v.applySettings();
        const int top = v.level().heightTiles - 9;
        v.levelData()["MapObject"].push_back({{"Type", 1021}, {"X", 9}, {"Y", top}, {"Width", 4}, {"Height", 4}});
        if (pipeDy != -100) v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 10}, {"Y", top + pipeDy}, {"Length", length}});
        if (sideways) v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 9}, {"Y", top + 4}, {"Direction", 2}, {"Length", 4}});
        v.objectsChanged();
        if (bricks) {
            for (int ty = top + 4; ty <= top + 5; ++ty)
                for (int tx = 10; tx <= 11; ++tx) v.setTileForTests(tx, ty, 1);
            v.objectsChanged();
        }
        v.setCamera(0, 1e9);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, false);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, false);
        Img img = grab(r, target, v);
        gEditCamX = static_cast<int>(std::lround(v.cameraX()));
        gEditCamY = static_cast<int>(std::lround(v.cameraY()));
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, true);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, true);
        return img;
    };
    stage(-100);  // warm-up
    // through (row 170): from above the cap down past the body's bottom into open air: in front, like 2.1 (pipe 45 over 14 / 15)
    const Img alone = stage(-100), hang = stage(1), sunk = stage(-2), through = stage(-2, 8);
    const Img brickBase = stage(-100, 5, true), intoBricks = stage(-2, 8, true);
    const Img sideBase = stage(-100, 5, false, true), overSideways = stage(-2, 6, false, true);
    const int top = v.level().heightTiles - 9;
    auto changed = [&](const Img& img) {  // the pipe columns, platform rows below the top one
        int n = 0;
        for (int y = std::max(0, (top + 1) * 16 - gEditCamY); y < std::min(kH, (top + 4) * 16 - gEditCamY); ++y)
            for (int x = std::max(0, 10 * 16 - gEditCamX); x < std::min(kW, 12 * 16 - gEditCamX); ++x)
                if (dist(alone.at(x, y), img.at(x, y)) > 6) ++n;
        return n;
    };
    const int shown = changed(hang), covered = changed(sunk), crossing = changed(through);
    const bool ok = shown > 400 && covered < shown / 2;
    // the body rows only (top + 1 .. top + 3), each against its own baseline
    auto bodyChanged = [&](const Img& base, const Img& img) {
        int n = 0;
        for (int y = std::max(0, (top + 1) * 16 - gEditCamY); y < std::min(kH, (top + 4) * 16 - gEditCamY); ++y)
            for (int x = std::max(0, 10 * 16 - gEditCamX); x < std::min(kW, 12 * 16 - gEditCamX); ++x)
                if (dist(base.at(x, y), img.at(x, y)) > 6) ++n;
        return n;
    };
    const int inBricks = bodyChanged(brickBase, intoBricks), overSide = bodyChanged(sideBase, overSideways);
    const bool throughOk = crossing > 400 && inBricks < shown / 2 && overSide < shown / 2;
    std::printf("%-10s %-18s %s  %d px shown of a pipe planted through the cap into bricks, %d px of one over a sideways pipe\n",
                style.c_str(), "pipe planted", inBricks < shown / 2 && overSide < shown / 2 ? "ok  " : "FAIL", inBricks, overSide);
    if (!outDir.empty()) {
        savePng(hang, fs::path(outDir) / ("stem_" + style + ".png"));
        savePng(through, fs::path(outDir) / ("through_" + style + ".png"));
    }
    std::printf("%-10s %-18s %s  %d px of the hanging pipe shown, %d px of the sunk one\n", style.c_str(), "pipe under cap",
                ok ? "ok  " : "FAIL", shown, covered);
    std::printf("%-10s %-18s %s  %d px of a pipe passing through the platform shown (row 170)\n", style.c_str(), "pipe through",
                throughOk ? "ok  " : "FAIL", crossing);
    return (ok ? 0 : 1) + (throughOk ? 0 : 1);
}

// A sideways pipe in front of the ground on a wall's edge column (Anthony, NSMBWii 1-1 Goomba Plains): the wall column
// right of the pipe must get an edge piece, not the interior it gets when the hidden column still counts as ground.
// Saves pipewall_<style>.png with --out. Returns failures.
int pipeWallEdgeCheck(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& style, const std::string& theme,
                      const std::string& outDir) {
    auto stage = [&](bool withPipe) {
        v.newLevel("Pipe wall test");
        v.levelData()["GameTheme"] = style;
        v.levelData()["Theme"] = theme;
        v.applySettings();
        const int ground = v.level().heightTiles - 3;
        for (int ty = ground - 4; ty < ground; ++ty)  // a wall 6 tiles wide on the ground, its left edge at column 12
            for (int tx = 12; tx <= 17; ++tx) v.setTileForTests(tx, ty, mvr::GroundAutoTile::kGround);
        if (withPipe)  // mouth facing left on the wall's edge column, in front of the ground
            v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 12}, {"Y", ground - 3}, {"Direction", 2}, {"Length", 1}, {"Layer", 2}});
        v.objectsChanged();
        return ground;
    };
    const int ground = stage(false);
    const uint16_t interior = v.displayTileForTests(13, ground - 2);
    stage(true);
    const uint16_t next = v.displayTileForTests(13, ground - 2);
    const bool ok = next != interior;
    if (!outDir.empty()) {
        v.setCamera(0, 1e9);
        savePng(grab(r, target, v), fs::path(outDir) / ("pipewall_" + style + ".png"));
    }
    std::printf("%-10s %-18s %s  wall column next to the pipe: piece %d (interior %d)\n", style.c_str(), "pipe meets wall",
                ok ? "ok  " : "FAIL", next, interior);
    return ok ? 0 : 1;
}

// Layer order (Anthony: "the layers are probably one of the bigger issues"). 1) render()'s pass list never goes down in
// Demo 2.1 priority. 2) A decoration tile (0x20) in the main layer is behind a Semi Solid body (22 < 32): inside the body
// the frame equals the Semi Solid alone. Returns failures.
int layerOrderCheck(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& style, const std::string& theme, bool listToo) {
    int failed = 0;
    if (listToo) {
        int last = -1;
        for (const auto& p : LevelViewer::layerPasses()) {
            if (p.priority < last) { std::printf("layer list FAIL  %s (%d) is drawn after priority %d\n", p.name, p.priority, last); ++failed; }
            last = std::max(last, p.priority);
        }
        std::printf("layer list       %s  %zu passes in Demo 2.1 order\n", failed ? "FAIL" : "ok  ", LevelViewer::layerPasses().size());
    }
    auto stage = [&](bool withDecoration) {
        v.newLevel("Layer test");
        v.levelData()["GameTheme"] = style;
        v.levelData()["Theme"] = theme;
        v.applySettings();
        const int ground = v.level().heightTiles - 3;
        if (withDecoration)
            for (int ty = ground - 3; ty < ground; ++ty)
                for (int tx = 9; tx <= 11; ++tx) v.setTileForTests(tx, ty, 0x20);
        v.levelData()["MapObject"].push_back({{"Type", 1021}, {"X", 8}, {"Y", ground - 4}, {"Width", 6}, {"SubType", 0}});
        v.objectsChanged();
        v.setCamera(0, 1e9);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, false);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, false);
        Img img = grab(r, target, v);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Background, true);
        v.setSceneLayerVisible(LevelViewer::SceneLayer::Decorations, true);
        gEditCamX = static_cast<int>(std::lround(v.cameraX()));
        gEditCamY = static_cast<int>(std::lround(v.cameraY()));
        return img;
    };
    stage(false);
    const Img alone = stage(false);
    const Img both = stage(true);
    const int ground = v.level().heightTiles - 3;
    const int x0 = 9 * 16 - gEditCamX, x1 = 12 * 16 - gEditCamX, y0 = (ground - 3) * 16 - gEditCamY, y1 = ground * 16 - gEditCamY;
    int diff = 0, opaque = 0;
    for (int y = std::max(0, y0); y < std::min(kH, y1); ++y)
        for (int x = std::max(0, x0); x < std::min(kW, x1); ++x) {
            if (dist(alone.at(x, y), both.at(x, y)) > 6) ++diff;
            ++opaque;
        }
    // Only where the body is drawn at all: a style whose Semi Solid body is see-through shows the decoration through it.
    std::printf("%-10s %-18s %s  %d of %d px of the Semi Solid body changed by a decoration tile behind it\n", style.c_str(), "decoration tile",
                diff == 0 ? "ok  " : "FAIL", diff, opaque);
    return failed + (diff == 0 ? 0 : 1);
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string outDir, stylesArg = "SMB,SMB3,SMW,NSMB", levelPart;
    std::vector<std::string> files;  // --file: level files shot like --level (Anthony's challenge level)
    bool wornShots = false;
    bool hudOutlines = false;  // --hud-outlines: print every style's HUD word outline colour (row 160 proof) and stop
    std::set<int> shotTypes;  // --worn: the Pumpkin / Buzzy / Spiny helmet worn by small and big Mario (with --out)
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--styles" && i + 1 < argc) stylesArg = argv[++i];
        else if (a == "--level" && i + 1 < argc) levelPart = argv[++i];
        else if (a == "--file" && i + 1 < argc) files.push_back(argv[++i]);
        else if (a == "--types" && i + 1 < argc) {  // --level / --file: which object types to shoot (default: the platforms)
            std::stringstream ss(argv[++i]);
            for (std::string t; std::getline(ss, t, ',');) shotTypes.insert(std::atoi(t.c_str()));
        }
        else if (a == "--worn") wornShots = true;
        else if (a == "--hud-outlines") hudOutlines = true;
        else dirs.push_back(a);
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (dirs.empty()) {  // the data the play copy uses (its data_folders.txt), else the test data of the other tests
        const char* home = std::getenv("USERPROFILE");
        const fs::path play = home ? fs::path(home) / "Downloads" / "Multiverse Revival" : fs::path();
        if (FILE* f = home ? std::fopen((play / "data_folders.txt").string().c_str(), "r") : nullptr) {
            char line[1024];
            while (std::fgets(line, sizeof line, f)) {
                std::string l = line;
                while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
                if (l.empty() || l[0] == '#') continue;
                if (fs::is_directory(play / l)) dirs.push_back((play / l).string());
            }
            std::fclose(f);
        }
        if (dirs.empty()) {
            if (home) dirs.push_back((fs::path(home) / "Downloads" / "SFMB-DEMO2.1").string());
            dirs.push_back("recovery/data/v5.22");
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("platform icon test", 0, 0, kW, kH, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, kW, kH);
    if (!outDir.empty()) fs::create_directories(outDir);

    int exitCode = 0;
    {  // the viewer (and its textures) goes before the renderer: destroying them after SDL_Quit crashed on exit
    LevelViewer v(r, dirs);
    v.setHideNoArt(false);
    if (wornShots) {  // a helmet placed on Mario's start spot is worn at once; 48 x 56 crop around him, small then big
        for (const int type : {9500, 9001, 9002})
            for (const bool big : {false, true}) {
                v.newLevel("Helmet test");
                v.levelData()["GameTheme"] = "SMB";
                v.levelData()["Theme"] = "Overworld";
                v.applySettings();
                v.startPlaytest();
                const double px = v.playerForTests().x(), py = v.playerForTests().y();
                v.stopPlaytest();
                v.levelData()["Helmet"].push_back({{"Type", type}, {"X", px}, {"Y", py}});
                v.objectsChanged();
                v.startPlaytest();
                v.playerForTests().setBig(big);
                for (int t = 0; t < 4; ++t) v.tick();
                const Img img = grab(r, target, v);
                const int x0 = static_cast<int>(std::lround(v.playerForTests().x() - v.cameraX())) - 24;
                const int y0 = static_cast<int>(std::lround(v.playerForTests().y() - v.cameraY())) - 52;
                Img crop;
                crop.w = 48;
                crop.h = 56;
                crop.px.assign(static_cast<size_t>(crop.w) * crop.h, 0xff000000u);
                for (int y = 0; y < crop.h; ++y)
                    for (int x = 0; x < crop.w; ++x)
                        if (x0 + x >= 0 && x0 + x < kW && y0 + y >= 0 && y0 + y < kH) crop.px[static_cast<size_t>(y) * crop.w + x] = img.at(x0 + x, y0 + y);
                const double h = v.playerForTests().height();
                v.stopPlaytest();
                const std::string name = "worn_" + std::to_string(type) + (big ? "_big.png" : "_small.png");
                if (!outDir.empty()) savePng(crop, fs::path(outDir) / name);
                std::printf("worn %d %s: player h %.0f\n", type, big ? "big" : "small", h);
            }
    }
    std::vector<std::string> styles;
    if (stylesArg == "all" || hudOutlines) styles = v.catalog().styles();
    else {
        std::stringstream ss(stylesArg);
        for (std::string s; std::getline(ss, s, ',');) styles.push_back(s);
    }
    if (hudOutlines) {  // row 160: only a style whose baked HUD digits have a coloured edge changes from black
        int coloured = 0;
        for (const std::string& style : styles) {
            v.newLevel("HUD outline");
            v.levelData()["GameTheme"] = style;
            v.applySettings();
            const unsigned o = v.hudLetterOutlineForTests();
            const bool black = (o & 0xFFFFFFu) == 0;
            coloured += !black;
            std::printf("%-24s outline %08X%s\n", style.c_str(), o, black ? "" : "  <- coloured");
        }
        std::printf("\n%zu styles, %d with a coloured word outline\n", styles.size(), coloured);
        styles.clear();
    }
    int checked = 0, failed = 0, skipped = 0;
    for (const std::string& style : styles) {
        const std::vector<std::string> themes = v.catalog().themes(style);
        if (themes.empty()) { std::printf("%-10s (not in this data)\n", style.c_str()); continue; }
        const std::string theme = std::find(themes.begin(), themes.end(), "Overworld") != themes.end() ? "Overworld" : themes.front();
        shot(r, target, v, style, theme, nullptr);  // warm-up: the first frames after a style switch are not settled
        failed += overlapCheck(r, target, v, style, theme, outDir);
        ++checked;
        failed += layerOrderCheck(r, target, v, style, theme, style == styles.front());
        checked += style == styles.front() ? 2 : 1;
        failed += pipeWallEdgeCheck(r, target, v, style, theme, outDir);
        ++checked;
        failed += behindGroundCheck(r, target, v, style, theme, outDir);
        failed += pipeStemCheck(r, target, v, style, theme, outDir);
        checked += 7;  // was 6; +1 for pipeStemCheck's row 170 pipe-through case
        const std::set<int> hidden = v.noArtTypes();
        for (const Kind& k : kKinds) {
            Img icon;
            const bool tileIcon = (k.type == 1013 || k.type == 1019) && cellIcon(r, target, v, k.type, icon);  // as the editor
            bool haveIcon = (tileIcon || (k.icon < 0 ? frameIcon(r, target, v, k.type, icon) : paletteIcon(v, k.icon, icon))) &&
                            std::any_of(icon.px.begin(), icon.px.end(), [](uint32_t c) { return A(c) > 8; });
            // Row 159: a Lift / Sky Lift / Boss Bridge / River Bridge cell showing other art: the editor shows the drawn art.
            if (haveIcon && !tileIcon && (k.type == 6003 || k.type == 6010 || k.type == 6005 || k.type == 1016) &&
                icon.w == 32 && icon.h == 32 && v.platformIconFromArt(k.type, icon.px)) {
                Img drawn;
                if (k.type == 1016 ? cellIcon(r, target, v, k.type, drawn) : artIcon(r, target, v, k.type, drawn)) {
                    std::printf("%-10s %-16s palette cell shows other art: icon from the drawn art (row 159)\n", style.c_str(), k.name);
                    icon = drawn;
                }
            }
            if (hidden.count(k.type)) { std::printf("%-10s %-16s hidden in this style (no art)\n", style.c_str(), k.name); ++skipped; continue; }
            // A gizmo with a blank palette cell in this style is hidden from the palette (Mario Maker rule) and draws nothing.
            if (isGizmo(k.type) && !haveIcon) { std::printf("%-10s %-16s no palette icon in this style (hidden)\n", style.c_str(), k.name); ++skipped; continue; }
            // A fresh empty stage right before each object: the frames to compare are made the same way, back to back.
            Img baseEdit;
            shot(r, target, v, style, theme, nullptr, &baseEdit);
            Img imgEdit;
            int sx = 0, sy = 0;
            const Img img = shot(r, target, v, style, theme, &k, &imgEdit, &sx, &sy);
            // Above the ground only: the ground row's auto-shaping differs between two blank stages.
            const int groundY = (v.level().heightTiles - 3) * 16 - gEditCamY;
            // The pixels the object adds on the editor canvas (backdrop hidden; the canvas and play use the same drawing).
            int x0 = kW, y0 = kH, x1 = -1, y1 = -1;
            for (int y = 0; y < std::min(kH, groundY); ++y)
                for (int x = 120; x < kW; ++x)
                    if (dist(imgEdit.at(x, y), baseEdit.at(x, y)) > 6) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
            if (x1 < 0) {
                std::printf("%-10s %-16s FAIL: draws nothing\n", style.c_str(), k.name);
                ++failed;
                ++checked;
                continue;
            }
            Img game, play;  // game: the object's own pixels (masked); play: the same box cut from the in-play frame
            game.w = play.w = x1 - x0 + 1;
            game.h = play.h = y1 - y0 + 1;
            game.px.resize(static_cast<size_t>(game.w) * game.h);
            play.px.resize(game.px.size());
            for (int y = 0; y < game.h; ++y)
                for (int x = 0; x < game.w; ++x) {
                    const uint32_t c = imgEdit.at(x0 + x, y0 + y);
                    game.px[static_cast<size_t>(y) * game.w + x] = dist(c, baseEdit.at(x0 + x, y0 + y)) > 6 ? c : 0;
                    const int px2 = x0 + x - sx, py2 = y0 + y - sy;
                    play.px[static_cast<size_t>(y) * game.w + x] = px2 >= 0 && py2 >= 0 && px2 < kW && py2 < kH ? img.at(px2, py2) : 0;
                }
            // The art sits on the object's own rect (Anthony: "why offset"): a Lift / Sky Lift's pixels span exactly its box
            // (centred on X, Length 3 x 16 px), the deck top at Y - height + 1 (within a pixel: some decks' frames hang below).
            if (k.type == 6003 || k.type == 6010) {
                const int ground = v.level().heightTiles - 3;
                const int left = static_cast<int>(kLiftX) - 24 - gEditCamX, right = left + 47;
                const int top = (ground - 3) * 16 - (k.type == 6010 ? 7 : 8) - gEditCamY;
                const bool rectOk = x0 == left && x1 == right && std::abs(y0 - top) <= 1;
                std::printf("%-10s %-16s %s  art x %d..%d y %d, object x %d..%d top %d\n", style.c_str(), k.name, rectOk ? "rect ok " : "RECT FAIL",
                            x0, x1, y0, left, right, top);
                if (!rectOk) ++failed;
            }
            // A gizmo's art is exactly its cell: X - 8 .. X + 7, Y - 16 .. Y - 1 (the editor's selection box).
            if (isGizmo(k.type)) {
                const int ground = v.level().heightTiles - 3;
                const int left = static_cast<int>(kLiftX) - 8 - gEditCamX, top = (ground - 3) * 16 - 16 - gEditCamY;
                const bool rectOk = x0 == left && x1 == left + 15 && y0 == top && y1 == top + 15;
                std::printf("%-10s %-16s %s  art x %d..%d y %d..%d, cell x %d..%d y %d..%d\n", style.c_str(), k.name, rectOk ? "cell ok " : "CELL FAIL",
                            x0, x1, y0, y1, left, left + 15, top, top + 15);
                if (!rectOk) ++failed;
            }
            // In play the same pixels as on the editor canvas (one drawing for both), for everything that stands still.
            // The Music Block Tuner and the Magnet are editor-only markers (invisible in play; the Magnet: Demo 2.1 FUN_00591a00
            // removes every Magnet at stage start).
            if (k.type != 6010 && k.type != 6061 && k.type != 6059) {
                int same = 0, all = 0;
                for (int y = 0; y < game.h; ++y)
                    for (int x = 0; x < game.w; ++x) {
                        const uint32_t c = game.px[static_cast<size_t>(y) * game.w + x];
                        if (A(c) == 0) continue;
                        ++all;
                        same += dist(c, play.px[static_cast<size_t>(y) * game.w + x]) <= 6;
                    }
                const bool playOk = all > 0 && same * 100 >= all * 95;
                if (!playOk) {
                    std::printf("%-10s %-16s PLAY FAIL: only %d of %d pixels as in the editor\n", style.c_str(), k.name, same, all);
                    ++failed;
                }
            }
            // Solid's palette cell is blank in most styles: the editor then shows the tile the game draws (EditorDock.cpp).
            if (k.type == 1027 && !haveIcon) {
                bool darker = false;
                const int art = v.solidArtTile(242, true, darker), body = v.solidArtTile(246, false, darker);
                SDL_Surface* raw = art >= 0 ? vfs::loadSurface(v.textures()->pathOf(v.tileImageName())) : nullptr;
                if (SDL_Surface* t = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0) : nullptr) {
                    icon.w = icon.h = 32;  // a 2x2 block: the top-row tile over the body tile, as the Solid draws them
                    icon.px.assign(32 * 32, 0);
                    for (int y = 0; y < 32; ++y)
                        for (int x = 0; x < 32; ++x) {
                            const int id = y < 16 || body < 0 ? art : body;
                            icon.px[static_cast<size_t>(y) * 32 + x] = static_cast<uint32_t*>(t->pixels)[((id / 16) * 16 + y % 16) * (t->pitch / 4) + (id % 16) * 16 + x % 16];
                        }
                    SDL_FreeSurface(t);
                    haveIcon = std::any_of(icon.px.begin(), icon.px.end(), [](uint32_t c) { return A(c) > 8; });
                }
                if (raw) SDL_FreeSurface(raw);
            }
            if (!outDir.empty()) {
                Img ed = play;
                for (int y = 0; y < ed.h; ++y)
                    for (int x = 0; x < ed.w; ++x) ed.px[static_cast<size_t>(y) * ed.w + x] = imgEdit.at(x0 + x, y0 + y);
                savePng(ed, fs::path(outDir) / ("edit_" + style + "_" + std::to_string(k.type) + ".png"));
                if (haveIcon) savePng(icon, fs::path(outDir) / ("icon_" + style + "_" + std::to_string(k.type) + ".png"));
                savePng(play, fs::path(outDir) / ("game_" + style + "_" + std::to_string(k.type) + ".png"));
            }
            if (!haveIcon) { std::printf("%-10s %-16s icon cell empty: palette hides it\n", style.c_str(), k.name); ++skipped; continue; }
            ++checked;
            // Colours both ways (within a small distance: HD / filtered copies differ by a few levels).
            std::vector<uint32_t> ic, gc;
            for (uint32_t c : icon.px) if (A(c) > 200) ic.push_back(c);
            for (uint32_t c : game.px) if (A(c) > 0) gc.push_back(c);
            std::sort(ic.begin(), ic.end()); ic.erase(std::unique(ic.begin(), ic.end()), ic.end());
            std::vector<uint32_t> gu = gc;
            std::sort(gu.begin(), gu.end()); gu.erase(std::unique(gu.begin(), gu.end()), gu.end());
            auto near = [](const std::vector<uint32_t>& set, uint32_t c) {
                for (uint32_t s : set) if (dist(s, c) <= 24) return true;
                return false;
            };
            int gIn = 0, iIn = 0, iAll = 0;
            for (uint32_t c : gc) gIn += near(ic, c);
            for (uint32_t c : icon.px) if (A(c) > 200) { ++iAll; iIn += near(gu, c); }
            const double gFrac = gc.empty() ? 0 : static_cast<double>(gIn) / gc.size();
            const double iFrac = iAll ? static_cast<double>(iIn) / iAll : 0;
            // Shape: opaque blocks of the icon found pixel for pixel in the drawn art; the icons are the game art at 1x
            // (8x8 blocks) or drawn at 2x (every 2nd pixel, 4x4 blocks).
            int blocks = 0, found = 0;
            for (int scale = 1; scale <= 2; ++scale) {
                const int n = 8 / scale, sizeX = icon.w / scale, sizeY = icon.h / scale;  // 32 x 32 cells; tile icons any size
                int bl = 0, fo = 0;
                for (int by = 0; by + n <= sizeY; by += 2)
                    for (int bx = 0; bx + n <= sizeX; bx += 2) {
                        bool opaque = true;
                        for (int y = 0; y < n && opaque; ++y)
                            for (int x = 0; x < n && opaque; ++x) opaque = A(icon.at((bx + x) * scale, (by + y) * scale)) == 255;
                        if (!opaque) continue;
                        ++bl;
                        bool hit = false;
                        for (int gy = 0; gy + n <= game.h && !hit; ++gy)
                            for (int gx = 0; gx + n <= game.w && !hit; ++gx) {
                                bool same = true;
                                for (int y = 0; y < n && same; ++y)
                                    for (int x = 0; x < n && same; ++x)
                                        same = A(game.at(gx + x, gy + y)) > 0 && dist(icon.at((bx + x) * scale, (by + y) * scale), game.at(gx + x, gy + y)) <= 24;
                                hit = same;
                            }
                        fo += hit;
                    }
                if (bl && (blocks == 0 || static_cast<double>(fo) / bl > static_cast<double>(found) / blocks)) { blocks = bl; found = fo; }
            }
            const double sFrac = blocks ? static_cast<double>(found) / blocks : 1.0;
            // A sprite-frame icon (icon -1) is the very frame the game draws: the colour checks prove it; the piece count
            // read the sky around the masked crop and flickered between runs.
            const bool ok = gFrac >= 0.85 && iFrac >= 0.85 && (k.icon < 0 || sFrac >= 0.5);
            std::printf("%-10s %-16s %s  colours game->icon %3.0f%%  icon->game %3.0f%%  icon pieces found %d/%d\n", style.c_str(), k.name,
                        ok ? "ok  " : "FAIL", gFrac * 100, iFrac * 100, found, blocks);
            failed += !ok;
        }
    }

    // Real levels (SMB 1-3, Anthony's report): every Island / Lift / Sky Lift seen with Mario next to it.
    std::set<size_t> fileLevels;
    for (const std::string& f : files) fileLevels.insert(v.addLevelFile(f));
    if ((!levelPart.empty() || !fileLevels.empty()) && !outDir.empty()) {
        for (size_t i = 0; i < v.levelCount(); ++i) {
            const std::string label = v.levelLabel(i);
            if (!fileLevels.count(i) && (levelPart.empty() || label.find(levelPart) == std::string::npos)) continue;
            v.openLevel(i);
            int n = 0;
            for (const char* g : {"MapObject", "EventObject"}) {
                auto it = v.level().raw.find(g);
                if (it == v.level().raw.end() || !it->is_array()) continue;
                std::vector<nlohmann::json> list(it->begin(), it->end());
                for (const auto& o : list) {
                    const int t = o.value("Type", 0);
                    if (shotTypes.empty() ? (t != 1013 && t != 6003 && t != 6010 && t != 1021 && t != 1019) : !shotTypes.count(t)) continue;
                    double x = o.value("X", 0.0), y = o.value("Y", 0.0);
                    if (std::string(g) == "MapObject") { x = x * 16 + 8; y = y * 16; }
                    v.startPlaytest(static_cast<float>(x - 40), static_cast<float>(y - 1));
                    for (int k = 0; k < 20; ++k) v.tick();
                    std::string name = label;
                    for (char& c : name) if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-') c = '_';
                    v.stopPlaytest();
                    v.setCamera(x - 200, y - 120);  // the editor canvas at the same spot
                    savePng(grab(r, target, v), fs::path(outDir) / ("leveledit_" + name + "_" + std::to_string(n) + "_" + std::to_string(t) + ".png"));
                    v.startPlaytest(static_cast<float>(x - 40), static_cast<float>(y - 1));
                    for (int k = 0; k < 20; ++k) v.tick();
                    savePng(grab(r, target, v), fs::path(outDir) / ("level_" + name + "_" + std::to_string(n++) + "_" + std::to_string(t) + ".png"));
                    v.stopPlaytest();
                    if (n >= 12) break;
                }
            }
            std::printf("%s: %d shots\n", label.c_str(), n);
        }
    }

    std::printf("\n%d checked, %d failed, %d skipped\n", checked, failed, skipped);
    exitCode = failed ? 1 : 0;
    }
    // The playtests start music (a MIDI render thread) and sound decodes (worker threads) in the Audio singleton; left to
    // static destruction they were torn down after SDL_Quit while still running: the flaky access violation (exit
    // -1073741819) in ship 65. Stopped here, before SDL goes, like app/main.cpp and theme_apply_perf_test.
    Audio::get().shutdown();
    prefetch::shutdown();
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return exitCode;
}
