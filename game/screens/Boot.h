#pragma once
// The boot loading screen and snapshot mode (D1b: were in main() in app/main.cpp).
#include <memory>
#include <string>
#include <vector>
#include <SDL.h>

namespace mvr {

class Window;
class LevelViewer;
class TextureCache;
class UiSkin;
struct LaunchArgs;
struct SpriteSheet;

// Boot loading screen. Original (Game.c, 2019 @ "Loading..." / v7.8 the same): a black screen with "Loading..."
// at (W/2 - 40, 116) in white [C], then "Loading... %d" redrawn every 500 ms while the load thread runs [C]; its %d
// counts those half-second ticks [C]. Ours: the load runs in steps on this thread and %d is the % done [I]; the
// screen only appears when booting takes over 100 ms and then stays at least 0.3 s, so a fast start shows nothing.
// On the 3DS it shows at once (CLAUDE.md rule 1: frame(0) is never held back there).
// Look (Beta 6, Anthony: "a Mario running animation with the bar as it loads, and it has the line look that those sections
// that move have"): the menu kit's page colour, a "LOADING" headline in the game's pixel font, a rounded track whose fill
// is the kit's striped header (moving diagonal stripes, Mario red), and Mario's real run frames (shared Resources/Sprite
// MarioSmall "Run", SMB) running on the bar at its fill edge. Only cheap things load: the skin's font sheet, the
// MarioSmall sheet and its PNG. No smooth TTF is loaded here (the text falls back to the pixel font); a missing font draws
// no text, a missing Mario sheet draws the bar without him (never a placeholder).
// Proof shots: MVR_BOOT_SHOT=<folder> saves boot_<pct>.bmp strips at MVR_BOOT_SIZE (WxH, default 1280x720) on the first
// frame (pct 0, 10 ... 100, the run cycle stepping between them) and then boots on as normal.
class BootScreen {
public:
    BootScreen(Window& window, const std::vector<std::string>& dataDirs);
    ~BootScreen();
    void frame(int pct);  // was bootFrame(pct)
    void done();          // was bootDone()

private:
    void loadAssets();                                       // once: the skin (font) and Mario's run frames
    void drawCard(SDL_Renderer* r, int pct, float runSec);   // the whole screen in kit units, into the current target
    void saveProofShots();                                   // MVR_BOOT_SHOT (see above)

    Window& window;
    const std::vector<std::string>& dataDirs;
    const Uint32 bootStart = SDL_GetTicks();
    Uint32 bootShownAt = 0;
    Uint32 lastFrameAt = 0;  // the UI clock (stripes) advances by the real time between boot frames
    bool assetsTried = false;
    std::unique_ptr<TextureCache> bootTex;
    std::unique_ptr<UiSkin> bootSkin;
    std::unique_ptr<SpriteSheet> runSheet;  // MarioSmall (null: no Mario)
    SDL_Texture* runTex = nullptr;          // owned by bootTex
    // Options > Logo (game/ui/TitleLogos.h): the title logo above LOADING, the setting read from config.json in the constructor.
    std::string logoSetting = "Auto";
    bool logoTried = false;
    SDL_Texture* logoTex = nullptr;  // owned here (done() / the destructor free it)
    int logoScale = 1;               // picture pixels per design unit (titlelogo::pictureScale)
    void loadLogo();
};

// Snapshot mode (testing): --snapshot <folder> (or MVR_SNAPSHOT) renders every level once at its start
// position, saves <folder>/NNN.bmp plus index.txt (one status line per level), then exits (returns main()'s exit code).
int runSnapshots(Window& window, std::unique_ptr<LevelViewer>& viewerPtr, const LaunchArgs& args);

}  // namespace mvr
