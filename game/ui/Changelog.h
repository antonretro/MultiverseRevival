#pragma once
// The game's changelog (ours, 1.0 Beta 4): Ours/changelog.json (data/ours/changelog.json in the repo), newest first:
//   {"Versions": [{"Version": "1.0 Beta 4", "Date": "...", "Title": "...", "Changes": ["line", ...]}, ...]}
// Shown as a welcome screen on the first launch, as "What's new in <version>" once after an update (the config's
// "LastVersionSeen"), and in full from Options > What's new. tools/make_release.ps1 writes the README's part from it.
// Logic only, no SDL.
#include <string>
#include <string_view>
#include <vector>

namespace mvr::changelog {

struct Entry {
    std::string version, date, title;
    std::vector<std::string> changes;
};

// Entries from the file's text, in file order. Empty on bad JSON.
std::vector<Entry> parse(std::string_view text);
// Reads <dir>/changelog.json for the first dir that has it (pack or disk). Empty when none.
std::vector<Entry> load(const std::vector<std::string>& dirs);
// The folders the game looks in: <exe>/Ours, <exe>/../data/ours (dev builds), ./data/ours.
std::vector<std::string> searchDirs();

// Version order: "1.0 Beta" < "1.0 Beta 2" < "1.0 Beta 10" < "1.0" < "1.0.1" < "1.1 Beta". -1 / 0 / 1.
int compareVersions(std::string_view a, std::string_view b);

enum class Show { None, Welcome, WhatsNew };
// What to show at start. lastSeen = config "LastVersionSeen"; hadConfig = a settings file existed before this run.
// No config and nothing seen: Welcome. A config from before Beta 4 (no LastVersionSeen) or an older version seen:
// WhatsNew. The same or a newer version seen: None.
Show decide(const std::string& lastSeen, bool hadConfig, const std::string& current);
// The version a pre-Beta-4 config counts as having seen.
constexpr const char* kBeforeTracking = "1.0 Beta 3";
// Entries newer than `lastSeen` and not newer than `current` (newest first). lastSeen "" = all up to current.
std::vector<Entry> since(const std::vector<Entry>& all, const std::string& lastSeen, const std::string& current);

// Plain text lines for a list screen: "1.0 Beta 4 - Classic Adventure (2026-11-24)", then each change as "- change"
// wrapped at `width` characters (continuation lines indented 2); a blank line between versions.
std::vector<std::string> toLines(const std::vector<Entry>& entries, size_t width = 58);

}  // namespace mvr::changelog
