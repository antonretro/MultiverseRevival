#pragma once
// Test script for the Wii build (ours): <app dir>/wii_script.txt, read once at start. It lets the game be checked in an
// emulator that runs hidden (no window on Anthony's screen, no real Wii Remote): the game presses buttons, points, clicks,
// saves its own screenshots (F12's <user dir>/Screenshots) and quits by itself. Without the file nothing happens.
// One action per line, at a time in seconds since start ('#' starts a comment):
//   3.0 shot              save the next frame
//   4.0 pad 0 down        PadButton id (engine/platform/GamePad.h: 0 = A, 1 = B, 6 = Start, 11..14 = d-pad) down / up
//   5.0 point 320 240     the pointer at (x, y) in screen pixels (640x480)
//   5.5 click             left click at the pointer   (5.5 rclick = right click)
//   9.0 quit              leave the game (the emulator then stops and writes the SD card back)
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace mvr::wii {

struct ScriptStep {
    double at = 0;
    std::string what;  // shot, pad, point, click, rclick, quit
    int a = 0, b = 0;
};

inline std::vector<ScriptStep> parseScript(const std::string& text) {
    std::vector<ScriptStep> out;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (const size_t hash = line.find('#'); hash != std::string::npos) line.resize(hash);
        ScriptStep s;
        char what[16] = {}, arg[16] = {};
        int x = 0, y = 0;
        if (std::sscanf(line.c_str(), "%lf %15s", &s.at, what) < 2) continue;
        s.what = what;
        if (s.what == "pad" && std::sscanf(line.c_str(), "%*f %*s %d %15s", &x, arg) == 2) {
            s.a = x;
            s.b = std::strcmp(arg, "down") == 0 ? 1 : 0;
        } else if (s.what == "point" && std::sscanf(line.c_str(), "%*f %*s %d %d", &x, &y) == 2) {
            s.a = x;
            s.b = y;
        } else if (s.what != "shot" && s.what != "click" && s.what != "rclick" && s.what != "quit") {
            continue;
        }
        out.push_back(s);
    }
    return out;
}

}  // namespace mvr::wii
