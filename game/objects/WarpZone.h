#pragma once
#include <cmath>
#include <cstdlib>
#include <string>

namespace mvr {

// EventObject 6009 WarpZoneText (2019 0x005972E0 ctor, vf32 show/fall, vf40 draw; 78 same class).
//   properties Text, IsFront, Shadow, ActionType, Color, Scale
//   show      once the end of the text's 256 px page reaches the right edge of the camera
//   action 1  blink: hidden for the first 24 of every 48 ticks (age % 0x30 < 0x18)
//   action 2  fall: y -= 0.5 per tick after it is shown (speed inferred; the decomp reads a float constant)
//   shiny     ShinyColor (Demo 2.1 FUN_004dd600) [C]: a glint of that colour runs along the text: a letter at x is mixed toward it
//             by sin(2 pi p / 208), p = x - 4 * age, while that is above 0 and |p mod 416| >= 208
//   draw      world font (FontPP), Color | 0xFF000000, optional 1 px shadow, Scale (default 1)
struct WarpZoneText {
    float x = 0, y = 0;
    std::string text;
    bool front = false, shadow = false;
    int action = 0;
    unsigned color = 0xFFFFFFFFu;
    float scale = 1.0f;
    int age = 0;
    bool shown = false;
    bool shiny = false;
    unsigned shinyColor = 0xFFFFFFFFu;

    // The colour of the letter at world x (0xAARRGGBB).
    unsigned colorAt(float worldX) const {
        if (!shiny) return color;
        const int p = static_cast<int>(worldX) - age * 4;
        if (std::abs(p % 416) < 208) return color;
        const double k = std::sin(2.0 * 3.14159265358979 * p / 208.0);
        if (k <= 0.0) return color;
        unsigned out = 0xFF000000u;
        for (int s = 0; s <= 16; s += 8)
            out |= (static_cast<unsigned>(((color >> s) & 0xff) * (1.0 - k) + ((shinyColor >> s) & 0xff) * k) & 0xffu) << s;
        return out;
    }

    WarpZoneText() = default;
    WarpZoneText(float x, float y, std::string text, bool front, bool shadow, int action, unsigned color, float scale)
        : x(x), y(y), text(std::move(text)), front(front), shadow(shadow), action(action), color(color), scale(scale) {}

    void tick(float camX, float worldW) {
        ++age;
        if (!shown) {
            const int page = static_cast<int>(std::floor((x - 8.0f) / 256.0f));
            if (static_cast<float>((page + 1) * 256) - camX <= worldW + 8.0f) shown = true;
        } else if (action == 2) {
            y -= 0.5f;
        }
    }

    bool visible() const {
        if (!shown) return false;
        if (action == 1 && age % 0x30 < 0x18) return false;
        return true;
    }
};

// EventObject 6016 WarpZoneFlag: when the camera reaches the flag's 256 px page it spawns one
// "WELCOME TO WARP ZONE!" text at (page * 256 + 40, 112), then sends itself event 0x76 (one shot).
struct WarpZoneFlag {
    float x = 0, y = 0;
    bool fired = false;
};

// EventObject 6056 BoundaryWarp (Demo 2.1 inline handler). Width/Height are in tiles; direction 0
// triggers at the object's top line, direction 1 at its bottom line. StageName sends Mario to that
// sub-stage at TargetIndex; without it the warp pairs with the object whose Index/TargetIndex match.
struct BoundaryWarp {
    float x = 0, y = 0;
    int widthTiles = 16, heightTiles = 1;
    int direction = 0, index = 0, targetIndex = 0;
    std::string stage;
    bool endOfStage = false;
    bool used = false;
};

}  // namespace mvr
