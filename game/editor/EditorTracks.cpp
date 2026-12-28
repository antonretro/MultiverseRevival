// The editor's part of tracks (6049, ours: game/objects/TrackRail.h): drag to draw lines, curves and circles, their ends and
// size as handles, a click on the line itself (not its box), and their palette icons.
#include "game/editor/Editor.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/ui/Kit.h"
#include "game/objects/TrackRail.h"

using nlohmann::json;

namespace mvr {

static constexpr int T = Level::kTileSize;

bool Editor::isTrack(const json& o) { return o.is_object() && static_cast<int>(rail::num(o, "Type", 0)) == rail::kType; }

Editor::Box Editor::trackBox(const json& o) {
    const rail::P a = rail::anchorOf(o);
    float x0 = a.x - 7, y0 = a.y - 7, x1 = a.x + 7, y1 = a.y + 7;
    if (rail::shapeOf(o) == rail::Circle) x0 = x1 = a.x, y0 = y1 = a.y;
    for (const rail::P& p : rail::pointsOf(o)) {
        x0 = std::min(x0, p.x - 4); y0 = std::min(y0, p.y - 4);
        x1 = std::max(x1, p.x + 4); y1 = std::max(y1, p.y + 4);
    }
    return {static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1 - x0), static_cast<int>(y1 - y0)};
}

// On the line itself: within 5 px (a stop: its knob).
bool Editor::onTrack(const json& o, int wx, int wy) {
    const rail::P p{static_cast<float>(wx), static_cast<float>(wy)};
    const std::vector<rail::P> pts = rail::pointsOf(o);
    if (pts.size() < 2) return rail::dist(p, rail::anchorOf(o)) <= 7.0f;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const float vx = pts[i + 1].x - pts[i].x, vy = pts[i + 1].y - pts[i].y, len2 = std::max(1e-6f, vx * vx + vy * vy);
        const float t = std::clamp(((p.x - pts[i].x) * vx + (p.y - pts[i].y) * vy) / len2, 0.0f, 1.0f);
        if (rail::dist(p, {pts[i].x + vx * t, pts[i].y + vy * t}) <= 5.0f) return true;
    }
    return false;
}

// A Static lift that rides a track is drawn on it, a few pixels from where it is stored: its box goes along.
void Editor::liftOntoTrack(const json& o, Box& box) const {
    const rail::Network& n = viewer_.platforms().rails;
    if (n.empty() || static_cast<int>(rail::num(o, "Type", 0)) != 6003 || rail::num(o, "BridgeType", 0) != 0) return;
    const rail::P at{static_cast<float>(rail::num(o, "X", 0)), static_cast<float>(rail::num(o, "Y", 0)) - Lift::kTrackY};
    const rail::Spot s = n.nearest(at, rail::kSnap);
    if (s.piece < 0) return;
    const rail::P p = n.pieces()[static_cast<size_t>(s.piece)].point(s.s);
    box.x += static_cast<int>(std::lround(p.x - at.x));
    box.y += static_cast<int>(std::lround(p.y - at.y));
}

bool Editor::ridesTrack(const json& o) const {
    const rail::Network& n = viewer_.platforms().rails;
    const int type = static_cast<int>(rail::num(o, "Type", 0));
    if (n.empty()) return false;
    const float x = static_cast<float>(rail::num(o, "X", 0)), y = static_cast<float>(rail::num(o, "Y", 0));
    if (type == 6003) return rail::num(o, "BridgeType", 0) == 0 && n.nearest({x, y - Lift::kTrackY}, rail::kSnap).piece >= 0;
    if (type == 3048 || type == 3027) return n.nearest({x, y - 8}, rail::kSnap).piece >= 0 || n.nearest({x, y - 18}, rail::kSnap).piece >= 0;
    return false;
}

