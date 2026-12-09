// Theme picker picture scheduling (b6-pickerperf, Beta 6 row 12: "The theme menu still takes a while to load").
// Checks the rules in game/editor/PreviewSchedule.h, a frame-by-frame simulation of a cold picker (no frame does more than one
// drawing, drawings are spaced, saved pictures never wait behind a drawing, nothing is drawn while scrolling), and the
// prefetch pool's add / pending / forget the warm-up uses. No game data needed. Exit code 0 = all passed.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "engine/render/TexturePrefetch.h"
#include "game/editor/PreviewSchedule.h"

using namespace mvr;
using namespace mvr::previewsched;
namespace fs = std::filesystem;

static int fails = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}

static void rules() {
    const Budget b;
    State s;
    s.idleTicks = 0;
    check(decide(b, s, {true, false}) == Step::Load, "a saved picture loads at once, even while scrolling and before its check");
    check(decide(b, s, {false, true}) == Step::Skip, "no drawing starts while the player scrolls or types");
    s.idleTicks = b.drawIdleTicks;
    check(decide(b, s, {false, false}) == Step::Skip, "no drawing before the style's fingerprint is ready (never a folder walk)");
    check(decide(b, s, {false, true}) == Step::Warm, "a picture to draw first has its sheets decoded on the workers");
    s.warming = true;
    s.warmPending = 3;
    s.warmTicks = 5;
    check(decide(b, s, {false, true}) == Step::Skip, "...and waits while they decode (the UI thread stays free)");
    s.warmPending = 0;
    check(decide(b, s, {false, true}) == Step::Draw, "...then draws when they are ready");
    s.warmPending = 3;
    s.warmTicks = b.warmTimeoutTicks;
    check(decide(b, s, {false, true}) == Step::Draw, "...or after the time-out (a slow disk never hides a card for ever)");
    s.warmPending = 0;
    s.ticksSinceDraw = b.drawGapTicks - 1;
    check(decide(b, s, {false, true}) == Step::Skip, "two drawings are a few frames apart");
    s.ticksSinceDraw = 1000;
    s.savesInFlight = b.maxSaves;
    check(decide(b, s, {false, true}) == Step::Skip, "drawings wait when the PNG writer falls behind");
    s.savesInFlight = 0;
    s.loadsInFlight = b.maxLoads;
    check(decide(b, s, {true, true}) == Step::Skip, "saved pictures: only a few decodes at once");
    s.loadsInFlight = 0;
    s.spentMs = b.frameMs;
    check(decide(b, s, {true, true}) == Step::Stop && decide(b, s, {false, true}) == Step::Stop,
          "the frame's budget spent: nothing more this frame");
    check(b.frameMs <= 4.0 && b.drawGapTicks >= 2, "budget: at most 4 ms of picture work a frame, a drawing every few frames");
    check(!kBackgroundPassDefault, "the idle editor makes no theme pictures outside the picker (off by default)");
}

static void ordering() {
    const std::vector<std::pair<std::string, std::string>> q = {
        {"SMW", "Castle"}, {"SMB", "Underground"}, {"SMB3", "Overworld"}, {"SMB", "Overworld"}, {"NSMBU", "Overworld"}};
    const std::set<std::string> seen = {"SMB|Overworld", "SMB3|Overworld", "SMB|Underground"};
    const auto o = order(q, seen, "SMB", "SMW");
    check(o.size() == q.size(), "order keeps every job");
    check(o.size() == 5 && q[o[0]].first == "SMB" && q[o[1]].first == "SMB", "the focused style's cards on screen come first");
    check(o.size() == 5 && q[o[2]].first == "SMB3", "...then other pictures on screen (style icons)");
    check(o.size() == 5 && q[o[3]].first == "SMW", "...then the style the preview viewer holds (no reload)");
    check(o.size() == 5 && q[o[4]].first == "NSMBU", "...then the rest");
}

