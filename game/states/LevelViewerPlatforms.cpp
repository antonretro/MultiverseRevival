// LevelViewer: the platform objects. Tile-placing ones (Semi Solid 1021, River Bridge 1016, Solid 1027: rules and evidence
// in game/objects/Platforms.h) write tiles into the stage structures; the moving ones (Lift 6003, Sky Lift 6010: rules in
// game/objects/Lift.h) carry Mario. This file places them from the level data and runs them against Mario.
#include "game/states/LevelViewer.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include "engine/platform/Vfs.h"
#include "engine/platform/Window.h"
#include "game/objects/Platforms.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

bool LevelViewer::isPlatformObject(const std::string& group, int type) {
    if (group == "MapObject") return type == 1021 || type == 1016 || type == 1027 || type == 1019 || type == 1013;
    return group == "EventObject" && (type == 6003 || type == 6010 || type == 6025 || type == rail::kType);
}

// The cells of one 1021 / 1016 / 1027 / 1019 / 1013 object (no side effects; buildStructures' pipe pre-pass reads them too).
std::vector<PlatformCell> LevelViewer::platformCellsOf(const nlohmann::json& o, bool blankGrid) const {
    const int type = o.value("Type", 0), x = o.value("X", 0), y = o.value("Y", 0);
    auto tileAt = [this, blankGrid](int tx, int ty) {
        if (blankGrid) return 0;  // icon: the same cells whatever level is open
        return tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles ? 0 : static_cast<int>(level_.tileAt(tx, ty));
    };
    const int stageH = blankGrid ? 16 : level_.heightTiles;
    auto num = [&o](const char* key, int def) {
        auto f = o.find(key);
        return f != o.end() && f->is_number() ? static_cast<int>(f->get<double>()) : def;
    };
    std::vector<PlatformCell> cells;
    if (type == 1021) cells = semiSolidCells(x, y, num("Width", 3), num("Height", 0), num("SubType", kSemiDefaultSubType), o.value("IsBodyPartOnly", false), stageH, tileAt);
    else if (type == 1016) cells = riverBridgeCells(x, y, num("Width", -1), tileAt);
    else if (type == 1027) cells = solidCells(x, y, num("Width", 3), num("Height", 3), num("SubType", 0), tileAt);
    else if (type == 1019) cells = mushroomIslandCells(x, y, num("Width", 3), num("SubType", 0), stageH, tileAt,
                                                       num("Height", 0), o.value("IsBodyPartOnly", false));
    else if (type == 1013) cells = islandCells(x, y, num("Width", 3), stageH, tileAt, num("Height", 0), o.value("IsBodyPartOnly", false));
    return cells;
}

std::vector<PlatformCell> LevelViewer::platformIconCells(int type) const {
    if (!isPlatformObject("MapObject", type)) return {};
    const nlohmann::json o = {{"Type", type}, {"X", 0}, {"Y", 0}, {"Width", 3}, {"Height", 2}};
    return platformCellsOf(o, true);  // a blank grid: this level's tiles at (0,0) must not change the icon
}

namespace {
// The MapObject frames each of these types draws, left to right (drawPlatforms: Lift caps 8 / 10 around middle 9, Sky Lift
// frame 11 every 16 px; BossBridge::kTileFrame 26 per piece), three pieces like a default placed one.
std::vector<int> platformArtFrames(int type) {
    if (type == 6003) return {8, 9, 10};
    if (type == 6010) return {11, 11, 11};
    if (type == 6005) return {26, 26, 26};
    return {};
}
int colourDist(uint32_t a, uint32_t b) {
    return std::abs(static_cast<int>((a >> 16) & 255) - static_cast<int>((b >> 16) & 255)) +
           std::abs(static_cast<int>((a >> 8) & 255) - static_cast<int>((b >> 8) & 255)) +
           std::abs(static_cast<int>(a & 255) - static_cast<int>(b & 255));
}
}  // namespace

