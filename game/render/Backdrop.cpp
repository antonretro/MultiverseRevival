#include "engine/render/Stereo.h"
#include "game/render/Backdrop.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <sstream>
#include <unordered_map>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/assets/JsonSafe.h"
#include "engine/assets/Theme.h"
#include "engine/platform/Vfs.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"

namespace mvr {

using nlohmann::json;

namespace {
constexpr int T = 16;
constexpr int kGroundTile = 0x79;  // logical ground (121)

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
// Whether one pixel row of a layer picture (file pixels) is fully opaque. Read from the file once per picture and rect,
// then cached (the stretch below a layer asks every frame). A picture that cannot be read counts as not opaque.
bool bottomRowOpaque(const TextureCache& tex, const std::string& image, int x, int y, int w) {
    static std::unordered_map<std::string, bool> cache;
    const std::string path = tex.pathOf(image);
    if (path.empty() || w <= 0) return false;
    const std::string key = path + "|" + std::to_string(x) + "|" + std::to_string(y) + "|" + std::to_string(w);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    bool opaque = false;
    if (SDL_Surface* raw = vfs::loadSurface(path)) {
        if (SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
            if (y >= 0 && y < s->h && x >= 0 && x + w <= s->w && SDL_LockSurface(s) == 0) {
                const auto* row = static_cast<const Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch;
                opaque = true;
                for (int i = x; i < x + w && opaque; ++i) opaque = row[i * 4 + 3] == 255;
                SDL_UnlockSurface(s);
            }
            SDL_FreeSurface(s);
        }
        SDL_FreeSurface(raw);
    }
    cache.emplace(key, opaque);
    return opaque;
}
// Whether one pixel row of a layer picture is a single opaque colour (a sky). Only such a row may be stretched upward: the top
// row of a picture of hills is not one colour, and stretching it smeared vertical lines up from the hilltops (#91).
bool rowUniform(const TextureCache& tex, const std::string& image, int x, int y, int w) {
    static std::unordered_map<std::string, bool> cache;
    const std::string path = tex.pathOf(image);
    if (path.empty() || w <= 0) return false;
    const std::string key = path + "|" + std::to_string(x) + "|" + std::to_string(y) + "|" + std::to_string(w);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    bool uniform = false;
    if (SDL_Surface* raw = vfs::loadSurface(path)) {
        if (SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
            if (y >= 0 && y < s->h && x >= 0 && x + w <= s->w && SDL_LockSurface(s) == 0) {
                const auto* row = static_cast<const Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch;
                uniform = true;
                // A sky gradient across a row does not exist (gradients run down), so any difference means scenery.
                for (int i = x + 1; i < x + w && uniform; ++i)
                    uniform = std::memcmp(row + i * 4, row + x * 4, 4) == 0;
                SDL_UnlockSurface(s);
            }
            SDL_FreeSurface(s);
        }
        SDL_FreeSurface(raw);
    }
    cache.emplace(key, uniform);
    return uniform;
}
std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
// Definitions are looked up by lower-cased name (FUN_00614a70 lowers the key; theme files mix "AirShip"/"Airship").
const json* findDef(const json& defs, const char* list, const std::string& name) {
    auto it = defs.find(list);
    if (it == defs.end() || !it->is_array()) return nullptr;
    const std::string key = lower(name);
    for (const json& d : *it)
        if (d.is_object() && lower(jsonGet(d, "Name", "")) == key) return &d;  // jsonGet: wrong types give the default (A-86)
    return nullptr;
}
float num(const json& d, const char* key, float fallback) {
    auto it = d.find(key);
    return it != d.end() && it->is_number() ? it->get<float>() : fallback;
}
}  // namespace

bool Backdrop::useFlat(const json& file) {
    const auto it = file.is_object() ? file.find("layers") : file.end();
    if (!file.is_object() || it == file.end() || !it->is_array()) return false;
    std::vector<Layer> flat;
    for (const json& d : *it) {
        Layer l;
        l.name = l.imageName = jsonGet(d, "image", "");
        if (l.imageName.empty()) continue;
        l.ratioX = num(d, "x", 0);
        l.ratioY = num(d, "y", 0);
        l.autoX = num(d, "drift", 0) * std::abs(l.ratioX);  // as Backdrop3D::loadFile: slow for a far layer
        l.fill = jsonGet(d, "fill", false);
        l.front = jsonGet(d, "front", false);
        flat.push_back(std::move(l));
    }
    if (flat.empty()) return false;
    layers_ = std::move(flat);
    missing_.clear();
    return true;
}

void Backdrop::load(const json& defs, const ResolvedTheme& theme, int widthTiles, int heightTiles,
                    const TileFn& tileAt, const SheetFn& sheet, const ImageFn& imageExists, const LayerFn& layerImage) {
    layers_.clear();
    missing_.clear();
    decorations_.clear();
    tileAt_ = tileAt;  // kept: the ground rule is checked live (shown())
    levelW_ = widthTiles * T;
    levelH_ = heightTiles * T;

    // Layers. Image: Layer<Name>.sprite (frame 0 gives the size, and its Offset shifts the picture: drawLayers).
    // Fallback: the layer loader tries Layer<Name>, then FarBackground<Name> (2019 images without .sprite files).
    // Status: confirmed order (Demo FUN_005bd550 legacy builder).
    // 2019 styles (no GameThemeDefinitions of their own): exactly one image, FarBackground<ThemeName>.png, whole image,
    // no .sprite; style folder, BaseTheme, shared (FUN_00537840 / FUN_00538450). X = -(camX + 2*tick on AirShip) / 3,
    // tiled sideways; Y slides from top-aligned at the level top to bottom-aligned at the lowest camera
    // (FUN_0049a710). All confirmed. No image: no layer.
    if (theme.legacyBackground) {
        const std::string image = "FarBackground" + theme.name;
        if (!imageExists || imageExists(image)) {
            Layer l;
            l.name = theme.name;
            l.imageName = image;
            l.ratioX = 1.0f / 3.0f;
            l.autoX = theme.name == "AirShip" ? -2.0f / 3.0f : 0.0f;
            l.fixedTo = Slide2019;
            layers_.push_back(std::move(l));
        }
    }
    std::stringstream names(theme.legacyBackground ? std::string() : theme.layers);
    for (std::string name; std::getline(names, name, ',');) {
        name = trim(name);
        if (name.empty()) continue;
        Layer l;
        l.name = name;
        if (const json* d = findDef(defs, "BgLayerDefinition", name)) {
            l.ratioX = num(*d, "ScrollRatio", 0.33f);
            l.ratioY = num(*d, "ScrollRatioY", l.ratioX);  // missing key -> same as X (FUN_005bb920)
            if (jsonGet(*d, "UseSameScrollRatioForXY", false)) l.ratioY = l.ratioX;
            l.autoX = num(*d, "AutoScrollH", 0);
            l.autoY = num(*d, "AutoScrollV", 0);
            l.fixedTo = jsonGet(*d, "FixedTo", static_cast<int>(Bottom));
        }
        // FUN_0060ff50: Layer<Name> then FarBackground<Name> in the style folder (slot list {1}), then both in the
        // BaseTheme folder ({5}); not the shared folder. Confirmed. (Shared Resources/Sprite stands in for the SMB
        // style, which keeps its art there: inferred.) FUN_00613c90's generic Overworld / plain steps are not
        // applied here (inferred: castles would get sky layers).
        if (layerImage) {
            // No picture in the style's folders: the original draws nothing for this layer (only the theme colour shows,
            // e.g. SMB Castle / Underground / Underwater). Not drawn, noted for reports.
            if (!layerImage(name, l.sheet, l.imageName)) { missing_.push_back("FarBackground" + name); continue; }
        } else if ((l.sheet = sheet("Layer" + name))) l.imageName = l.sheet->image;
        else l.imageName = "FarBackground" + name;
        layers_.push_back(std::move(l));
    }

    // Ground decorations (FUN_00614eb0). Pattern "Name:XxY,..." in tiles; repeated every 48 tiles (0x300 px).
    decoSheet_ = sheet("Background");
    const json* set = findDef(defs, "BgObjectSetDefinition", theme.background);
    if (const char* cls = theme.backgroundClass >= 0 ? backgroundSetName(theme.backgroundClass) : nullptr) {
        if (!*cls) set = nullptr;  // class 2: no decorations
        else if (const json* own = findDef(defs, "BgObjectSetDefinition", cls)) set = own;  // else the theme's own set stays
    }
    if (!decoSheet_ || !set) return;
    std::stringstream entries(jsonGet(*set, "Patterns", ""));
    for (std::string entry; std::getline(entries, entry, ',');) {
        entry = trim(entry);
        const auto colon = entry.find(':');
        if (colon == std::string::npos) continue;
        const std::string name = trim(entry.substr(0, colon));
        int px = 0, py = 0;
        char sep = 0;
        std::istringstream pos(entry.substr(colon + 1));
        if (!(pos >> px >> sep >> py) || (sep != 'x' && sep != 'X')) continue;

        const json* def = findDef(defs, "BgObjectDefinition", name);
        const int placement = def ? jsonGet(*def, "Placement", 1) : 1;
        const int width = std::max(1, def ? jsonGet(*def, "Width", 1) : 1);
        if (def && jsonGet(*def, "HideIfBgLayerExist", false) && (!layers_.empty() || !missing_.empty())) continue;
        // Y: Ground (1) sits on row levelH-3; other placements count negative Y from that row.
        int ty = py;
        if (placement == 1) ty = heightTiles - 3;
        else if (ty < 0) ty += heightTiles - 3;

        const SpriteAnimation* anim = decoSheet_->animation(name);
        if (!anim) {  // names are case-sensitive in the sheet; try a case-insensitive match
            for (const auto& [key, a] : decoSheet_->animations)
                if (lower(key) == lower(name)) { anim = &a; break; }
        }
        if (!anim || anim->frames.empty()) continue;
        std::string animName;
        for (const auto& [key, a] : decoSheet_->animations)
            if (&a == anim) animName = key;

        for (int base = 0; base < widthTiles; base += 48) {
            const int tx = base + px;
            if (tx >= widthTiles) break;
            // Placement 1: only on top of plain ground, every column under the object (FUN_00614eb0 [C]); checked when
            // drawn, against the tiles as they are then (shown()).
            decorations_.push_back({animName, tx * T + width * 8, ty * T, tx, ty, width, placement == 1});
        }
    }
}

bool Backdrop::shown(const Decoration& d) const {
    if (show_ && !show_(d.tx, d.ty)) return false;
    if (!d.ground) return true;
    if (!tileAt_) return false;
    for (int c = 0; c < d.width; ++c)
        if (tileAt_(d.tx + c, d.ty) != kGroundTile) return false;
    return true;
}

int Backdrop::shownCount() const {
    int n = 0;
    for (const Decoration& d : decorations_) n += shown(d);
    return n;
}

int Backdrop::decorationAt(int px, int py) const {
    if (!decoSheet_) return -1;
    for (size_t i = 0; i < decorations_.size(); ++i) {
        const Decoration& d = decorations_[i];
        if (!shown(d)) continue;
        const SpriteAnimation* a = decoSheet_->animation(d.anim);
        if (!a || a->frames.empty()) continue;
        const int fi = a->frames[0];
        if (fi < 0 || fi >= static_cast<int>(decoSheet_->frames.size())) continue;
        const SpriteFrame& f = decoSheet_->frames[static_cast<size_t>(fi)];
        const int left = d.x - f.ox, top = d.y - f.oy;
        if (px >= left && px < left + f.w && py >= top && py < top + f.h) return static_cast<int>(i);
    }
    return -1;
}

unsigned Backdrop::topColour(const TextureCache& tex, unsigned fallback) const {
    for (const Layer& l : layers_) {  // the first layer with a picture is the back-most one (drawLayers' "sky")
        const std::string path = tex.pathOf(l.imageName);
        if (path.empty()) continue;
        unsigned out = fallback;
        if (SDL_Surface* raw = vfs::loadSurface(path)) {
            if (SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
                SDL_Rect src{0, 0, s->w, s->h};
                if (l.sheet && !l.sheet->frames.empty()) {
                    const SpriteFrame& f = l.sheet->frames.front();
                    src = {f.x, f.y, f.w, f.h};
                }
                src.w = std::min(src.w, s->w - src.x);
                src.h = std::min(src.h, s->h - src.y) / 2;  // the upper half: a tall picture fixed to the bottom shows its middle at the top of the screen
                if (src.x >= 0 && src.y >= 0 && src.w > 0 && src.h > 0 && SDL_LockSurface(s) == 0) {
                    // The band's most common opaque colour: the sky itself (an average let SML1's clouds pull its cream
                    // under the light-sky line). Colours are binned at 5 bits a channel (32768 fixed bins, so an HD gradient
                    // sky costs no more than a 3-colour one) and big pictures are sampled on a grid of at most ~64k pixels.
                    std::vector<uint32_t> counts(1u << 15, 0);
                    const int step = std::max(1, static_cast<int>(std::sqrt(static_cast<double>(src.w) * src.h / 65536.0)));
                    uint64_t n = 0, seen = 0;
                    for (int y = src.y; y < src.y + src.h; y += step) {
                        const auto* row = static_cast<const Uint8*>(s->pixels) + static_cast<size_t>(y) * s->pitch;
                        for (int x = src.x; x < src.x + src.w; x += step) {
                            ++seen;
                            const Uint8* p = row + x * 4;
                            if (p[3] < 128) continue;
                            ++counts[((p[0] >> 3) << 10) | ((p[1] >> 3) << 5) | (p[2] >> 3)];
                            ++n;
                        }
                    }
                    SDL_UnlockSurface(s);
                    // Mostly see-through (hills, a skyline over the clear colour): the clear colour is what the HUD sits on.
                    if (n * 10 >= seen * 6) {
                        uint32_t best = 0;
                        for (unsigned bin = 0; bin < counts.size(); ++bin)
                            if (counts[bin] > best) {
                                best = counts[bin];
                                const unsigned r = ((bin >> 10) & 31) << 3 | 4, g = ((bin >> 5) & 31) << 3 | 4, b = (bin & 31) << 3 | 4;
                                out = (r << 16) | (g << 8) | b;  // the bin's middle colour
                            }
                    }
                }
                SDL_FreeSurface(s);
            }
            SDL_FreeSurface(raw);
        }
        return out;
    }
    return fallback;
}

void Backdrop::drawLayers(SDL_Renderer* r, TextureCache& tex, double camX, double camY, uint64_t tick, uint32_t tint, bool front, double slide) const {
    // Free rendering: the layers are placed from the float camera themselves, so no extra sub-pixel shift.
    const bool free = worldFree();
    double subX = 0, subY = 0;
    worldSubpixel(subX, subY);
    if (free) setWorldSubpixel(0, 0);
    const int W = screenLayout().worldW, H = screenLayout().worldH;
    const double LH = levelH_;
    const double t = static_cast<double>(tick);
    bool sky = true;  // the first layer drawn is the back-most one (the sky)
    for (const Layer& l : layers_) {
        if (l.front != front) continue;
        SDL_Texture* img = tex.get(l.imageName);
        if (!img) continue;
        struct TintReset {
            SDL_Texture* t;
            ~TintReset() { SDL_SetTextureColorMod(t, 255, 255, 255); }
        } tintReset{img};
        SDL_SetTextureColorMod(img, (tint >> 16) & 255, (tint >> 8) & 255, tint & 255);
        // 3DS 3D: a layer's depth from its scroll ratio (fixed sky = farthest, moving with the level = the screen; ours).
        setStereoDepth(static_cast<float>(std::clamp(1.0 - l.ratioX, -0.5, 1.0)));
        SDL_Rect src{0, 0, 0, 0};
        // The frame's Offset: 2.1 draws the layer with the ordinary sprite draw (FUN_006102d0 -> FUN_00610620 ->
        // FUN_005a6590, frame 0 at the computed x / y), which puts the frame's Offset point there: the picture's top-left
        // is (x - ox, y - oy) [C]. The wrap and repeat tests below still use the un-offset x / y, as 2.1's do. SMB
        // LayerClouds (Offset 0 112) sits 112 px higher for it: 2.1 captures show the picture's top at -270, ours was -160.
        double offX = 0, offY = 0;
        if (l.sheet && !l.sheet->frames.empty()) {
            const SpriteFrame& f = l.sheet->frames.front();
            src = {f.x, f.y, f.w, f.h};
            offX = f.ox;
            offY = f.oy;
        } else {
            textureSize(img, &src.w, &src.h);  // the file's size, also for a picture stored smaller (GPU limit, row 41)
        }
        const int w = src.w, h = src.h;
        if (w <= 0 || h <= 0) continue;
        if (l.fill) {  // the sky of a flat 3D world: fixed on the screen
            const SDL_Rect dst{0, 0, W, H};
            drawTexture(r, img, &src, &dst);
            sky = false;
            continue;
        }

        // Horizontal (FUN_006102d0): x = tick*AutoScrollH - camX*ScrollRatio, wrapped into (-w, 0], tiled right.
        double x = t * l.autoX - camX * l.ratioX * slide;
        x = std::fmod(x, static_cast<double>(w));
        if (x > 0) x -= w;

        // Vertical. LH-256 is the lowest camera Y in the original (a 240 screen + 16): camMax is that for the
        // runtime view height (Options > View); with the 416x240 view the formulas are the original's. A level
        // shorter than a taller view sits on the screen bottom (camera Y < 0).
        const double camMax = LH - (H + 16);
        double y;
        if (l.fixedTo == Slide2019) {
            y = camMax <= 0 ? (LH - 16 - camY) - h : (H - h) * (camY / camMax);
        } else if (l.fixedTo == TopAndBottom) {
            // Image top at the screen top with the camera at the level top, bottom at the bottom with the camera
            // at the level bottom. The extra -16 is skipped when a config flag is 1 (flag not identified).
            if (camMax <= 0) y = LH - h - 16 - camY;
            else y = (H - h - 16) + (1.0 - camY / camMax) * std::max(0, h - H);
        } else {
            y = (1.0 - l.ratioY * slide) * (camY - camMax) + (LH - h - camY);
            if (l.fixedTo == BottomRepeat) y += t * l.autoY;
        }

        auto row = [&](double yy0) {
            const double yy = yy0 - offY;
            for (double xx0 = x; xx0 < W; xx0 += w) {
                const double xx = xx0 - offX;
                if (free) {
                    drawTexture(r, img, &src, worldDst(xx, yy, w, h, 0, 0));
                    continue;
                }
                SDL_Rect dst{static_cast<int>(std::floor(xx)), static_cast<int>(std::floor(yy)), w, h};
                drawTexture(r, img, &src, &dst);
            }
        };
        if (l.fixedTo == BottomRepeat) {  // the only mode that tiles vertically
            while (y + h < H) y += h;
            for (double yy = y; yy + h >= 0; yy -= h) row(yy);
        } else {
            row(y);
            // Ours (Anthony, 2026-12-02): a sky picture shorter than a tall view (SMAS at 1080p) left a flat band of
            // the clear colour above it. Its top pixel row is stretched up to the screen top, so the sky continues.
            // It ends exactly where the picture starts: an overlap draws a half-transparent sky twice (a dark seam).
            const double drawnY = y - offY;
            if (sky && drawnY > 0 && rowUniform(tex, l.imageName, src.x, src.y, w)) {
                const SDL_Rect top{src.x, src.y, w, 1};
                for (double xx0 = x; xx0 < W; xx0 += w) {
                    const double xx = xx0 - offX;
                    if (free) {
                        drawTexture(r, img, &top, worldDst(xx, 0, w, drawnY, 0, 0));
                        continue;
                    }
                    SDL_Rect dst{static_cast<int>(std::floor(xx)), 0, w, static_cast<int>(std::floor(drawnY))};
                    drawTexture(r, img, &top, &dst);
                }
            }
            // Ours (Anthony, 2026-12-09, "blue line" in NSMB Autumn): a picture whose bottom ends above the screen bottom
            // left a band of the clear colour under it. FixedTo 0 (top and bottom) puts the bottom at screen H - 16 with the
            // camera at the level bottom (FUN_006102d0 [C]: the -16 is skipped only in stage mode 1), so the lowest 16 px of
            // the view showed the sky colour in every pit; a view taller than the picture showed more. Its bottom pixel row
            // is stretched down to the screen bottom, starting exactly where the picture ends (no double-drawn seam).
            // Only a fully opaque bottom row is stretched: a floating layer (trees, a skyline) with see-through gaps
            // there would streak down the screen. Checked once per picture and rect (bottomRowOpaque).
            const double drawnBottom = y - offY + h;
            if (drawnBottom < H && bottomRowOpaque(tex, l.imageName, src.x, src.y + h - 1, w)) {
                const SDL_Rect bottom{src.x, src.y + h - 1, w, 1};
                for (double xx0 = x; xx0 < W; xx0 += w) {
                    const double xx = xx0 - offX;
                    if (free) {
                        drawTexture(r, img, &bottom, worldDst(xx, drawnBottom, w, H - drawnBottom, 0, 0));
                        continue;
                    }
                    const int top = static_cast<int>(std::floor(y - offY)) + h;
                    SDL_Rect dst{static_cast<int>(std::floor(xx)), top, w, H - top};
                    if (dst.h > 0) drawTexture(r, img, &bottom, &dst);
                }
            }
        }
        sky = false;
    }
    if (free) setWorldSubpixel(subX, subY);
    setStereoDepth(0);
}

void Backdrop::drawDecorations(SDL_Renderer* r, TextureCache& tex, int camX, int camY, uint64_t tick, uint32_t tint) const {
    if (!decoSheet_ || decorations_.empty()) return;
    SDL_Texture* img = tex.get(decoSheet_->image);
    if (!img) return;
    struct TintReset {
        SDL_Texture* t;
        ~TintReset() { SDL_SetTextureColorMod(t, 255, 255, 255); }
    } tintReset{img};
    SDL_SetTextureColorMod(img, (tint >> 16) & 255, (tint >> 8) & 255, tint & 255);
    const int W = screenLayout().worldW, H = screenLayout().worldH;
    for (const Decoration& d : decorations_) {
        if (!shown(d)) continue;  // ground gone / changed under it, turned off or hidden by the level (live)
        const SpriteAnimation* a = decoSheet_->animation(d.anim);
        if (!a || a->frames.empty()) continue;
        // Animated ones (Lava, Water, Poison) step every Delay frames; 8 when unspecified (placed by eye).
        const int delay = a->delay > 0 ? a->delay : 8;
        const int fi = a->frames[static_cast<size_t>(tick / delay) % a->frames.size()];
        if (fi < 0 || fi >= static_cast<int>(decoSheet_->frames.size())) continue;
        const SpriteFrame& f = decoSheet_->frames[fi];
        const WorldDst dst = worldDst(d.x - f.ox, d.y - f.oy, f.w, f.h, camX, camY);
        if (dst.ix > W || dst.ix + dst.iw < 0 || dst.iy > H || dst.iy + dst.ih < 0) continue;
        SDL_Rect src{f.x, f.y, f.w, f.h};
        // Lava stays lit (FUN_00583a80 [C]: a BgLava object is drawn white while the other background objects take the tint).
        const bool lava = d.anim.find("Lava") != std::string::npos;
        if (lava) SDL_SetTextureColorMod(img, 255, 255, 255);
        drawTexture(r, img, &src, dst);
        if (lava) SDL_SetTextureColorMod(img, (tint >> 16) & 255, (tint >> 8) & 255, tint & 255);
    }
}

}  // namespace mvr
