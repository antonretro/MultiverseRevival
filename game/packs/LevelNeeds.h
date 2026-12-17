#pragma once
#include <algorithm>
#include <set>
#include <string>
#include <vector>
#include "game/packs/PackDownload.h"
#include "game/player/Costume.h"
#include "game/states/LevelViewer.h"

namespace mvr::packs {

struct LevelNeeds {
    std::vector<std::string> ids, styles, unavailable;
    std::vector<int> costumes;
};

// Called immediately after opening the main stage. takeSubStages() already detached
// its areas, so scanning level().raw alone would miss their styles and costumes.
inline LevelNeeds levelNeeds(const LevelViewer& viewer, const std::vector<std::string>& roots, const PackList* list) {
    LevelNeeds out;
    std::set<std::string> seen;
    auto addStyle = [&](const std::string& style) {
        if (style.empty() || !seen.insert(style).second || !viewer.catalog().missing(style) ||
            !StyleCatalog::styleFolders(roots, style).empty()) return;
        const auto* entry = list ? list->findStyle(style) : nullptr;
        if (!entry) { out.unavailable.push_back(style); return; }
        out.styles.push_back(style);
        if (std::find(out.ids.begin(), out.ids.end(), entry->id) == out.ids.end()) out.ids.push_back(entry->id);
    };
    const auto main = viewer.savedStyleName();
    addStyle(main.empty() ? "SMB" : main);
    auto missing = costume::missingFor(roots, viewer.level().raw);
    for (const auto& area : viewer.subStagesView()) {
        if (!area.is_object()) continue;
        if (const auto it = area.find("GameTheme"); it != area.end() && it->is_string())
            addStyle(it->get_ref<const std::string&>());
        const auto extra = costume::missingFor(roots, area);
        missing.insert(missing.end(), extra.begin(), extra.end());
    }
    std::sort(missing.begin(), missing.end());
    missing.erase(std::unique(missing.begin(), missing.end()), missing.end());
    for (int n : missing) {
        const auto id = costume::packId(n);
        // An unavailable optional costume must not make the entire download fail.
        if (list && !list->find(id)) continue;
        out.costumes.push_back(n);
        out.ids.push_back(id);
    }
    return out;
}

}  // namespace mvr::packs
