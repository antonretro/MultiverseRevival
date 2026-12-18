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
#include "engine/render/PreviewJobs.h"
#include "game/editor/PreviewSchedule.h"
#include "game/editor/PreviewReadback.h"
#include "game/editor/PreviewWorker.h"
#include <stdexcept>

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
    FrameWork frame;
    frame.spentMs = 1.75;
    check(frame.available(b, 1) && !frame.available(b, 1.25),
          "two ticks share one upload and drawing budget until render");
    frame.drew = true;
    check(!frame.available(b), "no extra uploads after a sample stage draw in the same frame");
    frame.rendered();
    check(frame.spentMs == 0 && frame.available(b), "render renews the preview budget");
    check(frame.framesSinceDraw == 1, "catch-up ticks do not consume the gap between expensive draws");
    frame.input();
    for (int i = 0; i < 3; ++i) frame.rendered();
    check(frame.scrolling(), "nine catch-up ticks over three frames cannot trigger a new drawing while scrolling");
    frame.rendered();
    check(!frame.scrolling(), "drawing can resume after four rendered frames without input");
    frame.input();
    check(frame.scrolling(), "a new scroll event restarts the quiet period");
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
    s.drawnSinceRender = true;
    check(decide(b, s, {false, true}) == Step::Skip, "one drawing per rendered frame (several ticks per frame on a slow machine)");
    s.drawnSinceRender = false;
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
    const auto w = order(q, seen, "SMB", "SMW", "NSMBU|Overworld");
    check(w.size() == 5 && q[w[0]].first == "NSMBU", "a running warm-up keeps first place while it is queued");
    const auto w2 = order(q, {}, "SMB", "", "NSMBU|Overworld");
    check(w2.size() == 5 && q[w2[0]].first == "NSMBU", "...even on a tick with no screen list");
}

// A cold picker: 8 cards of the focused style (no PNGs), 6 style icons with PNGs, and one off-screen leftover (no PNG) at the
// front of the line. Drawings cost 40 ms of UI time, warm-ups take 10 ticks, PNG decodes 2 ticks. The loop mirrors
// Editor::tickThemeMenu; the screen (the seen set) is drawn every `ticksPerRender` ticks (GameLoop runs up to 5 ticks per
// frame on a slow machine). clearSeenEachTick: the seen set is empty on the ticks between renders (the bug of 200bb342: the
// first candidate flipped and every flip restarted the warm-up, so nothing was drawn below 60 fps).
static void simulation(int ticksPerRender, bool clearSeenEachTick) {
    const Budget b;
    std::vector<std::pair<std::string, std::string>> queue;
    std::set<std::string> cached, seen;
    queue.push_back({"S9", "Leftover"});
    for (int i = 0; i < 8; ++i) queue.push_back({"SMB", "T" + std::to_string(i)});
    for (int i = 0; i < 6; ++i) {
        queue.push_back({"S" + std::to_string(i), "Overworld"});
        cached.insert("S" + std::to_string(i) + "|Overworld");
    }
    auto render = [&] {  // what the picker shows: the focused style's cards and the style icons still missing
        seen.clear();
        for (const auto& q : queue)
            if (q.first != "S9") seen.insert(q.first + "|" + q.second);
    };
    render();
    std::map<std::string, int> loading;  // key -> ticks left
    std::string warmKey, held;
    int warmTicks = 0, sinceDraw = 1000, idle = 0, drawn = 0, loaded = 0, firstPicture = -1, maxDrawsInFrame = 0, minGap = 1000;
    int lastDraw = -1000, drawsWhileScrolling = 0, warmStarts = 0, drawsThisFrame = 0;
    bool drawnSinceRender = false;
    int tick = 0;
    for (; tick < 1200 && (drawn < 9 || loaded < 6); ++tick) {
        if (tick > 0 && tick % ticksPerRender == 0) {  // a frame is drawn between these ticks
            render();
            maxDrawsInFrame = std::max(maxDrawsInFrame, drawsThisFrame);
            drawsThisFrame = 0;
            drawnSinceRender = false;
        }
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
        bool candidate = false;
        std::vector<size_t> done;
        for (const size_t i : order(queue, seen, "SMB", held, warmKey)) {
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
            s.drawnSinceRender = drawnSinceRender;
            const Step step = decide(b, s, {isCached, true});
            if (!isCached) candidate = true;
            if (step == Step::Stop) break;
            if (step == Step::Skip) continue;
            if (step == Step::Load) { loading[k] = 2; done.push_back(i); spent += 0.2; continue; }
            if (step == Step::Warm) { warmKey = k; warmTicks = 0; ++warmStarts; spent += 1.0; continue; }
            done.push_back(i);  // Draw
            if (scrolling) ++drawsWhileScrolling;
            ++drawn;
            ++drawsThisFrame;
            if (firstPicture < 0) firstPicture = tick;
            minGap = std::min(minGap, tick - lastDraw);
            lastDraw = tick;
            held = queue[i].first;
            sinceDraw = 0;
            drawnSinceRender = true;
            warmKey.clear();
            spent += 40;
            break;
        }
        std::sort(done.rbegin(), done.rend());
        for (const size_t i : done) queue.erase(queue.begin() + static_cast<std::ptrdiff_t>(i));
        if (clearSeenEachTick) seen.clear();
    }
    maxDrawsInFrame = std::max(maxDrawsInFrame, drawsThisFrame);
    char tag[96];
    std::snprintf(tag, sizeof tag, "[%d ticks per frame%s]", ticksPerRender, clearSeenEachTick ? ", screen list empty between frames" : "");
    std::printf("     simulation %s: %d drawn, %d loaded in %d ticks, first picture at tick %d, closest drawings %d ticks apart, %d warm-ups\n",
                tag, drawn, loaded, tick, firstPicture, minGap, warmStarts);
    auto say = [&](const char* what) { static std::string s; s = std::string(what) + " " + tag; return s.c_str(); };
    check(drawn == 9 && loaded == 6, say("every card and icon gets its picture"));
    check(warmStarts == drawn, say("no warm-up is ever restarted (each runs to its drawing)"));
    check(firstPicture >= 0 && firstPicture <= 4, say("saved pictures show within a few ticks of opening (not behind a drawing)"));
    check(maxDrawsInFrame <= 1, say("never more than one drawing in a rendered frame"));
    check(minGap >= b.drawGapTicks, say("drawings are spaced out"));
    check(drawsWhileScrolling == 0, say("nothing is drawn while the player scrolls"));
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
    // A switch's prefetch (the focused card's Apply) is copied, not used up, while a picker picture is drawn.
    prefetch::request({files[2]});
    for (int i = 0; i < 400 && prefetch::pending({files[2]}) > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    {
        prefetch::ShareScope share;
        SDL_Surface* copy = prefetch::take(files[2]);
        check(copy && copy->w == 256, "while a picture is drawn: the switch's decoded sheet is copied");
        if (copy) SDL_FreeSurface(copy);
        prefetch::forget({files[2]});  // (only add()ed files are dropped)
    }
    SDL_Surface* apply = prefetch::take(files[2]);
    check(apply != nullptr, "...and Apply still finds it decoded");
    if (apply) SDL_FreeSurface(apply);
    prefetch::shutdown();
    fs::remove_all(dir, ec);
}

static void readbackFailures() {
    auto surface = [](int w, int h) {
        return SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    };
    SDL_Surface* window = surface(80, 48);
    SDL_Surface* dst = surface(16, 12);
    SDL_Renderer* r = window ? SDL_CreateSoftwareRenderer(window) : nullptr;
    auto texture = [r](int access, int w, int h) {
        return r ? SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, access, w, h) : nullptr;
    };
    SDL_Texture* old = texture(SDL_TEXTUREACCESS_TARGET, 64, 40);
    SDL_Texture* card = texture(SDL_TEXTUREACCESS_TARGET, 16, 12);
    SDL_Texture* invalid = texture(SDL_TEXTUREACCESS_STATIC, 16, 12);
    const bool ready = old && card && invalid && dst && SDL_SetRenderTarget(r, old) == 0;
    check(ready, "preview failure fixtures use a larger active target");
    if (ready) {
        SDL_FillRect(dst, nullptr, 0xff123456);
        auto intact = [&] {
            return SDL_GetRenderTarget(r) == old && *static_cast<Uint32*>(dst->pixels) == 0xff123456;
        };
        check(!preview::readPixels(r, nullptr, dst) && intact(), "missing texture never reads the window");
        check(!preview::readPixels(r, card, nullptr) && intact(), "failed allocation leaves renderer untouched");
        check(!preview::readPixels(r, old, dst) && intact(), "oversized target rejected");
        check(!preview::readPixels(r, invalid, dst) && intact(), "failed target switch never reads the prior target");
        SDL_SetRenderTarget(r, card);
        SDL_SetRenderDrawColor(r, 17, 34, 51, 255);
        SDL_RenderClear(r);
        SDL_SetRenderTarget(r, old);
        check(preview::readPixels(r, card, dst) && SDL_GetRenderTarget(r) == old &&
              *static_cast<Uint32*>(dst->pixels) == 0xff112233, "next valid card renders and restores the prior target");
        SDL_SetRenderTarget(r, nullptr);
    }
    SDL_DestroyTexture(invalid);
    SDL_DestroyTexture(card);
    SDL_DestroyTexture(old);
    SDL_DestroyRenderer(r);
    SDL_FreeSurface(dst);
    SDL_FreeSurface(window);
}

