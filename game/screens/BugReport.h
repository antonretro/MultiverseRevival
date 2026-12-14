#pragma once
// "Report a bug" (Pause menu, Shift+F12 anywhere; F12 stays the screenshot key): one BugReport_<date-time>.zip in the game folder's
// BugReports\ with screenshot.png, level.json (the stage as it is now) and info.txt (build, platform, level, style / theme, Mario's
// position and size, the last 200 log lines). Private by design: no player name, Windows user name or online id; every path in it is
// cut to what follows the user folder ("<user>\..."). Nothing is uploaded (a level-server upload is a 1.1 idea). PC and Android
// (Android/data/<app>/files/BugReports, Beta 6.5); the 3DS / Wii builds return "" (no file).
#include <SDL.h>
#include <string>

namespace mvr {
class LevelViewer;
namespace bugreport {

// Keeps the last 200 log lines for the report; forwards every line to the output function that was set before. Call once at start.
void installLogRing();
// A text with the user folders taken out: "C:\Users\Anton\Downloads\x" -> "<user>\Downloads\x" (both slash kinds, any drive).
std::string scrub(const std::string& text);
// Writes the zip; returns its full path ("" when it could not be written or on a console build). `screen` names where it was made.
std::string save(SDL_Renderer* r, const LevelViewer& v, const std::string& build, const std::string& screen);

}  // namespace bugreport
}  // namespace mvr
