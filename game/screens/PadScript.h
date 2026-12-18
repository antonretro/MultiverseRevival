#pragma once
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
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
//   text <value>              one SDL text event for the on-screen keyboard (up to 31 bytes)
//   expect <Screen>           FAIL unless the current screen is <Screen> (Title, Levels, Options, MyLevels, Editor ...)
//                             or the overlay over it (Keyboard, Stats, Workshop, KitDemo)
//   until <Screen> <frames>   wait up to that long for <Screen> (fades, irises); FAIL when it never comes
//   log <text>
//   tap <x> <y>               a stylus tap at that pixel of a 320x240 touch screen (3DS bottom screen)
//   shot <name>               saves the screen to <file>.<name>.bmp (3DS: both screens, 400x480)
//   key [ctrl+][shift+]<k>    a keyboard press: a letter, Escape, Return or F12, with modifiers held for it (editor shortcuts)
//   click <x> <y> / hover <x> <y>   the mouse at that point in UI units (a left click, or only a move)
//   mousedown <x> <y> / mouseup <x> <y>   press / release the left button there; hovers in between make a drag
//   remember <what>           keeps the app's answer for <what> (setProbe: "level" = the viewer's file, "hubfocus" = the
//                             LEVELS hub's focused row, "mario" = the player's x,y, "character" = the hero in play)
//   same <what>               FAIL unless <what> still gives the remembered answer (b6-exithang: Back to Levels after a
//                             death must not load another level, and the hub keeps the row it was on)
//   differs <what>            FAIL if <what> still gives the remembered answer (b6-inputlock: after the gate, input acts)
//   maxgap <ms>               FAIL if any tick since the last maxgap (or the start) took longer than <ms> of wall time
//                             (a main-thread stall: "not responding"); every gap over 500 ms is logged as it happens.
//                             "maxgap -1" only starts a new measurement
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
    // "remember" / "same": the app answers what it is showing (see the script lines above).
    void setProbe(std::function<std::string(const std::string&)> probe) { probe_ = std::move(probe); }

private:
    void attach();
    void setButton(int button, bool down);
    void say(const std::string& s);

    std::vector<std::string> lines_;
    size_t at_ = 0;
    int wait_ = 0, release_ = -100, releaseIn_ = 0;  // release_: the held button (-100 = none; -1 / -2 are the triggers)
    bool padMouseHeld_ = false;  // between mousedown and mouseup: motion events carry the left button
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
    std::function<std::string(const std::string&)> probe_;
    std::map<std::string, std::string> remembered_;
    Uint64 lastTick_ = 0;  // SDL_GetPerformanceCounter of the last step (0 = none yet)
    double maxGapMs_ = 0;  // the longest tick since the last "maxgap"
};

}  // namespace mvr
