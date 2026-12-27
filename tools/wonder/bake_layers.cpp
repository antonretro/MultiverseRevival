// Turns a layered 3D world (Backdrop3D/<Theme>.mvb3) into flat see-through pictures, one for each scroll speed, for the 3DS, Wii and
// Wii U and for a PC that does not draw the 3D (Backdrop::useFlat). Nothing is painted by hand: the game's own renderer draws every
// group of pieces twice, over black and over white, and the two pictures give the colour and the see-through amount.
//
//   bake_layers <Theme.mvb3> <out folder> <Theme> [picture scale 1 or 2]
//
// Writes <out>/Layer3D_<Theme>_<n>.png (raw strips: tools/wonder/make_flat_worlds.py trims, packs and installs them) and
// <out>/<Theme>.layers.json. Every strip repeats sideways: a piece that crosses its right edge comes in again at the left.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#define private public  // the front pieces and the GL objects are the class's own
#include "game/render/Backdrop3D.h"
#undef private
#include "game/render/Backdrop3DGL.h"

using namespace mvr;

namespace {
constexpr int kH = 512, kTile = 512;  // the strip's height (the screen's 240, up to 16 under it, the rest for tall levels) and one shot's width
int gScale = 1;
constexpr int kSS = 2;                // drawn this much bigger, then averaged down

struct Picture { int w = 0, h = 0; std::vector<float> rgb; };

Picture grab(SDL_Renderer* r, SDL_Texture* rt) {
    int w = 0, h = 0;
    SDL_QueryTexture(rt, nullptr, nullptr, &w, &h);
    std::vector<Uint8> px(static_cast<size_t>(w) * h * 4);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_RGBA32, px.data(), w * 4);
    Picture p;
    p.w = w / kSS; p.h = h / kSS;
    p.rgb.assign(static_cast<size_t>(p.w) * p.h * 3, 0.f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 3; ++c) p.rgb[(static_cast<size_t>(y / kSS) * p.w + x / kSS) * 3 + c] += px[(static_cast<size_t>(y) * w + x) * 4 + c] / (255.f * kSS * kSS);
    return p;
}

void savePng(const std::string& path, int w, int h, std::vector<Uint8>& px) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
    IMG_SavePNG(s, path.c_str());
    SDL_FreeSurface(s);
}
}  // namespace

