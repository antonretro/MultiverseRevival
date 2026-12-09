#include "game/states/WorldMapScreen.h"
#include "engine/platform/GamePad.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <nlohmann/json.hpp>
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Anim.h"
#include "game/abilities/AbilityCards.h"
#include "game/states/AdventureScreens.h"
#include "game/ui/Hud.h"
#include "game/ui/LevelText.h"

namespace fs = std::filesystem;

namespace mvr {

namespace {
using worldmap::kCell;
using worldmap::NodeType;
constexpr int kW = Hud::kScreenW;
constexpr int kTop = 32;  // the map starts under the HUD bar
constexpr unsigned kHint = UiColor::TextSecondary, kGold = 0xFFFFD800;
// Colours: the SMBD overworld palette's daytime row (ExGFX pack "SMBD Overworld.pal", row 4):
// 008800 dark green, 58D800 grass, F8F8F8 white, B84018 brown, F8E878 sand, 6848F8 sea, 78A0F8 light blue, F8C040 orange.
constexpr SDL_Color kGrass{0x58, 0xD8, 0x00, 255}, kSand{0xF8, 0xE8, 0x78, 255}, kEdge{0xB8, 0x40, 0x18, 255},
    kWater{0x68, 0x48, 0xF8, 255}, kDark{0x00, 0x88, 0x00, 255}, kLight{0x78, 0xA0, 0xF8, 255}, kWhite{0xF8, 0xF8, 0xF8, 255},
    kOrange{0xF8, 0xC0, 0x40, 255};
uint32_t argbOf(SDL_Color c) { return 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b; }
// The sea's 8 x 8 sparkle tile (ours, in the SMBD palette): a few light-blue and white specks on purple.
uint32_t seaPixel(int x, int y) {
    static const char* kTile[8] = {"....b...", "........", ".w......", "......b.", "...b....", "........", "......w.", "b......."};
    const char c = kTile[((y % 8) + 8) % 8][((x % 8) + 8) % 8];
    return c == 'b' ? argbOf(kLight) : c == 'w' ? argbOf(kWhite) : argbOf(kWater);
}
// The striped island side, 8 wide, repeating every 6 rows below its first (ours, in the SMBD palette).
uint32_t cliffPixel(int x, int d) {
    switch ((d - 1) % 6) {
    case 0: return argbOf(kEdge);
    case 1: return (x % 4) == 1 ? 0xFF000000u : argbOf(kEdge);
    case 2: return argbOf(kOrange);
    case 3: return (x % 2) ? argbOf(kSand) : argbOf(kOrange);
    case 4: return argbOf(kEdge);
    default: return (x % 4) == 3 ? 0xFF000000u : argbOf(kEdge);
    }
}

void fill(SDL_Renderer* r, SDL_Color c, int x, int y, int w, int h) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}
int cellX(int cx) { return cx * kCell; }
int cellY(int cy) { return kTop + cy * kCell; }
}  // namespace

bool WorldMapScreen::loadArt(SDL_Renderer*, const std::vector<std::string>& oursDirs) {
    for (const std::string& d : oursDirs) {
        const fs::path dir = fs::path(d) / "WorldMap" / "Art";
        std::string text;
        if (!vfs::readText(dir / "worldmap_art.json", text) || !vfs::isFile(dir / "worldmap_art.png")) continue;
        const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_object() || !j.contains("Pieces") || !j["Pieces"].is_object()) continue;
        pieces_.clear();
        for (auto it = j["Pieces"].begin(); it != j["Pieces"].end(); ++it)
            if (it->is_array() && it->size() == 4)
                pieces_[it.key()] = SDL_Rect{(*it)[0].get<int>(), (*it)[1].get<int>(), (*it)[2].get<int>(), (*it)[3].get<int>()};
        artPng_ = (dir / "worldmap_art.png").string();
        if (tex_) { SDL_DestroyTexture(tex_); tex_ = nullptr; }
        if (SDL_Surface* raw = vfs::loadSurface(artPng_)) {
            if (SDL_Surface* conv = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0)) {
                artW_ = conv->w;
                artH_ = conv->h;
                artPx_.assign(static_cast<size_t>(artW_) * artH_, 0);
                for (int y = 0; y < artH_; ++y)
                    std::memcpy(&artPx_[static_cast<size_t>(y) * artW_], static_cast<const uint8_t*>(conv->pixels) + y * conv->pitch,
                                static_cast<size_t>(artW_) * 4);
                SDL_FreeSurface(conv);
            }
            SDL_FreeSurface(raw);
        }
        terrainKey_.clear();
        return true;
    }
    return false;
}

void WorldMapScreen::loadMario(const std::string& spriteDir, const std::string& sheet) {
    try {
        mario_ = loadSprite(spriteDir, sheet);
    } catch (...) {
        mario_ = {};
    }
}

void WorldMapScreen::drawSea(SDL_Renderer* r, int w, int h, int ox, int oy) const {
    if (map_ && progress_ && !map_->areas.empty() && areaRef().picture()) {  // a picture map: the same dark backdrop as its canvas
        fill(r, SDL_Color{0x10, 0x10, 0x18, 255}, 0, 0, w, h);
        return;
    }
    if (!tex_ && !artPng_.empty()) tex_ = vfs::loadTexture(r, artPng_);
    const auto it = pieces_.find("water");
    if (!tex_ || it == pieces_.end()) {
        fill(r, kWater, 0, 0, w, h);
        return;
    }
    SDL_Rect src = it->second;
    src.w = src.h = 8;
    const int x0 = ((ox % kCell) + kCell) % kCell - kCell, y0 = (((oy + kTop) % kCell) + kCell) % kCell - kCell;
    for (int y = y0; y < h; y += kCell)
        for (int x = x0; x < w; x += kCell) {
            const SDL_Rect dst{x, y, kCell, kCell};
            SDL_RenderCopy(r, tex_, &src, &dst);
        }
}

void WorldMapScreen::open(const worldmap::Map& map, worldmap::Progress& progress, const Hud& hud) {
    map_ = &map;
    progress_ = &progress;
    hud_ = hud;
    if (progress.area < 0 || progress.area >= static_cast<int>(map.areas.size())) progress.area = 0;
    const worldmap::Area& a = areaRef();
    if (a.nodeIndex(progress.node) < 0 && !a.nodes.empty()) progress.node = a.nodes[static_cast<size_t>(a.startNode())].id;
    walking_ = false;
    menuOpen_ = false;
    revealQueue_.clear();
    revealCells_ = revealTick_ = 0;
    menu_ = UiMenu{};
    menu_.add("Save");
    menu_.add("Shop");
    menu_.add("Continue");
    menu_.add("Quit");
    shopOpen_ = false;
    shopClickRow_ = -1;
    shopPillClick_ = shopCloseClick_ = false;
    menuClick_ = confirmClick_ = false;
    hits_.valid = false;
    rim_.hide();
    sound_.clear();
}

void WorldMapScreen::reveal(const std::vector<std::string>& pathIds) {
    for (const std::string& id : pathIds) revealQueue_.push_back(id);
    if (!revealQueue_.empty()) revealCells_ = revealTick_ = 0;
}

std::array<int, 2> WorldMapScreen::marioPixel() const {
    if (!map_ || !progress_) return {0, 0};
    if (walking_ && route_.size() >= 2) {
        const int seg = std::min(static_cast<int>(route_.size()) - 2, walkFrame_ / kStepFrames);
        const int t = walkFrame_ - seg * kStepFrames;
        const auto& a = route_[static_cast<size_t>(seg)];
        const auto& b = route_[static_cast<size_t>(seg) + 1];
        return {cellX(a[0]) + (cellX(b[0]) - cellX(a[0])) * std::min(t, kStepFrames) / kStepFrames + kCell / 2,
                cellY(a[1]) + (cellY(b[1]) - cellY(a[1])) * std::min(t, kStepFrames) / kStepFrames + kCell / 2};
    }
    const worldmap::Area& a = areaRef();
    const int ni = a.nodeIndex(progress_->node);
    if (ni < 0) return {0, 0};
    const auto& n = a.nodes[static_cast<size_t>(ni)];
    return {cellX(n.x) + kCell / 2, cellY(n.y) + kCell / 2};
}

