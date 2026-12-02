#pragma once
#include <cstdint>
#include <functional>
#include <vector>

struct SDL_Renderer;

namespace mvr {

// Touch controls (ours, not in any original build). Finger positions in normalized window coordinates (0..1, as SDL
// reports them) become the same button presses a keyboard or a pad gives, so the game binds buttons, not fingers.
//
// Layout (landscape): a d-pad on the left (a finger slides across the cross and can hold two directions at once),
// Jump (big) and Run / Fire on the right, Start in the top-right corner and Back in the top-left corner.
// Several fingers at once are fine: each finger holds its own button and a button is held while any finger is on it.
//
// Pure logic, no SDL events in here: the app feeds finger down / motion / up and maps the returned edges.
// Item: the Item Box's button (above Run), there only while setItemButton(true) (stages with the Item Box card).
enum class TouchButton : int { Left, Right, Up, Down, Jump, Run, Start, Back, Item, Count };

constexpr uint32_t touchBit(TouchButton b) { return 1u << static_cast<int>(b); }

struct TouchEdge {
    TouchButton button = TouchButton::Left;
    bool down = false;
};

// A rectangle in normalized window coordinates, both ends inclusive.
struct TouchRect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool contains(float x, float y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

class TouchControls {
public:
    static constexpr int kMaxFingers = 10;
    static constexpr uint32_t kOverlayMs = 5000;  // the overlay stays up this long after a touch (ours)

    // Finger events. Each returns the button edges (press / release) in `out`, in button order.
    void fingerDown(int64_t id, float x, float y, uint32_t nowMs, std::vector<TouchEdge>& out);
    void fingerMotion(int64_t id, float x, float y, std::vector<TouchEdge>& out);
    void fingerUp(int64_t id, std::vector<TouchEdge>& out);
    // Lifts every finger (focus loss, or the overlay is torn down): releases everything held.
    void releaseAll(std::vector<TouchEdge>& out);

    bool held(TouchButton b) const { return (state_ & touchBit(b)) != 0; }
    // Fingers that started on a control (d-pad or button). The app drops SDL's synthetic mouse events while > 0, so
    // one press is not also a click.
    int controlFingers() const;

    bool hasTouched() const { return touched_; }
    // The Item button (TouchButton::Item) is shown and pressable only while on (the app: a stage with the Item Box card).
    void setItemButton(bool on) { itemButton_ = on; }
    bool itemButton() const { return itemButton_; }
    uint32_t lastTouchMs() const { return lastTouch_; }

    // Directions under a point of the d-pad (0 outside the cross or inside its centre dead zone).
    uint32_t dpadMask(float x, float y) const;
    // The button under a point (0 if none). Not the d-pad.
    uint32_t buttonMask(float x, float y) const;

    // Zones (normalized). The d-pad box covers the left cross; Left..Down are its arms, the others their buttons.
    static TouchRect dpadBox();
    static TouchRect rectOf(TouchButton b);

private:
    struct Finger {
        int64_t id = 0;
        uint32_t mask = 0;
        bool used = false;
        bool control = false;  // started on the d-pad or a button
        bool dpad = false;     // a d-pad finger follows the finger's position
    };
    void recompute(std::vector<TouchEdge>& out);
    Finger* find(int64_t id);

    Finger fingers_[kMaxFingers]{};
    uint32_t state_ = 0;
    bool touched_ = false;
    bool itemButton_ = false;
    uint32_t lastTouch_ = 0;
};

// Whether to draw the overlay: always on Android, when the config asks ("TouchControls": true), or for kOverlayMs after
// any touch. Pure, so tests can call it with any clock.
// `lastPadMs`: when a pad, TV remote or key was last used (0 = never). Input after the last touch hides the overlay
// (handhelds, TV boxes) until the next touch brings it back (Beta 5).
bool touchOverlayVisible(bool android, bool configOn, bool touched, uint32_t lastTouchMs, uint32_t nowMs,
                         uint32_t lastPadMs = 0);

// Draws the translucent overlay over a window of winW x winH pixels (call after the frame, before present). `label`
// draws a short text centred on (cx, cy) with the game's font (the caller owns the font).
void drawTouchOverlay(SDL_Renderer* r, const TouchControls& t, int winW, int winH,
                      const std::function<void(int cx, int cy, const char* text)>& label);

}  // namespace mvr
