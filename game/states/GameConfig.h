#pragma once
#include <array>
#include <string>
#include <string_view>

namespace mvr {

// Player settings kept between runs: volumes, window, stage intro and key bindings.
// Saved as JSON. The key names follow Demo 2.1's Config.json fields (strings in its Mario.exe:
// "VolumeBGM", "VolumeSE", "ZoomFactor", "BorderlessWindow", "SkipStageIntro", "InputKeyCode";
// confirmed as names). Their value formats are not traced: volumes 0..100 match the 2019 pause
// controls (confirmed range), the rest is ours. Keys are stored by SDL key name ("Left", "Z").
struct GameConfig {
    enum Action { kLeft, kRight, kUp, kDown, kJump, kRun, kPause, kActionCount };

    int volumeBGM = 100;   // 0..100
    int volumeSE = 100;    // 0..100
    int zoom = 3;          // window = 416x240 times this (1..kMaxZoom)
    bool fullscreen = false;
    // UI size: 0 Normal (UI scale = world scale - 1), 1 Large (= world scale), 2 Small (world scale - 2); always at
    // least 1 (engine/platform/Screen.h). Key "UiScale" is ours, not the original's.
    int uiSize = 0;
    bool skipStageIntro = false;
    std::array<int, kActionCount> keys = defaultKeys();  // SDL_Keycode per action

    static constexpr int kMaxZoom = 5;
    static std::array<int, kActionCount> defaultKeys();
    static const char* actionName(int action);  // "Left", "Jump", …

    // The action bound to a key, or -1.
    int actionForKey(int keycode) const;
    // Binds `action` to `keycode`; another action that had the key gets this action's old key
    // (a swap), so no action is left without a key.
    void bind(int action, int keycode);

    std::string toJson() const;
    // Fills fields found in `text`; unknown or bad values keep their defaults. False on bad JSON.
    bool fromJson(std::string_view text);
    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

}  // namespace mvr