bool LevelViewer::platformIconFromArt(int type, const std::vector<uint32_t>& cell) {
    if (!textures_) return false;
    // The image the game draws this type from and the 1x rects of the pieces in it.
    std::string image;
    std::vector<SDL_Rect> rects;
    if (type == 1016) {
        image = theme_.tileImage;
        for (const PlatformCell& c : platformIconCells(1016))
            if (c.tile > 0) rects.push_back({(c.tile % 16) * 16, (c.tile / 16) * 16, 16, 16});
    } else {
        const std::vector<int> frames = platformArtFrames(type);
        const SpriteSheet* mo = frames.empty() ? nullptr : objectSheet("MapObject");
        if (!mo || !themedTexture("MapObject", mo)) return false;
        auto it = themedImages_.find("MapObject");
        if (it == themedImages_.end()) return false;
        image = it->second.image;
        for (int f : frames) {
            if (f >= static_cast<int>(mo->frames.size())) return false;  // no art: the palette's own rules (hidden / cell)
            const SpriteFrame& fr = mo->frames[static_cast<size_t>(f)];
            rects.push_back({fr.x, fr.y, fr.w, fr.h});
        }
    }
    if (image.empty() || rects.empty()) return false;
    const std::string path = textures_->pathOf(image);
    SDL_Surface* raw = path.empty() ? nullptr : vfs::loadSurface(path);
    SDL_Surface* s = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0) : nullptr;
    if (raw) SDL_FreeSurface(raw);
    if (!s) return false;
    std::vector<uint32_t> art;  // the drawn pieces' opaque pixels
    const auto* px = static_cast<const uint32_t*>(s->pixels);
    const int pitch = s->pitch / 4;
    for (const SDL_Rect& r : rects)
        for (int y = std::max(0, r.y); y < std::min(s->h, r.y + r.h); ++y)
            for (int x = std::max(0, r.x); x < std::min(s->w, r.x + r.w); ++x)
                if ((px[y * pitch + x] >> 24) > 200) art.push_back(px[y * pitch + x]);
    SDL_FreeSurface(s);
    std::vector<uint32_t> icon;
    for (uint32_t c : cell) if ((c >> 24) > 200) icon.push_back(c);
    if (art.empty() || icon.empty()) return false;
    auto uniq = [](std::vector<uint32_t> v) {
        for (uint32_t& c : v) c |= 0xFF000000u;
        std::sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end()), v.end());
        return v;
    };
    const std::vector<uint32_t> artU = uniq(art), iconU = uniq(icon);
    // The share of one list's pixels with a colour near one of the other's (24: HD / filtered copies differ a few levels),
    // the platform icon test's measure.
    auto share = [](const std::vector<uint32_t>& pixels, const std::vector<uint32_t>& colours) {
        size_t hits = 0;
        for (uint32_t p : pixels)
            for (uint32_t c : colours)
                if (colourDist(p, c) <= 24) { ++hits; break; }
        return static_cast<double>(hits) / static_cast<double>(pixels.size());
    };
    return share(icon, artU) < 0.5 || share(art, iconU) < 0.5;
}

bool LevelViewer::drawPlatformArtIcon(int type, float x, float y, float size) {
    const std::vector<int> frames = platformArtFrames(type);
    const SpriteSheet* mo = frames.empty() ? nullptr : objectSheet("MapObject");
    SDL_Texture* t = mo ? themedTexture("MapObject", mo) : nullptr;
    if (!t) return false;
    int w = 0, h = 0;
    for (int f : frames) {
        if (f >= static_cast<int>(mo->frames.size())) return false;
        w += mo->frames[static_cast<size_t>(f)].w;
        h = std::max(h, mo->frames[static_cast<size_t>(f)].h);
    }
    if (w <= 0 || h <= 0) return false;
    const float fit = size > 0 ? size / static_cast<float>(std::max(w, h)) : 1.0f;  // size <= 0: 1x from (x, y) (tests)
    const float box = size > 0 ? size : 0.0f;
    float pen = x + (box > 0 ? (box - w * fit) / 2 : 0.0f);
    const int top = static_cast<int>(std::lround(y + (box > 0 ? (box - h * fit) / 2 : 0.0f)));
    for (int f : frames) {
        const SpriteFrame& fr = mo->frames[static_cast<size_t>(f)];
        const SDL_Rect src{fr.x, fr.y, fr.w, fr.h};
        const int x0 = static_cast<int>(std::lround(pen)), x1 = static_cast<int>(std::lround(pen + fr.w * fit));
        const SDL_Rect dst{x0, top, std::max(1, x1 - x0), std::max(1, static_cast<int>(std::lround(fr.h * fit)))};
        drawTexture(renderer_, t, &src, &dst);
        pen += fr.w * fit;
    }
    return true;
}

