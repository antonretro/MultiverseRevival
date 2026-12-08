// Wonder ground outlines from the tile grid (ours). See WonderOutline.h.
#include "game/render/WonderOutline.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "engine/assets/GroundAutoTile.h"
#include "game/physics/TileCollision.h"

namespace mvr::wonder {

Cell cellOfTile(uint16_t id) {
    if (id == 0) return Cell::Empty;
    if (isSlopeTile(id)) return static_cast<Cell>(static_cast<int>(Cell::SlopeSteepUp) + (id - kSlopeFirstTile));
    if (GroundAutoTile::isGround(id)) return Cell::Solid;
    if (tileCollision(id) == TileCollision::SemiSolid) return Cell::Semi;
    return Cell::Empty;
}

CellGrid gridFromTiles(const std::vector<uint16_t>& tiles, int widthTiles, int heightTiles, int pad) {
    CellGrid g;
    pad = std::max(0, pad);
    g.w = std::max(0, widthTiles);
    g.h = std::max(0, heightTiles) + 2 * pad;
    g.y0 = -pad;
    g.cells.assign(static_cast<size_t>(g.w) * g.h, Cell::Empty);
    if (heightTiles <= 0 || tiles.size() < static_cast<size_t>(widthTiles) * heightTiles) return g;
    for (int y = 0; y < g.h; ++y) {
        const int ly = y - pad;
        const int src = std::clamp(ly, 0, heightTiles - 1);
        for (int x = 0; x < g.w; ++x) {
            Cell c = cellOfTile(tiles[static_cast<size_t>(src) * widthTiles + x]);
            if (ly != src && c != Cell::Solid) c = Cell::Empty;  // padding continues full ground only
            g.cells[static_cast<size_t>(y) * g.w + x] = c;
        }
    }
    return g;
}

namespace {
// Surface height at the cell's left / right edge in eighths of a tile from the top (TileCollision.h slopeHeights / 2).
constexpr int kSlopeH[6][2] = {{8, 0}, {0, 8}, {8, 4}, {4, 0}, {0, 4}, {4, 8}};

// Polygon in eighths (cell-local), solid on the right.
int cellPoly8(Cell c, int (&px)[4], int (&py)[4]) {
    if (c == Cell::Solid) {
        const int x[4] = {0, 8, 8, 0}, y[4] = {0, 0, 8, 8};
        std::copy(x, x + 4, px);
        std::copy(y, y + 4, py);
        return 4;
    }
    if (!isSlopeCell(c)) return 0;
    const int i = static_cast<int>(c) - static_cast<int>(Cell::SlopeSteepUp);
    const int l = kSlopeH[i][0], r = kSlopeH[i][1];
    int n = 0;
    const int cand[4][2] = {{0, l}, {8, r}, {8, 8}, {0, 8}};
    for (const auto& p : cand) {
        if (n > 0 && px[n - 1] == p[0] && py[n - 1] == p[1]) continue;
        px[n] = p[0];
        py[n] = p[1];
        ++n;
    }
    if (n > 1 && px[n - 1] == px[0] && py[n - 1] == py[0]) --n;
    return n;
}

// Directed edge in eighths of a tile (every vertex of our cells sits on that grid; slopes use halves).
struct Edge {
    int ax, ay, bx, by;
};
inline uint64_t vkey(int x, int y) { return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) | static_cast<uint32_t>(y); }
inline uint64_t ekey(const Edge& e) {
    // 16 bits per coordinate, biased: levels up to ~8000 tiles in eighths fit easily in [-32768, 32767].
    auto b = [](int v) { return static_cast<uint64_t>(static_cast<uint16_t>(v + 32768)); };
    return (b(e.ax) << 48) | (b(e.ay) << 32) | (b(e.bx) << 16) | b(e.by);
}

struct EdgeSet {
    std::vector<Edge> edges;
    std::vector<char> alive;
    std::unordered_map<uint64_t, int> index;  // live edge -> slot
    void add(const Edge& e) {
        const Edge rev{e.bx, e.by, e.ax, e.ay};
        if (auto it = index.find(ekey(rev)); it != index.end()) {  // shared with the neighbour: inside, cancels
            alive[it->second] = 0;
            index.erase(it);
            return;
        }
        index.emplace(ekey(e), static_cast<int>(edges.size()));
        edges.push_back(e);
        alive.push_back(1);
    }
};

// Adds the polygon's edges; axis-aligned edges split into steps of 4 eighths (half a tile) so a half-height slope side
// cancels against its neighbour's half. skip(k) true = edge k is shared with a full ground neighbour (both sides skip it).
void addCell(EdgeSet& es, int cx, int cy, Cell c, const bool skipSide[4]) {
    int px[4], py[4];
    const int n = cellPoly8(c, px, py);
    for (int k = 0; k < n; ++k) {
        const int ax = cx * 8 + px[k], ay = cy * 8 + py[k];
        const int bx = cx * 8 + px[(k + 1) % n], by = cy * 8 + py[(k + 1) % n];
        if (c == Cell::Solid && skipSide[k]) continue;  // Solid: k = 0 top, 1 right, 2 bottom, 3 left
        if (ax == bx || ay == by) {
            const int len = std::abs(bx - ax) + std::abs(by - ay);
            const int sx = (bx > ax) - (bx < ax), sy = (by > ay) - (by < ay);
            for (int s = 0; s < len; s += 4)
                es.add(Edge{ax + sx * s, ay + sy * s, ax + sx * std::min(s + 4, len), ay + sy * std::min(s + 4, len)});
        } else {
            es.add(Edge{ax, ay, bx, by});
        }
    }
}

std::vector<Pt> simplify(const std::vector<std::pair<int, int>>& p8, int y0) {
    // Drops points on a straight run (same direction in and out).
    std::vector<std::pair<int, int>> q;
    const size_t n = p8.size();
    for (size_t i = 0; i < n; ++i) {
        const auto& a = p8[(i + n - 1) % n];
        const auto& b = p8[i];
        const auto& c = p8[(i + 1) % n];
        const long long cr = static_cast<long long>(b.first - a.first) * (c.second - b.second) -
                             static_cast<long long>(b.second - a.second) * (c.first - b.first);
        const long long dot = static_cast<long long>(b.first - a.first) * (c.first - b.first) +
                              static_cast<long long>(b.second - a.second) * (c.second - b.second);
        if (cr == 0 && dot > 0) continue;
        q.push_back(b);
    }
    std::vector<Pt> out;
    out.reserve(q.size());
    for (const auto& v : q) out.push_back(Pt{v.first / 8.0f, v.second / 8.0f + static_cast<float>(y0)});
    return out;
}

bool inside(const std::vector<Pt>& poly, float x, float y) {  // even-odd
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const Pt& a = poly[i];
        const Pt& b = poly[j];
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) in = !in;
    }
    return in;
}

