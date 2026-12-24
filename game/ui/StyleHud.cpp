#include "game/ui/StyleHud.h"
#include "game/levels/WorldLabel.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>
#include <SDL.h>
#include <SDL_image.h>
#include "engine/assets/StyleCatalog.h"
#include "engine/assets/Theme.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"

namespace mvr {

namespace fs = std::filesystem;

namespace {

constexpr int kHeadFrame[] = {25, 40, 41, 43, 42};  // Mario, Luigi, Toad, Peach, Unknown (Hud.sprite)
constexpr const char* kName[] = {"MARIO", "LUIGI", "TOAD", "PEACH", "?"};
constexpr int kArrow = 23, kArrowLit = 24, kReserveBox = 27;

// Style folder -> real game. Status: ours (the folder names say which game each pack draws).
struct LookRule {
    const char* style;
    HudLook look;
};
constexpr LookRule kLooks[] = {
    {"SMB", HudLook::SMB},          {"SMB1E", HudLook::SMB},        {"SMBLL", HudLook::SMB},
    {"SMAS", HudLook::SMB},         {"SMASE", HudLook::SMB},        {"SMASv3", HudLook::SMB},
    {"SMBS", HudLook::SMB},         {"SML1", HudLook::SMB},         {"SML1GB", HudLook::SMB},
    {"SMB2", HudLook::SMB2},        {"SMB2E", HudLook::SMB2},       {"SMB2v3", HudLook::SMB2},
    {"SMB3", HudLook::SMB3},        {"SMB3E", HudLook::SMB3},       {"SMB3v3", HudLook::SMB3},
    {"SMA4", HudLook::SMB3},        {"SMW", HudLook::SMW},          {"SMWE", HudLook::SMW},
    {"SMWv3", HudLook::SMW},        {"NSMB", HudLook::NSMB},        {"NSMBR", HudLook::NSMB},
    {"NSMBWii", HudLook::NSMB},     {"NSMBU", HudLook::NSMB},       {"Wonder", HudLook::Wonder},      {"SML2", HudLook::SML2},
    {"SML2v3", HudLook::SML2},      {"SML2Color", HudLook::SML2}, {"SML2DX", HudLook::SML2},   {"YoshiIsland", HudLook::YoshiIsland},
    {"WarioLand", HudLook::WarioLand}, {"WL2", HudLook::WarioLand}, {"SM64", HudLook::SM64},
    {"SMO", HudLook::SMO},
};

unsigned mul(unsigned a, unsigned b) {
    auto ch = [&](int s) { return (((a >> s) & 0xFF) * ((b >> s) & 0xFF) / 255) << s; };
    const unsigned aa = (a >> 24) ? (a >> 24) : 0xFF, ba = (b >> 24) ? (b >> 24) : 0xFF;
    return ((aa * ba / 255) << 24) | ch(16) | ch(8) | ch(0);
}

bool iequalsPrefix(const std::string& name, std::string_view prefix) {
    if (name.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(name[i])) != std::tolower(static_cast<unsigned char>(prefix[i]))) return false;
    return true;
}

// The ink the stage itself is drawn in (A-139, ours): of the theme's Tile<suffix>.png (the first suffix the style has),
// the darker of its two most-used opaque colours. SML1 Overworld: the pale ground (207,154,159) and its dark maroon
// edge (93,42,54) -> maroon, where gameBoyInk's first-found picture (FarBackgroundAirShip) gave navy. 0 = none found.
unsigned themeInkScan(const std::string& dir, const std::vector<std::string>& tileSuffixes) {
    for (const std::string& suffix : tileSuffixes) {
        if (suffix.empty()) continue;
        const fs::path p = fs::path(dir) / ("Tile" + suffix + ".png");
        if (!vfs::exists(p)) continue;
        SDL_Surface* raw = vfs::loadSurface(p);  // through the pack: on 3DS the sheet is only in MultiverseRevival.pak
        if (!raw) continue;
        SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_FreeSurface(raw);
        if (!s) continue;
        std::unordered_map<unsigned, int> count;
        SDL_LockSurface(s);
        for (int y = 0; y < s->h; ++y) {
            const auto* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
            for (int x = 0; x < s->w; ++x)
                if ((row[x] >> 24) >= 0x80) ++count[row[x] & 0xFFFFFF];
        }
        SDL_UnlockSurface(s);
        SDL_FreeSurface(s);
        if (count.size() < 2) return 0;
        std::vector<std::pair<int, unsigned>> byUse;
        for (const auto& [c, n] : count) byUse.emplace_back(n, c);
        std::partial_sort(byUse.begin(), byUse.begin() + 2, byUse.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        auto lum = [](unsigned c) { return ((c >> 16) & 0xFF) * 3 + ((c >> 8) & 0xFF) * 6 + (c & 0xFF); };
        const unsigned a = byUse[0].second, b = byUse[1].second;
        return 0xFF000000u | (lum(a) <= lum(b) ? a : b);
    }
    return 0;
}

// Darkest colour of a 2-4 colour (Game Boy) picture in `dir`, or 0 when the style's art is not that kind.
// Looks at the style's tile and background pictures (ours).
unsigned gameBoyInkScan(const std::string& dir) {
    for (const vfs::Entry& e : vfs::list(dir)) {  // pack and disk (3DS: the pack only)
        if (e.is_directory()) continue;
        const std::string n = e.path().filename().string();
        if (e.path().extension() != ".png" || !(iequalsPrefix(n, "Tile") || iequalsPrefix(n, "FarBackground"))) continue;
        SDL_Surface* raw = vfs::loadSurface(e.path());
        if (!raw) continue;
        SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_FreeSurface(raw);
        if (!s) continue;
        std::vector<unsigned> colours;
        bool few = true;
        SDL_LockSurface(s);
        for (int y = 0; y < s->h && few; ++y) {
            const auto* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
            for (int x = 0; x < s->w; ++x) {
                if ((row[x] >> 24) < 0x80) continue;
                const unsigned c = row[x] & 0xFFFFFF;
                if (std::find(colours.begin(), colours.end(), c) == colours.end()) {
                    colours.push_back(c);
                    if (colours.size() > 4) { few = false; break; }
                }
            }
        }
        SDL_UnlockSurface(s);
        SDL_FreeSurface(s);
        if (!few || colours.size() < 2) return 0;
        auto lum = [](unsigned c) { return ((c >> 16) & 0xFF) * 3 + ((c >> 8) & 0xFF) * 6 + (c & 0xFF); };
        return 0xFF000000u | *std::min_element(colours.begin(), colours.end(), [&](unsigned a, unsigned b) { return lum(a) < lum(b); });
    }
    return 0;
}

// Both scans read every pixel of a sheet: once per style folder (and suffix list) is enough, not on every stage load.
unsigned gameBoyInk(const std::string& dir) {
    static std::map<std::string, unsigned> cache;
    const auto it = cache.find(dir);
    if (it != cache.end()) return it->second;
    return cache[dir] = gameBoyInkScan(dir);
}
unsigned themeInk(const std::string& dir, const std::vector<std::string>& tileSuffixes) {
    static std::map<std::string, unsigned> cache;
    std::string key = dir;
    for (const std::string& s : tileSuffixes) key += '|' + s;
    const auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    return cache[key] = themeInkScan(dir, tileSuffixes);
}

// Switches the global outline to what this HUD wants for the length of one draw call, then puts it back.
struct TreatmentScope {
    bool savedOutline;
    HudTreatment saved, savedLetters;
    static bool hasOutline(HudTreatment t) { return t == HudTreatment::Outline || t == HudTreatment::OutlineShadow; }
    TreatmentScope(HudTreatment pictures, HudTreatment letters)
        : savedOutline(BitmapFont::outlineEnabled()), saved(Hud::treatment()), savedLetters(Hud::letterTreatment()) {
        BitmapFont::setOutlineEnabled(hasOutline(pictures) || hasOutline(letters));  // both the font and the picture outline read this flag
        Hud::setTreatment(pictures);
        Hud::setLetterTreatment(letters);
    }
    ~TreatmentScope() {
        BitmapFont::setOutlineEnabled(savedOutline);
        Hud::setTreatment(saved);
        Hud::setLetterTreatment(savedLetters);
    }
};

}  // namespace

// ONE text treatment per game (ours [guess]: chosen by eye from how each real game draws its HUD; Anthony checks the table in
// docs/hud_by_style.md). A style's ThemeSettings "MvrHudText" overrides it.
HudTreatment StyleHud::treatmentFor(HudLook look) {
    switch (look) {
    case HudLook::SMB: case HudLook::SMB2: case HudLook::SMB3: case HudLook::WarioLand:
        return HudTreatment::None;           // flat white (SMB1 / SMB2 / SMB3 / Game Boy)
    case HudLook::SML2: return HudTreatment::Outline;  // white art over big white clouds (SML2DX): the soft shadow was too faint, a black outline keeps it readable
    case HudLook::SMW: case HudLook::YoshiIsland: case HudLook::SM64:
        return HudTreatment::Outline;        // black outline
    case HudLook::NSMB: return HudTreatment::OutlineShadow;
    case HudLook::SMO: return HudTreatment::Shadow;
    case HudLook::Wonder: return HudTreatment::None;  // its icons and digits carry their own dark rim
    default: return HudTreatment::Outline;   // Multiverse fan styles keep the original look
    }
}

const char* StyleHud::treatmentName(HudTreatment t) {
    switch (t) {
    case HudTreatment::None: return "None";
    case HudTreatment::Shadow: return "Shadow";
    case HudTreatment::OutlineShadow: return "OutlineShadow";
    default: return "Outline";
    }
}

bool StyleHud::standardLayout(const SpriteSheet& sheet) {
    if (sheet.frames.size() < 28) return false;  // digits 0-9 ... reserve box 27
    int minW = 1 << 20, maxW = 0;
    for (int i = 0; i < 10; ++i) {
        const int w = static_cast<int>(sheet.frames[static_cast<size_t>(i)].w), h = static_cast<int>(sheet.frames[static_cast<size_t>(i)].h);
        if (w < 3 || h < 3 || w > 24 || h > 24) return false;
        minW = std::min(minW, w);
        maxW = std::max(maxW, w);
    }
    const SpriteFrame& box = sheet.frames[27];
    return maxW - minW <= 8 && box.w >= 16 && box.h >= 8;  // ten digits of about one size (official sheets differ by up to 4 px), a box-sized frame 27
}

bool StyleHud::sheetHasOutline(const std::string& pngPath, const SpriteSheet& sheet, unsigned* edgeArgb) {
    std::map<Uint32, long> darkColours;  // dark edge colours, counted (for edgeArgb)
    SDL_Surface* raw = vfs::loadSurface(pngPath);  // through the pack (3DS keeps the sheets in MultiverseRevival.pak)
    if (!raw) return false;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(raw);
    if (!s) return false;
    long edge = 0, dark = 0;
    SDL_LockSurface(s);
    auto px = [&](int x, int y) { return reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch)[x]; };
    for (int idx : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 25}) {
        if (idx >= static_cast<int>(sheet.frames.size())) continue;
        const SpriteFrame& f = sheet.frames[static_cast<size_t>(idx)];
        auto solid = [&](int x, int y) {  // inside the frame and opaque
            return x >= f.x && y >= f.y && x < f.x + f.w && y < f.y + f.h && x >= 0 && y >= 0 && x < s->w && y < s->h && (px(x, y) >> 24) >= 0x80;
        };
        for (int y = f.y; y < f.y + f.h && y < s->h; ++y)
            for (int x = f.x; x < f.x + f.w && x < s->w; ++x) {
                if (!solid(x, y)) continue;
                if (solid(x - 1, y) && solid(x + 1, y) && solid(x, y - 1) && solid(x, y + 1)) continue;  // not an edge pixel
                const Uint32 c = px(x, y);
                ++edge;
                if (((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF) < 0x120) { ++dark; ++darkColours[c | 0xFF000000u]; }
            }
    }
    SDL_UnlockSurface(s);
    SDL_FreeSurface(s);
    if (edgeArgb) {
        *edgeArgb = 0xFF000000u;
        long best = 0;
        for (const auto& [c, n] : darkColours) if (n > best) { best = n; *edgeArgb = c; }
    }
    return edge >= 20 && dark * 10 >= edge * 6;
}