// Writes the tiles of one 1021 / 1016 / 1027 / 1019 / 1013 object: drawn like the pipes; Solid cells block, Semi cells are one-way floors.
void LevelViewer::addPlatformCells(const nlohmann::json& o) {
    const int type = o.value("Type", 0), y = o.value("Y", 0);
    auto num = [&o](const char* key, int def) {
        auto f = o.find(key);
        return f != o.end() && f->is_number() ? static_cast<int>(f->get<double>()) : def;
    };
    const std::vector<PlatformCell> cells = platformCellsOf(o);
    for (const PlatformCell& c : cells) {
        if (c.tx < 0 || c.ty < 0 || c.tx >= level_.widthTiles || c.ty >= level_.heightTiles) continue;
        // Original SemiSolid::draw @005f6b50: body priority 14, top priority 15. Solid 1027: every piece at 2.1's depth 0x22
        // (FUN_0051f5b0), drawn right after the tile layer, so ground under the block is covered (Platforms.h).
        // Its pieces stay the raw 242..250 / 8..42 ids: the style fallback (solidArtTile: desert sheets with no Solid art, the
        // Wall stand-in) is picked at draw time against the sheet being drawn (platformDrawArt). Picking it here ran before
        // the level's sheet was known, so the windowed --play-level route drew the Wall stand-in (ice ground art) for a style
        // that has the lavender Solid art, while the MVR_SHOT_LEVEL shot (sheet already loaded) drew lavender.
        const bool solid1027 = type == 1027;
        backTiles_.push_back({c.tx, c.ty, c.tile, 0, solid1027 ? kSolidDrawPriority : platformCellPriority(c), false, false, y, false, -1, num("Layer", 0), hideKindOf(type)});
        if (solid1027) solidCover_[static_cast<size_t>(c.ty) * level_.widthTiles + c.tx] = 1;
        uint8_t& s = structureSolid_[static_cast<size_t>(c.ty) * level_.widthTiles + c.tx];
        if (c.coll == PlatformCell::Coll::Solid) s = 1;
        else if (c.coll == PlatformCell::Coll::Semi && s == 0) s = 2;
    }
}

int LevelViewer::solidArtTile(int id, bool topRow, bool& darker) {
    darker = false;
    if (!textures_ || theme_.tileImage.empty() || textures_->tileHasArt(theme_.tileImage, id)) return id;
    // The style has no art for this sub type's 3x3 (NSMBU has only 242..250, no 8 9 10 24 25 26 40 41 42): the same piece of the other
    // sub type, which is the style's own Solid art. Not a stand-in.
    static constexpr int kA[9] = {242, 243, 244, 245, 246, 247, 248, 249, 250}, kB[9] = {8, 9, 10, 24, 25, 26, 40, 41, 42};
    for (int k = 0; k < 9; ++k) {
        const int other = id == kA[k] ? kB[k] : id == kB[k] ? kA[k] : -1;
        if (other >= 0 && textures_->tileHasArt(theme_.tileImage, other)) return other;
    }
    darker = true;
    const int wall = topRow ? 113 : 114;
    if (textures_->tileHasArt(theme_.tileImage, wall)) { noteFallback("STANDIN", "Solid 1027: no art in this style, drew the Wall tile"); return wall; }
    if (textures_->tileHasArt(theme_.tileImage, 0x48)) { noteFallback("STANDIN", "Solid 1027: no art in this style, drew the Semi Solid body"); return 0x48; }
    noteFallback("PLACEHOLDER", "Solid 1027: no art in this style's tile sheet at all, drew a stand-in square");
    return -1;
}

bool LevelViewer::solidArtAvailable() {
    if (!textures_ || theme_.tileImage.empty()) return false;
    for (int id : {242, 8, 113, 114, 0x48}) if (textures_->tileHasArt(theme_.tileImage, id)) return true;
    return false;
}

namespace {
SDL_Surface* rgbaSurface(const std::string& path) {
    if (path.empty()) return nullptr;
    SDL_Surface* raw = vfs::loadSurface(path);
    if (!raw) return nullptr;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    return s;
}
inline const uint8_t* px(const SDL_Surface* s, int x, int y) { return static_cast<const uint8_t*>(s->pixels) + y * s->pitch + x * 4; }
}  // namespace

