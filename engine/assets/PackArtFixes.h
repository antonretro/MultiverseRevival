#pragma once
// Known pack-art fixes (ours). A few community style packs ship a sprite drawn the wrong way round. We never edit
// the player's Data files; instead the game corrects these frames at draw time, from this small table. Each row
// names the pack folder (Data/Styles/<folder>), the PNG the frames come from (the exact image name, so a pack's
// themed sibling sheets such as MapObjectCastle.png, which hold other art in the same cells, stay untouched),
// an inclusive frame range of that sheet's .sprite, and the fix.
//
// The future parity checker reads kPackArtFixes / findPackArtFix() to mark these cells "known pack-art fix" instead
// of a fail: our picture differs from the pack's raw art on purpose.
#include <cstddef>
#include <string_view>

namespace mvr {

struct PackArtFix {
    std::string_view pack;   // folder name under Data/Styles
    std::string_view image;  // PNG name without extension, e.g. "MapObject"
    int firstFrame;          // inclusive frame range of the sheet's .sprite
    int lastFrame;
    bool flipV;              // draw mirrored top-to-bottom
    std::string_view evidence;
};

inline constexpr PackArtFix kPackArtFixes[] = {
    // Midway bell drawn upside down: MapObject.sprite frames 36-41 (rects 0/36/72,57 36x32, offset 18,32) show the
    // knob and wide rim at the top and the dome at the bottom. The 7.8 SML2 bell (v7.8 Resources/GameThemes/SML2)
    // and the "SML2 DEMO2" pack's bell are the right way up. Seen in azureotter's "Revamped Mario Land 2" (Beta 6
    // report). Only MapObject.png: the pack's MapObject<Theme>.png sheets hold a checkpoint flag in these cells.
    {"SML2 Up-To-Date", "MapObject", 36, 41, true,
     "MapObject.png bell frames 36-41 are drawn vertically flipped; 7.8 SML2 and SML2 DEMO2 bells are upright"},
};

// The fix for this pack / image / frame, or nullptr. Exact, case-sensitive names (folder names as on disk).
inline constexpr const PackArtFix* findPackArtFix(std::string_view pack, std::string_view image, int frame) {
    for (const PackArtFix& f : kPackArtFixes)
        if (f.pack == pack && f.image == image && frame >= f.firstFrame && frame <= f.lastFrame) return &f;
    return nullptr;
}

}  // namespace mvr