HudTreatment StyleHud::treatmentFor(bool multiverseMode) const {
    if (outlineMode_ == 1) return HudTreatment::Outline;   // Options > Text outline: On
    if (needsOutline(multiverseMode)) return lightSkyTreatment(multiverseMode);  // white art on a light sky (also with Text outline Off, the default)
    if (outlineMode_ == 2) return HudTreatment::None;      // Off
    if (gameBoy_ && styleOutline_ < 0) return HudTreatment::None;  // Game Boy ink: no outline, no shadow
    if (styleOutline_ >= 0) return static_cast<HudTreatment>(styleOutline_);  // the style's own setting (MvrHudText)
    if (baked_) return HudTreatment::None;                 // its art already has an outline: not a second one
    return multiverseMode ? HudTreatment::Outline : treatmentFor(look_);
}

// The letters (MARIO, WORLD, TIME...) always come from the shared font, which has no baked outline: when the style's picture
// sheet carries its own outline (pictures get nothing added), the letters still get the game's treatment, or a soft shadow when
// that is None, so they never sit bare on a white cloud (SMAS). An explicit choice (Options, MvrHudText) applies to both.
HudTreatment StyleHud::letterTreatment(bool multiverseMode) const {
    const HudTreatment pictures = treatmentFor(multiverseMode);
    if (needsOutline(multiverseMode)) return lightSkyTreatment(multiverseMode);
    if (outlineMode_ != 0 || styleOutline_ >= 0 || !baked_) return pictures;
    if (colouredOutline()) return HudTreatment::Outline;  // words outlined in the digits' own colour (letterOutline_, row 160)
    const HudTreatment game = multiverseMode ? HudTreatment::Outline : treatmentFor(look_);
    return game == HudTreatment::None ? HudTreatment::Shadow : game;
}

