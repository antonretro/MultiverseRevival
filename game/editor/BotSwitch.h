#pragma once
// Beta 6 #85 (Anthony: "hide the Level Bot for now"): the Level Bot's editor buttons show only while Settings >
// "Experimental: Level Bot" is on (GameConfig experimentalLevelBot, off by default). The code stays; the PlayBot start
// positions in level files are untouched (2.1 compatibility). Set by the app when the config loads or changes.
#include <string_view>

namespace mvr {

inline bool& levelBotUiOn() {
    static bool on = false;
    return on;
}
// The editor commands that belong to the bot (not "playbot": that is the 2.1 Test start point tool).
inline bool isLevelBotCommand(std::string_view id) { return id == "botcheck" || id == "botwatch" || id == "botsettings"; }

}  // namespace mvr
