#pragma once
// The Help screen's text (title ? icon, ours): four pages built from what the game really does. The Controls page reads the
// player's CURRENT bindings from the config (keyboard keys and pad buttons), so a rebound key shows up here; the touch and 3DS
// lines come from the input code (engine/platform/TouchControls.h, game/screens/AppInput.cpp). Logic only, no drawing.
#include <string>
#include <vector>
#include "engine/ui/Kit.h"
#include "game/states/GameConfig.h"

namespace mvr::help {

struct Line {
    std::string keys;  // the key / button caps shown in front ("Z", "Left / Right"); "" = a plain line
    std::string text;
};
struct Section {
    std::string heading;
    std::vector<Line> lines;
};
struct Page {
    std::string title;
    kit::Icon icon = kit::Icon::None;
    std::vector<Section> sections;
};

// "Return" -> "Enter", "Escape" -> "Esc", arrows without the word Arrow; an unbound key reads "(none)".
std::string keyName(int sdlKeycode);
// A pad button by its SDL / our id (PadButton::...): "A", "Start", "LB", "D-pad Left"; "" for -1.
std::string padName(int button);
// The pad buttons bound to an action, "A" or "X / B".
std::string padNames(const GameConfig& cfg, int action);

constexpr int kPageCount = 4;
enum PageId { kControls, kHowToPlay, kEditor, kTips };

// All pages (always kPageCount, in PageId order).
std::vector<Page> pages(const GameConfig& cfg);

}  // namespace mvr::help