HudLook StyleHud::lookFor(std::string_view style) {
    for (const LookRule& r : kLooks)
        if (style == r.style) return r.look;
    return HudLook::Multiverse;
}

const char* StyleHud::lookName(HudLook look) {
    switch (look) {
    case HudLook::SMB: return "SMB";
    case HudLook::SMB2: return "SMB2";
    case HudLook::SMB3: return "SMB3 status bar";
    case HudLook::SMW: return "SMW";
    case HudLook::NSMB: return "New SMB";
    case HudLook::SML2: return "SML2";
    case HudLook::YoshiIsland: return "Yoshi's Island";
    case HudLook::WarioLand: return "Wario Land";
    case HudLook::SM64: return "SM64";
    case HudLook::SMO: return "Odyssey";
    case HudLook::Wonder: return "Wonder";
    default: return "Multiverse";
    }
}

void StyleHud::forgetTextures() {
    if (ownTex_) ownTex_->forgetTextures();
}

void StyleHud::configure(SDL_Renderer* r, const std::vector<std::string>& roots, const std::string& style,
                         const std::vector<std::string>& hudSuffixes, const std::vector<std::string>& tileSuffixes) {
    own_.reset();
    ownTex_.reset();
    baked_ = false;
    letterOutline_ = BitmapFont::kOutlineArgb;
    hd_ = false;
    hdSetting_ = -1;
    styleOutline_ = -1;
    style_ = style;
    sheetDir_.clear();
    image_ = "Hud";
    look_ = lookFor(style);
    pitch_ = Hud::kPitch;
    tint_ = 0xFFFFFFFF;
    gameBoy_ = false;

    // BaseTheme from the newest folder that has the style; HUDTextWidth from the newest one that sets it (the v7.25
    // packs leave it out).
    std::string base;
    bool haveBase = false, havePitch = false, haveOutline = false;
    for (const fs::path& gameDir : StyleCatalog::styleFolders(roots, style)) {
        ThemeSettings settings;
        settings.load(gameDir.string());
        const nlohmann::json& j = settings.raw();
        if (!j.is_object()) continue;
        if (!haveBase) { base = settings.rawValue("BaseTheme", std::string()); haveBase = true; }  // a non-string: none (A-86)
        if (auto it = j.find("HUDTextWidth"); !havePitch && it != j.end() && it->is_number()) {
            pitch_ = std::clamp(it->get<int>(), 4, 16);
            havePitch = true;
        }
        if (auto it = j.find("MvrHdUi"); hdSetting_ < 0 && it != j.end() && it->is_boolean()) hdSetting_ = it->get<bool>() ? 1 : 0;  // per-style HD flag (ours)
        if (auto it = j.find("MvrHudText"); !haveOutline && it != j.end() && it->is_string()) {  // per-style override (ours)
            const std::string n = it->get<std::string>();
            for (HudTreatment t : {HudTreatment::None, HudTreatment::Shadow, HudTreatment::Outline, HudTreatment::OutlineShadow})
                if (n == treatmentName(t)) styleOutline_ = static_cast<int>(t);
            haveOutline = styleOutline_ >= 0;
        }
        if (havePitch && haveOutline) break;
    }

    // The style's own sheet, then a same-game BaseTheme's; never another game's.
    std::vector<std::string> sheetStyles{style};
    if (!base.empty() && base != style && lookFor(base) == look_ && look_ != HudLook::Multiverse) sheetStyles.push_back(base);
    std::string firstStyleDir;
    for (const std::string& st : sheetStyles)
        for (const fs::path& folder : StyleCatalog::styleFolders(roots, st)) {
            const fs::path dir = folder / "Sprite";
            if (firstStyleDir.empty() && st == style && vfs::exists(dir)) firstStyleDir = dir.string();
            if (sheetDir_.empty() && vfs::exists(dir / "Hud.sprite")) sheetDir_ = dir.string();
        }

    if (!sheetDir_.empty()) {
        try {
            SpriteSheet sheet = loadSprite(sheetDir_, "Hud");
            for (const std::string& suffix : hudSuffixes)
                if (!suffix.empty() && vfs::exists(fs::path(sheetDir_) / ("Hud" + suffix + ".png"))) {
                    image_ = "Hud" + suffix;
                    break;
                }
            sheet.image = image_;
            // A pack's Hud.sprite must have the standard layout (frames 0-9 are the digits, frame 27 the reserve box, 28+ frames);
            // otherwise its pictures would land on the wrong numbers, so the shared sheet is used (ours).
            if (!standardLayout(sheet)) {
                SDL_Log("StyleHud: %s/Hud.sprite is not the standard HUD layout (%zu frames): using the shared HUD", sheetDir_.c_str(), sheet.frames.size());
                sheet.frames.clear();
            }
            if (!sheet.frames.empty()) {
                own_ = std::make_unique<Hud>(std::move(sheet), BitmapFont::fixedGrid());
                own_->setPitch(pitch_);
                unsigned edge = BitmapFont::kOutlineArgb;
                baked_ = sheetHasOutline((fs::path(sheetDir_) / (image_ + ".png")).string(), own_->sheet(), &edge);
                // The words take the digits' outline colour (row 160: SMAS's navy 1,0,111) only when it is a real colour
                // (channels 0x30 or more apart: not the dark greys of SMB3 / SMW / SML2 / Wonder) and the style's game look
                // leaves its words bare (the flat SMB family). Every other style's text stays exactly as it was (MarioInKA's
                // red-outlined digits keep their black-outlined words).
                const unsigned er = (edge >> 16) & 0xFFu, eg = (edge >> 8) & 0xFFu, eb = edge & 0xFFu;
                if (baked_ && treatmentFor(look_) == HudTreatment::None && std::max({er, eg, eb}) - std::min({er, eg, eb}) >= 0x30u)
                    letterOutline_ = edge;
                own_->setBakedOutline(baked_);
                own_->setFallback(shared_, sharedTex_);
                std::vector<std::string> dirs{sheetDir_};
                for (const auto& root : roots) {
                    const fs::path shared = fs::path(root) / "Resources" / "Sprite";
                    if (vfs::exists(shared)) dirs.push_back(shared.string());  // Font.png for letters
                }
                ownTex_ = std::make_unique<TextureCache>(r);
                ownTex_->setSearchPaths(dirs);
                // HD style (hd-ui-art): the style's own HUD sheet has an @2x partner (NSMBU, NSMBWii...), or its ThemeSettings say
                // "MvrHdUi": true. Pixel-art styles ship none and stay crisp nearest.
                hd_ = hdSetting_ >= 0 ? hdSetting_ == 1 : vfs::exists(fs::path(sheetDir_) / (image_ + "@2x.png"));
                if (hd_) { ownTex_->setHd(true); own_->setHd(true); }
            }
        } catch (const std::exception& e) {
            SDL_Log("StyleHud: %s/Hud.sprite: %s", sheetDir_.c_str(), e.what());
            own_.reset();
        }
        if (!own_) sheetDir_.clear();
    }
    if (!firstStyleDir.empty())
        if (const unsigned ink = gameBoyInk(firstStyleDir)) {
            gameBoy_ = own_ && style.rfind("Gameboy", 0) == 0;  // a Game Boy pack's own dark sheet
            if (!own_) {  // the shared white HUD in the style's ink; a pack's own sheet keeps its colours
                const unsigned stage = themeInk(firstStyleDir, tileSuffixes);  // the ink this theme's stage is drawn in
                tint_ = stage ? stage : ink;
            }
        }
}