int LevelViewer::semiSolidIconSubType() {
    // Sheets that cannot be compared: set 0, as before. The editor always writes the result, because an absent SubType
    // reads as 2.1's default 1 (Platforms.h).
    if (!textures_ || theme_.tileImage.empty()) return 0;
    const std::string key = level_.gameTheme + "|" + level_.theme + "|" + theme_.tileImage;
    if (key == semiIconKey_) return semiIconSubType_;
    semiIconKey_ = key;
    semiIconSubType_ = 0;
    // The palette sheet the editor shows (Editor::paletteSheet): DesignPalette<Theme>, then DesignPalette, style folders first.
    std::vector<std::string> dirs = styleSpriteDirs_;
    for (const auto& d : spriteDirs_)
        if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);
    std::string palette;
    for (const std::string& name : {"DesignPalette" + level_.theme, std::string("DesignPalette")}) {
        for (const auto& d : dirs)
            if (vfs::isFile(std::filesystem::path(d) / (name + ".png"))) { palette = (std::filesystem::path(d) / (name + ".png")).string(); break; }
        if (!palette.empty()) break;
    }
    SDL_Surface* pal = rgbaSurface(palette);
    SDL_Surface* tiles = rgbaSurface(textures_->pathOf(theme_.tileImage));
    if (pal && tiles && pal->w >= 512 && pal->h >= 64 && tiles->w >= 256 && tiles->h >= 112) {
        const int ix = (27 % 16) * 32, iy = (27 / 16) * 32;
        const uint8_t* bg = px(pal, ix, iy);  // a cell painted on an opaque square: that colour is background
        const bool boxed = bg[3] == 255 && !std::memcmp(bg, px(pal, ix + 31, iy + 31), 4);
        int best = -1, bestScore = -1;
        for (int st = 0; st < 3; ++st) {
            std::vector<uint32_t> colours;
            for (int piece = 0; piece < 12; ++piece) {
                const int id = semiSolidTile(piece, st);
                for (int y = 0; y < 16; ++y)
                    for (int x = 0; x < 16; ++x) {
                        const uint8_t* p = px(tiles, (id % 16) * 16 + x, (id / 16) * 16 + y);
                        if (p[3] > 200) colours.push_back((uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | p[2]);
                    }
            }
            std::sort(colours.begin(), colours.end());
            colours.erase(std::unique(colours.begin(), colours.end()), colours.end());
            int score = 0;
            for (int y = 0; y < 32; ++y)
                for (int x = 0; x < 32; ++x) {
                    const uint8_t* p = px(pal, ix + x, iy + y);
                    if (p[3] <= 200 || (boxed && !std::memcmp(p, bg, 4))) continue;
                    for (uint32_t c : colours)
                        if (std::abs(int(c >> 16) - p[0]) + std::abs(int((c >> 8) & 255) - p[1]) + std::abs(int(c & 255) - p[2]) <= 24) { ++score; break; }
                }
            if (score > bestScore) { bestScore = score; best = st; }
        }
        if (best > 0) semiIconSubType_ = best;
    }
    if (pal) SDL_FreeSurface(pal);
    if (tiles) SDL_FreeSurface(tiles);
    return semiIconSubType_;
}

void LevelViewer::spawnPlatforms() {
    plat_.reset();
    auto it = level_.raw.find("EventObject");
    if (it == level_.raw.end() || !it->is_array()) return;
    auto num = [](const nlohmann::json& o, const char* key, double def) {
        auto f = o.find(key);
        return f != o.end() && f->is_number() ? f->get<double>() : def;
    };
    const float stageH = static_cast<float>(level_.heightTiles * T);
    // Tracks first (6049, ours: TrackRail.h): the lifts below look for one under them.
    plat_.rails.build(*it);
    plat_.railThin = level_.gameTheme.find("SMW") != std::string::npos;
    for (const rail::Piece& p : plat_.rails.pieces()) plat_.railRuns.push_back(rail::rasterize(p.pts, plat_.railThin));
    for (const rail::P& s : plat_.rails.stops()) plat_.railRuns.push_back(rail::rasterStop(s, plat_.railThin));
    for (const auto& o : *it) {
        if (!o.is_object()) continue;
        const int type = o.value("Type", 0);
        if (type == 6025) {
            plat_.oneWayWalls.emplace_back(static_cast<float>(num(o, "X", 0)), static_cast<float>(num(o, "Y", 0)), static_cast<int>(num(o, "Direction", 0)));
            continue;
        }
        if (type != 6003 && type != 6010) continue;
        Lift::Params p;
        p.length = static_cast<int>(num(o, "Length", 3));
        if (type == 6003) {
            p.type = static_cast<int>(num(o, "BridgeType", 0));
            p.shortSize = o.value("IsShortSize", false);
            p.moveDistance = static_cast<float>(num(o, "MoveDistance", 104));
            p.moveDuration = static_cast<float>(num(o, "MoveDuration", 6.0));
            p.anchor = static_cast<float>(num(o, "AnchorHeight", 80));
            p.respawnMode = static_cast<int>(num(o, "RespawnMode", 0));
            p.respawnSeconds = static_cast<float>(num(o, "RespawnTime", Lift::kDefaultRespawnSeconds));  // ours (Revival-only key)
        }
        Lift l(type == 6003 ? Lift::Kind::Lift : Lift::Kind::SkyLift, static_cast<float>(num(o, "X", 0)), static_cast<float>(num(o, "Y", 0)), p, stageH);
        if (!l.exists()) continue;
        l.takeTrack(plat_.rails, o);
        plat_.lifts.push_back(l);
    }
    linkPulleys(plat_.lifts);
}