// A cold picker: 8 cards of the focused style (no PNGs) and 6 style icons with PNGs. Drawings cost 40 ms of UI time, warm-ups
// take 10 ticks, PNG decodes 2 ticks. The loop mirrors Editor::tickThemeMenu.
static void simulation() {
    const Budget b;
    std::vector<std::pair<std::string, std::string>> queue;
    std::set<std::string> cached, seen;
    for (int i = 0; i < 8; ++i) queue.push_back({"SMB", "T" + std::to_string(i)});
    for (int i = 0; i < 6; ++i) {
        queue.push_back({"S" + std::to_string(i), "Overworld"});
        cached.insert("S" + std::to_string(i) + "|Overworld");
    }
    for (const auto& q : queue) seen.insert(q.first + "|" + q.second);
    std::map<std::string, int> loading;  // key -> ticks left
    std::string warmKey, held;
    int warmTicks = 0, sinceDraw = 1000, idle = 0, drawn = 0, loaded = 0, firstPicture = -1, maxDrawsInFrame = 0, minGap = 1000;
    int lastDraw = -1000, drawsWhileScrolling = 0;
    for (int tick = 0; tick < 600 && (drawn < 8 || loaded < 6); ++tick) {
        const bool scrolling = tick >= 100 && tick < 130;  // the player scrolls for half a second
        idle = scrolling ? 0 : idle + 1;
        for (auto it = loading.begin(); it != loading.end();)
            if (--it->second <= 0) {
                ++loaded;
                if (firstPicture < 0) firstPicture = tick;
                it = loading.erase(it);
            } else {
                ++it;
            }
        ++sinceDraw;
        if (!warmKey.empty()) ++warmTicks;
        double spent = 0;
        int drawsThisFrame = 0;
        bool candidate = false;
        std::vector<size_t> done;
        for (const size_t i : order(queue, seen, "SMB", held)) {
            const std::string k = queue[i].first + "|" + queue[i].second;
            const bool isCached = cached.count(k) > 0;
            if (!isCached && candidate) continue;
            State s;
            s.idleTicks = idle;
            s.ticksSinceDraw = sinceDraw;
            s.spentMs = spent;
            s.loadsInFlight = static_cast<int>(loading.size());
            s.warming = !isCached && warmKey == k;
            s.warmTicks = warmTicks;
            s.warmPending = s.warming && warmTicks < 10 ? 1 : 0;
            const Step step = decide(b, s, {isCached, true});
            if (!isCached) candidate = true;
            if (step == Step::Stop) break;
            if (step == Step::Skip) continue;
            if (step == Step::Load) { loading[k] = 2; done.push_back(i); spent += 0.2; continue; }
            if (step == Step::Warm) { warmKey = k; warmTicks = 0; spent += 1.0; continue; }
            done.push_back(i);  // Draw
            if (scrolling) ++drawsWhileScrolling;
            ++drawn;
            ++drawsThisFrame;
            if (firstPicture < 0) firstPicture = tick;
            minGap = std::min(minGap, tick - lastDraw);
            lastDraw = tick;
            held = queue[i].first;
            sinceDraw = 0;
            warmKey.clear();
            spent += 40;
            break;
        }
        std::sort(done.rbegin(), done.rend());
        for (const size_t i : done) queue.erase(queue.begin() + static_cast<std::ptrdiff_t>(i));
        maxDrawsInFrame = std::max(maxDrawsInFrame, drawsThisFrame);
    }
    std::printf("     simulation: %d drawn, %d loaded, first picture at tick %d, closest drawings %d ticks apart\n", drawn, loaded,
                firstPicture, minGap);
    check(drawn == 8 && loaded == 6, "every card and icon gets its picture");
    check(firstPicture >= 0 && firstPicture <= 4, "saved pictures show within a few frames of opening (not behind a drawing)");
    check(maxDrawsInFrame <= 1, "never more than one drawing in a frame");
    check(minGap >= b.drawGapTicks, "drawings are spaced out");
    check(drawsWhileScrolling == 0, "nothing is drawn while the player scrolls");
}

static void prefetchPool() {
    const fs::path dir = fs::temp_directory_path() / "mvr_preview_schedule_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    std::vector<fs::path> files;
    for (int i = 0; i < 3; ++i) {
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 256, 256, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_FillRect(s, nullptr, 0xFF102030u + static_cast<Uint32>(i));
        files.push_back(dir / ("Sheet" + std::to_string(i) + ".png"));
        IMG_SavePNG(s, files.back().string().c_str());
        SDL_FreeSurface(s);
    }
    check(prefetch::pending(files) == 0, "nothing pending before anything is asked for");
    prefetch::add(files);
    for (int i = 0; i < 400 && prefetch::pending(files) > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    check(prefetch::pending(files) == 0, "add: the sheets decode on the workers (pending drops to 0)");
    prefetch::add({files[0]});  // asking again never cancels or decodes twice
    SDL_Surface* got = prefetch::take(files[0]);
    check(got && got->w == 256, "a warmed sheet is taken decoded");
    if (got) SDL_FreeSurface(got);
    prefetch::forget({files[1], files[2]});
    check(prefetch::take(files[1]) == nullptr && prefetch::take(files[2]) == nullptr, "forget frees the sheets nobody took");
    const std::vector<fs::path> later = {files[1]};
    prefetch::add(later);
    prefetch::request({});  // a switch prefetch request: drops queued files of older requests, never crashes
    for (int i = 0; i < 400 && prefetch::pending(later) > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    check(prefetch::pending(later) == 0, "pending never waits for ever after a newer request");
    SDL_Surface* kept = prefetch::take(files[1]);
    check(kept != nullptr, "a style switch's prefetch request never cancels a picker warm-up");
    if (kept) SDL_FreeSurface(kept);
    prefetch::shutdown();
    fs::remove_all(dir, ec);
}

int main() {
    rules();
    ordering();
    simulation();
    prefetchPool();
    std::printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}