void StyleHud::piece(SDL_Renderer* r, int frame, int x, int y, unsigned argb) const {
    // A tall or high-anchored picture (HD heads, big icons) is moved down / right so none of it is cut by the screen edge
    // (the HUD canvas is already inside the safe area). Ours.
    const Hud* h = &hud();
    if (frame >= static_cast<int>(h->sheet().frames.size()) && shared_) h = shared_;
    if (frame >= 0 && frame < static_cast<int>(h->sheet().frames.size())) {
        const SpriteFrame& f = h->sheet().frames[static_cast<size_t>(frame)];
        const int top = y - static_cast<int>(f.oy), left = x - static_cast<int>(f.ox);
        if (top < 2) y += 2 - top;
        if (left < 2) x += 2 - left;
    }
    hud().frame(r, tex(), frame, x, y, mul(argb, tint_));
}

bool StyleHud::reserveBoxCenter(Mode mode, int screenW, int& cx, int& cy, int* bottom) const {
    if (!shared_) return false;
    const bool multiverse = mode == Mode::Multiverse || look_ == HudLook::Multiverse;
    if (!multiverse && look_ == HudLook::Wonder) {  // the stock circle, under the lives; it leaves the top centre free (*bottom untouched)
        const ScreenLayout& ws = screenLayout();
        const int left = ws.uiW == screenW ? ws.hudInsetX() : 0;
        cx = left + std::max(10, 18 - ws.hudInsetX()) + 3;
        cy = (left ? ws.hudInsetY() : 0) + std::max(10, 18 - ws.hudInsetY()) + 44;
        return true;
    }
    if (!multiverse && look_ != HudLook::SMW) return false;  // only these two draw the box (draw / drawSMW)
    // The same safe-area inset as draw() / Hud::draw.
    const ScreenLayout& sl = screenLayout();
    const int ix = sl.uiW == screenW ? sl.hudInsetX() : 0, iy = ix ? sl.hudInsetY() : 0;
    const int w = screenW - 2 * ix;
    // The frame Hud::frame draws: this sheet's, else the shared one.
    const Hud* h = &hud();
    if (kReserveBox >= static_cast<int>(h->sheet().frames.size())) h = shared_;
    if (kReserveBox >= static_cast<int>(h->sheet().frames.size())) return false;
    const SpriteFrame& f = h->sheet().frames[static_cast<size_t>(kReserveBox)];
    int x = w / 2, y = multiverse ? 40 : 36;  // Hud::drawModern (W/2, 40) / drawSMW (W/2, 36)
    if (!multiverse) {  // piece()'s keep-off-the-edge shift
        const int top = y - static_cast<int>(f.oy), left = x - static_cast<int>(f.ox);
        if (top < 2) y += 2 - top;
        if (left < 2) x += 2 - left;
    }
    frameCenter(f, x, y, cx, cy);
    cx += ix;
    cy += iy;
    if (bottom) *bottom = cy + (f.h + 1) / 2;
    return true;
}

