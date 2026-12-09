// Known pack-art fixes table (engine/assets/PackArtFixes.h, ours): the lookup the draw code and the future parity
// checker use. Run: build/mvr_pack_art_fix_tests   (exit code 0 = all passed; needs no game data)
#include <cstdio>
#include "engine/assets/PackArtFixes.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                                    \
    do {                                                                                     \
        if (cond) std::printf("ok:   %s\n", what);                                           \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; }    \
    } while (0)

// The table is usable at compile time (the checker can build its own list from it).
static_assert(findPackArtFix("SML2 Up-To-Date", "MapObject", 36) != nullptr);
static_assert(findPackArtFix("SML2 Up-To-Date", "MapObject", 42) == nullptr);

int main() {
    for (int fi = 36; fi <= 41; ++fi) {
        const PackArtFix* f = findPackArtFix("SML2 Up-To-Date", "MapObject", fi);
        CHECK(f && f->flipV, "SML2 Up-To-Date MapObject bell frames 36-41 flip vertically");
    }
    CHECK(!findPackArtFix("SML2 Up-To-Date", "MapObject", 35), "frame 35 (before the bell) is not touched");
    CHECK(!findPackArtFix("SML2 Up-To-Date", "MapObject", 42), "frame 42 (touched flag) is not touched");
    CHECK(!findPackArtFix("SML2 Up-To-Date", "MapObjectCastle", 36), "themed sibling sheet (holds a flag there) is not touched");
    CHECK(!findPackArtFix("SML2 DEMO2", "MapObject", 36), "another pack's upright bell is not touched");
    CHECK(!findPackArtFix("SML2", "MapObject", 36), "the official SML2 style is not touched");
    CHECK(!findPackArtFix("sml2 up-to-date", "MapObject", 36), "names are exact (folder names as on disk)");
    for (const PackArtFix& f : kPackArtFixes) {
        CHECK(!f.pack.empty() && !f.image.empty(), "every row names a pack and an image");
        CHECK(f.firstFrame >= 0 && f.firstFrame <= f.lastFrame, "every row has a valid frame range");
        CHECK(!f.evidence.empty(), "every row says where the evidence is");
        CHECK(f.flipV, "every row fixes something");
    }
    if (failures) std::printf("\n%d check(s) failed\n", failures);
    else std::printf("\nall checks passed\n");
    return failures ? 1 : 0;
}