std::vector<std::pair<int, std::array<int, 2>>> Editor::trackHandles(const json& o) {
    std::vector<std::pair<int, std::array<int, 2>>> out;
    const rail::P a = rail::anchorOf(o);
    const int ax = static_cast<int>(a.x), ay = static_cast<int>(a.y);
    switch (rail::shapeOf(o)) {
        case rail::Stop: break;
        case rail::Circle: out.push_back({kTrackSize, {ax + rail::radiusOf(o) * T, ay}}); break;
        default: {
            const int dy = rail::shapeOf(o) == rail::Curve ? 3 : 0;
            out.push_back({kTrackEnd, {ax + rail::spanOf(o, "DX", 3) * T, ay + rail::spanOf(o, "DY", dy) * T}});
            out.push_back({kTrackStart, {ax, ay}});
        }
    }
    return out;
}

bool Editor::resizeTrack(json& o, int handle, int wx, int wy) {
    const rail::P a = rail::anchorOf(o);
    const int ax = static_cast<int>(std::floor(a.x / T)), ay = static_cast<int>(std::floor(a.y / T));
    const int tx = static_cast<int>(std::floor(wx / static_cast<double>(T))), ty = static_cast<int>(std::floor(wy / static_cast<double>(T)));
    const json before = o;
    if (handle == kTrackSize) {
        o["Radius"] = std::clamp(std::max(std::abs(tx - ax), std::abs(ty - ay)), 1, rail::kMaxRadius);
    } else {
        const int ex = ax + rail::spanOf(o, "DX", 3), ey = ay + rail::spanOf(o, "DY", rail::shapeOf(o) == rail::Curve ? 3 : 0);
        const int fx = handle == kTrackEnd ? ax : ex, fy = handle == kTrackEnd ? ay : ey;  // the end that stays
        const int nx = std::clamp(tx, fx - rail::kMaxSpan, fx + rail::kMaxSpan), ny = std::clamp(ty, fy - rail::kMaxSpan, fy + rail::kMaxSpan);
        if (nx == fx && ny == fy) return false;
        if (handle == kTrackEnd) {
            o["DX"] = nx - ax;
            o["DY"] = ny - ay;
        } else {
            o["X"] = static_cast<double>(nx * T + T / 2);
            o["Y"] = static_cast<double>((ny + 1) * T);
            o["DX"] = ex - nx;
            o["DY"] = ey - ny;
        }
    }
    if (o == before) return false;
    viewer_.objectsChanged();
    return true;
}

