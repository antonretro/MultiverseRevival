// Community level check, part 1: load + census + a short auto-play + snapshots for ONE level file. tools/check_levels.ps1 runs this
// once per file (so a crash or hang only costs that level), then the bot for clearability, then writes the report.
//   mvr_level_check <result.json> <shots dir> <data folder>... --file <level file> [--ticks N]
// Reads the level file only. Writes <result.json> and PNGs into <shots dir>:
//   start.png (editor view, camera at the start), pan1..pan3.png (a third, two thirds and the end of the main stage),
//   play.png (a frame after the auto-play).
// JSON: file, title, creator, version, style, theme, size, stages, loadOk, error, objects {type: count}, unknown {type: count}
// (not in the editor palette: nothing in the game knows them), unbuilt {type: count} (in the palette, behaviour not built),
// partial {type: count}, missingArt [what], fallbacks [{kind, what}], logs [error lines], shots [names], ticks, deaths.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <sstream>
#include "engine/audio/Audio.h"
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;
using json = nlohmann::json;

namespace {
std::vector<std::string> gLogs;
void sdlLog(void*, int, SDL_LogPriority, const char* m) { gLogs.emplace_back(m ? m : ""); }

// Integer literals that appear in game/ and engine/ sources under `srcRoot`: an object type that is not in the editor palette and
// whose number appears nowhere in the code is certainly not handled (same idea as tests/release_check.cpp).
const std::set<int>& codeNumbers(const std::string& srcRoot) {
    static std::set<int> nums;
    static bool loaded = false;
    if (loaded) return nums;
    loaded = true;
    for (const char* dir : {"game", "engine"}) {
        std::error_code ec;
        const fs::path d = fs::path(srcRoot) / dir;
        if (!fs::is_directory(d, ec)) continue;
        for (const auto& e : fs::recursive_directory_iterator(d, ec)) {
            const std::string ext = e.path().extension().string();
            if (ext != ".cpp" && ext != ".h") continue;
            std::ifstream in(e.path(), std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            const std::string s = ss.str();
            for (size_t i = 0; i < s.size();) {
                if (std::isdigit(static_cast<unsigned char>(s[i])) && (i == 0 || !std::isalnum(static_cast<unsigned char>(s[i - 1])))) {
                    size_t j = i;
                    int v = 0;
                    while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j])) && j - i < 6) v = v * 10 + (s[j++] - '0');
                    nums.insert(v);
                    i = j;
                } else ++i;
            }
        }
    }
    return nums;
}

