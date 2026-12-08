// Wonder ground outline tracer (game/render/WonderOutline.h): tile grids -> Wonder-style walls, holes and belt rails.
// Run: build/mvr_wonder_outline_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "game/render/WonderOutline.h"

using namespace mvr::wonder;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf(ok ? "ok:   %s\n" : "FAIL: %s\n", what.c_str());
    if (!ok) ++failures;
}

// '#' ground, '.' empty, '-' one-way platform, '/' '\' 1:1 slopes, 'l' 'h' 2:1 up (low / high half), 'H' 'L' 2:1 down.
CellGrid grid(const std::vector<std::string>& rows) {
    CellGrid g;
    g.h = static_cast<int>(rows.size());
    g.w = static_cast<int>(rows[0].size());
    for (const std::string& r : rows)
        for (char c : r) {
            Cell k = Cell::Empty;
            switch (c) {
                case '#': k = Cell::Solid; break;
                case '-': k = Cell::Semi; break;
                case '/': k = Cell::SlopeSteepUp; break;
                case '\\': k = Cell::SlopeSteepDown; break;
                case 'l': k = Cell::SlopeGentleUpLow; break;
                case 'h': k = Cell::SlopeGentleUpHigh; break;
                case 'H': k = Cell::SlopeGentleDownHigh; break;
                case 'L': k = Cell::SlopeGentleDownLow; break;
                default: break;
            }
            g.cells.push_back(k);
        }
    return g;
}

std::string str(const std::vector<Pt>& p) {
    std::string s;
    char b[48];
    for (const Pt& q : p) {
        std::snprintf(b, sizeof b, "(%g,%g)", q.x, q.y);
        s += b;
    }
    return s;
}

// Same loop up to the starting point.
bool sameLoop(const std::vector<Pt>& got, const std::vector<Pt>& want) {
    if (got.size() != want.size()) return false;
    const size_t n = want.size();
    for (size_t off = 0; off < n; ++off) {
        bool all = true;
        for (size_t i = 0; i < n && all; ++i)
            all = std::fabs(got[(i + off) % n].x - want[i].x) < 1e-4f && std::fabs(got[(i + off) % n].y - want[i].y) < 1e-4f;
        if (all) return true;
    }
    return false;
}
bool samePath(const std::vector<Pt>& got, const std::vector<Pt>& want) {
    if (got.size() != want.size()) return false;
    for (size_t i = 0; i < want.size(); ++i)
        if (std::fabs(got[i].x - want[i].x) > 1e-4f || std::fabs(got[i].y - want[i].y) > 1e-4f) return false;
    return true;
}
bool hasBelt(const Outlines& o, const std::vector<Pt>& want, bool semi = false) {
    for (const Rail& b : o.belts)
        if (!b.closed && b.semisolid == semi && samePath(b.pts, want)) return true;
    return false;
}
}  // namespace

int main() {
    // An L-shape (a one-tile pillar on the left), a hole, and a 2:1 slope up to the right edge.
    {
        const Outlines o = trace(grid({
            "......",
            "#...lh",
            "######",
            "#.####",
            "######",
        }));
        check(o.walls.size() == 1, "L + hole + slope: one wall (got " + std::to_string(o.walls.size()) + ")");
        if (!o.walls.empty()) {
            const Wall& w = o.walls[0];
            const std::vector<Pt> outer = {{0, 1}, {1, 1}, {1, 2}, {4, 2}, {6, 1}, {6, 5}, {0, 5}};
            check(sameLoop(w.external.pts, outer), "outer outline: pillar, ledge, 2:1 slope as one edge (got " + str(w.external.pts) + ")");
            check(signedArea(w.external.pts) > 0, "outer wall has positive area");
            check(w.internal.size() == 1, "one hole");
            if (w.internal.size() == 1) {
                check(sameLoop(w.internal[0].pts, {{1, 3}, {1, 4}, {2, 4}, {2, 3}}), "hole outline (got " + str(w.internal[0].pts) + ")");
                check(signedArea(w.internal[0].pts) < 0, "hole has negative area");
            }
        }
        check(o.belts.size() == 3, "three belts: pillar top, ledge + slope, hole floor (got " + std::to_string(o.belts.size()) + ")");
        check(hasBelt(o, {{0, 1}, {1, 1}}), "belt on the pillar top");
        check(hasBelt(o, {{1, 2}, {4, 2}, {6, 1}}), "belt runs from the ledge up the slope");
        check(hasBelt(o, {{1, 4}, {2, 4}}), "belt on the hole's floor");
    }
    // 1:1 slopes both ways (a hill): one belt over the top.
    {
        const Outlines o = trace(grid({
            "./\\.",
            "####",
        }));
        check(o.walls.size() == 1, "hill: one wall");
        if (!o.walls.empty())
            check(sameLoop(o.walls[0].external.pts, {{0, 1}, {1, 1}, {2, 0}, {3, 1}, {4, 1}, {4, 2}, {0, 2}}),
                  "hill outline (got " + str(o.walls[0].external.pts) + ")");
        check(o.belts.size() == 1 && hasBelt(o, {{0, 1}, {1, 1}, {2, 0}, {3, 1}, {4, 1}}), "hill: one belt over the top");
    }
    // 2:1 slope down from the level's left edge: both halves make one edge, the left side is one straight edge.
    {
        const Outlines o = trace(grid({
            "HL.",
            "###",
        }));
        check(o.walls.size() == 1 && sameLoop(o.walls[0].external.pts, {{0, 0}, {2, 1}, {3, 1}, {3, 2}, {0, 2}}),
              "2:1 down" + (o.walls.empty() ? std::string() : " (got " + str(o.walls[0].external.pts) + ")"));
    }
    // Two masses touching only at a corner stay two walls.
    {
        const Outlines o = trace(grid({
            "#.",
            ".#",
        }));
        check(o.walls.size() == 2, "corner touch: two walls (got " + std::to_string(o.walls.size()) + ")");
        bool squares = o.walls.size() == 2 && o.walls[0].external.pts.size() == 4 && o.walls[1].external.pts.size() == 4;
        check(squares, "corner touch: each wall a square");
    }
    // One-way platforms: an open semisolid belt on the top row of the run only; no wall.
    {
        const Outlines o = trace(grid({
            "......",
            ".---..",
            ".---..",
        }));
        check(o.walls.empty(), "platform: no wall");
        check(o.belts.size() == 1 && hasBelt(o, {{1, 1}, {4, 1}}, true), "platform: one semisolid belt along its top");
    }
    // Padding: ground on the level's bottom row continues below it, so the outline closes off-screen.
    {
        std::vector<uint16_t> tiles(4 * 3, 0);
        for (int x = 0; x < 4; ++x) tiles[2 * 4 + x] = 121;  // ground row at the bottom
        const CellGrid g = gridFromTiles(tiles, 4, 3, 2);
        const Outlines o = trace(g);
        check(o.walls.size() == 1 && sameLoop(o.walls[0].external.pts, {{0, 2}, {4, 2}, {4, 5}, {0, 5}}),
              "padding: bottom ground runs 2 rows below the level" + (o.walls.empty() ? std::string() : " (got " + str(o.walls[0].external.pts) + ")"));
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