int StyleHud::pieceW(int frame) const {
    const Hud* h = &hud();
    if (frame >= static_cast<int>(h->sheet().frames.size()) && shared_) h = shared_;
    return frame >= 0 && frame < static_cast<int>(h->sheet().frames.size()) ? h->sheet().frames[static_cast<size_t>(frame)].w : 0;
}

void StyleHud::nums(SDL_Renderer* r, std::string_view s, int x, int y, int tick, unsigned argb) const {
    hud().text(r, tex(), s, x, y, tick, mul(argb, tint_), pitch_, letterOutline_);  // same outline as label()
}

void StyleHud::label(SDL_Renderer* r, std::string_view s, int x, int y) const {
    Hud::letters(r, hud().font(), tex(), s, x, y, tint_, letterOutline_);
}

void StyleHud::bar(SDL_Renderer* r, int x, int y, int w, int h, unsigned argb) const {
    SDL_BlendMode old;
    SDL_GetRenderDrawBlendMode(r, &old);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
    const SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
    SDL_SetRenderDrawBlendMode(r, old);
}

void StyleHud::lives(SDL_Renderer* r, const HudValues& v, int x, int y, int tick, int width) const {
    piece(r, kHeadFrame[std::clamp(static_cast<int>(v.character), 0, 4)], x + 6, y + 8);  // heads anchor bottom-centre
    nums(r, "*" + Hud::digits(v.lives, width), x + 6 + pitch_, y, tick);
}

void StyleHud::coins(SDL_Renderer* r, const HudValues& v, int x, int y, int tick, int width) const {
    nums(r, "$*" + Hud::digits(v.coins, width), x, y, tick);
}

void StyleHud::time(SDL_Renderer* r, const HudValues& v, int xRight, int y, int tick, bool clock) const {
    const std::string t = std::string(clock ? "\x0F" : "") + (v.time < 0 || v.time > 999 ? std::string("---") : Hud::digits(v.time, 3));
    nums(r, t, xRight - static_cast<int>(t.size()) * pitch_, y, tick);
}

void StyleHud::drawHearts(SDL_Renderer* r, const HudValues& v, int x, int y) const {
    for (int i = 0; i < v.hpSlots; ++i) {
        const int f = i < v.hp ? 34 : i < v.hpMax ? 35 : 36;
        piece(r, f, x, y);
        x += std::max(8, pieceW(f) + 1);
    }
}

void StyleHud::draw(SDL_Renderer* r, const HudValues& v, int tick, Mode mode, int screenW) const {
    if (!shared_ || !sharedTex_) return;
    // Auto (0): the style decides; Game Boy tinted SML1 styles count as retro. On / Off (1 / 2) are the player's choice.
    // Mode::Multiverse draws the original layout, so Auto keeps its outline there.
    const TreatmentScope outline(treatmentFor(mode == Mode::Multiverse), letterTreatment(mode == Mode::Multiverse));
    if (mode == Mode::Multiverse || look_ == HudLook::Multiverse) {
        // The original arrangement, in the style's own art (what the original game draws). A-139 dark look: in the style's
        // Game Boy ink on a light sky.
        const unsigned savedInk = Hud::ink();
        if (darkInk(true)) Hud::setInk(tint_);
        hud().draw(r, tex(), v, tick, style_ == "SMEW" ? Hud::Layout::SharedHearts : Hud::Layout::Modern, screenW);
        Hud::setInk(savedInk);
        return;
    }
    // Same safe area as Hud::draw.
    const ScreenLayout& sl = screenLayout();
    const int ix = sl.uiW == screenW ? sl.hudInsetX() : 0, iy = ix ? sl.hudInsetY() : 0;
    if (look_ == HudLook::SMB3) {
        // Bug #114: the black bar runs the full canvas width and down to the window's bottom edge (outside the safe inset),
        // so no level shows beside or under it at any aspect ratio. The panel and cards stay inside the safe area.
        const int canvasH = sl.uiW == screenW ? sl.uiH : Hud::kScreenH;
        const int top = canvasH - iy - kBottomBarH;
        bar(r, 0, top, screenW, canvasH - top, 0xFF000000);
    }
    SDL_Rect old{};
    if (ix) {
        SDL_RenderGetViewport(r, &old);
        const SDL_Rect safe{old.x + ix, old.y + iy, screenW - 2 * ix, sl.uiH - 2 * iy};
        SDL_RenderSetViewport(r, &safe);
    }
    const int w = screenW - 2 * ix, h = (sl.uiW == screenW ? sl.uiH : Hud::kScreenH) - 2 * iy;
    switch (look_) {
    case HudLook::SMB: drawSMB(r, v, tick, w); break;
    case HudLook::SMB2: drawSMB2(r, v, tick, w); break;
    case HudLook::SMB3: drawSMB3(r, v, tick, w, h); break;
    case HudLook::SMW: drawSMW(r, v, tick, w); break;
    case HudLook::NSMB: drawNSMB(r, v, tick, w); break;
    case HudLook::SML2: drawSML2(r, v, tick, w); break;
    case HudLook::YoshiIsland: drawYoshi(r, v, tick, w); break;
    case HudLook::WarioLand: drawWario(r, v, tick, w); break;
    case HudLook::SM64: drawSM64(r, v, tick, w); break;
    case HudLook::SMO: drawSMO(r, v, tick, w); break;
    case HudLook::Wonder: drawWonder(r, v, w); break;
    default: break;
    }
    if (ix) SDL_RenderSetViewport(r, &old);
}