// After Mario's tick: lifts move, carry him, and catch him from above (one-way decks).
void LevelViewer::updatePlatforms() {
    std::vector<Lift>& v = plat_.lifts;
    if (!v.empty()) {
        for (size_t i = 0; i < v.size(); ++i) v[i].riders = plat_.standing == static_cast<int>(i) ? 1 : 0;
        // Enemies, items, and Bill Blasters standing on a deck (before the deck moves; Lift.h claimRiders)
        claimRiders(v, enemies_, plat_.enemyOwner);
        claimRiders(v, items_, plat_.itemOwner);
        claimRiders(v, b2_.blasters, plat_.blasterOwner);
        claimRiders(v, b3_.bowserJrs, plat_.bossOwner);  // Bowser Jr. rides lifts like the other enemies (b6-smb1fix review)
        claimRiders(v, b3_.boomBooms, plat_.boomOwner);
        claimRiders(v, b3_.shoes, plat_.shoesOwner);
        claimRiders(v, b3_.helmets, plat_.helmetsOwner);
        claimRiders(v, b3_.rugbyBalls, plat_.rugbyBallsOwner);
        claimRiders(v, b3_.boulders, plat_.bouldersOwner);
        claimRiders(v, b3_.pokeys, plat_.pokeysOwner);
        claimRiders(v, b2_.springs, plat_.springsOwner);
        for (Lift& l : v) l.step(v, &plat_.rails);
        const float camL = static_cast<float>(camX_), camR = camL + screenLayout().worldW;
        for (Lift& l : v) l.tryRespawn(camL, camR);
        const float hw = player_.halfWidth(), px = player_.x(), feet = player_.y();
        if (plat_.standing >= 0) {
            const Lift& l = v[static_cast<size_t>(plat_.standing)];
            const bool over = px + hw > l.left() && px - hw < l.right();
            if (l.fallen() || !l.solid() || player_.vy() < 0 || !over || player_.swimming()) {
                plat_.standing = -1;
            } else {
                player_.shift(l.dx(), 0);
                player_.standOn(l.top());
            }
        }
        if (plat_.standing < 0 && player_.vy() >= 0 && !player_.onGround() && !player_.swimming()) {
            for (size_t i = 0; i < v.size(); ++i) {
                const Lift& l = v[i];
                if (l.fallen() || !l.solid() || !(px + hw > l.left() && px - hw < l.right())) continue;
                if (plat_.prevFeet <= l.prevTop() + 1.0f && feet >= l.top()) {
                    plat_.standing = static_cast<int>(i);
                    player_.standOn(l.top());
                    break;
                }
            }
        }
        carryRiders(v, enemies_, plat_.enemyOwner);
        carryRiders(v, items_, plat_.itemOwner);
        carryRiders(v, b2_.blasters, plat_.blasterOwner);
        carryRiders(v, b3_.bowserJrs, plat_.bossOwner);
        carryRiders(v, b3_.boomBooms, plat_.boomOwner);
        carryRiders(v, b3_.shoes, plat_.shoesOwner);
        carryRiders(v, b3_.helmets, plat_.helmetsOwner);
        carryRiders(v, b3_.rugbyBalls, plat_.rugbyBallsOwner);
        carryRiders(v, b3_.boulders, plat_.bouldersOwner);
        carryRiders(v, b3_.pokeys, plat_.pokeysOwner);
        carryRiders(v, b2_.springs, plat_.springsOwner);
        plat_.prevFeet = player_.y();
    }

    // 6025 One-Way Wall: blocks opposite direction, allows pass-through
    if (dyingTicks_ == 0) {
        float px = player_.x(), py = player_.y(), vx = player_.vx(), vy = player_.vy();
        for (OneWayWall& w : plat_.oneWayWalls) {
            // Beta 6.5 #33: the wall only moves Mario and stops his speed into it; it never resets his state. It used
            // to call spawn() + push(), which flag him airborne every tick he leans on a blocked side, so walking into
            // it showed the jump pose (and cleared his ground / skid / swim state).
            const float incomingX = vx, incomingY = vy;
            // At rest the vertical step may apply gravity without moving the feet yet.
            // Keep exact top contact grounded instead of alternating support every other
            // tick. A jump or a step past the edge must still release the player.
            const bool resting = w.direction() == 3 && vy >= 0 && py == w.y() - 32.0f && prevPY_ == py &&
                                 px + player_.halfWidth() > w.x() - 16.0f && px - player_.halfWidth() < w.x() + 16.0f;
            if (resting) vy = 0;
            const bool blocked = resting || w.resolveMario(px, py, vx, vy, player_.halfWidth(), player_.height(), prevPX_, prevPY_);
            w.contact(blocked, incomingX, incomingY);
            if (blocked) {
                switch (w.direction()) {
                    case 0:
                    case 2: player_.setFeetX(px); player_.slide(vx); break;  // sideways: x and vx only, y / ground kept
                    case 1: player_.bumpHead(py - player_.height()); break;  // the underside: stop rising there
                    default: if (vy == 0) player_.standOn(w.y() - 32.0f); break;  // the top: stand on it
                }
            }
        }
    }
}

