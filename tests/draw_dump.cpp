// Phase 3 draw check, Revival side: every picture Revival draws on the first play frame of a level, as JSON.
// Usage: mvr_draw_dump --out <dir> --list <maps.txt> <data folder>...
//   maps.txt: one "<id>\t<path>" per line; writes <dir>/<id>.json.
// Each draw: order, the source picture's pixel hash (FNV-1a 64 over the source rect, RGBA, transparent / magenta pixels
// zeroed: the same rule as tools/accuracy/parity/draw_compare.py uses on the original's PNG), source rect, world dest
// rect (screen + whole-pixel camera), flip, colour / alpha mod, the file it came from when known.
// The SDL calls are intercepted at link time (-Wl,--wrap=...), so no engine code changes are needed.
#include <SDL.h>
#include <SDL_image.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "game/states/LevelViewer.h"
#include "game/states/StageCamera.h"

namespace fs = std::filesystem;
using namespace mvr;

namespace {
struct Pix { int w = 0, h = 0; std::vector<uint8_t> rgba; std::string file; };
std::unordered_map<SDL_Texture*, Pix> gPix;
std::string gLastFile;
bool gRecord = false;
nlohmann::json* gDraws = nullptr;
int gCamX = 0, gCamY = 0;
float gBaseScaleX = 1.0f, gBaseScaleY = 1.0f;  // the renderer scale when recording starts
int gTicks = 1;

void capture(SDL_Texture* t, SDL_Surface* s) {
    if (!t || !s) return;
    SDL_Surface* c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);  // bytes R,G,B,A
    if (!c) return;
    Pix p;
    p.w = c->w;
    p.h = c->h;
    p.rgba.resize(static_cast<size_t>(c->w) * c->h * 4);
    for (int y = 0; y < c->h; ++y)
        std::memcpy(&p.rgba[static_cast<size_t>(y) * c->w * 4], static_cast<uint8_t*>(c->pixels) + y * c->pitch, c->w * 4);
    // a colour key on the surface means transparent in the texture
    Uint32 key = 0;
    if (SDL_GetColorKey(s, &key) == 0) {
        Uint8 kr, kg, kb;
        SDL_GetRGB(key, s->format, &kr, &kg, &kb);
        for (size_t i = 0; i < p.rgba.size(); i += 4)
            if (p.rgba[i] == kr && p.rgba[i + 1] == kg && p.rgba[i + 2] == kb) p.rgba[i + 3] = 0;
    }
    p.file = gLastFile;
    gPix[t] = std::move(p);
    SDL_FreeSurface(c);
}

uint64_t hashRect(const Pix& p, int x, int y, int w, int h) {
    uint64_t hv = 1469598103934665603ull;
    auto mix = [&](uint8_t b) { hv ^= b; hv *= 1099511628211ull; };
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int sx = x + i, sy = y + j;
            uint8_t px[4] = {0, 0, 0, 0};
            if (sx >= 0 && sy >= 0 && sx < p.w && sy < p.h) {
                const uint8_t* q = &p.rgba[(static_cast<size_t>(sy) * p.w + sx) * 4];
                const bool clear = q[3] == 0 || (q[0] == 255 && q[1] == 0 && q[2] == 255);
                if (!clear) std::memcpy(px, q, 4);
            }
            for (uint8_t b : px) mix(b);
        }
    return hv;
}

void record(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, float dx, float dy, float dw, float dh, int flip, double angle) {
    if (!gRecord || !gDraws || !t) return;
    nlohmann::json d;
    d["i"] = gDraws->size();
    auto it = gPix.find(t);
    int sx = 0, sy = 0, sw = 0, sh = 0;
    if (s) { sx = s->x; sy = s->y; sw = s->w; sh = s->h; }
    if (it != gPix.end()) {
        if (!s) { sw = it->second.w; sh = it->second.h; }
        char hx[32];
        std::snprintf(hx, sizeof hx, "%016llx", static_cast<unsigned long long>(hashRect(it->second, sx, sy, sw, sh)));
        d["hash"] = hx;
        if (!it->second.file.empty()) d["file"] = it->second.file;
    } else {
        d["hash"] = nullptr;  // a render target or a texture made without a surface
    }
    d["src"] = {sx, sy, sw, sh};
    // A draw under a changed renderer scale (scaled level text: SDL_RenderSetScale) lands at dst * scale / base scale.
    float rsx = 1.0f, rsy = 1.0f;
    SDL_RenderGetScale(r, &rsx, &rsy);
    const float kx = gBaseScaleX > 0 ? rsx / gBaseScaleX : 1.0f, ky = gBaseScaleY > 0 ? rsy / gBaseScaleY : 1.0f;
    d["dst"] = {dx * kx + gCamX, dy * ky + gCamY, dw * kx, dh * ky};
    d["flip"] = flip;
    if (angle != 0) d["angle"] = angle;
    Uint8 cr = 255, cg = 255, cb = 255, ca = 255;
    SDL_GetTextureColorMod(t, &cr, &cg, &cb);
    SDL_GetTextureAlphaMod(t, &ca);
    d["color"] = (static_cast<uint32_t>(ca) << 24) | (cr << 16) | (cg << 8) | cb;
    d["target"] = SDL_GetRenderTarget(r) != nullptr;
    gDraws->push_back(std::move(d));
}
}  // namespace