void addBelts(const Rail& loop, std::vector<Rail>& belts) {
    const auto& p = loop.pts;
    const size_t n = p.size();
    if (n < 2) return;
    size_t start = n;  // a non-top edge to start after
    for (size_t i = 0; i < n; ++i)
        if (!isTopEdge(p[i], p[(i + 1) % n])) { start = i; break; }
    if (start == n) return;  // cannot happen for a closed loop
    Rail cur;
    cur.closed = false;
    for (size_t k = 1; k <= n; ++k) {
        const size_t i = (start + k) % n;
        const Pt& a = p[i];
        const Pt& b = p[(i + 1) % n];
        if (isTopEdge(a, b)) {
            if (cur.pts.empty()) cur.pts.push_back(a);
            cur.pts.push_back(b);
        } else if (!cur.pts.empty()) {
            belts.push_back(std::move(cur));
            cur = Rail{};
            cur.closed = false;
        }
    }
    if (!cur.pts.empty()) belts.push_back(std::move(cur));
}
}  // namespace

std::vector<Pt> cellPolygon(Cell c) {
    int px[4], py[4];
    const int n = cellPoly8(c, px, py);
    std::vector<Pt> out;
    for (int k = 0; k < n; ++k) out.push_back(Pt{px[k] / 8.0f, py[k] / 8.0f});
    return out;
}

double signedArea(const std::vector<Pt>& p) {
    double a = 0;
    for (size_t i = 0, n = p.size(); i < n; ++i) {
        const Pt& u = p[i];
        const Pt& v = p[(i + 1) % n];
        a += static_cast<double>(u.x) * v.y - static_cast<double>(v.x) * u.y;
    }
    return a * 0.5;
}

