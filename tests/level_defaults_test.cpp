// Loader defaults vs Demo 2.1 (release gate, phase 1 load check): a stage key the file does not have gets the value the
// original's Stage property table gives it. Each default here was read back from Demo 2.1's own loaded Stage by
// tools/accuracy/parity/orig_dump.py (and is cited in engine/assets/Level.cpp).
// Run: build/mvr_level_defaults_tests   (exit code 0 = all passed; no game data needed)
#include <cstdio>
#include <string>
#include "engine/assets/Level.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

int main() {
    // 1 page of empty tiles: base64(zlib(512 zero bytes)) is not needed, the one-char-per-tile v0.9 form is simplest.
    const std::string tiles(16 * 16, 'A');
    nlohmann::json base = {{"MaxPage", 1}, {"TileData", tiles}};

    Level none = levelFromJson(base, "no creator");
    CHECK(none.creator == "Unknown", "no \"Creator\" key -> \"Unknown\" (Demo 2.1 Stage default, FUN_00427450)");

    nlohmann::json empty = base;
    empty["Creator"] = "";
    CHECK(levelFromJson(empty, "empty creator").creator.empty(), "\"Creator\": \"\" stays empty (the original keeps the file's value)");

    nlohmann::json named = base;
    named["Creator"] = "Pixelcraftian";
    CHECK(levelFromJson(named, "named").creator == "Pixelcraftian", "a Creator in the file is kept");

    // Sub-stages load through the same function: an entry without "Creator" gets the same default.
    nlohmann::json sub = base;
    sub["Name"] = "Sub1";
    CHECK(levelFromJson(sub, "sub").creator == "Unknown", "a sub-stage without \"Creator\" -> \"Unknown\" too");

    CHECK(!none.raw.contains("Creator"), "the default is not written into the level data (saves stay as they were)");

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
