#pragma once
// The running-Mario loading bar (Beta 6, Anthony: "a Mario running animation with the bar as it loads" / "a line with Mario
// running across the screen for when the levels are loading"). ONE draw shared by the boot loading screen
// (game/screens/Boot.cpp) and the level-load screen.
// Look: the PRESS ANY KEY pill he approved (game/states/TitleScreen.cpp): a pill rounded on all four corners, the area colour
// with the slow darker diagonal stripes (kit::stripedHeader), no shadow, no dark rule, no dark track (only a soft light
// groove). Mario's real run frames (the shared Resources/Sprite MarioSmall "Run", SMB) run on the bar's top: at the fill edge
// when the progress is known, across and around the bar when it is not. No sheet = the bar without him (never a stand-in).
#include <memory>
#include <string>
#include "engine/ui/Kit.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

struct SpriteSheet;
class TextureCache;

namespace runbar {

// Mario's run frames. Load once with load(); the texture belongs to the TextureCache given there.
struct Runner {
    std::unique_ptr<SpriteSheet> sheet;  // null: no Mario
    SDL_Texture* tex = nullptr;
    Runner();
    ~Runner();
    Runner(Runner&&) noexcept;
    Runner& operator=(Runner&&) noexcept;
    bool ok() const { return sheet && tex; }
};

// MarioSmall from <spriteDir> (a data folder's Resources/Sprite) through `tex`. Cheap (one small sheet). Never throws.
Runner load(TextureCache& tex, const std::string& spriteDir);

// Draws the bar in kit units on the current kit canvas (between kit::begin and kit::end).
//   bar:      the pill's box (u); Mario stands on its top edge, so keep ~16 u free above it.
//   progress: 0..1 = the fill; below 0 = unknown (the bar fills and Mario runs across it and loops).
//   runSec:   seconds since the screen opened (the run cycle and the unknown-progress run).
//   area:     the fill colour (default: the Adventure area's Mario red).
void draw(SDL_Renderer* r, const kit::FRect& bar, float progress, float runSec, const Runner& mario,
          kit::Argb area = kit::argb(kit::areaRgb(kit::Area::Adventure)));

}  // namespace runbar
}  // namespace mvr