bool WorldMapScreen::startWalk(int dir) {
    bool rev = false;
    const worldmap::Area& a = areaRef();
    const int pi = worldmap::pathFrom(a, *progress_, progress_->node, dir, rev);
    if (pi < 0) return false;
    const worldmap::Path& p = a.paths[static_cast<size_t>(pi)];
    route_ = worldmap::route(a, p, rev);
    target_ = worldmap::walkTarget(p, rev);
    walking_ = route_.size() >= 2;
    walkFrame_ = 0;
    if (route_.size() >= 2 && route_[1][0] != route_[0][0]) facing_ = route_[1][0] > route_[0][0] ? 1 : -1;
    return walking_;
}

int WorldMapScreen::world() const { return map_ && progress_ && !map_->areas.empty() ? std::max(1, areaRef().world) : 1; }

void WorldMapScreen::openShop() {
    if (!shop_) return;
    shopOpen_ = true;
    menuOpen_ = false;
    shopRow_ = shopCol_ = 0;
    shopClickRow_ = -1;
    shopMsg_.clear();
    sound_ = MenuSound::Confirm;
}

WorldMapScreen::Action WorldMapScreen::shopAct(int row, int col) {
    const std::vector<mapshop::Item>& items = mapshop::catalog();
    if (!shop_ || row < 0 || row >= static_cast<int>(items.size())) return Action::None;
    const mapshop::Item& it = items[static_cast<size_t>(row)];
    auto say = [&](std::string text, bool bad) {
        shopMsg_ = std::move(text);
        shopMsgBad_ = bad;
        shopMsgAt_ = anim::now();
    };
    if (col == 1 && it.kind == mapshop::Kind::Card) {  // Use: pick the card for the next course (again = put it back)
        if (!mapshop::arm(*shop_, shop_->armedCard == it.bit ? 0 : it.bit)) {
            say("Buy a " + it.name + " card first", true);
            sound_ = MenuSound::Move;
            return Action::None;
        }
        say(shop_->armedCard ? it.name + " is ready for your next course!" : "No card picked", false);
        sound_ = MenuSound::Confirm;
        return Action::ShopChanged;
    }
    const std::string why = mapshop::whyNot(*shop_, it, world());
    if (!why.empty()) {
        say(why, true);
        sound_ = MenuSound::Move;
        return Action::None;
    }
    bankBefore_ = shop_->bank;
    spendAmount_ = mapshop::price(it, world());
    spendRow_ = row;
    spendAt_ = anim::now();
    mapshop::buy(*shop_, it, world());
    hud_.lives = shop_->lives;
    say(it.kind == mapshop::Kind::Life ? "1UP!" : "Got a " + it.name + " card! Pick Use to take it along.", false);
    sound_ = it.kind == mapshop::Kind::Life ? "1UP" : "Coin";
    return Action::ShopChanged;
}

WorldMapScreen::Action WorldMapScreen::update(const UiInput& in) {
    const std::string hover = hoverSound_;  // from pointer(): plays once
    hoverSound_.clear();
    sound_.clear();
    ++frame_;
    if (!map_ || !progress_ || map_->areas.empty()) return in.cancel ? Action::Quit : Action::None;
    const int cx = clickX_, cy = clickY_;
    clickX_ = clickY_ = -1;
    if (!revealQueue_.empty()) {  // an event drawing in new paths: nothing else moves
        if (++revealTick_ >= kRevealFrames) {
            revealTick_ = 0;
            ++revealCells_;
            sound_ = "MenuTok";
            const worldmap::Area& a = areaRef();
            for (const worldmap::Path& p : a.paths)
                if (p.id == revealQueue_.front() && revealCells_ > static_cast<int>(p.cells.size()) + 1) {
                    revealQueue_.erase(revealQueue_.begin());
                    revealCells_ = 0;
                    break;
                }
            if (!revealQueue_.empty()) {  // an id not in this area: drop it
                bool known = false;
                for (const worldmap::Path& p : a.paths) known = known || p.id == revealQueue_.front();
                if (!known) revealQueue_.erase(revealQueue_.begin());
            }
        }
        return Action::None;
    }
    if (walking_) {
        ++walkFrame_;
        const int seg = walkFrame_ / kStepFrames;
        if (seg < static_cast<int>(route_.size()) - 1) {
            const auto& a = route_[static_cast<size_t>(seg)];
            const auto& b = route_[static_cast<size_t>(seg) + 1];
            if (b[0] != a[0]) facing_ = b[0] > a[0] ? 1 : -1;
        }
        if (seg >= static_cast<int>(route_.size()) - 1) {
            walking_ = false;
            progress_->node = target_;
        }
        return Action::None;
    }
    if (menuOpen_) {
        UiInput menuIn = in;
        if (menuClick_) menuIn.confirm = true;  // a click on a button of the map menu
        menuClick_ = false;
        const UiMenu::Event e = menu_.update(menuIn);
        cue(e);
        if (e == UiMenu::Event::None) sound_ = hover;
        if (e == UiMenu::Event::Cancelled) { menuOpen_ = false; return Action::None; }
        if (e != UiMenu::Event::Activated) return Action::None;
        menuOpen_ = false;
        if (menu_.focus() == 0) return Action::Save;
        if (menu_.focus() == 1) { openShop(); return Action::None; }
        if (menu_.focus() == 3) return Action::Quit;
        return Action::None;
    }
    if (shopOpen_) {  // the Shop panel has the input
        const int rows = static_cast<int>(mapshop::catalog().size());
        if (in.cancel || shopCloseClick_) {
            shopOpen_ = shopCloseClick_ = false;
            shopClickRow_ = -1;
            sound_ = MenuSound::Move;
            return Action::None;
        }
        if (shopClickRow_ >= 0) {
            const int row = shopClickRow_, col = shopClickCol_;
            shopClickRow_ = -1;
            shopRow_ = row;
            shopCol_ = col;
            return shopAct(row, col);
        }
        auto isCard = [&](int row) { return mapshop::catalog()[static_cast<size_t>(row)].kind == mapshop::Kind::Card; };
        if (in.up || in.down) {
            shopRow_ = (shopRow_ + (in.down ? 1 : -1) + rows) % rows;
            if (!isCard(shopRow_)) shopCol_ = 0;
            sound_ = MenuSound::Move;
        } else if ((in.left || in.right) && isCard(shopRow_) && shopCol_ != (in.right ? 1 : 0)) {
            shopCol_ = in.right ? 1 : 0;
            sound_ = MenuSound::Move;
        } else if (in.confirm) {
            return shopAct(shopRow_, shopCol_);
        } else if (sound_.empty()) {
            sound_ = hover;
        }
        return Action::None;
    }
    if (shopPillClick_) {
        shopPillClick_ = false;
        openShop();
        return Action::None;
    }
    if (in.cancel) {
        menuOpen_ = true;
        menu_.setFocus(2);
        sound_ = "Pause";
        return Action::None;
    }
    const worldmap::Area& a = areaRef();
    // Mouse / touch: Mario's node = Enter; the far node of an open path from here = walk there.
    bool confirm = in.confirm || confirmClick_;  // the level card is clickable too
    confirmClick_ = false;
    if (cx >= 0) {
        const int col = cx / kCell, row = (cy - kTop) / kCell;
        const int ni = a.nodeIndex(progress_->node);
        if (ni >= 0 && a.nodes[static_cast<size_t>(ni)].x == col && a.nodes[static_cast<size_t>(ni)].y == row) confirm = true;
        else
            for (int dir = 0; dir < 4; ++dir) {
                bool rev = false;
                const int pi = worldmap::pathFrom(a, *progress_, progress_->node, dir, rev);
                if (pi < 0) continue;
                const int ti = a.nodeIndex(worldmap::walkTarget(a.paths[static_cast<size_t>(pi)], rev));
                if (ti >= 0 && a.nodes[static_cast<size_t>(ti)].x == col && a.nodes[static_cast<size_t>(ti)].y == row) {
                    startWalk(dir);
                    return Action::None;
                }
            }
    }
    const int dir = in.up ? 0 : in.right ? 1 : in.down ? 2 : in.left ? 3 : -1;
    if (dir >= 0) {
        if (startWalk(dir)) return Action::None;
        return Action::None;
    }
    if (!confirm) return Action::None;
    const int ni = a.nodeIndex(progress_->node);
    if (ni < 0) return Action::None;
    const worldmap::Node& n = a.nodes[static_cast<size_t>(ni)];
    if (n.playable() && !n.course.empty()) {
        course_ = n.course;
        sound_ = MenuSound::Confirm;
        return Action::Play;
    }
    if ((n.type == NodeType::Pipe || n.type == NodeType::Start) && !n.to.empty()) {
        int area = 0;
        std::string node;
        if (worldmap::parseLink(n.to, area, node) && area < static_cast<int>(map_->areas.size())) {
            progress_->area = area;
            const worldmap::Area& to = map_->areas[static_cast<size_t>(area)];
            progress_->node = to.nodeIndex(node) >= 0 ? node : to.nodes[static_cast<size_t>(to.startNode())].id;
            sound_ = "PipeEnter";
            return Action::Warp;
        }
    }
    if (n.type == NodeType::ToadHouse && !progress_->done.count(n.id)) {
        sound_ = MenuSound::Confirm;
        return Action::ToadHouse;
    }
    return Action::None;
}

