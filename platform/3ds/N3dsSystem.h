#pragma once
// 3DS helpers for app/main.cpp (ours). Only built for the 3DS (tools/build_3ds.py).
#ifdef __3DS__
#include <string>
#include <vector>

union SDL_Event;
namespace mvr {
class Window;
class LevelViewer;
}  // namespace mvr

namespace mvr::n3ds {

unsigned long heapUsed();    // malloc heap in use (bytes)
unsigned long linearUsed();  // linear (GPU-visible) memory in use: textures, vertices, audio
unsigned long linearTotal();
unsigned long heapTotal();
bool isNew3ds();

// Editor: the bottom screen shows the top screen at kMirrorScale (320x192). A stylus finger event on it becomes the mouse
// event at the matching top-screen point (window pixels); a touch below the mirror is dropped. True when `e` was a finger
// event (it is changed in place, or turned into SDL_FIRSTEVENT to drop it).
constexpr float kMirrorScale = 0.8f;
constexpr int kMirrorH = 192;
bool stylusToMouse(SDL_Event& e);
// Any screen: a finger on the bottom screen becomes the mouse at window point ((x - ox) / scale + addX, (y - oy) / scale +
// addY), x / y in bottom-screen pixels. A press outside `area` (bottom-screen pixels) is dropped. True when `e` was a finger
// event (changed in place, or SDL_FIRSTEVENT to drop it).
struct TouchMap {
    float scale = 1, ox = 0, oy = 0, addX = 0, addY = 0;
    int areaX = 0, areaY = 0, areaW = 320, areaH = 240;
};
bool touchToMouse(SDL_Event& e, const TouchMap& m);

// Test input without hands (args.txt, for emulator runs with no window focus): --tap=<x>,<y>@<frame> taps the bottom screen
// at that pixel, --key=<SDL key name>@<frame> presses a key (e.g. --key=Return@900). pumpTestInput(frame) pushes the
// events due this frame; logScreen() writes screen changes to log.txt so a run can be checked afterwards.
void pumpTestInput(unsigned frame);
// args.txt --shot@<frame>: both screens as one 400x480 picture, sdmc:/3ds/MultiverseRevival/shot_<frame>.bmp (read from
// the console's own framebuffers: no window needed).
void saveScreens(const std::string& path);
// args.txt --stats: the FPS / RAM line on the bottom screen (it always goes to log.txt every 10 s).
bool showStats();
void logLine(const std::string& text);

// Once per frame: frame time, RAM now, and the peak RAM of the level being played (`level` = its file or name). When the
// level changes the finished level's peak goes to sdmc:/3ds/MultiverseRevival/perf.txt.
void frameTick(const std::string& level);
// "60 fps  41/55 MB  peak 47" for the bottom screen.
std::string statsLine();
// Frame stage marks for the stats line: 0 = render start, 1 = world drawn, 2 = UI drawn, 3 = bottom drawn (ms from the render start).
void mark(int stage);

// Benchmark (platform/3ds/N3dsBench.cpp): true when sdmc:/3ds/MultiverseRevival/perf_run.txt exists; runBench plays the
// levels it lists without input, appends the numbers to perf.txt and returns the exit code.
bool benchRequested();
// Start options from sdmc:/3ds/MultiverseRevival/args.txt (same as the PC command line, e.g. --editor), split on spaces.
std::vector<std::string> sdArgs();
int runBench(Window& window, LevelViewer& viewer);

}  // namespace mvr::n3ds
#endif
