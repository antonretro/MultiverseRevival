// The loading indicator (b55, Anthony: "when things are loading like music or themes or other things add a loading like circle
// thing"). Any code that makes the player wait starts a LoadingScope; AppFrame draws kit::spinner in a corner while one is open.
//   - It only shows after the wait has lasted kDelaySec (0.15 s), so fast loads never flicker, and once shown it stays up for at
//     least kMinShowSec (0.30 s) so it is never a one-frame blink.
//   - Thread safe: begin / end may come from a worker thread (a music decode, a download); drawing is on the main thread.
//   - A "blocking" scope is for work that runs ON the main thread (the screen cannot redraw): it shows at once and presents one
//     frame (loading::presentBlocking) before the work starts; loaders with progress call loading::pump() to keep it turning.
#pragma once
#include <functional>
#include <mutex>
#include <string>
#include <vector>

struct SDL_Renderer;

namespace mvr {

class LoadingIndicator {
public:
    static constexpr double kDelaySec = 0.15;   // a wait shorter than this never shows
    static constexpr double kMinShowSec = 0.30;  // once shown, it stays at least this long

    static LoadingIndicator& get();  // the game's one indicator
    static double nowSec();          // steady clock, seconds

    // Starts a wait; returns its id for end(). `immediate` skips the delay (blocking main-thread work).
    int begin(const std::string& label, bool immediate = false, double now = nowSec());
    void end(int id, double now = nowSec());
    // Advances the timing to `now` and says whether the spinner should be drawn. Call once a frame (or any time).
    bool visible(double now = nowSec());
    std::string label();  // the most recently started open wait (or the last one shown while it lingers)
    int active();         // open waits
    void reset();         // tests

private:
    struct Wait { int id; std::string label; };
    std::mutex m_;
    std::vector<Wait> waits_;
    int nextId_ = 1;
    double firstStart_ = 0;   // when the first of the currently open waits began
    bool immediate_ = false;  // an open wait asked to show at once
    bool shown_ = false;
    double shownAt_ = 0;
    std::string lastLabel_;
};

// RAII: `LoadingScope s("Loading music");` for the length of the wait. `blocking`: main-thread work, show now and draw a frame.
class LoadingScope {
public:
    // cleanBackdrop (with blocking): the one painted frame is the card on plain black, not on the last world picture. A level
    // load uses it: the last picture is the title's attract stage or the previous level, which must not flash before the new one.
    explicit LoadingScope(const std::string& label, bool blocking = false, bool cleanBackdrop = false);
    ~LoadingScope();
    LoadingScope(const LoadingScope&) = delete;
    LoadingScope& operator=(const LoadingScope&) = delete;
    void end();  // early (idempotent)

private:
    int id_ = 0;
    std::string label_;
    bool blocking_ = false;
    bool clean_ = false;
    double t0_ = 0;
};

namespace loading {

// Draws the spinner (and label) in the top-right corner of the current kit canvas when it is due. Main thread, inside the frame.
void drawOverlay(SDL_Renderer* r);
// Main-thread work is about to block: AppContext installs a function that paints one frame (panel + spinner) and presents it.
void setPresenter(std::function<void()> present);
bool cleanBackdrop();  // an open LoadingScope asked for plain black: the presenter must not repeat the last world picture
bool hasPresenter();  // the loop is running (blocking scopes learn their durations only from then on)
// Paints the blocking panel: call from the presenter (dim, centred card, spinner, label) inside a kit canvas.
void drawBlocking(SDL_Renderer* r);
// Present a frame now (no-op without a presenter or when nothing is open).
void presentBlocking();
// For loaders with progress callbacks: presents a frame at most every ~60 ms so the spinner keeps turning.
void pump();

}  // namespace loading
}  // namespace mvr