void WorldMapScreen::pointer(int x, int y, bool click) {
    advui::toKit(x, y, ptrX_, ptrY_);
    if (walking_ || !revealQueue_.empty()) return;
    if (shopOpen_) {  // the Shop's buttons: hover moves the focus, a click acts; Close
        if (!hits_.valid) return;
        for (int i = 0; i < hits_.shopRows; ++i)
            for (int c = 0; c < 2; ++c) {
                const kit::FRect& b = c == 0 ? hits_.shopBuy[i] : hits_.shopUse[i];
                if (b.w <= 0 || !b.contains(ptrX_, ptrY_)) continue;
                if (shopRow_ != i || shopCol_ != c) { shopRow_ = i; shopCol_ = c; hoverSound_ = MenuSound::Move; }
                if (click) { shopClickRow_ = i; shopClickCol_ = c; }
                return;
            }
        if (click && hits_.shopClose.contains(ptrX_, ptrY_)) shopCloseClick_ = true;
        return;
    }
    if (menuOpen_) {  // the map menu's buttons: hover focuses, a click activates
        if (!hits_.valid) return;
        for (int i = 0; i < kMenuItems; ++i)
            if (hits_.btn[i].contains(ptrX_, ptrY_)) {
                if (menu_.focus() != i) { menu_.setFocus(i); hoverSound_ = MenuSound::Move; }
                if (click) menuClick_ = true;
                return;
            }
        return;
    }
    if (!click) return;
    if (hits_.valid && hits_.shopPill.w > 0 && hits_.shopPill.contains(ptrX_, ptrY_)) {  // the Shop pill
        shopPillClick_ = true;
        return;
    }
    if (hits_.valid && hits_.card.w > 0 && hits_.card.contains(ptrX_, ptrY_)) {  // the card of the level Mario stands on
        confirmClick_ = true;
        return;
    }
    clickX_ = x;
    clickY_ = y;
}

std::string WorldMapScreen::nodeLabel(const worldmap::Node& n) const {
    const std::string world = std::to_string(areaRef().world);
    switch (n.type) {
    case NodeType::Start: return "WORLD " + world;
    case NodeType::ToadHouse: return "TOAD HOUSE";
    case NodeType::Pipe: return "WORLD " + world + "  PIPE";
    case NodeType::Switch: return n.color + " SWITCH";
    default: return n.course.empty() ? "WORLD " + world : "WORLD " + n.course;
    }
}

