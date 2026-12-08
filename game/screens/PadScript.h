#pragma once
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "game/screens/ScreenId.h"

namespace mvr {

// --pad-script <file> (testing, ours): plays a pad-only walk through the game on an SDL virtual controller, through the
// real input path (GamePad -> AppInput -> the screens), and logs which screen it is on. Beta 5's "fully pad-navigable"
// check: a step that expects a screen and finds another is a FAIL (a screen you can't reach or can't leave).
// Script lines (one per line, # comments):
//   press <Button> [frames]   down for `frames` ticks (default 4), then up, then 8 ticks to settle
//   hold <Button> <frames>    down for that long (the d-pad repeat, painting...)
//   stick <x> <y> <frames>    left stick (-1..1) for that long, then centred (the editor cursor)
//   wait <frames>
//   expect <Screen>           FAIL unless the current screen is <Screen> (Title, Levels, Options, MyLevels, Editor ...)
//                             or the overlay over it (Keyboard, Stats, Workshop, KitDemo)
//   until <Screen> <frames>   wait up to that long for <Screen> (fades, irises); FAIL when it never comes
//   log <text>
//   tap <x> <y>               a stylus tap at that pixel of a 320x240 touch screen (3DS bottom screen)
//   shot <name>               saves the screen to <file>.<name>.bmp (3DS: both screens, 400x480)
//   key [ctrl+][shift+]<k>    a keyboard press: a letter, Escape or Return, with modifiers held for it (editor shortcuts)
//   click <x> <y> / hover <x> <y>   the mouse at that point in UI units (a left click, or only a move)
// Buttons: A B X Y Back Start LB RB LT RT LS RS Up Down Left Right. The run ends with "pad script: N passed, M failed"
// on stdout and in <file>.log, and the game quits (exit code 1 when anything failed).
class PadScript {
public:
    bool load(const std::string& path);
    bool active() const { return !lines_.empty(); }
    // Once per tick, before the screen's update. Returns true when the script has finished (the app should quit).
    // `overlay`: what covers the screen ("Keyboard", "Stats", "Workshop", "KitDemo") or ""; expect / until match it first.
    bool step(ScreenId current, const char* overlay = "");
    int failures() const { return failed_; }
    // "shot <name>": the app saves the next frame to <script>.<name>.bmp (takeShot gives the path once, else empty).
    std::string takeShot() { std::string s; s.swap(shot_); return s; }
    static const char* screenName(ScreenId s);

private:
    void attach();
    void setButton(int button, bool down);
    void say(const std::string& s);

    std::vector<std::string> lines_;
    size_t at_ = 0;
    int wait_ = 0, release_ = -100, releaseIn_ = 0;  // release_: the held button (-100 = none; -1 / -2 are the triggers)
    std::string untilScreen_;
    int untilLeft_ = 0;
    bool stickOn_ = false;
    bool modsHeld_ = false;  // "key ctrl+shift+s" set the modifier state; cleared before the next line
    int stickLeft_ = 0;
    SDL_Joystick* js_ = nullptr;
    int index_ = -1;
    int passed_ = 0, failed_ = 0;
    long frame_ = 0;
    std::FILE* log_ = nullptr;
    std::string path_, shot_;
};

}  // namespace mvr
