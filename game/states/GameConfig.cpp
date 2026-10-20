#include "game/states/GameConfig.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <SDL.h>
#include <nlohmann/json.hpp>

namespace mvr {

std::array<int, GameConfig::kActionCount> GameConfig::defaultKeys() {
    // The level code's own keys (LevelViewer::handleEvent): arrows, Z jump, X run; Enter pauses.
    return {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN, SDLK_z, SDLK_x, SDLK_RETURN};
}

const char* GameConfig::actionName(int action) {
    static const char* names[kActionCount] = {"Left", "Right", "Up", "Down", "Jump", "Run", "Pause"};
    return action >= 0 && action < kActionCount ? names[action] : "?";
}

int GameConfig::actionForKey(int keycode) const {
    for (int a = 0; a < kActionCount; ++a)
        if (keys[a] == keycode) return a;
    return -1;
}

void GameConfig::bind(int action, int keycode) {
    if (action < 0 || action >= kActionCount) return;
    const int other = actionForKey(keycode);
    if (other >= 0 && other != action) keys[other] = keys[action];
    keys[action] = keycode;
}

std::string GameConfig::toJson() const {
    nlohmann::ordered_json j;
    j["VolumeBGM"] = volumeBGM;
    j["VolumeSE"] = volumeSE;
    j["ZoomFactor"] = zoom;
    j["BorderlessWindow"] = fullscreen;
    j["UiScale"] = uiSize;
    j["SkipStageIntro"] = skipStageIntro;
    nlohmann::ordered_json k;
    for (int a = 0; a < kActionCount; ++a) k[actionName(a)] = SDL_GetKeyName(keys[a]);
    j["InputKeyCode"] = k;
    return j.dump(2) + "\n";
}

bool GameConfig::fromJson(std::string_view text) {
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (!j.is_object()) return false;
    auto num = [&](const char* key, int& out, int lo, int hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number_integer()) out = std::clamp(it->get<int>(), lo, hi);
    };
    auto flag = [&](const char* key, bool& out) {
        if (auto it = j.find(key); it != j.end() && it->is_boolean()) out = it->get<bool>();
    };
    num("VolumeBGM", volumeBGM, 0, 100);
    num("VolumeSE", volumeSE, 0, 100);
    num("ZoomFactor", zoom, 1, kMaxZoom);
    flag("BorderlessWindow", fullscreen);
    num("UiScale", uiSize, 0, 2);
    flag("SkipStageIntro", skipStageIntro);
    if (auto it = j.find("InputKeyCode"); it != j.end() && it->is_object())
        for (int a = 0; a < kActionCount; ++a)
            if (auto k = it->find(actionName(a)); k != it->end() && k->is_string()) {
                const SDL_Keycode code = SDL_GetKeyFromName(k->get<std::string>().c_str());
                if (code != SDLK_UNKNOWN) bind(a, code);
            }
    return true;
}

bool GameConfig::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    return fromJson(ss.str());
}

bool GameConfig::save(const std::string& path) const {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << toJson();
    return static_cast<bool>(f);
}

}  // namespace mvr
