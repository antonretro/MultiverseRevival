// Touch controls (engine/platform/TouchControls.h): d-pad zones, multi-touch (hold a direction, press Jump), slides
// across the cross, release, and the overlay's visibility rule. No window needed.
// Run: build/mvr_touch_tests   (exit code 0 = all passed)
#include <cstdio>
#include <vector>
#include "engine/platform/TouchControls.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// Points (normalized window coordinates) inside the zones.
constexpr float kLeftX = 0.05f, kLeftY = 0.70f;     // left arm
constexpr float kRightX = 0.27f, kRightY = 0.70f;   // right arm
constexpr float kUpX = 0.16f, kUpY = 0.48f;         // up arm
constexpr float kDownX = 0.16f, kDownY = 0.90f;     // down arm
constexpr float kCentreX = 0.16f, kCentreY = 0.70f; // dead centre: no direction
constexpr float kJumpX = 0.88f, kJumpY = 0.70f;
constexpr float kRunX = 0.67f, kRunY = 0.78f;
constexpr float kStartX = 0.92f, kStartY = 0.06f;
constexpr float kBackX = 0.06f, kBackY = 0.06f;

static bool has(const std::vector<TouchEdge>& e, TouchButton b, bool down) {
    for (const TouchEdge& x : e)
        if (x.button == b && x.down == down) return true;
    return false;
}

static int countEdges(const std::vector<TouchEdge>& e) { return static_cast<int>(e.size()); }