bool StyleHud::hasOwnBanner(Hud::Banner b) const {
    if (!own_) return false;
    const auto& frames = own_->sheet().frames;
    const size_t i = static_cast<size_t>(b);
    return i < frames.size() && frames[i].w > 0 && frames[i].h > 0;
}

const char* StyleHud::bannerText(Hud::Banner b) {
    switch (b) {
        case Hud::Banner::GameOver: return "GAME OVER";
        case Hud::Banner::TimeUp: return "TIME UP";
        case Hud::Banner::StageClear: return "COURSE CLEAR!";
        case Hud::Banner::HurryUp: return "HURRY UP!";
    }
    return "";
}

void StyleHud::drawBanner(SDL_Renderer* r, Hud::Banner b, int cx, int cy) const {
    // SMB1-look games (and SML1) write nothing when a stage is cleared; the others keep the line.
    if (b == Hud::Banner::StageClear && !showsClearBanner(style_)) return;
    if (!shared_ || !sharedTex_) return;
    if (!hasOwnBanner(b)) {  // no picture of its own: the style's own letters, big (kit::headline)
        // (cx, cy) are UI units under the UI pass's render scale; the kit canvas has its own scale.
        const float uiScale = static_cast<float>(screenLayout().uiScale);
        const kit::Canvas cv = kit::begin(r);
        const float k = uiScale / cv.scale;  // UI units -> kit units
        kit::headline(r, bannerText(b), cx * k, cy * k, 14.0f * k, cv.w - 16);
        kit::end(r);
        return;
    }
    // A banner picture has no outline of its own even when the digits do (baked_ looks at the digits and head).
    const TreatmentScope outline(needsOutline() ? lightSkyTreatment(false) : treatmentFor(false),
                                 needsOutline() ? lightSkyTreatment(false) : letterTreatment(false));
    hud().drawBanner(r, tex(), b, cx, cy);
}

// --- Per game arrangements (ours: placed by eye from the real games, built from the style's own pieces) ---

// SMB / Lost Levels / All-Stars / SML1: one row of labels over values, no lives on screen.
// Positions are the original Multiverse classic HUD's (FUN_00480030, confirmed); the pieces are the style's.
void StyleHud::drawSMB(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    const int c = std::clamp(static_cast<int>(v.character), 0, 4);
    label(r, kName[c], 22, 14);
    nums(r, Hud::digits(v.score, 6), 22, 24, tick);
    coins(r, v, 88, 24, tick, 2);
    label(r, "WORLD", w - 112, 14);
    if (!v.worldName.empty()) {  // N-29: Demo 2.1's layout (FUN_005b1be0): " %s", "&%s" (half a space), 5+ on two lines
        const worldlabel::Lines l = worldlabel::layout21(v.worldName);
        label(r, Hud::fit(l.top, 6), w - 112 + l.indentHalves * pitch_ / 2, 24);
        if (!l.bottom.empty()) label(r, Hud::fit(l.bottom, 6), w - 112, 34);  // slot ends at TIME
    }
    label(r, "TIME", w - 56, 14);
    if (v.time >= 0 && v.time <= 999) time(r, v, w - 56 + 4 * pitch_, 24, tick, false);
    if (v.hpSlots > 0) drawHearts(r, v, 22, 44);
}

// SMB2 (USA): the life meter stands on the left; lives and time small at the top. No score on screen.
void StyleHud::drawSMB2(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    lives(r, v, 16, 12, tick, 2);
    coins(r, v, 16 + 6 + 4 * pitch_ + 8, 12, tick, 2);
    time(r, v, w - 16, 12, tick, true);
    for (int i = 0; i < v.hpSlots; ++i) {  // one heart per slot, top to bottom
        const int f = i < v.hp ? 34 : i < v.hpMax ? 35 : 36;
        piece(r, f, 20, 40 + i * 14);
    }
}