void WorldMapScreen::drawPiece(SDL_Renderer* r, const std::string& name, int x, int y, bool flip) const {
    // (x, y) = bottom centre on screen; the piece is drawn at 2x.
    const auto it = pieces_.find(name);
    if (it == pieces_.end()) return;
    if (!tex_ && !artPng_.empty()) tex_ = vfs::loadTexture(r, artPng_);
    if (!tex_) return;
    const SDL_Rect src = it->second;
    const SDL_Rect dst{x - src.w, y - src.h * 2, src.w * 2, src.h * 2};
    SDL_RenderCopyEx(r, tex_, &src, &dst, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

std::vector<std::vector<std::array<int, 2>>> WorldMapScreen::visibleRuns() const {
    // Open paths (the one being revealed only up to revealCells_), each in route order from the node that opened it.
    const worldmap::Area& a = areaRef();
    std::vector<std::vector<std::array<int, 2>>> runs;
    for (const worldmap::Path& p : a.paths) {
        if (!worldmap::pathOpen(p, *progress_)) continue;
        const auto q = std::find(revealQueue_.begin(), revealQueue_.end(), p.id);
        auto cells = worldmap::route(a, p, p.unlockNode == p.to);
        if (q != revealQueue_.end()) {
            if (q != revealQueue_.begin()) continue;  // still waiting its turn
            cells.resize(std::min<size_t>(cells.size(), static_cast<size_t>(std::max(0, revealCells_))));
        }
        runs.push_back(cells);
    }
    return runs;
}

void WorldMapScreen::buildTerrain(SDL_Renderer* r) const {
    const worldmap::Area& a = areaRef();
    const auto runs = visibleRuns();
    std::string key = std::to_string(progress_->area) + "|";
    for (const auto& run : runs) key += std::to_string(run.size()) + ",";
    if (terrainTex_ && key == terrainKey_) return;
    terrainKey_ = key;
    constexpr int C = 8;  // GBC pixels per cell
    const int W = a.width() * C, H = a.height() * C;
    if (W <= 0 || H <= 0) return;
    auto argb = [](SDL_Color c) { return 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b; };
    const uint32_t black = 0xFF000000u, grass = argb(kGrass), sand = argb(kSand), edge = argb(kEdge), foamW = argb(kWhite),
                   foamB = argb(kLight), water0 = argb(kWater);
    auto piecePx = [&](const char* name, int x, int y, uint32_t def) -> uint32_t {
        const auto it = pieces_.find(name);
        if (it == pieces_.end() || artPx_.empty()) return def;
        const SDL_Rect& rc = it->second;
        const int px = rc.x + ((x % rc.w) + rc.w) % rc.w, py = rc.y + ((y % rc.h) + rc.h) % rc.h;
        if (px < 0 || py < 0 || px >= artW_ || py >= artH_) return def;
        const uint32_t v = artPx_[static_cast<size_t>(py) * artW_ + px];
        return (v >> 24) ? (v | 0xFF000000u) : def;
    };
    auto cellAt = [&](int px, int py) { return a.cell(px < 0 ? -1 : px / C, py < 0 ? -1 : py / C); };
    // Solid = land or cliff, with the convex corners of every solid cell rounded off (the DX coast shape).
    std::vector<uint8_t> solid(static_cast<size_t>(W) * H, 0);
    auto isSolidCell = [&](int cx, int cy) {
        const char c = a.cell(cx, cy);
        return c == 'g' || c == 's' || c == 'c';
    };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int cx = x / C, cy = y / C, lx = x % C, ly = y % C;
            if (!isSolidCell(cx, cy)) continue;
            bool cut = false;
            for (int sx : {-1, 1})
                for (int sy : {-1, 1}) {
                    const int dx = sx < 0 ? lx : C - 1 - lx, dy = sy < 0 ? ly : C - 1 - ly;  // distance from that corner
                    if (dx + dy >= 3) continue;
                    if (!isSolidCell(cx + sx, cy) && !isSolidCell(cx, cy + sy) && !isSolidCell(cx + sx, cy + sy)) cut = true;
                }
            solid[static_cast<size_t>(y) * W + x] = cut ? 0 : 1;
        }
    auto S = [&](int x, int y) { return x >= 0 && y >= 0 && x < W && y < H && solid[static_cast<size_t>(y) * W + x]; };
    std::vector<uint32_t> px(static_cast<size_t>(W) * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            uint32_t c;
            if (!S(x, y)) {
                c = seaPixel(x, y);
                // Coast: a black line round the land, and a scallop (every other pair of pixels) one further out.
                if (S(x - 1, y) || S(x + 1, y) || S(x, y - 1) || S(x, y + 1)) c = black;
                else if ((S(x, y + 2) && (x / 2) % 2 == 0) || (S(x - 2, y) && (y / 2) % 2 == 0) || (S(x + 2, y) && (y / 2) % 2 == 0))
                    c = black;
                else if (S(x, y - 2) && cellAt(x, y - 2) == 'c') c = (x / 2) % 2 ? foamW : foamB;  // foam under a cliff
                (void)water0;
            } else if (cellAt(x, y) == 'c') {
                int top = y;  // the cliff's first row in this column: the stripes start there
                while (top > 0 && cellAt(x, top - 1) == 'c') --top;
                const int d = y - top;
                if (d == 0 && cellAt(x, top - 1) != '~') c = (x % 4) < 2 ? black : grass;  // the grass lip over the cliff
                else c = cliffPixel(x, d);
            } else {
                c = cellAt(x, y) == 's' ? sand : grass;
            }
            px[static_cast<size_t>(y) * W + x] = c;
        }
    // Paths: a brown 7 px brush, then a sand 5 px brush along each run (cell centres); bridges / ladders on water / cliff.
    auto brush = [&](int cx, int cy, int rad, uint32_t col) {
        for (int y = cy - rad; y <= cy + rad; ++y)
            for (int x = cx - rad; x <= cx + rad; ++x)
                if (x >= 0 && y >= 0 && x < W && y < H && cellAt(x, y) != '~' && cellAt(x, y) != 'c') px[static_cast<size_t>(y) * W + x] = col;
    };
    for (int pass = 0; pass < 2; ++pass)
        for (const auto& run : runs)
            for (size_t i = 0; i < run.size(); ++i) {
                const int x0 = run[i][0] * C + C / 2 - 1, y0 = run[i][1] * C + C / 2 - 1;
                const bool more = i + 1 < run.size();
                const int x1 = more ? run[i + 1][0] * C + C / 2 - 1 : x0, y1 = more ? run[i + 1][1] * C + C / 2 - 1 : y0;
                const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
                for (int k = 0; k <= steps; ++k) {
                    const int x = steps ? x0 + (x1 - x0) * k / steps : x0, y = steps ? y0 + (y1 - y0) * k / steps : y0;
                    brush(x, y, pass == 0 ? 3 : 2, pass == 0 ? edge : sand);
                }
            }
    for (const auto& run : runs)
        for (const auto& c : run) {
            const char t = a.cell(c[0], c[1]);
            if (t != '~' && t != 'c') continue;
            const char* name = t == '~' ? "bridge" : "ladder";
            for (int y = 0; y < C; ++y)
                for (int x = 0; x < C; ++x)
                    px[static_cast<size_t>(c[1] * C + y) * W + c[0] * C + x] = piecePx(name, x, y + (t == '~' ? 1 : 0), t == '~' ? 0xFFFFB43Cu : edge);
        }
    if (terrainTex_) SDL_DestroyTexture(terrainTex_);
    terrainTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
    if (terrainTex_) SDL_UpdateTexture(terrainTex_, nullptr, px.data(), W * 4);
}

void WorldMapScreen::drawNode(SDL_Renderer* r, const UiSkin& skin, const worldmap::Node& n) const {
    const int cx = cellX(n.x) + kCell / 2, bottom = cellY(n.y) + kCell;
    const bool done = progress_->done.count(n.id) > 0;
    const bool art = !pieces_.empty();
    switch (n.type) {
    case NodeType::Level: {
        const char* dot = done ? "dot_blue" : n.secret ? "dot_red" : "dot_yellow";
        if (art) drawPiece(r, dot, cx, bottom - 6 + (done ? 2 : 0));
        else fill(r, done ? SDL_Color{80, 80, 255, 255} : n.secret ? SDL_Color{255, 0, 0, 255} : SDL_Color{255, 171, 0, 255}, cx - 6, bottom - 14, 12, 12);
        break;
    }
    case NodeType::Castle:
    case NodeType::Fortress: {
        const char* name = n.type == NodeType::Castle ? "castle" : "fortress";
        if (art && done) {  // destroyed: the lower part only, darker (stays that way)
            const auto it = pieces_.find(name);
            if (it != pieces_.end() && tex_) {
                SDL_Rect src = it->second;
                const int keep = src.h * 2 / 5;
                src.y += src.h - keep;
                src.h = keep;
                const SDL_Rect dst{cx - src.w, bottom - 2 - keep * 2, src.w * 2, keep * 2};
                SDL_SetTextureColorMod(tex_, 0x90, 0x90, 0x90);
                SDL_RenderCopy(r, tex_, &src, &dst);
                SDL_SetTextureColorMod(tex_, 0xFF, 0xFF, 0xFF);
            }
        } else if (art) {
            drawPiece(r, name, cx, bottom);
        } else {
            fill(r, kEdge, cx - 10, bottom - (done ? 8 : 24), 20, done ? 8 : 24);
        }
        break;
    }
    case NodeType::Pipe:
        if (art) drawPiece(r, "pipe", cx, bottom - 1);
        else fill(r, SDL_Color{80, 120, 255, 255}, cx - 8, bottom - 16, 16, 14);
        break;
    case NodeType::ToadHouse:
        if (art && tex_ && done) SDL_SetTextureColorMod(tex_, 0xA0, 0xA0, 0xA0);
        if (art) drawPiece(r, "toad_house", cx, bottom);
        else fill(r, SDL_Color{255, 80, 80, 255}, cx - 8, bottom - 16, 16, 14);
        if (art && tex_) SDL_SetTextureColorMod(tex_, 0xFF, 0xFF, 0xFF);
        break;
    case NodeType::Start:
        if (art) drawPiece(r, "dot_blue", cx, bottom - 6);
        else fill(r, SDL_Color{80, 80, 255, 255}, cx - 6, bottom - 14, 12, 12);
        break;
    case NodeType::Switch: {
        const bool on = progress_->switches.count(n.color) > 0;
        fill(r, SDL_Color{0, 0, 0, 255}, cx - 8, bottom - 16, 16, 14);
        fill(r, on ? SDL_Color{120, 120, 120, 255} : SDL_Color{255, 216, 0, 255}, cx - 6, bottom - 14, 12, 10);
        skin.text(r, "!", cx, bottom - 13, 0xFF000000, BitmapFont::Align::Center, false);
        break;
    }
    case NodeType::Junction: break;
    }
}

// A picture map's area (data-driven maps, e.g. one ripped from the player's own game): a dark backdrop, the area picture at a
// whole-number scale on its cell, and for every node that is done its cleared look cut from DoneImage (a 3 x 3 cell patch
// around the node: a dot changes colour, a castle its flag). The picture already shows the dots, castles and paths.
void WorldMapScreen::drawPictureArea(SDL_Renderer* r, const worldmap::Area& a) const {
    fill(r, SDL_Color{0x10, 0x10, 0x18, 255}, 0, 0, kW, 240);
    auto picture = [&](const std::string& file) -> SDL_Texture* {
        if (file.empty() || !map_) return nullptr;
        const std::string path = (fs::path(map_->dir) / file).string();
        auto it = pictures_.find(path);
        if (it == pictures_.end()) it = pictures_.emplace(path, vfs::loadTexture(r, path)).first;
        if (it->second) SDL_SetTextureScaleMode(it->second, SDL_ScaleModeNearest);
        return it->second;
    };
    SDL_Texture* t = picture(a.image);
    if (!t) return;
    int w = 0, h = 0;
    SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
    const int s = a.imageScale, ox = cellX(a.imageX), oy = cellY(a.imageY);
    const SDL_Rect dst{ox, oy, w * s, h * s};
    SDL_RenderCopy(r, t, nullptr, &dst);
    SDL_Texture* d = picture(a.doneImage);
    if (!d || !progress_) return;
    const int cell = kCell / s;  // one cell in picture pixels
    for (const worldmap::Node& n : a.nodes) {
        if (n.hidden || progress_->done.count(n.id) == 0) continue;
        SDL_Rect src{(n.x - a.imageX - 1) * cell, (n.y - a.imageY - 2) * cell, 3 * cell, 3 * cell};
        SDL_Rect clip{0, 0, w, h};
        if (!SDL_IntersectRect(&src, &clip, &src)) continue;
        const SDL_Rect to{ox + src.x * s, oy + src.y * s, src.w * s, src.h * s};
        SDL_RenderCopy(r, d, &src, &to);
    }
}

void WorldMapScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    // The whole map (terrain, sprites, HUD) is drawn into one 416 x 240 picture first, then shown at the largest whole-number
    // pixel scale that fits the window, centred, with the sea tiled around it: crisp pixels, no seams between cells.
    if (!canvas_) canvas_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, kW, 240);
    if (!canvas_ || !map_ || !progress_ || map_->areas.empty()) {
        drawEmpty(r, skin);
        return;
    }
    SDL_Texture* oldTarget = SDL_GetRenderTarget(r);
    SDL_Rect oldView, oldClip;
    float sx = 1, sy = 1;
    SDL_RenderGetViewport(r, &oldView);
    SDL_RenderGetClipRect(r, &oldClip);
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_SetRenderTarget(r, canvas_);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, 1, 1);
    SDL_RenderSetClipRect(r, nullptr);
    drawCanvas(r, skin);
    SDL_SetRenderTarget(r, oldTarget);
    // Back on the screen, in its real pixels.
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, 1, 1);
    SDL_RenderSetClipRect(r, nullptr);
    int ow = 0, oh = 0;
    if (oldTarget) SDL_QueryTexture(oldTarget, nullptr, nullptr, &ow, &oh);
    else SDL_GetRendererOutputSize(r, &ow, &oh);
    const int k = std::max(1, std::min(ow / kW, oh / 240));
    const int mx = (ow - kW * k) / 2, my = (oh - 240 * k) / 2;
    if (!seaTex_) {
        std::vector<uint32_t> tile(64);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) tile[static_cast<size_t>(y * 8 + x)] = seaPixel(x, y);
        seaTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 8, 8);
        if (seaTex_) SDL_UpdateTexture(seaTex_, nullptr, tile.data(), 32);
    }
    const int t = 8 * 2 * k;  // the sea tile at the map's own scale (cells are 16 px = 8 GBC px at 2x)
    if (seaTex_)
        for (int y = ((my % t) + t) % t - t; y < oh; y += t)
            for (int x = ((mx % t) + t) % t - t; x < ow; x += t) {
                const SDL_Rect d{x, y, t, t};
                SDL_RenderCopy(r, seaTex_, nullptr, &d);
            }
    const SDL_Rect dst{mx, my, kW * k, 240 * k};
    SDL_RenderCopy(r, canvas_, nullptr, &dst);
    SDL_RenderSetScale(r, sx, sy);
    SDL_RenderSetViewport(r, &oldView);
    SDL_RenderSetClipRect(r, oldClip.w > 0 ? &oldClip : nullptr);
    drawOverlay(r, skin, mx, my, k);  // the HUD strip, the level card and the menu: kit pieces over the map picture
}