// Tracks (ours, TrackRail.h): their pixels, made once per edit. Super Mario World's line guides are 1 px black lines (GFX
// file 16 of the ROM [C]); on a dark stage ours turn light so they can be seen. Every other style: a light line with a dark
// edge (no original track art exists for them).
void LevelViewer::drawTracks(int cx, int cy) {
    if (plat_.railRuns.empty()) return;
    static const char* const kDark[] = {"Underground", "Cave", "Castle", "Fortress", "Night", "Ghost", "Space", "Sewer", "Volcano", "Factory", "Dark"};
    bool dark = false;
    for (const char* k : kDark) dark = dark || level_.theme.find(k) != std::string::npos;
    const int viewW = static_cast<int>(screenLayout().worldW), viewH = static_cast<int>(screenLayout().worldH);
    for (int core = 0; core < 2; ++core) {
        if (plat_.railThin) {
            const uint8_t c = (core == 0) == dark ? 248 : 0;  // the knob's edge is the line's colour, its middle the other
            SDL_SetRenderDrawColor(renderer_, c, c, c, 255);
        } else if (core) {
            SDL_SetRenderDrawColor(renderer_, 240, 240, 248, 255);
        } else {
            SDL_SetRenderDrawColor(renderer_, 40, 44, 64, 255);
        }
        for (size_t i = 0; i < plat_.railRuns.size(); ++i) {
            const bool line = i < plat_.rails.pieces().size();
            for (const rail::Run& r : plat_.railRuns[i]) {
                // A thin line is all "core" pixels and takes the edge colour's pass.
                const int pass = plat_.railThin && line ? 0 : r.core;
                if (pass != core || r.y < cy - 2 || r.y > cy + viewH + 2 || r.x > cx + viewW + 2 || r.x + r.w < cx - 2) continue;
                drawWorldRect(renderer_, r.x, r.y, r.w, 1, cx, cy, true);
            }
        }
    }
}

