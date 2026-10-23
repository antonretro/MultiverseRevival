// Slopes (our own; none of the builds we have contain them). Builds the "Slope test" level and checks it round-trips.
// Run: build/mvr_slope_level [output .sfmb_map]   (default: MyLevels/Slope test.sfmb_map next to the exe)
#include <cstdio>
#include <string>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/GroundAutoTile.h"
#include "game/physics/TileCollision.h"

using namespace mvr;

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "MyLevels/Slope test.sfmb_map";
    Level lv;
    lv.widthTiles = 16 * Level::kPageTiles;
    lv.heightTiles = Level::kPageTiles;
    lv.tiles.assign(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
    auto set = [&](int x, int y, int id) { lv.tiles[static_cast<size_t>(y) * lv.widthTiles + x] = static_cast<uint16_t>(id); };
    const int g = lv.heightTiles - 3;  // top ground row
    for (int y = g; y < lv.heightTiles; ++y)
        for (int x = 0; x < lv.widthTiles; ++x) set(x, y, GroundAutoTile::kGround);
    auto fill = [&](int x0, int x1, int top) {
        for (int x = x0; x <= x1; ++x)
            for (int y = top; y < g; ++y) set(x, y, GroundAutoTile::kGround);
    };
    // 45 deg hill: up x10-12, plateau 13-18, down 19-21.
    set(10, g - 1, 0x300); set(11, g - 2, 0x300); set(12, g - 3, 0x300);
    fill(11, 11, g - 1); fill(12, 12, g - 2);
    fill(13, 18, g - 3);
    set(19, g - 3, 0x301); set(20, g - 2, 0x301); set(21, g - 1, 0x301);
    fill(19, 19, g - 2); fill(20, 20, g - 1);
    // Gentle hill (2 wide, 1 high): up x28-29, plateau 30-36, down 37-38.
    set(28, g - 1, 0x302); set(29, g - 1, 0x303);
    fill(30, 36, g - 1);
    set(37, g - 1, 0x304); set(38, g - 1, 0x305);
    // A tall 45 deg climb: 6 steps up x44-49, then 6 down x56-61, plateau between.
    for (int i = 0; i < 6; ++i) { set(44 + i, g - 1 - i, 0x300); fill(44 + i, 44 + i, g - i); }
    fill(50, 55, g - 6);
    for (int i = 0; i < 6; ++i) { set(56 + i, g - 6 + i, 0x301); fill(56 + i, 56 + i, g - 5 + i); }
    lv.gameTheme = "SMB";
    lv.theme = "Overworld";
    lv.title = "Slope test";
    lv.raw = {{"Version", "Neoarc's Mario Map v2.4"}, {"Title", lv.title}, {"Creator", "Multiverse Revival"}, {"GameTheme", lv.gameTheme},
              {"Theme", lv.theme}, {"MaxPage", 16}, {"MaxVerticalPage", 1}, {"Time", 300},
              {"MapObject", nlohmann::json::array({{{"Type", 1003}, {"X", 3}, {"Y", lv.heightTiles - 4}}})}};
    {   // Which display shape the auto-tile gives a flat ground-top cell (tools/gen_slopes.py uses the same one).
        const auto shapes = GroundAutoTile::shape(lv, 0);
        std::printf("flat top shape %u, body %u\n", shapes[static_cast<size_t>(g - 1) * lv.widthTiles + 5],
                    shapes[static_cast<size_t>(g) * lv.widthTiles + 5]);
    }
    saveLevel(lv, out);
    const Level back = loadLevel(out);
    int failures = 0;
    if (back.tiles != lv.tiles) { std::printf("FAIL: slope tiles did not round-trip\n"); ++failures; }
    if (back.tileAt(10, g - 1) != 0x300 || !isSlope(tileCollision(back.tileAt(29, g - 1)))) { std::printf("FAIL: slope ids\n"); ++failures; }
    if (failures) std::printf("%d check(s) FAILED\n", failures);
    else std::printf("ok: wrote %s\n", out.c_str());
    return failures ? 1 : 0;
}