void WorldMapScreen::drawCanvas(SDL_Renderer* r, const UiSkin& skin) const {
    if (!map_ || !progress_ || map_->areas.empty()) return;
    const worldmap::Area& a = areaRef();
    // Sea behind everything on the canvas (the HUD rows and below the map).
    if (!seaTex_) {
        std::vector<uint32_t> tile(64);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) tile[static_cast<size_t>(y * 8 + x)] = seaPixel(x, y);
        seaTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 8, 8);
        if (seaTex_) SDL_UpdateTexture(seaTex_, nullptr, tile.data(), 32);
    }
    if (a.picture()) {
        drawPictureArea(r, a);
    } else {
    if (seaTex_)
        for (int y = 0; y < 240; y += kCell)
            for (int x = 0; x < kW; x += kCell) {
                const SDL_Rect d{x, y, kCell, kCell};
                SDL_RenderCopy(r, seaTex_, nullptr, &d);
            }
    buildTerrain(r);
    if (terrainTex_) {
        const SDL_Rect dst{0, kTop, a.width() * kCell, a.height() * kCell};
        SDL_RenderCopy(r, terrainTex_, nullptr, &dst);
    }
    // Decor and nodes, back to front (by row).
    struct Item { int y; int kind; size_t i; };
    std::vector<Item> items;
    for (size_t i = 0; i < a.decor.size(); ++i) items.push_back({a.decor[i].y + (a.decor[i].type == "HillBig" ? 1 : a.decor[i].type == "HillSmall" ? 1 : 0), 0, i});
    for (size_t i = 0; i < a.nodes.size(); ++i) items.push_back({a.nodes[i].y, 1, i});
    std::stable_sort(items.begin(), items.end(), [](const Item& p, const Item& q) { return p.y < q.y; });
    for (const Item& it : items) {
        if (it.kind == 1) { drawNode(r, skin, a.nodes[it.i]); continue; }
        const worldmap::Decor& d = a.decor[it.i];
        const std::string name = d.type == "HillBig" ? "hill_big" : d.type == "HillSmall" ? "hill_small" : "rock";
        const int w = d.type == "HillBig" ? 2 : 1, h = d.type == "Rock" ? 1 : 2;
        if (!pieces_.empty()) drawPiece(r, name, cellX(d.x) + w * kCell / 2, cellY(d.y) + h * kCell);
        else fill(r, d.type == "Rock" ? SDL_Color{255, 180, 60, 255} : kDark, cellX(d.x) + 2, cellY(d.y) + 2, w * kCell - 4, h * kCell - 4);
    }
    }
    // Mario: the map sprite, flipped every few frames while he walks; a 1 px bob when he stands (ours).
    const auto m = marioPixel();
    const bool step = walking_ && (walkFrame_ / 6) % 2 == 1;
    const int bob = !walking_ && (frame_ / 24) % 2 == 1 ? 1 : 0;
    if (!mario_.frames.empty()) {
        const int walkFrames = std::max(1, std::min(3, static_cast<int>(mario_.frames.size()) - 1));
        const int f = std::min(walking_ ? 1 + (walkFrame_ / 5) % walkFrames : 0, static_cast<int>(mario_.frames.size()) - 1);
        const SpriteFrame& fr = mario_.frames[static_cast<size_t>(f)];
        if (SDL_Texture* t = skin.textures().get(mario_.image)) {
            const SDL_Rect src{fr.x, fr.y, fr.w, fr.h};
            const bool left = facing_ < 0;
            const int ox = static_cast<int>(fr.ox), oy = static_cast<int>(fr.oy);
            // At 2x like every other map piece (the cells are 8 GBC pixels drawn at 2x): Mario stands about a cell and a half tall.
            const SDL_Rect dst{m[0] - 2 * (left ? fr.w - ox : ox), m[1] + 4 - bob - 2 * oy, fr.w * 2, fr.h * 2};
            SDL_RenderCopyEx(r, t, &src, &dst, 0, nullptr, left ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        }
    } else {
        fill(r, SDL_Color{255, 0, 0, 255}, m[0] - 5, m[1] - 18 - bob, 10, 8);
        fill(r, SDL_Color{0, 80, 255, 255}, m[0] - 5, m[1] - 10 - bob, 10, 10);
    }
}

