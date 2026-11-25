#include "game/states/WorldMapScreen.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <nlohmann/json.hpp>
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"
#include "game/ui/Hud.h"
#include "game/ui/LevelText.h"

namespace fs = std::filesystem;

namespace mvr {

namespace {
using worldmap::kCell;
using worldmap::NodeType;
constexpr int kW = Hud::kScreenW;
constexpr int kTop = 32;  // the map starts under the HUD bar
constexpr unsigned kHint = 0xFFB0B0B0, kGold = 0xFFFFD800;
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
    menu_.add("Continue");
    menu_.add("Quit");
    menu_.layout(kW / 2 - 50, 96, 100, 12, 6);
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

WorldMapScreen::Action WorldMapScreen::update(const UiInput& in) {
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
        const UiMenu::Event e = menu_.update(in);
        cue(e);
        if (e == UiMenu::Event::Cancelled) { menuOpen_ = false; return Action::None; }
        if (e != UiMenu::Event::Activated) return Action::None;
        menuOpen_ = false;
        if (menu_.focus() == 0) return Action::Save;
        if (menu_.focus() == 2) return Action::Quit;
        return Action::None;
    }
    if (in.cancel) {
        menuOpen_ = true;
        menu_.setFocus(1);
        sound_ = "Pause";
        return Action::None;
    }
    const worldmap::Area& a = areaRef();
    // Mouse / touch: Mario's node = Enter; the far node of an open path from here = walk there.
    bool confirm = in.confirm;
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
    if (click && !walking_ && revealQueue_.empty()) {
        if (menuOpen_) {
            const int hit = menu_.hit(x, y);
            if (hit >= 0) menu_.setFocus(hit);
            return;
        }
        clickX_ = x;
        clickY_ = y;
    }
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

void WorldMapScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    // The whole map (terrain, sprites, HUD) is drawn into one 416 x 240 picture first, then shown at the largest whole-number
    // pixel scale that fits the window, centred, with the sea tiled around it: crisp pixels, no seams between cells.
    if (!canvas_) canvas_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, kW, 240);
    if (!canvas_ || !map_ || !progress_ || map_->areas.empty()) {
        drawCanvas(r, skin);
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
}

void WorldMapScreen::drawCanvas(SDL_Renderer* r, const UiSkin& skin) const {
    if (!map_ || !progress_ || map_->areas.empty()) {
        skin.text(r, "No world map found (Ours/WorldMap/classic.json)", kW / 2, 110, kHint, BitmapFont::Align::Center);
        return;
    }
    const worldmap::Area& a = areaRef();
    // Sea behind everything on the canvas (the HUD rows and below the map).
    if (!seaTex_) {
        std::vector<uint32_t> tile(64);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) tile[static_cast<size_t>(y * 8 + x)] = seaPixel(x, y);
        seaTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 8, 8);
        if (seaTex_) SDL_UpdateTexture(seaTex_, nullptr, tile.data(), 32);
    }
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

    // HUD bar.
    // HUD: text straight on the sea (shadowed), like the DX map's status line.
    const int ni = a.nodeIndex(progress_->node);
    const std::string label = walking_ || ni < 0 ? a.name : nodeLabel(a.nodes[static_cast<size_t>(ni)]);
    skin.text(r, fitText(skin.font(), label, kW / 2 - 90), 10, 11, kGold, BitmapFont::Align::Left, BitmapFont::Style::Outline);
    skin.text(r, hud_.player + " x " + std::to_string(hud_.lives), kW / 2 - 20, 11, UiColor::Text, BitmapFont::Align::Center,
              BitmapFont::Style::Outline);
    skin.text(r, "Coins " + std::to_string(hud_.coins) + "   Score " + std::to_string(hud_.score), kW - 10, 11, UiColor::Text,
              BitmapFont::Align::Right, BitmapFont::Style::Outline);
    // Level preview at the bottom when Mario stands on a level.
    if (!walking_ && ni >= 0 && revealQueue_.empty() && !menuOpen_) {
        const worldmap::Node& n = a.nodes[static_cast<size_t>(ni)];
        std::string line;
        if (n.playable() && !n.course.empty()) {
            auto it = previewCache_.find(n.course);
            if (it == previewCache_.end()) it = previewCache_.emplace(n.course, preview_ ? preview_(n.course) : n.course).first;
            line = it->second + (progress_->done.count(n.id) ? "   Cleared" : "");
        } else if (n.type == NodeType::ToadHouse) {
            line = progress_->done.count(n.id) ? "Toad house (visited)" : "Toad house: a free 1UP";
        } else if (!n.to.empty()) {
            int toArea = 0;
            std::string toNode;
            if (worldmap::parseLink(n.to, toArea, toNode) && toArea < static_cast<int>(map_->areas.size()))
                line = "Go to " + map_->areas[static_cast<size_t>(toArea)].name;
        }
        if (!line.empty()) {
            line = fitText(skin.font(), line, kW - 40);
            const int tw = skin.font().textWidth(line) + 16;
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r, 0, 0, 0, 0xC0);
            const SDL_Rect box{kW / 2 - tw / 2, 240 - 22, tw, 16};
            SDL_RenderFillRect(r, &box);
            skin.text(r, line, kW / 2, 240 - 18, UiColor::Text, BitmapFont::Align::Center);
        }
    }
    if (menuOpen_) {
        skin.dim(r, kW, 240);
        drawWindow(r, skin, {kW / 2 - 70, 80, 140, 70}, "MAP");
        menu_.draw(r, skin);
    }
}

}  // namespace mvr
