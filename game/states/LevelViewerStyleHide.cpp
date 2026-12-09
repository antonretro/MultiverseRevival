// LevelViewer: the Super Mario Maker rule for objects a style has no art for (ours). Such objects are not in the style:
// the palette hides them (StyleRules::addNoArt) and the open level leaves them out of play and out of the editor view.
// They stay in the level: setupLevel() moves them from level_.raw into hiddenObjects_, and every export of the level
// (openStageLevel: save, sub-stage switch; snapshot: undo) puts them back, so switching to a style that has them, or
// giving the style the missing picture, brings them back.
#include "game/states/LevelViewer.h"

namespace mvr {

namespace {
constexpr const char* kGroups[] = {"Enemy", "Item", "MapObject", "EventObject", "Vehicle", "Helmet"};
}

std::set<int> LevelViewer::noArtTypes() const {
    const std::string style = noArtStyleName();  // a pack-named level: its pack's rule, as before the style merge
    StyleRules r;
    r.addNoArt(style, [&](const std::string& picture) { return catalog_.hasPicture(style, picture); });
    return r.unsupportedTypes;
}

// Hidden objects back into `raw` (an object already there, equal field for field, is not added twice).
nlohmann::json LevelViewer::withHiddenObjects(nlohmann::json raw) const {
    if (!hiddenObjects_.is_object() || hiddenObjects_.empty()) return raw;
    for (auto it = hiddenObjects_.begin(); it != hiddenObjects_.end(); ++it) {
        nlohmann::json& list = raw[it.key()];
        if (!list.is_array()) list = nlohmann::json::array();
        for (const auto& o : it.value())
            if (std::find(list.begin(), list.end(), o) == list.end()) list.push_back(o);
    }
    return raw;
}

void LevelViewer::mergeHiddenObjects() {
    if (!hiddenObjects_.is_object() || hiddenObjects_.empty()) return;
    level_.raw = withHiddenObjects(level_.raw);
    hiddenObjects_ = nlohmann::json::object();
    refreshObjects(level_);
}

void LevelViewer::hideNoArtObjects() {
    mergeHiddenObjects();
    if (!hideNoArt_) return;
    const std::set<int> hide = noArtTypes();
    if (hide.empty()) return;
    bool moved = false;
    for (const char* group : kGroups) {
        auto it = level_.raw.find(group);
        if (it == level_.raw.end() || !it->is_array()) continue;
        nlohmann::json keep = nlohmann::json::array();
        for (const auto& o : *it) {
            if (o.is_object() && hide.count(o.value("Type", 0))) {
                hiddenObjects_[group].push_back(o);
                moved = true;
            } else {
                keep.push_back(o);
            }
        }
        *it = std::move(keep);
    }
    if (moved) refreshObjects(level_);
}

}  // namespace mvr