int main() {
    struct CannotLaunch {
        CannotLaunch() = default;
        CannotLaunch(const CannotLaunch&) { throw std::runtime_error("worker unavailable"); }
        int operator()() const { return 1; }
    } unavailable;
    auto rejected = preview::start(unavailable);
    auto firstWorker = previewjobs::launch([] {});
    auto failedWorker = previewjobs::launch(unavailable);
    check(firstWorker.joinable() && !failedWorker.joinable(), "second prefetch worker failure preserves the first");
    if (firstWorker.joinable()) firstWorker.join();
    if (failedWorker.joinable()) failedWorker.join();
    check(!previewjobs::tryRead([]() -> SDL_Surface* { throw std::bad_alloc(); }), "prefetch allocation failure returns no surface");
    check(previewjobs::tryRead([]() -> std::string { throw std::runtime_error("folder unavailable"); }).empty(),
          "a failed theme scan cannot validate a cached picture");
    check(previewjobs::fits(4096, 6144, 24u << 20) && !previewjobs::fits(4096, 6145, 24u << 20) &&
          !previewjobs::fits(static_cast<size_t>(-1), 2, 24u << 20), "decoded sheet cap checks pitch without overflow");
    check(!rejected.valid(), "failed worker launch stays out of the poll queue");
    auto decode = preview::start([]() -> SDL_Surface* { throw std::runtime_error("bad PNG"); });
    check(decode.valid() && !preview::finish(decode), "throwing decoder becomes a cache miss");
    auto encode = preview::start([]() -> int { throw std::runtime_error("write error"); });
    check(encode.valid() && preview::finish(encode) == 0, "throwing encoder reports a failed save");
    auto next = preview::start([] { return 2; });
    check(preview::finish(next) == 2, "later worker preserves pending rename result");
    readbackFailures();
    rules();
    ordering();
    for (const int tpr : {1, 2, 3, 5})
        for (const bool flicker : {false, true}) simulation(tpr, flicker);
    prefetchPool();
    std::printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}
