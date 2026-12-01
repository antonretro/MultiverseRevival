// The Gallery (game/states/GalleryData.*, GalleryScreen.*, game/screens/Screenshot.*; title Gallery icon): the scans of styles, stage
// packs and screenshots over temp folders, natural stage order, the tabs, list scrolling, and the screenshot file name. No window.
// Run: build/mvr_gallery_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include "game/screens/Screenshot.h"
#include "game/states/GalleryData.h"
#include "game/states/GalleryScreen.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static void touch(const fs::path& p) {
    fs::create_directories(p.parent_path());
    std::ofstream(p).put('x');
}

int main() {
    // natural order
    CHECK(gallery::naturalLess("1-2", "1-10") && !gallery::naturalLess("1-10", "1-2"), "1-2 comes before 1-10");
    CHECK(gallery::naturalLess("1-10", "2-1") && gallery::naturalLess("World 9", "World 10"), "numbers compare as numbers");
    CHECK(gallery::naturalLess("apple", "Banana") && !gallery::naturalLess("same", "SAME") && !gallery::naturalLess("SAME", "same"), "letters compare without case");
    CHECK(gallery::naturalLess("1-01", "1-2") && !gallery::naturalLess("1-007", "1-7") && !gallery::naturalLess("1-7", "1-007"), "leading zeros do not change the number");

    const fs::path root = fs::temp_directory_path() / "mvr_gallery_test";
    fs::remove_all(root);
    const fs::path d1 = root / "D1", d2 = root / "D2";
    touch(d1 / "Resources/GameThemes/SMB/BGM/A.ogg");
    touch(d1 / "Resources/GameThemes/SMB/BGM/B.mp3");
    touch(d1 / "Resources/GameThemes/SMB/BGM/notes.txt");  // not music
    touch(d1 / "Resources/GameThemes/SMB/Sprite/x.png");
    touch(d2 / "Resources/GameThemes/SMB/BGM/a.ogg");  // the same track as D1's A.ogg, once
    touch(d2 / "Resources/GameThemes/nsmb/BGM/C.ogg");
    touch(d1 / "Resources/Map/PackA/1-10.map");
    touch(d1 / "Resources/Map/PackA/1-1.map");
    touch(d2 / "Resources/Map/PackA/1-2.sfmb_map");
    touch(d1 / "Resources/Map/PackA/StagePack.json");  // not a stage
    touch(d1 / "Resources/Map/.AutoSave/x.map");        // hidden folder
    touch(d1 / "Resources/Map/Empty/readme.txt");       // a folder without stages
    const fs::path mine = root / "MyLevels";
    touch(mine / "Zed.sfmb_map");
    touch(mine / "alpha.sfmb_map");
    touch(mine / "note.txt");

    const auto styles = gallery::scanStyles({d1.string(), d2.string()});
    CHECK(styles.size() == 2 && styles[0].name == "nsmb" && styles[1].name == "SMB", "two styles, sorted without case");
    CHECK(styles[1].bgmTracks == 2 && styles[1].spriteFiles == 1 && styles[0].bgmTracks == 1, "tracks and sprite files are counted (a track in two folders once)");
    CHECK(styles[1].foundIn.size() == 2 && styles[1].foundIn[0] == "D1" && styles[1].foundIn[1] == "D2" && styles[0].foundIn.size() == 1, "which data folders have the style");

    const auto packs = gallery::scanPacks({d1.string(), d2.string()}, mine.string());
    CHECK(packs.size() == 2 && packs[0].name == "PackA" && packs[1].name == "My stages" && packs[1].mine && !packs[0].mine,
          "PackA and My stages (the hidden and the empty folder are skipped)");
    CHECK(packs[0].stages.size() == 3 && packs[0].stages[0] == "1-1" && packs[0].stages[1] == "1-2" && packs[0].stages[2] == "1-10",
          "stages merge across folders, in natural order, without StagePack.json");
    CHECK(packs[1].stages.size() == 2 && packs[1].stages[0] == "alpha" && packs[1].stages[1] == "Zed", "my stages are listed by name");
    CHECK(gallery::scanPacks({d1.string()}, (root / "none").string()).size() == 1, "no stages folder: no My stages entry");
    CHECK(gallery::scanStyles({(root / "nothing").string()}).empty() && gallery::scanPacks({}, "").empty(), "an empty install lists nothing");

    // screenshots
    const fs::path shots = root / "Screenshots";
    touch(shots / "MultiverseRevival_20261130_100000.png");
    touch(shots / "MultiverseRevival_20261130_190000.png");
    touch(shots / "MultiverseRevival_20261129_235959.png");
    touch(shots / "readme.txt");
    const auto sc = gallery::scanShots(shots.string());
    CHECK(sc.size() == 3 && sc[0].file == "MultiverseRevival_20261130_190000.png" && sc[2].file == "MultiverseRevival_20261129_235959.png" && sc[0].size == 1,
          "screenshots: PNGs only, newest first");
    const std::string fn = screenshotFileName(1700000000);
    CHECK(fn.size() == 37 && fn.compare(0, 18, "MultiverseRevival_") == 0 && fn.compare(fn.size() - 4, 4, ".png") == 0 && fn[26] == '_', "the F12 file name has the date and time");

    // the screen
    GalleryScreen g;
    CHECK(!g.active() && g.update(UiInput{}) == GalleryScreen::Action::None, "closed: nothing happens");
    g.open({d1.string(), d2.string()}, mine.string(), shots.string());
    UiInput right, left, down, up, cancel, next, prev;
    right.right = true;
    left.left = true;
    down.down = true;
    up.up = true;
    cancel.cancel = true;
    next.nextTab = true;
    prev.prevTab = true;
    CHECK(g.active() && g.tab() == GalleryScreen::kStyles && g.rowCount() == 2 && g.rowTitle(0) == "nsmb" && g.selected() == 0, "opens on the styles");
    g.update(down);
    CHECK(g.selected() == 1, "Down chooses the next style");
    g.update(down);
    CHECK(g.selected() == 1, "and stops at the last");
    g.update(right);
    CHECK(g.tab() == GalleryScreen::kPacks && g.rowCount() == 2 && g.rowTitle(1) == "My stages", "Right shows the stage packs");
    g.update(next);
    CHECK(g.tab() == GalleryScreen::kShots && g.rowCount() == 3 && g.rowTitle(0) == "MultiverseRevival_20261130_190000.png", "E / RB shows the screenshots");
    g.update(right);
    CHECK(g.tab() == GalleryScreen::kShots, "the last tab stops there");
    g.update(prev);
    g.update(left);
    CHECK(g.tab() == GalleryScreen::kStyles && g.selected() == 1, "Q and Left go back, each tab remembers its choice");
    CHECK(g.update(cancel) == GalleryScreen::Action::Back, "Esc goes back");
    g.close();
    CHECK(!g.active(), "close");

    // an empty gallery
    GalleryScreen e;
    e.open({}, "", (root / "no-shots").string());
    e.update(down);
    e.update(right);
    e.update(right);
    CHECK(e.tab() == GalleryScreen::kShots && e.rowCount() == 0 && e.selected() == 0, "an empty gallery: no rows, nothing breaks");

    // list scrolling: 30 screenshots, 4 rows visible
    for (int i = 0; i < 30; ++i) touch(shots / (std::string("Many_") + (i < 10 ? "0" : "") + std::to_string(i) + ".png"));
    GalleryScreen s;
    s.open({}, "", shots.string());
    s.setTab(GalleryScreen::kShots);
    s.setViewHeight(4 * GalleryScreen::kRowH);
    CHECK(s.rowCount() == 33 && s.maxScroll() == 29 * GalleryScreen::kRowH, "33 rows, 4 visible");
    s.scrollBy(100000);
    CHECK(s.scrollOffset() == s.maxScroll() && s.rowFullyVisible(32) && !s.rowFullyVisible(0), "scrolled to the bottom: the last row is fully visible");
    s.scrollBy(-100000);
    CHECK(s.scrollOffset() == 0 && s.rowFullyVisible(0) && s.rowFullyVisible(3) && !s.rowFullyVisible(4), "and back to the top: the first row is fully visible");
    bool visible = true;
    for (int i = 0; i < 25; ++i) {
        s.update(down);
        visible = visible && s.rowFullyVisible(s.selected());
    }
    CHECK(s.selected() == 25 && visible, "Down: the chosen row is always fully visible");
    s.scrollBy(-100000);
    s.update(UiInput{});
    CHECK(s.scrollOffset() == 0 && !s.rowFullyVisible(s.selected()), "scrolling away from the choice is not undone");
    s.update(up);
    CHECK(s.selected() == 24 && s.rowFullyVisible(24), "the next key press scrolls the choice back into view");
    for (int i = 0; i < 40; ++i) s.update(up);
    CHECK(s.selected() == 0 && s.rowFullyVisible(0) && s.scrollOffset() == 0, "Up to the first row: it is fully visible");

    fs::remove_all(root);
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