// ================================================================ kit overlay (D13)
// The map picture stays; the HUD strip, the card of the level under Mario and the map menu are drawn with the D1 kit over it.

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kSmall = 13.0f / 3, kBody = 14.0f / 3;
Icon iconOfNode(NodeType t) {
    switch (t) {
    case NodeType::Castle: return Icon::Trophy;
    case NodeType::Fortress: return Icon::Skull;
    case NodeType::Pipe: return Icon::Door;
    case NodeType::ToadHouse: return Icon::Heart;
    case NodeType::Switch: return Icon::Star;
    case NodeType::Start: return Icon::Home;
    default: return Icon::Flag;
    }
}
}  // namespace

void WorldMapScreen::drawEmpty(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, L.bg);
    const FRect card{std::round(cv.w / 2 - 112), std::round(cv.h / 2 - 36), 224, 72};
    kit::panel(r, card);
    kit::icon(r, Icon::Warning, card.cx(), card.y + 18, 16, L.warn, true);
    kit::text(r, "No world map found", card.cx(), card.y + 30, 7, L.text, kit::Align::Center, kit::Weight::Heavy);
    kit::text(r, kit::fit("Ours/WorldMap/classic.json is missing", kSmall, card.w - 16, kit::Weight::Bold), card.cx(), card.y + 30 + kit::lineH(7) + 1, kSmall,
              L.textDim, kit::Align::Center, kit::Weight::Bold);
    kit::end(r);
}

