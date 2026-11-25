#pragma once

struct SDL_Renderer;

namespace mvr {

// Screen transitions: fade to / from black and the closing / opening black circle.
// Original (2019 build): EffectSceneFade (types 0x139B in / 0x139C out) and EffectSceneCircle
//   (0x139E open / 0x139F close), started by FUN_004C6410(next, type, x, y, frames, delay) with
//   type 1 fade out, 2 fade in, 3 circle close at (x, y), 4 circle open. While a type 1 / 3 runs
//   the state's own update is skipped; at the end the state gets `next`.
//   Fade: alpha = 255 * ((t/d - 1)^3 + 1) (FUN_00450E70, ease-out cubic), out = black rising.
//   Circle: EtcBigCircle (256x256 hole) scaled to a diameter eased from 2.5 * W to 0
//   (FUN_00450ED0, ease-out quad), the rest of the screen black. Confirmed.
//   Uses seen: Title -> StageIntro = circle close at the screen centre, 30 frames; StageIntro
//   starts with a 40-frame fade in (GameStateTitle.c:293); StageIntro -> Play = fade out,
//   30 frames (FUN_004EDBE0); Die -> fade out, 20 frames (GameStateDie.c:215). Confirmed.
// The remake draws the circle as per-row black spans on the UI canvas instead of scaling the
// sprite (same shape, always crisp).
class SceneTransition {
public:
    enum class Kind { None, FadeOut, FadeIn, CircleClose, CircleOpen };

    void start(Kind k, int frames, int delay = 0);
    // The circle's centre as fractions of the canvas (0.5, 0.5 = the middle; start() resets it). Ours: the title's iris
    // closes on the demo Mario.
    void setCentre(double fx, double fy) { cx_ = fx; cy_ = fy; }
    // Stops and uncovers the screen.
    void clear() { kind_ = Kind::None; }
    // One 60 Hz frame. FadeIn / CircleOpen end on their own; FadeOut / CircleClose stay black
    // until clear() or the next start().
    void tick();

    Kind kind() const { return kind_; }
    bool active() const { return kind_ != Kind::None; }
    // True on and after the last frame of the effect (for Out / Close: the screen is black).
    bool finished() const { return kind_ != Kind::None && frame_ >= delay_ + frames_; }
    // Out / Close running: the original skips the state's update meanwhile.
    bool blocksInput() const { return kind_ == Kind::FadeOut || kind_ == Kind::CircleClose; }

    // 0..255 black for fades, 0 = clear. Public for tests.
    int fadeAlpha() const;
    // Circle diameter in units of the canvas width w. Public for tests.
    double circleDiameter(int w) const;

    // Draws over the whole canvas (w x h in the current render units).
    void draw(SDL_Renderer* r, int w, int h) const;

private:
    double progress() const;  // t / d, 0..1
    Kind kind_ = Kind::None;
    int frames_ = 1, delay_ = 0, frame_ = 0;
    double cx_ = 0.5, cy_ = 0.5;
};

}  // namespace mvr