int main() {
    // --- d-pad zones
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerDown(1, kLeftX, kLeftY, 0, e);
        CHECK(has(e, TouchButton::Left, true) && countEdges(e) == 1, "d-pad left arm presses Left only");
        CHECK(t.held(TouchButton::Left) && !t.held(TouchButton::Right), "Left is held, Right is not");
        t.fingerUp(1, e = {});
        CHECK(!t.held(TouchButton::Left), "lifting the finger releases Left");

        t.fingerDown(2, kRightX, kRightY, 0, e = {});
        CHECK(has(e, TouchButton::Right, true) && countEdges(e) == 1, "d-pad right arm presses Right only");
        t.fingerUp(2, e = {});

        t.fingerDown(3, kUpX, kUpY, 0, e = {});
        CHECK(has(e, TouchButton::Up, true) && countEdges(e) == 1, "d-pad up arm presses Up only");
        t.fingerUp(3, e = {});

        t.fingerDown(4, kDownX, kDownY, 0, e = {});
        CHECK(has(e, TouchButton::Down, true) && countEdges(e) == 1, "d-pad down arm presses Down only");
        t.fingerUp(4, e = {});

        t.fingerDown(5, kCentreX, kCentreY, 0, e = {});
        CHECK(e.empty() && !t.held(TouchButton::Left) && !t.held(TouchButton::Down),
              "d-pad dead centre presses nothing");
        CHECK(t.controlFingers() == 1, "a finger on the d-pad counts as a control finger even at centre");
        t.fingerUp(5, e = {});
        CHECK(t.controlFingers() == 0, "control finger count goes back to 0");
    }

    // --- corner of the cross gives two directions; a slide follows the finger
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerDown(1, 0.05f, 0.45f, 0, e);  // top-left corner: Left + Up
        CHECK(t.held(TouchButton::Left) && t.held(TouchButton::Up) && countEdges(e) == 2,
              "d-pad corner holds two directions");
        t.fingerMotion(1, kRightX, kRightY, e = {});  // slide to the right arm
        CHECK(has(e, TouchButton::Left, false) && has(e, TouchButton::Up, false) && has(e, TouchButton::Right, true),
              "sliding the d-pad finger releases the old directions and presses the new one");
        t.fingerMotion(1, kRightX, kRightY, e = {});
        CHECK(e.empty(), "a motion inside the same zone makes no edges");
        t.fingerMotion(1, 0.60f, 0.10f, e = {});  // off the cross: nothing held any more
        CHECK(!t.held(TouchButton::Right) && countEdges(e) == 1, "sliding off the cross releases the direction");
        t.fingerUp(1, e = {});
        CHECK(e.empty(), "a finger that released nothing lifts without edges");
    }

    // --- multi-touch: hold Right, press Jump, release Jump, release Right
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerDown(10, kRightX, kRightY, 0, e);
        CHECK(has(e, TouchButton::Right, true), "finger A holds Right");
        t.fingerDown(11, kJumpX, kJumpY, 0, e = {});
        CHECK(countEdges(e) == 1 && has(e, TouchButton::Jump, true), "finger B presses Jump, Right stays held");
        CHECK(t.held(TouchButton::Right) && t.held(TouchButton::Jump), "both held together");
        CHECK(t.controlFingers() == 2, "two control fingers");
        t.fingerUp(11, e = {});
        CHECK(countEdges(e) == 1 && has(e, TouchButton::Jump, false), "releasing Jump leaves Right held");
        CHECK(t.held(TouchButton::Right) && !t.held(TouchButton::Jump), "Right still held after Jump lifts");
        t.fingerUp(10, e = {});
        CHECK(has(e, TouchButton::Right, false) && countEdges(e) == 1, "releasing the d-pad finger releases Right");
    }

    // --- a finger that starts on a button does not slide into the d-pad
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerDown(20, kRunX, kRunY, 0, e);
        CHECK(has(e, TouchButton::Run, true), "Run zone presses Run");
        t.fingerMotion(20, kLeftX, kLeftY, e = {});
        CHECK(e.empty() && t.held(TouchButton::Run) && !t.held(TouchButton::Left),
              "a finger that started on Run ignores motion into the d-pad");
        t.fingerUp(20, e = {});
        CHECK(has(e, TouchButton::Run, false), "lifting it releases Run");
    }

    // --- Start and Back corners
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerDown(30, kStartX, kStartY, 0, e);
        CHECK(has(e, TouchButton::Start, true) && countEdges(e) == 1, "top-right corner is Start");
        t.fingerUp(30, e = {});
        t.fingerDown(31, kBackX, kBackY, 0, e = {});
        CHECK(has(e, TouchButton::Back, true) && countEdges(e) == 1, "top-left corner is Back");
        t.fingerUp(31, e = {});
    }

    // --- releaseAll lifts everything at once
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerDown(40, kLeftX, kLeftY, 0, e);
        t.fingerDown(41, kJumpX, kJumpY, 0, e = {});
        t.releaseAll(e = {});
        CHECK(countEdges(e) == 2 && !t.held(TouchButton::Left) && !t.held(TouchButton::Jump) && t.controlFingers() == 0,
              "releaseAll releases every held button");
    }

    // --- an unknown finger id and extra fingers are ignored, no crash
    {
        TouchControls t;
        std::vector<TouchEdge> e;
        t.fingerUp(99, e);
        t.fingerMotion(99, kJumpX, kJumpY, e);
        CHECK(e.empty(), "up / motion for an unknown finger does nothing");
        for (int i = 0; i < TouchControls::kMaxFingers + 3; ++i) t.fingerDown(100 + i, kJumpX, kJumpY, 0, e);
        CHECK(t.controlFingers() == TouchControls::kMaxFingers, "fingers beyond the slots are ignored, no crash");
        CHECK(t.held(TouchButton::Jump), "Jump still held with many fingers on it");
    }

    // --- overlay visibility rule
    {
        CHECK(!touchOverlayVisible(false, false, false, 0, 1000), "desktop, never touched: hidden");
        CHECK(touchOverlayVisible(false, false, true, 0, 1000), "touched 1 s ago: shown");
        CHECK(touchOverlayVisible(false, false, true, 1000, 5999), "touched 4.999 s ago: shown");
        CHECK(!touchOverlayVisible(false, false, true, 1000, 6000), "touched 5 s ago: hidden again");
        CHECK(touchOverlayVisible(true, false, false, 0, 1000), "Android: always shown");
        CHECK(touchOverlayVisible(false, true, false, 0, 1000), "config TouchControls on: always shown");
        CHECK(!touchOverlayVisible(true, false, false, 0, 1000, 500), "Android, pad used, never touched: hidden (handheld / TV box)");
        CHECK(!touchOverlayVisible(true, false, true, 400, 1000, 500), "Android, pad after the last touch: hidden");
        CHECK(touchOverlayVisible(true, false, true, 600, 1000, 500), "Android, touched after the pad: shown again");
        CHECK(!touchOverlayVisible(false, true, true, 400, 1000, 500), "config on, pad after the last touch: hidden");
        CHECK(TouchControls::kOverlayMs == 5000, "overlay stays 5 s after a touch");
    }

    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all touch checks passed", failures);
    return failures ? 1 : 0;
}
