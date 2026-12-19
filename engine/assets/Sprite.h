#pragma once
#include <string>
#include <unordered_map>
#include <vector>

namespace mvr {

// A ".sprite" file ("Neoarc's Sprite v1.3 / v2.0"): frames on one PNG sheet plus named animations.
//   Frames[i].Rect   = "x1 y1 x2 y2" on the sheet
//   Frames[i].Offset = "ox oy" — the anchor (feet, bottom-centre) inside the frame
//   NamedAnimations  = { Name, Frames: "1,2,3", Delay? }
// Status: confirmed against MarioSmall.sprite (55 frames) and the tile/enemy sprites.
struct SpriteFrame {
    int x = 0, y = 0, w = 0, h = 0;  // source rect on the sheet
    float ox = 0, oy = 0;            // anchor inside the frame
    // "SubPositions" [{"Name": "Helmet", "Position": "x y"}]: where a worn helmet's anchor goes, from the player's
    // position (feet), per frame (player sheets; Demo FUN_0061c450 reads it [C]).
    bool hasHelmet = false;
    float hx = 0, hy = 0;
    // Separate frame-relative anchor for the suit rotor. Some poses deliberately omit it.
    bool hasRotor = false;
    float rotorX = 0, rotorY = 0;
};

struct SpriteAnimation {
    std::vector<int> frames;
    int delay = 0;  // ticks per frame as stored; 0 = not specified
};

struct SpriteSheet {
    std::string image;  // PNG name without extension (defaults to the .sprite file's name)
    std::vector<SpriteFrame> frames;
    std::unordered_map<std::string, SpriteAnimation> animations;

    const SpriteAnimation* animation(const std::string& name) const {
        auto it = animations.find(name);
        return it == animations.end() ? nullptr : &it->second;
    }
};

// Loads "<dir>/<name>.sprite". Throws std::runtime_error on failure.
SpriteSheet loadSprite(const std::string& dir, const std::string& name);

}  // namespace mvr
