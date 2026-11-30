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

// Boot loading screen. Original (Game.c, 2019 @ "Loading..." / v7.8 the same): a black screen with "Loading..."
// at (W/2 - 40, 116) in white [C], then "Loading... %d" redrawn every 500 ms while the load thread runs [C]; its %d
// counts those half-second ticks [C]. Ours: the load runs in steps on this thread and %d is the % done [I]; the
// screen only appears when booting takes over 100 ms and then stays at least 0.3 s, so a fast start shows nothing.
// On the 3DS it shows at once (CLAUDE.md rule 1: frame(0) is never held back there).
class BootScreen {
public:
    BootScreen(Window& window, const std::vector<std::string>& dataDirs);
    ~BootScreen();
    void frame(int pct);  // was bootFrame(pct)
    void done();          // was bootDone()

private:
    Window& window;
    const std::vector<std::string>& dataDirs;
    const Uint32 bootStart = SDL_GetTicks();
    Uint32 bootShownAt = 0;
    std::unique_ptr<TextureCache> bootTex;
    std::unique_ptr<UiSkin> bootSkin;
};

// Snapshot mode (testing): --snapshot <folder> (or MVR_SNAPSHOT) renders every level once at its start
// position, saves <folder>/NNN.bmp plus index.txt (one status line per level), then exits (returns main()'s exit code).
int runSnapshots(Window& window, std::unique_ptr<LevelViewer>& viewerPtr, const LaunchArgs& args);

}  // namespace mvr
