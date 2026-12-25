// Placement check: puts every palette object down the way a player does (the real editor's pick + click), then compares what the
// editor shows with what the play test does. For each object, on the ground and in the air: is it drawn in the editor, is it drawn
// in play, does it start where the editor showed it, does it end up under the floor, still in the air, or gone?
// It measures the picture (difference from the same stage without the object), not our own numbers.
// Usage: build/mvr_placement_check <data folder ...> --out dir [--part i/n] [--style SMB3] [--only 3042,3003] [--pipe]
// Writes dir/placement_<style>_<part>.tsv and one picture strip per object: editor | play tick 1 | 60 | 240 (ground above, air below).
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "game/editor/Editor.h"
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"
#include "game/screens/Boot.h"
#include "engine/render/TextureCache.h"
#include <nlohmann/json.hpp>

using namespace mvr;

static constexpr int W = 416, H = 240, T = 16, kCol = 13;
static const int kTicks[] = {1, 5, 15, 30, 60, 90, 120, 140, 160, 180, 240};
using Frame = std::vector<uint32_t>;
struct Box { int l = 0, t = 0, r = 0, b = 0; bool empty() const { return r <= l; } };

static Frame grab(SDL_Renderer* r, SDL_Texture* world, LevelViewer& v) {
    Frame f(static_cast<size_t>(W * H));
    SDL_SetRenderTarget(r, world);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    v.render(1.0);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, f.data(), W * 4);
    SDL_SetRenderTarget(r, nullptr);
    return f;
}

