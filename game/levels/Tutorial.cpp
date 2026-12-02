#include "game/levels/Tutorial.h"
#include "engine/platform/GamePad.h"
#include <algorithm>
#include <filesystem>
#include <nlohmann/json.hpp>
#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;

namespace mvr::tutorial {

Script parse(std::string_view text) {
    Script s;
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return s;
    if (j.contains("Level") && j["Level"].is_string()) s.level = j["Level"].get<std::string>();
    if (j.contains("Tips") && j["Tips"].is_array())
        for (const auto& t : j["Tips"]) {
            if (!t.is_object()) continue;
            Tip tip;
            tip.from = t.value("From", 0);
            tip.to = t.value("To", 0);
            tip.title = t.value("Title", std::string());
            tip.text = t.value("Text", std::string());
            if (tip.to > tip.from) s.tips.push_back(tip);
        }
    return s;
}

bool load(const std::vector<std::string>& dirs, Script& out, std::string& levelPath) {
    for (const std::string& d : dirs) {
        const fs::path folder = fs::path(d) / "Tutorial";
        std::string text;
        if (!vfs::readText(folder / "tutorial.json", text)) continue;
        out = parse(text);
        if (out.level.empty()) continue;
        levelPath = (folder / out.level).string();
        if (vfs::isFile(levelPath)) return true;
    }
    return false;
}

int tipAt(const Script& s, int tx) {
    for (size_t i = 0; i < s.tips.size(); ++i)
        if (tx >= s.tips[i].from && tx < s.tips[i].to) return static_cast<int>(i);
    return -1;
}

int Tracker::update(const Script& s, int tx) {
    const int i = tipAt(s, tx);
    if (i < 0) {
        current_ = -1;
        return -1;
    }
    if (i == current_) return i;
    if (std::find(seen_.begin(), seen_.end(), i) != seen_.end()) {
        current_ = -1;  // already shown: walking back does not repeat it
        return -1;
    }
    seen_.push_back(i);
    current_ = i;
    return i;
}

const std::vector<EditorTip>& editorTips() {
    static const std::vector<EditorTip> tips = {
        {"Place", "Pick a tile or object in the Objects list, then click the map to place it."},
        {"Erase", "Pick the Eraser (E) and click what you want gone. Del deletes the selection."},
        {"Tools", "The tool strip on the left: Select (S), Draw, Eraser (E), Fill (F), Pick and Hand."},
        {"Themes", "The Themes strip along the bottom changes the style and theme."},
        {"Play-test", "F5 or Space plays the level right here. F5 again comes back to editing."},
        {"Save", "Ctrl+S saves. Your levels show up in LEVELS > MY LEVELS."},
    };
    static const std::vector<EditorTip> padTips = {  // a pad is in use (game/screens/AppInput.cpp onEditorPad)
        {"Place", "The left stick moves the cursor. Point at a tile or object in the hotbar or the inventory (right stick click), then press A on the map."},
        {"Erase", "B erases what is under the cursor; on an object it opens its menu (X too)."},
        {"Tools", "LB / RB pick the hotbar slot, LT / RT zoom, the D-Pad scrolls the view."},
        {"Themes", "The Themes strip along the bottom changes the style and theme: point at it and press A."},
        {"Play-test", "Y plays the level right here. Y again comes back to editing."},
        {"Save", "Start opens the editor menu: Save is there. Your levels show up in LEVELS > MY LEVELS."},
    };
    if (PadPrompts::active) return padTips;
    return tips;
}

}  // namespace mvr::tutorial
