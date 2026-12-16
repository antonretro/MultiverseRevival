#include "game/packs/WelcomeBack.h"

#include <algorithm>
#include <cstdio>
#include <map>

#include "game/ui/Changelog.h"

namespace mvr::packs {

bool offerWelcomeBack(const std::string& lastSeen, bool hadConfig, const std::string& current) {
    if (!hadConfig) return false;
    const std::string seen = lastSeen.empty() ? std::string(changelog::kBeforeTracking) : lastSeen;
    // Only an upgrade across Beta 7 (the release that took the styles out); later updates keep the installed packs.
    return changelog::compareVersions(seen, "1.0 Beta 7") < 0 && changelog::compareVersions(current, "1.0 Beta 7") >= 0;
}

WelcomeBackOffer welcomeBackOffer(const PackList& list, const std::vector<std::string>& stylesUsed,
                                  const std::vector<std::string>& have, const std::function<bool(const std::string&)>& styleHere) {
    // Most-used style first (ties: first seen), each pack once.
    std::map<std::string, int> count;
    std::vector<std::string> order;
    for (const std::string& s : stylesUsed) {
        if (s.empty()) continue;
        if (count[s]++ == 0) order.push_back(s);
    }
    std::stable_sort(order.begin(), order.end(), [&](const std::string& a, const std::string& b) { return count[a] > count[b]; });
    WelcomeBackOffer o;
    std::vector<std::string> want;
    for (const std::string& s : order) {
        if (styleHere && styleHere(s)) continue;
        const ListEntry* e = list.findStyle(s);
        if (!e || std::find(have.begin(), have.end(), e->id) != have.end()) continue;
        if (std::find(want.begin(), want.end(), e->id) != want.end()) continue;
        want.push_back(e->id);
        o.names.push_back(e->name.empty() ? e->id : e->name);
    }
    o.ids = downloadOrder(list, want, have);
    for (const std::string& id : o.ids)
        if (const ListEntry* e = list.find(id)) o.bytes += e->size;
    return o;
}

std::string sizeText(uint64_t bytes) {
    char buf[32];
    if (bytes >= 1024ull * 1024) std::snprintf(buf, sizeof buf, "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    else std::snprintf(buf, sizeof buf, "%u KB", static_cast<unsigned>((bytes + 1023) / 1024));
    return buf;
}

std::string welcomeBackQuestion(const WelcomeBackOffer& o) {
    const size_t n = o.names.size();
    std::string q = "Welcome back! Styles are separate downloads now.\nYour saved levels use " + std::to_string(n) +
                    (n == 1 ? " style" : " styles") + " you don't have yet:\n";
    const size_t shown = std::min<size_t>(n, 4);
    for (size_t i = 0; i < shown; ++i) q += o.names[i] + (i + 1 < shown ? ", " : "");
    if (n > shown) q += " and " + std::to_string(n - shown) + " more";
    q += "\nDownload them now? (" + sizeText(o.bytes) + ")";
    return q;
}

}  // namespace mvr::packs