void WorldMapScreen::drawOverlay(SDL_Renderer* r, const UiSkin& skin, int mx, int my, int k) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float s = cv.scale, unit = static_cast<float>(k) / s, px1 = 1.0f / s;
    const FRect map{static_cast<float>(mx) / s, static_cast<float>(my) / s, kW * unit, 240 * unit};  // the picture, in kit units
    const worldmap::Area& a = areaRef();
    const int ni = a.nodeIndex(progress_->node);
    const worldmap::Node* node = ni >= 0 ? &a.nodes[static_cast<size_t>(ni)] : nullptr;
    Hits h;

    // --- HUD strip: where Mario is, the player, lives, coins, score
    {
        const FRect strip{map.x + 6, map.y + 4, map.w - 12, std::min(22.0f, kTop * unit - 6)};
        kit::shadow(r, strip, kit::rCard, 1);
        kit::roundFill(r, strip, kit::rCard, kit::withAlpha(L.window, 0.93f));
        kit::roundFrame(r, strip, kit::rCard, px1, L.rim);
        const float cy = strip.cy(), size = 5.4f;
        struct Stat { Icon g; std::string v; kit::Argb c; };
        const Stat stats[3] = {{Icon::Heart, std::to_string(hud_.lives), L.danger}, {Icon::Coin, std::to_string(hud_.coins), L.warn},
                               {Icon::Star, advui::withCommas(hud_.score), L.accent}};
        float gx = strip.r() - 9;  // the right group, built from the right
        for (int i = 2; i >= 0; --i) {
            const float w = kit::textW(stats[i].v, size, kit::Weight::Bold);
            kit::textMid(r, stats[i].v, gx, strip.y, strip.h, size, L.text, kit::Align::Right, kit::Weight::Bold);
            kit::icon(r, stats[i].g, gx - w - 6, cy, 7.5f, stats[i].c, true);
            gx -= w + 6 + 4 + 9;
        }
        const std::string label = walking_ || !node ? a.name : nodeLabel(*node);
        const float lx = strip.x + 8;
        kit::icon(r, Icon::Flag, lx + 4, cy, 8, L.accent, true);
        const std::string shown = kit::fit(label, 6.0f, gx - lx - 24, kit::Weight::Heavy);
        kit::textMid(r, shown, lx + 12, strip.y, strip.h, 6.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
        const float lend = lx + 12 + kit::textW(shown, 6.0f, kit::Weight::Heavy);
        const float pw = kit::textW(hud_.player, kSmall, kit::Weight::Bold);
        if (strip.cx() - pw / 2 > lend + 12 && strip.cx() + pw / 2 < gx - 12)
            kit::textMid(r, hud_.player, strip.cx(), strip.y, strip.h, kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
    }

    // --- the card of the level Mario stands on
    bool card = false;
    if (!walking_ && node && revealQueue_.empty() && !menuOpen_ && !shopOpen_) {
        const worldmap::Node& n = *node;
        std::string line;
        const bool cleared = progress_->done.count(n.id) > 0;
        const char* act = "Play";
        if (n.playable() && !n.course.empty()) {
            auto it = previewCache_.find(n.course);
            if (it == previewCache_.end()) it = previewCache_.emplace(n.course, preview_ ? preview_(n.course) : n.course).first;
            line = it->second;
            if (cleared) act = "Replay";
        } else if (n.type == NodeType::ToadHouse) {
            line = cleared ? "Toad house (visited)" : "Toad house: a free 1UP";
            act = "Enter";
        } else if (!n.to.empty()) {
            int toArea = 0;
            std::string toNode;
            if (worldmap::parseLink(n.to, toArea, toNode) && toArea < static_cast<int>(map_->areas.size()))
                line = "Go to " + map_->areas[static_cast<size_t>(toArea)].name;
            act = "Warp";
        }
        if (!line.empty()) {
            card = true;
            if (cardNode_ != n.id) { cardNode_ = n.id; cardAt_ = anim::now(); }
            const float since = anim::now() - cardAt_;
            const float rise = anim::reduceMotion() ? 0.0f : (1 - anim::kOut.at(std::clamp(since / 0.24f, 0.0f, 1.0f))) * 8;
            kit::Opacity op(anim::reduceMotion() ? 1.0f : std::clamp(since / 0.12f, 0.0f, 1.0f));
            const float w = std::min(310.0f, map.w - 20), ch = 32;
            const FRect c{std::round(map.cx() - w / 2), std::round(map.b() - ch - 5 * unit + rise), w, ch};
            h.card = c;
            kit::window(r, c);
            const FRect tile{c.x + 6, c.cy() - 10.5f, 21, 21};
            kit::roundFill(r, tile, kit::rSmall, kit::withAlpha(L.accent, 0.2f));
            kit::icon(r, iconOfNode(n.type), tile.cx(), tile.cy(), 12.5f, L.accent, true);
            const float tx = tile.r() + 8;
            const FRect btn{c.r() - 8 - 52, c.cy() - 8, 52, 16};
            const std::string title = kit::fit(nodeLabel(n), 6.4f, btn.x - tx - 8 - (cleared ? 44.0f : 0.0f), kit::Weight::Heavy);
            const float blockH = kit::lineH(6.4f) + 1 + kit::lineH(kBody);
            const float ty = c.cy() - blockH / 2;
            kit::text(r, title, tx, ty, 6.4f, L.text, kit::Align::Left, kit::Weight::Heavy);
            if (cleared && n.playable())
                kit::badge(r, {tx + kit::textW(title, 6.4f, kit::Weight::Heavy) + 6, ty + (kit::lineH(6.4f) - 9) / 2, kit::textW("CLEARED", 11.0f / 3, kit::Weight::Heavy) + 8, 9}, "CLEARED", L.ok, L.inkDark);
            kit::text(r, kit::fit(line, kBody, btn.x - tx - 8), tx, ty + kit::lineH(6.4f) + 1, kBody, L.textSoft);
            kit::button(r, anim::id("map.card"), btn, act, true, {c.contains(ptrX_, ptrY_), false, false, false}, act[0] == 'W' ? Icon::Door : Icon::Play, kSmall);
        }
    }
    if (!card) cardNode_.clear();

    // --- the Shop pill under the top bar, with the banked coins
    if (shop_ && !menuOpen_ && !shopOpen_) {
        const std::string label = "Shop  " + std::to_string(shop_->bank);
        const float pw = kit::textW(label, kSmall, kit::Weight::Bold) + 26;
        const FRect pill{std::round(map.r() - 6 - pw), std::round(map.y + 4 + std::min(22.0f, kTop * unit - 6) + 4), pw, 15};
        h.shopPill = pill;
        kit::button(r, anim::id("map.shop"), pill, label, false, {pill.contains(ptrX_, ptrY_), false, false, false}, Icon::Shop, kSmall);
    }
    if (shopOpen_) drawShop(r, map);

    // --- the map menu: Save / Shop / Continue / Quit
    const float o = anim::ease(anim::id("map.menu"), menuOpen_ ? 1.0f : 0.0f, anim::kGentle);
    if (o > 0.01f) {
        const float oc = std::clamp(o, 0.0f, 1.0f);
        kit::Opacity op(oc);
        kit::scrim(r, 0.5f);
        const float W = std::min(168.0f, cv.w - 24), btnH = 17, gap = 4, topH = 22, footH = 16;
        const float H = topH + 8 + kMenuItems * btnH + (kMenuItems - 1) * gap + 6 + footH;
        const FRect win{std::round(map.cx() - W / 2), std::round(cv.h / 2 - H / 2 + (1 - oc) * 4), W, H};
        kit::window(r, win, oc);
        kit::roundFill(r, {win.x, win.y, W, topH + kit::windowR()}, kit::windowR(), L.panelAlt);
        kit::fill(r, {win.x, win.y + topH, W, win.h - topH - kit::windowR()}, L.window);
        kit::fill(r, {win.x, win.y + topH - px1, W, px1}, L.border);
        kit::icon(r, Icon::Flag, win.x + 14, win.y + topH / 2, 9, L.accent, true);
        kit::textMid(r, "Map", win.x + 24, win.y, topH, 20.0f / 3, L.text, kit::Align::Left, kit::Weight::Heavy);
        const float cw = kit::textW(a.name, kSmall, kit::Weight::Bold) + 8;
        kit::chip(r, win.r() - 8 - cw, win.y + topH / 2 - 5, a.name, 0, kSmall);
        static const char* const labels[kMenuItems] = {"Save", "Shop", "Continue", "Quit"};
        const Icon glyphs[kMenuItems] = {Icon::Check, Icon::Shop, Icon::Play, Icon::Exit};
        for (int i = 0; i < kMenuItems; ++i) {
            const FRect b{win.x + 12, win.y + topH + 8 + static_cast<float>(i) * (btnH + gap), W - 24, btnH};
            h.btn[i] = b;
            const bool hov = b.contains(ptrX_, ptrY_) || menu_.focus() == i;
            kit::button(r, anim::id("map.btn", static_cast<uint32_t>(i) + 1), b, labels[i], i == 2, {hov, false, false, false}, glyphs[i], kBody);
        }
        kit::textMid(r, Prompt::fmt("{BACK}  back to the map"), win.cx(), win.b() - footH, footH, kSmall, L.textDim, kit::Align::Center, kit::Weight::Bold);
        if (menuOpen_) {
            rim_.to(h.btn[std::clamp(menu_.focus(), 0, kMenuItems - 1)], !rim_.shown());
            rim_.draw(r, kit::rSmall, cv.pixel);
        }
    }
    if (!menuOpen_ && !shopOpen_ && o < 0.5f) rim_.hide();
    h.valid = true;
    if (shopOpen_) {  // drawShop filled these into hits_ (it runs before h is copied): keep them
        h.shopWin = hits_.shopWin;
        h.shopClose = hits_.shopClose;
        h.shopRows = hits_.shopRows;
        for (int i = 0; i < kShopMaxRows; ++i) { h.shopBuy[i] = hits_.shopBuy[i]; h.shopUse[i] = hits_.shopUse[i]; }
    }
    hits_ = h;
    kit::end(r);
}

// The Shop panel (ours, 1.0 Beta 5.1): a kit window over the map. Header: "Shop", the world's prices note and the banked
// coins (counting down when something is bought); a row per item: its icon, name, how many are owned, the price chip, Buy,
// and for cards Use (Picked when it is the card for the next course). Footer: the last message, or how cards work. Buying
// sends a few coins flying from the bank to the row and flashes it.
void WorldMapScreen::drawShop(SDL_Renderer* r, const kit::FRect& map) const {
    const kit::Canvas& cv = kit::canvas();
    const kit::Look& L = kit::look();
    const std::vector<mapshop::Item>& items = mapshop::catalog();
    const int rows = std::min(static_cast<int>(items.size()), kShopMaxRows);
    const float now = anim::now(), since = now - spendAt_;
    kit::scrim(r, 0.55f);
    const float W = std::min(268.0f, cv.w - 16), rowH = cv.h < 260 ? 14.0f : 15.0f, topH = 22, footH = 18;
    const float H = topH + 4 + rows * rowH + 4 + footH;
    const FRect win{std::round(map.cx() - W / 2), std::round(std::max(4.0f, cv.h / 2 - H / 2)), W, H};
    kit::window(r, win, 1);
    kit::roundFill(r, {win.x, win.y, W, topH + kit::windowR()}, kit::windowR(), L.panelAlt);
    kit::fill(r, {win.x, win.y + topH, W, win.h - topH - kit::windowR()}, L.window);
    kit::icon(r, Icon::Shop, win.x + 13, win.y + topH / 2, 9, L.accent, true);
    kit::textMid(r, "Shop", win.x + 23, win.y, topH, 20.0f / 3, L.text, kit::Align::Left, kit::Weight::Heavy);
    kit::textMid(r, "World " + std::to_string(world()) + " prices", win.x + 23 + kit::textW("Shop", 20.0f / 3, kit::Weight::Heavy) + 8, win.y, topH,
                 kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    // The bank: counts down after a purchase, the coin icon pops.
    const bool spending = since >= 0 && since < 0.45f;
    const int shown = spending ? bankBefore_ - static_cast<int>(std::lround(spendAmount_ * anim::kOut.at(since / 0.45f))) : shop_->bank;
    const std::string bank = std::to_string(std::max(0, shown));
    const float bw = kit::textW(bank, kBody, kit::Weight::Heavy) + 22;
    const FRect bankChip{std::round(win.r() - 30 - bw), win.y + topH / 2 - 7, bw, 14};
    kit::roundFill(r, bankChip, 7, kit::withAlpha(L.warn, 0.18f));
    const float pop = spending ? 1.0f + 0.35f * std::sin(std::min(1.0f, since / 0.2f) * 3.14159f) : 1.0f;
    kit::icon(r, Icon::Coin, bankChip.x + 8, bankChip.cy(), 8 * pop, L.warn, true);
    kit::textMid(r, bank, bankChip.x + 15, bankChip.y, bankChip.h, kBody, L.text, kit::Align::Left, kit::Weight::Heavy);
    const FRect close{win.r() - 22, win.y + topH / 2 - 8, 16, 16};
    hits_.shopClose = close;
    kit::icon(r, Icon::Close, close.cx(), close.cy(), 9, close.contains(ptrX_, ptrY_) ? L.text : L.textDim, true);

    hits_.shopRows = rows;
    for (int i = 0; i < rows; ++i) {
        const mapshop::Item& it = items[static_cast<size_t>(i)];
        const FRect row{win.x + 6, win.y + topH + 4 + i * rowH, W - 12, rowH - 1};
        const bool focused = i == shopRow_;
        if (focused) kit::roundFill(r, row, kit::rSmall, kit::withAlpha(L.text, 0.07f));
        if (i == spendRow_ && since >= 0 && since < 0.35f) kit::roundFill(r, row, kit::rSmall, kit::withAlpha(L.ok, 0.3f * (1 - since / 0.35f)));
        const bool card = it.kind == mapshop::Kind::Card;
        bool pictured = false;
        if (card && !cards_.frames.empty()) {  // the card's own picture, face-on (Anthony row 39), else the star
            if (!cardsTex_) cardsTex_ = vfs::loadTexture(r, cards_.image);
            if (cardsTex_) {
                SDL_SetTextureScaleMode(cardsTex_, SDL_ScaleModeNearest);
                const float ch = row.h - 2, cw = ch * 34.0f / 42.0f;
                const abilities::Card c{it.bit, abilities::kindOf(it.bit), it.name};
                pictured = abilities::drawImprovedCard(r, cardsTex_, cards_, c, static_cast<int>(std::lround(row.x + 8 - cw / 2)),
                                                       static_cast<int>(std::lround(row.y + 1)), cw / 40.0f, ch / 42.0f);
            }
        }
        if (!pictured) kit::icon(r, card ? Icon::Star : Icon::Heart, row.x + 8, row.cy(), 8, card ? L.accent : L.danger, true);
        const int owned = card ? mapshop::cardCount(*shop_, it.bit) : shop_->lives;
        const std::string ownedText = card ? (owned ? "x" + std::to_string(owned) : "") : "x" + std::to_string(owned);
        // Right to left: Use (cards), Buy, the price.
        float x = row.r() - 2;
        hits_.shopUse[i] = {};
        if (card) {
            const bool picked = shop_->armedCard == it.bit;
            const FRect use{x - 40, row.y + 1, 40, row.h - 2};
            hits_.shopUse[i] = use;
            kit::button(r, anim::id("shop.use", static_cast<uint32_t>(i) + 1), use, picked ? "Picked" : "Use", picked,
                        {use.contains(ptrX_, ptrY_) || (focused && shopCol_ == 1), false, false, owned == 0}, picked ? Icon::Check : Icon::None, kSmall);
            x = use.x - 4;
        }
        const std::string why = mapshop::whyNot(*shop_, it, world());
        const FRect buy{x - 36, row.y + 1, 36, row.h - 2};
        hits_.shopBuy[i] = buy;
        kit::button(r, anim::id("shop.buy", static_cast<uint32_t>(i) + 1), buy, "Buy", why.empty(),
                    {buy.contains(ptrX_, ptrY_) || (focused && shopCol_ == 0), false, false, !why.empty()}, Icon::None, kSmall);
        const std::string price = std::to_string(mapshop::price(it, world()));
        const float pw = kit::textW(price, kSmall, kit::Weight::Heavy) + 14;
        const float px = buy.x - 6 - pw;
        kit::icon(r, Icon::Coin, px + 5, row.cy(), 6.5f, L.warn, true);
        kit::textMid(r, price, px + 11, row.y, row.h, kSmall, shop_->bank >= mapshop::price(it, world()) ? L.text : L.danger, kit::Align::Left,
                     kit::Weight::Heavy);
        const float nameX = row.x + 17, nameW = px - 8 - nameX - (ownedText.empty() ? 0 : kit::textW(ownedText, kSmall, kit::Weight::Bold) + 6);
        // The full name (row 39: never "..."): smaller on one line, else two lines.
        const kit::TitleFit nf = kit::fitLabel(it.name, nameW, kBody, kit::Weight::Bold, row.h >= 2 * kit::lineH(kBody * 0.7f) ? 2 : 1, 0.7f);
        float nameRight = nameX;
        {
            const float lh = kit::lineH(nf.size);
            float ly = row.y + (row.h - lh * static_cast<float>(nf.lines.size())) / 2.0f;
            for (const std::string& l : nf.lines) {
                kit::text(r, l, nameX, ly, nf.size, L.text, kit::Align::Left, kit::Weight::Bold);
                nameRight = std::max(nameRight, nameX + kit::textW(l, nf.size, kit::Weight::Bold));
                ly += lh;
            }
        }
        if (!ownedText.empty())
            kit::textMid(r, ownedText, nameRight + 5, row.y, row.h, kSmall, L.textDim, kit::Align::Left,
                         kit::Weight::Bold);
    }
    // Coins flying from the bank to the row just bought (a few, one after another, on an arc).
    if (since >= 0 && since < 0.6f && spendRow_ >= 0 && spendRow_ < rows) {
        const FRect& to = hits_.shopBuy[spendRow_];
        const int n = std::clamp(spendAmount_ / 10 + 2, 3, 7);
        for (int k = 0; k < n; ++k) {
            const float t = std::clamp((since - 0.05f * k) / 0.3f, 0.0f, 1.0f);
            if (t <= 0 || t >= 1) continue;
            const float e = anim::kOut.at(t);
            const float fx = bankChip.x + 8 + (to.cx() - bankChip.x - 8) * e, fy = bankChip.cy() + (to.cy() - bankChip.cy()) * e - std::sin(t * 3.14159f) * 18;
            kit::Opacity op(1 - t * 0.4f);
            kit::icon(r, Icon::Coin, fx, fy, 7, L.warn, true);
        }
    }
    // Footer: the last message (fades after 2.5 s), else how cards work.
    const FRect foot{win.x + 8, win.b() - footH, W - 16, footH};
    const bool fresh = !shopMsg_.empty() && now - shopMsgAt_ < 2.5f;
    const std::string line = fresh ? shopMsg_ : "Cards are used up when the course starts. Levels with their own rules keep them.";
    kit::textMid(r, kit::fit(line, kSmall, foot.w, kit::Weight::Bold), foot.cx(), foot.y, foot.h, kSmall,
                 fresh ? (shopMsgBad_ ? L.danger : L.ok) : L.textDim, kit::Align::Center, kit::Weight::Bold);
    hits_.shopWin = win;
    rim_.to(shopCol_ == 1 && hits_.shopUse[std::clamp(shopRow_, 0, rows - 1)].w > 0 ? hits_.shopUse[std::clamp(shopRow_, 0, rows - 1)]
                                                                                     : hits_.shopBuy[std::clamp(shopRow_, 0, rows - 1)],
            !rim_.shown());
    rim_.draw(r, kit::rSmall, cv.pixel);
}

}  // namespace mvr
