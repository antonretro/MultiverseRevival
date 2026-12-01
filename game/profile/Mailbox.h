#pragma once
// The local inbox (title Mail icon, ours): the mail a player has without the online service. The original's inbox (7.3,
// InboxData: the stage creator's `inbox` of {by, stageUid, what, how, stageTitle, from, to}, docs/server_protocol.md) is server
// data and arrives with the online service; here the inbox is built from what the game itself knows:
//   - a Welcome mail,
//   - one "What's new" mail per version in data/ours/changelog.json (newest first), from "Multiverse Revival".
// Which mails are read and which were deleted is saved in the settings file (config.json key "Mail"), like the stats.
#include <set>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/ui/Changelog.h"

namespace mvr::mail {

struct Mail {
    std::string id;       // "welcome", "v:<version>"
    std::string from;     // "Multiverse Revival"
    std::string subject;  // "What's new in 1.0 Beta 4"
    std::string date;     // "2026-11-25" ("" = none)
    std::vector<std::string> body;  // lines (blank line = a gap)
};

// Welcome + one mail per changelog entry, newest first. `playerName` greets the player in the welcome mail.
std::vector<Mail> build(const std::vector<changelog::Entry>& entries, const std::string& playerName);

struct State {
    std::set<std::string> read, deleted;
};
const State& state();
void setState(State s);
bool isRead(const std::string& id);
bool isDeleted(const std::string& id);
void markRead(const std::string& id);
void markUnread(const std::string& id);
void markAllRead(const std::vector<Mail>& all);
void remove(const std::string& id);  // hides the mail (it stays in the changelog; "Restore all" brings them back)
void restoreAll();
// The mails that are not deleted, in order.
std::vector<Mail> visible(const std::vector<Mail>& all);
int unread(const std::vector<Mail>& all);
// True once after a change: the caller saves the config.
bool takeDirty();

// {"Read": ["id", ...], "Deleted": [...]}; bad fields are ignored.
nlohmann::json toJson(const State& s);
State fromJson(const nlohmann::json& j);

}  // namespace mvr::mail
