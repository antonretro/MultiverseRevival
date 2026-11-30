#pragma once
#include <SDL_keycode.h>
#include <string>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"

struct SDL_Renderer;

namespace mvr {

class UiSkin;

// UI kit demo (D1, ours; F7 on the title / menus, or --kit-demo): every kit component on one screen, animating on its
// own so the motion can be judged without input: buttons in each state, icon buttons, sliding tabs, switches, slider,
// segmented choice, chips and badges, tooltip bubble, gliding focus rim + neoarc brackets, toasts, the four springs and
// the beziers plotted live, a staggered card pop-in sequence, and the per-style accent cross-fade.
// Keys: Left / Right = style, R = Reduce motion, L = light (3DS) mode, S = slow motion (1/4), T = toast, Space = replay,
// Esc / F7 = close. Mouse: hover / press the buttons.
class KitDemo {
public:
    void open();
    void close() { active_ = false; }
    bool active() const { return active_; }
    void key(SDL_Keycode key);
    void pointer(int uiX, int uiY, bool down, bool up);
    void draw(SDL_Renderer* r, const UiSkin& skin);
    // Reduce motion as set by Options (restored on close).
    void setBaseReduceMotion(bool on) { baseReduce_ = on; }

private:
    void replay();
    bool active_ = false, slow_ = false, light_ = false, reduce_ = false, baseReduce_ = false;
    int style_ = 0;
    float openedAt_ = 0, replayAt_ = 0, lastToast_ = 0;
    float px_ = -1, py_ = -1;
    bool down_ = false;
    kit::FocusRim rim_, rimBrackets_;
    kit::Toasts toasts_;
    anim::Sequence seq_;
    float seqCards_ = 0;
    anim::SpringValue springs_[4];
    float springFlip_ = 0;
    bool springSide_ = false;
};

}  // namespace mvr