Outlines trace(const CellGrid& g) {
    Outlines out;
    EdgeSet es;
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            const Cell c = g.at(x, y);
            if (!isGroundCell(c)) continue;
            bool skip[4] = {false, false, false, false};
            if (c == Cell::Solid) {
                skip[0] = g.at(x, y - 1) == Cell::Solid;
                skip[1] = g.at(x + 1, y) == Cell::Solid;
                skip[2] = g.at(x, y + 1) == Cell::Solid;
                skip[3] = g.at(x - 1, y) == Cell::Solid;
                if (skip[0] && skip[1] && skip[2] && skip[3]) continue;  // inside a mass: nothing to add
            }
            addCell(es, x, y, c, skip);
        }

    // Chain the live edges into loops. At a vertex with two ways on (two masses touching at a corner) take the sharpest
    // right turn: the solid is on the right, so the loop keeps to its own mass and the two stay separate walls.
    std::unordered_map<uint64_t, std::vector<int>> outgoing;
    for (size_t i = 0; i < es.edges.size(); ++i)
        if (es.alive[i]) outgoing[vkey(es.edges[i].ax, es.edges[i].ay)].push_back(static_cast<int>(i));
    std::vector<char> used(es.edges.size(), 0);
    std::vector<Rail> loops;
    for (size_t s = 0; s < es.edges.size(); ++s) {
        if (!es.alive[s] || used[s]) continue;
        std::vector<std::pair<int, int>> pts;
        int cur = static_cast<int>(s);
        for (;;) {
            used[cur] = 1;
            const Edge& e = es.edges[cur];
            pts.emplace_back(e.ax, e.ay);
            const double dinx = e.bx - e.ax, diny = e.by - e.ay;
            int best = -1;
            double bestTurn = -10;
            auto consider = [&](int k) {
                const Edge& o = es.edges[k];
                const double dx = o.bx - o.ax, dy = o.by - o.ay;
                const double turn = std::atan2(dinx * dy - diny * dx, dinx * dx + diny * dy);  // > 0 right turn (y down)
                if (turn > bestTurn) { bestTurn = turn; best = k; }
            };
            const auto it = outgoing.find(vkey(e.bx, e.by));
            if (it != outgoing.end())
                for (int k : it->second)
                    if (!used[k] || k == static_cast<int>(s)) consider(k);
            if (best < 0 || best == static_cast<int>(s)) break;  // closed (or a broken chain: keep what we have)
            cur = best;
        }
        Rail r;
        r.closed = true;
        r.pts = simplify(pts, g.y0);
        if (r.pts.size() >= 3) loops.push_back(std::move(r));
    }

    // Outer walls, then each hole into the smallest outer wall around it.
    std::vector<double> area(loops.size());
    for (size_t i = 0; i < loops.size(); ++i) area[i] = signedArea(loops[i].pts);
    std::vector<int> wallOf(loops.size(), -1);
    for (size_t i = 0; i < loops.size(); ++i)
        if (area[i] > 0) {
            wallOf[i] = static_cast<int>(out.walls.size());
            Wall w;
            w.external = loops[i];
            out.walls.push_back(std::move(w));
        }
    for (size_t i = 0; i < loops.size(); ++i) {
        if (area[i] > 0) continue;
        // A point just on the solid side (right) of the hole's first edge lies inside the wall that owns the hole.
        const Pt& a = loops[i].pts[0];
        const Pt& b = loops[i].pts[1];
        const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
        const float tx = (a.x + b.x) * 0.5f - dy / len * 0.01f, ty = (a.y + b.y) * 0.5f + dx / len * 0.01f;
        int owner = -1;
        double ownerArea = 0;
        for (size_t j = 0; j < loops.size(); ++j)
            if (area[j] > 0 && (owner < 0 || area[j] < ownerArea) && inside(loops[j].pts, tx, ty)) {
                owner = static_cast<int>(j);
                ownerArea = area[j];
            }
        if (owner >= 0) out.walls[wallOf[owner]].internal.push_back(loops[i]);
    }

    for (const Wall& w : out.walls) {
        addBelts(w.external, out.belts);
        for (const Rail& h : w.internal) addBelts(h, out.belts);
    }
    // One-way platforms: an open belt along each run of platform tops (the cell above is not a platform).
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w;) {
            if (g.at(x, y) != Cell::Semi || g.at(x, y - 1) == Cell::Semi) { ++x; continue; }
            int e = x;
            while (e < g.w && g.at(e, y) == Cell::Semi && g.at(e, y - 1) != Cell::Semi) ++e;
            Rail r;
            r.closed = false;
            r.semisolid = true;
            const float ly = static_cast<float>(y + g.y0);
            r.pts = {Pt{static_cast<float>(x), ly}, Pt{static_cast<float>(e), ly}};
            out.belts.push_back(std::move(r));
            x = e;
        }
    return out;
}

}  // namespace mvr::wonder
