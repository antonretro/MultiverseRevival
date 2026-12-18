// Theme picker pictures: when to do which piece of work on the UI thread (b6-pickerperf, Beta 6 row 12, Anthony: "The theme
// menu still takes a while to load"). Pure rules, no SDL, so tests check them (tests/preview_schedule_test.cpp).
//
// Measured on the installed Beta 6 (E:/mvr_tmp/b6proof/speed): a fresh picture (the sample stage drawn in a style) cost
// 100-3000 ms on the UI thread, nearly all of it PNG decodes of the style's sheets (LayerAirship06 648 ms, MapObject 307 ms,
// Background 100-250 ms...), and the idle editor drew ~900 of them in the background, one per frame. Now:
//   - pictures are made only for what the picker shows (cards, style icons, the focused style while idle), never outside it;
//   - before a picture is drawn its sheets are decoded on the prefetch workers ("warming"); the drawing waits for that
//     (or for a time-out), so the UI thread only uploads them;
//   - saved pictures (PNG) decode on worker threads and never wait behind a picture that must be drawn;
//   - at most one drawing per kDrawGap frames, only when this frame has budget left and the player is not scrolling;
//   - new PNGs are encoded and written on a worker thread.
#pragma once
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace mvr::previewsched {

struct Budget {
    double frameMs = 3.0;       // UI-thread time per frame for picture work (uploads, starting decodes); a drawing only starts under it
    int drawIdleTicks = 8;      // ticks without input before a drawing may start (scrolling / typing stays smooth)
    int drawGapTicks = 3;       // frames between two drawings (the shimmer and the cursor keep moving)
    int warmTimeoutTicks = 60;  // a drawing waits at most this long for its sheets (1 s at 60 Hz), then loads what is left itself
    int maxLoads = 4;           // saved pictures decoding at once
    int maxSaves = 8;           // new pictures being encoded / written at once (the drawing waits when they pile up)
};

// A slow device can run several simulation ticks between two rendered frames.
// Only count time inside preview work, not the physics or input between ticks.
struct FrameWork {
    double spentMs = 0;
    int idleFrames = 0;
    int framesSinceDraw = 1000;
    bool drew = false;
    void rendered() {
        spentMs = 0;
        if (drew) framesSinceDraw = 0;
        if (framesSinceDraw < 1000) ++framesSinceDraw;
        drew = false;
        if (idleFrames < 4) ++idleFrames;
    }
    void input() { idleFrames = 0; }
    bool scrolling() const { return idleFrames < 4; }
    bool available(const Budget& b, double currentMs = 0) const {
        return !drew && spentMs + currentMs < b.frameMs;
    }
};

// What to do with the job at the front of the line.
enum class Step {
    Load,  // a saved picture: decode it on a worker thread
    Warm,  // a picture to draw: start decoding its sheets
    Draw,  // a picture to draw whose sheets are ready: draw it now
    Skip,  // not now (leave it queued, look at the next one)
    Stop,  // this frame's budget is spent
};

struct Job {
    bool cached = false;  // a saved picture is there (or one to show before its check)
    bool known = false;   // the style's fingerprint is ready (a drawing needs it for hash.txt)
};

struct State {
    int idleTicks = 0;          // since the last input in the picker
    int ticksSinceDraw = 1000;  // since the last drawing
    double spentMs = 0;         // picture work so far this frame
    int loadsInFlight = 0;
    int savesInFlight = 0;
    bool warming = false;       // this job's sheets were asked for
    int warmTicks = 0;          // ...that many ticks ago
    int warmPending = 0;        // ...and that many are still decoding
    bool drawnSinceRender = false;  // a drawing already ran since the last rendered frame (several ticks per frame on a slow machine)
};

inline bool overBudget(const Budget& b, const State& s) { return s.spentMs >= b.frameMs; }

inline bool warmDone(const Budget& b, const State& s) { return s.warmPending <= 0 || s.warmTicks >= b.warmTimeoutTicks; }

inline Step decide(const Budget& b, const State& s, const Job& j) {
    if (overBudget(b, s)) return Step::Stop;
    if (j.cached) return s.loadsInFlight >= b.maxLoads ? Step::Skip : Step::Load;
    if (!j.known) return Step::Skip;                        // the fingerprint comes from the worker; never a folder walk here
    if (s.idleTicks < b.drawIdleTicks) return Step::Skip;   // the player is scrolling or typing
    if (!s.warming) return Step::Warm;                      // (cheap: a directory listing per folder, decodes go to the workers)
    if (!warmDone(b, s)) return Step::Skip;
    if (s.ticksSinceDraw < b.drawGapTicks || s.savesInFlight >= b.maxSaves || s.drawnSinceRender) return Step::Skip;
    return Step::Draw;
}

// The order the line is worked in: the picture whose warm-up is running (it keeps its place while it is queued, so a
// changing screen never restarts it: review of 200bb342), the focused style's cards on screen, then other pictures on
// screen (style icons), then pictures of the style the preview viewer holds (no reload), then the rest. Returns indexes
// into `queue`.
inline std::vector<size_t> order(const std::vector<std::pair<std::string, std::string>>& queue, const std::set<std::string>& seen,
                                 const std::string& focusedStyle, const std::string& heldStyle, const std::string& warmKey = "") {
    std::vector<size_t> out;
    out.reserve(queue.size());
    auto rank = [&](size_t i) {
        const auto& q = queue[i];
        const std::string k = q.first + "|" + q.second;
        if (!warmKey.empty() && k == warmKey) return -1;
        const bool shown = seen.count(k) > 0;
        if (shown && q.first == focusedStyle) return 0;
        if (shown) return 1;
        if (!heldStyle.empty() && q.first == heldStyle) return 2;
        return 3;
    };
    for (int r = -1; r <= 3; ++r)
        for (size_t i = 0; i < queue.size(); ++i)
            if (rank(i) == r) out.push_back(i);
    return out;
}

// The background pass outside the picker (the idle editor drawing every style's pictures) is off unless asked for: it was
// the "editor runs at 1/4 speed" part of the report.
constexpr bool kBackgroundPassDefault = false;

}  // namespace mvr::previewsched
