// Screenshots (game/states/GalleryData.*, GalleryScreen.*, game/screens/Screenshot.*; title Screenshots icon): the scan of the
// screenshots folder (PNGs only, newest first), the F12 file name, and Delete asking first with the answer on No. No window.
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
    const fs::path root = fs::temp_directory_path() / "mvr_gallery_test";
    fs::remove_all(root);
    const fs::path shots = root / "Screenshots";
    touch(shots / "MultiverseRevival_20261130_100000.png");
    touch(shots / "MultiverseRevival_20261130_190000.png");
    touch(shots / "MultiverseRevival_20261129_235959.png");
    touch(shots / "readme.txt");
    const auto sc = gallery::scanShots(shots.string());
    CHECK(sc.size() == 3 && sc[0].file == "MultiverseRevival_20261130_190000.png" && sc[2].file == "MultiverseRevival_20261129_235959.png" && sc[0].size == 1,
          "scan: PNGs only, newest first");
    CHECK(gallery::scanShots((root / "none").string()).empty(), "a missing folder lists nothing");
    const std::string fn = screenshotFileName(1700000000);
    CHECK(fn.size() == 37 && fn.compare(0, 18, "MultiverseRevival_") == 0 && fn.compare(fn.size() - 4, 4, ".png") == 0 && fn[26] == '_', "the F12 file name has the date and time");

    // the screen: opens on the newest, Delete asks first and the answer starts on No
    GalleryScreen g;
    UiInput right, confirm, cancel;
    right.right = true;
    confirm.confirm = true;
    cancel.cancel = true;
    g.open(shots.string());
    CHECK(g.active() && g.shots().size() == 3 && g.selected() == 0 && g.thumbsLoaded() == 0, "opens on the newest, no picture loaded yet");
    g.update(right);
    g.update(confirm);
    CHECK(g.selected() == 1 && g.viewing(), "Right chooses the next, Enter views it");
    g.askDelete();
    g.update(confirm);  // the answer starts on No
    CHECK(!g.confirming() && g.shots().size() == 3 && fs::exists(shots / "MultiverseRevival_20261130_100000.png"), "Delete then Enter keeps the file");
    g.askDelete();
    g.update(right);  // No -> Yes
    g.update(confirm);
    CHECK(g.shots().size() == 2 && !fs::exists(shots / "MultiverseRevival_20261130_100000.png") && g.selected() == 1, "choosing Yes deletes it");
    CHECK(g.update(cancel) == GalleryScreen::Action::None && !g.viewing() && g.update(cancel) == GalleryScreen::Action::Back, "Esc leaves the picture, then the screen");
    g.close();

    fs::remove_all(root);
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
