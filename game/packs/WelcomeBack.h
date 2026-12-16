#pragma once
// "Welcome back" (Beta 7, design approved by the coordinator for Anthony's "do the styles they had come back?"): a player
// upgrading from Beta 6 or older had every style built in. Beta 7's base game has none, so once, on the first start after
// the upgrade, the game offers the styles their own saved levels use: "Download all (X MB)" or "Not now". Nothing is
// downloaded without the tap; the per-level "This level uses packs you don't have" prompt stays either way.
// When a Beta 6 exe is still beside the game (Beta6Data.h) its styles are there already and nothing is offered.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "game/packs/PackDownload.h"

namespace mvr::packs {

// True on the first start of `current` after an older version (config "LastVersionSeen" older than Beta 7; a config from
// before Beta 4 counts as Beta 3). Never on a fresh install (no config): a new player starts with the base game.
bool offerWelcomeBack(const std::string& lastSeen, bool hadConfig, const std::string& current);

struct WelcomeBackOffer {
    std::vector<std::string> ids;    // to fetch, in download order (MarioCore before the styles that need it)
    std::vector<std::string> names;  // the styles' shown names (pack names), most-used first
    uint64_t bytes = 0;              // the whole download
    bool empty() const { return ids.empty(); }
};

// The packs for `stylesUsed` (one entry per saved level: the level's game style, repeats count) that are not here:
// `styleHere(style)` false and the list offers a pack for it (findStyle). `have`: pack ids installed already.
WelcomeBackOffer welcomeBackOffer(const PackList& list, const std::vector<std::string>& stylesUsed,
                                  const std::vector<std::string>& have, const std::function<bool(const std::string&)>& styleHere);

// "12.5 MB", "830 KB".
std::string sizeText(uint64_t bytes);
// The question: "Welcome back! Your saved levels use 3 styles that are now separate downloads: SMB3, SMW and NSMBU." ...
std::string welcomeBackQuestion(const WelcomeBackOffer& o);

}  // namespace mvr::packs
