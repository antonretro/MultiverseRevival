#pragma once
// Opening a web link (N-21, TV box test: the Discord button did nothing on a TV box with no browser). links::open tries
// the system browser; when that fails (no browser / no https handler), or on a TV box (PadPrompts::tvBox: even a stub
// handler leaves the player with nothing to read on the TV), it hands the link to the fallback, which shows the link and
// a QR code to scan with a phone (game/screens/LinkPanel.h).
#include <functional>
#include <string>

namespace mvr::links {

// True when the browser took the link. False when the fallback showed it (or nothing could).
bool open(const std::string& url);
// What to do with a link the browser could not take (AppContext: the link panel). Empty = nothing.
void setFallback(std::function<void(const std::string&)> f);
// Tests: what SDL_OpenURL would answer (true = the browser took it). Unset = the real SDL_OpenURL.
void setOpenerForTests(std::function<bool(const std::string&)> f);

}  // namespace mvr::links