// Where the picture differs from the empty stage. The first 5 columns (Mario behind his wall) are left out.
static Box diff(const Frame& a, const Frame& b) {
    Box o{W, H, 0, 0};
    for (int y = 0; y < H; ++y)
        for (int x = 5 * T; x < W; ++x) {
            const uint32_t p = a[static_cast<size_t>(y * W + x)], q = b[static_cast<size_t>(y * W + x)];
            if (p == q) continue;
            int d = 0;
            for (int s = 0; s < 24; s += 8) d = std::max(d, std::abs(static_cast<int>((p >> s) & 255) - static_cast<int>((q >> s) & 255)));
            if (d < 24) continue;
            o.l = std::min(o.l, x); o.t = std::min(o.t, y); o.r = std::max(o.r, x + 1); o.b = std::max(o.b, y + 1);
        }
    return o.r <= o.l ? Box{} : o;
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string out = ".", style;
    std::set<int> only;
    int part = 0, parts = 1;
    bool pipe = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) out = argv[++i];
        else if (a == "--style" && i + 1 < argc) style = argv[++i];
        else if (a == "--pipe") pipe = true;
        else if (a == "--part" && i + 1 < argc) std::sscanf(argv[++i], "%d/%d", &part, &parts);
        else if (a == "--only" && i + 1 < argc) {
            for (char* t = std::strtok(argv[++i], ","); t; t = std::strtok(nullptr, ",")) only.insert(std::atoi(t));
        } else dirs.push_back(a);
    }
    std::filesystem::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("placement check", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    int bad = 0, done = 0;
    {
        LevelViewer v(r, dirs);
        v.noBackdropForTests = true;
        const std::string spriteDir = (std::filesystem::path(dirs.front()) / "Resources" / "Sprite").string();
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        Editor ed(r, v, skin, out + "/save" + std::to_string(part));
        ed.setBackgroundPreviews(false);

        struct Thing { int type; std::string name; };
        std::vector<Thing> things;
        std::set<int> seen;

        // The stage: flat ground, Mario behind a wall on the left; scene 1 has a pipe under the object when --pipe is given.
        const auto stage = [&] {
            v.newLevel("placementcheck");
            if (!style.empty()) {
                v.levelData()["GameTheme"] = style;
                v.applySettings();
            }
            for (int y = 4; y < v.level().heightTiles - 3; ++y) v.editTile(4, y, 176);
            if (pipe) {
                v.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", kCol}, {"Y", v.level().heightTiles - 6}, {"Length", 3}, {"Direction", 1}});
                v.objectsChanged();
            }
            v.setCamera(0, (v.level().heightTiles * T) - H - T, false);  // the play camera's height
        };
        const auto playFrames = [&](std::map<int, Frame>& f) {
            v.startPlaytest(40.0f, static_cast<float>((v.level().heightTiles - 3) * T));
            int t = 0;
            for (int at : kTicks) {
                for (; t < at; ++t) v.tick();
                f[at] = grab(r, world, v);
            }
            v.stopPlaytest();
        };
        stage();
        // What this style's palette offers (the hide rule: an object the style does not have is not offered).
        for (size_t t = 0; t < paletteTabs().size(); ++t)
            for (size_t p = 0; p < paletteTabs()[t].panels.size(); ++p)
                for (size_t b = 0; b < paletteTabs()[t].panels[p].buttons.size(); ++b)
                    for (const auto& e : ed.shownVariantsForTests(static_cast<int>(t) + 3, static_cast<int>(p), static_cast<int>(b)))
                        if (e.type < 60000 && !*e.tpl && seen.insert(e.type).second) things.push_back({e.type, e.name});
        const int floorPx = (v.level().heightTiles - 3) * T, groundRow = v.level().heightTiles - 4;
        const Frame emptyEd = grab(r, world, v);
        std::map<int, Frame> emptyPlay, again;
        playFrames(emptyPlay);
        stage();
        playFrames(again);
        for (int at : kTicks)
            if (!diff(emptyPlay[at], again[at]).empty()) std::printf("note: the empty stage itself changes at tick %d\n", at);

        FILE* tsv = std::fopen((out + "/placement_" + (style.empty() ? "SMB" : style) + "_" + std::to_string(part) + ".tsv").c_str(), "w");
        std::fprintf(tsv, "type\tname\tscene\tflags\teditor");
        for (int at : kTicks) std::fprintf(tsv, "\tt%d", at);
        std::fprintf(tsv, "\n");
        const auto box = [](const Box& b) { return b.empty() ? std::string("-") : std::to_string(b.l) + "," + std::to_string(b.t) + "," + std::to_string(b.r) + "," + std::to_string(b.b); };

        for (size_t i = 0; i < things.size(); ++i) {
            const Thing& th = things[i];
            if (only.empty() ? static_cast<int>(i) % parts != part : only.count(th.type) == 0) continue;
            SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, 4 * 208, 2 * 160, 32, SDL_PIXELFORMAT_ARGB8888);
            for (int scene = 0; scene < (pipe ? 1 : 2); ++scene) {
                stage();
                const int row = pipe ? groundRow - 3 : scene == 0 ? groundRow : groundRow - 6;
                ed.armTypeForTests(th.type);
                const bool placed = ed.placeForTests(kCol * T + 4, row * T + 8);
                const Frame edFrame = grab(r, world, v);
                std::map<int, Frame> play;
                playFrames(play);
                const Box e = diff(edFrame, emptyEd);
                std::map<int, Box> p;
                bool anyPlay = false;
                for (int at : kTicks) { p[at] = diff(play[at], emptyPlay[at]); anyPlay = anyPlay || !p[at].empty(); }
                std::string flags;
                const auto flag = [&](const char* f) { flags += flags.empty() ? f : std::string(",") + f; };
                const Box &first = p[1], &last = p[240];
                if (!placed) flag("NOT_PLACED");
                if (e.empty()) flag("NO_EDITOR");
                if (!anyPlay) flag("NO_PLAY");
                if (!e.empty() && !first.empty() && (std::abs((e.l + e.r) - (first.l + first.r)) > 8 || std::abs(e.b - first.b) > 4)) flag("SHIFT");
                if (!first.empty() && last.empty()) flag("GONE");
                if (scene == 0 && !pipe && !last.empty() && last.b > floorPx + 2 && first.b <= floorPx + 2) flag("SINKS");
                if (scene == 1 && !last.empty() && last.b < floorPx - 2) flag("IN_AIR");
                if (!flags.empty()) ++bad;
                ++done;
                std::fprintf(tsv, "%d\t%s\t%s\t%s\t%s", th.type, th.name.c_str(), pipe ? "pipe" : scene ? "air" : "ground", flags.c_str(), box(e).c_str());
                for (int at : kTicks) std::fprintf(tsv, "\t%s", box(p[at]).c_str());
                std::fprintf(tsv, "\n");
                std::fflush(tsv);
                const Frame* pics[4] = {&edFrame, &play[1], &play[60], &play[240]};
                for (int k = 0; k < 4; ++k)
                    for (int y = 0; y < 158; ++y)
                        std::memcpy(static_cast<uint8_t*>(strip->pixels) + (scene * 160 + y) * strip->pitch + k * 208 * 4,
                                    pics[k]->data() + static_cast<size_t>((y + H - 158) * W + 112), 206 * 4);
            }
            IMG_SavePNG(strip, (out + "/" + (style.empty() ? "" : style + "_") + (pipe ? "pipe_" : "") + std::to_string(th.type) + ".png").c_str());
            SDL_FreeSurface(strip);
        }
        std::fclose(tsv);
    }
    std::printf("%d placements checked, %d with something to look at\n", done, bad);
    SDL_Quit();
    return 0;
}