#undef main
int main(int argc, char** argv) {
    if (argc < 4) { std::puts("bake_layers <Theme.mvb3> <out folder> <Theme> [scale]"); return 2; }
    const std::string out = argv[2], theme = argv[3];
    if (argc > 4) gScale = std::clamp(std::atoi(argv[4]), 1, 2);
    SDL_setenv("MVR_B3_BUDGET_MS", "0", 1);
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "windows");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 3;
    SDL_Window* win = SDL_CreateWindow("bake", 0, 0, 64, 64, SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    Backdrop3D b;
    if (!r || !b.loadFile(r, argv[1]) || !b.gl_ || !b.scene_.layered()) { std::printf("%s: no layered 3D world\n", argv[1]); return 1; }
    const int px = gScale * kSS;
    const float* P = b.scene_.params;
    const double k = 240.0 / P[2];  // screen pixels per course unit
    const std::vector<B3Instance> all = b.scene_.instances;
    SDL_Texture* rt = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, kTile * px, kH * px);

    struct Group { double rx = 0, ry = 0, z = 0, drift = 0; bool front = false; std::vector<B3Instance> in; };
    std::vector<Group> groups;
    {
        std::map<std::tuple<int, int, bool>, Group> by;
        for (const B3Instance& i : all) {
            Group& g = by[{static_cast<int>(std::lround(i.rate[0] * 100)), static_cast<int>(std::lround(i.rate[1] * 100)), std::fabs(i.drift) > 1e-4f}];
            g.in.push_back(i);
        }
        for (auto& [key, g] : by) {
            for (const B3Instance& i : g.in) { g.rx += i.rate[0]; g.ry += i.rate[1]; g.z += i.t[2]; g.drift += i.drift; }
            const double n = static_cast<double>(g.in.size());
            g.rx /= n; g.ry /= n; g.z /= n; g.drift /= n;
            groups.push_back(std::move(g));
        }
        std::sort(groups.begin(), groups.end(), [](const Group& a, const Group& c) { return a.z < c.z; });
        std::map<float, Group> fr;
        for (const auto& p : b.front_) { Group& g = fr[p.rate[0]]; g.rx = p.rate[0]; g.ry = p.rate[1]; g.front = true; }
        for (auto& [rate, g] : fr) groups.push_back(g);
    }
    nlohmann::json js;
    js["_"] = "Flat pictures of the live 3D world, one per scroll speed; made by tools/wonder/bake_layers.cpp";
    js["layers"] = nlohmann::json::array();

    B3Camera cam;
    cam.dist = P[3];
    auto shoot = [&](double left, double below, double seconds, bool plain, float grey, int sw, int sh, int targetW, int targetH) {
        // left / below: course units of the picture's left edge and bottom edge
        (void)targetW; (void)targetH;
        gB3Bake.plain = plain; gB3Bake.grey = grey;
        cam.screenW = sw; cam.screenH = sh;
        cam.viewHeightUnits = P[2] * sh / 240.0;
        cam.x = left + sw / 2.0 / k;
        cam.y = below + cam.viewHeightUnits / 2.0;
        SDL_SetRenderTarget(r, rt);
        SDL_RenderSetScale(r, static_cast<float>(px), static_cast<float>(px));
        SDL_Texture* t = b3glDraw(b.gl_, r, b.scene_, cam, seconds, nullptr);
        const SDL_Rect dst{0, 0, sw, sh};
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
        SDL_RenderCopyEx(r, t, nullptr, &dst, 0, nullptr, SDL_FLIP_VERTICAL);
    };
    const double cam0 = 416 / 2.0 / 16.0 + P[19];         // the level camera's middle at the level's left end
    const double left0 = cam0 - 416 / 2.0 / k;
    gB3Bake.on = true;
    {   // the sky: 416 x 240, as the screen shows it
        b.scene_.instances.clear();
        gB3Bake.skyScale = 1; gB3Bake.skyOffset = 0;
        shoot(left0, P[32], 0, false, 0, 416, 240, 0, 0);
        SDL_RenderSetScale(r, 1, 1);
        Picture p = grab(r, rt);
        std::vector<Uint8> o(static_cast<size_t>(256) * 128 * 4);  // smooth: 256 x 128 is plenty
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 256; ++x) {
                const double fx = (x + 0.5) * 416 * gScale / 256 - 0.5, fy = (y + 0.5) * 240 * gScale / 128 - 0.5;
                const int ix = std::clamp(static_cast<int>(fx), 0, 416 * gScale - 1), iy = std::clamp(static_cast<int>(fy), 0, 240 * gScale - 1);
                for (int c = 0; c < 3; ++c) o[(static_cast<size_t>(y) * 256 + x) * 4 + c] = static_cast<Uint8>(std::lround(std::clamp(p.rgb[(static_cast<size_t>(iy) * p.w + ix) * 3 + c], 0.f, 1.f) * 255));
                o[(static_cast<size_t>(y) * 256 + x) * 4 + 3] = 255;
            }
        const std::string name = "Layer3D_" + theme + "_sky";
        savePng(out + "/" + name + ".png", 256, 128, o);
        js["layers"].push_back({{"image", name}, {"x", 0}, {"y", 0}, {"fill", true}});
    }
    int n = 0;
    for (const Group& g : groups) {
        const double rx = g.rx * k / 16.0, ry = g.ry * k / 16.0;   // the pictures scroll against 16 px tiles, the course against k
        const double e = 16.0 * (1.0 - ry);                        // the 2D rule puts the picture's bottom this far under the screen
        // Each piece's reach sideways, in picture pixels from the level's start.
        struct Reach { double lo, hi; };
        std::vector<Reach> reach;
        double far = 0;
        for (const B3Instance& i : g.in) {
            Reach c{1e30, -1e30};
            for (uint32_t mi : b.scene_.models[i.model])
                for (const B3Vertex& v : b.scene_.meshes[mi].verts) {
                    const double x = i.m[0] * v.x + i.m[1] * v.y + i.m[2] * v.z;
                    c.lo = std::min(c.lo, x); c.hi = std::max(c.hi, x);
                }
            const double at = (i.t[0] + (1.0 - i.rate[0]) * (cam0 - P[31]) - left0) * k;
            c.lo = at + c.lo * k; c.hi = at + c.hi * k;
            far = std::max(far, c.hi);
            reach.push_back(c);
        }
        int W = g.rx < 0.12 ? 1024 : 2048;                         // as long as the course's own scenery, at most this
        while (!g.front && W > 512 && far < W * 0.8) W /= 2;
        // One repeat holds the pieces whose middle is in [first, first + W): the ones the level starts on count from their own side.
        double first = 0;
        for (const Reach& c : reach) if (c.hi - c.lo < 0.7 * W && c.hi > 0 && (c.lo + c.hi) / 2 < 0) first = std::min(first, (c.lo + c.hi) / 2);
        first = std::max(first, -W / 4.0);
        bool wide = false;
        for (const Reach& c : reach) wide = wide || c.hi - c.lo >= 0.7 * W;
        constexpr int kFade = 160;                                 // a piece longer than the picture: its end melts into its start here
        std::vector<Uint8> o(static_cast<size_t>(W) * gScale * kH * gScale * 4);
        bool any = false;
        gB3Bake.skyScale = static_cast<float>(kH / 240.0);
        gB3Bake.skyOffset = static_cast<float>(-e / 240.0);
        for (int at = 0; at < W; at += kTile) {
            const double left = left0 + at / k, below = P[32] - e / k, period = W / k;
            Picture shot[2], start[2];
            const bool melt = wide && at + kTile == W;
            for (int bw = 0; bw < (melt ? 4 : 2); ++bw) {
                if (!g.front) {
                    b.scene_.instances.clear();
                    for (int rep = -1; rep <= 1; ++rep)
                        for (size_t q = 0; q < g.in.size(); ++q) {     // where the piece is with the camera at the level's start, then fixed there
                            B3Instance i = g.in[q];
                            const double mid = (reach[q].lo + reach[q].hi) / 2;
                            if (reach[q].hi - reach[q].lo >= 0.7 * W) { if (rep != (bw < 2 ? 0 : 1)) continue; }
                            else if (mid < first || mid >= first + W) continue;
                            i.t[0] += static_cast<float>((1.0 - i.rate[0]) * (cam0 - P[31]) + rep * period);
                            i.rate[0] = i.rate[1] = 1.f;
                            b.scene_.instances.push_back(i);
                        }
                    std::stable_sort(b.scene_.instances.begin(), b.scene_.instances.end(), [](const B3Instance& a, const B3Instance& c) { return a.t[2] < c.t[2]; });
                    shoot(left, below, 0, true, static_cast<float>(bw & 1), kTile, kH, 0, 0);
                } else {
                    SDL_SetRenderTarget(r, rt);
                    SDL_RenderSetScale(r, 1, 1);
                    const Uint8 v = bw & 1 ? 255 : 0;
                    SDL_SetRenderDrawColor(r, v, v, v, 255);
                    SDL_RenderClear(r);
                    SDL_RenderSetScale(r, static_cast<float>(px), static_cast<float>(px));
                    const auto keep = b.front_;
                    auto& f = b.front_;
                    f.clear();
                    for (int rep = -1; rep <= 1; ++rep)
                        for (auto p : keep) {
                            if (std::fabs(p.rate[0] - g.rx) > 1e-3) continue;
                            p.x += static_cast<float>((1.0 - p.rate[0]) * (cam0 - P[31]) + rep * period - at / k);
                            p.y += static_cast<float>(e / k);
                            p.rate[0] = p.rate[1] = 1.f;
                            f.push_back(p);
                        }
                    // drawFront's camera: left edge = left0 for a 416 wide screen; a wider picture starts further left, so ask for the same edge
                    const double camX = (left0 + kTile / 2.0 / k - P[19]) * 16.0 - kTile / 2.0;
                    b.drawFront(r, camX, 256 - kH, kTile, kH, 256);
                    f = keep;
                }
                SDL_RenderSetScale(r, 1, 1);
                (bw < 2 ? shot[bw] : start[bw - 2]) = grab(r, rt);
            }
            if (melt)
                for (int c2 = 0; c2 < 2; ++c2)
                    for (int y = 0; y < shot[c2].h; ++y)
                        for (int x = shot[c2].w - kFade * gScale; x < shot[c2].w; ++x) {
                            float t = static_cast<float>(x - (shot[c2].w - kFade * gScale) + 0.5f) / static_cast<float>(kFade * gScale);
                            t = t * t * (3 - 2 * t);
                            for (int c = 0; c < 3; ++c) {
                                float& a = shot[c2].rgb[(static_cast<size_t>(y) * shot[c2].w + x) * 3 + c];
                                a += (start[c2].rgb[(static_cast<size_t>(y) * shot[c2].w + x) * 3 + c] - a) * t;
                            }
                        }
            for (int y = 0; y < shot[0].h; ++y)
                for (int x = 0; x < shot[0].w; ++x) {
                    const size_t s = (static_cast<size_t>(y) * shot[0].w + x) * 3, d = (static_cast<size_t>(y) * W * gScale + at * gScale + x) * 4;
                    float clear = 1.f;
                    for (int c = 0; c < 3; ++c) clear = std::min(clear, std::clamp(shot[1].rgb[s + c] - shot[0].rgb[s + c], 0.f, 1.f));
                    const float a = 1.f - clear;
                    if (a < 1.5f / 255.f) continue;
                    any = true;
                    for (int c = 0; c < 3; ++c) o[d + c] = static_cast<Uint8>(std::lround(std::clamp(shot[0].rgb[s + c] / a, 0.f, 1.f) * 255));
                    o[d + 3] = static_cast<Uint8>(std::lround(a * 255));
                }
        }
        if (!any) continue;
        const std::string name = "Layer3D_" + theme + "_" + std::to_string(n++);
        savePng(out + "/" + name + ".png", W * gScale, kH * gScale, o);
        nlohmann::json l{{"image", name}, {"x", std::round(rx * 1e4) / 1e4}, {"y", std::round(ry * 1e4) / 1e4}, {"z", std::round(g.z)}, {"pieces", g.in.size()}};
        // Backdrop3D::loadFile has already slowed the wind by the layer's speed and Backdrop::useFlat does it again: store the full wind.
        if (std::fabs(g.drift) > 1e-4 && std::fabs(g.rx) > 1e-4) l["drift"] = std::round(g.drift / std::fabs(g.rx) * k / 60.0 * 1e5) / 1e5;
        if (g.front) l["front"] = true;
        js["layers"].push_back(l);
    }
    if (SDL_RWops* f = SDL_RWFromFile((out + "/" + theme + ".layers.json").c_str(), "wb")) {
        const std::string t = js.dump(1);
        SDL_RWwrite(f, t.data(), 1, t.size());
        SDL_RWclose(f);
    }
    std::printf("%s: %d layers\n", theme.c_str(), n);
    b.clear();
    SDL_Quit();
    return 0;
}