// The deck art is what the editor's palette icon shows (Anthony's rule): the object sheet "MapObject" of the style,
// not tile cells. Lift (Bridge::vfunction40 @005932d0 -> FUN_00593330): pieces 8 px apart, frame 8 left cap, 9 middle,
// 10 right cap (9 when only one piece); Sky Lift (SkyBridge::vfunction40 -> FUN_00598670): frame 11 every 16 px.
// Placement [C: Bridge::vfunction40 -> FUN_00593330 / SkyBridge FUN_00598670 draw each piece at (object x - width/2 + 4 +
// i*8 [FUN_00593330: x - cam - w/2 + DAT_00790e90 = 4.0], object y) with the frame's own offset (4,8) / (8,8); the
// collision box is GameObjectBase::vfunction230 @004cfad0: bottom = y, top = y - height + 1, height 9 (8 for the Sky Lift)].
// So the 8 px art's top is the box top (Lift) or one pixel above it (Sky Lift), i.e. anchor y = top + 8 / top + 7 for our
// `top`. NOTE for the coordinator: in the original the object's Y is the deck's BOTTOM row, ours (Lift.h) treats the level
// Y as the deck TOP; if the level files store the original Y, our deck sits 8 px too low [open, not changed here]. A pulley
// pair also draws its rope and pulley.
void LevelViewer::drawPlatforms(int cx, int cy) {
    drawTracks(cx, cy);
    if (!plat_.lifts.empty()) {
        {
            const SpriteSheet* mo = objectSheet("MapObject");
            SDL_Texture* moTex = mo ? sheetTexture("MapObject", mo) : nullptr;
            const bool haveArt = mo && moTex && mo->frames.size() > 11;
            auto piece = [&](int frame, float ax, float ay, float dx, float dy, int w, int h) {
                if (haveArt) {
                    drawFrame(mo, moTex, frame, ax, ay, cx, cy);
                    return;
                }
                // A visible deck still marks the real collision surface when the style has no lift frames.
                if (playing_) noteFallback("PLACEHOLDER", "Lift deck: brown bar (style MapObject sheet has no lift frames)");
                SDL_SetRenderDrawColor(renderer_, 110, 78, 46, 255);
                drawWorldRect(renderer_, dx, dy, w, h, cx, cy, true);
                SDL_SetRenderDrawColor(renderer_, 229, 187, 113, 255);
                drawWorldLine(renderer_, dx, dy, dx + w - 1, dy, cx, cy);
            };
            // Smooth (Options > Pixel grid off): the deck at its exact sub-pixel position, like the camera and Mario riding
            // it (a whole-pixel deck stepped against both: Anthony, "lifts ... are still like pixelated"). Retro: whole game
            // pixels, unchanged.
            const bool exact = worldFree();
            auto at = [exact](float v) { return exact ? v : static_cast<float>(std::lround(v)); };
            for (const Lift& l : plat_.lifts) { const auto lerpHere = lerpScope(plat_.lifts, l);
                if (l.type() == 7 || l.type() == 8) {  // rope over the pulley
                    // The pulley stays put while the rope holds (pulleyY = y - anchor, the anchor pays out with y): the wheel,
                    // the top rope and the rope's top end get no interpolation offset, only the rope's bottom end follows the
                    // lift between ticks. A broken rope falls with its lift (whole thing offset, as drawn by the scope).
                    double lox = 0, loy = 0;
                    worldLerp(lox, loy);
                    const bool fixedPulley = !l.fallen();
                    const WorldLerpScope still(fixedPulley ? -lox : 0.0, fixedPulley ? -loy : 0.0);
                    const double bx = fixedPulley ? lox : 0.0, by = fixedPulley ? loy : 0.0;  // the bottom end's offset
                    SDL_SetRenderDrawColor(renderer_, 224, 224, 224, 255);
                    const float mx = at(l.x()), py = at(l.pulleyY());
                    drawWorldLine(renderer_, mx, py, mx + bx, at(l.top()) + by, cx, cy);
                    if (l.partner() >= 0 && l.type() == 7) {
                        const Lift& o = plat_.lifts[static_cast<size_t>(l.partner())];
                        drawWorldLine(renderer_, mx, py, at(o.x()), py, cx, cy);
                    }
                    SDL_SetRenderDrawColor(renderer_, 120, 120, 130, 255);
                    drawWorldRect(renderer_, mx - 2, py - 2, 5, 5, cx, cy, true);
                }
                const float left = at(l.left()), top = at(l.top());
                const int h = static_cast<int>(l.height());
                if (l.kind() == Lift::Kind::SkyLift) {
                    const int n = static_cast<int>(l.width() / 16);
                    for (int i = 0; i < n; ++i) piece(11, left + 8 + i * 16, top + 7, left + i * 16, top, 16, h);
                    continue;
                }
                // Pieces step by the frame's own width: 8 px in the classic sheets (FUN_00593330), 16 px in NSMB's, so the
                // art covers exactly the deck box (16 px frames every 8 px stuck out 4 px each side: Anthony, "why offset").
                const int step = haveArt && mo->frames[9].w >= 16 ? 16 : 8;
                const int n = std::max(1, static_cast<int>(l.width()) / step);
                // Types 10-14: deck frames 0x86-0x88 (Demo FUN_004d73a0 [C]), when this style's sheet has them.
                const int base = l.onceDeck() && haveArt && mo->frames.size() > 0x88 ? 0x86 - 8 : 0;
                const float gs = l.growScale();  // a respawned blue platform grows in from small (Lift.h growScale), about its centre
                for (int i = 0; i < n; ++i) {
                    const int frame = base + (l.params().length == 1 || (i > 0 && i < n - 1) ? 9 : i == 0 ? 8 : 10);  // FUN_00593330: Length 1 = all frame 9
                    if (gs < 1.0f && haveArt) {
                        const float mx = l.x(), my = l.top() + h * 0.5f;
                        const float ax = left + step / 2 + i * step, ay = top + 8;
                        drawFrame(mo, moTex, frame, mx + (ax - mx) * gs, my + (ay - my) * gs, cx, cy, false, 0.0, gs);
                        continue;
                    }
                    piece(frame, left + step / 2 + i * step, top + 8, left + i * step, top, step, h);
                }
            }
        }
    }

    // 6025 One-Way Wall
    if (!plat_.oneWayWalls.empty()) {
        // The wall's art is the style's O_OneWayWall sheet (only NSMBUNext ships one). Looked up through the style chain (style,
        // base theme, SMB, Demo 2.1 Resources) and then our own neutral one (data/ours/Resources/Sprite, tools/gen_oneway_wall.py),
        // with the same 11-frame layout, so the direction frames match. The Design frames 69..73 were red X placeholders in styles
        // that have no such frames (#98, #92).
        const SpriteSheet* mo = objectSheet("O_OneWayWall");
        SDL_Texture* moTex = mo ? sheetTexture("O_OneWayWall", mo) : nullptr;
        const bool ownSheet = mo && moTex;  // Idle is the O_OneWayWall sheet's animation, never the Design fallback's
        if (!ownSheet) { mo = objectSheet("Design"); moTex = mo ? sheetTexture("Design", mo) : nullptr; }
        const SpriteAnimation* idle = ownSheet ? mo->animation("Idle") : nullptr;
        for (const OneWayWall& w : plat_.oneWayWalls) {
            if (!mo || !moTex) continue;
            int fi = w.frame(tick_);
            if (idle && !idle->frames.empty()) {  // the O_ sheet: its Idle animation
                const uint64_t delay = idle->delay > 0 ? static_cast<uint64_t>(idle->delay) : 2, n = idle->frames.size();
                fi = idle->frames[static_cast<size_t>((tick_ % (n * delay)) / delay)];
            }
            if (fi >= 0 && fi < static_cast<int>(mo->frames.size())) {
                const SpriteFrame& f = mo->frames[static_cast<size_t>(fi)];
                SDL_Rect src{f.x, f.y, f.w, f.h};
                const bool animate = playing_ && !reduceMotion_;
                WorldDst dst = worldDst(w.x() - 16.0f + (animate ? w.bumpX() : 0),
                                        w.y() - 32.0f + (animate ? w.bumpY() : 0), 32, 32, cx, cy);
                drawTextureEx(renderer_, moTex, &src, dst, w.angle(), SDL_FLIP_NONE);
            }
        }
    }
}