// SMB3 / SMA4: the black status bar along the bottom: WORLD, P-meter, coins / lives, score, time, and three
// item-card boxes (the style's reserve box picture). The full-width black bar itself is drawn by draw() (bug #114); the
// panel and the three cards are one group centred on it, like the real game's.
void StyleHud::drawSMB3(SDL_Renderer* r, const HudValues& v, int tick, int w, int h) const {
    constexpr int kBarH = kBottomBarH, kGap = 10, kStep = 30;
    const int top = h - kBarH;
    const int cardW = std::max(pieceW(kReserveBox), 1);
    const int cardsW = 2 * kStep + cardW;
    const int pw = std::clamp(w - 8 - 4 - kGap - cardsW, 60, 196);
    const int groupW = pw + 4 + kGap + cardsW;
    const int px = std::max(2, (w - groupW) / 2) + 2;
    bar(r, px - 2, top + 3, pw + 4, kBarH - 6, 0xFFFFFFFF);  // the panel's white rim
    bar(r, px - 1, top + 4, pw + 2, kBarH - 8, 0xFF000000);
    const int row1 = top + 8, row2 = top + 18;
    // Row 1, left to right like the real bar: WORLD, the world's name, the P-meter; the coins at the right end. #118 (Anthony: the
    // name ran into the meter, "WORLD Le▷▷▷"): each part gets its measured slot and never overlaps the next at any width. The
    // name is cut to what fits ("..") between WORLD and the meter (or the coins, with Options > Run speed meter Off: the
    // meter is hidden, pMeter < 0, and the name gets its room). Too narrow for all: the name goes first, then the WORLD word.
    const BitmapFont& font = hud().font();
    const int coinX = px + pw - 3 * pitch_ - 2, limit = coinX - 4;
    const bool meter = v.pMeter >= 0;
    const int meterW = 6 * 9 + 2 + std::max(font.textWidth("P"), 6);  // six arrows on a 9 px step, then the "P"
    const int worldW = font.textWidth("WORLD"), gap = 4;
    int x = px + 2;
    const bool meterFits = !meter || limit - x >= meterW;
    const bool wordFits = limit - x >= worldW + (meter && meterFits ? gap + meterW : 0);
    if (wordFits) {
        label(r, "WORLD", x, row1);
        x += worldW + gap;
    }
    if (!v.worldName.empty() && wordFits) {
        const std::string& name = v.worldName;  // the level's world (LevelViewer::hudWorldName, N-29), on one line in this bar
        const int room = limit - x - (meter && meterFits ? meterW + gap : 0);
        std::string shown;
        for (int n = static_cast<int>(name.size()); n > 0; --n) {
            shown = Hud::fit(name, n);
            if (shown.size() > 2 && shown.compare(shown.size() - 2, 2, "..") == 0 && n < 4) { shown.clear(); continue; }  // "L.." reads as noise
            if (font.textWidth(shown) <= room) break;
            shown.clear();
        }
        if (!shown.empty()) {
            label(r, shown, x, row1);
            x += font.textWidth(shown) + gap;
        }
    }
    if (meter && meterFits) {
        // The real bar's place when the name is short, after the name when it is longer; never into the coins.
        const int mx = std::max(x, std::min(px + 62, limit - meterW));
        const int lit = std::min(6, v.pMeter / 10);
        for (int i = 0; i < 6; ++i) piece(r, i < lit ? kArrowLit : kArrow, mx + i * 9, row1, i < lit ? 0xFFFFFFFF : 0x80FFFFFF);
        label(r, "P", mx + 6 * 9 + 2, row1);
    }
    nums(r, "$" + Hud::digits(v.coins, 2), coinX, row1, tick);
    label(r, std::string(1, kName[std::clamp(static_cast<int>(v.character), 0, 4)][0]), px + 2, row2);
    nums(r, "*" + Hud::digits(v.lives, 2), px + 10, row2, tick);
    // The score only where it clears the clock (#118: a very narrow window).
    if (px + 40 + 7 * pitch_ + 4 <= px + pw - 2 - 4 * pitch_) nums(r, Hud::digits(v.score, 7), px + 40, row2, tick);
    time(r, v, px + pw - 2, row2, tick, true);
    const int card0 = px + pw + 2 + kGap + cardW / 2;  // card anchors are their centres (bottom-centre, like the shared box)
    for (int i = 0; i < 3; ++i) piece(r, kReserveBox, card0 + i * kStep, top + kBarH - 3);
    if (v.hpSlots > 0) drawHearts(r, v, 16, 14);
}

// SMW: name and lives top-left, the item box in the middle, TIME beside it, coins and score at the right.
void StyleHud::drawSMW(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    const int c = std::clamp(static_cast<int>(v.character), 0, 4);
    label(r, kName[c], 24, 10);
    nums(r, "*" + Hud::digits(v.lives, 2), 32, 20, tick);
    piece(r, kReserveBox, w / 2, 36);  // SMW always shows the box
    label(r, "TIME", w / 2 + 28, 10);
    time(r, v, w / 2 + 28 + 4 * 8, 20, tick, false);
    coins(r, v, w - 16 - 4 * pitch_, 10, tick, 2);
    nums(r, Hud::digits(v.score, 7), w - 16 - 7 * pitch_, 20, tick);
    if (v.hpSlots > 0) drawHearts(r, v, 24, 44);  // below the lives row (y=20..28); y=34 overlapped it (Beta 5.1, row 38)
}

// New Super Mario Bros. family: head x lives and coins at the top-left, score and clock + time at the top-right,
// the collectible bar (star coins) in the middle.
void StyleHud::drawNSMB(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    lives(r, v, 16, 12, tick, 2);
    coins(r, v, 16, 28, tick, 3);
    nums(r, Hud::digits(v.score, 8), w - 16 - 8 * pitch_, 12, tick);
    time(r, v, w - 16, 28, tick, true);
    if (v.collectMax > 0 && v.collectMax < 7) {
        const int n = std::clamp(v.collected, 0, v.collectMax);
        const std::string s = "{" + std::string(static_cast<size_t>(n), '+') + std::string(static_cast<size_t>(v.collectMax - n), '=') + "}";
        nums(r, s, w / 2 - static_cast<int>(s.size()) * pitch_ / 2, 12, tick);
    }
    if (v.hpSlots > 0) drawHearts(r, v, 16, 50);
}