// One stroke of a track tile. The press puts the piece down at its usual size (so a click is enough); dragging shapes it:
// a line follows the hand and turns with it (rail::Pen), a curve ends under the pointer and leaves the way the hand first
// went, a circle grows from its middle. The whole stroke is one undo step.
bool Editor::drawTrack(int wx, int wy, bool startOfStroke) {
    const int tx = wx / T, ty = wy / T, shape = rail::shapeOfTile(current_.type);
    json& raw = viewer_.levelData();
    auto object = [&](int x, int y, json extra) {
        json o = {{"Type", rail::kType}, {"X", static_cast<double>(x * T + T / 2)}, {"Y", static_cast<double>((y + 1) * T)}, {"Shape", shape}};
        o.update(extra);
        return o;
    };
    if (startOfStroke) {
        if (shape == rail::Stop)  // one is enough
            if (auto it = raw.find("EventObject"); it != raw.end() && it->is_array())
                for (const json& o : *it)
                    if (isTrack(o) && rail::shapeOf(o) == rail::Stop && onTrack(o, tx * T + T / 2, ty * T + T / 2)) return false;
        undoWhat_ = std::string("Draw ") + current_.name;
        pushUndo();
        json& list = viewer_.levelData()["EventObject"];
        if (!list.is_array()) list = json::array();
        trackBase_ = static_cast<int>(list.size());
        trackBend_ = -1;
        pen_.begin(tx, ty);
        placeSound(6003);
    } else if (trackBase_ < 0 || shape == rail::Stop) {
        return false;
    }
    json& list = viewer_.levelData()["EventObject"];
    if (!list.is_array() || static_cast<int>(list.size()) < trackBase_) { trackBase_ = -1; return false; }
    const int ax = shape == rail::Line ? 0 : pen_.ax, ay = shape == rail::Line ? 0 : pen_.ay;  // Line: the pen's own
    json made = json::array();
    if (shape == rail::Line) {
        if (!startOfStroke) pen_.move(tx, ty);
        for (const rail::Pen::Seg& s : pen_.lines()) made.push_back(object(s.x, s.y, {{"DX", s.dx}, {"DY", s.dy}}));
        if (made.empty()) made.push_back(object(tx, ty, {{"DX", 3}, {"DY", 0}}));
    } else if (shape == rail::Curve) {
        const int dx = std::clamp(tx - ax, -rail::kMaxSpan, rail::kMaxSpan), dy = std::clamp(ty - ay, -rail::kMaxSpan, rail::kMaxSpan);
        if (trackBend_ < 0 && (dx || dy)) trackBend_ = std::abs(dy) > std::abs(dx) ? 1 : 0;
        if (dx || dy) made.push_back(object(ax, ay, {{"DX", dx}, {"DY", dy}, {"Bend", trackBend_}}));
        else made.push_back(object(ax, ay, {{"DX", 3}, {"DY", 3}, {"Bend", 0}}));
    } else if (shape == rail::Circle) {
        const int r = std::max(std::abs(tx - ax), std::abs(ty - ay));
        made.push_back(object(ax, ay, {{"Radius", r ? std::min(r, rail::kMaxRadius) : 3}}));
    } else {
        made.push_back(object(tx, ty, json::object()));
    }
    const size_t base = static_cast<size_t>(trackBase_);
    bool same = list.size() == base + made.size();
    for (size_t i = 0; same && i < made.size(); ++i) same = list[base + i] == made[i];
    if (same) return false;
    list.erase(list.begin() + static_cast<json::difference_type>(base), list.end());
    for (json& o : made) list.push_back(std::move(o));
    viewer_.objectsChanged();
    extraSel_.clear();
    selected_ = {"EventObject", static_cast<int>(list.size()) - 1};
    panelFocus_ = 0;
    return true;
}

// The icon is a small piece of the same track the game draws: SMW's thin black line on a sky square, else the light rail.
bool Editor::drawTrackIcon(int type, float x, float y, float size) {
    if (!rail::isTrackTile(type)) return false;
    const bool thin = viewer_.styleName().find("SMW") != std::string::npos;
    std::vector<rail::P> pts;
    std::vector<rail::P> knobs;
    if (type == rail::kType) pts = {{2, 13}, {7, 8}, {14, 8}};
    else if (type == rail::kStopTile) { pts = {{1, 8}, {10, 8}}; knobs = {{10, 8}}; }
    else {
        const bool whole = type == rail::kCircleTile;
        const float r = whole ? 5.5f : 10.0f;
        const rail::P c = whole ? rail::P{8, 8} : rail::P{3, 13};
        const int n = whole ? 40 : 16;
        for (int i = 0; i <= n; ++i) {
            const float t = (whole ? 6.2831853f : 1.5707963f) * i / n;
            pts.push_back({c.x + r * std::sin(t), c.y - r * std::cos(t)});
        }
    }
    const float k = size / 16.0f;
    auto draw = [&](const std::vector<rail::Run>& runs, bool line) {
        for (const rail::Run& r : runs) {
            const bool light = thin ? !line && r.core : r.core != 0;
            if (r.x < 0 || r.y < 0 || r.x + r.w > 16 || r.y > 15) continue;
            kit::fill(r_, {x + r.x * k, y + r.y * k, r.w * k, k}, light ? 0xFFF0F0F8 : thin ? 0xFF000000 : 0xFF282C40);
        }
    };
    if (thin) kit::roundFill(r_, {x + k, y + k, 14 * k, 14 * k}, 2 * k, 0xFFB8E0F8);
    draw(rail::rasterize(pts, thin), true);
    for (const rail::P& p : knobs) draw(rail::rasterStop(p, thin), false);
    return true;
}

}  // namespace mvr