int LevelViewer::semiArtTile(int id) {
    if (!textures_ || theme_.tileImage.empty() || textures_->tileHasArt(theme_.tileImage, id)) return id;
    const int row = id / 16, col = id % 16;
    std::vector<int> tries;
    if (row >= 3 && row <= 6 && col >= 7) {
        const int piece = (col - 7) % 3;
        for (int set = 0; set < 3; ++set) tries.push_back(row * 16 + 7 + set * 3 + piece);  // same piece, other SubType
        for (int set = 0; set < 3; ++set) tries.push_back(3 * 16 + 7 + set * 3 + piece);    // that column's top piece
    }
    tries.push_back(0x38);  // the default one-way top middle
    for (int t : tries)
        if (t != id && textures_->tileHasArt(theme_.tileImage, t)) {
            noteFallback("STANDIN", "One-way tile " + std::to_string(id) + ": no picture in the theme's tile sheet, drew " + std::to_string(t));
            return t;
        }
    return -1;
}

std::vector<std::array<int, 3>> LevelViewer::invisibleOneWayCells() {
    std::vector<std::array<int, 3>> out;
    if (!textures_ || theme_.tileImage.empty()) return out;
    for (int ty = 0; ty < level_.heightTiles; ++ty)
        for (int tx = 0; tx < level_.widthTiles; ++tx) {
            const int id = display_[static_cast<size_t>(ty) * level_.widthTiles + tx];
            if (id > 0 && id < 768 && tileCollision(static_cast<uint16_t>(id)) == TileCollision::SemiSolid && semiArtTile(id) < 0)
                out.push_back({tx, ty, id});
        }
    for (const PipeTile& pt : backTiles_) {
        if (pt.tx < 0 || pt.ty < 0 || pt.tx >= level_.widthTiles || pt.ty >= level_.heightTiles) continue;
        if (structureSolid_[static_cast<size_t>(pt.ty) * level_.widthTiles + pt.tx] != 2) continue;
        if (semiArtTile(pt.tileId) < 0) out.push_back({pt.tx, pt.ty, pt.tileId});
    }
    return out;
}

}  // namespace mvr
