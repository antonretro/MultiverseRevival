#include "engine/platform/OpenLink.h"

#include <SDL.h>

#include "engine/platform/GamePad.h"

namespace mvr::links {
namespace {
std::function<void(const std::string&)>& fallback() {
    static std::function<void(const std::string&)> f;
    return f;
}
std::function<bool(const std::string&)>& opener() {
    static std::function<bool(const std::string&)> f;
    return f;
}
}  // namespace

void setFallback(std::function<void(const std::string&)> f) { fallback() = std::move(f); }
void setOpenerForTests(std::function<bool(const std::string&)> f) { opener() = std::move(f); }

bool open(const std::string& url) {
    if (url.empty()) return false;
    bool opened = false;
    if (opener()) opened = opener()(url);
    else opened = SDL_OpenURL(url.c_str()) == 0;
    if (opened && !PadPrompts::tvBox) return true;
    const std::string logged = url.substr(0, url.find('?'));  // review: no query (tokens) in the log, like HttpAndroid
    if (opened) SDL_Log("Link opened on a TV box, showing it too: %s", logged.c_str());
    else SDL_Log("No browser took the link (%s), showing it: %s", SDL_GetError(), logged.c_str());
    if (fallback()) fallback()(url);
    return false;
}

}  // namespace mvr::links