extern "C" {
SDL_Texture* __real_SDL_CreateTextureFromSurface(SDL_Renderer*, SDL_Surface*);
SDL_Texture* __wrap_SDL_CreateTextureFromSurface(SDL_Renderer* r, SDL_Surface* s) {
    SDL_Texture* t = __real_SDL_CreateTextureFromSurface(r, s);
    capture(t, s);
    return t;
}
void __real_SDL_DestroyTexture(SDL_Texture*);
void __wrap_SDL_DestroyTexture(SDL_Texture* t) { gPix.erase(t); __real_SDL_DestroyTexture(t); }
SDL_RWops* __real_SDL_RWFromFile(const char*, const char*);
SDL_RWops* __wrap_SDL_RWFromFile(const char* f, const char* m) { gLastFile = f ? f : ""; return __real_SDL_RWFromFile(f, m); }
int __real_SDL_RenderCopy(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect*);
int __wrap_SDL_RenderCopy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_Rect* d) {
    int w = 0, h = 0;
    if (!d) SDL_GetRendererOutputSize(r, &w, &h);
    record(r, t, s, d ? d->x : 0, d ? d->y : 0, d ? d->w : w, d ? d->h : h, 0, 0);
    return __real_SDL_RenderCopy(r, t, s, d);
}
int __real_SDL_RenderCopyF(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_FRect*);
int __wrap_SDL_RenderCopyF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect* d) {
    if (d) record(r, t, s, d->x, d->y, d->w, d->h, 0, 0);
    return __real_SDL_RenderCopyF(r, t, s, d);
}
int __real_SDL_RenderCopyEx(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect*, double, const SDL_Point*, SDL_RendererFlip);
int __wrap_SDL_RenderCopyEx(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_Rect* d, double a, const SDL_Point* c,
                            SDL_RendererFlip f) {
    if (d) record(r, t, s, d->x, d->y, d->w, d->h, f, a);
    return __real_SDL_RenderCopyEx(r, t, s, d, a, c, f);
}
int __real_SDL_RenderCopyExF(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_FRect*, double, const SDL_FPoint*,
                             SDL_RendererFlip);
int __wrap_SDL_RenderCopyExF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect* d, double a, const SDL_FPoint* c,
                             SDL_RendererFlip f) {
    if (d) record(r, t, s, d->x, d->y, d->w, d->h, f, a);
    return __real_SDL_RenderCopyExF(r, t, s, d, a, c, f);
}
}

int main(int argc, char** argv) {
    std::string outDir, list;
    std::vector<std::string> dirs;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--list" && i + 1 < argc) list = argv[++i];
        else if (a == "--ticks" && i + 1 < argc) gTicks = std::atoi(argv[++i]);
        else dirs.push_back(a);
    }
    if (outDir.empty() || list.empty() || dirs.empty()) {
        std::printf("usage: mvr_draw_dump --out <dir> --list <maps.txt> <data folder>...\n");
        return 2;
    }
    fs::create_directories(outDir);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("mvr_draw_dump", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    std::unique_ptr<LevelViewer> viewer;
    std::ifstream in(list);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        const size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        const std::string id = line.substr(0, tab);
        std::string path = line.substr(tab + 1);
        int ticks = gTicks;  // optional third column: the Game tick the original's frame was taken at
        if (const size_t t2 = path.find('\t'); t2 != std::string::npos) {
            ticks = std::max(0, std::atoi(path.c_str() + t2 + 1));
            path.resize(t2);
        }
        nlohmann::json out;
        out["map"] = path;
        nlohmann::json draws = nlohmann::json::array();
        // A fresh viewer per level, as each 2.1 capture is a fresh Mario.exe: the animation clock (tick_) starts with the
        // level instead of carrying every earlier level's ticks (liquid / item / enemy / NPC frames were off by that).
        viewer.reset();
        viewer = std::make_unique<LevelViewer>(r, dirs);
        LevelViewer& v = *viewer;
        try {
            const size_t idx = v.addLevelFile(path);
            v.newGame();
            v.setCameraMode(static_cast<int>(StageCamera::Original));
            v.openLevel(idx);
            // The original is captured in test play (-t): no stage entrance, and its rand() % n character pick is patched to
            // index 0 (orig_draw.py). So: the editor's playtest start, as the stage's first listed character ("Mario" if none).
            const std::vector<std::string> listed = v.stageListedCharacters();
            v.setCharacter(listed.empty() ? std::string("Mario") : listed.front());
            out["character"] = listed.empty() ? std::string("Mario") : listed.front();
            v.startPlaytest();
            v.releaseInput();
            for (int k = 0; k < ticks; ++k) v.tick();  // the original's frame is taken after <ticks> game ticks in TestPlay
            out["ticks"] = ticks;
            gCamX = static_cast<int>(std::lround(v.cameraX()));
            gCamY = static_cast<int>(std::lround(v.cameraY()));
            out["cam"] = {v.cameraX(), v.cameraY()};
            SDL_SetRenderTarget(r, target);
            gDraws = &draws;
            SDL_RenderGetScale(r, &gBaseScaleX, &gBaseScaleY);
            gRecord = true;
            v.render(1.0);
            gRecord = false;
            gDraws = nullptr;
            SDL_SetRenderTarget(r, nullptr);
            out["error"] = nullptr;
        } catch (const std::exception& e) {
            gRecord = false;
            gDraws = nullptr;
            out["error"] = e.what();
        }
        out["draws"] = std::move(draws);
        std::ofstream(fs::path(outDir) / (id + ".json")) << out.dump();
        ++n;
    }
    std::printf("%d levels\n", n);
    return 0;
}
