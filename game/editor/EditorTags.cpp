// Stage settings > Tags: the original's "Select Tags" dialog as switches (rules in game/levels/LevelTags.h). The rows use
// virtual keys "MVRTag:<name>" on the main stage's settings; "Tags" itself stays the original's comma list.
// Also Stage tools > "New levels start like this one": the open stage's style, theme and ability cards become the start of every
// new level (editor_ui.json "NewLevel").
#include "game/editor/Editor.h"
#include "engine/assets/AbilityFlag.h"
#include "game/levels/LevelTags.h"

namespace mvr {

namespace {
constexpr const char kPrefix[] = "MVRTag:";
bool tagKey(const std::string& key, std::string& tag) {
    if (key.rfind(kPrefix, 0) != 0) return false;
    tag = key.substr(sizeof kPrefix - 1);
    return true;
}
bool has(const nlohmann::json& data, const std::string& tag) {
    const std::vector<std::string> v = leveltags::read(data);
    return std::find(v.begin(), v.end(), tag) != v.end();
}
}  // namespace

void Editor::addTagFields(std::vector<Field>& f) const {
    if (viewer_.stage() != 0) return;  // the whole level's: only the main stage has them
    for (const char* t : leveltags::kPickable) f.push_back({std::string(kPrefix) + t, t, Field::Bool});
}

bool Editor::tagValue(const Field& f, const nlohmann::json& data, std::string& out) const {
    std::string tag;
    if (!tagKey(f.key, tag)) return false;
    out = has(data, tag) ? "Yes" : "No";
    return true;
}

bool Editor::tagStep(const Field& f, nlohmann::json& data) {
    std::string tag;
    if (!tagKey(f.key, tag)) return false;
    std::vector<std::string> tags = leveltags::read(data);
    if (leveltags::toggle(tags, tag)) leveltags::write(data, tags);
    else toast("Too many tags: " + std::to_string(leveltags::kMax) + " at most. Turn one off first.");
    return true;
}

void Editor::newLevelLikeThis(bool on) {
    nlohmann::json d = nlohmann::json::object();
    if (on) {
        d["GameTheme"] = viewer_.level().gameTheme;
        d["Theme"] = viewer_.level().theme;
        d["AbilityFlag"] = abilityValue(viewer_.levelData());
        toast("New levels now start as " + viewer_.level().gameTheme + " / " + viewer_.level().theme + ", with these ability cards");
    } else {
        toast("New levels start the normal way again");
    }
    viewer_.setNewLevelStart(std::move(d));
    saveUiPrefs();
}

}  // namespace mvr