// Super Mario Land 2: one row: lives, coins, time.
void StyleHud::drawSML2(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    lives(r, v, 16, 12, tick, 2);
    coins(r, v, w / 2 - 3 * pitch_, 12, tick, 3);
    time(r, v, w - 16, 12, tick, true);
    if (v.hpSlots > 0) drawHearts(r, v, 16, 30);
}

// Yoshi's Island keeps the screen almost empty: lives and coins small at the top-left, time at the right.
void StyleHud::drawYoshi(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    lives(r, v, 16, 12, tick, 2);
    coins(r, v, 16, 26, tick, 2);
    if (v.time >= 0 && v.time <= 999) time(r, v, w - 16, 12, tick, true);
    if (v.hpSlots > 0) drawHearts(r, v, 16, 44);
}

// Wario Land: one row along the top: lives, coins, hearts, time.
void StyleHud::drawWario(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    lives(r, v, 16, 10, tick, 2);
    coins(r, v, 16 + 6 + 4 * pitch_ + 12, 10, tick, 3);
    if (v.hpSlots > 0) drawHearts(r, v, w / 2, 18);
    time(r, v, w - 16, 10, tick, true);
}

// Super Mario 64: lives top-left, the power meter in the middle, coins right of it. No score.
void StyleHud::drawSM64(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    lives(r, v, 16, 12, tick, 2);
    if (v.powerMeter) {
        constexpr int kMeter = 40;
        const SDL_Rect dst{w / 2 - kMeter / 2, 4, kMeter, kMeter};
        SDL_RenderCopy(r, v.powerMeter, nullptr, &dst);
    } else if (v.hpSlots > 0) {
        drawHearts(r, v, w / 2 - v.hpSlots * 5, 16);
    }
    coins(r, v, w / 2 + 32, 12, tick, 3);
    if (v.time >= 0 && v.time <= 999) time(r, v, w - 16, 12, tick, true);
}

// Super Mario Odyssey: coins big at the top-left, the life gauge at the top-right; lives small under the coins.
void StyleHud::drawSMO(SDL_Renderer* r, const HudValues& v, int tick, int w) const {
    nums(r, "$" + Hud::digits(v.coins, 3), 16, 12, tick);
    lives(r, v, 16, 28, tick, 2);
    if (v.hpSlots > 0) drawHearts(r, v, w - 16 - v.hpSlots * 12, 16);
    if (v.time >= 0 && v.time <= 999) time(r, v, w - 16, v.hpSlots > 0 ? 32 : 12, tick, true);
}

// Super Mario Bros. Wonder: the real game's own layout (Layout/GameDisplay, LZankiSet, LItemStock, GameDisplayTimer: pane places at
// 1920 x 1080, here x 240 / 1080). Row 1 coins and flower coins, row 2 the lives, then the stock circle; the clock in the top middle;
// the course's coin tokens at the top right. The real game shows no score, world name or run meter.
// Frames past the standard ones (tools/wonder/make_wonder_hud.py): 44 coin, 45 flower coin, 46 stock circle, 47 clock, 48 / 49 token
// taken / missing, 50-61 digits '/' '-', 62-72 the clock's bigger digits and '-', 73 key. Icons are anchored at their centre.
void StyleHud::wonderDigits(SDL_Renderer* r, std::string_view s, int x, int y, bool big) const {
    float pen = static_cast<float>(x);
    for (const char c : s) {
        const int n = c >= '0' && c <= '9' ? c - '0' : big ? 10 : c == '/' ? 10 : 11;
        hud().frame(r, tex(), (big ? 62 : 50) + n, static_cast<int>(std::lround(pen)), y);
        pen += big ? 7.5f : 6.0f;
    }
}

void StyleHud::drawWonder(SDL_Renderer* r, const HudValues& v, int w) const {
    const ScreenLayout& sl = screenLayout();
    const int x = std::max(10, 18 - sl.hudInsetX()), y = std::max(10, 18 - sl.hudInsetY());  // the panes sit 80 px in: the safe inset is part of that
    const auto counter = [&](int icon, int cx, int cy, int value, int most) {
        hud().frame(r, tex(), icon, cx, cy);
        wonderDigits(r, std::to_string(std::clamp(value, 0, most)), cx + 4, cy + 3);
    };
    counter(44, x, y, v.coins, 999);
    counter(45, x + (v.coins > 99 ? 28 : 22), y, v.flowerCoins, 999);
    counter(kHeadFrame[std::clamp(static_cast<int>(v.character), 0, 4)], x, y + 20, v.lives, 99);
    if (v.showReserve) hud().frame(r, tex(), 46, x + 3, y + 44);
    if (v.time >= 0 && v.time <= 999) {  // no time limit: no clock, like the real game
        hud().frame(r, tex(), 47, w / 2 - 11, y);
        wonderDigits(r, Hud::digits(v.time, 3), w / 2 - 1, y + 2, true);
    }
    int row = y;
    const auto tokens = [&](int have, int most, int icon, bool blanks) {
        if (most <= 0) return;
        const int n = std::clamp(have, 0, most);
        if (blanks && most <= 5) {
            for (int i = 0; i < most; ++i) hud().frame(r, tex(), i < n ? icon : 49, w - x - (most - 1 - i) * 13, row);
        } else {
            const std::string s = std::to_string(n) + "/" + std::to_string(most);
            const int left = w - x + 9 - static_cast<int>(s.size()) * 6;
            hud().frame(r, tex(), icon, left - 4, row);
            wonderDigits(r, s, left, row + 3);
        }
        row += 20;
    };
    tokens(v.collected, v.collectMax, v.collectIsKeys ? 73 : 48, !v.collectIsKeys);
    tokens(v.collected2, v.collectMax2, 73, false);
    if (v.hpSlots > 0) drawHearts(r, v, x + 28, y + 20);
}

}  // namespace mvr