// Quoted strings in game/ and engine/ sources: a level key (top level or on an object) that is in none of them is read by nothing.
const std::set<std::string>& codeStrings(const std::string& srcRoot) {
    static std::set<std::string> strs;
    static bool loaded = false;
    if (loaded) return strs;
    loaded = true;
    for (const char* dir : {"game", "engine"}) {
        std::error_code ec;
        const fs::path d = fs::path(srcRoot) / dir;
        if (!fs::is_directory(d, ec)) continue;
        for (const auto& e : fs::recursive_directory_iterator(d, ec)) {
            const std::string ext = e.path().extension().string();
            if (ext != ".cpp" && ext != ".h") continue;
            std::ifstream in(e.path(), std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            const std::string s = ss.str();
            for (size_t i = 0; i < s.size(); ++i) {
                if (s[i] != '"') continue;
                size_t j = i + 1;
                while (j < s.size() && s[j] != '"' && s[j] != '\n') j += s[j] == '\\' ? 2 : 1;
                if (j < s.size() && s[j] == '"' && j - i - 1 < 48) strs.insert(s.substr(i + 1, j - i - 1));
                i = j;
            }
        }
    }
    return strs;
}

constexpr int W = 416, H = 240;
bool gNoShots = false;
SDL_Renderer* gR = nullptr;
SDL_Texture* gTarget = nullptr;

void shot(LevelViewer& v, const fs::path& file) {
    if (gNoShots) return;
    std::vector<uint32_t> px(static_cast<size_t>(W) * H);
    SDL_SetRenderTarget(gR, gTarget);
    v.render(1.0);
    SDL_RenderReadPixels(gR, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), W * 4);
    SDL_SetRenderTarget(gR, nullptr);
    SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), W, H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
    IMG_SavePNG(sf, file.string().c_str());
    SDL_FreeSurface(sf);
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> pos, dirs;
    std::string file, srcRoot, panorama;
    int ticks = 900;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--file" && i + 1 < argc) file = argv[++i];
        else if (a == "--ticks" && i + 1 < argc) ticks = std::atoi(argv[++i]);
        else if (a == "--noshots") gNoShots = true;
        else if (a == "--panorama" && i + 1 < argc) panorama = argv[++i];  // the whole main stage in one PNG (tools/archive_compare.py)
        else if (a == "--src" && i + 1 < argc) srcRoot = argv[++i];  // the repo root: object numbers the code knows
        else pos.push_back(a);
    }
    if (pos.size() < 3 || file.empty()) { std::printf("usage: mvr_level_check <result.json> <shots dir> <data folder>... --file <level> [--ticks N]\n"); return 2; }
    const fs::path outJson = pos[0], shots = pos[1];
    dirs.assign(pos.begin() + 2, pos.end());
    fs::create_directories(shots);
    SDL_LogSetOutputFunction(sdlLog, nullptr);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("level check", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    gR = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    gTarget = SDL_CreateTexture(gR, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);

    json res = {{"file", fs::path(file).filename().string()}, {"loadOk", false}, {"error", ""}, {"objects", json::object()}, {"unknown", json::object()},
                {"unbuilt", json::object()}, {"partial", json::object()}, {"notInPalette", json::object()}, {"missingArt", json::array()}, {"fallbacks", json::array()},
                {"logs", json::array()}, {"unreadKeys", json::object()}, {"tilesNoArt", json::object()}, {"shots", json::array()}, {"ticks", 0}, {"deaths", 0}, {"stages", 1}};
    auto save = [&] {
        std::ofstream o(outJson);
        o << res.dump(2);
    };
    save();  // a crash later still leaves the file with what we knew
    try {
        LevelViewer v(gR, dirs);
        const size_t idx = v.addLevelFile(file);
        v.setPlaying(false);
        v.openLevel(idx);
        const std::string st = v.status();
        if (const size_t p = st.find("ERROR: "); p != std::string::npos) { res["error"] = st.substr(p + 7); save(); return 0; }
        res["loadOk"] = true;
        const Level& lv = v.level();
        res["title"] = lv.title;
        res["creator"] = lv.creator;
        res["version"] = lv.version;
        res["size"] = std::to_string(lv.widthTiles) + "x" + std::to_string(lv.heightTiles) + " tiles";
        const LevelViewer::ThemeReport tr = v.themeReport();
        res["style"] = tr.style;
        res["theme"] = tr.theme;
        if (tr.tile.image.empty()) res["missingArt"].push_back("tile sheet of " + tr.style + "/" + tr.theme);
        for (const auto& s : tr.sheets) if (!s.sheetLoaded) res["missingArt"].push_back("sheet " + s.prefix + " (" + tr.style + "/" + tr.theme + ")");
        for (const auto& l : tr.layersMissing) if (v.catalog().hasPicture(tr.style, l)) res["missingArt"].push_back("backdrop layer " + l);

        // Object census over every stage
        int stages = 1;
        for (int s = 0; s < LevelViewer::kStageCount; ++s) {
            if (s > 0 && !v.stageExists(s)) continue;
            if (s > 0) { v.switchStage(s); ++stages; }
            for (const auto& [key, val] : v.level().raw.items()) {
                if (!val.is_array()) continue;
                for (const json& o : val)
                    if (o.is_object() && o.contains("Type") && o["Type"].is_number_integer()) {
                        const int t = o["Type"].get<int>();
                        const std::string k = std::to_string(t) + (paletteEntry(t) ? std::string(" ") + paletteEntry(t)->name : std::string());
                        res["objects"][k] = res["objects"].value(k, 0) + 1;
                        if (!paletteEntry(t)) {
                            // not in the editor palette: handled by the game (info) or mentioned nowhere in the code (unknown)
                            const bool handled = !srcRoot.empty() && !codeNumbers(srcRoot).empty() && codeNumbers(srcRoot).count(t);
                            if (handled) res["notInPalette"][k] = res["notInPalette"].value(k, 0) + 1;
                            else res["unknown"][k] = res["unknown"].value(k, 0) + 1;
                        }
                        else if (objectStatus(t) == ObjectStatus::Todo) res["unbuilt"][k] = res["unbuilt"].value(k, 0) + 1;
                        else if (objectStatus(t) == ObjectStatus::Partial) res["partial"][k] = res["partial"].value(k, 0) + 1;
                    }
            }
            if (s > 0) v.switchStage(0);
        }
        res["stages"] = stages;
        // Level keys nothing reads: top level and per object type ("Type<N>.<Key>")
        if (!srcRoot.empty() && !codeStrings(srcRoot).empty()) {
            const auto& strs = codeStrings(srcRoot);
            for (const auto& [key, val] : v.level().raw.items()) {
                if (!val.is_array()) { if (!strs.count(key)) res["unreadKeys"]["level." + key] = 1; continue; }
                for (const json& o : val)
                    if (o.is_object() && o.contains("Type"))
                        for (const auto& [k2, v2] : o.items())
                            if (!strs.count(k2)) { const std::string kk = "Type" + std::to_string(o.value("Type", 0)) + "." + k2; res["unreadKeys"][kk] = res["unreadKeys"].value(kk, 0) + 1; }
            }
        }
        // Raw tile ids the theme's tile sheet has no picture for (ground shapes 0x79 and 0xB8..0xFE are drawn by the auto-shaper)
        {
            std::map<int, int> cnt;
            for (uint16_t t : v.level().tiles) if (t && t != 0x79 && !(t >= 0xB8 && t <= 0xFE)) ++cnt[t];
            for (const auto& [t, n] : cnt) {
                if (v.tileHasArt(t)) continue;
                // The HD Marimba can be drawn from a Music block, even when
                // the atlas has no cell 256. Exercise the actual palette renderer.
                if (t == 256 && v.drawTile(t, 0, 0)) {
                    res["derivedOrFallbackTiles"][std::to_string(t)] = n;
                    continue;
                }
                res["tilesNoArt"][std::to_string(t)] = n;
            }
        }
        if (v.themeBgm().empty()) res["missingArt"].push_back("music: no BGM name for " + tr.style + "/" + tr.theme);
        else if (Audio::get().bgmPath(v.themeBgm()).empty()) res["missingArt"].push_back("music: \"" + v.themeBgm() + "\" (" + tr.style + "/" + tr.theme + ")");

        // Snapshots: the start and three pans over the main stage (editor view)
        const int lw = lv.widthTiles * Level::kTileSize, lh = lv.heightTiles * Level::kTileSize;
        const int maxX = std::max(0, lw - W);
        const int camY = std::max(0, lh - H);
        v.setCamera(0, camY);
        shot(v, shots / "start.png");
        res["shots"].push_back("start.png");
        for (int p = 1; p <= 3; ++p) {
            v.setCamera(maxX * p / 3, camY);
            const std::string name = "pan" + std::to_string(p) + ".png";
            shot(v, shots / name);
            res["shots"].push_back(name);
        }

        // Panorama: the whole main stage (editor view, no UI) stitched from W x H frames, for the comparison with the authors' pictures
        if (!panorama.empty() && lw >= W && lh >= H && static_cast<long long>(lw) * lh <= 40000000LL) {
            std::vector<uint32_t> big(static_cast<size_t>(lw) * lh, 0);
            std::vector<uint32_t> px(static_cast<size_t>(W) * H);
            v.startPlaytest();  // the play view (real backdrop, lighting / weather, enemies), what the authors' pictures show; no tick, no HUD
            for (int y0 = 0; y0 < lh; y0 += H)
                for (int x0 = 0; x0 < lw; x0 += W) {
                    const int cx = std::min(x0, lw - W), cy = std::min(y0, lh - H);
                    v.setCamera(cx, cy);
                    SDL_SetRenderTarget(gR, gTarget);
                    v.render(1.0);
                    SDL_RenderReadPixels(gR, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), W * 4);
                    SDL_SetRenderTarget(gR, nullptr);
                    for (int y = 0; y < H && cy + y < lh; ++y)
                        for (int x = 0; x < W && cx + x < lw; ++x) {
                            const int gx = cx + x, gy = cy + y;
                            if (gx >= x0 && gy >= y0) big[static_cast<size_t>(gy) * lw + gx] = px[static_cast<size_t>(y) * W + x];
                        }
                }
            SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormatFrom(big.data(), lw, lh, 32, lw * 4, SDL_PIXELFORMAT_ARGB8888);
            IMG_SavePNG(sf, panorama.c_str());
            SDL_FreeSurface(sf);
            v.stopPlaytest();
            res["panorama"] = fs::path(panorama).filename().string();
        }

        // Auto-play: run right with jumps; collect what the game itself says is missing
        gLogs.clear();
        v.startPlaytest();
        auto key = [&](SDL_Keycode k, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            e.key.keysym.sym = k;
            e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
            v.handleEvent(e);
        };
        key(SDLK_RIGHT, true);
        key(SDLK_x, true);
        int deaths = 0, t = 0;
        for (; t < ticks; ++t) {
            if (t % 50 == 0) key(SDLK_z, true);
            if (t % 50 == 25) key(SDLK_z, false);
            v.tick();
            if (t % 30 == 0) { SDL_SetRenderTarget(gR, gTarget); v.render(0.5); v.renderHud(); SDL_SetRenderTarget(gR, nullptr); }  // draw too: missing textures show up
            if (v.takeEvent() != LevelViewer::Event::None) { ++deaths; v.continueAfterDeath(); key(SDLK_RIGHT, true); key(SDLK_x, true); }
            if (t == ticks / 2) { shot(v, shots / "play.png"); res["shots"].push_back("play.png"); }
        }
        res["ticks"] = t;
        res["deaths"] = deaths;
        std::set<std::string> seen;
        for (const auto& f : v.fallbacks())
            if (seen.insert(f.kind + f.what).second) res["fallbacks"].push_back({{"kind", f.kind}, {"what", f.what}});
        for (const std::string& m : gLogs) {
            if (m.rfind("spawn: the start point is inside solid tiles", 0) == 0) { res["startInSolid"] = m; continue; }
            if (m.rfind("PLACEHOLDER: ", 0) == 0 || m.rfind("MISSING_ART: ", 0) == 0 || m.rfind("STANDIN: ", 0) == 0) continue;  // already in fallbacks
            if (m.find("Texture not found") != std::string::npos || m.find(".sprite") != std::string::npos || m.find("not loaded") != std::string::npos ||
                m.find("rror") != std::string::npos || m.find("no BGM") != std::string::npos || m.rfind("Stage '", 0) == 0)
                if (std::find(res["logs"].begin(), res["logs"].end(), m) == res["logs"].end() && res["logs"].size() < 40) res["logs"].push_back(m);
        }
        for (const auto& f : res["fallbacks"])
            if (f["kind"] == "MISSING_ART" || f["kind"] == "PLACEHOLDER") res["missingArt"].push_back(f["kind"].get<std::string>() + ": " + f["what"].get<std::string>());
    } catch (const std::exception& ex) {
        res["error"] = std::string("exception: ") + ex.what();
    }
    save();
    std::_Exit(0);
}
